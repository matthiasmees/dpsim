// SPDX-License-Identifier: MPL-2.0

#include "DpsimNetworkDcEmtRunnerVerifier.h"

#include "ComponentModelRegistry.h"
#include "DpsimNetworkCaseSpec.h"
#include "DpsimNetworkDcEmtRunner.h"
#include "GuiSimulationPreflight.h"

#include <QTemporaryDir>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>

int verifyDpsimNetworkDcEmtRunner() {
  QTemporaryDir output;
  if (!output.isValid()) {
    std::cerr << "DC EMT runner verifier could not create a temporary output "
                 "directory.\n";
    return 1;
  }
  QVariantMap sourceBus{
      {QStringLiteral("id"), QStringLiteral("dc-source")},
      {QStringLiteral("name"), QStringLiteral("DC source bus")},
      {QStringLiteral("x"), 0.25},
      {QStringLiteral("y"), 0.5},
      {QStringLiteral("nominalVoltageV"), 48.0}};
  QVariantMap loadBus{{QStringLiteral("id"), QStringLiteral("dc-load")},
                      {QStringLiteral("name"), QStringLiteral("DC load bus")},
                      {QStringLiteral("x"), 0.75},
                      {QStringLiteral("y"), 0.5},
                      {QStringLiteral("nominalVoltageV"), 48.0}};
  QVariantMap thevenin{
      {QStringLiteral("id"), QStringLiteral("dc-thevenin")},
      {QStringLiteral("kind"), QStringLiteral("voltage-source")},
      {QStringLiteral("connections"),
       QVariantList{QStringLiteral("dc-source")}},
      {QStringLiteral("parameters"),
       QVariantMap{{QStringLiteral("voltageV"), 48.0}}}};
  QVariantMap piLine{
      {QStringLiteral("id"), QStringLiteral("dc-line")},
      {QStringLiteral("kind"), QStringLiteral("ssn-pi-line")},
      {QStringLiteral("connections"),
       QVariantList{QStringLiteral("dc-source"), QStringLiteral("dc-load")}},
      {QStringLiteral("parameters"),
       QVariantMap{{QStringLiteral("resistanceOhm"), 0.5},
                   {QStringLiteral("inductanceH"), 2e-3},
                   {QStringLiteral("capacitanceF"), 5e-6},
                   {QStringLiteral("conductanceS"), 0.0}}}};
  QVariantMap load{{QStringLiteral("id"), QStringLiteral("dc-load-resistor")},
                   {QStringLiteral("kind"), QStringLiteral("resistor")},
                   {QStringLiteral("connections"),
                    QVariantList{QStringLiteral("dc-load"), QString{}}},
                   {QStringLiteral("parameters"),
                    QVariantMap{{QStringLiteral("resistanceOhm"), 20.0}}}};
  QVariantMap currentSource{
      {QStringLiteral("id"), QStringLiteral("dc-current-source")},
      {QStringLiteral("kind"), QStringLiteral("current-source")},
      {QStringLiteral("connections"), QVariantList{QStringLiteral("dc-load")}},
      {QStringLiteral("parameters"),
       QVariantMap{{QStringLiteral("activePowerW"), 48.0}}}};
  QVariantMap controlledCurrentSource{
      {QStringLiteral("id"), QStringLiteral("dc-controlled-source")},
      {QStringLiteral("kind"), QStringLiteral("controlled-current-source")},
      {QStringLiteral("connections"), QVariantList{QStringLiteral("dc-load")}},
      {QStringLiteral("parameters"),
       QVariantMap{{QStringLiteral("activePowerW"), 24.0}}}};
  QVariantMap pqLoad{
      {QStringLiteral("id"), QStringLiteral("dc-pq-load")},
      {QStringLiteral("kind"), QStringLiteral("pq-load")},
      {QStringLiteral("connections"), QVariantList{QStringLiteral("dc-load")}},
      {QStringLiteral("parameters"),
       QVariantMap{{QStringLiteral("activePowerW"), 48.0},
                   {QStringLiteral("reactivePowerVar"), 0.0}}}};
  QVariantMap switchComponent{
      {QStringLiteral("id"), QStringLiteral("dc-tie")},
      {QStringLiteral("kind"), QStringLiteral("switch")},
      {QStringLiteral("connections"),
       QVariantList{QStringLiteral("dc-source"), QStringLiteral("dc-load")}},
      {QStringLiteral("parameters"),
       QVariantMap{{QStringLiteral("openResistanceOhm"), 1e6},
                   {QStringLiteral("closedResistanceOhm"), 1e-3},
                   {QStringLiteral("closed"), false}}}};
  QVariantMap configuration{
      {QStringLiteral("nominalVoltageV"), 48.0},
      {QStringLiteral("timeStepSeconds"), 10e-6},
      {QStringLiteral("simulationTimeSeconds"), 0.02},
      {QStringLiteral("plotBus"), QStringLiteral("dc-load")},
      {QStringLiteral("buses"), QVariantList{sourceBus, loadBus}},
      {QStringLiteral("emt3Components"),
       QVariantList{thevenin, piLine, load, currentSource,
                    controlledCurrentSource, pqLoad, switchComponent}},
      {QStringLiteral("events"),
       QVariantList{
           QVariantMap{{QStringLiteral("type"), QStringLiteral("switch")},
                       {QStringLiteral("target"), QStringLiteral("dc-tie")},
                       {QStringLiteral("parameter"), QStringLiteral("closed")},
                       {QStringLiteral("timeSeconds"), 0.01},
                       {QStringLiteral("value"), true}},
           QVariantMap{
               {QStringLiteral("type"), QStringLiteral("setpoint")},
               {QStringLiteral("target"),
                QStringLiteral("dc-controlled-source")},
               {QStringLiteral("parameter"), QStringLiteral("activePowerW")},
               {QStringLiteral("timeSeconds"), 0.01},
               {QStringLiteral("value"), 96.0}}}}};
  configuration.insert(QStringLiteral("guiLoggingOptions"),
                       QVariantMap{{QStringLiteral("powerMeasurements"), true},
                                   {QStringLiteral("powerSetpoints"), false}});

  const bool mappingsValid =
      componentModelForDomain(QStringLiteral("network-injection"),
                              QStringLiteral("EMT-DC")) ==
          QStringLiteral("EMT::DC::SSN::TheveninSource") &&
      componentModelForDomain(QStringLiteral("voltage-source"),
                              QStringLiteral("EMT-DC")) ==
          QStringLiteral("EMT::DC::SSN::TheveninSource") &&
      componentModelForDomain(QStringLiteral("ssn-pi-line"),
                              QStringLiteral("EMT-DC")) ==
          QStringLiteral("EMT::DC::SSN::PiLine") &&
      componentModelForDomain(QStringLiteral("resistor"),
                              QStringLiteral("EMT-DC")) ==
          QStringLiteral("EMT::DC::SSN::Resistor") &&
      componentModelForDomain(QStringLiteral("current-source"),
                              QStringLiteral("EMT-DC")) ==
          QStringLiteral("EMT::DC::SSN::CurrentSource") &&
      componentModelForDomain(QStringLiteral("controlled-current-source"),
                              QStringLiteral("EMT-DC")) ==
          QStringLiteral("EMT::DC::SSN::CurrentSource") &&
      componentModelForDomain(QStringLiteral("pq-load"),
                              QStringLiteral("EMT-DC")) ==
          QStringLiteral("EMT::DC::SSN::ConstantPowerLoad") &&
      componentModelForDomain(QStringLiteral("ssn-transformer"),
                              QStringLiteral("EMT-DC")) ==
          QStringLiteral("EMT::DC::SSN::Transformer");
  if (!mappingsValid) {
    std::cerr << "DC EMT SSN palette mapping validation failed.\n";
    return 1;
  }

  const auto preflight = GuiSimulationPreflight::prepare(
      QStringLiteral("EMT-DC"), QStringLiteral("emt3-canvas"), configuration,
      configuration.value(QStringLiteral("guiLoggingOptions")).toMap());
  if (!preflight.errors.isEmpty()) {
    std::cerr << "DC EMT canvas preflight failed: "
              << preflight.errors.join(QStringLiteral("; ")).toStdString()
              << '\n';
    return 1;
  }
  QVariantMap network =
      preflight.configuration
          .value(QStringLiteral("_inProcessEmtNetworkConfiguration"))
          .toMap();
  network.insert(QStringLiteral("guiLoggingOptions"),
                 configuration.value(QStringLiteral("guiLoggingOptions")));
  network.insert(QStringLiteral("plotBus"), QStringLiteral("dc-load"));
  const auto spec = GuiNetworkCase::parse(network);

  try {
    const QVariantMap result = GuiNetworkDcEmtRunner::run(
        spec, output.path(), QStringLiteral("DC_EMT_CANVAS_VALIDATION"), {},
        {});
    const QVariantList times = result.value(QStringLiteral("time")).toList();
    const QVariantList voltages =
        result.value(QStringLiteral("voltage")).toList();
    const QVariantList currents =
        result.value(QStringLiteral("current")).toList();
    const QVariantList plotSeries =
        result.value(QStringLiteral("plotSeries")).toList();
    const bool dcSignalNamesAreScalar = std::none_of(
        plotSeries.cbegin(), plotSeries.cend(), [](const QVariant &entry) {
          const QVariantMap series = entry.toMap();
          const QString name = series.value(QStringLiteral("name")).toString();
          const QString unit = series.value(QStringLiteral("unit")).toString();
          return name.contains(QStringLiteral("phase"), Qt::CaseInsensitive) ||
                 unit == QStringLiteral("V rms") ||
                 unit == QStringLiteral("A rms");
        });
    const double lineResistance = 0.5;
    const double closedSwitchResistance = 0.001;
    const double sourceResistance =
        0.001 + lineResistance * closedSwitchResistance /
                    (lineResistance + closedSwitchResistance);
    const double conductance = 1.0 / sourceResistance + 1.0 / 20.0;
    const double currentIntercept =
        48.0 / sourceResistance - 48.0 / 48.0 - 96.0 / 48.0;
    const double expectedVoltage =
        (currentIntercept + std::sqrt(currentIntercept * currentIntercept -
                                      4.0 * conductance * 48.0)) /
        (2.0 * conductance);
    const bool samplesValid =
        result.value(QStringLiteral("mode")).toString() ==
            QStringLiteral("EMT-DC") &&
        result.value(QStringLiteral("rawSampleCount")).toLongLong() > 10 &&
        times.size() > 10 && !voltages.isEmpty() && !currents.isEmpty() &&
        std::isfinite(times.last().toDouble()) &&
        std::isfinite(voltages.last().toDouble()) &&
        std::isfinite(currents.last().toDouble()) && dcSignalNamesAreScalar &&
        std::abs(voltages.last().toDouble() - expectedVoltage) < 0.1;
    if (!samplesValid) {
      std::cerr << "DC EMT source/PiLine/load/current-source/PQ-load/setpoint "
                   "canvas run "
                   "produced invalid or "
                   "unexpected samples. Expected final load-bus voltage "
                << expectedVoltage << " V; got "
                << (voltages.isEmpty() ? -1.0 : voltages.last().toDouble())
                << " V; CSV="
                << result.value(QStringLiteral("rawDataSources"))
                       .toList()
                       .value(0)
                       .toMap()
                       .value(QStringLiteral("path"))
                       .toString()
                       .toStdString()
                << ".\n";
      if (!dcSignalNamesAreScalar) {
        for (const QVariant &entry : plotSeries) {
          const QVariantMap series = entry.toMap();
          std::cerr
              << "DC signal: "
              << series.value(QStringLiteral("name")).toString().toStdString()
              << " ["
              << series.value(QStringLiteral("unit")).toString().toStdString()
              << "]\n";
        }
      }
      return 1;
    }

    QVariantMap sourceStepNetwork = network;
    sourceStepNetwork.insert(
        QStringLiteral("events"),
        QVariantList{QVariantMap{
            {QStringLiteral("type"), QStringLiteral("setpoint")},
            {QStringLiteral("target"), spec.sourceId},
            {QStringLiteral("parameter"), QStringLiteral("voltageV")},
            {QStringLiteral("timeSeconds"), 0.015},
            {QStringLiteral("value"), 50.0}}});
    auto sourceStepSpec = GuiNetworkCase::parse(sourceStepNetwork);
    sourceStepSpec.loads.clear();
    sourceStepSpec.currentSources.clear();
    sourceStepSpec.switches.clear();
    const QVariantMap sourceStepResult = GuiNetworkDcEmtRunner::run(
        sourceStepSpec, output.path(),
        QStringLiteral("EMT_DC_SOURCE_VOLTAGE_STEP_VALIDATION"), {}, {});
    const QVariantList sourceStepVoltage =
        sourceStepResult.value(QStringLiteral("voltage")).toList();
    const double sourceStepLoadResistance =
        sourceStepSpec.resistors.front().resistance;
    const double expectedSteppedVoltage =
        50.0 * sourceStepLoadResistance /
        (sourceStepSpec.sourceResistance +
         sourceStepSpec.lines.front().resistance + sourceStepLoadResistance);
    if (sourceStepVoltage.isEmpty() ||
        !std::isfinite(sourceStepVoltage.last().toDouble()) ||
        std::abs(sourceStepVoltage.last().toDouble() - expectedSteppedVoltage) >
            0.1) {
      std::cerr << "EMT DC SSN GUI source-voltage setpoint did not produce the "
                   "analytical load-bus voltage. Expected "
                << expectedSteppedVoltage << " V; got "
                << (sourceStepVoltage.isEmpty()
                        ? -1.0
                        : sourceStepVoltage.last().toDouble())
                << " V.\n";
      return 1;
    }
    const auto measuredPower = std::find_if(
        plotSeries.cbegin(), plotSeries.cend(), [](const QVariant &entry) {
          const QVariantMap series = entry.toMap();
          return series.value(QStringLiteral("name"))
                     .toString()
                     .startsWith(QStringLiteral("Measured active power")) &&
                 series.value(QStringLiteral("unit")).toString() ==
                     QStringLiteral("W");
        });
    const QVariantList measuredPowerValues =
        measuredPower == plotSeries.cend()
            ? QVariantList{}
            : measuredPower->toMap().value(QStringLiteral("values")).toList();
    if (measuredPowerValues.isEmpty() ||
        std::abs(measuredPowerValues.last().toDouble() - 48.0) > 0.1) {
      std::cerr
          << "DC EMT measured power was not plotted when setpoint logging "
             "was disabled.\n";
      return 1;
    }

    auto pqLoadStepSpec = spec;
    pqLoadStepSpec.currentSources.clear();
    pqLoadStepSpec.switches.clear();
    pqLoadStepSpec.events = {
        {QStringLiteral("load-step"), QStringLiteral("dc-pq-load"),
         QStringLiteral("activePowerW"), 0.01, 96.0, false}};
    const QVariantMap pqLoadStepResult = GuiNetworkDcEmtRunner::run(
        pqLoadStepSpec, output.path(),
        QStringLiteral("EMT_DC_PQ_LOAD_STEP_VALIDATION"), {}, {});
    const QVariantList pqLoadStepSeries =
        pqLoadStepResult.value(QStringLiteral("plotSeries")).toList();
    const auto measuredPqPower = std::find_if(
        pqLoadStepSeries.cbegin(), pqLoadStepSeries.cend(),
        [](const QVariant &entry) {
          const QVariantMap series = entry.toMap();
          return series.value(QStringLiteral("name"))
                     .toString()
                     .startsWith(QStringLiteral("Measured active power")) &&
                 series.value(QStringLiteral("unit")).toString() ==
                     QStringLiteral("W");
        });
    const QVariantList measuredPqPowerValues =
        measuredPqPower == pqLoadStepSeries.cend()
            ? QVariantList{}
            : measuredPqPower->toMap().value(QStringLiteral("values")).toList();
    if (measuredPqPowerValues.isEmpty() ||
        std::abs(measuredPqPowerValues.last().toDouble() - 96.0) > 0.1) {
      std::cerr << "EMT-DC PQ load-step did not update the measured load "
                   "power to 96 W.\n";
      return 1;
    }

    // Match the DP DC check: a pure-R line must be accepted by the shared
    // case validator and assembled without an unused inductor node.
    auto resistiveSpec = spec;
    resistiveSpec.lines.front().inductance = 0.0;
    resistiveSpec.lines.front().capacitance = 0.0;
    resistiveSpec.loads.clear();
    resistiveSpec.currentSources.clear();
    resistiveSpec.switches.clear();
    resistiveSpec.events.clear();
    resistiveSpec.resistors = {{QStringLiteral("resistive-load"),
                                QStringLiteral("dc-load"), QString{}, 20.0,
                                QStringLiteral("Resistive load")}};
    const QVariantMap resistiveResult = GuiNetworkDcEmtRunner::run(
        resistiveSpec, output.path(),
        QStringLiteral("DC_EMT_RESISTIVE_LINE_VALIDATION"), {}, {});
    const QVariantList resistiveVoltage =
        resistiveResult.value(QStringLiteral("voltage")).toList();
    const double expectedResistiveVoltage =
        48.0 * 20.0 / (resistiveSpec.sourceResistance + 0.5 + 20.0);
    if (resistiveVoltage.isEmpty() ||
        !std::isfinite(resistiveVoltage.last().toDouble()) ||
        std::abs(resistiveVoltage.last().toDouble() -
                 expectedResistiveVoltage) > 0.1) {
      std::cerr << "DC EMT SSN resistive-only line did not converge to its "
                   "analytic operating point. Expected "
                << expectedResistiveVoltage << " V; got "
                << (resistiveVoltage.isEmpty()
                        ? -1.0
                        : resistiveVoltage.last().toDouble())
                << " V.\n";
      return 1;
    }
    double resistiveMinimum = std::numeric_limits<double>::infinity();
    double resistiveMaximum = -std::numeric_limits<double>::infinity();
    for (qsizetype i = 1; i < resistiveVoltage.size(); ++i) {
      const double value = resistiveVoltage[i].toDouble();
      resistiveMinimum = std::min(resistiveMinimum, value);
      resistiveMaximum = std::max(resistiveMaximum, value);
    }
    if (resistiveVoltage.size() < 2 ||
        resistiveMaximum - resistiveMinimum > 0.05) {
      std::cerr << "DC EMT voltage-source/resistive-grid check found a "
                   "non-DC ripple: voltage spread was "
                << (resistiveMaximum - resistiveMinimum) << " V.\n";
      return 1;
    }

    auto currentSourceSpec = resistiveSpec;
    // Make the Thevenin branch a zero-volt reference; the DC current source
    // alone supplies the resistive network. This catches accidental AC-source
    // excitation and verifies the current-source polarity/scale directly.
    currentSourceSpec.voltage = 0.0;
    currentSourceSpec.sourceResistance = 1000.0;
    currentSourceSpec.currentSources = {
        {QStringLiteral("dc-current-injection"), QStringLiteral("dc-load"),
         -48.0, 0.0, false, QStringLiteral("DC current source")}};
    const QVariantMap currentSourceResult = GuiNetworkDcEmtRunner::run(
        currentSourceSpec, output.path(),
        QStringLiteral("DC_EMT_CURRENT_SOURCE_GRID_VALIDATION"), {}, {});
    const QVariantList currentSourceVoltage =
        currentSourceResult.value(QStringLiteral("voltage")).toList();
    const double expectedCurrentSourceVoltage =
        1.0 / (1.0 / 20.0 + 1.0 / (currentSourceSpec.sourceResistance +
                                   currentSourceSpec.lines.front().resistance));
    double currentSourceMinimum = std::numeric_limits<double>::infinity();
    double currentSourceMaximum = -std::numeric_limits<double>::infinity();
    for (qsizetype i = 1; i < currentSourceVoltage.size(); ++i) {
      const double value = currentSourceVoltage[i].toDouble();
      currentSourceMinimum = std::min(currentSourceMinimum, value);
      currentSourceMaximum = std::max(currentSourceMaximum, value);
    }
    if (currentSourceVoltage.size() < 2 ||
        !std::isfinite(currentSourceVoltage.last().toDouble()) ||
        std::abs(currentSourceVoltage.last().toDouble() -
                 expectedCurrentSourceVoltage) > 0.1 ||
        currentSourceMaximum - currentSourceMinimum > 0.05) {
      std::cerr << "DC EMT current-source/resistive-grid check did not match "
                   "its analytic DC voltage. Expected "
                << expectedCurrentSourceVoltage << " V; got "
                << (currentSourceVoltage.isEmpty()
                        ? -1.0
                        : currentSourceVoltage.last().toDouble())
                << " V, with ripple spread "
                << currentSourceMaximum - currentSourceMinimum << " V.\n";
      return 1;
    }

    auto transformerSpec = spec;
    transformerSpec.lines.clear();
    transformerSpec.loads.clear();
    transformerSpec.currentSources.clear();
    transformerSpec.switches.clear();
    transformerSpec.events.clear();
    transformerSpec.buses[1].nominalVoltage = 96.0;
    transformerSpec.resistors = {{QStringLiteral("transformer-load"),
                                  QStringLiteral("dc-load"), QString{}, 20.0,
                                  QStringLiteral("Transformer load")}};
    transformerSpec.transformers = {
        {QStringLiteral("dc-transformer"), QStringLiteral("dc-source"),
         QStringLiteral("dc-load"), 48.0, 96.0, 1e3, 0.5, 0.0, 0.5, 0.0, 0.01,
         0.001, QStringLiteral("ssn-transformer"),
         QStringLiteral("DC transformer")}};
    const QVariantMap transformerResult = GuiNetworkDcEmtRunner::run(
        transformerSpec, output.path(),
        QStringLiteral("DC_EMT_TRANSFORMER_VALIDATION"), {}, {});
    const QVariantList transformerVoltage =
        transformerResult.value(QStringLiteral("voltage")).toList();
    const QVariantList transformerSeries =
        transformerResult.value(QStringLiteral("plotSeries")).toList();
    const bool secondaryCurrentLogged = std::any_of(
        transformerSeries.cbegin(), transformerSeries.cend(),
        [](const QVariant &entry) {
          return entry.toMap()
              .value(QStringLiteral("name"))
              .toString()
              .startsWith(QStringLiteral("Current at secondary of"));
        });
    const double expectedTransformerVoltage =
        transformerSpec.voltage * 20.0 /
        (2.0 * (transformerSpec.sourceResistance + 0.5 + 20.0 / 4.0));
    if (transformerVoltage.isEmpty() ||
        !std::isfinite(transformerVoltage.last().toDouble()) ||
        std::abs(transformerVoltage.last().toDouble() -
                 expectedTransformerVoltage) > 0.1 ||
        !secondaryCurrentLogged) {
      std::cerr << "DC EMT SSN transformer runner did not converge to its "
                   "analytical step-up result ("
                << expectedTransformerVoltage << " V); got "
                << (transformerVoltage.isEmpty()
                        ? -1.0
                        : transformerVoltage.last().toDouble())
                << " V, or omitted its secondary-current trace.\n";
      return 1;
    }
  } catch (const std::exception &error) {
    std::cerr << "DC EMT canvas runner threw: " << error.what() << '\n';
    return 1;
  }

  std::cout
      << "DC EMT SSN runner source/PiLine/load/current-source/constant-"
         "power-load/transformer/scheduled-switch/controlled-current-setpoint "
         "validation passed.\n";
  return 0;
}
