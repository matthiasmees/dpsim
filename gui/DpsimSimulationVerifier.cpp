// SPDX-License-Identifier: MPL-2.0

#include "DpsimSimulationVerifier.h"

#include "DpsimEmt3CaseGenerator.h"
#include "DpsimNetworkRunner.h"
#include "SimulationAdapter.h"

#include <QMap>
#include <QPair>
#include <QStringList>
#include <QTextStream>
#include <QVariant>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <limits>
#include <optional>
#include <utility>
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
          std::tuple<double, double, double, double>{60.0, 0.5, 0.04,
                                                     0.005}}) {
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
          adapter.run(QStringLiteral("PF"),
                      QStringLiteral("slack-piline-load"), rlcConfiguration);
      const QVariantMap referenceResult = adapter.run(
          QStringLiteral("PF"), QStringLiteral("slack-piline-load"),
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
    QVariantMap noCurrentSource = makeConfiguration(
        50.0, 0.5, 0.01, 0.0005, QStringLiteral("ssn-rlc"));
    noCurrentSource.remove(QStringLiteral("loads"));
    const QVariantMap sourceBaseline = DpsimNetworkRunner{}.run(
        QStringLiteral("PF"), noCurrentSource);
    QVariantMap singleCurrentSource = noCurrentSource;
    singleCurrentSource.insert(
        QStringLiteral("currentSources"),
        QVariantList{QVariantMap{
            {QStringLiteral("id"), QStringLiteral("current_source")},
            {QStringLiteral("bus"), QStringLiteral("bus2")},
            {QStringLiteral("activePowerKw"), 10.0},
            {QStringLiteral("reactivePowerKvar"), 0.0}}});
    const QVariantMap sourceResult = DpsimNetworkRunner{}.run(
        QStringLiteral("PF"), singleCurrentSource);
    const QVariantList basePowers =
        sourceBaseline.value(QStringLiteral("activePowerMw")).toList();
    const QVariantList sourcePowers =
        sourceResult.value(QStringLiteral("activePowerMw")).toList();
    if (!sourceBaseline.value(QStringLiteral("converged")).toBool() ||
        !sourceResult.value(QStringLiteral("converged")).toBool() ||
        basePowers.size() != 2 || sourcePowers.size() != 2)
      throw std::runtime_error(
          "Current-source PF verification did not converge.");
    const double slackPowerIncrease =
        sourcePowers.first().toDouble() - basePowers.first().toDouble();
    if (std::abs(slackPowerIncrease - 0.01) > 1e-6)
      throw std::runtime_error(
          "PF must account for each current source exactly once.");
    QTextStream(stdout)
        << "Series RLC PF mapping: capacitive and inductive net reactance at "
           "50/60 Hz matches the equivalent series impedance; invalid "
           "capacitance rejected; current-source active power is counted once.\n";
    return EXIT_SUCCESS;
  } catch (const std::exception &error) {
    std::cerr << "Series RLC PF verification failed: " << error.what()
              << '\n';
    return EXIT_FAILURE;
  }
}

