// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <dpsim-models/MNASimPowerComp.h>
#include <dpsim-models/Solver/MNAVariableCompInterface.h>

namespace CPS::DP {

/// Variable V-type SSN base for components whose terminals have different
/// phase layouts, such as a three-phase AC terminal and scalar DC terminals.
///
/// The real state-space matrices use packed [Re, Im] vectors for each complex
/// network channel. A PhaseType::ABC terminal contributes three channels;
/// Single, A, B, C, and DC terminals contribute one. The component's port
/// vector is ordered terminal-major, then phase A/B/C for ABC terminals.
class MixedPhaseVTypeVariableSSNComp : public MNASimPowerComp<Complex>,
                                       public MNAVariableCompInterface {
public:
  using PortLayout = std::vector<PhaseType>;

protected:
  const Int mRealStateCount;
  const Int mComplexStateCount;
  const Int mChannelCount;
  const PortLayout mPortLayout;
  const Attribute<Matrix>::Ptr mX;

  Bool mParametersSet = false;
  Bool mParameterChanged = false;
  Real mTimeStep = 0.0;
  Real mOmega = 0.0;

  Matrix mA, mB, mC, mD, mE, mF;
  Matrix mdA, mdB, mdE;
  Matrix mW;
  MatrixComp mYHist;

  MixedPhaseVTypeVariableSSNComp(String uid, String name,
                                 const PortLayout &portLayout,
                                 Int realStateCount, Int complexStateCount,
                                 Logger::Level logLevel = Logger::Level::off);

  Int stateSize() const;
  Matrix packPorts(const MatrixComp &values) const;
  MatrixComp unpackPorts(const Matrix &values) const;
  Attribute<MatrixComp>::Ptr inputAttribute() const;
  Attribute<MatrixComp>::Ptr outputAttribute() const;

  virtual MatrixComp buildInitialInputFromNodes(Real frequency);
  virtual Bool updateComponentParameters() = 0;
  virtual void updateLogAttributes(const Matrix &packedInput) const;
  void updateState(const MatrixComp &uOld, const MatrixComp &uNew);
  void recomputeDiscreteModel();
  Matrix carrierShiftedStateMatrix() const;
  void validatePortLayout();
  Matrix calculateHistoryVectorReal() const;
  void updateStateSpaceModel();

  void setParameters(const Matrix &A, const Matrix &B, const Matrix &C,
                     const Matrix &D);
  void setParameters(const Matrix &A, const Matrix &B, const Matrix &C,
                     const Matrix &D, const Matrix &E, const Matrix &F);

public:
  UInt getStateCount() const;
  Int channelCount() const { return mChannelCount; }
  const Matrix &getDiscreteA() const { return mdA; }
  const Matrix &getDiscreteB() const { return mdB; }
  const Matrix &getNortonMatrix() const { return mW; }
  Bool hasParameterChanged() override final;

  void initializeFromNodesAndTerminals(Real frequency) override;
  void mnaCompInitialize(Real omega, Real timeStep,
                         Attribute<Matrix>::Ptr leftVector) override final;
  void mnaCompAddPreStepDependencies(
      AttributeBase::List &prevStepDependencies,
      AttributeBase::List &attributeDependencies,
      AttributeBase::List &modifiedAttributes) override final;
  void mnaCompPreStep(Real time, Int timeStepCount) override final;
  void mnaCompAddPostStepDependencies(
      AttributeBase::List &prevStepDependencies,
      AttributeBase::List &attributeDependencies,
      AttributeBase::List &modifiedAttributes,
      Attribute<Matrix>::Ptr &leftVector) override final;
  void
  mnaCompApplySystemMatrixStamp(SparseMatrixRow &systemMatrix) override final;
  void mnaCompApplyRightSideVectorStamp(Matrix &rightVector) override final;
  void mnaCompUpdateVoltage(const Matrix &leftVector) override final;
  void mnaCompUpdateCurrent(const Matrix &leftVector) override final;
  void mnaCompPostStep(Real time, Int timeStepCount,
                       Attribute<Matrix>::Ptr &leftVector) override final;
};

} // namespace CPS::DP
