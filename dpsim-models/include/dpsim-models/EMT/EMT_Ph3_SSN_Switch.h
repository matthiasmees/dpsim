/* SPDX-License-Identifier: MPL-2.0 */

#pragma once

#include <dpsim-models/Base/Base_Ph3_Switch.h>
#include <dpsim-models/EMT/EMT_VTypeSSNComp.h>
#include <dpsim-models/Solver/MNASwitchInterface.h>

namespace CPS::EMT::Ph3::SSN {

/// Three-phase SSN switch using precomputed open/closed conductance ports.
class Switch final : public VTypeSSNComp,
                     public Base::Ph3::Switch,
                     public MNASwitchInterface,
                     public SharedFactory<Switch> {
public:
  using SharedFactory<Switch>::make;

  Switch(String uid, String name, Logger::Level logLevel = Logger::Level::off);
  Switch(String name, Logger::Level logLevel = Logger::Level::off)
      : Switch(name, name, logLevel) {}

  SimPowerComp<Real>::Ptr clone(String copySuffix) override;
  void setParameters(Matrix openResistance, Matrix closedResistance,
                     Bool closed = false);
  void openSwitch() override;
  void closeSwitch() override;
  Bool mnaIsClosed() override;
  void mnaCompApplySystemMatrixStamp(SparseMatrixRow &systemMatrix) override;
  void mnaCompApplyRightSideVectorStamp(Matrix &rightVector) override;
  void mnaCompUpdateVoltage(const Matrix &leftVector) override;
  MatrixComp buildInitialInputFromNodes(Real frequency) override;
  void mnaCompApplySwitchSystemMatrixStamp(Bool closed,
                                           SparseMatrixRow &systemMatrix,
                                           Int freqIdx) override;

private:
  void updateOutputConductance();
};

} // namespace CPS::EMT::Ph3::SSN
