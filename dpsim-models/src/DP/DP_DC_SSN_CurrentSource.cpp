// SPDX-License-Identifier: MPL-2.0
#include <dpsim-models/DP/DP_DC_SSN_CurrentSource.h>

#include <cmath>
#include <stdexcept>

using namespace CPS;

DP::DC::SSN::CurrentSource::CurrentSource(String uid, String name,
                                          Logger::Level logLevel)
    : DP::Ph1::MixedVTypeVariableSSNComp(uid, name, 0, 0, logLevel),
      mCurrentReference(mAttributes->create<Real>("I_ref")) {
  mPhaseType = PhaseType::DC;
  **mCurrentReference = 0.0;
  DP::Ph1::MixedVTypeVariableSSNComp::setParameters(
      Matrix::Zero(0, 0), Matrix::Zero(0, 2), Matrix::Zero(2, 0),
      Matrix::Zero(2, 2), Matrix::Zero(0, 1), Matrix::Zero(2, 1));
}

SimPowerComp<Complex>::Ptr DP::DC::SSN::CurrentSource::clone(String name) {
  auto copy = SharedFactory<CurrentSource>::make(name, mLogLevel);
  copy->setParameters(mCurrent);
  return copy;
}

void DP::DC::SSN::CurrentSource::setParameters(Real currentAmp) {
  if (!std::isfinite(currentAmp))
    throw std::invalid_argument("DP DC SSN current must be finite.");
  mCurrent = currentAmp;
  mConfigured = true;
  **mCurrentReference = currentAmp;
}

void DP::DC::SSN::CurrentSource::initializeFromNodesAndTerminals(Real) {
  if (!mConfigured)
    throw std::logic_error(
        "Configure the DP DC SSN current source before use.");
  (**mIntfVoltage) = buildInitialInputFromNodes(0.0);
  **mX = Matrix::Zero(0, 1);
  (**mIntfCurrent)(0, 0) = Complex(mCurrent, 0.0);
}

Bool DP::DC::SSN::CurrentSource::updateComponentParameters() {
  if (!mConfigured)
    throw std::logic_error(
        "Configure the DP DC SSN current source before use.");
  const Real current = **mCurrentReference;
  if (mModelInitialized && current == mAppliedCurrent)
    return false;

  Matrix f = Matrix::Zero(2, 1);
  f(0, 0) = current;
  DP::Ph1::MixedVTypeVariableSSNComp::setParameters(
      Matrix::Zero(0, 0), Matrix::Zero(0, 2), Matrix::Zero(2, 0),
      Matrix::Zero(2, 2), Matrix::Zero(0, 1), f);
  mCurrent = mAppliedCurrent = current;
  mModelInitialized = true;
  return true;
}
