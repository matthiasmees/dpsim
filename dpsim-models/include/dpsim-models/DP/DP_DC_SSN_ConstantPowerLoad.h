// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <dpsim-models/DP/DP_Ph1_MixedVTypeVariableSSNComp.h>

namespace CPS::DP::DC::SSN {

/// DC constant-power load represented by a stepwise-linear SSN port.
class ConstantPowerLoad final : public DP::Ph1::MixedVTypeVariableSSNComp,
                                public SharedFactory<ConstantPowerLoad> {
public:
  using SharedFactory<ConstantPowerLoad>::make;

  const Attribute<Real>::Ptr mMeasuredPower;
  const Attribute<Real>::Ptr mReactivePower;

  ConstantPowerLoad(String uid, String name,
                    Logger::Level logLevel = Logger::Level::off);
  ConstantPowerLoad(String name, Logger::Level logLevel = Logger::Level::off)
      : ConstantPowerLoad(name, name, logLevel) {}

  SimPowerComp<Complex>::Ptr clone(String name) override;
  void setParameters(Real activePowerW, Real nominalVoltageV);

protected:
  Bool updateComponentParameters() override;

private:
  void linearizeAt(Real voltage);

  const Attribute<Real>::Ptr mActivePower;
  const Attribute<Real>::Ptr mNominalVoltage;
  Real mMinimumLinearizationVoltage = 0.0;
  Bool mConfigured = false;
};

} // namespace CPS::DP::DC::SSN
