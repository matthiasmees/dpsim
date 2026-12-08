// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0
#include <dpsim-models/EMT/EMT_DC_SSN_Transformer.h>

#include <cmath>
#include <stdexcept>

using namespace CPS;

EMT::DC::SSN::Transformer::Transformer(String uid, String name,
                                       Logger::Level logLevel)
    : CompositePowerComp<Real>(uid, name, true, true, logLevel),
      Base::DC::Transformer(mAttributes),
      mSecondaryCurrent(mAttributes->create<Real>("i_secondary")),
      mPreviousBranchState(
          mAttributes->create<Matrix>("previous_branch_state")) {
  mPhaseType = PhaseType::DC;
  setVirtualNodeNumber(0);
  setTerminalNumber(2);
  **mIntfVoltage = Matrix::Zero(1, 1);
  **mIntfCurrent = Matrix::Zero(1, 1);
  **mSecondaryCurrent = 0.0;
  **mPreviousBranchState = Matrix::Zero(2, 1);
}

SimPowerComp<Real>::Ptr EMT::DC::SSN::Transformer::clone(String name) {
  auto copy = Transformer::make(name, mLogLevel);
  copy->setParameters(**mRatio, **mSeriesResistance, **mSeriesInductance,
                      **mInitialCurrent);
  return copy;
}

void EMT::DC::SSN::Transformer::setParameters(Real ratio, Real seriesResistance,
                                              Real seriesInductance,
                                              Real initialCurrent) {
  if (!Math::isFinite(ratio) || ratio <= 0.0 ||
      !Math::isFinite(seriesResistance) || seriesResistance < 0.0 ||
      !Math::isFinite(seriesInductance) || seriesInductance < 0.0 ||
      (seriesResistance == 0.0 && seriesInductance == 0.0) ||
      !Math::isFinite(initialCurrent))
    throw std::invalid_argument(
        "DC SSN transformer needs a positive ratio, nonnegative finite series "
        "R/L, and nonzero series impedance.");
  **mRatio = ratio;
  **mSeriesResistance = seriesResistance;
  **mSeriesInductance = seriesInductance;
  **mInitialCurrent = initialCurrent;
  mParametersSet = true;
}

void EMT::DC::SSN::Transformer::createSubComponents() {
  if (mSubCompCreated)
    return;
  if (!mParametersSet)
    throw std::logic_error("Configure the EMT DC SSN transformer before use.");
  validateDCTerminals();
  mSubCompCreated = true;
}

void EMT::DC::SSN::Transformer::validateDCTerminals() const {
  for (UInt terminalIdx = 0; terminalIdx < 2; ++terminalIdx) {
    const auto terminalNode =
        const_cast<Transformer *>(this)->node(terminalIdx);
    if (!terminalNode->isGround() && terminalNode->phaseType() != PhaseType::DC)
      throw std::invalid_argument("EMT DC SSN transformer requires DC nodes or "
                                  "ground at both terminals.");
  }
}

void EMT::DC::SSN::Transformer::initializeParentFromNodesAndTerminals(Real) {
  validateDCTerminals();
  const Real primary = initialSingleVoltage(0).real();
  const Real secondary = initialSingleVoltage(1).real();
  if (!Math::isFinite(primary) || !Math::isFinite(secondary))
    throw std::invalid_argument(
        "EMT DC SSN transformer initial voltages must be finite real values.");
  (**mIntfVoltage)(0, 0) = primary - secondary / **mRatio;
  (**mIntfCurrent)(0, 0) = **mInitialCurrent;
  (**mSecondaryCurrent) = -(**mInitialCurrent) / **mRatio;
  (**mPreviousBranchState)(0, 0) = **mInitialCurrent;
  (**mPreviousBranchState)(1, 0) = (**mIntfVoltage)(0, 0);
}

void EMT::DC::SSN::Transformer::mnaParentInitialize(Real, Real timeStep,
                                                    Attribute<Matrix>::Ptr) {
  if (!std::isfinite(timeStep) || timeStep <= 0.0)
    throw std::invalid_argument(
        "EMT DC SSN transformer requires a positive timestep.");
  mTimeStep = timeStep;
  const Real denominator =
      **mSeriesResistance + 2.0 * **mSeriesInductance / timeStep;
  if (!std::isfinite(denominator) || denominator <= 0.0)
    throw std::invalid_argument("EMT DC SSN transformer impedance is invalid.");
  mConductance = 1.0 / denominator;
}

