// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <dpsim-models/Base/Base_Ph1_Switch.h>
#include <dpsim-models/DP/DP_Ph1_MixedVTypeVariableSSNComp.h>

namespace CPS::DP::DC::SSN {

/// Scalar DC switch represented by a variable DP SSN conductance port.
class Switch final : public DP::Ph1::MixedVTypeVariableSSNComp,
                     public Base::Ph1::Switch,
                     public SharedFactory<Switch> {
public:
  using SharedFactory<Switch>::make;

  Switch(String uid, String name, Logger::Level logLevel = Logger::Level::off);
  Switch(String name, Logger::Level logLevel = Logger::Level::off)
      : Switch(name, name, logLevel) {}

  SimPowerComp<Complex>::Ptr clone(String name) override;
  void setParameters(Real openResistance, Real closedResistance,
                     Bool closed = false);
  void openSwitch() override;
  void closeSwitch() override;

protected:
  Bool updateComponentParameters() override;

private:
  Bool mConfigured = false;
  Bool mModelInitialized = false;
  Bool mLastClosed = false;
};

} // namespace CPS::DP::DC::SSN
