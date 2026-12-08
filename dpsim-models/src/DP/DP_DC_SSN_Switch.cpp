// SPDX-License-Identifier: MPL-2.0
#include <dpsim-models/DP/DP_DC_SSN_Switch.h>

#include <cmath>
#include <stdexcept>

using namespace CPS;

DP::DC::SSN::Switch::Switch(String uid, String name, Logger::Level logLevel)
    : DP::Ph1::MixedVTypeVariableSSNComp(uid, name, 0, 0, logLevel),
      Base::Ph1::Switch(mAttributes) {
  mPhaseType = PhaseType::DC;
  DP::Ph1::MixedVTypeVariableSSNComp::setParameters(
      Matrix::Zero(0, 0), Matrix::Zero(0, 2), Matrix::Zero(2, 0),
      Matrix::Zero(2, 2), Matrix::Zero(0, 1), Matrix::Zero(2, 1));
}

SimPowerComp<Complex>::Ptr DP::DC::SSN::Switch::clone(String name) {
  auto copy = SharedFactory<Switch>::make(name, mLogLevel);
  copy->setParameters(**mOpenResistance, **mClosedResistance, **mIsClosed);
  return copy;
}

void DP::DC::SSN::Switch::setParameters(Real openResistance,
                                        Real closedResistance, Bool closed) {
  const auto requirePositiveFinite = [](Real value, const char *description) {
    if (!std::isfinite(value) || value <= 0.0)
      throw std::invalid_argument(std::string(description) +
                                  " must be positive and finite.");
  };
  requirePositiveFinite(openResistance, "Open switch resistance");
  requirePositiveFinite(closedResistance, "Closed switch resistance");
  Base::Ph1::Switch::setParameters(openResistance, closedResistance, closed);
  mConfigured = true;
}

void DP::DC::SSN::Switch::openSwitch() { Base::Ph1::Switch::openSwitch(); }

void DP::DC::SSN::Switch::closeSwitch() { Base::Ph1::Switch::closeSwitch(); }

Bool DP::DC::SSN::Switch::updateComponentParameters() {
  if (!mConfigured)
    throw std::logic_error("Configure the DP DC SSN switch before use.");
  const Bool closed = **mIsClosed;
  if (mModelInitialized && closed == mLastClosed)
    return false;

  const Real resistance = closed ? **mClosedResistance : **mOpenResistance;
  const Real conductance = 1.0 / resistance;
  Matrix d = Matrix::Zero(2, 2);
  d(0, 0) = conductance;
  d(1, 1) = conductance;
  DP::Ph1::MixedVTypeVariableSSNComp::setParameters(
      Matrix::Zero(0, 0), Matrix::Zero(0, 2), Matrix::Zero(2, 0), d,
      Matrix::Zero(0, 1), Matrix::Zero(2, 1));
  mLastClosed = closed;
  mModelInitialized = true;
  return true;
}
