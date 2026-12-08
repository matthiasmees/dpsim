// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <dpsim-models/Base/Base_DC_Transformer.h>
#include <dpsim-models/CompositePowerComp.h>

namespace CPS::DP::DC::SSN {

/// Averaged scalar DC/DC transformer with primary-referred series R/L leakage.
class Transformer final : public CompositePowerComp<Complex>,
                          public Base::DC::Transformer,
                          public SharedFactory<Transformer> {
public:
  using SharedFactory<Transformer>::make;

  const Attribute<Complex>::Ptr mSecondaryCurrent;

  Transformer(String uid, String name,
              Logger::Level logLevel = Logger::Level::off);
  Transformer(String name, Logger::Level logLevel = Logger::Level::off)
      : Transformer(name, name, logLevel) {}

  SimPowerComp<Complex>::Ptr clone(String name) override final;
  void setParameters(Real ratio, Real seriesResistance,
                     Real seriesInductance = 0.0, Real initialCurrent = 0.0);
  void createSubComponents() override final;
  void initializeParentFromNodesAndTerminals(Real frequency) override final;
  void mnaParentInitialize(Real omega, Real timeStep,
                           Attribute<Matrix>::Ptr leftVector) override final;
  void
  mnaParentApplySystemMatrixStamp(SparseMatrixRow &systemMatrix) override final;
  void mnaParentApplyRightSideVectorStamp(Matrix &rightVector) override final;
  Bool mnaHasCompactRightSideVectorStamp() const override final;
  void mnaAddCompactRightSideVectorStamp(Matrix &rightVector) override final;
  void mnaCompUpdateVoltage(const Matrix &leftVector) override final;
  void mnaCompUpdateCurrent(const Matrix &leftVector) override final;
  void mnaParentPreStep(Real time, Int timeStepCount) override final;
  void mnaParentPostStep(Real time, Int timeStepCount,
                         Attribute<Matrix>::Ptr &leftVector) override final;
  void mnaParentAddPreStepDependencies(
      AttributeBase::List &prevStepDependencies,
      AttributeBase::List &attributeDependencies,
      AttributeBase::List &modifiedAttributes) override final;
  void mnaParentAddPostStepDependencies(
      AttributeBase::List &prevStepDependencies,
      AttributeBase::List &attributeDependencies,
      AttributeBase::List &modifiedAttributes,
      Attribute<Matrix>::Ptr &leftVector) override final;

private:
  void validateDCTerminals() const;
  Real mTimeStep = 0.0;
  Real mConductance = 0.0;
  Complex mHistoryCurrent = Complex(0.0, 0.0);
  Bool mParametersSet = false;
  const Attribute<MatrixComp>::Ptr mPreviousBranchState;
};

} // namespace CPS::DP::DC::SSN
