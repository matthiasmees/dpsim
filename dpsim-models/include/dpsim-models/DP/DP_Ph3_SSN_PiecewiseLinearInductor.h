// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <dpsim-models/DP/DP_Ph3_MixedVTypeVariableSSNComp.h>

#include <vector>

namespace CPS::DP::Ph3::SSN {

/// Three-phase piecewise-linear saturating inductor in the DP domain.
///
/// The state is the complex-envelope flux per phase and the input is terminal
/// voltage. The memoryless odd-symmetric i(phi) characteristic is represented
/// by its fundamental describing function for each phase envelope.
class PiecewiseLinearInductor final : public MixedVTypeVariableSSNComp,
                                      public SharedFactory<PiecewiseLinearInductor> {
public:
  using SharedFactory<PiecewiseLinearInductor>::make;

  PiecewiseLinearInductor(String uid, String name,
                          Logger::Level logLevel = Logger::Level::off);
  PiecewiseLinearInductor(String name,
                          Logger::Level logLevel = Logger::Level::off)
      : PiecewiseLinearInductor(name, name, logLevel) {}

  SimPowerComp<Complex>::Ptr clone(String copySuffix) override;

  void setParameters(Real nominalFrequency,
                     const std::vector<Real> &fluxBreakpoints,
                     const std::vector<Real> &currentBreakpoints);

protected:
  Bool updateComponentParameters() override;

private:
  Real fundamentalCurrent(Real fluxPeak) const;
  Real fundamentalGain(Real fluxPeak) const;
  std::pair<Real, Real> slopeAndOffset(Real fluxPeak) const;

  Real mNominalFrequency = 0.0;
  std::vector<Real> mFluxBreakpoints;
  std::vector<Real> mCurrentBreakpoints;
};

} // namespace CPS::DP::Ph3::SSN
