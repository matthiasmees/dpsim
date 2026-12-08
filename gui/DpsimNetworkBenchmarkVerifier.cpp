// SPDX-License-Identifier: MPL-2.0

#include "DpsimNetworkBenchmarkVerifier.h"

#include "DpsimCanvasNetworkAdapter.h"
#include "DpsimNetworkRunner.h"
#include "SimulationAdapter.h"

#include <QPair>
#include <QVariant>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <limits>
#include <optional>
#include <stdexcept>
#include <tuple>
#include <utility>

std::optional<int>
verifyDpsimNetworkBenchmarkCommands(const QStringList &arguments) {
  if (arguments.contains(QStringLiteral("--verify-ieee9-ssn-dynamic"))) {
    DpsimSimulationAdapter adapter;
    try {
      QVariantMap configuration;
      for (const QVariant &value : adapter.templates()) {
        const QVariantMap entry = value.toMap();
        if (entry.value(QStringLiteral("id")).toString() ==
            QStringLiteral("ieee9-pf")) {
          configuration =
              entry.value(QStringLiteral("initialConfiguration")).toMap();
          break;
        }
      }
      if (configuration.isEmpty())
        throw std::runtime_error(
            "Could not load built-in IEEE9 configuration.");
      configuration.insert(QStringLiteral("timeStepSeconds"), 1e-4);
      configuration.insert(QStringLiteral("simulationTimeSeconds"), 0.05);
      const QVariantMap pf = adapter.run(
          QStringLiteral("PF"), QStringLiteral("ieee9-pf"), configuration);
      if (pf.value(QStringLiteral("voltagePu")).toList().size() != 9)
        throw std::runtime_error("IEEE9 PF run omitted its nine bus voltages.");
      for (const QString &mode :
           {QStringLiteral("DP"), QStringLiteral("EMT")}) {
        const QVariantMap result =
            adapter.run(mode, QStringLiteral("ieee9-pf"), configuration);
        const QVariantList series =
            result.value(QStringLiteral("plotSeries")).toList();
        if (result.value(QStringLiteral("rawSampleCount")).toLongLong() < 2 ||
            series.isEmpty())
          throw std::runtime_error(
              (QStringLiteral("IEEE9 ") + mode +
               QStringLiteral(" SSN run omitted dynamic results."))
                  .toStdString());
        bool hasVoltagePu = false;
        bool hasVoltageSi = false;
        bool hasCurrentSi = false;
        bool hasMeasuredActivePower = false;
        bool hasMeasuredReactivePower = false;
        for (const QVariant &entry : series) {
          const QVariantMap signal = entry.toMap();
          const QString signalName =
              signal.value(QStringLiteral("name")).toString();
          const QVariantList times =
              signal.value(QStringLiteral("times")).toList();
          const QVariantList values =
              signal.value(QStringLiteral("values")).toList();
          if (times.size() != values.size() || values.size() < 2)
            continue;
          const bool finiteValues = std::all_of(
              values.cbegin(), values.cend(), [](const QVariant &value) {
                return std::isfinite(value.toDouble());
              });
          if (!finiteValues)
            continue;
          hasVoltagePu =
              hasVoltagePu ||
              signalName.startsWith(QStringLiteral("Voltage RMS · pu · "));
          hasVoltageSi =
              hasVoltageSi ||
              signalName.startsWith(QStringLiteral("Voltage RMS · V · "));
          hasCurrentSi =
              hasCurrentSi ||
              signalName.startsWith(QStringLiteral("Current RMS · A · "));
          hasMeasuredActivePower =
              hasMeasuredActivePower ||
              signalName.startsWith(QStringLiteral("Measured active power · "));
          hasMeasuredReactivePower =
              hasMeasuredReactivePower || signalName.startsWith(QStringLiteral(
                                              "Measured reactive power · "));
        }
        if (!hasVoltagePu || !hasVoltageSi || !hasCurrentSi ||
            !hasMeasuredActivePower || !hasMeasuredReactivePower)
          throw std::runtime_error(
              (QStringLiteral("IEEE9 ") + mode +
               QStringLiteral(" SSN logs are missing finite pu/SI RMS voltage, "
                              "RMS current, or measured P/Q signals."))
                  .toStdString());
        std::cout << "IEEE9 " << mode.toStdString() << " SSN run: "
                  << result.value(QStringLiteral("rawSampleCount")).toLongLong()
                  << " samples\n";
      }
      return EXIT_SUCCESS;
    } catch (const std::exception &error) {
      std::cerr << "IEEE9 SSN dynamic verification failed: " << error.what()
                << '\n';
      return EXIT_FAILURE;
    }
  }
  if (arguments.contains(QStringLiteral("--verify-network-sp-benchmarks"))) {
    DpsimSimulationAdapter adapter;
    try {
      for (const QString &templateId :
           {QStringLiteral("ieee9-pf"), QStringLiteral("ieee39"),
            QStringLiteral("ieee118")}) {
        QVariantMap configuration;
        for (const QVariant &value : adapter.templates()) {
          const QVariantMap entry = value.toMap();
          if (entry.value(QStringLiteral("id")).toString() == templateId) {
            if (!entry.value(QStringLiteral("modes"))
                     .toStringList()
                     .contains(QStringLiteral("SP")))
              throw std::runtime_error(
                  (templateId + QStringLiteral(" does not advertise SP mode."))
                      .toStdString());
            configuration =
                entry.value(QStringLiteral("initialConfiguration")).toMap();
            break;
          }
        }
        if (configuration.isEmpty())
          throw std::runtime_error(("Could not load benchmark configuration: " +
                                    templateId.toStdString())
                                       .c_str());
        configuration.insert(QStringLiteral("timeStepSeconds"), 1e-4);
        configuration.insert(QStringLiteral("simulationTimeSeconds"), 1e-4);
        const QVariantMap result =
            adapter.run(QStringLiteral("SP"), templateId, configuration);
        const QVariantList voltagePu =
            result.value(QStringLiteral("voltagePu")).toList();
        const QString busListKey = templateId == QStringLiteral("ieee9-pf")
                                       ? QStringLiteral("layoutBuses")
                                       : QStringLiteral("buses");
        const QVariantList buses = configuration.value(busListKey).toList();
        if (result.value(QStringLiteral("mode")).toString() !=
                QStringLiteral("SP") ||
            !result.value(QStringLiteral("converged")).toBool() ||
            voltagePu.size() != buses.size())
          throw std::runtime_error(
              (QStringLiteral("%1 SP run returned incomplete bus voltages "
                              "(mode=%2, converged=%3, buses=%4, results=%5).")
                   .arg(templateId,
                        result.value(QStringLiteral("mode")).toString())
                   .arg(result.value(QStringLiteral("converged")).toBool())
                   .arg(buses.size())
                   .arg(voltagePu.size()))
                  .toStdString());
        for (qsizetype i = 0; i < voltagePu.size(); ++i) {
          const double pu = voltagePu[i].toDouble();
          if (!std::isfinite(pu) || pu <= 0.0 || pu > 2.0)
            throw std::runtime_error(
                (templateId +
                 QStringLiteral(" SP run returned invalid voltage %1 pu at "
                                "bus '%2'.")
                     .arg(pu, 0, 'g', 8)
                     .arg(buses[i]
                              .toMap()
                              .value(
                                  QStringLiteral("name"),
                                  buses[i].toMap().value(QStringLiteral("id")))
                              .toString()))
                    .toStdString());
        }
        std::cout << templateId.toStdString()
                  << " SP SSN topology check: " << buses.size()
                  << " bus magnitudes in range\n";
      }
      return EXIT_SUCCESS;
    } catch (const std::exception &error) {
      std::cerr << "SP network benchmark verification failed: " << error.what()
                << '\n';
      return EXIT_FAILURE;
    }
  }
  const bool verifyNetworkBenchmarks =
      arguments.contains(QStringLiteral("--verify-network-benchmarks"));
  const bool skipGfmBenchmarks =
      arguments.contains(QStringLiteral("--skip-gfm"));
  if (verifyNetworkBenchmarks) {
    DpsimSimulationAdapter adapter;
    try {
      const auto verifyBoundedPlotSamples = [](const QVariantMap &result,
                                               const QString &templateId,
                                               const QString &mode) {
        if (mode == QStringLiteral("PF"))
          return;
        const qsizetype rawCount =
            result.value(QStringLiteral("rawSampleCount")).toLongLong();
        const QVariantList series =
            result.value(QStringLiteral("plotSeries")).toList();
        bool hasMeasuredActivePower = false;
        bool hasMeasuredReactivePower = false;
        if (rawCount < 2 || series.isEmpty())
          throw std::runtime_error(
              (templateId + QLatin1Char(' ') + mode +
               QStringLiteral(" omitted raw sample metadata or plot signals."))
                  .toStdString());
        for (const QVariant &entry : series) {
          const QVariantMap signal = entry.toMap();
          const QString signalName =
              signal.value(QStringLiteral("name")).toString();
          hasMeasuredActivePower =
              hasMeasuredActivePower ||
              signalName.startsWith(QStringLiteral("Measured active power · "));
          hasMeasuredReactivePower =
              hasMeasuredReactivePower || signalName.startsWith(QStringLiteral(
                                              "Measured reactive power · "));
          const QVariantList times =
              signal.value(QStringLiteral("times")).toList();
          const QVariantList values =
              signal.value(QStringLiteral("values")).toList();
          const qsizetype signalRawCount =
              signal.value(QStringLiteral("rawSampleCount")).toLongLong();
          if (times.size() != values.size() || values.size() > 2000 ||
              signalRawCount < values.size() || signalRawCount > rawCount ||
              (signalRawCount > 2000 && values.size() < 2))
            throw std::runtime_error(
                (templateId + QLatin1Char(' ') + mode +
                 QStringLiteral(" returned malformed or unbounded display "
                                "samples for signal '%1'.")
                     .arg(signal.value(QStringLiteral("name")).toString()))
                    .toStdString());
        }
        if ((templateId == QStringLiteral("ieee39") ||
             templateId == QStringLiteral("ieee118")) &&
            (!hasMeasuredActivePower || !hasMeasuredReactivePower))
          throw std::runtime_error(
              (templateId + QLatin1Char(' ') + mode +
               QStringLiteral(" did not expose measured active and reactive "
                              "power signals."))
                  .toStdString());
      };
      const auto transformerResistanceCase = [](double resistance) {
        return QVariantMap{
            {QStringLiteral("sourceBus"), QStringLiteral("primary")},
            {QStringLiteral("sourceVoltageKv"), 0.4},
            {QStringLiteral("frequencyHz"), 50.0},
            {QStringLiteral("timeStepSeconds"), 5e-5},
            {QStringLiteral("simulationTimeSeconds"), 0.1},
            {QStringLiteral("plotBus"), QStringLiteral("secondary")},
            {QStringLiteral("buses"),
             QVariantList{
                 QVariantMap{{QStringLiteral("id"), QStringLiteral("primary")},
                             {QStringLiteral("name"), QStringLiteral("Grid")},
                             {QStringLiteral("nominalVoltageV"), 400.0}},
                 QVariantMap{
                     {QStringLiteral("id"), QStringLiteral("secondary")},
                     {QStringLiteral("name"), QStringLiteral("Secondary")},
                     {QStringLiteral("nominalVoltageV"), 230.0}}}},
            {QStringLiteral("transformers"),
             QVariantList{QVariantMap{
                 {QStringLiteral("id"), QStringLiteral("test_transformer")},
                 {QStringLiteral("from"), QStringLiteral("primary")},
                 {QStringLiteral("to"), QStringLiteral("secondary")},
                 {QStringLiteral("modelKind"),
                  QStringLiteral("ssn-transformer")},
                 {QStringLiteral("nominalVoltagePrimaryV"), 400.0},
                 {QStringLiteral("nominalVoltageSecondaryV"), 230.0},
                 {QStringLiteral("ratedPowerVA"), 50000.0},
                 {QStringLiteral("ratioAbs"), 400.0 / 230.0},
                 {QStringLiteral("resistanceOhm"), resistance},
                 {QStringLiteral("inductanceH"), 2e-4},
                 {QStringLiteral("noLoadCurrentPu"), 0.01},
                 {QStringLiteral("noLoadLossPu"), 0.001}}}},
            {QStringLiteral("loads"),
             QVariantList{QVariantMap{
                 {QStringLiteral("id"), QStringLiteral("test_load")},
                 {QStringLiteral("bus"), QStringLiteral("secondary")},
                 {QStringLiteral("modelKind"),
                  QStringLiteral("ssn-impedance-load")},
                 {QStringLiteral("activePowerKw"), 30.0},
                 {QStringLiteral("reactivePowerKvar"), 5.0}}}}};
      };
      const auto secondaryVoltageTail = [](const QVariantMap &result,
                                           const QString &signalName) {
        const QVariantList series =
            result.value(QStringLiteral("plotSeries")).toList();
        const auto found = std::find_if(
            series.cbegin(), series.cend(),
            [&signalName](const QVariant &entry) {
              return entry.toMap().value(QStringLiteral("name")).toString() ==
                     signalName;
            });
        if (found == series.cend()) {
          QStringList availableNames;
          for (const QVariant &entry : series)
            availableNames
                << entry.toMap().value(QStringLiteral("name")).toString();
          throw std::runtime_error(
              (QStringLiteral("Transformer loss regression omitted the "
                              "secondary voltage trace '%1'. Available: %2")
                   .arg(signalName, availableNames.join(QStringLiteral(" | "))))
                  .toStdString());
        }
        const QVariantList values =
            found->toMap().value(QStringLiteral("values")).toList();
        if (values.size() < 10)
          throw std::runtime_error(
              (QStringLiteral("Transformer loss regression returned only %1 "
                              "secondary-voltage samples for %2.")
                   .arg(values.size())
                   .arg(signalName))
                  .toStdString());
        const qsizetype start = values.size() * 3 / 4;
        double sum = 0.0;
        for (qsizetype i = start; i < values.size(); ++i)
          sum += values[i].toDouble();
        return sum / static_cast<double>(values.size() - start);
      };
      for (const QString &mode :
           {QStringLiteral("DP"), QStringLiteral("EMT")}) {
        const QVariantMap lowResistance =
            adapter.run(mode, QStringLiteral("slack-piline-load"),
                        transformerResistanceCase(1e-5));
        const QVariantMap finiteResistance =
            adapter.run(mode, QStringLiteral("slack-piline-load"),
                        transformerResistanceCase(0.5));
        const QString voltageSignalName =
            QStringLiteral("Voltage RMS · pu · Node 2");
        const double lowVoltage =
            secondaryVoltageTail(lowResistance, voltageSignalName);
        const double lossyVoltage =
            secondaryVoltageTail(finiteResistance, voltageSignalName);
        const double responseThreshold = 1e-3;
        if (!std::isfinite(lowVoltage) || !std::isfinite(lossyVoltage) ||
            std::abs(lowVoltage - lossyVoltage) < responseThreshold)
          throw std::runtime_error(
              (mode +
               QStringLiteral(" SSN transformer ignored its series "
                              "resistance (secondary-voltage delta=%1 %2).")
                   .arg(std::abs(lowVoltage - lossyVoltage), 0, 'g', 8)
                   .arg(mode == QStringLiteral("EMT") ? QStringLiteral("pu")
                                                      : QStringLiteral("V")))
                  .toStdString());
        std::cout << mode.toStdString()
                  << " SSN transformer series-resistance response: secondary "
                     "three-phase RMS voltage "
                  << lowVoltage << " -> " << lossyVoltage << " pu\n";
      }
      const auto strongestLoadStepVoltageResponse =
          [](const QVariantMap &baseline, const QVariantMap &stepped) {
            double strongestRelativeDelta = 0.0;
            double strongestBeforeDelta = 0.0;
            QString strongestSignal;
            const auto seriesByName = [](const QVariantMap &result) {
              QMap<QString, QVariantMap> indexed;
              for (const QVariant &entry :
                   result.value(QStringLiteral("plotSeries")).toList()) {
                const QVariantMap signal = entry.toMap();
                const QString name =
                    signal.value(QStringLiteral("name")).toString();
                const bool isVoltageMagnitude =
                    name.contains(QStringLiteral("Voltage")) &&
                    (name.contains(QStringLiteral("magnitude"),
                                   Qt::CaseInsensitive) ||
                     name.contains(QStringLiteral("RMS"), Qt::CaseInsensitive));
                if (isVoltageMagnitude)
                  indexed.insert(name, signal);
              }
              return indexed;
            };
            const QMap<QString, QVariantMap> baselineVoltageSeries =
                seriesByName(baseline);
            const QMap<QString, QVariantMap> eventVoltageSeries =
                seriesByName(stepped);
            for (auto it = eventVoltageSeries.cbegin();
                 it != eventVoltageSeries.cend(); ++it) {
              const auto reference = baselineVoltageSeries.constFind(it.key());
              if (reference == baselineVoltageSeries.cend())
                continue;
              const QVariantList eventTimes =
                  it.value().value(QStringLiteral("times")).toList();
              const QVariantList eventValues =
                  it.value().value(QStringLiteral("values")).toList();
              const QVariantList baseTimes =
                  reference.value().value(QStringLiteral("times")).toList();
              const QVariantList baseValues =
                  reference.value().value(QStringLiteral("values")).toList();
              const qsizetype count =
                  qMin(qMin(eventTimes.size(), eventValues.size()),
                       qMin(baseTimes.size(), baseValues.size()));
              double eventBefore = 0.0, baseBefore = 0.0;
              double eventAfter = 0.0, baseAfter = 0.0;
              qsizetype beforeSamples = 0, afterSamples = 0;
              for (qsizetype i = 0; i < count; ++i) {
                const double eventTime = eventTimes[i].toDouble();
                const double baseTime = baseTimes[i].toDouble();
                if (!std::isfinite(eventTime) || !std::isfinite(baseTime) ||
                    std::abs(eventTime - baseTime) > 1e-9)
                  continue;
                const double steppedValue = eventValues[i].toDouble();
                const double baselineValue = baseValues[i].toDouble();
                if (!std::isfinite(steppedValue) ||
                    !std::isfinite(baselineValue))
                  continue;
                if (eventTime >= 0.01 && eventTime < 0.045) {
                  eventBefore += steppedValue;
                  baseBefore += baselineValue;
                  ++beforeSamples;
                } else if (eventTime >= 0.055 && eventTime < 0.095) {
                  eventAfter += steppedValue;
                  baseAfter += baselineValue;
                  ++afterSamples;
                }
              }
              if (beforeSamples < 20 || afterSamples < 20)
                continue;
              eventBefore /= static_cast<double>(beforeSamples);
              baseBefore /= static_cast<double>(beforeSamples);
              eventAfter /= static_cast<double>(afterSamples);
              baseAfter /= static_cast<double>(afterSamples);
              const double scale =
                  std::max({1.0, std::abs(eventAfter), std::abs(baseAfter)});
              const double beforeDelta =
                  std::abs(eventBefore - baseBefore) / scale;
              const double afterDelta =
                  std::abs(eventAfter - baseAfter) / scale;
              if (afterDelta > strongestRelativeDelta) {
                strongestRelativeDelta = afterDelta;
                strongestBeforeDelta = beforeDelta;
                strongestSignal = it.key();
              }
            }
            return QVariantMap{
                {QStringLiteral("relativeDelta"), strongestRelativeDelta},
                {QStringLiteral("beforeRelativeDelta"), strongestBeforeDelta},
                {QStringLiteral("signal"), strongestSignal}};
          };
      for (const QString &templateId :
           {QStringLiteral("ieee39"), QStringLiteral("ieee118")}) {
        QVariantMap configuration;
        for (const QVariant &value : adapter.templates()) {
          const QVariantMap entry = value.toMap();
          if (entry.value(QStringLiteral("id")).toString() == templateId) {
            configuration =
                entry.value(QStringLiteral("initialConfiguration")).toMap();
            break;
          }
        }
        if (configuration.isEmpty())
          throw std::runtime_error(("Could not load benchmark configuration: " +
                                    templateId.toStdString())
                                       .c_str());
        configuration.insert(QStringLiteral("timeStepSeconds"), 5e-5);
        configuration.insert(QStringLiteral("simulationTimeSeconds"), 0.01);
        if (!skipGfmBenchmarks && templateId == QStringLiteral("ieee39")) {
          const QString sourceBus =
              configuration.value(QStringLiteral("sourceBus")).toString();
          QString gfmBus;
          for (const QVariant &busValue :
               configuration.value(QStringLiteral("buses")).toList()) {
            const QString busId =
                busValue.toMap().value(QStringLiteral("id")).toString();
            if (busId != sourceBus) {
              gfmBus = busId;
              break;
            }
          }
          QVariantMap dpGfmEventConfiguration = configuration;
          QVariantList generators =
              dpGfmEventConfiguration.value(QStringLiteral("generators"))
                  .toList();
          generators.push_back(QVariantMap{
              {QStringLiteral("id"), QStringLiteral("verify_gfm")},
              {QStringLiteral("bus"), gfmBus},
              {QStringLiteral("ratedPowerVA"), 500e6},
              {QStringLiteral("activePowerW"), 100000.0},
              {QStringLiteral("reactivePowerVar"), 0.0},
              {QStringLiteral("voltageV"), 345000.0},
              {QStringLiteral("modelKind"), QStringLiteral("ssn-gfm")}});
          dpGfmEventConfiguration.insert(QStringLiteral("generators"),
                                         generators);
          QString gfmBusDisplayName = QStringLiteral("Bus");
          for (const QVariant &busValue :
               configuration.value(QStringLiteral("buses")).toList()) {
            const QVariantMap bus = busValue.toMap();
            if (bus.value(QStringLiteral("id")).toString() != gfmBus)
              continue;
            gfmBusDisplayName =
                bus.value(QStringLiteral("name"), QStringLiteral("Bus"))
                    .toString();
            if (gfmBusDisplayName.isEmpty())
              gfmBusDisplayName = QStringLiteral("Bus");
            break;
          }
          const QString dpGfmDisplayName = QStringLiteral("Generator %1 at %2")
                                               .arg(generators.size())
                                               .arg(gfmBusDisplayName);
          const QString dpGfmActivePowerName =
              QStringLiteral("Measured active power · %1")
                  .arg(dpGfmDisplayName);
          const QString dpGfmReactivePowerName =
              QStringLiteral("Measured reactive power · %1")
                  .arg(dpGfmDisplayName);
          dpGfmEventConfiguration.insert(
              QStringLiteral("simulationTimeSeconds"), 0.2);
          dpGfmEventConfiguration.insert(QStringLiteral("timeStepSeconds"),
                                         5e-6);
          QVariantMap dpGfmBaselineConfiguration = dpGfmEventConfiguration;
          dpGfmBaselineConfiguration.insert(QStringLiteral("events"),
                                            QVariantList{});
          const QVariantMap dpGfmBaselineResult = adapter.run(
              QStringLiteral("DP"), templateId, dpGfmBaselineConfiguration);
          dpGfmEventConfiguration.insert(
              QStringLiteral("events"),
              QVariantList{
                  QVariantMap{
                      {QStringLiteral("type"), QStringLiteral("setpoint")},
                      {QStringLiteral("target"), QStringLiteral("verify_gfm")},
                      {QStringLiteral("parameter"),
                       QStringLiteral("activePowerW")},
                      {QStringLiteral("value"), 200000.0},
                      {QStringLiteral("timeSeconds"), 0.05}},
                  QVariantMap{
                      {QStringLiteral("type"), QStringLiteral("setpoint")},
                      {QStringLiteral("target"), QStringLiteral("verify_gfm")},
                      {QStringLiteral("parameter"),
                       QStringLiteral("reactivePowerVar")},
                      {QStringLiteral("value"), 100000.0},
                      {QStringLiteral("timeSeconds"), 0.08}}});
          QVariantMap dpGfmEventResult;
          try {
            dpGfmEventResult = adapter.run(QStringLiteral("DP"), templateId,
                                           dpGfmEventConfiguration);
          } catch (const std::exception &error) {
            throw std::runtime_error(
                (QStringLiteral("DP GFM setpoint event run failed: ") +
                 QString::fromUtf8(error.what()))
                    .toStdString());
          }
          const QVariantList dpGfmSeries =
              dpGfmEventResult.value(QStringLiteral("plotSeries")).toList();
          const QVariantList dpGfmBaselineSeries =
              dpGfmBaselineResult.value(QStringLiteral("plotSeries")).toList();
          const auto dpGfmPower = std::find_if(
              dpGfmSeries.cbegin(), dpGfmSeries.cend(),
              [&dpGfmActivePowerName](const QVariant &v) {
                return v.toMap().value(QStringLiteral("name")).toString() ==
                       dpGfmActivePowerName;
              });
          const auto findPowerSeries = [](const QVariantList &series,
                                          const QString &name) {
            return std::find_if(series.cbegin(), series.cend(),
                                [&name](const QVariant &entry) {
                                  return entry.toMap()
                                             .value(QStringLiteral("name"))
                                             .toString() == name;
                                });
          };
          const auto dpGfmReactive =
              findPowerSeries(dpGfmSeries, dpGfmReactivePowerName);
          const auto dpGfmBaselinePower =
              findPowerSeries(dpGfmBaselineSeries, dpGfmActivePowerName);
          const auto dpGfmBaselineReactive =
              findPowerSeries(dpGfmBaselineSeries, dpGfmReactivePowerName);
          if (dpGfmPower == dpGfmSeries.cend() ||
              dpGfmReactive == dpGfmSeries.cend() ||
              dpGfmBaselinePower == dpGfmBaselineSeries.cend() ||
              dpGfmBaselineReactive == dpGfmBaselineSeries.cend())
            throw std::runtime_error("The DP GFM setpoint regression omitted "
                                     "P/Q baseline or event traces.");
          const auto tailMean = [](const QVariant &series) {
            const QVariantMap map = series.toMap();
            const QVariantList times =
                map.value(QStringLiteral("times")).toList();
            const QVariantList values =
                map.value(QStringLiteral("values")).toList();
            const qsizetype count = std::min(times.size(), values.size());
            double total = 0.0;
            qsizetype samples = 0;
            for (qsizetype i = 0; i < count; ++i) {
              const double time = times[i].toDouble();
              if (time < 0.15 || time > 0.19)
                continue;
              const double value = values[i].toDouble();
              if (!std::isfinite(time) || !std::isfinite(value))
                return std::pair<double, qsizetype>{
                    std::numeric_limits<double>::quiet_NaN(), 0};
              total += value;
              ++samples;
            }
            return std::pair<double, qsizetype>{
                samples ? total / static_cast<double>(samples) : 0.0, samples};
          };
          const auto baselineP = tailMean(*dpGfmBaselinePower);
          const auto eventP = tailMean(*dpGfmPower);
          const auto baselineQ = tailMean(*dpGfmBaselineReactive);
          const auto eventQ = tailMean(*dpGfmReactive);
          if (baselineP.second < 100 || eventP.second < 100 ||
              baselineQ.second < 100 || eventQ.second < 100 ||
              !std::isfinite(baselineP.first) || !std::isfinite(eventP.first) ||
              !std::isfinite(baselineQ.first) || !std::isfinite(eventQ.first) ||
              std::abs(eventP.first) > 1e9 || std::abs(eventQ.first) > 1e9 ||
              eventP.first - baselineP.first < 1000.0 ||
              std::abs(eventQ.first - baselineQ.first) < 1000.0)
            throw std::runtime_error(
                (QStringLiteral(
                     "The DP SSN GFM P/Q regression failed (P "
                     "baseline/event=%1/%2 W, Q baseline/event=%3/%4 var, "
                     "samples=%5/%6/%7/%8).")
                     .arg(baselineP.first, 0, 'g', 8)
                     .arg(eventP.first, 0, 'g', 8)
                     .arg(baselineQ.first, 0, 'g', 8)
                     .arg(eventQ.first, 0, 'g', 8)
                     .arg(baselineP.second)
                     .arg(eventP.second)
                     .arg(baselineQ.second)
                     .arg(eventQ.second) +
                 QStringLiteral("; ΔP=%1 W, ΔQ=%2 var")
                     .arg(eventP.first - baselineP.first, 0, 'g', 8)
                     .arg(eventQ.first - baselineQ.first, 0, 'g', 8))
                    .toStdString());
          std::cout << "ieee39 DP SSN GFM 0.15–0.19 s mean response: ΔP="
                    << eventP.first - baselineP.first
                    << " W, ΔQ=" << eventQ.first - baselineQ.first
                    << " var; baseline P/Q=" << baselineP.first << "/"
                    << baselineQ.first << ", stepped P/Q=" << eventP.first
                    << "/" << eventQ.first << "\n";
        }
        QVariantMap powerFlowBaseline;
        for (const QString &mode : {QStringLiteral("PF"), QStringLiteral("DP"),
                                    QStringLiteral("EMT")}) {
          const QVariantMap result =
              adapter.run(mode, templateId, configuration);
          const bool hasResults =
              mode == QStringLiteral("PF")
                  ? !result.value(QStringLiteral("voltagePu"))
                         .toList()
                         .isEmpty()
                  : !result.value(QStringLiteral("plotSeries"))
                         .toList()
                         .isEmpty();
          if (!hasResults)
            throw std::runtime_error((templateId + QLatin1Char(' ') + mode +
                                      QStringLiteral(" returned no plot data."))
                                         .toStdString());
          verifyBoundedPlotSamples(result, templateId, mode);
          if (mode == QStringLiteral("PF"))
            powerFlowBaseline = result;
          std::cout
              << templateId.toStdString() << ' ' << mode.toStdString() << ": "
              << result.value(QStringLiteral("sampleCount")).toInt()
              << " samples, "
              << result.value(QStringLiteral("plotSeries")).toList().size()
              << " time-series signals\n";
        }
        QVariantList loadsForEvents =
            configuration.value(QStringLiteral("loads")).toList();
        if (loadsForEvents.isEmpty())
          throw std::runtime_error(
              (templateId + QStringLiteral(" has no load for the scheduled "
                                           "event test"))
                  .toStdString());
        const QVariantMap eventLoad = loadsForEvents.first().toMap();
        QVariantMap baselineEmtConfiguration = configuration;
        baselineEmtConfiguration.insert(QStringLiteral("simulationTimeSeconds"),
                                        0.1);
        baselineEmtConfiguration.remove(QStringLiteral("events"));
        const QVariantMap baselineEmtResult = adapter.run(
            QStringLiteral("EMT"), templateId, baselineEmtConfiguration);
        QVariantMap eventConfiguration = configuration;
        eventConfiguration.insert(QStringLiteral("simulationTimeSeconds"), 0.1);
        eventConfiguration.insert(
            QStringLiteral("events"),
            QVariantList{QVariantMap{
                {QStringLiteral("type"), QStringLiteral("load-step")},
                {QStringLiteral("target"),
                 eventLoad.value(QStringLiteral("id"))},
                {QStringLiteral("timeSeconds"), 0.05},
                {QStringLiteral("parameter"), QStringLiteral("activePowerW")},
                {QStringLiteral("value"),
                 eventLoad.value(QStringLiteral("activePowerKw")).toDouble() *
                     1500.0}}});
        const QVariantMap eventResult =
            adapter.run(QStringLiteral("EMT"), templateId, eventConfiguration);
        verifyBoundedPlotSamples(eventResult, templateId,
                                 QStringLiteral("EMT"));
        const QVariantList eventTimes =
            eventResult.value(QStringLiteral("time")).toList();
        const QVariantList eventPower =
            eventResult.value(QStringLiteral("activePower")).toList();
        if (eventTimes.size() != eventPower.size() || eventTimes.size() < 1500)
          throw std::runtime_error(
              (templateId +
               QStringLiteral(" scheduled load step returned too few samples"))
                  .toStdString());
        qsizetype beforeEvent = 0;
        qsizetype afterEvent = eventPower.size() - 1;
        for (qsizetype i = 0; i < eventTimes.size(); ++i) {
          if (eventTimes[i].toDouble() < 0.045)
            beforeEvent = i;
          if (eventTimes[i].toDouble() < 0.095)
            afterEvent = i;
        }
        if (std::abs(eventPower[afterEvent].toDouble() -
                     eventPower[beforeEvent].toDouble()) < 0.01)
          throw std::runtime_error(
              (templateId +
               QStringLiteral(" load-step event did not change EMT results"))
                  .toStdString());
        const QVariantList baselinePower =
            baselineEmtResult.value(QStringLiteral("activePower")).toList();
        if (baselinePower.size() != eventPower.size() ||
            std::abs(eventPower[afterEvent].toDouble() -
                     baselinePower[afterEvent].toDouble()) < 0.01)
          throw std::runtime_error(
              (templateId + QStringLiteral(" plotted the same EMT load power "
                                           "with and without a load step"))
                  .toStdString());
        const QVariantList eventSeries =
            eventResult.value(QStringLiteral("plotSeries")).toList();
        const bool hasRmsPu =
            std::any_of(eventSeries.cbegin(), eventSeries.cend(),
                        [](const QVariant &entry) {
                          const QVariantMap map = entry.toMap();
                          return map.value(QStringLiteral("unit")).toString() ==
                                     QStringLiteral("pu") &&
                                 map.value(QStringLiteral("name"))
                                     .toString()
                                     .contains(QStringLiteral("Voltage RMS"));
                        });
        if (!hasRmsPu)
          throw std::runtime_error(
              (templateId +
               QStringLiteral(" EMT plots lack RMS voltage in per unit"))
                  .toStdString());
        const QVariantMap emtVoltageResponse =
            strongestLoadStepVoltageResponse(baselineEmtResult, eventResult);
        const double emtVoltageDelta =
            emtVoltageResponse.value(QStringLiteral("relativeDelta"))
                .toDouble();
        const double emtVoltageBeforeDelta =
            emtVoltageResponse.value(QStringLiteral("beforeRelativeDelta"))
                .toDouble();
        if (emtVoltageDelta < 1e-5 || emtVoltageBeforeDelta > 1e-6)
          throw std::runtime_error(
              (templateId +
               QStringLiteral(" EMT load step did not produce a clean "
                              "bus-voltage response (pre-event Δ=%1 pu, "
                              "post-event Δ=%2 pu, signal=%3).")
                   .arg(emtVoltageBeforeDelta, 0, 'g', 8)
                   .arg(emtVoltageDelta, 0, 'g', 8)
                   .arg(emtVoltageResponse.value(QStringLiteral("signal"))
                            .toString()))
                  .toStdString());
        std::cout << templateId.toStdString()
                  << " EMT load step changed bus voltage "
                  << emtVoltageResponse.value(QStringLiteral("signal"))
                         .toString()
                         .toStdString()
                  << " by " << emtVoltageDelta
                  << " pu relative to its no-event run; pre-event delta="
                  << emtVoltageBeforeDelta << " pu\n";
        QVariantMap baselineDpConfiguration = baselineEmtConfiguration;
        const QVariantMap baselineDpResult = adapter.run(
            QStringLiteral("DP"), templateId, baselineDpConfiguration);
        const QVariantMap dpEventResult =
            adapter.run(QStringLiteral("DP"), templateId, eventConfiguration);
        const QVariantList dpTimes =
            dpEventResult.value(QStringLiteral("time")).toList();
        const QVariantList dpEventPower =
            dpEventResult.value(QStringLiteral("activePower")).toList();
        const QVariantList baselineDpPower =
            baselineDpResult.value(QStringLiteral("activePower")).toList();
        if (dpTimes.size() != dpEventPower.size() ||
            dpEventPower.size() != baselineDpPower.size() ||
            dpEventPower.size() < 1500)
          throw std::runtime_error(
              (templateId + QStringLiteral(" scheduled DP load step returned "
                                           "too few samples"))
                  .toStdString());
        qsizetype dpBeforeEvent = 0;
        qsizetype dpAfterEvent = dpEventPower.size() - 1;
        for (qsizetype i = 0; i < dpTimes.size(); ++i) {
          if (dpTimes[i].toDouble() < 0.045)
            dpBeforeEvent = i;
          if (dpTimes[i].toDouble() < 0.095)
            dpAfterEvent = i;
        }
        if (std::abs(dpEventPower[dpAfterEvent].toDouble() -
                     baselineDpPower[dpAfterEvent].toDouble()) < 0.01 ||
            std::abs(dpEventPower[dpAfterEvent].toDouble() -
                     dpEventPower[dpBeforeEvent].toDouble()) < 0.01)
          throw std::runtime_error(
              (templateId + QStringLiteral(" DP load-step event did not "
                                           "change plotted load power"))
                  .toStdString());
        const QVariantMap dpVoltageResponse =
            strongestLoadStepVoltageResponse(baselineDpResult, dpEventResult);
        const double dpVoltageDelta =
            dpVoltageResponse.value(QStringLiteral("relativeDelta")).toDouble();
        const double dpVoltageBeforeDelta =
            dpVoltageResponse.value(QStringLiteral("beforeRelativeDelta"))
                .toDouble();
        if (dpVoltageDelta < 1e-5 || dpVoltageBeforeDelta > 1e-6)
          throw std::runtime_error(
              (templateId +
               QStringLiteral(
                   " DP load step did not produce a clean bus-voltage response "
                   "(pre-event Δ=%1 pu, post-event Δ=%2 pu, signal=%3).")
                   .arg(dpVoltageBeforeDelta, 0, 'g', 8)
                   .arg(dpVoltageDelta, 0, 'g', 8)
                   .arg(dpVoltageResponse.value(QStringLiteral("signal"))
                            .toString()))
                  .toStdString());
        std::cout << templateId.toStdString()
                  << " DP load step changed bus voltage "
                  << dpVoltageResponse.value(QStringLiteral("signal"))
                         .toString()
                         .toStdString()
                  << " by " << dpVoltageDelta
                  << " pu relative to its no-event run; pre-event delta="
                  << dpVoltageBeforeDelta << " pu\n";
        QVariantMap referenceConfiguration = eventConfiguration;
        QVariantList referenceEvents =
            referenceConfiguration.value(QStringLiteral("events")).toList();
        QVariantMap referenceEvent = referenceEvents.first().toMap();
        referenceEvent.insert(QStringLiteral("type"),
                              QStringLiteral("setpoint"));
        referenceEvent.insert(
            QStringLiteral("value"),
            eventLoad.value(QStringLiteral("activePowerKw")).toDouble() *
                750.0);
        referenceEvents[0] = referenceEvent;
        referenceConfiguration.insert(QStringLiteral("events"),
                                      referenceEvents);
        const QVariantMap referenceResult = adapter.run(
            QStringLiteral("EMT"), templateId, referenceConfiguration);
        const QVariantList referencePower =
            referenceResult.value(QStringLiteral("activePower")).toList();
        if (referencePower.size() != baselinePower.size() ||
            std::abs(referencePower[afterEvent].toDouble() -
                     baselinePower[afterEvent].toDouble()) < 0.01)
          throw std::runtime_error(
              (templateId + QStringLiteral(" setpoint event did not change "
                                           "the plotted EMT load power"))
                  .toStdString());
        std::cout << templateId.toStdString()
                  << " EMT setpoint event changes the plotted load power\n";
        const QVariantList benchmarkLines =
            configuration.value(QStringLiteral("lines")).toList();
        if (benchmarkLines.isEmpty())
          throw std::runtime_error(
              (templateId + QStringLiteral(" has no line for the switch-event "
                                           "verification"))
                  .toStdString());
        const QVariantMap switchedLine = benchmarkLines.first().toMap();
        QVariantMap switchConfiguration = configuration;
        switchConfiguration.insert(QStringLiteral("simulationTimeSeconds"),
                                   0.1);
        switchConfiguration.insert(
            QStringLiteral("switches"),
            QVariantList{QVariantMap{
                {QStringLiteral("id"), QStringLiteral("verification_switch")},
                {QStringLiteral("from"),
                 switchedLine.value(QStringLiteral("from"))},
                {QStringLiteral("to"),
                 switchedLine.value(QStringLiteral("to"))},
                {QStringLiteral("openResistanceOhm"), 1e6},
                {QStringLiteral("closedResistanceOhm"), 100.0},
                {QStringLiteral("closed"), false}}});
        switchConfiguration.remove(QStringLiteral("events"));
        const QVariantMap baselineSwitchResult =
            adapter.run(QStringLiteral("EMT"), templateId, switchConfiguration);
        QVariantMap switchEventConfiguration = switchConfiguration;
        switchEventConfiguration.insert(
            QStringLiteral("events"),
            QVariantList{QVariantMap{
                {QStringLiteral("type"), QStringLiteral("switch")},
                {QStringLiteral("target"),
                 QStringLiteral("verification_switch")},
                {QStringLiteral("timeSeconds"), 0.05},
                {QStringLiteral("parameter"), QStringLiteral("closed")},
                {QStringLiteral("value"), true}}});
        const QVariantMap switchEventResult = adapter.run(
            QStringLiteral("EMT"), templateId, switchEventConfiguration);
        const auto switchCurrentRange = [](const QVariantMap &result) {
          double before = 0.0, after = 0.0;
          bool found = false;
          for (const QVariant &entry :
               result.value(QStringLiteral("plotSeries")).toList()) {
            const QVariantMap signal = entry.toMap();
            if (!signal.value(QStringLiteral("name"))
                     .toString()
                     .startsWith(QStringLiteral("Current RMS · A · Current "
                                                "through Switch ")))
              continue;
            found = true;
            const QVariantList times =
                signal.value(QStringLiteral("times")).toList();
            const QVariantList values =
                signal.value(QStringLiteral("values")).toList();
            for (qsizetype i = 0; i < qMin(times.size(), values.size()); ++i) {
              const double magnitude = std::abs(values[i].toDouble());
              if (times[i].toDouble() < 0.045)
                before = std::max(before, magnitude);
              if (times[i].toDouble() >= 0.055 && times[i].toDouble() < 0.095)
                after = std::max(after, magnitude);
            }
          }
          return QVariantMap{{QStringLiteral("found"), found},
                             {QStringLiteral("before"), before},
                             {QStringLiteral("after"), after}};
        };
        const QVariantMap baselineSwitchCurrent =
            switchCurrentRange(baselineSwitchResult);
        const QVariantMap switchedCurrent =
            switchCurrentRange(switchEventResult);
        if (!baselineSwitchCurrent.value(QStringLiteral("found")).toBool() ||
            !switchedCurrent.value(QStringLiteral("found")).toBool() ||
            switchedCurrent.value(QStringLiteral("after")).toDouble() < 0.01 ||
            baselineSwitchCurrent.value(QStringLiteral("after")).toDouble() >=
                switchedCurrent.value(QStringLiteral("after")).toDouble())
          throw std::runtime_error(
              (templateId +
               QStringLiteral(" switch event did not change the plotted RMS "
                              "switch current (found=%1/%2, before=%3, "
                              "open-after=%4, closed-after=%5)")
                   .arg(baselineSwitchCurrent.value(QStringLiteral("found"))
                            .toBool())
                   .arg(switchedCurrent.value(QStringLiteral("found")).toBool())
                   .arg(baselineSwitchCurrent.value(QStringLiteral("before"))
                            .toDouble(),
                        0, 'g', 8)
                   .arg(baselineSwitchCurrent.value(QStringLiteral("after"))
                            .toDouble(),
                        0, 'g', 8)
                   .arg(switchedCurrent.value(QStringLiteral("after"))
                            .toDouble(),
                        0, 'g', 8))
                  .toStdString());
        std::cout << templateId.toStdString()
                  << " EMT switch close event changed plotted branch current\n";
        const QVariantList baselineVoltages =
            powerFlowBaseline.value(QStringLiteral("voltagePu")).toList();
        const auto assertEditedCaseChangesResults =
            [&adapter, &templateId, &configuration, &baselineVoltages](
                const QString &listKey, const QString &componentKind,
                const QString &componentId, const QString &field,
                double editedValue) {
              QVariantMap edited = configuration;
              QVariantList components = edited.value(listKey).toList();
              for (QVariant &entry : components) {
                QVariantMap component = entry.toMap();
                if (component.value(QStringLiteral("id")).toString() !=
                    componentId)
                  continue;
                component.insert(field, editedValue);
                entry = component;
                edited.insert(listKey, components);
                const QVariantMap editedResult =
                    adapter.run(QStringLiteral("PF"), templateId, edited);
                const QVariantList editedVoltages =
                    editedResult.value(QStringLiteral("voltagePu")).toList();
                bool changed = editedVoltages.size() != baselineVoltages.size();
                for (qsizetype i = 0; !changed && i < editedVoltages.size();
                     ++i) {
                  changed = std::abs(editedVoltages[i].toDouble() -
                                     baselineVoltages[i].toDouble()) > 1e-9;
                }
                if (!changed)
                  throw std::runtime_error(
                      (templateId + QStringLiteral(" ignored edited ") +
                       componentKind + QLatin1Char(' ') + componentId +
                       QStringLiteral(" field ") + field)
                          .toStdString());
                return;
              }
              throw std::runtime_error(
                  (templateId + QStringLiteral(" has no ") + componentKind +
                   QStringLiteral(" ") + componentId)
                      .toStdString());
            };
        QVariantList benchmarkLoads =
            configuration.value(QStringLiteral("loads")).toList();
        if (!benchmarkLoads.isEmpty()) {
          const QVariantMap load = benchmarkLoads.first().toMap();
          assertEditedCaseChangesResults(
              QStringLiteral("loads"), QStringLiteral("load"),
              load.value(QStringLiteral("id")).toString(),
              QStringLiteral("activePowerKw"),
              load.value(QStringLiteral("activePowerKw")).toDouble() * 1.5);
        }
        QVariantList benchmarkGenerators =
            configuration.value(QStringLiteral("generators")).toList();
        if (!benchmarkGenerators.isEmpty()) {
          const QVariantMap generator = benchmarkGenerators.first().toMap();
          assertEditedCaseChangesResults(
              QStringLiteral("generators"), QStringLiteral("generator"),
              generator.value(QStringLiteral("id")).toString(),
              QStringLiteral("activePowerKw"),
              generator.value(QStringLiteral("activePowerKw")).toDouble() +
                  1000.0);
        }
        if (skipGfmBenchmarks) {
          std::cout << templateId.toStdString()
                    << " benchmark edit propagation: loads and generator "
                       "setpoints changed PF results (GFM checks skipped)\n";
          continue;
        }
        QString addedGeneratorBus;
        for (const QVariant &busValue :
             configuration.value(QStringLiteral("buses")).toList()) {
          const QString candidate =
              busValue.toMap().value(QStringLiteral("id")).toString();
          if (candidate ==
              configuration.value(QStringLiteral("sourceBus")).toString())
            continue;
          const bool alreadyHasGenerator = std::any_of(
              benchmarkGenerators.cbegin(), benchmarkGenerators.cend(),
              [&candidate](const QVariant &value) {
                return value.toMap().value(QStringLiteral("bus")).toString() ==
                       candidate;
              });
          if (!alreadyHasGenerator) {
            addedGeneratorBus = candidate;
            break;
          }
        }
        if (addedGeneratorBus.isEmpty())
          throw std::runtime_error(
              (templateId + QStringLiteral(" has no free bus for an added "
                                           "generator test"))
                  .toStdString());
        double addedGeneratorVoltage = 0.0;
        for (const QVariant &busValue :
             configuration.value(QStringLiteral("buses")).toList()) {
          const QVariantMap bus = busValue.toMap();
          if (bus.value(QStringLiteral("id")).toString() == addedGeneratorBus) {
            addedGeneratorVoltage =
                bus.value(QStringLiteral("nominalVoltageV")).toDouble();
            break;
          }
        }
        QVariantMap addedConfiguration = configuration;
        addedConfiguration.insert(QStringLiteral("_mergeExistingNetwork"),
                                  true);
        addedConfiguration.insert(
            QStringLiteral("emt3Components"),
            QVariantList{QVariantMap{
                {QStringLiteral("id"), QStringLiteral("test_added_gfm")},
                {QStringLiteral("kind"), QStringLiteral("ssn-gfm")},
                {QStringLiteral("terminalCount"), 1},
                {QStringLiteral("connections"),
                 QVariantList{addedGeneratorBus}},
                {QStringLiteral("parameters"),
                 QVariantMap{
                     {QStringLiteral("ratedApparentPowerVA"), 500e6},
                     {QStringLiteral("activePowerW"), 25e6},
                     {QStringLiteral("voltageV"), addedGeneratorVoltage},
                     {QStringLiteral("virtualResistanceOhm"), 5.0},
                     {QStringLiteral("virtualReactanceOhm"), 25.0}}}}});
        const QVariantMap translated =
            DpsimCanvasNetworkAdapter::toNetworkConfiguration(
                addedConfiguration);
        const QStringList translationErrors =
            translated.value(QStringLiteral("errors")).toStringList();
        if (!translationErrors.isEmpty())
          throw std::runtime_error(
              translationErrors.join(QLatin1Char('\n')).toStdString());
        addedConfiguration.insert(
            QStringLiteral("_canvasNetworkConfiguration"),
            translated.value(QStringLiteral("configuration")));
        const QVariantList translatedGenerators =
            translated.value(QStringLiteral("configuration"))
                .toMap()
                .value(QStringLiteral("generators"))
                .toList();
        const auto translatedGfm = std::find_if(
            translatedGenerators.cbegin(), translatedGenerators.cend(),
            [](const QVariant &entry) {
              return entry.toMap().value(QStringLiteral("id")).toString() ==
                     QStringLiteral("test_added_gfm");
            });
        if (translatedGfm == translatedGenerators.cend() ||
            translatedGfm->toMap()
                    .value(QStringLiteral("modelKind"))
                    .toString() != QStringLiteral("ssn-gfm") ||
            translatedGfm->toMap()
                    .value(QStringLiteral("modelParameters"))
                    .toMap()
                    .value(QStringLiteral("activePowerW"))
                    .toDouble() != 25e6)
          throw std::runtime_error(
              "Benchmark translation discarded the added GFM model or its "
              "setpoints.");
        QString addedGfmBusName = QStringLiteral("Bus");
        for (const QVariant &busValue :
             configuration.value(QStringLiteral("buses")).toList()) {
          const QVariantMap bus = busValue.toMap();
          if (bus.value(QStringLiteral("id")).toString() != addedGeneratorBus)
            continue;
          addedGfmBusName =
              bus.value(QStringLiteral("name"), QStringLiteral("Bus"))
                  .toString();
          if (addedGfmBusName.isEmpty())
            addedGfmBusName = QStringLiteral("Bus");
          break;
        }
        const qsizetype addedGfmGeneratorNumber =
            std::distance(translatedGenerators.cbegin(), translatedGfm) + 1;
        const QString addedGfmDisplayName = QStringLiteral("Generator %1 at %2")
                                                .arg(addedGfmGeneratorNumber)
                                                .arg(addedGfmBusName);
        const QString addedGfmPowerName =
            QStringLiteral("Measured active power · %1")
                .arg(addedGfmDisplayName);
        const QVariantMap addedResult =
            adapter.run(QStringLiteral("PF"), templateId, addedConfiguration);
        const QVariantList addedVoltages =
            addedResult.value(QStringLiteral("voltagePu")).toList();
        bool addedComponentChangedResults =
            addedVoltages.size() != baselineVoltages.size();
        for (qsizetype i = 0;
             !addedComponentChangedResults && i < addedVoltages.size(); ++i)
          addedComponentChangedResults =
              std::abs(addedVoltages[i].toDouble() -
                       baselineVoltages[i].toDouble()) > 1e-9;
        if (!addedComponentChangedResults)
          throw std::runtime_error(
              (templateId + QStringLiteral(" did not include added GFM in "
                                           "the next PF run"))
                  .toStdString());
        QVariantMap addedDynamicConfiguration = addedConfiguration;
        addedDynamicConfiguration.insert(
            QStringLiteral("simulationTimeSeconds"), 0.1);
        for (const QString &mode :
             {QStringLiteral("DP"), QStringLiteral("EMT")}) {
          QVariantMap modeConfiguration = addedDynamicConfiguration;
          if (mode == QStringLiteral("EMT")) {
            // The GFM delay bandwidth is too high for the benchmark's usual
            // 50 us timestep. Verify the native converter at a timestep that
            // resolves its controller dynamics.
            modeConfiguration.insert(QStringLiteral("timeStepSeconds"), 5e-6);
            modeConfiguration.insert(QStringLiteral("simulationTimeSeconds"),
                                     0.1);
            const QVariantMap dynamicTranslation =
                DpsimCanvasNetworkAdapter::toNetworkConfiguration(
                    modeConfiguration);
            const QStringList dynamicErrors =
                dynamicTranslation.value(QStringLiteral("errors"))
                    .toStringList();
            if (!dynamicErrors.isEmpty())
              throw std::runtime_error(
                  dynamicErrors.join(QLatin1Char('\n')).toStdString());
            modeConfiguration.insert(
                QStringLiteral("_canvasNetworkConfiguration"),
                dynamicTranslation.value(QStringLiteral("configuration")));
          }
          const QVariantMap dynamicResult =
              adapter.run(mode, templateId, modeConfiguration);
          const QVariantList dynamicSeries =
              dynamicResult.value(QStringLiteral("plotSeries")).toList();
          if (mode == QStringLiteral("DP")) {
            const QVariantList baselineSeries =
                baselineDpResult.value(QStringLiteral("plotSeries")).toList();
            double maximumVoltageDifference = 0.0;
            for (const QVariant &entry : dynamicSeries) {
              const QVariantMap series = entry.toMap();
              const QString signalName =
                  series.value(QStringLiteral("name")).toString();
              if (!signalName.startsWith(
                      QStringLiteral("Voltage RMS · pu · Node ")))
                continue;
              const auto baselineSignal =
                  std::find_if(baselineSeries.cbegin(), baselineSeries.cend(),
                               [&signalName](const QVariant &baselineEntry) {
                                 return baselineEntry.toMap()
                                            .value(QStringLiteral("name"))
                                            .toString() == signalName;
                               });
              if (baselineSignal == baselineSeries.cend())
                continue;
              const QVariantList values =
                  series.value(QStringLiteral("values")).toList();
              const QVariantList baselineValues =
                  baselineSignal->toMap()
                      .value(QStringLiteral("values"))
                      .toList();
              for (qsizetype i = 0;
                   i < qMin(values.size(), baselineValues.size()); ++i)
                maximumVoltageDifference =
                    std::max(maximumVoltageDifference,
                             std::abs(values[i].toDouble() -
                                      baselineValues[i].toDouble()));
            }
            if (maximumVoltageDifference < 1e-9)
              throw std::runtime_error(
                  (templateId + QStringLiteral(" DP did not apply the added "
                                               "GFM power-flow initialization"))
                      .toStdString());
            std::cout << templateId.toStdString()
                      << " DP added GFM changed bus-voltage results by up to "
                      << maximumVoltageDifference << " V\n";
          } else {
            qsizetype currentSampleCount = 0;
            double maximumGfmCurrent = 0.0;
            for (const QVariant &entry : dynamicSeries) {
              const QVariantMap signal = entry.toMap();
              const QString signalName =
                  signal.value(QStringLiteral("name")).toString();
              if (!signalName.startsWith(
                      QStringLiteral("Current RMS · A · ")) ||
                  !signalName.contains(addedGfmDisplayName))
                continue;
              const QVariantList values =
                  signal.value(QStringLiteral("values")).toList();
              currentSampleCount = qMax(currentSampleCount, values.size());
              for (const QVariant &sample : values)
                maximumGfmCurrent =
                    std::max(maximumGfmCurrent, std::abs(sample.toDouble()));
            }
            if (currentSampleCount < 2 || !std::isfinite(maximumGfmCurrent) ||
                maximumGfmCurrent < 0.01)
              throw std::runtime_error(
                  (templateId + QLatin1Char(' ') + mode +
                   QStringLiteral(" did not produce finite, non-zero current "
                                  "for the added GFM"))
                      .toStdString());
            QVariantMap changedGfmConfiguration = modeConfiguration;
            QVariantList changedGfmComponents =
                changedGfmConfiguration.value(QStringLiteral("emt3Components"))
                    .toList();
            QVariantMap changedGfm = changedGfmComponents.first().toMap();
            QVariantMap changedGfmParameters =
                changedGfm.value(QStringLiteral("parameters")).toMap();
            changedGfmParameters.insert(QStringLiteral("activePowerW"), 15e6);
            changedGfm.insert(QStringLiteral("parameters"),
                              changedGfmParameters);
            changedGfmComponents[0] = changedGfm;
            changedGfmConfiguration.insert(QStringLiteral("emt3Components"),
                                           changedGfmComponents);
            const QVariantMap changedGfmTranslation =
                DpsimCanvasNetworkAdapter::toNetworkConfiguration(
                    changedGfmConfiguration);
            const QStringList changedGfmErrors =
                changedGfmTranslation.value(QStringLiteral("errors"))
                    .toStringList();
            if (!changedGfmErrors.isEmpty())
              throw std::runtime_error(
                  changedGfmErrors.join(QLatin1Char('\n')).toStdString());
            changedGfmConfiguration.insert(
                QStringLiteral("_canvasNetworkConfiguration"),
                changedGfmTranslation.value(QStringLiteral("configuration")));
            const QVariantMap changedGfmResult =
                adapter.run(mode, templateId, changedGfmConfiguration);
            const QVariantList changedGfmSeries =
                changedGfmResult.value(QStringLiteral("plotSeries")).toList();
            const auto measuredActivePower =
                [&addedGfmPowerName](
                    const QVariantList &series) -> QVariantList {
              const auto found =
                  std::find_if(series.cbegin(), series.cend(),
                               [&addedGfmPowerName](const QVariant &entry) {
                                 return entry.toMap()
                                            .value(QStringLiteral("name"))
                                            .toString() == addedGfmPowerName;
                               });
              return found == series.cend()
                         ? QVariantList{}
                         : found->toMap()
                               .value(QStringLiteral("values"))
                               .toList();
            };
            const QVariantList originalGfmPower =
                measuredActivePower(dynamicSeries);
            const QVariantList changedGfmPower =
                measuredActivePower(changedGfmSeries);
            const auto lateWindowMean = [](const QVariantList &values) {
              const qsizetype windowSize =
                  std::min<qsizetype>(10, values.size());
              double sum = 0.0;
              for (qsizetype i = values.size() - windowSize; i < values.size();
                   ++i)
                sum += values[i].toDouble();
              return windowSize > 0 ? sum / windowSize : 0.0;
            };
            const double originalGfmPowerMean =
                lateWindowMean(originalGfmPower);
            const double changedGfmPowerMean = lateWindowMean(changedGfmPower);
            const double measuredPowerDifference =
                std::abs(originalGfmPowerMean - changedGfmPowerMean);
            if (originalGfmPower.size() < 2 ||
                originalGfmPower.size() != changedGfmPower.size() ||
                !(changedGfmPowerMean < originalGfmPowerMean) ||
                measuredPowerDifference < 5e6)
              throw std::runtime_error(
                  QStringLiteral("%1 EMT GFM output did not respond to the "
                                 "lower active-power setpoint (original mean "
                                 "%2 MW, edited mean %3 MW)")
                      .arg(templateId)
                      .arg(originalGfmPowerMean / 1e6, 0, 'f', 3)
                      .arg(changedGfmPowerMean / 1e6, 0, 'f', 3)
                      .toStdString());
            std::cout << templateId.toStdString() << ' ' << mode.toStdString()
                      << " added GFM model produced " << currentSampleCount
                      << " current samples (peak " << maximumGfmCurrent
                      << " A); changing its active-power setpoint changed "
                      << "late-window mean output by "
                      << measuredPowerDifference << " W\n";
          }
        }
        std::cout << templateId.toStdString()
                  << " benchmark edit propagation: loads, generator "
                     "setpoints, and added GFM changed PF results\n";
      }
      return EXIT_SUCCESS;
    } catch (const std::exception &error) {
      std::cerr << "Network benchmark verification failed: " << error.what()
                << '\n';
      return EXIT_FAILURE;
    }
  }
  return std::nullopt;
}
