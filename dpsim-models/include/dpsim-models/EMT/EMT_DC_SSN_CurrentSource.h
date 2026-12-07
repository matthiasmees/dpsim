// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <dpsim-models/EMT/EMT_DC_TwoTerminalVTypeVariableSSNComp.h>

namespace CPS::EMT::DC::SSN {

/// Ideal scalar DC current source represented as an affine SSN port.
class CurrentSource final : public TwoTerminalVTypeVariableSSNComp,
                            public SharedFactory<CurrentSource> {
public:
  using SharedFactory<CurrentSource>::make;

  const Attribute<Real>::Ptr mCurrentRef;

  CurrentSource(String uid, String name,
                Logger::Level logLevel = Logger::Level::off);
  CurrentSource(String name, Logger::Level logLevel = Logger::Level::off)
      : CurrentSource(name, name, logLevel) {}

  SimPowerComp<Real>::Ptr clone(String name) override final;
  void setParameters(Real current);

protected:
  Bool updateComponentParameters() override { return false; }
};

} // namespace CPS::EMT::DC::SSN
