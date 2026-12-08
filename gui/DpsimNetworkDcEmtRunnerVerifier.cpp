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
      {QStringLiteral("kind"), QStringLiteral("network-injection")},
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
        std::isfinite(currents.last().toDouble()) &&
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
