// SPDX-License-Identifier: MPL-2.0

#include "DpsimNetworkDcDpRunnerVerifier.h"

#include "ComponentModelRegistry.h"
#include "DpsimNetworkCaseSpec.h"
#include "DpsimNetworkDcDpRunner.h"
#include "GuiSimulationPreflight.h"

#include <QTemporaryDir>

#include <cmath>
#include <iostream>

int verifyDpsimNetworkDcDpRunner() {
  QTemporaryDir output;
  if (!output.isValid()) {
    std::cerr << "DP DC runner verifier could not create a temporary output "
                 "directory.\n";
    return 1;
  }
  QVariantMap configuration{
      {QStringLiteral("sourceVoltageKv"), 0.048},
      {QStringLiteral("sourceResistanceOhm"), 0.5},
      {QStringLiteral("sourceBus"), QStringLiteral("bus1")},
      {QStringLiteral("sourceId"), QStringLiteral("grid")},
      {QStringLiteral("timeStepSeconds"), 20e-6},
      {QStringLiteral("simulationTimeSeconds"), 0.02},
      {QStringLiteral("plotBus"), QStringLiteral("bus2")},
      {QStringLiteral("buses"),
       QVariantList{
           QVariantMap{{QStringLiteral("id"), QStringLiteral("bus1")},
                       {QStringLiteral("name"), QStringLiteral("Source")},
                       {QStringLiteral("nominalVoltageV"), 48.0}},
           QVariantMap{{QStringLiteral("id"), QStringLiteral("bus2")},
                       {QStringLiteral("name"), QStringLiteral("Load")},
                       {QStringLiteral("nominalVoltageV"), 48.0}}}},
      {QStringLiteral("lines"),
       QVariantList{
           QVariantMap{{QStringLiteral("id"), QStringLiteral("line")},
                       {QStringLiteral("from"), QStringLiteral("bus1")},
                       {QStringLiteral("to"), QStringLiteral("bus2")},
                       {QStringLiteral("modelKind"), QStringLiteral("rx-line")},
                       {QStringLiteral("resistanceOhm"), 0.5},
                       {QStringLiteral("inductanceH"), 2e-3},
                       {QStringLiteral("capacitanceF"), 5e-6},
                       {QStringLiteral("conductanceS"), 0.0}}}},
      {QStringLiteral("resistors"),
       QVariantList{
           QVariantMap{{QStringLiteral("id"), QStringLiteral("load")},
                       {QStringLiteral("from"), QStringLiteral("bus2")},
                       {QStringLiteral("resistanceOhm"), 20.0}}}},
      {QStringLiteral("guiLoggingOptions"),
       QVariantMap{{QStringLiteral("powerMeasurements"), true}}}};
  configuration.insert(QStringLiteral("nominalVoltageV"), 48.0);
  configuration.insert(
      QStringLiteral("loads"),
      QVariantList{
          QVariantMap{{QStringLiteral("id"), QStringLiteral("pq")},
                      {QStringLiteral("bus"), QStringLiteral("bus2")},
                      {QStringLiteral("modelKind"), QStringLiteral("pq-load")},
                      {QStringLiteral("activePowerKw"), 0.001},
                      {QStringLiteral("reactivePowerKvar"), 0.0}}});
  configuration.insert(
      QStringLiteral("emt3Components"),
      QVariantList{
          QVariantMap{
              {QStringLiteral("id"), QStringLiteral("grid")},
              {QStringLiteral("kind"), QStringLiteral("network-injection")},
              {QStringLiteral("connections"),
               QVariantList{QStringLiteral("bus1")}},
              {QStringLiteral("parameters"),
               QVariantMap{{QStringLiteral("voltageV"), 48.0}}}},
          QVariantMap{
              {QStringLiteral("id"), QStringLiteral("line")},
              {QStringLiteral("kind"), QStringLiteral("ssn-pi-line")},
              {QStringLiteral("connections"),
               QVariantList{QStringLiteral("bus1"), QStringLiteral("bus2")}},
              {QStringLiteral("parameters"),
               QVariantMap{{QStringLiteral("resistanceOhm"), 0.5},
                           {QStringLiteral("inductanceH"), 2e-3},
                           {QStringLiteral("capacitanceF"), 5e-6},
                           {QStringLiteral("conductanceS"), 0.0}}}},
          QVariantMap{{QStringLiteral("id"), QStringLiteral("pq")},
                      {QStringLiteral("kind"), QStringLiteral("pq-load")},
                      {QStringLiteral("connections"),
                       QVariantList{QStringLiteral("bus2")}},
                      {QStringLiteral("parameters"),
                       QVariantMap{{QStringLiteral("activePowerW"), 1.0},
                                   {QStringLiteral("reactivePowerVar"), 0.0}}}},
          QVariantMap{{QStringLiteral("id"), QStringLiteral("load")},
                      {QStringLiteral("kind"), QStringLiteral("resistor")},
                      {QStringLiteral("connections"),
                       QVariantList{QStringLiteral("bus2"), QString{}}},
                      {QStringLiteral("parameters"),
                       QVariantMap{{QStringLiteral("resistanceOhm"), 20.0}}}},
          QVariantMap{{QStringLiteral("id"), QStringLiteral("switch")},
                      {QStringLiteral("kind"), QStringLiteral("switch")},
                      {QStringLiteral("connections"),
                       QVariantList{QStringLiteral("bus2"), QString{}}},
                      {QStringLiteral("parameters"),
                       QVariantMap{{QStringLiteral("openResistanceOhm"), 1e6},
                                   {QStringLiteral("closedResistanceOhm"), 0.1},
                                   {QStringLiteral("closed"), false}}}}});
  const bool mappingsValid =
      componentModelForDomain(QStringLiteral("network-injection"),
                              QStringLiteral("DP-DC")) ==
          QStringLiteral("DP::DC::SSN::TheveninSource") &&
      componentModelForDomain(QStringLiteral("ssn-pi-line"),
                              QStringLiteral("DP-DC")) ==
          QStringLiteral("DP::DC::SSN::PiLine") &&
      componentModelForDomain(QStringLiteral("resistor"),
                              QStringLiteral("DP-DC")) ==
          QStringLiteral("DP::DC::SSN::Resistor") &&
      componentModelForDomain(QStringLiteral("capacitor"),
                              QStringLiteral("DP-DC")) ==
          QStringLiteral("DP::DC::SSN::Capacitor") &&
      componentModelForDomain(QStringLiteral("inductor"),
                              QStringLiteral("DP-DC")) ==
          QStringLiteral("DP::DC::SSN::Inductor") &&
      componentModelForDomain(QStringLiteral("pq-load"),
                              QStringLiteral("DP-DC")) ==
          QStringLiteral("DP::DC::SSN::ConstantPowerLoad") &&
      componentModelForDomain(QStringLiteral("switch"),
                              QStringLiteral("DP-DC")) ==
          QStringLiteral("DP::DC::SSN::Switch");
  if (!mappingsValid) {
    std::cerr << "DP DC SSN palette mapping validation failed.\n";
    return 1;
  }
  try {
    const auto directSpec = GuiNetworkCase::parse(configuration);
    const QVariantMap directResult = GuiNetworkDcDpRunner::run(
        directSpec, output.path(), QStringLiteral("DP_DC_ANALYTIC_VALIDATION"),
        {}, {});
    const QVariantList directVoltage =
        directResult.value(QStringLiteral("voltage")).toList();
    const double expectedVoltage =
        (48.0 + std::sqrt(48.0 * 48.0 - 4.0 * 1.05)) / (2.0 * 1.05);
    if (directVoltage.isEmpty() ||
        std::abs(directVoltage.last().toDouble() - expectedVoltage) > 0.1) {
      std::cerr << "DP DC SSN operating point differs from the analytic "
                   "source/line/resistor solution. Expected "
                << expectedVoltage << " V; got "
                << (directVoltage.isEmpty() ? -1.0
                                            : directVoltage.last().toDouble())
                << " V.\n";
      return 1;
    }
    QVariantMap canvasConfiguration = configuration;
    canvasConfiguration.insert(QStringLiteral("sourceResistanceOhm"), 0.001);
    const auto preflight = GuiSimulationPreflight::prepare(
        QStringLiteral("DP-DC"), QStringLiteral("emt3-canvas"),
        canvasConfiguration,
        canvasConfiguration.value(QStringLiteral("guiLoggingOptions")).toMap());
    if (!preflight.errors.isEmpty()) {
      std::cerr << "DP DC canvas preflight failed: "
                << preflight.errors.join(QStringLiteral("; ")).toStdString()
                << '\n';
      return 1;
    }
    const auto network =
        preflight.configuration
            .value(QStringLiteral("_canvasNetworkConfiguration"))
            .toMap();
    const auto spec = GuiNetworkCase::parse(network);
    const QVariantMap result = GuiNetworkDcDpRunner::run(
        spec, output.path(), QStringLiteral("DP_DC_CANVAS_VALIDATION"), {}, {});
    const QVariantList times = result.value(QStringLiteral("time")).toList();
    const QVariantList voltages =
        result.value(QStringLiteral("voltage")).toList();
    const QVariantList currents =
        result.value(QStringLiteral("current")).toList();
    const QVariantList plotSeries =
        result.value(QStringLiteral("plotSeries")).toList();
    // Include the canvas source, PiLine, parallel resistor, and constant-
    // power load in the steady-state equation.
    const double sourceAndLineResistance =
        spec.sourceResistance + spec.lines.front().resistance;
    const double loadResistance = spec.resistors.front().resistance;
    const double loadPower = spec.loads.front().activePower;
    const double quadratic = 1.0 + sourceAndLineResistance / loadResistance;
    const double expectedCanvasVoltage =
        (spec.voltage +
         std::sqrt(spec.voltage * spec.voltage -
                   4.0 * quadratic * sourceAndLineResistance * loadPower)) /
        (2.0 * quadratic);
    const bool hasSiVoltage = std::any_of(
        plotSeries.cbegin(), plotSeries.cend(), [](const QVariant &entry) {
          const QVariantMap series = entry.toMap();
          return series.value(QStringLiteral("unit")).toString() ==
                     QStringLiteral("V") &&
                 series.value(QStringLiteral("name"))
                     .toString()
                     .startsWith(QStringLiteral("Voltage at Load"));
        });
    const bool hasSiCurrent = std::any_of(
        plotSeries.cbegin(), plotSeries.cend(), [](const QVariant &entry) {
          return entry.toMap().value(QStringLiteral("unit")).toString() ==
                 QStringLiteral("A");
        });
    const bool hasMeasuredPower = std::any_of(
        plotSeries.cbegin(), plotSeries.cend(), [](const QVariant &entry) {
          const QVariantMap series = entry.toMap();
          return series.value(QStringLiteral("unit")).toString() ==
                     QStringLiteral("W") &&
                 series.value(QStringLiteral("name"))
                     .toString()
                     .startsWith(QStringLiteral("Measured active power")) &&
                 !series.value(QStringLiteral("values")).toList().isEmpty();
        });
    if (result.value(QStringLiteral("mode")).toString() !=
            QStringLiteral("DP-DC") ||
        result.value(QStringLiteral("rawSampleCount")).toLongLong() < 100 ||
        times.size() < 100 || voltages.isEmpty() || currents.isEmpty() ||
        !std::isfinite(voltages.last().toDouble()) || !hasSiVoltage ||
        !hasSiCurrent || !hasMeasuredPower ||
        std::abs(voltages.last().toDouble() - expectedCanvasVoltage) > 1.2) {
      std::cerr << "DP DC runner produced invalid or unexpected samples. "
                << "Expected final bus voltage near " << expectedCanvasVoltage
                << " V; got "
                << (voltages.isEmpty() ? -1.0 : voltages.last().toDouble())
                << " V; series="
                << result.value(QStringLiteral("plotSeries")).toList().size()
                << "; SI voltage=" << hasSiVoltage
                << "; SI current=" << hasSiCurrent
                << "; measured power=" << hasMeasuredPower << "; csv="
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

    QVariantMap closedCanvasConfiguration = canvasConfiguration;
    QVariantList closedComponents =
        closedCanvasConfiguration.value(QStringLiteral("emt3Components"))
            .toList();
    for (QVariant &entry : closedComponents) {
      QVariantMap component = entry.toMap();
      if (component.value(QStringLiteral("id")).toString() !=
          QStringLiteral("switch"))
        continue;
      QVariantMap parameters =
          component.value(QStringLiteral("parameters")).toMap();
      parameters.insert(QStringLiteral("closed"), true);
      component.insert(QStringLiteral("parameters"), parameters);
      entry = component;
    }
    closedCanvasConfiguration.insert(QStringLiteral("emt3Components"),
                                     closedComponents);
    const auto closedPreflight = GuiSimulationPreflight::prepare(
        QStringLiteral("DP-DC"), QStringLiteral("emt3-canvas"),
        closedCanvasConfiguration,
        closedCanvasConfiguration.value(QStringLiteral("guiLoggingOptions"))
            .toMap());
    if (!closedPreflight.errors.isEmpty()) {
      std::cerr
          << "Closed DP DC switch preflight failed: "
          << closedPreflight.errors.join(QStringLiteral("; ")).toStdString()
          << '\n';
      return 1;
    }
    const auto closedNetwork =
        closedPreflight.configuration
            .value(QStringLiteral("_canvasNetworkConfiguration"))
            .toMap();
    const auto closedSpec = GuiNetworkCase::parse(closedNetwork);
    const QVariantMap closedResult = GuiNetworkDcDpRunner::run(
        closedSpec, output.path(), QStringLiteral("DP_DC_SWITCH_CLOSED"), {},
        {});
    const QVariantList closedVoltage =
        closedResult.value(QStringLiteral("voltage")).toList();
    if (closedVoltage.isEmpty() ||
        !std::isfinite(closedVoltage.last().toDouble()) ||
        closedVoltage.last().toDouble() >= voltages.last().toDouble() - 5.0) {
      std::cerr << "DP DC SSN switch did not reduce load-bus voltage when "
                   "closed. Open/closed final voltage: "
                << (voltages.isEmpty() ? -1.0 : voltages.last().toDouble())
                << " / "
                << (closedVoltage.isEmpty() ? -1.0
                                            : closedVoltage.last().toDouble())
                << " V.\n";
      return 1;
    }
  } catch (const std::exception &error) {
    std::cerr << "DP DC runner threw: " << error.what() << '\n';
    return 1;
  }
  std::cout
      << "DP DC SSN source/PiLine/load/switch runner validation passed.\n";
  return 0;
}
