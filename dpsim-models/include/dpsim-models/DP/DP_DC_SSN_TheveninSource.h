// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <dpsim-models/DP/DP_Ph1_MixedVTypeVariableSSNComp.h>

namespace CPS::DP::DC::SSN {

/// Scalar DC Thevenin source represented by an affine DP SSN voltage port.
class TheveninSource final : public DP::Ph1::MixedVTypeVariableSSNComp,
                             public SharedFactory<TheveninSource> {
public:
  using SharedFactory<TheveninSource>::make;

  TheveninSource(String uid, String name,
                 Logger::Level logLevel = Logger::Level::off);
  TheveninSource(String name, Logger::Level logLevel = Logger::Level::off)
      : TheveninSource(name, name, logLevel) {}

  SimPowerComp<Complex>::Ptr clone(String name) override;
  void setParameters(Real voltageReference, Real seriesResistanceOhm);
  /// Change the source reference during a run without rebuilding its SSN
  /// matrices. The source resistance must remain unchanged.
  void setVoltageReference(Real voltageReference);
  void initializeFromNodesAndTerminals(Real frequency) override;

protected:
  Bool updateComponentParameters() override { return false; }

private:
  Real mVoltageReference = 0.0;
  Real mSeriesResistance = 0.0;
  Bool mConfigured = false;
};

} // namespace CPS::DP::DC::SSN
