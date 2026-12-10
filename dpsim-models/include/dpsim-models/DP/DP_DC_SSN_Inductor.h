// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <dpsim-models/Base/Base_DC_Inductor.h>
#include <dpsim-models/DP/DP_Ph1_TwoTerminalVTypeSSNComp.h>

namespace CPS::DP::DC::SSN {

/// Scalar DC inductor as an SSN voltage-to-current state-space port.
class Inductor final : public DP::Ph1::TwoTerminalVTypeSSNComp,
                       public Base::DC::Inductor,
                       public SharedFactory<Inductor> {
public:
  using SharedFactory<Inductor>::make;

  Inductor(String uid, String name,
           Logger::Level logLevel = Logger::Level::off);
  Inductor(String name, Logger::Level logLevel = Logger::Level::off)
      : Inductor(name, name, logLevel) {}

  SimPowerComp<Complex>::Ptr clone(String name) override;
  void setParameters(Real inductanceHenry, Real initialCurrentAmp = 0.0);
  void initializeFromNodesAndTerminals(Real frequency) override;
  void mnaCompInitialize(Real omega, Real timeStep,
                         Attribute<Matrix>::Ptr leftVector) override;
};

} // namespace CPS::DP::DC::SSN
