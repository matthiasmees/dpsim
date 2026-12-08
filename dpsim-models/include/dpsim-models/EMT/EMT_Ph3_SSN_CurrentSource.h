// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <dpsim-models/EMT/EMT_Ph3_TwoTerminalVTypeVariableSSNComp.h>

namespace CPS::EMT::Ph3::SSN {

/// Balanced sinusoidal three-phase current source represented by an SSN
/// oscillator state and a voltage-independent terminal-current output.
class CurrentSource final : public TwoTerminalVTypeVariableSSNComp,
                            public SharedFactory<CurrentSource> {
public:
  using SharedFactory<CurrentSource>::make;

  CurrentSource(String uid, String name,
                Logger::Level logLevel = Logger::Level::off);
  CurrentSource(String name, Logger::Level logLevel = Logger::Level::off)
      : CurrentSource(name, name, logLevel) {}

  SimPowerComp<Real>::Ptr clone(String copySuffix) override;
  void setParameters(Complex phaseACurrentPeakEnvelope, Real frequencyHz);
  void initializeFromNodesAndTerminals(Real frequency) override;

protected:
  Bool updateComponentParameters() override;

private:
  Complex mPhaseACurrent = Complex(0.0, 0.0);
  Real mFrequency = 0.0;
  Bool mConfigured = false;
  Bool mInitialized = false;
  Bool mParameterChangePending = false;
};

} // namespace CPS::EMT::Ph3::SSN
