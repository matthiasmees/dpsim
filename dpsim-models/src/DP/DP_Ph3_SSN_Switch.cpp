// SPDX-License-Identifier: MPL-2.0

#include <dpsim-models/DP/DP_Ph3_SSN_Switch.h>
#include <dpsim-models/MNAStampUtils.h>

#include <stdexcept>

using namespace CPS;

DP::Ph3::SSN::Switch::Switch(String uid, String name, Logger::Level logLevel)
    : VTypeSSNComp(uid, name, 3, 3, logLevel),
      Base::Ph3::Switch(mAttributes) {
  mPhaseType = PhaseType::ABC;
  setTerminalNumber(2);
}

SimPowerComp<Complex>::Ptr
DP::Ph3::SSN::Switch::clone(String copySuffix) {
  auto copy = SharedFactory<Switch>::make(copySuffix, mLogLevel);
  copy->setParameters(**mOpenResistance, **mClosedResistance, **mIsClosed);
  return copy;
}

void DP::Ph3::SSN::Switch::setParameters(Matrix openResistance,
                                         Matrix closedResistance,
                                         Bool closed) {
  const auto valid = [](const Matrix &resistance) {
    return resistance.rows() == 3 && resistance.cols() == 3 &&
           resistance.allFinite() &&
           Eigen::FullPivLU<Matrix>(resistance).rank() == 3;
  };
  if (!valid(openResistance) || !valid(closedResistance))
    throw std::invalid_argument(
        "SSN switch resistance matrices must be finite, invertible, and 3 x 3.");
  Base::Ph3::Switch::setParameters(std::move(openResistance),
                                   std::move(closedResistance), closed);
  SSNComp::setParameters(Matrix::Zero(0, 0), Matrix::Zero(0, 3),
                         Matrix::Zero(3, 0), Matrix::Zero(3, 3));
  updateOutputConductance();
}

Bool DP::Ph3::SSN::Switch::mnaIsClosed() { return Base::Ph3::Switch::isClosed(); }

void DP::Ph3::SSN::Switch::openSwitch() {
  Base::Ph3::Switch::openSwitch();
  updateOutputConductance();
}

void DP::Ph3::SSN::Switch::closeSwitch() {
  Base::Ph3::Switch::closeSwitch();
  updateOutputConductance();
}

void DP::Ph3::SSN::Switch::updateOutputConductance() {
  const Matrix conductance =
      (**mIsClosed ? **mClosedResistance : **mOpenResistance).inverse();
  mD = conductance;
  mW = conductance.cast<Complex>();
}

MatrixComp DP::Ph3::SSN::Switch::buildInitialInputFromNodes(Real) {
  MatrixComp voltage = MatrixComp::Zero(3, 1);
  const Complex phaseA = RMS3PH_TO_PEAK1PH *
                         (initialSingleVoltage(1) - initialSingleVoltage(0));
  voltage(0, 0) = phaseA;
  voltage(1, 0) = phaseA * SHIFT_TO_PHASE_B;
  voltage(2, 0) = phaseA * SHIFT_TO_PHASE_C;
  return voltage;
}

void DP::Ph3::SSN::Switch::mnaCompApplySystemMatrixStamp(
    SparseMatrixRow &) {}

void DP::Ph3::SSN::Switch::mnaCompApplyRightSideVectorStamp(Matrix &) {}

void DP::Ph3::SSN::Switch::mnaCompUpdateVoltage(const Matrix &leftVector) {
  (**mIntfVoltage).setZero();
  if (terminalNotGrounded(1))
    for (Int phase = 0; phase < 3; ++phase)
      (**mIntfVoltage)(phase, 0) =
          Math::complexFromVectorElement(leftVector, matrixNodeIndex(1, phase));
  if (terminalNotGrounded(0))
    for (Int phase = 0; phase < 3; ++phase)
      (**mIntfVoltage)(phase, 0) -=
          Math::complexFromVectorElement(leftVector, matrixNodeIndex(0, phase));
}

void DP::Ph3::SSN::Switch::mnaCompApplySwitchSystemMatrixStamp(
    Bool closed, SparseMatrixRow &systemMatrix, Int) {
  const MatrixComp conductance =
      (closed ? **mClosedResistance : **mOpenResistance)
          .cast<Complex>()
          .inverse();
  MNAStampUtils::stampAdmittanceMatrix(
      conductance, systemMatrix, matrixNodeIndex(0), matrixNodeIndex(1),
      terminalNotGrounded(0), terminalNotGrounded(1), mSLog);
}
