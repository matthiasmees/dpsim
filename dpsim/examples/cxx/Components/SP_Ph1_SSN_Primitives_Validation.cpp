// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0
#include <DPsim.h>
#include <dpsim-models/SP/SP_Ph1_Capacitor.h>
#include <dpsim-models/SP/SP_Ph1_Inductor.h>
#include <dpsim-models/SP/SP_Ph1_Load.h>
#include <dpsim-models/SP/SP_Ph1_Resistor.h>
#include <dpsim-models/SP/SP_Ph1_SSN_PiLine.h>
#include <dpsim-models/SP/SP_Ph1_SSN_Primitives.h>
#include <dpsim-models/SP/SP_Ph1_Switch.h>
#include <dpsim-models/SP/SP_Ph1_SynchronGenerator.h>
#include <dpsim-models/SimNode.h>

#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

using namespace CPS;
using namespace DPsim;

bool validateTheveninNetwork() {
  constexpr Real voltageReference = 230.0;
  constexpr Real sourceResistance = 0.35;
  constexpr Real loadResistance = 6.0;
  auto bus = SimNode<Complex>::make("ssn-source-bus", PhaseType::Single);
  auto source = SP::Ph1::SSN::TheveninSource::make("ssn-network-source");
  source->setParameters(Complex(voltageReference, 0.0), sourceResistance);
  source->connect({SP::SimNode::GND, bus});

  auto load = SP::Ph1::SSN::Resistor::make("ssn-network-load");
  load->setParameters(loadResistance);
  load->connect({SP::SimNode::GND, bus});

  SystemTopology topology(50.0, SystemNodeList{bus},
                          SystemComponentList{source, load});
  Simulation simulation("SP_SSN_TheveninValidation", Logger::Level::off);
  simulation.setSystem(topology);
  simulation.setDomain(Domain::SP);
  simulation.setTimeStep(1e-4);
  simulation.setFinalTime(1e-3);
  simulation.run();

  const Real expectedVoltage =
      voltageReference * loadResistance / (sourceResistance + loadResistance);
  const Complex actualVoltage = bus->voltage()(0, 0);
  if (std::abs(actualVoltage - Complex(expectedVoltage, 0.0)) >= 1e-8)
    std::cerr << "SP SSN source MNA voltage=" << actualVoltage
              << " expected=" << expectedVoltage << '\n';
  return std::abs(actualVoltage - Complex(expectedVoltage, 0.0)) < 1e-8;
}

bool validateCurrentSourceNetwork() {
  constexpr Real sourceCurrent = -2.0;
  constexpr Real loadResistance = 6.0;
  auto bus = SimNode<Complex>::make("ssn-current-bus", PhaseType::Single);
  auto source = SP::Ph1::SSN::CurrentSource::make("ssn-network-current");
  source->setParameters(Complex(sourceCurrent, 0.0));
  source->connect({SP::SimNode::GND, bus});

  auto load = SP::Ph1::SSN::Resistor::make("ssn-current-load");
  load->setParameters(loadResistance);
  load->connect({SP::SimNode::GND, bus});

  SystemTopology topology(50.0, SystemNodeList{bus},
                          SystemComponentList{source, load});
  Simulation simulation("SP_SSN_CurrentSourceValidation", Logger::Level::off);
  simulation.setSystem(topology);
  simulation.setDomain(Domain::SP);
  simulation.setTimeStep(1e-4);
  simulation.setFinalTime(1e-3);
  simulation.run();

  const Real expectedVoltage = -sourceCurrent * loadResistance;
  return std::abs(bus->voltage()(0, 0) - Complex(expectedVoltage, 0.0)) < 1e-8;
}

