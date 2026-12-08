// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <dpsim-models/EMT/EMT_DC_TwoTerminalVTypeVariableSSNComp.h>

namespace CPS::EMT::DC::SSN {

/// Static DC constant-power load represented by a stepwise-linear SSN port.
/// Positive power is consumed from terminal 1 to terminal 0.
class ConstantPowerLoad final : public TwoTerminalVTypeVariableSSNComp,
                                public SharedFactory<ConstantPowerLoad> {
public:
  using SharedFactory<ConstantPowerLoad>::make;

  const Attribute<Real>::Ptr mMeasuredPower;
  const Attribute<Real>::Ptr mMeasuredReactivePower;
  const Attribute<Real>::Ptr mReactivePowerReference;

  ConstantPowerLoad(String uid, String name,
                    Logger::Level logLevel = Logger::Level::off);
  ConstantPowerLoad(String name, Logger::Level logLevel = Logger::Level::off)
      : ConstantPowerLoad(name, name, logLevel) {}

  SimPowerComp<Real>::Ptr clone(String name) override final;
  void setParameters(Real activePowerW, Real nominalVoltageV);

protected:
  Bool updateComponentParameters() override;

private:
  void linearizeAt(Real voltage);

  const Attribute<Real>::Ptr mActivePower;
  const Attribute<Real>::Ptr mNominalVoltage;
  Real mMinimumLinearizationVoltage = 0.0;
  bool mConfigured = false;
};

} // namespace CPS::EMT::DC::SSN
