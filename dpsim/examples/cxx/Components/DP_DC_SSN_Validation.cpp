// SPDX-License-Identifier: MPL-2.0
#include <DPsim.h>
#include <dpsim-models/DP/DP_DC_SSN_Capacitor.h>
#include <dpsim-models/DP/DP_DC_SSN_ConstantPowerLoad.h>
#include <dpsim-models/DP/DP_DC_SSN_CurrentSource.h>
#include <dpsim-models/DP/DP_DC_SSN_Inductor.h>
#include <dpsim-models/DP/DP_DC_SSN_PiLine.h>
#include <dpsim-models/DP/DP_DC_SSN_Resistor.h>
#include <dpsim-models/DP/DP_DC_SSN_Switch.h>
#include <dpsim-models/DP/DP_DC_SSN_TheveninSource.h>
#include <dpsim-models/DP/DP_DC_SSN_Transformer.h>
#include <dpsim-models/DP/DP_Ph1_Capacitor.h>
#include <dpsim-models/DP/DP_Ph1_CurrentSource.h>
#include <dpsim-models/DP/DP_Ph1_Inductor.h>
#include <dpsim-models/DP/DP_Ph1_Resistor.h>
#include <dpsim-models/DP/DP_Ph1_VoltageSource.h>

#include <cmath>
#include <iostream>
#include <stdexcept>
#include <utility>

