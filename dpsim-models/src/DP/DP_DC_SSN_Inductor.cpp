// SPDX-License-Identifier: MPL-2.0
#include <dpsim-models/DP/DP_DC_SSN_Inductor.h>

#include <cmath>
#include <stdexcept>

using namespace CPS;

DP::DC::SSN::Inductor::Inductor(String uid, String name, Logger::Level logLevel)
    : DP::Ph1::TwoTerminalVTypeSSNComp(uid, name, logLevel),
      Base::DC::Inductor(mAttributes) {
  mPhaseType = PhaseType::DC;
}

SimPowerComp<Complex>::Ptr DP::DC::SSN::Inductor::clone(String name) {
  auto copy = SharedFactory<Inductor>::make(name, mLogLevel);
  copy->setParameters(**mInductance, **mInitialCurrent);
  return copy;
}

void DP::DC::SSN::Inductor::setParameters(Real inductanceHenry,
                                          Real initialCurrentAmp) {
  if (!std::isfinite(inductanceHenry) || inductanceHenry <= 0.0 ||
      !std::isfinite(initialCurrentAmp))
    throw std::invalid_argument(
        "DC SSN inductance must be positive and finite, and initial current "
        "must be finite.");
  **mInductance = inductanceHenry;
  **mInitialCurrent = initialCurrentAmp;

  Matrix a = Matrix::Zero(1, 1),
         b = Matrix::Constant(1, 1, 1.0 / inductanceHenry),
         c = Matrix::Ones(1, 1), d = Matrix::Zero(1, 1);
  DP::SSNComp::setParameters(a, b, c, d);
}

void DP::DC::SSN::Inductor::initializeFromNodesAndTerminals(Real) {
  if (!mParametersSet)
    throw std::logic_error("Configure the DP DC SSN inductor before use.");

  const Complex voltage = initialSingleVoltage(1) - initialSingleVoltage(0);
  const Complex current(**mInitialCurrent, 0.0);
  **mX = MatrixComp::Constant(1, 1, current);
  (**mIntfVoltage)(0, 0) = voltage;
  (**mIntfCurrent)(0, 0) = current;
}

void DP::DC::SSN::Inductor::mnaCompInitialize(
    Real, Real timeStep, Attribute<Matrix>::Ptr leftVector) {
  // DC current is stationary; the AC carrier shift would rotate the stored
  // current and create a false oscillatory voltage across this inductor.
  DP::SSNComp::mnaCompInitialize(0.0, timeStep, std::move(leftVector));
}
