// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0

#include <dpsim-models/EMT/EMT_DC_SSN_TheveninSource.h>

using namespace CPS;

EMT::DC::SSN::TheveninSource::TheveninSource(String uid, String name,
                                             Logger::Level logLevel)
    : TwoTerminalVTypeVariableSSNComp(uid, name, logLevel),
      mVoltageRef(mAttributes->createDynamic<Real>("V_ref")),
      mResistance(mAttributes->create<Real>("R")) {
  **mVoltageRef = 0.0;
  **mResistance = 0.0;
}

SimPowerComp<Real>::Ptr EMT::DC::SSN::TheveninSource::clone(String name) {
  auto copy = SharedFactory<TheveninSource>::make(name, mLogLevel);
  copy->setParameters(**mVoltageRef, **mResistance);
  return copy;
}

void EMT::DC::SSN::TheveninSource::setParameters(Real voltage,
                                                 Real resistance) {
  if (!Math::isFinite(voltage))
    throw std::invalid_argument("DC SSN source voltage must be finite.");
  if (!Math::isFinite(resistance) ||
      resistance <= std::numeric_limits<Real>::epsilon())
    throw std::invalid_argument(
        "DC SSN Thevenin resistance must be finite and positive.");

  const Real conductance = 1.0 / resistance;
  const Real outputOffset = -voltage * conductance;
  if (!Math::isFinite(conductance) || !Math::isFinite(outputOffset))
    throw std::invalid_argument(
        "DC SSN Thevenin source parameters produce non-finite values.");

  mVoltage = voltage;
  mSeriesResistance = resistance;
  **mVoltageRef = voltage;
  **mResistance = resistance;
  mNeedsModelRefresh = true;

  Matrix a(0, 0), b(0, 1), c(1, 0), d(1, 1), e(0, 1), f(1, 1);
  d(0, 0) = conductance;
  f(0, 0) = outputOffset;
  VTypeVariableSSNComp::setParameters(a, b, c, d, e, f);
}

Bool EMT::DC::SSN::TheveninSource::updateComponentParameters() {
  const Bool refresh = mNeedsModelRefresh;
  mNeedsModelRefresh = false;
  return refresh;
}
