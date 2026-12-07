// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0

#include <dpsim-models/EMT/EMT_DC_SSN_CurrentSource.h>

using namespace CPS;

EMT::DC::SSN::CurrentSource::CurrentSource(String uid, String name,
                                           Logger::Level logLevel)
    : TwoTerminalVTypeVariableSSNComp(uid, name, logLevel),
      mCurrentRef(mAttributes->createDynamic<Real>("I_ref")) {
  **mCurrentRef = 0.0;
}

SimPowerComp<Real>::Ptr EMT::DC::SSN::CurrentSource::clone(String name) {
  auto copy = SharedFactory<CurrentSource>::make(name, mLogLevel);
  copy->setParameters(**mCurrentRef);
  return copy;
}

void EMT::DC::SSN::CurrentSource::setParameters(Real current) {
  if (!Math::isFinite(current))
    throw std::invalid_argument("DC SSN source current must be finite.");
  **mCurrentRef = current;

  Matrix a(0, 0), b(0, 1), c(1, 0), d(1, 1), e(0, 1), f(1, 1);
  d(0, 0) = 0.0;
  f(0, 0) = current;
  VTypeVariableSSNComp::setParameters(a, b, c, d, e, f);
}
