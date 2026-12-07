// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0

#include <dpsim-models/EMT/EMT_DC_SSN_Switch.h>

using namespace CPS;

EMT::DC::SSN::Switch::Switch(String uid, String name, Logger::Level logLevel)
    : TwoTerminalVTypeVariableSSNComp(uid, name, logLevel),
      Base::Ph1::Switch(mAttributes) {}

SimPowerComp<Real>::Ptr EMT::DC::SSN::Switch::clone(String name) {
  auto copy = SharedFactory<Switch>::make(name, mLogLevel);
  copy->setParameters(**mOpenResistance, **mClosedResistance, **mIsClosed);
  return copy;
}

void EMT::DC::SSN::Switch::setParameters(Real openResistance,
                                         Real closedResistance, Bool closed) {
  const auto requirePositiveFinite = [](Real value, const char *description) {
    if (!Math::isFinite(value) || value <= std::numeric_limits<Real>::epsilon())
      throw std::invalid_argument(std::string(description) +
                                  " must be finite and positive.");
  };
  requirePositiveFinite(openResistance, "Open switch resistance");
  requirePositiveFinite(closedResistance, "Closed switch resistance");
  Base::Ph1::Switch::setParameters(openResistance, closedResistance, closed);
  updateConductance();
}

void EMT::DC::SSN::Switch::openSwitch() {
  Base::Ph1::Switch::openSwitch();
  updateConductance();
}

void EMT::DC::SSN::Switch::closeSwitch() {
  Base::Ph1::Switch::closeSwitch();
  updateConductance();
}

void EMT::DC::SSN::Switch::updateConductance() {
  const Real resistance = **mIsClosed ? **mClosedResistance : **mOpenResistance;
  Matrix a(0, 0), b(0, 1), c(1, 0), d(1, 1);
  d(0, 0) = 1.0 / resistance;
  VTypeVariableSSNComp::setParameters(a, b, c, d);
  mNeedsModelRefresh = true;
}

Bool EMT::DC::SSN::Switch::updateComponentParameters() {
  const Bool refresh = mNeedsModelRefresh;
  mNeedsModelRefresh = false;
  return refresh;
}
