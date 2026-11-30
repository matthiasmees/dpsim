/* SPDX-FileCopyrightText: 2026 Institute for Automation of Power Systems, EONERC, RWTH Aachen University
 * SPDX-License-Identifier: MPL-2.0
 */

#pragma once

#include <dpsim-models/Base/Base_Ph3_Resistor.h>
#include <dpsim-models/EMT/EMT_Ph3_TwoTerminalVTypeSSNComp.h>

namespace CPS::EMT::Ph3::SSN {

/// Three-phase memoryless resistor represented as an SSN conductance port.
class Resistor final : public TwoTerminalVTypeSSNComp,
                       public Base::Ph3::Resistor,
                       public SharedFactory<Resistor> {
public:
  using SharedFactory<Resistor>::make;

  Resistor(String uid, String name,
           Logger::Level logLevel = Logger::Level::off);
  Resistor(String name, Logger::Level logLevel = Logger::Level::off)
      : Resistor(name, name, logLevel) {}

  SimPowerComp<Real>::Ptr clone(String copySuffix) override;
  void setParameters(const Matrix &resistance);
};

} // namespace CPS::EMT::Ph3::SSN
