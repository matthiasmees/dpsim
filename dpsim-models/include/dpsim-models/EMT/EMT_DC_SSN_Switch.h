// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <dpsim-models/Base/Base_Ph1_Switch.h>
#include <dpsim-models/EMT/EMT_DC_TwoTerminalVTypeVariableSSNComp.h>

namespace CPS::EMT::DC::SSN {

/// Scalar DC switch using a variable SSN conductance port.
class Switch final : public TwoTerminalVTypeVariableSSNComp,
                     public Base::Ph1::Switch,
                     public SharedFactory<Switch> {
public:
  using SharedFactory<Switch>::make;

  Switch(String uid, String name, Logger::Level logLevel = Logger::Level::off);
  Switch(String name, Logger::Level logLevel = Logger::Level::off)
      : Switch(name, name, logLevel) {}

  SimPowerComp<Real>::Ptr clone(String name) override final;
  void setParameters(Real openResistance, Real closedResistance,
                     Bool closed = false);
  void openSwitch() override;
  void closeSwitch() override;

protected:
  Bool updateComponentParameters() override;

private:
  void updateConductance();
  Bool mNeedsModelRefresh = false;
};

} // namespace CPS::EMT::DC::SSN
