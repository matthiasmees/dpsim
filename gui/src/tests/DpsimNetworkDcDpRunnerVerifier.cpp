// SPDX-License-Identifier: MPL-2.0

#include "DpsimNetworkDcDpRunnerVerifier.h"

#include "ComponentModelRegistry.h"
#include "ComponentParameterEditor.h"
#include "DpsimNetworkCaseSpec.h"
#include "DpsimNetworkDcDpRunner.h"
#include "DpsimNetworkDcPowerFlow.h"
#include "DpsimNetworkRunner.h"
#include "GuiDefaultNetworkConfiguration.h"
#include "GuiSimulationPreflight.h"
#include "SimulationAdapter.h"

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
          QStringLiteral("DP::DC::SSN::Switch") &&
      componentModelForDomain(QStringLiteral("controlled-current-source"),
                              QStringLiteral("DP-DC")) ==
          QStringLiteral("DP::DC::SSN::CurrentSource") &&
      componentModelForDomain(QStringLiteral("ssn-transformer"),
                              QStringLiteral("DP-DC")) ==
          QStringLiteral("DP::DC::SSN::Transformer");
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

    QVariantMap sourceStepConfiguration = configuration;
    sourceStepConfiguration.insert(
        QStringLiteral("events"),
        QVariantList{QVariantMap{
            {QStringLiteral("type"), QStringLiteral("setpoint")},
            {QStringLiteral("target"), QStringLiteral("grid")},
            {QStringLiteral("parameter"), QStringLiteral("voltageV")},
            {QStringLiteral("timeSeconds"), 0.01},
            {QStringLiteral("value"), 50.0}}});
    const auto sourceStepSpec = GuiNetworkCase::parse(sourceStepConfiguration);
    const QVariantMap sourceStepResult = GuiNetworkDcDpRunner::run(
        sourceStepSpec, output.path(),
        QStringLiteral("DP_DC_SOURCE_VOLTAGE_STEP_VALIDATION"), {}, {});
    const QVariantList sourceStepVoltage =
        sourceStepResult.value(QStringLiteral("voltage")).toList();
    const double expectedSteppedVoltage = 50.0 * 20.0 / 21.0;
    if (sourceStepVoltage.isEmpty() ||
        !std::isfinite(sourceStepVoltage.last().toDouble()) ||
        std::abs(sourceStepVoltage.last().toDouble() - expectedSteppedVoltage) >
            0.1) {
      std::cerr << "DP DC SSN GUI source-voltage setpoint did not produce the "
                   "analytical load-bus voltage. Expected "
                << expectedSteppedVoltage << " V; got "
                << (sourceStepVoltage.isEmpty()
                        ? -1.0
                        : sourceStepVoltage.last().toDouble())
                << " V.\n";
      return 1;
    }

    // A DC PiLine may be purely resistive; the SSN composite omits the
    // inductor and its virtual node when L=0. Keep the case validator aligned
    // with that model capability and verify the assembled runner path.
    QVariantMap resistiveLineConfiguration = configuration;
    QVariantMap resistiveLine =
        resistiveLineConfiguration.value(QStringLiteral("lines"))
            .toList()
            .front()
            .toMap();
    resistiveLine.insert(QStringLiteral("inductanceH"), 0.0);
    resistiveLine.insert(QStringLiteral("capacitanceF"), 0.0);
    resistiveLineConfiguration.insert(QStringLiteral("lines"),
                                      QVariantList{resistiveLine});
    const auto resistiveLineSpec =
        GuiNetworkCase::parse(resistiveLineConfiguration);
    const QVariantMap resistiveLineResult = GuiNetworkDcDpRunner::run(
        resistiveLineSpec, output.path(),
        QStringLiteral("DP_DC_RESISTIVE_LINE_VALIDATION"), {}, {});
    const QVariantList resistiveLineVoltage =
        resistiveLineResult.value(QStringLiteral("voltage")).toList();
    if (resistiveLineVoltage.isEmpty() ||
        !std::isfinite(resistiveLineVoltage.last().toDouble()) ||
        std::abs(resistiveLineVoltage.last().toDouble() - expectedVoltage) >
            0.1) {
      std::cerr << "DP DC SSN resistive-only line did not converge to its "
                   "analytic operating point.\n";
      return 1;
    }

    QVariantMap transformerConfiguration = configuration;
    transformerConfiguration.insert(QStringLiteral("lines"), QVariantList{});
    transformerConfiguration.insert(QStringLiteral("loads"), QVariantList{});
    QVariantList transformerBuses =
        transformerConfiguration.value(QStringLiteral("buses")).toList();
    QVariantMap transformerLoadBus = transformerBuses[1].toMap();
    transformerLoadBus.insert(QStringLiteral("nominalVoltageV"), 96.0);
    transformerBuses[1] = transformerLoadBus;
    transformerConfiguration.insert(QStringLiteral("buses"), transformerBuses);
    transformerConfiguration.insert(
        QStringLiteral("resistors"),
        QVariantList{
            QVariantMap{{QStringLiteral("id"), QStringLiteral("dc-load")},
                        {QStringLiteral("from"), QStringLiteral("bus2")},
                        {QStringLiteral("resistanceOhm"), 20.0}}});
    transformerConfiguration.insert(
        QStringLiteral("transformers"),
        QVariantList{QVariantMap{
            {QStringLiteral("id"), QStringLiteral("dc-transformer")},
            {QStringLiteral("from"), QStringLiteral("bus1")},
            {QStringLiteral("to"), QStringLiteral("bus2")},
            {QStringLiteral("nominalVoltagePrimaryV"), 48.0},
            {QStringLiteral("nominalVoltageSecondaryV"), 96.0},
            {QStringLiteral("ratedPowerVA"), 1e3},
            {QStringLiteral("ratioAbs"), 0.5},
            {QStringLiteral("resistanceOhm"), 0.5},
            {QStringLiteral("inductanceH"), 0.0},
            {QStringLiteral("noLoadCurrentPu"), 0.01},
            {QStringLiteral("noLoadLossPu"), 0.001}}});
    const auto transformerSpec =
        GuiNetworkCase::parse(transformerConfiguration);
    const QVariantMap transformerResult = GuiNetworkDcDpRunner::run(
        transformerSpec, output.path(),
        QStringLiteral("DP_DC_TRANSFORMER_VALIDATION"), {}, {});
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
    if (transformerVoltage.isEmpty() ||
        !std::isfinite(transformerVoltage.last().toDouble()) ||
        std::abs(transformerVoltage.last().toDouble() - 80.0) > 0.1 ||
        !secondaryCurrentLogged) {
      std::cerr << "DP DC SSN transformer runner did not converge to its "
                   "analytical step-up result (80 V) or omitted its "
                   "secondary-current trace.\n";
      return 1;
    }

    QVariantMap controlledSourceConfiguration = configuration;
    controlledSourceConfiguration.insert(
        QStringLiteral("currentSources"),
        QVariantList{QVariantMap{
            {QStringLiteral("id"), QStringLiteral("controlled-source")},
            {QStringLiteral("bus"), QStringLiteral("bus2")},
            {QStringLiteral("activePowerKw"), 0.0},
            {QStringLiteral("reactivePowerKvar"), 0.0},
            {QStringLiteral("controlled"), true}}});
    controlledSourceConfiguration.insert(
        QStringLiteral("events"),
        QVariantList{QVariantMap{
            {QStringLiteral("type"), QStringLiteral("setpoint")},
            {QStringLiteral("target"), QStringLiteral("controlled-source")},
            {QStringLiteral("parameter"), QStringLiteral("activePowerW")},
            {QStringLiteral("timeSeconds"), 0.01},
            {QStringLiteral("value"), 100.0}}});
    const auto controlledSourceSpec =
        GuiNetworkCase::parse(controlledSourceConfiguration);
    const QVariantMap controlledSourceResult = GuiNetworkDcDpRunner::run(
        controlledSourceSpec, output.path(),
        QStringLiteral("DP_DC_CONTROLLED_SOURCE"), {}, {});
    const QVariantList controlledSourceVoltage =
        controlledSourceResult.value(QStringLiteral("voltage")).toList();
    if (controlledSourceVoltage.isEmpty() ||
        std::abs(controlledSourceVoltage.last().toDouble() -
                 directVoltage.last().toDouble()) < 1.0) {
      std::cerr << "DP DC controlled current-source power setpoint did not "
                   "change the bus voltage.\n";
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

    QVariantMap pqLoadStepConfiguration = canvasConfiguration;
    pqLoadStepConfiguration.insert(
        QStringLiteral("events"),
        QVariantList{QVariantMap{
            {QStringLiteral("type"), QStringLiteral("load-step")},
            {QStringLiteral("target"), QStringLiteral("pq")},
            {QStringLiteral("parameter"), QStringLiteral("activePowerW")},
            {QStringLiteral("timeSeconds"), 0.01},
            {QStringLiteral("value"), 100.0}}});
    const auto pqLoadStepPreflight = GuiSimulationPreflight::prepare(
        QStringLiteral("DP-DC"), QStringLiteral("emt3-canvas"),
        pqLoadStepConfiguration,
        pqLoadStepConfiguration.value(QStringLiteral("guiLoggingOptions"))
            .toMap());
    if (!pqLoadStepPreflight.errors.isEmpty()) {
      std::cerr
          << "DP DC PQ-load step preflight failed: "
          << pqLoadStepPreflight.errors.join(QStringLiteral("; ")).toStdString()
          << '\n';
      return 1;
    }
    const auto pqLoadStepNetwork =
        pqLoadStepPreflight.configuration
            .value(QStringLiteral("_canvasNetworkConfiguration"))
            .toMap();
    const auto pqLoadStepSpec = GuiNetworkCase::parse(pqLoadStepNetwork);
    const QVariantMap pqLoadStepResult =
        GuiNetworkDcDpRunner::run(pqLoadStepSpec, output.path(),
                                  QStringLiteral("DP_DC_PQ_LOAD_STEP"), {}, {});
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
        std::abs(measuredPqPowerValues.last().toDouble() - 100.0) > 0.1) {
      std::cerr << "DP-DC PQ load-step did not update measured power to "
                   "100 W.\n";
      return 1;
    }

    QVariantMap closedCanvasConfiguration = canvasConfiguration;
    closedCanvasConfiguration.insert(
        QStringLiteral("events"),
        QVariantList{
            QVariantMap{{QStringLiteral("type"), QStringLiteral("switch")},
                        {QStringLiteral("target"), QStringLiteral("switch")},
                        {QStringLiteral("parameter"), QStringLiteral("closed")},
                        {QStringLiteral("timeSeconds"), 0.01},
                        {QStringLiteral("value"), true},
                        {QStringLiteral("state"), true}}});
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
      std::cerr << "Scheduled DP DC SSN switch closure did not reduce "
                   "load-bus voltage. Open/closed final voltage: "
                << (voltages.isEmpty() ? -1.0 : voltages.last().toDouble())
                << " / "
                << (closedVoltage.isEmpty() ? -1.0
                                            : closedVoltage.last().toDouble())
                << " V.\n";
      return 1;
    }

    // Exercise the new mixed ABC/DC DP path end to end through the generic
    // network runner. One voltage-regulating station feeds a resistive DC
    // link; its DC power-flow result must initialize the AC-side GFL/PQ
    // equivalent and the transient MMC in the same DP MNA system.
    const QVariantMap hybridConfiguration{
        {QStringLiteral("templateId"), QStringLiteral("cim-import")},
        {QStringLiteral("sourceBus"), QStringLiteral("ac1")},
        {QStringLiteral("sourceId"), QStringLiteral("grid")},
        {QStringLiteral("sourceKind"), QStringLiteral("network-injection")},
        {QStringLiteral("sourceVoltageKv"), 400.0},
        {QStringLiteral("sourceResistanceOhm"), 0.01},
        {QStringLiteral("frequencyHz"), 50.0},
        {QStringLiteral("timeStepSeconds"), 1e-3},
        {QStringLiteral("simulationTimeSeconds"), 0.004},
        {QStringLiteral("plotBus"), QStringLiteral("ac2")},
        {QStringLiteral("buses"),
         QVariantList{
             QVariantMap{{QStringLiteral("id"), QStringLiteral("ac1")},
                         {QStringLiteral("name"), QStringLiteral("AC source")},
                         {QStringLiteral("nominalVoltageV"), 400e3}},
             QVariantMap{{QStringLiteral("id"), QStringLiteral("ac2")},
                         {QStringLiteral("name"), QStringLiteral("AC station")},
                         {QStringLiteral("nominalVoltageV"), 400e3}}}},
        {QStringLiteral("lines"),
         QVariantList{QVariantMap{
             {QStringLiteral("id"), QStringLiteral("ac-line")},
             {QStringLiteral("from"), QStringLiteral("ac1")},
             {QStringLiteral("to"), QStringLiteral("ac2")},
             {QStringLiteral("modelKind"), QStringLiteral("ssn-pi-line")},
             {QStringLiteral("resistanceOhm"), 0.01},
             {QStringLiteral("inductanceH"), 1e-4},
             {QStringLiteral("capacitanceF"), 0.0}}}},
        {QStringLiteral("generators"),
         QVariantList{QVariantMap{
             {QStringLiteral("id"), QStringLiteral("converter")},
             {QStringLiteral("name"), QStringLiteral("MMC station")},
             {QStringLiteral("modelKind"), QStringLiteral("ssn-gfl")},
             {QStringLiteral("bus"), QStringLiteral("ac2")},
             {QStringLiteral("ratedPowerVA"), 10e6},
             {QStringLiteral("voltageV"), 400e3},
             {QStringLiteral("activePowerW"), 0.0},
             {QStringLiteral("reactivePowerVar"), 0.0},
             {QStringLiteral("modelParameters"),
              QVariantMap{
                  {QStringLiteral("powerFlowRole"), QStringLiteral("PQ")}}}}}},
        {QStringLiteral("dcBuses"),
         QVariantList{
             QVariantMap{{QStringLiteral("id"), QStringLiteral("dc-plus")},
                         {QStringLiteral("name"), QStringLiteral("DC +")},
                         {QStringLiteral("initialVoltageV"), 300e3}},
             QVariantMap{{QStringLiteral("id"), QStringLiteral("dc-minus")},
                         {QStringLiteral("name"), QStringLiteral("DC -")},
                         {QStringLiteral("grounded"), true}}}},
        {QStringLiteral("dcLines"),
         QVariantList{QVariantMap{
             {QStringLiteral("id"), QStringLiteral("dc-load-branch")},
             {QStringLiteral("from"), QStringLiteral("dc-plus")},
             {QStringLiteral("to"), QStringLiteral("dc-minus")},
             {QStringLiteral("resistanceOhm"), 9000.0}}}},
        {QStringLiteral("hvdcConverters"),
         QVariantList{QVariantMap{
             {QStringLiteral("id"), QStringLiteral("converter")},
             {QStringLiteral("name"), QStringLiteral("MMC station")},
             {QStringLiteral("converterType"), QStringLiteral("VsConverter")},
             {QStringLiteral("acBus"), QStringLiteral("ac2")},
             {QStringLiteral("ratedPowerVA"), 10e6},
             {QStringLiteral("ratedDcVoltageV"), 300e3},
             {QStringLiteral("dcVoltageSetpointV"), 300e3},
             {QStringLiteral("dcTerminals"),
              QVariantList{QVariantMap{{QStringLiteral("bus"),
                                        QStringLiteral("dc-plus")},
                                       {QStringLiteral("sequenceNumber"), 2}},
                           QVariantMap{{QStringLiteral("bus"),
                                        QStringLiteral("dc-minus")},
                                       {QStringLiteral("sequenceNumber"), 3}}}},
             {QStringLiteral("controls"),
              QVariantMap{
                  {QStringLiteral("pPccControl"), QStringLiteral("udc")},
                  {QStringLiteral("targetUdcV"), 300e3}}}}}},
        {QStringLiteral("guiLoggingOptions"),
         QVariantMap{{QStringLiteral("powerMeasurements"), true}}}};
    const QVariantMap hybridResult =
        DpsimNetworkRunner{}.run(QStringLiteral("DP"), hybridConfiguration);
    const QVariantList hybridTimes = hybridResult.value("time").toList();
    const QVariantList hybridSeries = hybridResult.value("plotSeries").toList();
    const auto dcVoltageSeries = std::find_if(
        hybridSeries.cbegin(), hybridSeries.cend(), [](const QVariant &entry) {
          return entry.toMap().value("name").toString().contains(
              QStringLiteral("DC voltage"), Qt::CaseInsensitive);
        });
    if (hybridTimes.size() < 3 || !hybridResult.value("sampleCount").toInt() ||
        dcVoltageSeries == hybridSeries.cend()) {
      std::cerr << "Mixed AC/DC DP HVDC runner did not return MMC/DC result "
                   "series.\n";
      return 1;
    }
    QVariantMap emtHybridConfiguration = hybridConfiguration;
    emtHybridConfiguration.insert(QStringLiteral("timeStepSeconds"), 20e-6);
    emtHybridConfiguration.insert(QStringLiteral("simulationTimeSeconds"),
                                  200e-6);
    const QVariantMap emtHybridResult =
        DpsimNetworkRunner{}.run(QStringLiteral("EMT"), emtHybridConfiguration);
    const QVariantList emtHybridSeries =
        emtHybridResult.value("plotSeries").toList();
    const auto emtDcVoltageSeries =
        std::find_if(emtHybridSeries.cbegin(), emtHybridSeries.cend(),
                     [](const QVariant &entry) {
                       return entry.toMap().value("name").toString().contains(
                           QStringLiteral("DC voltage"), Qt::CaseInsensitive);
                     });
    if (emtHybridResult.value("sampleCount").toInt() < 2 ||
        emtDcVoltageSeries == emtHybridSeries.cend() ||
        emtDcVoltageSeries->toMap().value("values").toList().size() < 2) {
      std::cerr << "Mixed AC/DC EMT HVDC runner did not return MMC/DC result "
                   "series.\n";
      return 1;
    }
    std::cout
        << "Mixed AC/DC DP and EMT MMC network-runner smoke checks passed.\n";

    DpsimSimulationAdapter simulationAdapter;
    QVariantMap builtInHvdc;
    bool hvdcLibraryEntryFound = false;
    for (const QVariant &entry : simulationAdapter.templates()) {
      const QVariantMap descriptor = entry.toMap();
      if (descriptor.value(QStringLiteral("id")).toString() !=
          QStringLiteral("hvdc-transmission"))
        continue;
      builtInHvdc =
          descriptor.value(QStringLiteral("initialConfiguration")).toMap();
      const QStringList modes =
          descriptor.value(QStringLiteral("modes")).toStringList();
      hvdcLibraryEntryFound = !builtInHvdc.isEmpty() &&
                              modes.contains(QStringLiteral("PF")) &&
                              modes.contains(QStringLiteral("DP")) &&
                              modes.contains(QStringLiteral("EMT"));
      break;
    }
    if (!hvdcLibraryEntryFound) {
      std::cerr
          << "Built-in HVDC library descriptor is missing or incomplete.\n";
      return 1;
    }
    builtInHvdc.insert(QStringLiteral("timeStepSeconds"), 20e-6);
    builtInHvdc.insert(QStringLiteral("simulationTimeSeconds"), 0.1);
    const bool mmcSetpointsVisible =
        ComponentParameterEditor::isDisplayable(
            builtInHvdc, QStringLiteral("converter-a"),
            QStringLiteral("activePowerW"), QStringLiteral("ssn-mmc"),
            QStringLiteral("generators")) &&
        ComponentParameterEditor::isDisplayable(
            builtInHvdc, QStringLiteral("converter-a"),
            QStringLiteral("reactivePowerVar"), QStringLiteral("ssn-mmc"),
            QStringLiteral("generators")) &&
        ComponentParameterEditor::isDisplayable(
            builtInHvdc, QStringLiteral("converter-a"),
            QStringLiteral("dcVoltageSetpointV"), QStringLiteral("ssn-mmc"),
            QStringLiteral("generators")) &&
        ComponentParameterEditor::isEditable(
            builtInHvdc, QStringLiteral("hvdc-transmission"),
            QStringLiteral("converter-a"),
            QStringLiteral("dcVoltageSetpointV"));
    QVariantMap editedMmc = builtInHvdc;
    const ComponentParameterEditResult mmcSetpointEdit =
        ComponentParameterEditor::apply(
            editedMmc, QStringLiteral("hvdc-transmission"),
            QStringLiteral("ssn-mmc"), QStringLiteral("converter-a"),
            QStringLiteral("activePowerW"), -25e6);
    const QVariantMap editedMmcGenerator =
        editedMmc.value(QStringLiteral("generators")).toList().front().toMap();
    const QVariantMap editedMmcConverter =
        editedMmc.value(QStringLiteral("hvdcConverters"))
            .toList()
            .front()
            .toMap();
    const bool mmcSetpointWriteback =
        mmcSetpointEdit.accepted &&
        editedMmcGenerator.value(QStringLiteral("activePowerW")).toDouble() ==
            -25e6 &&
        editedMmcConverter.value(QStringLiteral("dcActivePowerInjectionW"))
                .toDouble() == -25e6;
    if (!mmcSetpointsVisible || !mmcSetpointWriteback) {
      std::cerr << "Built-in MMC parameter fields or setpoint writeback are "
                   "missing.\n";
      return 1;
    }

    // Imported and built-in equipment can put values in three different
    // nested maps. The Parameter Overview must discover them regardless of
    // whether the component also has top-level values.
    const QVariantMap nestedParameterConfiguration{
        {QStringLiteral("generators"),
         QVariantList{QVariantMap{
             {QStringLiteral("id"), QStringLiteral("nested-mmc")},
             {QStringLiteral("modelKind"), QStringLiteral("ssn-mmc")},
             {QStringLiteral("ratedPowerVA"), 500e6},
             {QStringLiteral("parameters"),
              QVariantMap{{QStringLiteral("filterInductanceH"), 0.02}}},
             {QStringLiteral("modelParameters"),
              QVariantMap{{QStringLiteral("inertiaSeconds"), 4.0}}},
             {QStringLiteral("controls"),
              QVariantMap{{QStringLiteral("targetUdcV"), 640e3}}}}}}};
    const bool nestedParametersVisible =
        ComponentParameterEditor::isDisplayable(
            nestedParameterConfiguration, QStringLiteral("nested-mmc"),
            QStringLiteral("ratedPowerVA"), QStringLiteral("ssn-mmc"),
            QStringLiteral("generators")) &&
        ComponentParameterEditor::isDisplayable(
            nestedParameterConfiguration, QStringLiteral("nested-mmc"),
            QStringLiteral("filterInductanceH"), QStringLiteral("ssn-mmc"),
            QStringLiteral("generators")) &&
        ComponentParameterEditor::isDisplayable(
            nestedParameterConfiguration, QStringLiteral("nested-mmc"),
            QStringLiteral("inertiaSeconds"), QStringLiteral("ssn-mmc"),
            QStringLiteral("generators")) &&
        ComponentParameterEditor::isDisplayable(
            nestedParameterConfiguration, QStringLiteral("nested-mmc"),
            QStringLiteral("targetUdcV"), QStringLiteral("ssn-mmc"),
            QStringLiteral("generators"));
    if (!nestedParametersVisible) {
      std::cerr << "Parameter Overview did not expose top-level, model, "
                   "and control values together.\n";
      return 1;
    }
    const auto builtInSpec = GuiNetworkCase::parse(builtInHvdc);
    const auto builtInDcPf = GuiNetworkDcPowerFlow::solve(builtInSpec);
    if (!builtInDcPf.converged || builtInDcPf.busVoltagesV.size() != 4) {
      std::cerr << "Built-in HVDC DC power flow failed: "
                << builtInDcPf.error.toStdString() << '\n';
      return 1;
    }
    const double stationAPoleToPole =
        builtInDcPf.busVoltagesV[0] - builtInDcPf.busVoltagesV[2];
    const double stationBPoleToPole =
        builtInDcPf.busVoltagesV[1] - builtInDcPf.busVoltagesV[3];
    const double dcPowerBalance =
        std::accumulate(builtInDcPf.converterPowersW.cbegin(),
                        builtInDcPf.converterPowersW.cend(), 0.0);
    const double positivePoleCurrent =
        (builtInDcPf.busVoltagesV[0] - builtInDcPf.busVoltagesV[1]) / 0.5;
    const double negativePoleCurrent =
        (builtInDcPf.busVoltagesV[2] - builtInDcPf.busVoltagesV[3]) / 0.5;
    const double expectedCableLoss =
        0.5 * (positivePoleCurrent * positivePoleCurrent +
               negativePoleCurrent * negativePoleCurrent);
    if (stationAPoleToPole < 600e3 || stationAPoleToPole > 680e3 ||
        stationBPoleToPole < 600e3 || stationBPoleToPole > 680e3 ||
        std::abs(dcPowerBalance - expectedCableLoss) > 0.1e6) {
      std::cerr
          << "Built-in HVDC DC PF returned an implausible pole voltage or "
             "converter power balance (pole V="
          << stationAPoleToPole << ", " << stationBPoleToPole
          << ", converter balance=" << dcPowerBalance << ").\n";
      return 1;
    }
    const auto pfResult = simulationAdapter.run(
        QStringLiteral("PF"), QStringLiteral("hvdc-transmission"), builtInHvdc);
    if (!pfResult.value(QStringLiteral("converged")).toBool()) {
      std::cerr << "Built-in AC/DC HVDC case did not converge in PF.\n";
      return 1;
    }
    const auto spResult = simulationAdapter.run(
        QStringLiteral("SP"), QStringLiteral("hvdc-transmission"), builtInHvdc);
    if (!spResult.value(QStringLiteral("converged")).toBool() ||
        spResult.value(QStringLiteral("voltageV")).toList().size() !=
            static_cast<qsizetype>(builtInSpec.buses.size())) {
      std::cerr << "Built-in AC/DC HVDC case did not produce an SP result.\n";
      return 1;
    }
    const auto dpResult = simulationAdapter.run(
        QStringLiteral("DP"), QStringLiteral("hvdc-transmission"), builtInHvdc);
    const QVariantList dpSeries =
        dpResult.value(QStringLiteral("plotSeries")).toList();
    int dpDcVoltageSeriesCount = 0;
    bool dpDcVoltagePlausible = true;
    for (const QVariant &entry : dpSeries) {
      const QVariantMap series = entry.toMap();
      if (!series.value(QStringLiteral("name"))
               .toString()
               .contains(QStringLiteral("DC voltage"), Qt::CaseInsensitive))
        continue;
      ++dpDcVoltageSeriesCount;
      const QVariantList values =
          series.value(QStringLiteral("values")).toList();
      dpDcVoltagePlausible =
          dpDcVoltagePlausible && values.size() > 2 &&
          std::all_of(values.cbegin() + 1, values.cend(),
                      [](const QVariant &value) {
                        const double voltage = value.toDouble();
                        return std::isfinite(voltage) && voltage >= 600e3 &&
                               voltage <= 680e3;
                      });
    }
    if (!dpResult.value(QStringLiteral("sampleCount")).toInt() ||
        dpDcVoltageSeriesCount < 2 || !dpDcVoltagePlausible) {
      std::cerr << "Built-in AC/DC HVDC case did not produce plausible DP "
                   "MMC/DC logs across the run.\n";
      return 1;
    }
    const auto emtResult =
        simulationAdapter.run(QStringLiteral("EMT"),
                              QStringLiteral("hvdc-transmission"), builtInHvdc);
    const QVariantList emtSeries =
        emtResult.value(QStringLiteral("plotSeries")).toList();
    int emtDcVoltageSeriesCount = 0;
    bool emtDcVoltagePlausible = true;
    for (const QVariant &entry : emtSeries) {
      const QVariantMap series = entry.toMap();
      if (!series.value(QStringLiteral("name"))
               .toString()
               .contains(QStringLiteral("DC voltage"), Qt::CaseInsensitive))
        continue;
      ++emtDcVoltageSeriesCount;
      const QVariantList values =
          series.value(QStringLiteral("values")).toList();
      emtDcVoltagePlausible =
          emtDcVoltagePlausible && values.size() > 2 &&
          std::all_of(values.cbegin(), values.cend(),
                      [](const QVariant &value) {
                        const double voltage = value.toDouble();
                        return std::isfinite(voltage) && voltage >= 600e3 &&
                               voltage <= 680e3;
                      });
    }
    if (emtResult.value(QStringLiteral("sampleCount")).toInt() < 2 ||
        emtDcVoltageSeriesCount < 2 || !emtDcVoltagePlausible) {
      std::cerr
          << "Built-in AC/DC HVDC case did not produce EMT MMC/DC logs. "
          << "samples="
          << emtResult.value(QStringLiteral("sampleCount")).toInt()
          << ", series=" << emtSeries.size() << ", error="
          << emtResult.value(QStringLiteral("error")).toString().toStdString()
          << ", message="
          << emtResult.value(QStringLiteral("message")).toString().toStdString()
          << ".\n";
      return 1;
    }
    std::cout << "Built-in HVDC case converged in PF and retained plausible "
                 "DP/EMT DC voltages over 0.1 s.\n";
  } catch (const std::exception &error) {
    std::cerr << "DP DC runner threw: " << error.what() << '\n';
    return 1;
  }
  std::cout
      << "DP DC SSN source/PiLine/load/transformer/switch/setpoint validation "
         "passed.\n";
  return 0;
}