namespace {
using namespace CPS;

struct SourceStepResult {
  Real initialBusVoltage;
  Real finalBusVoltage;
};

SourceStepResult runSsnSourceStepCircuit() {
  constexpr Real timeStep = 1e-4;
  constexpr Real stepTime = 5e-3;
  auto bus = DP::SimNode::make("ssn_dc_step_bus", PhaseType::DC);
  auto source = DP::DC::SSN::TheveninSource::make("ssn_dc_step_source");
  source->setParameters(100.0, 1.0);
  source->connect({DP::SimNode::GND, bus});

  auto load = DP::DC::SSN::Resistor::make("ssn_dc_step_load");
  load->setParameters(10.0);
  load->connect({DP::SimNode::GND, bus});

  SystemTopology topology(0.0, {bus}, {source, load});
  DPsim::Simulation simulation("DP_DC_SSN_SourceStep_Validation",
                               Logger::Level::off);
  simulation.setSystem(topology);
  simulation.setDomain(DPsim::Domain::DP);
  simulation.setTimeStep(timeStep);
  simulation.setFinalTime(0.01);
  simulation.initialize();

  simulation.start();
  simulation.step();
  const Real initialVoltage = bus->singleVoltage(PhaseType::DC).real();
  Bool sourceChanged = false;
  while (simulation.time() < simulation.finalTime()) {
    if (!sourceChanged && simulation.time() >= stepTime - 0.5 * timeStep) {
      source->setVoltageReference(110.0);
      sourceChanged = true;
    }
    simulation.step();
  }
  simulation.stop();
  if (!sourceChanged)
    throw std::runtime_error("DP DC SSN source-voltage step was not applied.");
  return {initialVoltage, bus->singleVoltage(PhaseType::DC).real()};
}

Real runSsnCircuit() {
  auto bus = DP::SimNode::make("ssn_dc_bus", PhaseType::DC);
  auto source = DP::DC::SSN::TheveninSource::make("ssn_dc_source");
  source->setParameters(100.0, 1.0);
  source->connect({DP::SimNode::GND, bus});

  auto load = DP::DC::SSN::Resistor::make("ssn_dc_load");
  load->setParameters(10.0);
  load->connect({DP::SimNode::GND, bus});

  auto capacitor = DP::DC::SSN::Capacitor::make("ssn_dc_capacitor");
  capacitor->setParameters(1e-3);
  capacitor->connect({DP::SimNode::GND, bus});

  SystemTopology topology(0.0, {bus}, {source, load, capacitor});
  DPsim::Simulation simulation("DP_DC_SSN_Validation", Logger::Level::off);
  simulation.setSystem(topology);
  simulation.setDomain(DPsim::Domain::DP);
  simulation.setTimeStep(1e-4);
  simulation.setFinalTime(0.01);
  simulation.run();
  return bus->singleVoltage(PhaseType::DC).real();
}

Real runLegacyCircuit() {
  auto sourceBus = DP::SimNode::make("legacy_source_bus", PhaseType::Single);
  auto loadBus = DP::SimNode::make("legacy_load_bus", PhaseType::Single);
  auto source = DP::Ph1::VoltageSource::make("legacy_dc_source");
  source->setParameters(Complex(100.0, 0.0), 0.0);
  source->connect({DP::SimNode::GND, sourceBus});

  auto sourceResistance = DP::Ph1::Resistor::make("legacy_source_resistance");
  sourceResistance->setParameters(1.0);
  sourceResistance->connect({sourceBus, loadBus});
  auto load = DP::Ph1::Resistor::make("legacy_dc_load");
  load->setParameters(10.0);
  load->connect({DP::SimNode::GND, loadBus});

  SystemTopology topology(0.0, {sourceBus, loadBus},
                          {source, sourceResistance, load});
  DPsim::Simulation simulation("DP_DC_Legacy_Validation", Logger::Level::off);
  simulation.setSystem(topology);
  simulation.setDomain(DPsim::Domain::DP);
  simulation.setTimeStep(1e-4);
  simulation.setFinalTime(0.01);
  simulation.run();
  return loadBus->singleVoltage().real();
}

Real runSsnRlCircuit() {
  auto sourceBus = DP::SimNode::make("ssn_rl_source_bus", PhaseType::DC);
  auto loadBus = DP::SimNode::make("ssn_rl_load_bus", PhaseType::DC);
  auto source = DP::DC::SSN::TheveninSource::make("ssn_rl_source");
  source->setParameters(100.0, 1.0);
  source->connect({DP::SimNode::GND, sourceBus});

  auto inductor = DP::DC::SSN::Inductor::make("ssn_rl_inductor");
  inductor->setParameters(1e-3);
  inductor->connect({sourceBus, loadBus});
  auto load = DP::DC::SSN::Resistor::make("ssn_rl_load");
  load->setParameters(10.0);
  load->connect({DP::SimNode::GND, loadBus});

  SystemTopology topology(0.0, {sourceBus, loadBus}, {source, inductor, load});
  DPsim::Simulation simulation("DP_DC_SSN_RL_Validation", Logger::Level::off);
  simulation.setSystem(topology);
  simulation.setDomain(DPsim::Domain::DP);
  simulation.setTimeStep(1e-5);
  simulation.setFinalTime(0.02);
  simulation.run();
  return loadBus->singleVoltage(PhaseType::DC).real();
}

Real runSsnCurrentSourceCircuit() {
  auto bus = DP::SimNode::make("ssn_current_bus", PhaseType::DC);
  auto source = DP::DC::SSN::CurrentSource::make("ssn_current_source");
  source->setParameters(2.0);
  source->connect({bus, DP::SimNode::GND});
  auto load = DP::DC::SSN::Resistor::make("ssn_current_load");
  load->setParameters(10.0);
  load->connect({DP::SimNode::GND, bus});

  SystemTopology topology(0.0, {bus}, {source, load});
  DPsim::Simulation simulation("DP_DC_SSN_CurrentSource_Validation",
                               Logger::Level::off);
  simulation.setSystem(topology);
  simulation.setDomain(DPsim::Domain::DP);
  simulation.setTimeStep(1e-4);
  simulation.setFinalTime(1e-3);
  simulation.run();
  return bus->singleVoltage(PhaseType::DC).real();
}

Real runLegacyCurrentSourceCircuit() {
  auto bus = DP::SimNode::make("legacy_current_bus", PhaseType::Single);
  auto source = DP::Ph1::CurrentSource::make("legacy_current_source");
  source->setParameters(Complex(2.0, 0.0));
  source->connect({DP::SimNode::GND, bus});
  auto load = DP::Ph1::Resistor::make("legacy_current_load");
  load->setParameters(10.0);
  load->connect({DP::SimNode::GND, bus});

  SystemTopology topology(0.0, {bus}, {source, load});
  DPsim::Simulation simulation("DP_DC_Legacy_CurrentSource_Validation",
                               Logger::Level::off);
  simulation.setSystem(topology);
  simulation.setDomain(DPsim::Domain::DP);
  simulation.setTimeStep(1e-4);
  simulation.setFinalTime(1e-3);
  simulation.run();
  return bus->singleVoltage().real();
}

Real runSsnConstantPowerCircuit() {
  constexpr Real sourceVoltage = 100.0;
  constexpr Real sourceResistance = 1.0;
  constexpr Real loadPower = 500.0;
  const Real expectedVoltage =
      (sourceVoltage + std::sqrt(sourceVoltage * sourceVoltage -
                                 4.0 * sourceResistance * loadPower)) /
      2.0;
  auto bus = DP::SimNode::make("ssn_constant_power_bus", PhaseType::DC);
  bus->setInitialVoltage(Complex(expectedVoltage, 0.0));
  auto source = DP::DC::SSN::TheveninSource::make("ssn_constant_power_source");
  source->setParameters(sourceVoltage, sourceResistance);
  source->connect({DP::SimNode::GND, bus});
  auto load = DP::DC::SSN::ConstantPowerLoad::make("ssn_constant_power_load");
  load->setParameters(loadPower, expectedVoltage);
  load->connect({DP::SimNode::GND, bus});

  SystemTopology topology(0.0, {bus}, {source, load});
  DPsim::Simulation simulation("DP_DC_SSN_ConstantPower_Validation",
                               Logger::Level::off);
  simulation.setSystem(topology);
  simulation.setDomain(DPsim::Domain::DP);
  simulation.setTimeStep(1e-5);
  simulation.setFinalTime(0.01);
  simulation.run();
  return bus->singleVoltage(PhaseType::DC).real();
}

struct TransformerResult {
  Real primaryVoltage;
  Real secondaryVoltage;
  Real primaryCurrent;
  Real secondaryCurrent;
};

TransformerResult runSsnTransformerCircuit() {
  auto sourceBus =
      DP::SimNode::make("ssn_transformer_source_bus", PhaseType::DC);
  auto secondaryBus =
      DP::SimNode::make("ssn_transformer_secondary_bus", PhaseType::DC);

  auto source = DP::DC::SSN::TheveninSource::make("ssn_transformer_source");
  source->setParameters(100.0, 1.0);
  source->connect({DP::SimNode::GND, sourceBus});

  auto transformer = DP::DC::SSN::Transformer::make("ssn_transformer");
  transformer->setParameters(2.0, 1.0);
  transformer->connect({sourceBus, secondaryBus});

  auto load = DP::DC::SSN::Resistor::make("ssn_transformer_load");
  load->setParameters(20.0);
  load->connect({DP::SimNode::GND, secondaryBus});

  SystemTopology topology(0.0, {sourceBus, secondaryBus},
                          {source, transformer, load});
  DPsim::Simulation simulation("DP_DC_SSN_Transformer_Validation",
                               Logger::Level::off);
  simulation.setSystem(topology);
  simulation.setDomain(DPsim::Domain::DP);
  simulation.setTimeStep(1e-4);
  simulation.setFinalTime(0.01);
  simulation.run();
  return {sourceBus->singleVoltage(PhaseType::DC).real(),
          secondaryBus->singleVoltage(PhaseType::DC).real(),
          std::abs(transformer->intfCurrent()(0, 0).real()),
          std::abs(transformer->mSecondaryCurrent->get().real())};
}

Real runSsnTransformerRLCircuit() {
  constexpr Real sourceVoltage = 100.0;
  constexpr Real sourceResistance = 1.0;
  constexpr Real ratio = 2.0;
  constexpr Real seriesResistance = 1.0;
  constexpr Real seriesInductance = 7e-3;
  constexpr Real loadResistance = 20.0;
  constexpr Real timeStep = 1e-5;
  constexpr Real finalTime = 1e-3;
  auto sourceBus =
      DP::SimNode::make("ssn_transformer_rl_source", PhaseType::DC);
  auto secondaryBus =
      DP::SimNode::make("ssn_transformer_rl_secondary", PhaseType::DC);
  auto source = DP::DC::SSN::TheveninSource::make("ssn_transformer_rl_grid");
  source->setParameters(sourceVoltage, sourceResistance);
  source->connect({DP::SimNode::GND, sourceBus});
  auto transformer =
      DP::DC::SSN::Transformer::make("ssn_transformer_rl_component");
  transformer->setParameters(ratio, seriesResistance, seriesInductance);
  transformer->connect({sourceBus, secondaryBus});
  auto load = DP::DC::SSN::Resistor::make("ssn_transformer_rl_load");
  load->setParameters(loadResistance);
  load->connect({DP::SimNode::GND, secondaryBus});
  SystemTopology topology(0.0, {sourceBus, secondaryBus},
                          {source, transformer, load});
  DPsim::Simulation simulation("DP_DC_SSN_Transformer_RL_Validation",
                               Logger::Level::off);
  simulation.setSystem(topology);
  simulation.setDomain(DPsim::Domain::DP);
  simulation.setTimeStep(timeStep);
  simulation.setFinalTime(finalTime);
  simulation.run();
  return secondaryBus->singleVoltage(PhaseType::DC).real();
}

Real runLegacyTransformerEquivalentCircuit() {
  // The legacy component library has no DC/DC transformer model. Compare the
  // SSN transformer with its exact secondary-referred circuit: the ideal
  // voltage is ratio-scaled, and both source and winding resistances are
  // reflected by ratio squared.
  constexpr Real sourceVoltage = 200.0;
  constexpr Real reflectedSourceResistance = 4.0;
  constexpr Real reflectedWindingResistance = 4.0;
  constexpr Real loadResistance = 20.0;
  auto sourceBus =
      DP::SimNode::make("legacy_transformer_source_bus", PhaseType::Single);
  auto bus =
      DP::SimNode::make("legacy_transformer_equivalent_bus", PhaseType::Single);
  auto source = DP::Ph1::VoltageSource::make("legacy_transformer_source");
  source->setParameters(Complex(sourceVoltage, 0.0), 0.0);
  source->connect({DP::SimNode::GND, sourceBus});

  auto seriesResistance =
      DP::Ph1::Resistor::make("legacy_reflected_resistance");
  seriesResistance->setParameters(reflectedSourceResistance +
                                  reflectedWindingResistance);
  seriesResistance->connect({sourceBus, bus});
  auto load = DP::Ph1::Resistor::make("legacy_transformer_load");
  load->setParameters(loadResistance);
  load->connect({DP::SimNode::GND, bus});

  SystemTopology topology(0.0, {sourceBus, bus},
                          {source, seriesResistance, load});
  DPsim::Simulation simulation("DP_DC_Legacy_Transformer_Equivalent_Validation",
                               Logger::Level::off);
  simulation.setSystem(topology);
  simulation.setDomain(DPsim::Domain::DP);
  simulation.setTimeStep(1e-4);
  simulation.setFinalTime(0.01);
  simulation.run();
  return bus->singleVoltage().real();
}

Real runLegacyCapacitorCircuit() {
  constexpr Real sourceVoltage = 10.0;
  constexpr Real resistance = 1000.0;
  constexpr Real capacitance = 1e-6;
  auto sourceBus =
      DP::SimNode::make("legacy_capacitor_source_bus", PhaseType::Single);
  auto capacitorBus =
      DP::SimNode::make("legacy_capacitor_bus", PhaseType::Single);
  auto source = DP::Ph1::VoltageSource::make("legacy_capacitor_source");
  source->setParameters(Complex(sourceVoltage, 0.0), 0.0);
  source->connect({DP::SimNode::GND, sourceBus});
  auto resistor = DP::Ph1::Resistor::make("legacy_capacitor_resistor");
  resistor->setParameters(resistance);
  resistor->connect({sourceBus, capacitorBus});
  auto capacitor = DP::Ph1::Capacitor::make("legacy_capacitor");
  capacitor->setParameters(capacitance);
  capacitor->connect({DP::SimNode::GND, capacitorBus});

  SystemTopology topology(0.0, {sourceBus, capacitorBus},
                          {source, resistor, capacitor});
  DPsim::Simulation simulation("DP_DC_Legacy_Capacitor_Validation",
                               Logger::Level::off);
  simulation.setSystem(topology);
  simulation.setDomain(DPsim::Domain::DP);
  simulation.setTimeStep(1e-5);
  simulation.setFinalTime(resistance * capacitance);
  simulation.run();
  return capacitorBus->singleVoltage().real();
}

Real runSsnCapacitorCircuit() {
  constexpr Real sourceVoltage = 10.0;
  constexpr Real resistance = 1000.0;
  constexpr Real capacitance = 1e-6;
  constexpr Real timeConstant = resistance * capacitance;
  auto bus = DP::SimNode::make("ssn_capacitor_bus", PhaseType::DC);
  auto source = DP::DC::SSN::TheveninSource::make("ssn_capacitor_source");
  source->setParameters(sourceVoltage, resistance);
  source->connect({DP::SimNode::GND, bus});
  auto capacitor = DP::DC::SSN::Capacitor::make("ssn_capacitor");
  capacitor->setParameters(capacitance);
  capacitor->connect({DP::SimNode::GND, bus});

  SystemTopology topology(0.0, {bus}, {source, capacitor});
  DPsim::Simulation simulation("DP_DC_SSN_Capacitor_Parity_Validation",
                               Logger::Level::off);
  simulation.setSystem(topology);
  simulation.setDomain(DPsim::Domain::DP);
  simulation.setTimeStep(1e-5);
  simulation.setFinalTime(timeConstant);
  simulation.run();
  return bus->singleVoltage(PhaseType::DC).real();
}

Real runLegacyInductorCircuit() {
  constexpr Real sourceVoltage = 10.0;
  constexpr Real resistance = 2.0;
  constexpr Real inductance = 1e-3;
  constexpr Real timeConstant = inductance / resistance;
  auto sourceBus =
      DP::SimNode::make("legacy_inductor_source_bus", PhaseType::Single);
  auto inductorBus =
      DP::SimNode::make("legacy_inductor_bus", PhaseType::Single);
  auto source = DP::Ph1::VoltageSource::make("legacy_inductor_source");
  source->setParameters(Complex(sourceVoltage, 0.0), 0.0);
  source->connect({DP::SimNode::GND, sourceBus});
  auto resistor = DP::Ph1::Resistor::make("legacy_inductor_resistor");
  resistor->setParameters(resistance);
  resistor->connect({sourceBus, inductorBus});
  auto inductor = DP::Ph1::Inductor::make("legacy_inductor");
  inductor->setParameters(inductance);
  inductor->connect({DP::SimNode::GND, inductorBus});

  // A tiny positive reference frequency avoids the legacy phasor inductor's
  // zero-frequency initialization division while approximating DC closely.
  SystemTopology topology(1e-3, {sourceBus, inductorBus},
                          {source, resistor, inductor});
  DPsim::Simulation simulation("DP_DC_Legacy_Inductor_Validation",
                               Logger::Level::off);
  simulation.setSystem(topology);
  simulation.setDomain(DPsim::Domain::DP);
  simulation.setTimeStep(1e-5);
  simulation.setFinalTime(timeConstant);
  simulation.run();
  return std::abs(inductor->intfCurrent()(0, 0));
}

Real runSsnInductorCircuit() {
  constexpr Real sourceVoltage = 10.0;
  constexpr Real sourceResistance = 0.5;
  constexpr Real seriesResistance = 1.5;
  constexpr Real inductance = 1e-3;
  constexpr Real totalResistance = sourceResistance + seriesResistance;
  constexpr Real timeConstant = inductance / totalResistance;
  auto sourceBus = DP::SimNode::make("ssn_inductor_source_bus", PhaseType::DC);
  auto inductorBus = DP::SimNode::make("ssn_inductor_bus", PhaseType::DC);
  auto source = DP::DC::SSN::TheveninSource::make("ssn_inductor_source");
  source->setParameters(sourceVoltage, sourceResistance);
  source->connect({DP::SimNode::GND, sourceBus});
  auto resistor = DP::DC::SSN::Resistor::make("ssn_inductor_resistor");
  resistor->setParameters(seriesResistance);
  resistor->connect({sourceBus, inductorBus});
  auto inductor = DP::DC::SSN::Inductor::make("ssn_inductor");
  inductor->setParameters(inductance);
  inductor->connect({DP::SimNode::GND, inductorBus});

  SystemTopology topology(0.0, {sourceBus, inductorBus},
                          {source, resistor, inductor});
  DPsim::Simulation simulation("DP_DC_SSN_Inductor_Parity_Validation",
                               Logger::Level::off);
  simulation.setSystem(topology);
  simulation.setDomain(DPsim::Domain::DP);
  simulation.setTimeStep(1e-5);
  simulation.setFinalTime(timeConstant);
  simulation.run();
  return std::abs(inductor->intfCurrent()(0, 0).real());
}

Real runSsnSwitchCircuit(Bool initiallyClosed) {
  constexpr Real supplyVoltage = 12.0;
  constexpr Real sourceResistance = 1e-3;
  constexpr Real openResistance = 1e8;
  constexpr Real closedResistance = 1e-3;
  constexpr Real loadResistance = 5.0;
  const String suffix = initiallyClosed ? "closed" : "open";
  auto supplyBus =
      DP::SimNode::make("dc_switch_supply_" + suffix, PhaseType::DC);
  auto loadBus = DP::SimNode::make("dc_switch_load_" + suffix, PhaseType::DC);
  auto source = DP::DC::SSN::TheveninSource::make("dc_switch_source_" + suffix);
  source->setParameters(supplyVoltage, sourceResistance);
  source->connect({DP::SimNode::GND, supplyBus});
  auto switchComponent = DP::DC::SSN::Switch::make("dc_switch_" + suffix);
  switchComponent->setParameters(openResistance, closedResistance,
                                 initiallyClosed);
  switchComponent->connect({supplyBus, loadBus});
  auto load = DP::DC::SSN::Resistor::make("dc_switch_load_resistor_" + suffix);
  load->setParameters(loadResistance);
  load->connect({DP::SimNode::GND, loadBus});
  SystemTopology topology(0.0, {supplyBus, loadBus},
                          {source, switchComponent, load});
  DPsim::Simulation simulation("DP_DC_SSN_SWITCH_" + suffix,
                               Logger::Level::off);
  simulation.setSystem(topology);
  simulation.setDomain(DPsim::Domain::DP);
  simulation.setTimeStep(1e-4);
  simulation.setFinalTime(1e-4);
  simulation.run();
  return loadBus->singleVoltage(PhaseType::DC).real() / loadResistance;
}

std::pair<Real, Real> runSsnPiLineCircuit() {
  constexpr Real sourceVoltage = 100.0;
  constexpr Real sourceResistance = 1.0;
  constexpr Real lineResistance = 0.5;
  constexpr Real lineInductance = 0.01;
  constexpr Real lineCapacitance = 1e-3;
  constexpr Real loadResistance = 10.0;
  auto supplyBus = DP::SimNode::make("dc_pi_line_supply", PhaseType::DC);
  auto loadBus = DP::SimNode::make("dc_pi_line_load", PhaseType::DC);
  auto source = DP::DC::SSN::TheveninSource::make("dc_pi_line_source");
  source->setParameters(sourceVoltage, sourceResistance);
  source->connect({DP::SimNode::GND, supplyBus});
  auto line = DP::DC::SSN::PiLine::make("dc_ssn_pi_line");
  line->setParameters(lineResistance, lineInductance, lineCapacitance);
  line->connect({loadBus, supplyBus});
  auto load = DP::DC::SSN::Resistor::make("dc_pi_line_load_resistor");
  load->setParameters(loadResistance);
  load->connect({DP::SimNode::GND, loadBus});
  SystemTopology topology(0.0, {supplyBus, loadBus}, {source, line, load});
  DPsim::Simulation simulation("DP_DC_SSN_PI_LINE_VALIDATION",
                               Logger::Level::off);
  simulation.setSystem(topology);
  simulation.setDomain(DPsim::Domain::DP);
  simulation.setTimeStep(1e-5);
  simulation.setFinalTime(0.05);
  simulation.run();
  return {line->intfCurrent()(0, 0).real(),
          loadBus->singleVoltage(PhaseType::DC).real()};
}

std::pair<Real, Real> runSsnSwitchTransition() {
  constexpr Real supplyVoltage = 12.0;
  constexpr Real sourceResistance = 1e-3;
  constexpr Real openResistance = 1e8;
  constexpr Real closedResistance = 1e-3;
  constexpr Real loadResistance = 5.0;
  auto supplyBus =
      DP::SimNode::make("dc_switch_transition_supply", PhaseType::DC);
  auto loadBus = DP::SimNode::make("dc_switch_transition_load", PhaseType::DC);
  auto source =
      DP::DC::SSN::TheveninSource::make("dc_switch_transition_source");
  source->setParameters(supplyVoltage, sourceResistance);
  source->connect({DP::SimNode::GND, supplyBus});
  auto switchComponent = DP::DC::SSN::Switch::make("dc_switch_transition");
  switchComponent->setParameters(openResistance, closedResistance, true);
  switchComponent->connect({supplyBus, loadBus});
  auto load = DP::DC::SSN::Resistor::make("dc_switch_transition_load_resistor");
  load->setParameters(loadResistance);
  load->connect({DP::SimNode::GND, loadBus});
  SystemTopology topology(0.0, {supplyBus, loadBus},
                          {source, switchComponent, load});
  DPsim::Simulation simulation("DP_DC_SSN_SWITCH_TRANSITION",
                               Logger::Level::off);
  simulation.setSystem(topology);
  simulation.setDomain(DPsim::Domain::DP);
  simulation.setTimeStep(1e-4);
  simulation.setFinalTime(2e-4);
  simulation.start();
  simulation.step();
  const Real closedCurrent =
      loadBus->singleVoltage(PhaseType::DC).real() / loadResistance;
  switchComponent->openSwitch();
  simulation.step();
  const Real openCurrent =
      loadBus->singleVoltage(PhaseType::DC).real() / loadResistance;
  simulation.stop();
  return {closedCurrent, openCurrent};
}
} // namespace

