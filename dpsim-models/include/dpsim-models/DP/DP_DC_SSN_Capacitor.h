// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <dpsim-models/Base/Base_DC_Capacitor.h>
#include <dpsim-models/DP/DP_Ph1_TwoTerminalITypeSSNComp.h>

namespace CPS::DP::DC::SSN {

/// Scalar DC capacitor as an SSN current-to-voltage state-space port.
class Capacitor final : public DP::Ph1::TwoTerminalITypeSSNComp,
                        public Base::DC::Capacitor,
                        public SharedFactory<Capacitor> {
public:
  using SharedFactory<Capacitor>::make;

  Capacitor(String uid, String name,
            Logger::Level logLevel = Logger::Level::off);
  Capacitor(String name, Logger::Level logLevel = Logger::Level::off)
      : Capacitor(name, name, logLevel) {}

  SimPowerComp<Complex>::Ptr clone(String name) override;
  void setParameters(Real capacitanceFarad);
  void initializeFromNodesAndTerminals(Real frequency) override;
  void mnaCompInitialize(Real omega, Real timeStep,
                         Attribute<Matrix>::Ptr leftVector) override;
};

} // namespace CPS::DP::DC::SSN
