// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <dpsim-models/EMT/EMT_DC_TwoTerminalVTypeVariableSSNComp.h>

namespace CPS::EMT::DC::SSN {

/// Scalar DC SSN Thevenin source with finite series resistance.
class TheveninSource final : public TwoTerminalVTypeVariableSSNComp,
                             public SharedFactory<TheveninSource> {
public:
  using SharedFactory<TheveninSource>::make;

  const Attribute<Real>::Ptr mVoltageRef;
  const Attribute<Real>::Ptr mResistance;

  TheveninSource(String uid, String name,
                 Logger::Level logLevel = Logger::Level::off);
  TheveninSource(String name, Logger::Level logLevel = Logger::Level::off)
      : TheveninSource(name, name, logLevel) {}

  SimPowerComp<Real>::Ptr clone(String name) override final;
  void setParameters(Real voltage, Real resistance);

protected:
  Bool updateComponentParameters() override;

private:
  Real mVoltage = 0.0;
  Real mSeriesResistance = 0.0;
  Bool mNeedsModelRefresh = false;
};

} // namespace CPS::EMT::DC::SSN
