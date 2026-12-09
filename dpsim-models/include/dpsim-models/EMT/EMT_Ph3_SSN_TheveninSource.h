// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <dpsim-models/EMT/EMT_Ph3_TwoTerminalVTypeVariableSSNComp.h>

namespace CPS::EMT::Ph3::SSN {

/// Three-phase EMT Thevenin boundary source with an SSN oscillator state.
class TheveninSource final : public TwoTerminalVTypeVariableSSNComp,
                             public SharedFactory<TheveninSource> {
public:
  using SharedFactory<TheveninSource>::make;

  TheveninSource(String uid, String name,
                 Logger::Level logLevel = Logger::Level::off);
  TheveninSource(String name, Logger::Level logLevel = Logger::Level::off)
      : TheveninSource(name, name, logLevel) {}

  SimPowerComp<Real>::Ptr clone(String copySuffix) override;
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

} // namespace CPS::EMT::Ph3::SSN
