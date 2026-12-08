// SPDX-License-Identifier: MPL-2.0

#include "DpsimNetworkSpRunnerVerifier.h"

#include "ComponentModelRegistry.h"
#include "DpsimNetworkSpRunner.h"

#include <DPsim.h>
#include <dpsim-models/SP/SP_Ph1_SSN_Transformer.h>
#include <dpsim-models/SP/SP_Ph1_Transformer.h>

#include <QTemporaryDir>

#include <cmath>
#include <iostream>

namespace {
double runTransformerCircuit(bool useSsn) {
  auto primary = CPS::SimNode<CPS::Complex>::make(
      useSsn ? "ssn-primary" : "legacy-primary", CPS::PhaseType::Single);
  auto secondary = CPS::SimNode<CPS::Complex>::make(
      useSsn ? "ssn-secondary" : "legacy-secondary", CPS::PhaseType::Single);
  auto source = CPS::SP::Ph1::SSN::TheveninSource::make(
      useSsn ? "ssn-source" : "legacy-source");
  source->setParameters(CPS::Complex(230.0, 0.0), 0.1);
  source->connect({CPS::SP::SimNode::GND, primary});

  CPS::SimPowerComp<CPS::Complex>::Ptr transformer;
  if (useSsn) {
    auto model = CPS::SP::Ph1::SSN::Transformer::make(
        "ssn-transformer", "ssn-transformer", CPS::Logger::Level::off, true);
    model->setParameters(230.0, 115.0, 10000.0, 2.0, 0.0, 0.3, 5e-3);
    model->setMagnetizingBranch(0.01, 1e-3);
    transformer = model;
  } else {
    auto model = CPS::SP::Ph1::Transformer::make("legacy-transformer",
                                                 "legacy-transformer",
                                                 CPS::Logger::Level::off, true);
    model->setParameters(230.0, 115.0, 10000.0, 2.0, 0.0, 0.3, 5e-3);
    model->setMagnetizingBranch(0.01, 1e-3);
    transformer = model;
  }
  transformer->connect({primary, secondary});

  auto load =
      CPS::SP::Ph1::SSN::Resistor::make(useSsn ? "ssn-load" : "legacy-load");
  load->setParameters(500.0);
  load->connect({CPS::SP::SimNode::GND, secondary});

  CPS::SystemTopology topology(50.0, {primary, secondary},
                               {source, transformer, load});
  DPsim::Simulation simulation(useSsn ? "SP_SSN_TransformerComparison"
                                      : "SP_Legacy_TransformerComparison",
                               CPS::Logger::Level::off);
  simulation.setSystem(topology);
  simulation.setDomain(DPsim::Domain::SP);
  simulation.setTimeStep(1e-4);
  simulation.setFinalTime(1e-3);
  simulation.run();
  return std::abs(secondary->singleVoltage()) / 115.0;
}
} // namespace

