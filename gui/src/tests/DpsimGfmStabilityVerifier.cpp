// SPDX-License-Identifier: MPL-2.0

#include "DpsimGfmStabilityVerifier.h"

#include "DpsimNetworkRunner.h"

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

std::optional<int>
verifyDpsimGfmStabilityCommands(const QStringList &arguments) {
  const bool verifyDpGfmStability =
      arguments.contains(QStringLiteral("--verify-dp-gfm-stability"));
  const bool diagnoseDpGfmLongStability =
      arguments.contains(QStringLiteral("--diagnose-dp-gfm-long-stability"));
  const bool diagnoseDpGfmPOnly =
      arguments.contains(QStringLiteral("--diagnose-dp-gfm-p-only"));
  const bool diagnoseDpGfmQOnly =
      arguments.contains(QStringLiteral("--diagnose-dp-gfm-q-only"));
  const bool diagnoseDpGfm =
      diagnoseDpGfmLongStability || diagnoseDpGfmPOnly || diagnoseDpGfmQOnly;
  if (!verifyDpGfmStability && !diagnoseDpGfm)
    return std::nullopt;

  try {
    const bool longRun = diagnoseDpGfm;
    double duration = longRun ? 2.0 : 0.2;
    // Keep short transients close to the high-resolution reference, while
    // using the already measured long-run comparison steps for sustained
    // checks. The fine DP default makes a multi-second diagnostic needlessly
    // expensive and delays the feedback needed to investigate stability.
    double dpStep = longRun ? 25e-6 : 5e-6;
    double emtStep = longRun ? 10e-6 : 5e-5;
    double lineInductanceH = 1e-3;
    QVariantMap gfmModelParameters;
    const QList<QPair<QString, QString>> tuningOptions{
        {QStringLiteral("--gfm-damping="),
         QStringLiteral("dampingCoefficient")},
        {QStringLiteral("--gfm-inertia="), QStringLiteral("virtualInertia")},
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
        {QStringLiteral("--gfm-rv="), QStringLiteral("virtualResistanceOhm")},
        {QStringLiteral("--gfm-xv="), QStringLiteral("virtualReactanceOhm")}};
    for (const QString &argument : arguments) {
      const QList<QPair<QString, double *>> diagnosticOptions{
          {QStringLiteral("--gfm-duration-seconds="), &duration},
          {QStringLiteral("--gfm-dp-step-seconds="), &dpStep},
          {QStringLiteral("--gfm-emt-step-seconds="), &emtStep},
          {QStringLiteral("--gfm-line-inductance-h="), &lineInductanceH}};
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
              ("Invalid numeric GFM tuning argument: " + argument.toStdString())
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
         QVariantList{QVariantMap{
             {QStringLiteral("id"), QStringLiteral("line1")},
             {QStringLiteral("from"), QStringLiteral("bus1")},
             {QStringLiteral("to"), QStringLiteral("bus2")},
             {QStringLiteral("resistanceOhm"), 0.05},
             {QStringLiteral("inductanceH"), lineInductanceH},
             {QStringLiteral("capacitanceF"), 1e-6},
             {QStringLiteral("modelKind"), QStringLiteral("ssn-pi-line")}}}},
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
        QStringLiteral("Measured active power · %1").arg(gfmDisplayName);
    const QString gfmReactivePowerName =
        QStringLiteral("Measured reactive power · %1").arg(gfmDisplayName);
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
    std::cout << "GFM diagnostic line inductance: " << lineInductanceH
              << " H\n";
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
    const auto controllerStateCount = [&gfmDisplayName](
                                          const QVariantMap &result) {
      int count = 0;
      for (const QVariant &entry :
           result.value(QStringLiteral("plotSeries")).toList())
        count +=
            entry.toMap()
                .value(QStringLiteral("name"))
                .toString()
                .startsWith(
                    QStringLiteral("Controller · %1 · ").arg(gfmDisplayName));
      return count;
    };
    if (controllerStateCount(baseline) < 17 ||
        controllerStateCount(emtBaseline) < 17)
      throw std::runtime_error("GFM controller-state logging did not "
                               "expose the expected electrical and control "
                               "states in DP and EMT.");
    const auto findSeries =
        [&gfmDisplayName](const QVariantMap &result,
                          const QString &name) -> QVariantMap {
      QString displayName;
      const QString rawControllerPrefix =
          QStringLiteral("controller_verify_gfm_");
      if (name.startsWith(rawControllerPrefix)) {
        QString state = name.mid(rawControllerPrefix.size());
        state.replace(QLatin1Char('_'), QLatin1Char(' '));
        if (!state.isEmpty())
          state[0] = state.at(0).toUpper();
        displayName =
            QStringLiteral("Controller · %1 · %2").arg(gfmDisplayName, state);
      }
      const QVariantList series =
          result.value(QStringLiteral("plotSeries")).toList();
      const auto found = std::find_if(
          series.cbegin(), series.cend(),
          [&name, &displayName](const QVariant &entry) {
            const QString label =
                entry.toMap().value(QStringLiteral("name")).toString();
            return label == name ||
                   (!displayName.isEmpty() && label == displayName);
          });
      return found == series.cend() ? QVariantMap{} : found->toMap();
    };
    const auto frequencyResultMatchesTrace = [&findSeries, &gfmFrequencyName](
                                                 const QVariantMap &result) {
      const QVariantList times = result.value(QStringLiteral("time")).toList();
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
    const QVariantMap baselineQ = findSeries(baseline, gfmReactivePowerName);
    const QVariantMap steppedP = findSeries(stepped, gfmActivePowerName);
    const QVariantMap steppedQ = findSeries(stepped, gfmReactivePowerName);
    const QVariantMap emtBaselineP =
        findSeries(emtBaseline, gfmActivePowerName);
    const QVariantMap emtBaselineQ =
        findSeries(emtBaseline, gfmReactivePowerName);
    const QVariantMap emtSteppedP = findSeries(emtStepped, gfmActivePowerName);
    const QVariantMap emtSteppedQ =
        findSeries(emtStepped, gfmReactivePowerName);
    const QVariantMap baselineFrequency =
        findSeries(baseline, gfmFrequencyName);
    const QVariantMap steppedFrequency = findSeries(stepped, gfmFrequencyName);
    const QVariantMap emtBaselineFrequency =
        findSeries(emtBaseline, gfmFrequencyName);
    const QVariantMap emtSteppedFrequency =
        findSeries(emtStepped, gfmFrequencyName);
    const auto tailMean = [tailStart, tailEnd](const QVariantMap &map) {
      const QVariantList times = map.value(QStringLiteral("times")).toList();
      const QVariantList values = map.value(QStringLiteral("values")).toList();
      double sum = 0.0, maximum = 0.0;
      qsizetype count = 0;
      for (qsizetype i = 0; i < std::min(times.size(), values.size()); ++i) {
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
    const auto [emtEventP, maxEmtEventP, nEmtEventP] = tailMean(emtSteppedP);
    const auto [emtEventQ, maxEmtEventQ, nEmtEventQ] = tailMean(emtSteppedQ);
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
    const auto [emtEventFrequency, maxEmtEventFrequency, nEmtEventFrequency] =
        tailMean(emtSteppedFrequency);
    const bool stable =
        nBaseP > 100 && nBaseQ > 100 && nEventP > 100 && nEventQ > 100 &&
        nEmtBaseP > 100 && nEmtBaseQ > 100 && nEmtEventP > 100 &&
        nEmtEventQ > 100 && std::isfinite(baseP) && std::isfinite(baseQ) &&
        std::isfinite(eventP) && std::isfinite(eventQ) &&
        std::abs(baseP - 5000.0) < 250.0 && std::abs(baseQ) < 1500.0 &&
        std::abs(pStep) < 250.0 && qStep < -500.0 && std::abs(qStep) < 2500.0 &&
        std::abs(baseP - emtBaseP) < 250.0 &&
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
        std::abs(emtBaseP - 5000.0) < 500.0 && std::abs(emtBaseQ) < 1500.0 &&
        std::abs(eventP - expectedEventP) < 1000.0 &&
        std::abs(emtEventP - expectedEventP) < 1000.0 && qResponseAcceptable &&
        std::abs(eventP - emtEventP) < 1500.0 &&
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
              << emtStep * 1e6 << " μs: baseline tail P/Q=" << emtBaseP << "/"
              << emtBaseQ << ", stepped tail P/Q=" << emtEventP << "/"
              << emtEventQ
              << ", peak |P/Q|=" << std::max(maxEmtBaseP, maxEmtEventP) << "/"
              << std::max(maxEmtBaseQ, maxEmtEventQ)
              << ", samples=" << nEmtBaseP << "/" << nEmtBaseQ << "/"
              << nEmtEventP << "/" << nEmtEventQ << "\n";
    std::cout << "DP tail frequency (baseline/event): " << baseFrequency << "/"
              << eventFrequency
              << " Hz; EMT tail frequency: " << emtBaseFrequency << "/"
              << emtEventFrequency << " Hz; "
              << "finite frequency samples=" << nBaseFrequency << "/"
              << nEventFrequency << "/" << nEmtBaseFrequency << "/"
              << nEmtEventFrequency << ", peak magnitudes=" << maxBaseFrequency
              << "/" << maxEventFrequency << "/" << maxEmtBaseFrequency << "/"
              << maxEmtEventFrequency << " Hz\n";
    if (diagnoseDpGfm) {
      const auto sampleAt = [](const QVariantMap &series,
                               double requestedTime) {
        const QVariantList times =
            series.value(QStringLiteral("times")).toList();
        const QVariantList values =
            series.value(QStringLiteral("values")).toList();
        const qsizetype count = std::min(times.size(), values.size());
        qsizetype closest = -1;
        double closestDistance = std::numeric_limits<double>::infinity();
        for (qsizetype i = 0; i < count; ++i) {
          const double time = times[i].toDouble();
          const double distance = std::abs(time - requestedTime);
          if (std::isfinite(time) && distance < closestDistance) {
            closest = i;
            closestDistance = distance;
          }
        }
        return closest < 0 ? std::numeric_limits<double>::quiet_NaN()
                           : values[closest].toDouble();
      };
      const QString dpAngleName =
          QStringLiteral("controller_verify_gfm_theta_rad");
      std::cout << "GFM event trajectory (time, P DP/EMT, Q DP/EMT, "
                   "DP internal/bus-A/relative angle):\n";
      for (double time :
           {activeEventTime, activeEventTime + 0.1, activeEventTime + 0.2,
            activeEventTime + 0.3, tailEnd}) {
        const double dpAngle = sampleAt(findSeries(stepped, dpAngleName), time);
        const double delayVoltageD = sampleAt(
            findSeries(stepped, QStringLiteral(
                                    "controller_verify_gfm_delay_voltage_d_V")),
            time);
        const double delayVoltageQ = sampleAt(
            findSeries(stepped, QStringLiteral(
                                    "controller_verify_gfm_delay_voltage_q_V")),
            time);
        const double capacitorVoltageD = sampleAt(
            findSeries(
                stepped,
                QStringLiteral("controller_verify_gfm_capacitor_voltage_d_V")),
            time);
        const double capacitorVoltageQ = sampleAt(
            findSeries(
                stepped,
                QStringLiteral("controller_verify_gfm_capacitor_voltage_q_V")),
            time);
        const double gridCurrentD = sampleAt(
            findSeries(stepped, QStringLiteral(
                                    "controller_verify_gfm_grid_current_d_A")),
            time);
        const double gridCurrentQ = sampleAt(
            findSeries(stepped, QStringLiteral(
                                    "controller_verify_gfm_grid_current_q_A")),
            time);
        const double converterCommandAngle =
            dpAngle + std::atan2(delayVoltageQ, delayVoltageD);
        const double dpBusPhase =
            sampleAt(findSeries(stepped, QStringLiteral(
                                             "Voltage at GFM · phase A angle")),
                     time) *
            std::acos(-1.0) / 180.0;
        std::cout << "  " << time << ": " << sampleAt(steppedP, time) / 1000.0
                  << "/" << sampleAt(emtSteppedP, time) / 1000.0 << " kW, "
                  << sampleAt(steppedQ, time) / 1000.0 << "/"
                  << sampleAt(emtSteppedQ, time) / 1000.0 << " kvar, "
                  << dpAngle << "/" << dpBusPhase << "/"
                  << (dpAngle - dpBusPhase) << " rad, converter command "
                  << delayVoltageD << "+j" << delayVoltageQ << " V, angle "
                  << converterCommandAngle << " rad, capacitor dq "
                  << capacitorVoltageD << "/" << capacitorVoltageQ
                  << " V, grid current dq " << gridCurrentD << "/"
                  << gridCurrentQ << " A\n";
      }
      for (const QString &state :
           {QStringLiteral("p_filtered_W"), QStringLiteral("q_filtered_var"),
            QStringLiteral("omega_rad_per_s"), QStringLiteral("theta_rad"),
            QStringLiteral("voltage_magnitude_V"),
            QStringLiteral("voltage_integrator_d_Vs"),
            QStringLiteral("voltage_integrator_q_Vs")}) {
        const QString name = QStringLiteral("controller_verify_gfm_") + state;
        const auto [dpMean, dpPeak, dpSamples] =
            tailMean(findSeries(stepped, name));
        const auto [emtMean, emtPeak, emtSamples] =
            tailMean(findSeries(emtStepped, name));
        std::cout << "GFM state " << state.toStdString()
                  << " tail mean DP/EMT=" << dpMean << "/" << emtMean
                  << ", peak |state|=" << dpPeak << "/" << emtPeak
                  << ", samples=" << dpSamples << "/" << emtSamples << "\n";
      }
    }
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
  } catch (const std::exception &error) {
    std::cerr << "GFM verification failed: " << error.what() << '\n';
    return EXIT_FAILURE;
  }
  return std::nullopt;
}
