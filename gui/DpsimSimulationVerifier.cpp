// SPDX-License-Identifier: MPL-2.0

#include "DpsimSimulationVerifier.h"

#include "DpsimGfmStabilityVerifier.h"
#include "DpsimNetworkBenchmarkVerifier.h"

#include "DpsimNetworkRunner.h"
#include "SimulationAdapter.h"

#include <QStringList>
#include <QTextStream>
#include <QVariant>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <tuple>

int verifySsnRlcPowerFlow() {
  try {
    DpsimSimulationAdapter adapter;
    const auto makeConfiguration = [](double frequency, double resistance,
                                      double inductance, double capacitance,
                                      const QString &lineModel) {
      return QVariantMap{
          {QStringLiteral("frequencyHz"), frequency},
          {QStringLiteral("sourceVoltageKv"), 20.0},
          {QStringLiteral("sourceBus"), QStringLiteral("bus1")},
          {QStringLiteral("sourceId"), QStringLiteral("grid")},
          {QStringLiteral("sourceKind"), QStringLiteral("network-injection")},
          {QStringLiteral("sourceResistanceOhm"), 0.01},
          {QStringLiteral("plotBus"), QStringLiteral("bus2")},
          {QStringLiteral("plotLine"), QStringLiteral("series_rlc")},
          {QStringLiteral("buses"),
           QVariantList{
               QVariantMap{{QStringLiteral("id"), QStringLiteral("bus1")},
                           {QStringLiteral("name"), QStringLiteral("Bus 1")},
                           {QStringLiteral("nominalVoltageV"), 20000.0}},
               QVariantMap{{QStringLiteral("id"), QStringLiteral("bus2")},
                           {QStringLiteral("name"), QStringLiteral("Bus 2")},
                           {QStringLiteral("nominalVoltageV"), 20000.0}}}},
          {QStringLiteral("lines"),
           QVariantList{QVariantMap{
               {QStringLiteral("id"), QStringLiteral("series_rlc")},
               {QStringLiteral("name"), QStringLiteral("Series RLC")},
               {QStringLiteral("from"), QStringLiteral("bus1")},
               {QStringLiteral("to"), QStringLiteral("bus2")},
               {QStringLiteral("modelKind"), lineModel},
               {QStringLiteral("resistanceOhm"), resistance},
               {QStringLiteral("inductanceH"), inductance},
               {QStringLiteral("capacitanceF"), capacitance}}}},
          {QStringLiteral("loads"),
           QVariantList{
               QVariantMap{{QStringLiteral("id"), QStringLiteral("load")},
                           {QStringLiteral("name"), QStringLiteral("Load")},
                           {QStringLiteral("bus"), QStringLiteral("bus2")},
                           {QStringLiteral("modelKind"),
                            QStringLiteral("ssn-impedance-load")},
                           {QStringLiteral("activePowerKw"), 1000.0},
                           {QStringLiteral("reactivePowerKvar"), 200.0}}}}};
    };
    for (const auto &[frequency, resistance, inductance, capacitance] :
         {std::tuple<double, double, double, double>{50.0, 0.5, 0.01, 0.0005},
          std::tuple<double, double, double, double>{60.0, 0.5, 0.04, 0.005}}) {
      const double omega = 2.0 * std::acos(-1.0) * frequency;
      const double seriesReactance =
          omega * inductance - 1.0 / (omega * capacitance);
      const QVariantMap rlcConfiguration =
          makeConfiguration(frequency, resistance, inductance, capacitance,
                            QStringLiteral("ssn-rlc"));
      const double referenceInductance = inductance + 0.01;
      const double referenceCapacitance =
          1.0 / (omega * (omega * referenceInductance - seriesReactance));
      const QVariantMap referenceConfiguration =
          makeConfiguration(frequency, resistance, referenceInductance,
                            referenceCapacitance, QStringLiteral("ssn-rlc"));
      const QVariantMap rlcResult =
          adapter.run(QStringLiteral("PF"), QStringLiteral("slack-piline-load"),
                      rlcConfiguration);
      const QVariantMap referenceResult =
          adapter.run(QStringLiteral("PF"), QStringLiteral("slack-piline-load"),
                      referenceConfiguration);
      const QVariantList rlcVoltages =
          rlcResult.value(QStringLiteral("voltagePu")).toList();
      const QVariantList referenceVoltages =
          referenceResult.value(QStringLiteral("voltagePu")).toList();
      if (!rlcResult.value(QStringLiteral("converged")).toBool() ||
          !referenceResult.value(QStringLiteral("converged")).toBool() ||
          rlcVoltages.size() != 2 || referenceVoltages.size() != 2)
        throw std::runtime_error(
            "Series RLC PF equivalent did not converge for the test case.");
      double maximumVoltageError = 0.0;
      for (qsizetype bus = 0; bus < rlcVoltages.size(); ++bus) {
        const double actual = rlcVoltages.at(bus).toDouble();
        const double expected = referenceVoltages.at(bus).toDouble();
        if (!std::isfinite(actual) || !std::isfinite(expected))
          throw std::runtime_error(
              "Series RLC PF equivalent produced a non-finite voltage.");
        maximumVoltageError =
            std::max(maximumVoltageError, std::abs(actual - expected));
      }
      if (maximumVoltageError > 1e-9)
        throw std::runtime_error(
            "Series RLC PF result differs from its frequency-equivalent "
            "series impedance.");
    }
    QVariantMap invalidConfiguration =
        makeConfiguration(50.0, 0.5, 0.01, 0.0, QStringLiteral("ssn-rlc"));
    bool zeroCapacitanceRejected = false;
    try {
      (void)adapter.run(QStringLiteral("PF"),
                        QStringLiteral("slack-piline-load"),
                        invalidConfiguration);
    } catch (const std::invalid_argument &) {
      zeroCapacitanceRejected = true;
    }
    if (!zeroCapacitanceRejected)
      throw std::runtime_error(
          "Series RLC PF accepted a zero series-capacitance value.");
    QVariantMap noCurrentSource =
        makeConfiguration(50.0, 0.5, 0.01, 0.0005, QStringLiteral("ssn-rlc"));
    noCurrentSource.remove(QStringLiteral("loads"));
    const QVariantMap sourceBaseline =
        DpsimNetworkRunner{}.run(QStringLiteral("PF"), noCurrentSource);
    QVariantMap singleCurrentSource = noCurrentSource;
    singleCurrentSource.insert(
        QStringLiteral("currentSources"),
        QVariantList{QVariantMap{
            {QStringLiteral("id"), QStringLiteral("current_source")},
            {QStringLiteral("bus"), QStringLiteral("bus2")},
            {QStringLiteral("activePowerKw"), 10.0},
            {QStringLiteral("reactivePowerKvar"), 0.0}}});
    const QVariantMap sourceResult =
        DpsimNetworkRunner{}.run(QStringLiteral("PF"), singleCurrentSource);
    const QVariantList basePowers =
        sourceBaseline.value(QStringLiteral("activePowerMw")).toList();
    const QVariantList sourcePowers =
        sourceResult.value(QStringLiteral("activePowerMw")).toList();
    if (!sourceBaseline.value(QStringLiteral("converged")).toBool() ||
        !sourceResult.value(QStringLiteral("converged")).toBool() ||
        basePowers.size() != 2 || sourcePowers.size() != 2)
      throw std::runtime_error(
          "Current-source PF verification did not converge.");
    const double slackPowerChange =
        sourcePowers.first().toDouble() - basePowers.first().toDouble();
    // A positive source is an injection, so the slack generation must fall
    // by the injected 10 kW rather than rise by it.
    if (std::abs(slackPowerChange + 0.01) > 1e-6)
      throw std::runtime_error(
          QStringLiteral("PF must account for each current source exactly once "
                         "(slack change %1 MW; expected -0.01 MW).")
              .arg(slackPowerChange, 0, 'g', 12)
              .toStdString());
    QTextStream(stdout)
        << "Series RLC PF mapping: capacitive and inductive net reactance at "
           "50/60 Hz matches the equivalent series impedance; invalid "
           "capacitance rejected; current-source active power is counted "
           "once.\n";
    return EXIT_SUCCESS;
  } catch (const std::exception &error) {
    std::cerr << "Series RLC PF verification failed: " << error.what() << '\n';
    return EXIT_FAILURE;
  }
}

std::optional<int> verifyDpsimSimulationCommands(const QStringList &arguments) {
  if (const auto gfmResult = verifyDpsimGfmStabilityCommands(arguments);
      gfmResult.has_value())
    return gfmResult;
  return verifyDpsimNetworkBenchmarkCommands(arguments);
}
