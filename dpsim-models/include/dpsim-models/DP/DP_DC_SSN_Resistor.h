// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <dpsim-models/Base/Base_DC_Resistor.h>
#include <dpsim-models/DP/DP_Ph1_TwoTerminalVTypeSSNComp.h>

namespace CPS::DP::DC::SSN {

/// Scalar DC resistor represented as a memoryless DP SSN conductance port.
class Resistor final : public DP::Ph1::TwoTerminalVTypeSSNComp,
                       public Base::DC::Resistor,
                       public SharedFactory<Resistor> {
public:
  using SharedFactory<Resistor>::make;

  Resistor(String uid, String name,
           Logger::Level logLevel = Logger::Level::off);
  Resistor(String name, Logger::Level logLevel = Logger::Level::off)
      : Resistor(name, name, logLevel) {}

  SimPowerComp<Complex>::Ptr clone(String name) override;
  void setParameters(Real resistanceOhm);
};

} // namespace CPS::DP::DC::SSN
