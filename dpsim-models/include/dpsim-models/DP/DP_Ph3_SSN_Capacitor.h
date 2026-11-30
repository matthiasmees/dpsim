/* SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
 * SPDX-License-Identifier: MPL-2.0
 */

#pragma once

#include <dpsim-models/Base/Base_Ph3_Capacitor.h>
#include <dpsim-models/DP/DP_Ph3_TwoTerminalITypeSSNComp.h>

namespace CPS::DP::Ph3::SSN {

/// Three-phase capacitor represented by an SSN state-space port.
/// The state and output are capacitor voltage; the input is terminal current.
class Capacitor final : public TwoTerminalITypeSSNComp,
                        public Base::Ph3::Capacitor,
                        public SharedFactory<Capacitor> {
public:
  using SharedFactory<Capacitor>::make;

  Capacitor(String uid, String name,
            Logger::Level logLevel = Logger::Level::off);
  Capacitor(String name, Logger::Level logLevel = Logger::Level::off)
      : Capacitor(name, name, logLevel) {}

  SimPowerComp<Complex>::Ptr clone(String copySuffix) override;

  void setParameters(const Matrix &capacitance);

protected:
  MatrixComp buildInitialInputFromNodes(Real frequency) override final;
};

} // namespace CPS::DP::Ph3::SSN
