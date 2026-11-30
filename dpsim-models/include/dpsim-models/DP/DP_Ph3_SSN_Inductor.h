/* SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
 * SPDX-License-Identifier: MPL-2.0
 */

#pragma once

#include <dpsim-models/Base/Base_Ph3_Inductor.h>
#include <dpsim-models/DP/DP_Ph3_TwoTerminalVTypeSSNComp.h>

namespace CPS::DP::Ph3::SSN {

/// Three-phase inductor represented by an SSN state-space port.
/// The state and output are inductor current; the input is terminal voltage.
class Inductor final : public TwoTerminalVTypeSSNComp,
                       public Base::Ph3::Inductor,
                       public SharedFactory<Inductor> {
public:
  using SharedFactory<Inductor>::make;

  Inductor(String uid, String name,
           Logger::Level logLevel = Logger::Level::off);
  Inductor(String name, Logger::Level logLevel = Logger::Level::off)
      : Inductor(name, name, logLevel) {}

  SimPowerComp<Complex>::Ptr clone(String copySuffix) override;

  void setParameters(const Matrix &inductance);
};

} // namespace CPS::DP::Ph3::SSN