int main() {
  constexpr Real expectedVoltage = 100.0 * 10.0 / 11.0;
  try {
    const Real ssnVoltage = runSsnCircuit();
    const SourceStepResult sourceStep = runSsnSourceStepCircuit();
    const Real legacyVoltage = runLegacyCircuit();
    const Real ssnRlVoltage = runSsnRlCircuit();
    const Real ssnCurrentSourceVoltage = runSsnCurrentSourceCircuit();
    const Real legacyCurrentSourceVoltage = runLegacyCurrentSourceCircuit();
    const Real ssnConstantPowerVoltage = runSsnConstantPowerCircuit();
    const TransformerResult transformer = runSsnTransformerCircuit();
    const Real transformerRlVoltage = runSsnTransformerRLCircuit();
    const Real legacyTransformerVoltage =
        runLegacyTransformerEquivalentCircuit();
    const Real legacyCapacitorVoltage = runLegacyCapacitorCircuit();
    const Real ssnCapacitorVoltage = runSsnCapacitorCircuit();
    const Real legacyInductorCurrent = runLegacyInductorCircuit();
    const Real ssnInductorCurrent = runSsnInductorCircuit();
    constexpr Real switchSupplyVoltage = 12.0;
    constexpr Real switchSourceResistance = 1e-3;
    constexpr Real switchOpenResistance = 1e8;
    constexpr Real switchClosedResistance = 1e-3;
    constexpr Real switchLoadResistance = 5.0;
    constexpr Real expectedPiLineCurrent = 100.0 / (1.0 + 0.5 + 10.0);
    const Real closedSwitchCurrent = runSsnSwitchCircuit(true);
    const Real openSwitchCurrent = runSsnSwitchCircuit(false);
    const auto [closedBeforeTrip, openAfterTrip] = runSsnSwitchTransition();
    const auto [piLineCurrent, piLineLoadVoltage] = runSsnPiLineCircuit();
    const Real expectedClosedSwitchCurrent =
        switchSupplyVoltage / (switchSourceResistance + switchClosedResistance +
                               switchLoadResistance);
    const Real expectedOpenSwitchCurrent =
        switchSupplyVoltage /
        (switchSourceResistance + switchOpenResistance + switchLoadResistance);
    if (!std::isfinite(ssnVoltage) ||
        !std::isfinite(sourceStep.initialBusVoltage) ||
        !std::isfinite(sourceStep.finalBusVoltage) ||
        !std::isfinite(legacyVoltage) || !std::isfinite(ssnRlVoltage) ||
        !std::isfinite(ssnCurrentSourceVoltage) ||
        !std::isfinite(legacyCurrentSourceVoltage) ||
        !std::isfinite(ssnConstantPowerVoltage) ||
        !std::isfinite(transformerRlVoltage) ||
        !std::isfinite(legacyTransformerVoltage) ||
        !std::isfinite(legacyCapacitorVoltage) ||
        !std::isfinite(ssnCapacitorVoltage) ||
        !std::isfinite(legacyInductorCurrent) ||
        !std::isfinite(ssnInductorCurrent) ||
        !std::isfinite(closedSwitchCurrent) ||
        !std::isfinite(openSwitchCurrent) || !std::isfinite(closedBeforeTrip) ||
        !std::isfinite(openAfterTrip) || !std::isfinite(piLineCurrent) ||
        !std::isfinite(piLineLoadVoltage) ||
        !std::isfinite(transformer.primaryVoltage) ||
        !std::isfinite(transformer.secondaryVoltage) ||
        !std::isfinite(transformer.primaryCurrent) ||
        !std::isfinite(transformer.secondaryCurrent) ||
        std::abs(ssnVoltage - expectedVoltage) > 0.02 ||
        std::abs(sourceStep.initialBusVoltage - expectedVoltage) > 0.02 ||
        std::abs(sourceStep.finalBusVoltage - 100.0) > 0.02 ||
        std::abs(ssnVoltage - legacyVoltage) > 0.02 ||
        std::abs(ssnRlVoltage - expectedVoltage) > 0.02 ||
        std::abs(ssnCurrentSourceVoltage - 20.0) > 1e-6 ||
        std::abs(ssnCurrentSourceVoltage - legacyCurrentSourceVoltage) > 1e-6 ||
        std::abs(ssnConstantPowerVoltage - (100.0 + std::sqrt(8000.0)) / 2.0) >
            1e-4 ||
        std::abs(transformer.primaryVoltage - 85.71428571428571) > 1e-6 ||
        std::abs(transformer.secondaryVoltage - 142.85714285714286) > 1e-6 ||
        std::abs(transformer.secondaryVoltage - legacyTransformerVoltage) >
            1e-6 ||
        std::abs(legacyCapacitorVoltage - ssnCapacitorVoltage) > 0.02 ||
        std::abs(ssnCapacitorVoltage - 10.0 * (1.0 - std::exp(-1.0))) > 0.02 ||
        std::abs(legacyInductorCurrent - ssnInductorCurrent) > 0.02 ||
        std::abs(ssnInductorCurrent - 5.0 * (1.0 - std::exp(-1.0))) > 0.02 ||
        std::abs(transformer.primaryCurrent - 14.285714285714286) > 1e-6 ||
        std::abs(transformer.secondaryCurrent - 7.142857142857143) > 1e-6 ||
        std::abs(transformerRlVoltage -
                 (100.0 * 20.0 / (2.0 * 7.0)) * (1.0 - std::exp(-1.0))) > 0.5 ||
        std::abs(closedSwitchCurrent - expectedClosedSwitchCurrent) > 1e-8 ||
        std::abs(openSwitchCurrent - expectedOpenSwitchCurrent) > 1e-12 ||
        std::abs(closedBeforeTrip - expectedClosedSwitchCurrent) > 1e-8 ||
        std::abs(openAfterTrip - expectedOpenSwitchCurrent) > 1e-12 ||
        std::abs(piLineCurrent - expectedPiLineCurrent) > 0.02 ||
        std::abs(piLineLoadVoltage - expectedPiLineCurrent * 10.0) > 0.02) {
      std::cerr << "DP DC SSN component validation failed: SSN=" << ssnVoltage
                << " V, legacy=" << legacyVoltage
                << " V, source-step initial/final="
                << sourceStep.initialBusVoltage << "/"
                << sourceStep.finalBusVoltage << " V"
                << " V, RL=" << ssnRlVoltage
                << " V, current-source=" << ssnCurrentSourceVoltage
                << " V, constant-power=" << ssnConstantPowerVoltage
                << " V, transformer primary/secondary voltages="
                << transformer.primaryVoltage << "/"
                << transformer.secondaryVoltage
                << " V, currents=" << transformer.primaryCurrent << "/"
                << transformer.secondaryCurrent << " A, transformer RL "
                << transformerRlVoltage << " V"
                << ", reflected legacy equivalent=" << legacyTransformerVoltage
                << " V, capacitor legacy/SSN=" << legacyCapacitorVoltage << "/"
                << ssnCapacitorVoltage
                << " V, inductor legacy/SSN=" << legacyInductorCurrent << "/"
                << ssnInductorCurrent << " A, expected=" << expectedVoltage
                << " V, DC switch closed/open/trip=" << closedSwitchCurrent
                << "/" << openSwitchCurrent << "/" << closedBeforeTrip << "->"
                << openAfterTrip << " A, PiLine=" << piLineCurrent << " A / "
                << piLineLoadVoltage << " V.\n";
      return 1;
    }
    std::cout << "DP DC capacitor at one time constant: legacy="
              << legacyCapacitorVoltage << " V, SSN=" << ssnCapacitorVoltage
              << " V.\n";
    std::cout << "DP DC inductor at one time constant: legacy="
              << legacyInductorCurrent << " A, SSN=" << ssnInductorCurrent
              << " A.\n";
    std::cout << "DP DC SSN source reference step: bus voltage "
              << sourceStep.initialBusVoltage << " -> "
              << sourceStep.finalBusVoltage << " V.\n";
    std::cout << "DP DC SSN switch: closed/open current=" << closedSwitchCurrent
              << "/" << openSwitchCurrent
              << " A, transition=" << closedBeforeTrip << "->" << openAfterTrip
              << " A.\n";
    std::cout << "DP DC SSN pi-line: current=" << piLineCurrent
              << " A, load voltage=" << piLineLoadVoltage << " V.\n";
  } catch (const std::exception &error) {
    std::cerr << "DP DC SSN validation threw: " << error.what() << '\n';
    return 1;
  }

  std::cout << "DP DC SSN source/load/resistor/capacitor/inductor/transformer "
               "checks matched analytic and legacy-equivalent results.\n";
  return 0;
}
