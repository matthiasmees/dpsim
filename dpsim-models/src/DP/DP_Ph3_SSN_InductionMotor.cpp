// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0
#include <dpsim-models/DP/DP_Ph3_SSN_InductionMotor.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>

using namespace CPS;
namespace {
constexpr Real kClarkeScale = 1.2247448713915890491;        // sqrt(3/2)
constexpr Real kInverseClarkeScale = 0.8164965809277260327; // sqrt(2/3)
const Complex alpha = std::polar(1., 2. * PI / 3.);

MatrixComp unpack3(const Matrix &u) {
  MatrixComp v(3, 1);
  for (Int phase = 0; phase < 3; ++phase)
    v(phase, 0) = Complex(u(2 * phase, 0), u(2 * phase + 1, 0));
  return v;
}

void pack3(const MatrixComp &v, Matrix &u) {
  u.resize(6, 1);
  for (Int phase = 0; phase < 3; ++phase) {
    u(2 * phase, 0) = v(phase, 0).real();
    u(2 * phase + 1, 0) = v(phase, 0).imag();
  }
}

Complex positiveSequence(const MatrixComp &phase) {
  return (phase(0, 0) + alpha * phase(1, 0) + std::conj(alpha) * phase(2, 0)) /
         3.0;
}
} // namespace

DP::Ph3::SSN::InductionMotor::InductionMotor(String uid, String name,
                                             Logger::Level level)
    : MixedVTypeVariableSSNComp(uid, name, 1, 2, level) {
  mActivePower = mAttributes->create<Real>("active_power");
  mReactivePower = mAttributes->create<Real>("reactive_power");
  mMechanicalSpeedLog = mAttributes->create<Real>("mechanical_speed");
  mSlip = mAttributes->create<Real>("slip");
  **mActivePower = **mReactivePower = 0.0;
  **mMechanicalSpeedLog = **mSlip = 0.0;
  **mX = Matrix::Zero(StateCount, 1);
  MixedVTypeVariableSSNComp::setParameters(
      Matrix::Zero(StateCount, StateCount), Matrix::Zero(StateCount, 6),
      Matrix::Zero(6, StateCount), Matrix::Zero(6, 6));
}

void DP::Ph3::SSN::InductionMotor::setParameters(
    Real nominalFrequency, Int polePairs, Real statorResistance,
    Real rotorResistance, Real statorInductance, Real rotorInductance,
    Real mutualInductance, Real rotorInertia, Real mechanicalDamping,
    Real mechanicalTorque, Bool autoInitializeMechanicalTorque) {
  if (nominalFrequency <= 0.0 || polePairs <= 0 || statorResistance < 0.0 ||
      rotorResistance < 0.0 || statorInductance <= 0.0 ||
      rotorInductance <= 0.0 || mutualInductance <= 0.0 ||
      statorInductance <= mutualInductance ||
      rotorInductance <= mutualInductance || rotorInertia <= 0.0 ||
      mechanicalDamping < 0.0)
    throw std::invalid_argument(
        "Invalid three-phase DP SSN induction motor parameters.");

  mNominalFrequency = nominalFrequency;
  mPolePairs = polePairs;
  mStatorResistance = statorResistance;
  mRotorResistance = rotorResistance;
  mStatorInductance = statorInductance;
  mRotorInductance = rotorInductance;
  mMutualInductance = mutualInductance;
  mRotorInertia = rotorInertia;
  mMechanicalDamping = mechanicalDamping;
  mMechanicalTorque = mechanicalTorque;
  mAutoInitializeMechanicalTorque = autoInitializeMechanicalTorque;

  const Real determinant =
      statorInductance * rotorInductance - mutualInductance * mutualInductance;
  if (determinant <= DOUBLE_EPSILON)
    throw std::invalid_argument(
        "The induction motor inductance matrix is singular.");
  mInverseInductance << rotorInductance, 0.0, -mutualInductance, 0.0, 0.0,
      rotorInductance, 0.0, -mutualInductance, -mutualInductance, 0.0,
      statorInductance, 0.0, 0.0, -mutualInductance, 0.0, statorInductance;
  mInverseInductance /= determinant;
  mNominalMechanicalSpeed = 2.0 * PI * nominalFrequency / polePairs;
  mConfigured = true;
}