std::optional<int> verifyDpsimSimulationCommands(
    const QStringList &arguments) {
    const bool verifyDpGfmStability =
        arguments.contains(QStringLiteral("--verify-dp-gfm-stability"));
    const bool diagnoseDpGfmLongStability = arguments.contains(
        QStringLiteral("--diagnose-dp-gfm-long-stability"));
    const bool diagnoseDpGfmPOnly =
        arguments.contains(QStringLiteral("--diagnose-dp-gfm-p-only"));
    const bool diagnoseDpGfmQOnly =
        arguments.contains(QStringLiteral("--diagnose-dp-gfm-q-only"));
    const bool diagnoseDpGfm =
        diagnoseDpGfmLongStability || diagnoseDpGfmPOnly || diagnoseDpGfmQOnly;
    if (verifyDpGfmStability || diagnoseDpGfm ||
        arguments.contains(QStringLiteral("--verify-network-benchmarks"))) {
      DpsimSimulationAdapter adapter;
      try {
        if (verifyDpGfmStability || diagnoseDpGfm) {
          const bool longRun = diagnoseDpGfm;
          double duration = longRun ? 2.0 : 0.2;
          double dpStep = 5e-6;
          double emtStep = 5e-5;
          QVariantMap gfmModelParameters;
          const QList<QPair<QString, QString>> tuningOptions{
              {QStringLiteral("--gfm-damping="),
               QStringLiteral("dampingCoefficient")},
              {QStringLiteral("--gfm-inertia="),
               QStringLiteral("virtualInertia")},
              {QStringLiteral("--gfm-q-droop-cutoff="),
               QStringLiteral("reactiveDroopCutoffHz")},
              {QStringLiteral("--gfm-q-droop-gain="),
               QStringLiteral("reactivePowerDroopGain")},
              {QStringLiteral("--gfm-grid-current-feedforward="),
               QStringLiteral("gridCurrentFeedforward")},
              {QStringLiteral("--gfm-voltage-bandwidth-hz="),
               QStringLiteral("voltageBandwidthHz")},
              {QStringLiteral("--gfm-current-bandwidth-hz="),
               QStringLiteral("currentBandwidthHz")},
              {QStringLiteral("--gfm-active-damping="),
               QStringLiteral("activeDampingGain")},
              {QStringLiteral("--gfm-power-filter-cutoff-hz="),
               QStringLiteral("powerFilterCutoffHz")},
              {QStringLiteral("--gfm-rv="),
               QStringLiteral("virtualResistanceOhm")},
              {QStringLiteral("--gfm-xv="),
               QStringLiteral("virtualReactanceOhm")}};
          for (const QString &argument : arguments) {
            const QList<QPair<QString, double *>> diagnosticOptions{
                {QStringLiteral("--gfm-duration-seconds="), &duration},
                {QStringLiteral("--gfm-dp-step-seconds="), &dpStep},
                {QStringLiteral("--gfm-emt-step-seconds="), &emtStep}};
            bool diagnosticOption = false;
            for (const auto &[prefix, destination] : diagnosticOptions) {
              if (!argument.startsWith(prefix))
                continue;
              bool ok = false;
              const double value = argument.mid(prefix.size()).toDouble(&ok);
              if (!ok || !std::isfinite(value) || value <= 0.0)
                throw std::invalid_argument(
                    ("Invalid positive GFM diagnostic argument: " +
                     argument.toStdString())
                        .c_str());
              *destination = value;
              diagnosticOption = true;
              break;
            }
            if (diagnosticOption)
              continue;
            for (const auto &[prefix, parameter] : tuningOptions) {
              if (!argument.startsWith(prefix))
                continue;
              bool ok = false;
              const double value = argument.mid(prefix.size()).toDouble(&ok);
              if (!ok || !std::isfinite(value))
                throw std::invalid_argument(
                    ("Invalid numeric GFM tuning argument: " +
                     argument.toStdString())
                        .c_str());
              gfmModelParameters.insert(parameter, value);
            }
          }
          const double activeEventTime = longRun ? 0.5 : 0.05;
          const double reactiveEventTime = longRun ? 0.8 : 0.08;
          const double tailStart = longRun ? duration * 0.75 : 0.15;
          const double tailEnd = longRun ? duration * 0.95 : 0.19;
          if (longRun && duration <= reactiveEventTime)
            throw std::invalid_argument(
                "Long-run GFM diagnostic duration must exceed 0.8 seconds.");
          QVariantMap gfmGenerator{
              {QStringLiteral("id"), QStringLiteral("verify_gfm")},
              {QStringLiteral("bus"), QStringLiteral("bus2")},
              {QStringLiteral("ratedPowerVA"), 50000.0},
              {QStringLiteral("activePowerW"), 5000.0},
              {QStringLiteral("reactivePowerVar"), 0.0},
              {QStringLiteral("voltageV"), 400.0},
              {QStringLiteral("modelKind"), QStringLiteral("ssn-gfm")}};
          if (!gfmModelParameters.isEmpty())
            gfmGenerator.insert(QStringLiteral("modelParameters"),
                                gfmModelParameters);
          const QVariantMap network{
              {QStringLiteral("sourceBus"), QStringLiteral("bus1")},
              {QStringLiteral("sourceVoltageKv"), 0.4},
              {QStringLiteral("frequencyHz"), 50.0},
              {QStringLiteral("timeStepSeconds"), dpStep},
              {QStringLiteral("simulationTimeSeconds"), duration},
              {QStringLiteral("plotBus"), QStringLiteral("bus2")},
              {QStringLiteral("plotLine"), QStringLiteral("line1")},
              {QStringLiteral("guiLoggingOptions"),
               QVariantMap{{QStringLiteral("controllerStates"), true}}},
              {QStringLiteral("buses"),
               QVariantList{
                   QVariantMap{{QStringLiteral("id"), QStringLiteral("bus1")},
                               {QStringLiteral("name"), QStringLiteral("Grid")},
                               {QStringLiteral("nominalVoltageV"), 400.0}},
                   QVariantMap{{QStringLiteral("id"), QStringLiteral("bus2")},
                               {QStringLiteral("name"), QStringLiteral("GFM")},
                               {QStringLiteral("nominalVoltageV"), 400.0}}}},
              {QStringLiteral("lines"),
               QVariantList{
                   QVariantMap{{QStringLiteral("id"), QStringLiteral("line1")},
                               {QStringLiteral("from"), QStringLiteral("bus1")},
                               {QStringLiteral("to"), QStringLiteral("bus2")},
                               {QStringLiteral("resistanceOhm"), 0.05},
                               {QStringLiteral("inductanceH"), 1e-3},
                               {QStringLiteral("capacitanceF"), 1e-6},
                               {QStringLiteral("modelKind"),
                                QStringLiteral("ssn-pi-line")}}}},
              {QStringLiteral("loads"),
               QVariantList{
                   QVariantMap{{QStringLiteral("id"), QStringLiteral("load1")},
                               {QStringLiteral("bus"), QStringLiteral("bus2")},
                               {QStringLiteral("activePowerKw"), 10.0},
                               {QStringLiteral("reactivePowerKvar"), 0.0},
                               {QStringLiteral("modelKind"),
                                QStringLiteral("ssn-impedance-load")}}}},
              {QStringLiteral("generators"), QVariantList{gfmGenerator}}};
          const QString gfmDisplayName = QStringLiteral("Generator 1 at GFM");
          const QString gfmActivePowerName =
              QStringLiteral("Active power · %1").arg(gfmDisplayName);
          const QString gfmReactivePowerName =
              QStringLiteral("Reactive power · %1").arg(gfmDisplayName);
          const QString gfmFrequencyName =
              QStringLiteral("Frequency · %1").arg(gfmDisplayName);
          QVariantMap eventNetwork = network;
          QVariantList events;
          if (!diagnoseDpGfmQOnly)
            events.push_back(QVariantMap{
                {QStringLiteral("type"), QStringLiteral("setpoint")},
                {QStringLiteral("target"), QStringLiteral("verify_gfm")},
                {QStringLiteral("parameter"), QStringLiteral("activePowerW")},
                {QStringLiteral("value"), 10000.0},
                {QStringLiteral("timeSeconds"), activeEventTime}});
          if (!diagnoseDpGfmPOnly)
            events.push_back(QVariantMap{
                {QStringLiteral("type"), QStringLiteral("setpoint")},
                {QStringLiteral("target"), QStringLiteral("verify_gfm")},
                {QStringLiteral("parameter"), QStringLiteral("reactivePowerVar")},
                {QStringLiteral("value"), 2000.0},
                {QStringLiteral("timeSeconds"), reactiveEventTime}});
          eventNetwork.insert(QStringLiteral("events"), events);
          const QVariantMap baseline =
              DpsimNetworkRunner{}.run(QStringLiteral("DP"), network);
          const QVariantMap stepped =
              DpsimNetworkRunner{}.run(QStringLiteral("DP"), eventNetwork);
          QVariantMap emtNetwork = network;
          QVariantMap emtEventNetwork = eventNetwork;
          emtNetwork.insert(QStringLiteral("timeStepSeconds"), emtStep);
          emtEventNetwork.insert(QStringLiteral("timeStepSeconds"), emtStep);
          const QVariantMap emtBaseline =
              DpsimNetworkRunner{}.run(QStringLiteral("EMT"), emtNetwork);
          const QVariantMap emtStepped =
              DpsimNetworkRunner{}.run(QStringLiteral("EMT"), emtEventNetwork);
          const auto controllerStateCount = [](const QVariantMap &result) {
            int count = 0;
            for (const QVariant &entry :
                 result.value(QStringLiteral("plotSeries")).toList())
              count += entry.toMap()
                           .value(QStringLiteral("name"))
                           .toString()
                           .startsWith(QStringLiteral("controller_verify_gfm_"));
            return count;
          };
          if (controllerStateCount(baseline) < 11 ||
              controllerStateCount(emtBaseline) < 11)
            throw std::runtime_error("GFM controller-state logging did not "
                                     "expose the expected DP and EMT states.");
          const auto findSeries = [](const QVariantMap &result,
                                     const QString &name) -> QVariantMap {
            const QVariantList series =
                result.value(QStringLiteral("plotSeries")).toList();
            const auto found = std::find_if(
                series.cbegin(), series.cend(), [&name](const QVariant &entry) {
                  return entry.toMap().value(QStringLiteral("name")).toString() ==
                         name;
                });
            return found == series.cend() ? QVariantMap{} : found->toMap();
          };
          const auto frequencyResultMatchesTrace =
              [&findSeries, &gfmFrequencyName](const QVariantMap &result) {
                const QVariantList times =
                    result.value(QStringLiteral("time")).toList();
                const QVariantList values =
                    result.value(QStringLiteral("frequency")).toList();
                const QVariantMap trace = findSeries(result, gfmFrequencyName);
                const QVariantList traceValues =
                    trace.value(QStringLiteral("values")).toList();
                return !times.isEmpty() && values.size() == times.size() &&
                       !traceValues.isEmpty() &&
                       std::isfinite(values.constLast().toDouble()) &&
                       std::abs(values.constLast().toDouble() -
                                traceValues.constLast().toDouble()) < 1e-9;
              };
          const QVariantMap baselineP = findSeries(baseline, gfmActivePowerName);
          const QVariantMap baselineQ =
              findSeries(baseline, gfmReactivePowerName);
          const QVariantMap steppedP = findSeries(stepped, gfmActivePowerName);
          const QVariantMap steppedQ = findSeries(stepped, gfmReactivePowerName);
          const QVariantMap emtBaselineP =
              findSeries(emtBaseline, gfmActivePowerName);
          const QVariantMap emtBaselineQ =
              findSeries(emtBaseline, gfmReactivePowerName);
          const QVariantMap emtSteppedP =
              findSeries(emtStepped, gfmActivePowerName);
          const QVariantMap emtSteppedQ =
              findSeries(emtStepped, gfmReactivePowerName);
          const QVariantMap baselineFrequency =
              findSeries(baseline, gfmFrequencyName);
          const QVariantMap steppedFrequency =
              findSeries(stepped, gfmFrequencyName);
          const QVariantMap emtBaselineFrequency =
              findSeries(emtBaseline, gfmFrequencyName);
          const QVariantMap emtSteppedFrequency =
              findSeries(emtStepped, gfmFrequencyName);
          const auto tailMean = [tailStart, tailEnd](const QVariantMap &map) {
            const QVariantList times =
                map.value(QStringLiteral("times")).toList();
            const QVariantList values =
                map.value(QStringLiteral("values")).toList();
            double sum = 0.0, maximum = 0.0;
            qsizetype count = 0;
            for (qsizetype i = 0; i < std::min(times.size(), values.size());
                 ++i) {
              const double time = times[i].toDouble();
              const double value = values[i].toDouble();
              if (!std::isfinite(time) || !std::isfinite(value))
                return std::tuple<double, double, qsizetype>{
                    std::numeric_limits<double>::quiet_NaN(), 0.0, 0};
              maximum = std::max(maximum, std::abs(value));
              if (time >= tailStart && time <= tailEnd) {
                sum += value;
                ++count;
              }
            }
            return std::tuple<double, double, qsizetype>{
                count ? sum / static_cast<double>(count) : 0.0, maximum, count};
          };
          if (baselineP.isEmpty() || baselineQ.isEmpty() || steppedP.isEmpty() ||
              steppedQ.isEmpty() || emtBaselineP.isEmpty() ||
              emtBaselineQ.isEmpty() || emtSteppedP.isEmpty() ||
              emtSteppedQ.isEmpty())
            throw std::runtime_error(
                "The focused DP/EMT GFM run omitted P/Q traces.");
          if (!frequencyResultMatchesTrace(baseline) ||
              !frequencyResultMatchesTrace(stepped) ||
              !frequencyResultMatchesTrace(emtBaseline) ||
              !frequencyResultMatchesTrace(emtStepped))
            throw std::runtime_error(
                "The GUI Frequency result is not backed by the measured SSN GFM "
                "frequency trace.");
          const auto [baseP, maxBaseP, nBaseP] = tailMean(baselineP);
          const auto [baseQ, maxBaseQ, nBaseQ] = tailMean(baselineQ);
          const auto [eventP, maxEventP, nEventP] = tailMean(steppedP);
          const auto [eventQ, maxEventQ, nEventQ] = tailMean(steppedQ);
          const auto [emtBaseP, maxEmtBaseP, nEmtBaseP] = tailMean(emtBaselineP);
          const auto [emtBaseQ, maxEmtBaseQ, nEmtBaseQ] = tailMean(emtBaselineQ);
          const auto [emtEventP, maxEmtEventP, nEmtEventP] =
              tailMean(emtSteppedP);
          const auto [emtEventQ, maxEmtEventQ, nEmtEventQ] =
              tailMean(emtSteppedQ);
          const double pStep = eventP - baseP;
          const double qStep = eventQ - baseQ;
          const double emtPStep = emtEventP - emtBaseP;
          const double emtQStep = emtEventQ - emtBaseQ;
          const auto [baseFrequency, maxBaseFrequency, nBaseFrequency] =
              tailMean(baselineFrequency);
          const auto [eventFrequency, maxEventFrequency, nEventFrequency] =
              tailMean(steppedFrequency);
          const auto [emtBaseFrequency, maxEmtBaseFrequency, nEmtBaseFrequency] =
              tailMean(emtBaselineFrequency);
          const auto [emtEventFrequency, maxEmtEventFrequency,
                      nEmtEventFrequency] = tailMean(emtSteppedFrequency);
          const bool stable =
              nBaseP > 100 && nBaseQ > 100 && nEventP > 100 && nEventQ > 100 &&
              nEmtBaseP > 100 && nEmtBaseQ > 100 && nEmtEventP > 100 &&
              nEmtEventQ > 100 && std::isfinite(baseP) && std::isfinite(baseQ) &&
              std::isfinite(eventP) && std::isfinite(eventQ) &&
              std::abs(baseP - 5000.0) < 250.0 && std::abs(baseQ) < 1500.0 &&
              std::abs(pStep) < 250.0 && qStep < -500.0 &&
              std::abs(qStep) < 2500.0 && std::abs(baseP - emtBaseP) < 250.0 &&
              std::abs(baseQ - emtBaseQ) < 250.0 &&
              std::abs(eventP - emtEventP) < 250.0 &&
              std::abs(eventQ - emtEventQ) < 250.0 &&
              std::abs(pStep - emtPStep) < 250.0 &&
              std::abs(qStep - emtQStep) < 250.0 && nBaseFrequency > 100 &&
              nEventFrequency > 100 && nEmtBaseFrequency > 100 &&
              nEmtEventFrequency > 100 && std::isfinite(baseFrequency) &&
              std::isfinite(eventFrequency) && std::isfinite(emtBaseFrequency) &&
              std::isfinite(emtEventFrequency) &&
              std::abs(baseFrequency - 50.0) < 0.05 &&
              std::abs(emtBaseFrequency - 50.0) < 0.05 &&
              std::abs(baseFrequency - emtBaseFrequency) < 0.05 &&
              std::abs(eventFrequency - emtEventFrequency) < 0.05 &&
              std::max({maxBaseFrequency, maxEventFrequency, maxEmtBaseFrequency,
                        maxEmtEventFrequency}) < 55.0 &&
              std::max({maxBaseP, maxBaseQ, maxEventP, maxEventQ, maxEmtBaseP,
                        maxEmtBaseQ, maxEmtEventP, maxEmtEventQ}) < 50000.0;
          const double expectedEventP = diagnoseDpGfmQOnly ? 5000.0 : 10000.0;
          const bool qResponseAcceptable =
              diagnoseDpGfmPOnly
                  ? std::abs(eventQ - baseQ) < 500.0 &&
                        std::abs(emtEventQ - emtBaseQ) < 500.0
                  : eventQ > baseQ + 100.0 && emtEventQ > emtBaseQ + 100.0;
          const bool longRunStable =
              nBaseP > 100 && nBaseQ > 100 && nEventP > 100 && nEventQ > 100 &&
              nEmtBaseP > 100 && nEmtBaseQ > 100 && nEmtEventP > 100 &&
              nEmtEventQ > 100 && std::isfinite(baseP) && std::isfinite(baseQ) &&
              std::isfinite(eventP) && std::isfinite(eventQ) &&
              std::isfinite(emtBaseP) && std::isfinite(emtBaseQ) &&
              std::isfinite(emtEventP) && std::isfinite(emtEventQ) &&
              std::abs(baseP - 5000.0) < 500.0 && std::abs(baseQ) < 1500.0 &&
              std::abs(emtBaseP - 5000.0) < 500.0 &&
              std::abs(emtBaseQ) < 1500.0 &&
              std::abs(eventP - expectedEventP) < 1000.0 &&
              std::abs(emtEventP - expectedEventP) < 1000.0 &&
              qResponseAcceptable && std::abs(eventP - emtEventP) < 1500.0 &&
              std::abs(eventQ - emtEventQ) < 750.0 &&
              std::max({maxBaseP, maxBaseQ, maxEventP, maxEventQ, maxEmtBaseP,
                        maxEmtBaseQ, maxEmtEventP, maxEmtEventQ}) < 50000.0 &&
              std::max({maxBaseFrequency, maxEventFrequency, maxEmtBaseFrequency,
                        maxEmtEventFrequency}) < 55.0;
          std::cout << (diagnoseDpGfm ? "Long-run DP SSN GFM "
                                      : "Focused DP SSN GFM ")
                    << dpStep * 1e6 << " μs: baseline tail P/Q=" << baseP << "/"
                    << baseQ << ", stepped tail P/Q=" << eventP << "/" << eventQ
                    << ", peak |P/Q|=" << std::max(maxBaseP, maxEventP) << "/"
                    << std::max(maxBaseQ, maxEventQ) << "\n";
          std::cout << (diagnoseDpGfm ? "Long-run EMT SSN GFM "
                                      : "Matched EMT SSN GFM ")
                    << emtStep * 1e6 << " μs: baseline tail P/Q=" << emtBaseP
                    << "/" << emtBaseQ << ", stepped tail P/Q=" << emtEventP
                    << "/" << emtEventQ
                    << ", peak |P/Q|=" << std::max(maxEmtBaseP, maxEmtEventP)
                    << "/" << std::max(maxEmtBaseQ, maxEmtEventQ)
                    << ", samples=" << nEmtBaseP << "/" << nEmtBaseQ << "/"
                    << nEmtEventP << "/" << nEmtEventQ << "\n";
          std::cout << "DP tail frequency (baseline/event): " << baseFrequency
                    << "/" << eventFrequency
                    << " Hz; EMT tail frequency: " << emtBaseFrequency << "/"
                    << emtEventFrequency << " Hz; "
                    << "finite frequency samples=" << nBaseFrequency << "/"
                    << nEventFrequency << "/" << nEmtBaseFrequency << "/"
                    << nEmtEventFrequency
                    << ", peak magnitudes=" << maxBaseFrequency << "/"
                    << maxEventFrequency << "/" << maxEmtBaseFrequency << "/"
                    << maxEmtEventFrequency << " Hz\n";
          if (!stable && !diagnoseDpGfm)
            throw std::runtime_error(
                QStringLiteral(
                    "Focused DP GFM reference/stability check failed (ΔP=%1 W, "
                    "ΔQ=%2 var).")
                    .arg(pStep, 0, 'g', 8)
                    .arg(qStep, 0, 'g', 8)
                    .toStdString());
          if (diagnoseDpGfm && !longRunStable)
            throw std::runtime_error(
                "Long-run DP/EMT GFM stability or P/Q setpoint tracking failed; "
                "inspect the printed tails, peaks, and frequency traces.");
          if (diagnoseDpGfm)
            std::cout << "Long-run DP/EMT GFM boundedness, setpoint tracking, "
                         "and parity passed.\n";
          else
            std::cout << "Focused 0.2 s DP/EMT SSN GFM initialization, bounded "
                         "short-transient response, and P/Q parity passed; "
                         "long-run setpoint stability remains unverified.\n";
          return EXIT_SUCCESS;
        }
        const auto verifyBoundedPlotSamples = [](const QVariantMap &result,
                                                 const QString &templateId,
                                                 const QString &mode) {
          if (mode == QStringLiteral("PF"))
            return;
          const qsizetype rawCount =
              result.value(QStringLiteral("rawSampleCount")).toLongLong();
          const QVariantList series =
              result.value(QStringLiteral("plotSeries")).toList();
          if (rawCount < 2 || series.isEmpty())
            throw std::runtime_error(
                (templateId + QLatin1Char(' ') + mode +
                 QStringLiteral(" omitted raw sample metadata or plot signals."))
                    .toStdString());
          for (const QVariant &entry : series) {
            const QVariantMap signal = entry.toMap();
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
          if (found == series.cend())
            throw std::runtime_error(
                "Transformer loss regression omitted the secondary voltage "
                "trace.");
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
              mode == QStringLiteral("EMT")
                  ? QStringLiteral("Voltage RMS · pu · Node 2")
                  : QStringLiteral("Voltage at Secondary · phase A magnitude");
          const double lowVoltage =
              secondaryVoltageTail(lowResistance, voltageSignalName);
          const double lossyVoltage =
              secondaryVoltageTail(finiteResistance, voltageSignalName);
          const double responseThreshold =
              mode == QStringLiteral("EMT") ? 1e-3 : 0.1;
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
                       "voltage "
                    << lowVoltage << " -> " << lossyVoltage << " V\n";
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
          if (templateId == QStringLiteral("ieee39")) {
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
                QStringLiteral("Active power · %1").arg(dpGfmDisplayName);
            const QString dpGfmReactivePowerName =
                QStringLiteral("Reactive power · %1").arg(dpGfmDisplayName);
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
            if (verifyDpGfmStability) {
              std::cout << "DP SSN GFM 5 μs diagnostic run completed\n";
              return EXIT_SUCCESS;
            }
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
                       .startsWith(QStringLiteral("Current through Switch ")))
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
                (templateId + QStringLiteral(" switch event did not change the "
                                             "plotted switch current"))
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
              DpsimEmt3CaseGenerator::toNetworkConfiguration(addedConfiguration);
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
          const QString addedGfmCurrentName =
              QStringLiteral("Current from %1").arg(addedGfmDisplayName);
          const QString addedGfmPowerName =
              QStringLiteral("Active power · %1").arg(addedGfmDisplayName);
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
                                       0.01);
              const QVariantMap dynamicTranslation =
                  DpsimEmt3CaseGenerator::toNetworkConfiguration(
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
                if (!signalName.startsWith(QStringLiteral("Voltage at ")))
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
                if (signalName != addedGfmCurrentName)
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
                  DpsimEmt3CaseGenerator::toNetworkConfiguration(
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
        std::cerr << (verifyDpGfmStability || diagnoseDpGfm
                          ? "GFM verification failed: "
                          : "Network benchmark verification failed: ")
                  << error.what() << '\n';
        return EXIT_FAILURE;
      }
    }
  return std::nullopt;
}
