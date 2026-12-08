// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0
#include <dpsim-models/DP/DP_DC_SSN_Transformer.h>

#include <cmath>
#include <stdexcept>

using namespace CPS;

DP::DC::SSN::Transformer::Transformer(String uid, String name,
                                      Logger::Level logLevel)
    : CompositePowerComp<Complex>(uid, name, true, true, logLevel),
      Base::DC::Transformer(mAttributes),
      mSecondaryCurrent(mAttributes->create<Complex>("i_secondary")),
      mPreviousBranchState(
          mAttributes->create<MatrixComp>("previous_branch_state")) {
  mPhaseType = PhaseType::DC;
  setVirtualNodeNumber(0);
  setTerminalNumber(2);
  **mIntfVoltage = MatrixComp::Zero(1, 1);
  **mIntfCurrent = MatrixComp::Zero(1, 1);
  **mSecondaryCurrent = Complex(0.0, 0.0);
  **mPreviousBranchState = MatrixComp::Zero(2, 1);
}

SimPowerComp<Complex>::Ptr DP::DC::SSN::Transformer::clone(String name) {
  auto copy = Transformer::make(name, mLogLevel);
  copy->setParameters(**mRatio, **mSeriesResistance, **mSeriesInductance,
                      **mInitialCurrent);
  return copy;
}

void DP::DC::SSN::Transformer::setParameters(Real ratio, Real seriesResistance,
                                             Real seriesInductance,
                                             Real initialCurrent) {
  if (!Math::isFinite(ratio) || ratio <= 0.0 ||
      !Math::isFinite(seriesResistance) || seriesResistance < 0.0 ||
      !Math::isFinite(seriesInductance) || seriesInductance < 0.0 ||
      (seriesResistance == 0.0 && seriesInductance == 0.0) ||
      !Math::isFinite(initialCurrent))
    throw std::invalid_argument(
        "DP DC SSN transformer needs a positive ratio, nonnegative finite "
        "series R/L, and nonzero series impedance.");
  **mRatio = ratio;
  **mSeriesResistance = seriesResistance;
  **mSeriesInductance = seriesInductance;
  **mInitialCurrent = initialCurrent;
  mParametersSet = true;
}

void DP::DC::SSN::Transformer::createSubComponents() {
  if (mSubCompCreated)
    return;
  if (!mParametersSet)
    throw std::logic_error("Configure the DP DC SSN transformer before use.");
  validateDCTerminals();
  mSubCompCreated = true;
}

void DP::DC::SSN::Transformer::validateDCTerminals() const {
  for (UInt terminalIdx = 0; terminalIdx < 2; ++terminalIdx) {
    const auto terminalNode =
        const_cast<Transformer *>(this)->node(terminalIdx);
    if (!terminalNode->isGround() && terminalNode->phaseType() != PhaseType::DC)
      throw std::invalid_argument("DP DC SSN transformer requires DC nodes or "
                                  "ground at both terminals.");
  }
}

void DP::DC::SSN::Transformer::initializeParentFromNodesAndTerminals(Real) {
  validateDCTerminals();
  const Complex primary = initialSingleVoltage(0);
  const Complex secondary = initialSingleVoltage(1);
  if (!Math::isFinite(primary) || !Math::isFinite(secondary) ||
      std::abs(primary.imag()) > 1e-12 || std::abs(secondary.imag()) > 1e-12)
    throw std::invalid_argument(
        "DP DC SSN transformer initial voltages must be finite real values.");
  const Complex voltage = primary - secondary / **mRatio;
  const Complex current(**mInitialCurrent, 0.0);
  (**mIntfVoltage)(0, 0) = voltage;
  (**mIntfCurrent)(0, 0) = current;
  (**mSecondaryCurrent) = -current / **mRatio;
  (**mPreviousBranchState)(0, 0) = current;
  (**mPreviousBranchState)(1, 0) = voltage;
}

void DP::DC::SSN::Transformer::mnaParentInitialize(Real, Real timeStep,
                                                   Attribute<Matrix>::Ptr) {
  if (!Math::isFinite(timeStep) || timeStep <= 0.0)
    throw std::invalid_argument(
        "DP DC SSN transformer requires a positive timestep.");
  mTimeStep = timeStep;
  const Real denominator =
      **mSeriesResistance + 2.0 * **mSeriesInductance / timeStep;
  if (!Math::isFinite(denominator) || denominator <= 0.0)
    throw std::invalid_argument("DP DC SSN transformer impedance is invalid.");
  mConductance = 1.0 / denominator;
}

