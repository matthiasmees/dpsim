// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <dpsim-models/DP/DP_Ph1_MixedVTypeVariableSSNComp.h>

namespace CPS::DP::DC::SSN {

/// Scalar ideal DC current source as an affine DP SSN port.
class CurrentSource final : public DP::Ph1::MixedVTypeVariableSSNComp,
                            public SharedFactory<CurrentSource> {
public:
  using SharedFactory<CurrentSource>::make;

  CurrentSource(String uid, String name,
                Logger::Level logLevel = Logger::Level::off);
  CurrentSource(String name, Logger::Level logLevel = Logger::Level::off)
      : CurrentSource(name, name, logLevel) {}

  SimPowerComp<Complex>::Ptr clone(String name) override;
  void setParameters(Real currentAmp);
  void initializeFromNodesAndTerminals(Real frequency) override;

protected:
  Bool updateComponentParameters() override;

private:
  const Attribute<Real>::Ptr mCurrentReference;
  Real mCurrent = 0.0;
  Real mAppliedCurrent = 0.0;
  Bool mModelInitialized = false;
  Bool mConfigured = false;
};

} // namespace CPS::DP::DC::SSN