bool validatePiecewiseLinearInductor() {
  constexpr Real frequency = 50.0;
  constexpr Real omega = 2.0 * PI * frequency;
  constexpr Real sourceVoltage = 230.0;
  constexpr Real sourceResistance = 0.35;
  constexpr Real loadResistance = 6.0;
  constexpr Real kneeCurrent = 5.0;
  constexpr Real saturationCurrent = 10.0;
  constexpr Real saturationInductance = 0.001;
  const Real kneeFlux = 0.01 * kneeCurrent;
  const Real saturationFlux =
      kneeFlux + saturationInductance * (saturationCurrent - kneeCurrent);
  const std::vector<Real> flux{0.0, kneeFlux, saturationFlux};
  const std::vector<Real> current{0.0, kneeCurrent, saturationCurrent};

  auto bus =
      SimNode<Complex>::make("ssn-piecewise-inductor-bus", PhaseType::Single,
                             std::vector<Complex>{Complex(sourceVoltage, 0.0)});
  auto source = SP::Ph1::SSN::TheveninSource::make("ssn-piecewise-source");
  source->setParameters(Complex(sourceVoltage, 0.0), sourceResistance);
  source->connect({SP::SimNode::GND, bus});
  auto load = SP::Ph1::SSN::Resistor::make("ssn-piecewise-load");
  load->setParameters(loadResistance);
  load->connect({SP::SimNode::GND, bus});
  auto inductor =
      SP::Ph1::SSN::PiecewiseLinearInductor::make("ssn-piecewise-inductor");
  inductor->setParameters(frequency, flux, current);
  inductor->connect({SP::SimNode::GND, bus});

  SystemTopology topology(frequency, SystemNodeList{bus},
                          SystemComponentList{source, load, inductor});
  Simulation simulation("SP_SSN_PiecewiseLinearInductorValidation",
                        Logger::Level::off);
  simulation.setSystem(topology);
  simulation.setDomain(Domain::SP);
  simulation.setTimeStep(1e-4);
  simulation.setFinalTime(1e-3);
  simulation.run();

  // Independent numerical fundamental extraction for i(phi), where
  // phi=Phi_peak*cos(theta), provides a reference for the analytic integral
  // used by the SP class.
  const Real fluxPeak = std::sqrt(2.0) * sourceVoltage / omega;
  constexpr int intervals = 200000;
  Real currentFundamentalPeak = 0.0;
  for (int i = 0; i <= intervals; ++i) {
    const Real theta = PI * static_cast<Real>(i) / intervals;
    const Real phi = fluxPeak * std::cos(theta);
    const Real magnitude = std::abs(phi);
    Real currentMagnitude = 0.0;
    if (magnitude <= kneeFlux) {
      currentMagnitude = magnitude / 0.01;
    } else {
      currentMagnitude =
          kneeCurrent + (magnitude - kneeFlux) / saturationInductance;
    }
    const Real sample = std::copysign(currentMagnitude, phi) * std::cos(theta);
    const Real weight = (i == 0 || i == intervals) ? 0.5 : 1.0;
    currentFundamentalPeak += weight * sample;
  }
  currentFundamentalPeak *= 2.0 / intervals;
  const Real gain = currentFundamentalPeak / fluxPeak;
  const Complex inductorAdmittance(0.0, -gain / omega);
  const Complex expectedVoltage =
      Complex(sourceVoltage, 0.0) /
      (Complex(1.0, 0.0) +
       sourceResistance *
           (Complex(1.0 / loadResistance, 0.0) + inductorAdmittance));
  const Complex actualVoltage = bus->singleVoltage();
  if (std::abs(actualVoltage - expectedVoltage) > 2e-6) {
    std::cerr << "SP SSN saturating-inductor voltage " << actualVoltage
              << " differs from describing-function reference "
              << expectedVoltage << '\n';
    return false;
  }
  return true;
}

std::pair<Complex, Complex> runPiLineNetwork(bool useSsn) {
  constexpr Real sourceVoltage = 230.0;
  constexpr Real sourceResistance = 0.2;
  constexpr Real lineResistance = 1.0;
  constexpr Real lineInductance = 2e-3;
  constexpr Real lineCapacitance = 10e-6;
  constexpr Real loadResistance = 20.0;
  const String suffix = useSsn ? "ssn" : "legacy";
  auto sourceBus =
      SimNode<Complex>::make("pi_source_bus_" + suffix, PhaseType::Single);
  auto loadBus =
      SimNode<Complex>::make("pi_load_bus_" + suffix, PhaseType::Single);
  auto source = SP::Ph1::SSN::TheveninSource::make("pi_source_" + suffix);
  source->setParameters(Complex(sourceVoltage, 0.0), sourceResistance);
  source->connect({SP::SimNode::GND, sourceBus});

  SimPowerComp<Complex>::Ptr line;
  if (useSsn) {
    auto ssnLine = SP::Ph1::SSN::PiLine::make("pi_line_ssn");
    ssnLine->setParameters(lineResistance, lineInductance, lineCapacitance);
    line = ssnLine;
  } else {
    auto legacyLine = SP::Ph1::PiLine::make("pi_line_legacy");
    legacyLine->setParameters(lineResistance, lineInductance, lineCapacitance,
                              0.0);
    legacyLine->setBaseVoltage(sourceVoltage);
    line = legacyLine;
  }
  line->connect({sourceBus, loadBus});
  auto load = SP::Ph1::SSN::Resistor::make("pi_load_" + suffix);
  load->setParameters(loadResistance);
  load->connect({SP::SimNode::GND, loadBus});

  SystemTopology topology(50.0, SystemNodeList{sourceBus, loadBus},
                          SystemComponentList{source, line, load});
  Simulation simulation("SP_SSN_PiLineValidation_" + suffix,
                        Logger::Level::off);
  simulation.setSystem(topology);
  simulation.setDomain(Domain::SP);
  simulation.setTimeStep(1e-4);
  simulation.setFinalTime(0.1);
  simulation.run();
  return {loadBus->singleVoltage(), line->intfCurrent()(0, 0)};
}