void DP::DC::SSN::Transformer::mnaParentApplySystemMatrixStamp(
    SparseMatrixRow &systemMatrix) {
  updateMatrixNodeIndices();
  const Bool primaryConnected = terminalNotGrounded(0);
  const Bool secondaryConnected = terminalNotGrounded(1);
  const Matrix::Index primary = matrixNodeIndex(0);
  const Matrix::Index secondary = matrixNodeIndex(1);
  const Real ratio = **mRatio;
  for (UInt freq = 0; freq < mNumFreqs; ++freq) {
    if (primaryConnected)
      Math::addToMatrixElement(systemMatrix, primary, primary,
                               Complex(mConductance, 0.0), mNumFreqs, freq);
    if (primaryConnected && secondaryConnected) {
      Math::addToMatrixElement(systemMatrix, primary, secondary,
                               Complex(-mConductance / ratio, 0.0), mNumFreqs,
                               freq);
      Math::addToMatrixElement(systemMatrix, secondary, primary,
                               Complex(-mConductance / ratio, 0.0), mNumFreqs,
                               freq);
    }
    if (secondaryConnected)
      Math::addToMatrixElement(systemMatrix, secondary, secondary,
                               Complex(mConductance / (ratio * ratio), 0.0),
                               mNumFreqs, freq);
  }
}

void DP::DC::SSN::Transformer::mnaParentApplyRightSideVectorStamp(
    Matrix &rightVector) {
  for (UInt freq = 0; freq < mNumFreqs; ++freq) {
    if (terminalNotGrounded(0))
      Math::addToVectorElement(rightVector, matrixNodeIndex(0),
                               -mHistoryCurrent, mNumFreqs, freq);
    if (terminalNotGrounded(1))
      Math::addToVectorElement(rightVector, matrixNodeIndex(1),
                               mHistoryCurrent / **mRatio, mNumFreqs, freq);
  }
}

Bool DP::DC::SSN::Transformer::mnaHasCompactRightSideVectorStamp() const {
  return true;
}

void DP::DC::SSN::Transformer::mnaAddCompactRightSideVectorStamp(
    Matrix &rightVector) {
  for (UInt freq = 0; freq < mNumFreqs; ++freq) {
    if (terminalNotGrounded(0))
      Math::addToVectorElement(
          rightVector, matrixNodeIndex(0),
          Math::complexFromVectorElement(**mRightVector, matrixNodeIndex(0),
                                         mNumFreqs, freq),
          mNumFreqs, freq);
    if (terminalNotGrounded(1))
      Math::addToVectorElement(
          rightVector, matrixNodeIndex(1),
          Math::complexFromVectorElement(**mRightVector, matrixNodeIndex(1),
                                         mNumFreqs, freq),
          mNumFreqs, freq);
  }
}

void DP::DC::SSN::Transformer::mnaCompUpdateVoltage(const Matrix &leftVector) {
  Complex primary(0.0, 0.0), secondary(0.0, 0.0);
  if (terminalNotGrounded(0))
    primary = Math::complexFromVectorElement(leftVector, matrixNodeIndex(0));
  if (terminalNotGrounded(1))
    secondary = Math::complexFromVectorElement(leftVector, matrixNodeIndex(1));
  (**mIntfVoltage)(0, 0) = primary - secondary / **mRatio;
}

void DP::DC::SSN::Transformer::mnaCompUpdateCurrent(const Matrix &) {
  const Complex current =
      mConductance * (**mIntfVoltage)(0, 0) + mHistoryCurrent;
  (**mIntfCurrent)(0, 0) = current;
  (**mSecondaryCurrent) = -current / **mRatio;
}

void DP::DC::SSN::Transformer::mnaParentPreStep(Real, Int) {
  const Real inductance = **mSeriesInductance;
  if (inductance > 0.0) {
    const Complex previousCurrent = (**mPreviousBranchState)(0, 0);
    const Complex previousVoltage = (**mPreviousBranchState)(1, 0);
    mHistoryCurrent =
        mConductance * (previousVoltage +
                        (2.0 * inductance / mTimeStep - **mSeriesResistance) *
                            previousCurrent);
  } else {
    mHistoryCurrent = Complex(0.0, 0.0);
  }
  mnaCompApplyRightSideVectorStamp(**mRightVector);
}

void DP::DC::SSN::Transformer::mnaParentPostStep(
    Real, Int, Attribute<Matrix>::Ptr &leftVector) {
  mnaCompUpdateVoltage(**leftVector);
  mnaCompUpdateCurrent(**leftVector);
  (**mPreviousBranchState)(0, 0) = (**mIntfCurrent)(0, 0);
  (**mPreviousBranchState)(1, 0) = (**mIntfVoltage)(0, 0);
}

void DP::DC::SSN::Transformer::mnaParentAddPreStepDependencies(
    AttributeBase::List &previousStepDependencies, AttributeBase::List &,
    AttributeBase::List &modifiedAttributes) {
  previousStepDependencies.push_back(mPreviousBranchState);
  modifiedAttributes.push_back(mRightVector);
}

void DP::DC::SSN::Transformer::mnaParentAddPostStepDependencies(
    AttributeBase::List &, AttributeBase::List &attributeDependencies,
    AttributeBase::List &modifiedAttributes,
    Attribute<Matrix>::Ptr &leftVector) {
  attributeDependencies.push_back(leftVector);
  modifiedAttributes.push_back(mIntfVoltage);
  modifiedAttributes.push_back(mIntfCurrent);
  modifiedAttributes.push_back(mSecondaryCurrent);
  modifiedAttributes.push_back(mPreviousBranchState);
}
