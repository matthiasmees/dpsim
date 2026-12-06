// SPDX-License-Identifier: MPL-2.0

#include "CanvasPvGeneratorSmokeCommand.h"

#include "DpsimNetworkRunner.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>

int runCanvasPvGeneratorSmoke() {
  const QVariantMap configuration{
      {QStringLiteral("sourceBus"), QStringLiteral("bus1")},
      {QStringLiteral("sourceVoltageKv"), 0.4},
      {QStringLiteral("frequencyHz"), 50.0},
      {QStringLiteral("timeStepSeconds"), 5e-5},
      {QStringLiteral("simulationTimeSeconds"), 1e-4},
      {QStringLiteral("plotBus"), QStringLiteral("bus2")},
      {QStringLiteral("plotLine"), QStringLiteral("line1")},
      {QStringLiteral("buses"),
       QVariantList{
           QVariantMap{{QStringLiteral("id"), QStringLiteral("bus1")},
                       {QStringLiteral("name"), QStringLiteral("Slack")},
                       {QStringLiteral("nominalVoltageV"), 400.0}},
           QVariantMap{
               {QStringLiteral("id"), QStringLiteral("bus2")},
               {QStringLiteral("name"), QStringLiteral("Generator bus")},
               {QStringLiteral("nominalVoltageV"), 400.0}}}},
      {QStringLiteral("lines"),
       QVariantList{
           QVariantMap{{QStringLiteral("id"), QStringLiteral("line1")},
                       {QStringLiteral("from"), QStringLiteral("bus1")},
                       {QStringLiteral("to"), QStringLiteral("bus2")},
                       {QStringLiteral("resistanceOhm"), 0.05},
                       {QStringLiteral("inductanceH"), 1e-3},
                       {QStringLiteral("capacitanceF"), 1e-6}}}},
      {QStringLiteral("loads"),
       QVariantList{QVariantMap{{QStringLiteral("id"), QStringLiteral("load1")},
                                {QStringLiteral("bus"), QStringLiteral("bus2")},
                                {QStringLiteral("activePowerKw"), 10.0},
                                {QStringLiteral("reactivePowerKvar"), 2.0}}}},
      {QStringLiteral("generators"),
       QVariantList{
           QVariantMap{{QStringLiteral("id"), QStringLiteral("generator1")},
                       {QStringLiteral("bus"), QStringLiteral("bus2")},
                       {QStringLiteral("ratedPowerVA"), 50000.0},
                       {QStringLiteral("activePowerW"), 5000.0},
                       {QStringLiteral("voltageV"), 400.0}}}}};
  try {
    DpsimNetworkRunner runner;
    const QVariantMap pf = runner.run(QStringLiteral("PF"), configuration);
    const QVariantList voltages =
        pf.value(QStringLiteral("voltagePu")).toList();
    if (voltages.size() != 2 || std::abs(voltages[0].toDouble() - 1.0) > 1e-3 ||
        std::abs(voltages[1].toDouble() - 1.0) > 1e-3)
      throw std::runtime_error(
          "The PV generator PF operating point was not correct.");
    const QVariantMap dp = runner.run(QStringLiteral("DP"), configuration);
    const QVariantMap emt = runner.run(QStringLiteral("EMT"), configuration);
    if (dp.value(QStringLiteral("sampleCount")).toInt() < 2 ||
        emt.value(QStringLiteral("sampleCount")).toInt() < 2)
      throw std::runtime_error("The PV generator dynamic runs did not return "
                               "time-series samples.");
    const auto hasFrequencyAndRotorSpeed = [](const QVariantMap &result) {
      const QVariantList plots =
          result.value(QStringLiteral("plotSeries")).toList();
      const auto frequency =
          std::find_if(plots.cbegin(), plots.cend(), [](const QVariant &entry) {
            return entry.toMap()
                .value(QStringLiteral("name"))
                .toString()
                .startsWith(QStringLiteral("Frequency · "));
          });
      if (frequency == plots.cend())
        return false;
      const QVariantMap trace = frequency->toMap();
      const QVariantList values =
          trace.value(QStringLiteral("values")).toList();
      const bool frequencyIsValid =
          trace.value(QStringLiteral("unit")).toString() ==
              QStringLiteral("Hz") &&
          values.size() >= 2 &&
          std::all_of(values.cbegin(), values.cend(),
                      [](const QVariant &value) {
                        const double hz = value.toDouble();
                        return std::isfinite(hz) && std::abs(hz - 50.0) < 1.0;
                      });
      const bool rotorSpeedIsPresent =
          std::any_of(plots.cbegin(), plots.cend(), [](const QVariant &entry) {
            const QVariantMap signal = entry.toMap();
            return signal.value(QStringLiteral("name"))
                       .toString()
                       .startsWith(QStringLiteral("Rotor speed · ")) &&
                   signal.value(QStringLiteral("unit")).toString() ==
                       QStringLiteral("pu");
          });
      return frequencyIsValid && rotorSpeedIsPresent;
    };
    if (!hasFrequencyAndRotorSpeed(dp) || !hasFrequencyAndRotorSpeed(emt)) {
      const auto signalValues = [](const QVariantMap &result) {
        QStringList details;
        for (const QVariant &entry :
             result.value(QStringLiteral("plotSeries")).toList()) {
          const QVariantMap signal = entry.toMap();
          const QString name = signal.value(QStringLiteral("name")).toString();
          if (!name.startsWith(QStringLiteral("Frequency · ")) &&
              !name.startsWith(QStringLiteral("Rotor speed · ")))
            continue;
          const QVariantList values =
              signal.value(QStringLiteral("values")).toList();
          details
              << QStringLiteral("%1 [%2] n=%3 first=%4 last=%5")
                     .arg(name, signal.value(QStringLiteral("unit")).toString())
                     .arg(values.size())
                     .arg(values.isEmpty() ? 0.0 : values.first().toDouble())
                     .arg(values.isEmpty() ? 0.0 : values.last().toDouble());
        }
        return details.join(QStringLiteral("; "));
      };
      throw std::runtime_error(
          QStringLiteral("The SSN synchronous-generator DP/EMT results did "
                         "not include a human-readable measured frequency "
                         "and per-unit rotor speed (DP: %1; EMT: %2).")
              .arg(signalValues(dp), signalValues(emt))
              .toStdString());
    }
    QVariantMap oversizedRun = configuration;
    oversizedRun.insert(QStringLiteral("timeStepSeconds"), 1e-9);
    oversizedRun.insert(QStringLiteral("simulationTimeSeconds"), 1.0);
    bool rejectedOversizedRun = false;
    try {
      runner.run(QStringLiteral("DP"), oversizedRun);
    } catch (const std::invalid_argument &) {
      rejectedOversizedRun = true;
    }
    if (!rejectedOversizedRun)
      throw std::runtime_error(
          "The editable network runner accepted an impractical step count.");
    std::cout << "PV generator PF/DP/EMT initialization and dynamic step "
                 "limit passed.\n";
    return EXIT_SUCCESS;
  } catch (const std::exception &error) {
    std::cerr << "PV generator PF/DP/EMT smoke failed: " << error.what()
              << '\n';
    return EXIT_FAILURE;
  }
}