bool validateSsnPiLineAgainstLegacy() {
  const auto [legacyVoltage, legacyCurrent] = runPiLineNetwork(false);
  const auto [ssnVoltage, ssnCurrent] = runPiLineNetwork(true);
  constexpr Real tolerance = 2e-3;
  if (std::abs(ssnVoltage - legacyVoltage) > tolerance ||
      std::abs(ssnCurrent - legacyCurrent) > tolerance) {
    std::cerr << "SP SSN pi line differs from legacy pi-line MNA results: V "
              << ssnVoltage << " vs " << legacyVoltage << ", I " << ssnCurrent
              << " vs " << legacyCurrent << '\n';
    return false;
  }

  constexpr Real sourceVoltage = 230.0;
  constexpr Real sourceResistance = 0.2;
  constexpr Real lineInductance = 2e-3;
  constexpr Real loadResistance = 20.0;
  constexpr Real omega = 2.0 * PI * 50.0;
  auto sourceBus =
      SimNode<Complex>::make("zero_r_source_bus", PhaseType::Single);
  auto loadBus = SimNode<Complex>::make("zero_r_load_bus", PhaseType::Single);
  auto source = SP::Ph1::SSN::TheveninSource::make("zero_r_source");
  source->setParameters(Complex(sourceVoltage, 0.0), sourceResistance);
  source->connect({SP::SimNode::GND, sourceBus});
  auto line = SP::Ph1::SSN::PiLine::make("zero_r_ssn_line");
  line->setParameters(0.0, lineInductance);
  line->connect({sourceBus, loadBus});
  auto load = SP::Ph1::SSN::Resistor::make("zero_r_load");
  load->setParameters(loadResistance);
  load->connect({SP::SimNode::GND, loadBus});

  SystemTopology topology(50.0, SystemNodeList{sourceBus, loadBus},
                          SystemComponentList{source, line, load});
  Simulation simulation("SP_SSN_ZeroResistancePiLineValidation",
                        Logger::Level::off);
  simulation.setSystem(topology);
  simulation.setDomain(Domain::SP);
  simulation.setTimeStep(1e-4);
  simulation.setFinalTime(1e-3);
  simulation.run();

  const Complex expectedCurrent =
      sourceVoltage /
      Complex(sourceResistance + loadResistance, omega * lineInductance);
  const Complex expectedVoltage = expectedCurrent * loadResistance;
  if (std::abs(loadBus->singleVoltage() - expectedVoltage) > 2e-5) {
    std::cerr << "SP SSN lossless-series-resistance PiLine does not match its "
                 "analytic response: V "
              << loadBus->singleVoltage() << " vs " << expectedVoltage << ".\n";
    return false;
  }
  return true;
}

template <typename Setter> bool rejectsInvalidParameter(Setter setter) {
  try {
    setter();
  } catch (const std::invalid_argument &) {
    return true;
  }
  return false;
}