int verifyDpsimNetworkSpRunner() {
  QTemporaryDir output;
  if (!output.isValid()) {
    std::cerr
        << "SP runner verifier could not create a temporary output dir.\n";
    return 1;
  }

  GuiNetworkCase::CaseSpec spec;
  spec.buses.push_back(
      {QStringLiteral("bus1"), QStringLiteral("Bus 1"), 0.5, 0.5, 230.0});
  spec.sourceBus = QStringLiteral("bus1");
  spec.sourceId = QStringLiteral("source");
  spec.sourceKind = QStringLiteral("network-injection");
  spec.voltage = 230.0;
  spec.sourceResistance = 0.35;
  spec.duration = 0.003;
  spec.timeStep = 1e-4;
  spec.shunts.push_back({QStringLiteral("load"), QStringLiteral("bus1"),
                         1.0 / 6.0, 0.0, QStringLiteral("6 ohm load")});

  try {
    if (componentModelForDomain(QStringLiteral("piecewise-linear-inductor"),
                                QStringLiteral("SP")) !=
        QStringLiteral("SP::Ph1::SSN::PiecewiseLinearInductor")) {
      std::cerr << "SP piecewise-linear inductor registry mapping failed.\n";
      return 1;
    }

    const QVariantMap result = GuiNetworkSp::run(
        spec, output.path(), QStringLiteral("SP_SSNRUNNER_VALIDATION"));
    const QVariantList voltages =
        result.value(QStringLiteral("voltagePu")).toList();
    const QVariantList voltageMagnitudesV =
        result.value(QStringLiteral("voltageV")).toList();
    constexpr double expected = 6.0 / (6.0 + 0.35);
    const bool valid =
        result.value(QStringLiteral("mode")).toString() ==
            QStringLiteral("SP") &&
        result.value(QStringLiteral("converged")).toBool() &&
        std::abs(result.value(QStringLiteral("durationSeconds")).toDouble() -
                 spec.duration) < 1e-12 &&
        voltages.size() == 1 && voltageMagnitudesV.size() == 1 &&
        std::abs(voltages.first().toDouble() - expected) < 1e-8;
    const bool validVoltageMagnitudeSI =
        voltageMagnitudesV.size() == 1 &&
        std::abs(voltageMagnitudesV.first().toDouble() - 230.0 * expected) <
            1e-6;
    if (!valid || !validVoltageMagnitudeSI) {
      std::cerr << "SP SSN source/shunt runner check failed; expected "
                << expected << " pu, got "
                << (voltages.isEmpty() ? -1.0 : voltages.first().toDouble())
                << " pu.\n";
      return 1;
    }

    GuiNetworkCase::CaseSpec saturableSpec = spec;
    saturableSpec.passives.push_back(
        {QStringLiteral("saturable"),
         QStringLiteral("piecewise-linear-inductor"),
         QStringLiteral("bus1"),
         0.01,
         {{QStringLiteral("kneeCurrentA"), 5.0},
          {QStringLiteral("saturationCurrentA"), 10.0},
          {QStringLiteral("saturationInductanceH"), 0.001}},
         QStringLiteral("Saturable inductor")});
    const QVariantMap saturableResult = GuiNetworkSp::run(
        saturableSpec, output.path(),
        QStringLiteral("SP_SSN_SATURABLE_INDUCTOR_VALIDATION"));
    const QVariantList saturableVoltages =
        saturableResult.value(QStringLiteral("voltagePu")).toList();
    if (saturableVoltages.size() != 1 ||
        !std::isfinite(saturableVoltages.first().toDouble()) ||
        saturableVoltages.first().toDouble() <= 0.0) {
      std::cerr << "SP SSN saturable inductor runner result is invalid.\n";
      return 1;
    }

    GuiNetworkCase::CaseSpec lineSpec;
    lineSpec.buses.push_back(
        {QStringLiteral("from"), QStringLiteral("Bus 1"), 0.3, 0.5, 230.0});
    lineSpec.buses.push_back(
        {QStringLiteral("to"), QStringLiteral("Bus 2"), 0.7, 0.5, 230.0});
    lineSpec.sourceBus = QStringLiteral("from");
    lineSpec.sourceId = QStringLiteral("source");
    lineSpec.voltage = 230.0;
    lineSpec.sourceResistance = 0.2;
    lineSpec.lines.push_back({QStringLiteral("line"), QStringLiteral("from"),
                              QStringLiteral("to"), 0.5, 2e-3, 10e-6,
                              QStringLiteral("ssn-pi-line"),
                              QStringLiteral("SSN PiLine"), 1e-6});
    lineSpec.shunts.push_back({QStringLiteral("load"), QStringLiteral("to"),
                               1.0 / 20.0, 0.0, QStringLiteral("20 ohm load")});
    const QVariantMap lineResult = GuiNetworkSp::run(
        lineSpec, output.path(), QStringLiteral("SP_SSNPILINE_VALIDATION"));
    const QVariantList lineVoltages =
        lineResult.value(QStringLiteral("voltagePu")).toList();
    if (lineVoltages.size() != 2 ||
        !std::isfinite(lineVoltages[0].toDouble()) ||
        !std::isfinite(lineVoltages[1].toDouble()) ||
        lineVoltages[0].toDouble() <= lineVoltages[1].toDouble() ||
        lineVoltages[1].toDouble() <= 0.0) {
      std::cerr << "SP SSN source/PiLine/load runner check failed.\n";
      return 1;
    }

    GuiNetworkCase::CaseSpec transformerSpec;
    transformerSpec.buses.push_back({QStringLiteral("primary"),
                                     QStringLiteral("Primary"), 0.3, 0.5,
                                     230.0});
    transformerSpec.buses.push_back({QStringLiteral("secondary"),
                                     QStringLiteral("Secondary"), 0.7, 0.5,
                                     115.0});
    transformerSpec.sourceBus = QStringLiteral("primary");
    transformerSpec.sourceId = QStringLiteral("source");
    transformerSpec.voltage = 230.0;
    transformerSpec.sourceResistance = 0.1;
    transformerSpec.transformers.push_back(
        {QStringLiteral("transformer"), QStringLiteral("primary"),
         QStringLiteral("secondary"), 230.0, 115.0, 10000.0, 2.0, 0.0, 1e-8,
         1e-9, 2e-9, 1e-9, QStringLiteral("ssn-transformer"),
         QStringLiteral("SSN Transformer")});
    transformerSpec.shunts.push_back({QStringLiteral("load"),
                                      QStringLiteral("secondary"), 1.0 / 500.0,
                                      0.0, QStringLiteral("500 ohm load")});
    if (componentModelForDomain(QStringLiteral("ssn-transformer"),
                                QStringLiteral("SP")) !=
        QStringLiteral("SP::Ph1::SSN::Transformer")) {
      std::cerr << "SP transformer SSN registry mapping failed.\n";
      return 1;
    }
    const QVariantMap transformerResult = GuiNetworkSp::run(
        transformerSpec, output.path(), QStringLiteral("SP_SSNTRANSFORMER"));
    const QVariantList transformerVoltages =
        transformerResult.value(QStringLiteral("voltagePu")).toList();
    const double legacyTransformerVoltage = runTransformerCircuit(false);
    const double ssnTransformerVoltage = runTransformerCircuit(true);
    if (transformerVoltages.size() != 2 ||
        !std::isfinite(transformerVoltages[0].toDouble()) ||
        !std::isfinite(transformerVoltages[1].toDouble()) ||
        transformerVoltages[0].toDouble() < 0.98 ||
        transformerVoltages[1].toDouble() < 0.98 ||
        transformerVoltages[1].toDouble() > 1.02 ||
        std::abs(ssnTransformerVoltage - legacyTransformerVoltage) > 1e-8) {
      std::cerr << "SP SSN transformer ratio/load check failed; pu voltages: "
                << (transformerVoltages.size() > 0
                        ? transformerVoltages[0].toDouble()
                        : -1.0)
                << ", "
                << (transformerVoltages.size() > 1
                        ? transformerVoltages[1].toDouble()
                        : -1.0)
                << "; SSN/legacy circuit comparison: " << ssnTransformerVoltage
                << " vs " << legacyTransformerVoltage << ".\n";
      return 1;
    }

    GuiNetworkCase::CaseSpec zeroResistanceTransformerSpec = transformerSpec;
    zeroResistanceTransformerSpec.transformers.front().resistance = 0.0;
    const QVariantMap zeroResistanceTransformerResult = GuiNetworkSp::run(
        zeroResistanceTransformerSpec, output.path(),
        QStringLiteral("SP_SSN_IDEAL_WINDING_RESISTANCE_VALIDATION"));
    const QVariantList zeroResistanceVoltages =
        zeroResistanceTransformerResult.value(QStringLiteral("voltagePu"))
            .toList();
    if (zeroResistanceVoltages.size() != 2 ||
        !std::isfinite(zeroResistanceVoltages[0].toDouble()) ||
        !std::isfinite(zeroResistanceVoltages[1].toDouble()) ||
        zeroResistanceVoltages[1].toDouble() <= 0.0) {
      std::cerr << "SP SSN transformer failed with zero winding resistance.\n";
      return 1;
    }

    GuiNetworkCase::CaseSpec lowToHighTransformerSpec;
    lowToHighTransformerSpec.buses.push_back(
        {QStringLiteral("low"), QStringLiteral("Low side"), 0.3, 0.5, 115.0});
    lowToHighTransformerSpec.buses.push_back(
        {QStringLiteral("high"), QStringLiteral("High side"), 0.7, 0.5, 230.0});
    lowToHighTransformerSpec.sourceBus = QStringLiteral("low");
    lowToHighTransformerSpec.sourceId = QStringLiteral("source");
    lowToHighTransformerSpec.voltage = 115.0;
    lowToHighTransformerSpec.sourceResistance = 0.1;
    lowToHighTransformerSpec.transformers.push_back(
        {QStringLiteral("step_up"), QStringLiteral("low"),
         QStringLiteral("high"), 115.0, 230.0, 10000.0, 0.5, 0.0, 1e-8, 1e-9,
         2e-9, 1e-9, QStringLiteral("ssn-transformer"),
         QStringLiteral("Low-to-high SSN Transformer")});
    lowToHighTransformerSpec.shunts.push_back(
        {QStringLiteral("load"), QStringLiteral("high"), 1.0 / 500.0, 0.0,
         QStringLiteral("500 ohm load")});
    const QVariantMap lowToHighResult =
        GuiNetworkSp::run(lowToHighTransformerSpec, output.path(),
                          QStringLiteral("SP_SSN_TRANSFORMER_LOW_TO_HIGH"));
    const QVariantList lowToHighVoltagePu =
        lowToHighResult.value(QStringLiteral("voltagePu")).toList();
    if (lowToHighVoltagePu.size() != 2 ||
        !std::isfinite(lowToHighVoltagePu[0].toDouble()) ||
        !std::isfinite(lowToHighVoltagePu[1].toDouble()) ||
        lowToHighVoltagePu[0].toDouble() < 0.98 ||
        lowToHighVoltagePu[1].toDouble() < 0.98 ||
        lowToHighVoltagePu[1].toDouble() > 1.02) {
      std::cerr << "SP SSN low-to-high transformer check failed; pu voltages: "
                << (lowToHighVoltagePu.size() > 0
                        ? lowToHighVoltagePu[0].toDouble()
                        : -1.0)
                << ", "
                << (lowToHighVoltagePu.size() > 1
                        ? lowToHighVoltagePu[1].toDouble()
                        : -1.0)
                << ".\n";
      return 1;
    }

    GuiNetworkCase::CaseSpec negativeReactanceTransformerSpec = transformerSpec;
    negativeReactanceTransformerSpec.transformers.front().inductance = -1e-3;
    const QVariantMap negativeReactanceTransformerResult = GuiNetworkSp::run(
        negativeReactanceTransformerSpec, output.path(),
        QStringLiteral("SP_SSN_NEGATIVE_LEAKAGE_REACTANCE_VALIDATION"));
    const QVariantList negativeReactanceVoltages =
        negativeReactanceTransformerResult.value(QStringLiteral("voltagePu"))
            .toList();
    if (negativeReactanceVoltages.size() != 2 ||
        !std::isfinite(negativeReactanceVoltages[0].toDouble()) ||
        !std::isfinite(negativeReactanceVoltages[1].toDouble()) ||
        negativeReactanceVoltages[1].toDouble() <= 0.0) {
      std::cerr << "SP SSN transformer failed with negative leakage "
                   "reactance.\n";
      return 1;
    }

    GuiNetworkCase::CaseSpec currentSourceSpec;
    currentSourceSpec.buses.push_back(
        {QStringLiteral("bus"), QStringLiteral("Bus 1"), 0.5, 0.5, 230.0});
    currentSourceSpec.sourceBus = QStringLiteral("bus");
    currentSourceSpec.sourceId = QStringLiteral("source");
    currentSourceSpec.voltage = 230.0;
    currentSourceSpec.sourceResistance = 0.35;
    currentSourceSpec.currentSources.push_back(
        {QStringLiteral("current-source"), QStringLiteral("bus"), 10000.0, 0.0,
         false, QStringLiteral("Current source")});
    if (componentModelForDomain(QStringLiteral("current-source"),
                                QStringLiteral("SP")) !=
        QStringLiteral("SP::Ph1::SSN::CurrentSource")) {
      std::cerr << "SP current-source SSN registry mapping failed.\n";
      return 1;
    }
    const QVariantMap currentSourceResult =
        GuiNetworkSp::run(currentSourceSpec, output.path(),
                          QStringLiteral("SP_SSNCURRENTSOURCE_VALIDATION"));
    const QVariantList currentSourceVoltages =
        currentSourceResult.value(QStringLiteral("voltagePu")).toList();
    constexpr double expectedCurrentSourceVoltage =
        (230.0 + 0.35 * 10000.0 / 230.0) / 230.0;
    if (currentSourceVoltages.size() != 1 ||
        std::abs(currentSourceVoltages.first().toDouble() -
                 expectedCurrentSourceVoltage) > 1e-8) {
      std::cerr << "SP SSN current-source voltage check failed; expected "
                << expectedCurrentSourceVoltage << " pu, got "
                << (currentSourceVoltages.isEmpty()
                        ? -1.0
                        : currentSourceVoltages.first().toDouble())
                << " pu.\n";
      return 1;
    }
    if (componentModelForDomain(QStringLiteral("controlled-current-source"),
                                QStringLiteral("SP")) !=
        QStringLiteral("SP::Ph1::SSN::CurrentSource")) {
      std::cerr
          << "SP controlled-current-source SSN registry mapping failed.\n";
      return 1;
    }
    currentSourceSpec.currentSources.front().controlled = true;
    const QVariantMap controlledCurrentSourceResult = GuiNetworkSp::run(
        currentSourceSpec, output.path(),
        QStringLiteral("SP_SSNCONTROLLEDCURRENTSOURCE_VALIDATION"));
    const QVariantList controlledCurrentSourceVoltages =
        controlledCurrentSourceResult.value(QStringLiteral("voltagePu"))
            .toList();
    if (controlledCurrentSourceVoltages.size() != 1 ||
        std::abs(controlledCurrentSourceVoltages.first().toDouble() -
                 expectedCurrentSourceVoltage) > 1e-8) {
      std::cerr
          << "SP controlled current-source operating-point check failed.\n";
      return 1;
    }

    GuiNetworkCase::CaseSpec switchEventSpec;
    switchEventSpec.buses.push_back({QStringLiteral("source-bus"),
                                     QStringLiteral("Source bus"), 0.3, 0.5,
                                     230.0});
    switchEventSpec.buses.push_back({QStringLiteral("load-bus"),
                                     QStringLiteral("Load bus"), 0.7, 0.5,
                                     230.0});
    switchEventSpec.sourceBus = QStringLiteral("source-bus");
    switchEventSpec.sourceId = QStringLiteral("source");
    switchEventSpec.voltage = 230.0;
    switchEventSpec.sourceResistance = 0.1;
    switchEventSpec.duration = 0.01;
    switchEventSpec.timeStep = 1e-4;
    switchEventSpec.switches.push_back(
        {QStringLiteral("tie"), QStringLiteral("source-bus"),
         QStringLiteral("load-bus"), 1e6, 1e-3, true, QStringLiteral("Tie")});
    switchEventSpec.shunts.push_back({QStringLiteral("load"),
                                      QStringLiteral("load-bus"), 1.0 / 10.0,
                                      0.0, QStringLiteral("10 ohm load")});
    switchEventSpec.events.push_back({QStringLiteral("switch"),
                                      QStringLiteral("tie"),
                                      {},
                                      0.005,
                                      0.0,
                                      false});
    bool rejectedSpEvent = false;
    try {
      (void)GuiNetworkSp::run(switchEventSpec, output.path(),
                              QStringLiteral("SP_SSN_EVENT_REJECTION"));
    } catch (const std::invalid_argument &) {
      rejectedSpEvent = true;
    }
    if (!rejectedSpEvent) {
      std::cerr << "SP accepted a scheduled event without applying it.\n";
      return 1;
    }

    GuiNetworkCase::CaseSpec inverterSpec;
    inverterSpec.buses.push_back(
        {QStringLiteral("bus"), QStringLiteral("Bus 1"), 0.5, 0.5, 230.0});
    inverterSpec.sourceBus = QStringLiteral("bus");
    inverterSpec.sourceId = QStringLiteral("source");
    inverterSpec.voltage = 230.0;
    inverterSpec.sourceResistance = 0.35;
    inverterSpec.generators.push_back({QStringLiteral("inverter"),
                                       QStringLiteral("bus"),
                                       20000.0,
                                       10000.0,
                                       0.0,
                                       230.0,
                                       QStringLiteral("vsi-state-space"),
                                       {},
                                       QStringLiteral("State-space inverter")});
    if (componentModelForDomain(QStringLiteral("vsi-state-space"),
                                QStringLiteral("SP")) !=
        QStringLiteral("SP::Ph1::SSN::PQInjection")) {
      std::cerr << "SP state-space inverter SSN registry mapping failed.\n";
      return 1;
    }
    const QVariantMap inverterResult =
        GuiNetworkSp::run(inverterSpec, output.path(),
                          QStringLiteral("SP_SSNINVERTER_VALIDATION"));
    const QVariantList inverterVoltages =
        inverterResult.value(QStringLiteral("voltagePu")).toList();
    if (inverterVoltages.size() != 1 ||
        std::abs(inverterVoltages.first().toDouble() -
                 expectedCurrentSourceVoltage) > 1e-8) {
      std::cerr << "SP SSN inverter operating-point check failed.\n";
      return 1;
    }

    for (const QString &kind :
         {QStringLiteral("ssn-gfl"), QStringLiteral("ssn-gfl-split"),
          QStringLiteral("ssn-gfm"),
          QStringLiteral("synchronous-generator-4vbr"),
          QStringLiteral("ssn-synchronous-generator")}) {
      const QString expectedModel =
          kind.contains(QStringLiteral("synchronous-generator"))
              ? QStringLiteral("SP::Ph1::SSN::SynchronGenerator")
              : QStringLiteral("SP::Ph1::SSN::PQInjection");
      if (componentModelForDomain(kind, QStringLiteral("SP")) !=
          expectedModel) {
        std::cerr << "SP SSN operating-point mapping failed for "
                  << kind.toStdString() << ".\n";
        return 1;
      }
      auto steadyStateSpec = inverterSpec;
      steadyStateSpec.generators.front().modelKind = kind;
      const QVariantMap steadyStateResult = GuiNetworkSp::run(
          steadyStateSpec, output.path(),
          QStringLiteral("SP_SSN_") + kind + QStringLiteral("_VALIDATION"));
      const QVariantList steadyStateVoltages =
          steadyStateResult.value(QStringLiteral("voltagePu")).toList();
      if (steadyStateVoltages.size() != 1 ||
          std::abs(steadyStateVoltages.first().toDouble() -
                   expectedCurrentSourceVoltage) > 1e-8) {
        std::cerr << "SP steady-state P/Q equivalent failed for "
                  << kind.toStdString() << ".\n";
        return 1;
      }
    }
  } catch (const std::exception &error) {
    std::cerr << "SP SSN runner threw: " << error.what() << '\n';
    return 1;
  }

  std::cout << "SP single-phase SSN runner source/shunt/pi-line/transformer/"
               "current-source/GFL/GFM/generator validation passed.\n";
  return 0;
}
