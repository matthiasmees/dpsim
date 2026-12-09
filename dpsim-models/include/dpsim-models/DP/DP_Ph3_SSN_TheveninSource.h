// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <dpsim-models/DP/DP_Ph3_MixedVTypeVariableSSNComp.h>

namespace CPS::DP::Ph3::SSN {

/// Balanced three-phase Thevenin boundary source represented by an SSN port.
/// Its constant positive-sequence internal voltage is a held SSN state and its
/// terminal current is the source resistance Norton equivalent.
class TheveninSource final : public MixedVTypeVariableSSNComp,
                             public SharedFactory<TheveninSource> {
public:
  using SharedFactory<TheveninSource>::make;

  TheveninSource(String uid, String name,
                 Logger::Level logLevel = Logger::Level::off);
  TheveninSource(String name, Logger::Level logLevel = Logger::Level::off)
      : TheveninSource(name, name, logLevel) {}

  SimPowerComp<Complex>::Ptr clone(String copySuffix) override;
  void setParameters(Complex phaseAPeakEnvelope, Real frequencyHz,
                     Real resistanceOhm);
  /// Set the solved phase-A RMS current injected by the PF reference source.
  /// This offsets the internal EMF so the SSN boundary preserves the PF point.
  void setPowerFlowInitialCurrent(Complex phaseARmsCurrent);
  void initializeFromNodesAndTerminals(Real frequency) override;

protected:
  Bool updateComponentParameters() override { return false; }

private:
  Complex mSourceVoltage = Complex(0.0, 0.0);
  Real mFrequency = 0.0;
  Real mResistance = 0.0;
  Complex mPowerFlowInitialCurrent = Complex(0.0, 0.0);
  Bool mConfigured = false;
};

} // namespace CPS::DP::Ph3::SSN
