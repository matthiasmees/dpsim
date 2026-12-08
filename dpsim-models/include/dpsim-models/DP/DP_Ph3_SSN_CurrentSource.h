// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <dpsim-models/DP/DP_Ph3_MixedVTypeVariableSSNComp.h>

namespace CPS::DP::Ph3::SSN {

/// Balanced three-phase current source represented as a constant SSN output.
/// The current reference is a positive-sequence phase-A peak envelope.
class CurrentSource final : public MixedVTypeVariableSSNComp,
                            public SharedFactory<CurrentSource> {
public:
  using SharedFactory<CurrentSource>::make;

  CurrentSource(String uid, String name,
                Logger::Level logLevel = Logger::Level::off);
  CurrentSource(String name, Logger::Level logLevel = Logger::Level::off)
      : CurrentSource(name, name, logLevel) {}

  SimPowerComp<Complex>::Ptr clone(String copySuffix) override;
  void setParameters(Complex phaseACurrentPeakEnvelope, Real frequencyHz);
  void initializeFromNodesAndTerminals(Real frequency) override;

protected:
  Bool updateComponentParameters() override { return false; }

private:
  Complex mPhaseACurrent = Complex(0.0, 0.0);
  Real mFrequency = 0.0;
  Bool mConfigured = false;
};

} // namespace CPS::DP::Ph3::SSN
