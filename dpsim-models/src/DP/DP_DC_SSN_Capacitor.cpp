// SPDX-License-Identifier: MPL-2.0
#include <dpsim-models/DP/DP_DC_SSN_Capacitor.h>

#include <cmath>
#include <stdexcept>

using namespace CPS;

DP::DC::SSN::Capacitor::Capacitor(String uid, String name,
                                  Logger::Level logLevel)
    : DP::Ph1::TwoTerminalITypeSSNComp(uid, name, logLevel),
      Base::DC::Capacitor(mAttributes) {
  mPhaseType = PhaseType::DC;
}

SimPowerComp<Complex>::Ptr DP::DC::SSN::Capacitor::clone(String name) {
  auto copy = SharedFactory<Capacitor>::make(name, mLogLevel);
  copy->setParameters(**mCapacitance);
  return copy;
}

void DP::DC::SSN::Capacitor::setParameters(Real capacitanceFarad) {
  if (!std::isfinite(capacitanceFarad) || capacitanceFarad <= 0.0)
    throw std::invalid_argument(
        "DC SSN capacitance must be positive and finite.");
  **mCapacitance = capacitanceFarad;

  Matrix a = Matrix::Zero(1, 1),
         b = Matrix::Constant(1, 1, 1.0 / capacitanceFarad),
         c = Matrix::Ones(1, 1), d = Matrix::Zero(1, 1);
  DP::SSNComp::setParameters(a, b, c, d);
}

void DP::DC::SSN::Capacitor::initializeFromNodesAndTerminals(Real) {
  if (!mParametersSet)
    throw std::logic_error("Configure the DP DC SSN capacitor before use.");

  const Complex voltage = initialSingleVoltage(1) - initialSingleVoltage(0);
  **mX = MatrixComp::Constant(1, 1, voltage);
  (**mIntfVoltage)(0, 0) = voltage;
  (**mIntfCurrent)(0, 0) = Complex(0.0, 0.0);
}

void DP::DC::SSN::Capacitor::mnaCompInitialize(
    Real, Real timeStep, Attribute<Matrix>::Ptr leftVector) {
  // A DC capacitor's state is a stationary real voltage. Do not apply the
  // AC dynamic-phasor carrier rotation used by the shared SSN base.
  DP::SSNComp::mnaCompInitialize(0.0, timeStep, std::move(leftVector));
}