void DP::Ph3::SSN::InductionMotor::setMechanicalTorque(Real torque) {
  mMechanicalTorque = torque;
  mAutoInitializeMechanicalTorque = false;
}

void DP::Ph3::SSN::InductionMotor::evaluate(const Matrix &x, const Matrix &u,
                                            Matrix &f, Matrix &y) const {
  f.setZero(StateCount, 1);
  y.setZero(6, 1);
  const Complex psiS(x(PsiSd, 0), x(PsiSq, 0));
  const Complex psiR(x(PsiRd, 0), x(PsiRq, 0));
  const Complex is = (mRotorInductance * psiS - mMutualInductance * psiR) /
                     (mStatorInductance * mRotorInductance -
                      mMutualInductance * mMutualInductance);
  const Complex ir = (mStatorInductance * psiR - mMutualInductance * psiS) /
                     (mStatorInductance * mRotorInductance -
                      mMutualInductance * mMutualInductance);
  const Complex vs = kClarkeScale * positiveSequence(unpack3(u));
  const Real synchronousSpeed = 2.0 * PI * mFrequency;
  const Real rotorElectricalSpeed = mPolePairs * x(MechanicalSpeed, 0);
  const Complex dPsiS =
      vs - mStatorResistance * is - Complex(0.0, synchronousSpeed) * psiS;
  const Complex dPsiR =
      -mRotorResistance * ir +
      Complex(0.0, rotorElectricalSpeed - synchronousSpeed) * psiR;
  const Real torque = mPolePairs * std::imag(std::conj(psiS) * is);
  f(PsiSd, 0) = dPsiS.real();
  f(PsiSq, 0) = dPsiS.imag();
  f(PsiRd, 0) = dPsiR.real();
  f(PsiRq, 0) = dPsiR.imag();
  f(MechanicalSpeed, 0) =
      (mMechanicalTorque + torque -
       mMechanicalDamping * (x(MechanicalSpeed, 0) - mNominalMechanicalSpeed)) /
      mRotorInertia;

  const Complex phaseA = kInverseClarkeScale * is;
  const std::array<Complex, 3> phaseCurrent = {
      phaseA, phaseA * std::conj(alpha), phaseA * alpha};
  for (Int phase = 0; phase < 3; ++phase) {
    y(2 * phase, 0) = phaseCurrent[phase].real();
    y(2 * phase + 1, 0) = phaseCurrent[phase].imag();
  }
}

void DP::Ph3::SSN::InductionMotor::linearize(const Matrix &x, const Matrix &u,
                                             Matrix &A, Matrix &B, Matrix &C,
                                             Matrix &D) const {
  A.resize(StateCount, StateCount);
  B.resize(StateCount, 6);
  C.resize(6, StateCount);
  D.resize(6, 6);
  Matrix fPlus(StateCount, 1), fMinus(StateCount, 1);
  Matrix yPlus(6, 1), yMinus(6, 1);
  Matrix xPerturbed = x;
  Matrix uPerturbed = u;
  for (Int column = 0; column < StateCount; ++column) {
    const Real h = 1e-7 * std::max(1.0, std::abs(x(column, 0)));
    xPerturbed(column, 0) = x(column, 0) + h;
    evaluate(xPerturbed, u, fPlus, yPlus);
    xPerturbed(column, 0) = x(column, 0) - h;
    evaluate(xPerturbed, u, fMinus, yMinus);
    A.col(column) = (fPlus - fMinus) / (2.0 * h);
    C.col(column) = (yPlus - yMinus) / (2.0 * h);
    xPerturbed(column, 0) = x(column, 0);
  }
  for (Int column = 0; column < 6; ++column) {
    const Real h = 1e-7 * std::max(1.0, std::abs(u(column, 0)));
    uPerturbed(column, 0) = u(column, 0) + h;
    evaluate(x, uPerturbed, fPlus, yPlus);
    uPerturbed(column, 0) = u(column, 0) - h;
    evaluate(x, uPerturbed, fMinus, yMinus);
    B.col(column) = (fPlus - fMinus) / (2.0 * h);
    D.col(column) = (yPlus - yMinus) / (2.0 * h);
    uPerturbed(column, 0) = u(column, 0);
  }
}