void EMT::DC::SSN::Transformer::mnaParentApplySystemMatrixStamp(
    SparseMatrixRow &systemMatrix) {
  updateMatrixNodeIndices();
  const Bool primaryConnected = terminalNotGrounded(0);
  const Bool secondaryConnected = terminalNotGrounded(1);
  const Matrix::Index primary = matrixNodeIndex(0);
  const Matrix::Index secondary = matrixNodeIndex(1);
  const Real ratio = **mRatio;
  if (primaryConnected)
    Math::addToMatrixElement(systemMatrix, primary, primary, mConductance);
  if (primaryConnected && secondaryConnected) {
    Math::addToMatrixElement(systemMatrix, primary, secondary,
                             -mConductance / ratio);
    Math::addToMatrixElement(systemMatrix, secondary, primary,
                             -mConductance / ratio);
  }
  if (secondaryConnected)
    Math::addToMatrixElement(systemMatrix, secondary, secondary,
                             mConductance / (ratio * ratio));
}

void EMT::DC::SSN::Transformer::mnaParentApplyRightSideVectorStamp(
    Matrix &rightVector) {
  if (terminalNotGrounded(0))
    Math::addToVectorElement(rightVector, matrixNodeIndex(0), -mHistoryCurrent);
  if (terminalNotGrounded(1))
    Math::addToVectorElement(rightVector, matrixNodeIndex(1),
                             mHistoryCurrent / **mRatio);
}

Bool EMT::DC::SSN::Transformer::mnaHasCompactRightSideVectorStamp() const {
  return true;
}

void EMT::DC::SSN::Transformer::mnaAddCompactRightSideVectorStamp(
    Matrix &rightVector) {
  if (terminalNotGrounded(0))
    Math::addToVectorElement(
        rightVector, matrixNodeIndex(0),
        Math::realFromVectorElement(**mRightVector, matrixNodeIndex(0)));
  if (terminalNotGrounded(1))
    Math::addToVectorElement(
        rightVector, matrixNodeIndex(1),
        Math::realFromVectorElement(**mRightVector, matrixNodeIndex(1)));
}

void EMT::DC::SSN::Transformer::mnaCompUpdateVoltage(const Matrix &leftVector) {
  Real primary = 0.0, secondary = 0.0;
  if (terminalNotGrounded(0))
    primary = Math::realFromVectorElement(leftVector, matrixNodeIndex(0));
  if (terminalNotGrounded(1))
    secondary = Math::realFromVectorElement(leftVector, matrixNodeIndex(1));
  (**mIntfVoltage)(0, 0) = primary - secondary / **mRatio;
}

void EMT::DC::SSN::Transformer::mnaCompUpdateCurrent(const Matrix &) {
  const Real current = mConductance * (**mIntfVoltage)(0, 0) + mHistoryCurrent;
  (**mIntfCurrent)(0, 0) = current;
  (**mSecondaryCurrent) = -current / **mRatio;
}

void EMT::DC::SSN::Transformer::mnaParentPreStep(Real, Int) {
  const Real inductance = **mSeriesInductance;
  if (inductance > 0.0) {
    const Real previousCurrent = (**mPreviousBranchState)(0, 0);
    const Real previousVoltage = (**mPreviousBranchState)(1, 0);
    mHistoryCurrent =
        mConductance * (previousVoltage +
                        (2.0 * inductance / mTimeStep - **mSeriesResistance) *
                            previousCurrent);
  } else {
    mHistoryCurrent = 0.0;
  }
  mnaCompApplyRightSideVectorStamp(**mRightVector);
}

void EMT::DC::SSN::Transformer::mnaParentPostStep(
    Real, Int, Attribute<Matrix>::Ptr &leftVector) {
  mnaCompUpdateVoltage(**leftVector);
  mnaCompUpdateCurrent(**leftVector);
  (**mPreviousBranchState)(0, 0) = (**mIntfCurrent)(0, 0);
  (**mPreviousBranchState)(1, 0) = (**mIntfVoltage)(0, 0);
}

void EMT::DC::SSN::Transformer::mnaParentAddPreStepDependencies(
    AttributeBase::List &previousStepDependencies, AttributeBase::List &,
    AttributeBase::List &modifiedAttributes) {
  previousStepDependencies.push_back(mPreviousBranchState);
  modifiedAttributes.push_back(mRightVector);
}

void EMT::DC::SSN::Transformer::mnaParentAddPostStepDependencies(
    AttributeBase::List &, AttributeBase::List &attributeDependencies,
    AttributeBase::List &modifiedAttributes,
    Attribute<Matrix>::Ptr &leftVector) {
  attributeDependencies.push_back(leftVector);
  modifiedAttributes.push_back(mIntfVoltage);
  modifiedAttributes.push_back(mIntfCurrent);
  modifiedAttributes.push_back(mSecondaryCurrent);
  modifiedAttributes.push_back(mPreviousBranchState);
}
