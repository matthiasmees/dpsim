// SPDX-License-Identifier: MPL-2.0
#include <dpsim-models/DP/DP_DC_SSN_Resistor.h>

#include <cmath>
#include <stdexcept>

using namespace CPS;

DP::DC::SSN::Resistor::Resistor(String uid, String name, Logger::Level logLevel)
    : DP::Ph1::TwoTerminalVTypeSSNComp(uid, name, logLevel),
      Base::DC::Resistor(mAttributes) {
  mPhaseType = PhaseType::DC;
}

SimPowerComp<Complex>::Ptr DP::DC::SSN::Resistor::clone(String name) {
  auto copy = SharedFactory<Resistor>::make(name, mLogLevel);
  copy->setParameters(**mResistance);
  return copy;
}

void DP::DC::SSN::Resistor::setParameters(Real resistanceOhm) {
  if (!std::isfinite(resistanceOhm) || resistanceOhm <= 0.0)
    throw std::invalid_argument(
        "DC SSN resistance must be positive and finite.");
  **mResistance = resistanceOhm;

  Matrix a(0, 0), b(0, 1), c(1, 0), d(1, 1);
  d(0, 0) = 1.0 / resistanceOhm;
  DP::SSNComp::setParameters(a, b, c, d);
}