Bool DP::Ph3::SSN::InductionMotor::updateComponentParameters() {
  if (!mConfigured || mFrequency <= 0.0)
    throw std::logic_error(
        "Configure the DP induction motor before simulation.");
  pack3(**mIntfVoltage, mPackedVoltage);
  linearize(**mX, mPackedVoltage, mA, mB, mC, mD);
  evaluate(**mX, mPackedVoltage, mEvaluationDerivative, mEvaluationOutput);
  mE = mEvaluationDerivative - mA * (**mX) - mB * mPackedVoltage;
  mF = mEvaluationOutput - mC * (**mX) - mD * mPackedVoltage;
  const Complex vSpace =
      kClarkeScale * positiveSequence(unpack3(mPackedVoltage));
  const Complex iSpace =
      kClarkeScale * positiveSequence(unpack3(mEvaluationOutput));
  const Complex power = vSpace * std::conj(iSpace);
  **mActivePower = power.real();
  **mReactivePower = power.imag();
  **mMechanicalSpeedLog = (**mX)(MechanicalSpeed, 0);
  **mSlip = (mNominalMechanicalSpeed - (**mX)(MechanicalSpeed, 0)) /
            mNominalMechanicalSpeed;
  return true;
}

void DP::Ph3::SSN::InductionMotor::initializeFromNodesAndTerminals(
    Real frequency) {
  if (!mConfigured)
    throw std::logic_error(
        "setParameters() must be called before initialization.");
  if (frequency <= 0.0)
    throw std::invalid_argument("Induction motor frequency must be positive.");
  mFrequency = frequency;
  const MatrixComp initialPhaseVoltage = buildInitialInputFromNodes(frequency);
  const Complex voltage = kClarkeScale * positiveSequence(initialPhaseVoltage);
  const Complex terminalPower =
      terminal(1)->singlePower() - terminal(0)->singlePower();
  if (std::abs(voltage) <= DOUBLE_EPSILON ||
      !std::isfinite(terminalPower.real()) ||
      !std::isfinite(terminalPower.imag()))
    throw std::logic_error(
        "Cannot derive DP induction-motor steady state from PF data.");

  const Complex statorCurrent = std::conj(terminalPower / voltage);
  const Real omega = 2.0 * PI * frequency;
  const Complex statorFlux =
      (voltage - mStatorResistance * statorCurrent) / Complex(0.0, omega);
  const Complex rotorCurrent =
      (statorFlux - mStatorInductance * statorCurrent) / mMutualInductance;
  const Complex rotorFlux =
      mMutualInductance * statorCurrent + mRotorInductance * rotorCurrent;
  if (std::abs(rotorFlux) <= DOUBLE_EPSILON)
    throw std::logic_error(
        "Cannot derive DP induction-motor slip from zero rotor flux.");
  const Complex slipCoefficient(0.0, 1.0);
  const Real slipSpeed = -std::real(std::conj(slipCoefficient * rotorFlux) *
                                    (mRotorResistance * rotorCurrent)) /
                         std::norm(rotorFlux);
  const Complex residual =
      mRotorResistance * rotorCurrent + Complex(0.0, slipSpeed) * rotorFlux;
  if (std::abs(residual) >
      1e-3 * std::max(1.0, std::abs(mRotorResistance * rotorCurrent)))
    throw std::logic_error("PF operating point is inconsistent with the DP "
                           "induction-motor parameters.");
  const Real speed = (omega - slipSpeed) / mPolePairs;
  if (!std::isfinite(speed) || speed <= 0.0)
    throw std::logic_error(
        "PF operating point implies a non-positive DP induction-motor speed.");

  **mX << statorFlux.real(), statorFlux.imag(), rotorFlux.real(),
      rotorFlux.imag(), speed;
  if (mAutoInitializeMechanicalTorque)
    mMechanicalTorque =
        -mPolePairs * std::imag(std::conj(statorFlux) * statorCurrent) +
        mMechanicalDamping * (speed - mNominalMechanicalSpeed);
  **mIntfVoltage = initialPhaseVoltage;
  updateComponentParameters();
  **mIntfCurrent = unpackComplex(mEvaluationOutput);
}

Matrix DP::Ph3::SSN::InductionMotor::getState() const { return **mX; }