int main() {
  if (!validateTheveninNetwork()) {
    std::cerr << "SP SSN Thevenin source MNA load-line check failed.\n";
    return 1;
  }
  if (!validateCurrentSourceNetwork()) {
    std::cerr << "SP SSN current-source MNA load-line check failed.\n";
    return 1;
  }
  if (!validatePiecewiseLinearInductor()) {
    std::cerr << "SP SSN piecewise-linear inductor validation failed.\n";
    return 1;
  }
  if (!validateSsnPiLineAgainstLegacy()) {
    std::cerr << "SP SSN pi line comparison failed.\n";
    return 1;
  }

  constexpr Real omega = 2. * PI * 50.;
  constexpr Real resistance = 12.5;
  constexpr Real inductance = 0.025;
  constexpr Real capacitance = 80.e-6;
  constexpr Real openResistance = 1.e6;
  constexpr Real closedResistance = 0.01;
  constexpr Real rlcResistance = 3.2;
  constexpr Real rlcInductance = 0.018;
  constexpr Real rlcCapacitance = 120.e-6;
  constexpr Real loadActivePower = 2400.;
  constexpr Real loadReactivePower = 900.;
  constexpr Real loadNominalVoltage = 400.;
  const Complex sourceReference = std::polar(230., 0.12);
  const Complex sourceTerminalVoltage = std::polar(225., 0.08);
  constexpr Real sourceResistance = 0.35;
  constexpr Real tolerance = 1.e-10;

  SP::Ph1::SSN::TheveninSource ssnSource("ssn-source");
  SP::Ph1::SSN::PQInjection ssnPqInjection("ssn-pq-injection");
  SP::Ph1::SSN::SynchronGenerator ssnGenerator("ssn-generator");
  SP::Ph1::SSN::Resistor ssnR("ssn-r");
  SP::Ph1::SSN::Inductor ssnL("ssn-l");
  SP::Ph1::SSN::Capacitor ssnC("ssn-c");
  SP::Ph1::SSN::Switch ssnS("ssn-s");
  SP::Ph1::SSN::SeriesRLC ssnRlc("ssn-rlc");
  SP::Ph1::SSN::ImpedanceLoad ssnLoad("ssn-load");
  SP::Ph1::SynchronGenerator legacyGenerator("legacy-generator");
  SP::Ph1::Resistor legacyR("legacy-r");
  SP::Ph1::Inductor legacyL("legacy-l");
  SP::Ph1::Capacitor legacyC("legacy-c");
  SP::Ph1::Switch legacyS("legacy-s");
  SP::Ph1::Load legacyLoad("legacy-load");

  ssnSource.setParameters(sourceReference, sourceResistance);
  const Complex pqNominalVoltage = std::polar(400.0, 0.15);
  legacyGenerator.setParameters(5000.0, 400.0, loadActivePower, 400.0,
                                PowerflowBusType::PQ, loadReactivePower);
  const Complex legacyGeneratorPower = legacyGenerator.getApparentPower();
  ssnPqInjection.setParameters(loadActivePower, loadReactivePower,
                               pqNominalVoltage);
  ssnGenerator.setParameters(legacyGeneratorPower.real(),
                             legacyGeneratorPower.imag(), pqNominalVoltage);
  ssnR.setParameters(resistance);
  ssnL.setParameters(inductance);
  ssnC.setParameters(capacitance);
  legacyR.setParameters(resistance);
  legacyL.setParameters(inductance);
  legacyC.setParameters(capacitance);
  legacyS.setParameters(openResistance, closedResistance, false);

  ssnS.setParameters(openResistance, closedResistance, false);
  ssnRlc.setParameters(rlcResistance, rlcInductance, rlcCapacitance);
  ssnLoad.setParameters(loadActivePower, loadReactivePower, loadNominalVoltage);
  legacyLoad.setParameters(loadActivePower, loadReactivePower,
                           loadNominalVoltage);

  const Complex expectedR(1. / **legacyR.mResistance, 0.);
  const Complex expectedL = 1. / Complex(0., omega * **legacyL.mInductance);
  const Complex expectedC(0., omega * **legacyC.mCapacitance);
  const Complex expectedSourceCurrent =
      (sourceTerminalVoltage - sourceReference) / sourceResistance;
  if (std::abs(ssnSource.currentAt(sourceTerminalVoltage, omega) -
               expectedSourceCurrent) > tolerance) {
    std::cerr << "SP SSN Thevenin source current does not match its terminal "
                 "equation.\n";
    return 1;
  }
  const Complex injectedPower =
      -pqNominalVoltage *
      std::conj(ssnPqInjection.currentAt(pqNominalVoltage, omega));
  if (std::abs(injectedPower - Complex(loadActivePower, loadReactivePower)) >
      tolerance) {
    std::cerr << "SP SSN P/Q source does not inject its configured nominal "
                 "complex power.\n";
    return 1;
  }
  const Complex generatorPower =
      -pqNominalVoltage *
      std::conj(ssnGenerator.currentAt(pqNominalVoltage, omega));
  if (std::abs(generatorPower - legacyGeneratorPower) > tolerance ||
      std::abs(ssnGenerator.currentAt(pqNominalVoltage, omega) -
               ssnPqInjection.currentAt(pqNominalVoltage, omega)) > tolerance) {
    std::cerr << "SP SSN synchronous generator does not preserve legacy power-"
                 "flow P/Q setpoints.\n";
    return 1;
  }
  SP::Ph1::SSN::PQInjection idlePqInjection("idle-pq-injection");
  idlePqInjection.setParameters(0.0, 0.0, pqNominalVoltage);
  const Complex idleInjectionCurrent =
      idlePqInjection.currentAt(pqNominalVoltage, omega);
  if (!Math::isFinite(idleInjectionCurrent) ||
      std::abs(idleInjectionCurrent) > 1e-12) {
    std::cerr
        << "SP SSN idle P/Q injection did not behave as an open circuit.\n";
    return 1;
  }
  if (std::abs(ssnR.admittanceAt(omega) - expectedR) > tolerance ||
      std::abs(ssnL.admittanceAt(omega) - expectedL) > tolerance ||
      std::abs(ssnC.admittanceAt(omega) - expectedC) > tolerance) {
    std::cerr
        << "SP SSN primitive admittance does not match the legacy model.\n";
    return 1;
  }
  if (std::abs(ssnS.admittanceAt(omega) -
               Complex(1. / **legacyS.mOpenResistance, 0.)) > tolerance) {
    std::cerr << "SP SSN open switch does not match the legacy model.\n";
    return 1;
  }
  const Complex expectedRlc =
      1. / Complex(rlcResistance,
                   omega * rlcInductance - 1. / (omega * rlcCapacitance));
  if (std::abs(ssnRlc.admittanceAt(omega) - expectedRlc) > tolerance) {
    std::cerr << "SP SSN series RLC does not match the legacy impedance law.\n";
    return 1;
  }
  const Complex expectedLoad = std::conj(Complex(**legacyLoad.mActivePower,
                                                 **legacyLoad.mReactivePower)) /
                               (loadNominalVoltage * loadNominalVoltage);
  if (std::abs(ssnLoad.admittanceAt(omega) - expectedLoad) > tolerance) {
    std::cerr << "SP SSN impedance load does not match the legacy P/Q model.\n";
    return 1;
  }
  ssnS.closeSwitch();
  legacyS.closeSwitch();
  if (std::abs(ssnS.admittanceAt(omega) -
               Complex(1. / **legacyS.mClosedResistance, 0.)) > tolerance) {
    std::cerr << "SP SSN closed switch does not match the legacy model.\n";
    return 1;
  }

  if (!rejectsInvalidParameter([&] { ssnR.setParameters(0.); }) ||
      !rejectsInvalidParameter(
          [&] { ssnSource.setParameters(sourceReference, 0.); }) ||
      !rejectsInvalidParameter([&] {
        ssnPqInjection.setParameters(loadActivePower, loadReactivePower,
                                     Complex(0.0, 0.0));
      }) ||
      !rejectsInvalidParameter([&] {
        SP::Ph1::SSN::CurrentSource invalidSource("invalid-current");
        invalidSource.setParameters(
            Complex(std::numeric_limits<Real>::infinity(), 0.0));
      }) ||
      !rejectsInvalidParameter([&] { ssnL.setParameters(-inductance); }) ||
      !rejectsInvalidParameter(
          [&] { ssnC.setParameters(std::numeric_limits<Real>::infinity()); }) ||
      !rejectsInvalidParameter(
          [&] { ssnS.setParameters(openResistance, 0.); }) ||
      !rejectsInvalidParameter(
          [&] { ssnRlc.setParameters(rlcResistance, rlcInductance, 0.); }) ||
      !rejectsInvalidParameter([&] {
        ssnLoad.setParameters(loadActivePower, loadReactivePower, 0.);
      }) ||
      !rejectsInvalidParameter(
          [&] { ssnLoad.setParameters(0., 0., loadNominalVoltage); })) {
    std::cerr << "SP SSN primitive accepted an invalid parameter.\n";
    return 1;
  }

  std::cout
      << "SP SSN Thevenin/current/PQ sources and passives pass analytic "
         "terminal, "
         "MNA load-line, legacy-admittance, and invalid-parameter checks.\n";
  return 0;
}
