// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0
#include <dpsim-models/SP/SP_Ph1_Capacitor.h>
#include <dpsim-models/SP/SP_Ph1_Inductor.h>
#include <dpsim-models/SP/SP_Ph1_Load.h>
#include <dpsim-models/SP/SP_Ph1_Resistor.h>
#include <dpsim-models/SP/SP_Ph1_SSN_Primitives.h>
#include <dpsim-models/SP/SP_Ph1_Switch.h>

#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

using namespace CPS;

template <typename Setter> bool rejectsInvalidParameter(Setter setter) {
  try {
    setter();
  } catch (const std::invalid_argument &) {
    return true;
  }
  return false;
}

int main() {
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
  constexpr Real tolerance = 1.e-10;

  SP::Ph1::SSN::Resistor ssnR("ssn-r");
  SP::Ph1::SSN::Inductor ssnL("ssn-l");
  SP::Ph1::SSN::Capacitor ssnC("ssn-c");
  SP::Ph1::SSN::Switch ssnS("ssn-s");
  SP::Ph1::SSN::SeriesRLC ssnRlc("ssn-rlc");
  SP::Ph1::SSN::ImpedanceLoad ssnLoad("ssn-load");
  SP::Ph1::Resistor legacyR("legacy-r");
  SP::Ph1::Inductor legacyL("legacy-l");
  SP::Ph1::Capacitor legacyC("legacy-c");
  SP::Ph1::Switch legacyS("legacy-s");
  SP::Ph1::Load legacyLoad("legacy-load");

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

  std::cout << "SP SSN passive primitives, switch, series RLC, and "
               "impedance load match "
               "their reference admittances and reject invalid parameters.\n";
  return 0;
}
