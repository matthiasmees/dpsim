// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0
#include <dpsim-models/DP/DP_Ph3_SSN_SynchronGeneratorFullOrder.h>

#include <array>
#include <cmath>
#include <stdexcept>

using namespace CPS;
namespace {
constexpr Int kFluxCount = 7;
constexpr Int kTheta = 7;
constexpr Int kOmega = 8;
constexpr Int kGovernor = 9;
constexpr Int kTurbine = 10;
constexpr Int kStateCount = 11;
const Complex kAlpha = std::polar(1., 2. * PI / 3.);
const std::array<Complex, 3> kPositiveSequenceCoefficients = {
    Complex(1., 0.), kAlpha, std::conj(kAlpha)};

MatrixComp unpackPhases(const Matrix &packed) {
  MatrixComp phases(3, 1);
  for (Int p = 0; p < 3; ++p)
    phases(p, 0) = Complex(packed(2 * p, 0), packed(2 * p + 1, 0));
  return phases;
}
} // namespace

DP::Ph3::SSN::SynchronGeneratorFullOrder::SynchronGeneratorFullOrder(
    String uid, String name, Logger::Level level)
    : MixedVTypeVariableSSNComp(uid, name, kStateCount, 0, level),
      Base::SynchronGenerator(mAttributes),
      mRotorSpeedPu(mAttributes->create<Real>("rotor_speed_pu")),
      mRotorFrequencyHz(mAttributes->create<Real>("rotor_frequency_hz")),
      mMechanicalPowerReferenceW(
          mAttributes->create<Real>("mechanical_power_reference_w")) {
  **mX = Matrix::Zero(kStateCount, 1);
  **mRotorSpeedPu = 1.;
  **mRotorFrequencyHz = 0.;
  **mMechanicalPowerReferenceW = 0.;
  setParameters(Matrix::Zero(kStateCount, kStateCount),
                Matrix::Zero(kStateCount, 6), Matrix::Zero(6, kStateCount),
                Matrix::Zero(6, 6));
}

void DP::Ph3::SSN::SynchronGeneratorFullOrder::setParametersOperationalPerUnit(
    Real nominalPower, Real nominalVoltage, Real nominalFrequency,
    Int poleNumber, Real nominalFieldCurrent, Real resistance, Real xd, Real xq,
    Real xdTransient, Real xqTransient, Real xdSubtransient,
    Real xqSubtransient, Real leakageReactance, Real td0Transient,
    Real tq0Transient, Real td0Subtransient, Real tq0Subtransient,
    Real inertia) {
  if (nominalPower <= 0. || nominalVoltage <= 0. || nominalFrequency <= 0. ||
      poleNumber <= 0 || nominalFieldCurrent <= 0. || inertia <= 0. ||
      resistance < 0. || xd <= 0. || xq <= 0. || xdTransient <= 0. ||
      xqTransient <= 0. || xdSubtransient <= 0. || xqSubtransient <= 0. ||
      leakageReactance <= 0. || td0Transient <= 0. || tq0Transient <= 0. ||
      td0Subtransient <= 0. || tq0Subtransient <= 0.)
    throw std::invalid_argument("Invalid full-order SSN machine parameters.");

  mNominalPower = nominalPower;
  mFrequency = nominalFrequency;
  mOmega = 2. * PI * nominalFrequency;
  Base::SynchronGenerator::setBaseAndOperationalPerUnitParameters(
      nominalPower, nominalVoltage, nominalFrequency, nominalFieldCurrent,
      poleNumber, resistance, xd, xq, xdTransient, xqTransient, xdSubtransient,
      xqSubtransient, leakageReactance, td0Transient, tq0Transient,
      td0Subtransient, tq0Subtransient, inertia);
  if (mNumDampingWindings != 2)
    throw std::invalid_argument(
        "Full-order SSN synchronous generator requires two q-axis damper "
        "windings.");
  mBaseV = mBase_V;
  mBaseI = mBase_I;
  mConfigured = true;
}

void DP::Ph3::SSN::SynchronGeneratorFullOrder::evaluate(const Matrix &x,
                                                        const Matrix &u,
                                                        Matrix &f,
                                                        Matrix &y) const {
  f.setZero(kStateCount, 1);
  y.setZero(6, 1);
  const MatrixComp vPhase = unpackPhases(u);
  const Complex vPositive = (vPhase(0, 0) + kAlpha * vPhase(1, 0) +
                             std::conj(kAlpha) * vPhase(2, 0)) /
                            3.;
  const Complex vdq = vPositive * std::polar(1., -x(kTheta, 0)) / mBaseV;
  const Real vd = vdq.real(), vq = vdq.imag();
  const Matrix psi = x.topRows(kFluxCount);
  const Matrix current = mFluxToCurrentMat * psi;

  f.topRows(kFluxCount).noalias() =
      (mFluxStateSpaceMat + mOmegaFluxMat * x(kOmega, 0)) * psi;
  f.topRows(kFluxCount) *= mBase_OmElec;
  f(0, 0) += mBase_OmElec * vd;
  f(1, 0) += mBase_OmElec * mVsr(1, 0);
  f(3, 0) += mBase_OmElec * vq;
  f(kTheta, 0) = (x(kOmega, 0) - 1.) * mBase_OmMech;
  const Real id = current(0, 0), iq = current(3, 0);
  const Real mechanicalPower =
      mGovernorTurbineEnabled ? x(kTurbine, 0) : **mMechTorque;
  f(kOmega, 0) =
      (mechanicalPower - (x(3, 0) * id - x(0, 0) * iq)) / (2. * **mInertia);
  if (mGovernorTurbineEnabled) {
    f(kGovernor, 0) = (mMechanicalPowerReferencePu -
                       (x(kOmega, 0) - 1.) / mGovernorDroop - x(kGovernor, 0)) /
                      mGovernorTime;
    f(kTurbine, 0) = (x(kGovernor, 0) - x(kTurbine, 0)) / mTurbineTime;
  }

  const Complex iPositive =
      mBaseI * Complex(id, iq) * std::polar(1., x(kTheta, 0));
  const std::array<Complex, 3> iPhase = {
      iPositive, std::conj(kAlpha) * iPositive, kAlpha * iPositive};
  for (Int p = 0; p < 3; ++p) {
    y(2 * p, 0) = iPhase[p].real();
    y(2 * p + 1, 0) = iPhase[p].imag();
  }
}

void DP::Ph3::SSN::SynchronGeneratorFullOrder::linearize(const Matrix &x,
                                                         const Matrix &u,
                                                         Matrix &A, Matrix &B,
                                                         Matrix &C,
                                                         Matrix &D) const {
  A.setZero(kStateCount, kStateCount);
  B.setZero(kStateCount, 6);
  C.setZero(6, kStateCount);
  D.setZero(6, 6);

  const MatrixComp vPhase = unpackPhases(u);
  const Complex vPositive = (vPhase(0, 0) + kAlpha * vPhase(1, 0) +
                             std::conj(kAlpha) * vPhase(2, 0)) /
                            3.;
  const Complex rotate = std::polar(1., -x(kTheta, 0));
  const Complex vdq = vPositive * rotate / mBaseV;
  const Real vd = vdq.real(), vq = vdq.imag();
  const Matrix psi = x.topRows(kFluxCount);
  const Matrix current = mFluxToCurrentMat * psi;
  const Real id = current(0, 0), iq = current(3, 0);

  A.topLeftCorner(kFluxCount, kFluxCount) =
      mBase_OmElec * (mFluxStateSpaceMat + mOmegaFluxMat * x(kOmega, 0));
  A.block(0, kOmega, kFluxCount, 1).noalias() =
      mBase_OmElec * mOmegaFluxMat * psi;
  A(kTheta, kOmega) = mBase_OmMech;
  for (Int j = 0; j < kFluxCount; ++j) {
    const Real dId = mFluxToCurrentMat(0, j);
    const Real dIq = mFluxToCurrentMat(3, j);
    const Real dTe =
        (j == 3 ? id : 0.) + x(3, 0) * dId - (j == 0 ? iq : 0.) - x(0, 0) * dIq;
    A(kOmega, j) = -dTe / (2. * **mInertia);
  }
  if (mGovernorTurbineEnabled) {
    A(kOmega, kTurbine) = 1. / (2. * **mInertia);
    A(kGovernor, kOmega) = -1. / (mGovernorDroop * mGovernorTime);
    A(kGovernor, kGovernor) = -1. / mGovernorTime;
    A(kTurbine, kGovernor) = 1. / mTurbineTime;
    A(kTurbine, kTurbine) = -1. / mTurbineTime;
  }

  const std::array<Complex, 3> dVdu = {
      kPositiveSequenceCoefficients[0] * rotate / (3. * mBaseV),
      kPositiveSequenceCoefficients[1] * rotate / (3. * mBaseV),
      kPositiveSequenceCoefficients[2] * rotate / (3. * mBaseV)};
  for (Int p = 0; p < 3; ++p) {
    const Complex re = dVdu[p];
    const Complex im = Complex(0., 1.) * re;
    B(0, 2 * p) = mBase_OmElec * re.real();
    B(3, 2 * p) = mBase_OmElec * re.imag();
    B(0, 2 * p + 1) = mBase_OmElec * im.real();
    B(3, 2 * p + 1) = mBase_OmElec * im.imag();
  }

  const Complex phaseGain = mBaseI * std::polar(1., x(kTheta, 0));
  const std::array<Complex, 3> phaseCoefficient = {Complex(1., 0.),
                                                   std::conj(kAlpha), kAlpha};
  for (Int p = 0; p < 3; ++p) {
    const Complex gain = phaseGain * phaseCoefficient[p];
    for (Int j = 0; j < kFluxCount; ++j) {
      const Complex dy =
          gain * Complex(mFluxToCurrentMat(0, j), mFluxToCurrentMat(3, j));
      C(2 * p, j) = dy.real();
      C(2 * p + 1, j) = dy.imag();
    }
    const Complex dTheta = gain * Complex(-iq, id);
    C(2 * p, kTheta) = dTheta.real();
    C(2 * p + 1, kTheta) = dTheta.imag();
  }

  // The Park-frame voltage depends on rotor angle; account for this in the
  // two stator-flux equations. The electrical torque itself is a function of
  // winding fluxes and therefore has no direct angle derivative.
  A(0, kTheta) = mBase_OmElec * vq;
  A(3, kTheta) = -mBase_OmElec * vd;
}

Bool DP::Ph3::SSN::SynchronGeneratorFullOrder::updateComponentParameters() {
  for (Int phase = 0; phase < 3; ++phase) {
    const Complex voltage = (**mIntfVoltage)(phase, 0);
    mPackedVoltage(2 * phase, 0) = voltage.real();
    mPackedVoltage(2 * phase + 1, 0) = voltage.imag();
  }
  linearize(**mX, mPackedVoltage, mA, mB, mC, mD);
  evaluate(**mX, mPackedVoltage, mEvaluationDerivative, mEvaluationOutput);
  mE = mEvaluationDerivative - mA * (**mX) - mB * mPackedVoltage;
  mF = mEvaluationOutput - mC * (**mX) - mD * mPackedVoltage;
  return true;
}

void DP::Ph3::SSN::SynchronGeneratorFullOrder::initializeState() {
  calcStateSpaceMatrixDQ();
  initPerUnitStates();
  **mX = Matrix::Zero(kStateCount, 1);
  (**mX).topRows(kFluxCount) = mPsisr;
  (**mX)(kTheta, 0) = mThetaMech;
  (**mX)(kOmega, 0) = **mOmMech;
  (**mX)(kGovernor, 0) = mMechanicalPowerReferencePu;
  (**mX)(kTurbine, 0) = mMechanicalPowerReferencePu;
}

void DP::Ph3::SSN::SynchronGeneratorFullOrder::initializeFromNodesAndTerminals(
    Real frequency) {
  if (!mConfigured)
    throw std::logic_error("Full-order SSN generator parameters are unset.");
  const Complex terminalPower = -terminal(0)->singlePower();
  const Complex terminalVoltage = initialSingleVoltage(1);
  const Real terminalPeak = RMS3PH_TO_PEAK1PH * std::abs(terminalVoltage);
  Base::SynchronGenerator::setInitialValues(
      terminalPower.real(), terminalPower.imag(), terminalPeak,
      std::arg(terminalVoltage), terminalPower.real());
  mMechanicalPowerReferencePu = terminalPower.real() / mNominalPower;
  **mMechanicalPowerReferenceW = terminalPower.real();
  initializeState();
  MatrixComp voltage = MatrixComp::Zero(3, 1);
  voltage(0, 0) = terminalPeak * std::polar(1., std::arg(terminalVoltage));
  voltage(1, 0) = voltage(0, 0) * SHIFT_TO_PHASE_B;
  voltage(2, 0) = voltage(0, 0) * SHIFT_TO_PHASE_C;
  **mIntfVoltage = voltage;
  for (Int phase = 0; phase < 3; ++phase) {
    mPackedVoltage(2 * phase, 0) = voltage(phase, 0).real();
    mPackedVoltage(2 * phase + 1, 0) = voltage(phase, 0).imag();
  }
  updateComponentParameters();
  evaluate(**mX, mPackedVoltage, mEvaluationDerivative, mEvaluationOutput);
  **mIntfCurrent = unpackPhases(mEvaluationOutput);
  updateLogAttributes(mPackedVoltage);
  (void)frequency;
}

void DP::Ph3::SSN::SynchronGeneratorFullOrder::setMechanicalPowerReferenceW(
    Real activePowerW) {
  if (!mConfigured || !std::isfinite(activePowerW))
    throw std::invalid_argument(
        "The full-order SSN generator power reference must be finite and the "
        "model must be configured.");
  mMechanicalPowerReferencePu = activePowerW / mNominalPower;
  **mMechanicalPowerReferenceW = activePowerW;
  **mMechTorque = mMechanicalPowerReferencePu;
}

void DP::Ph3::SSN::SynchronGeneratorFullOrder::setGovernorTurbineParameters(
    Real droop, Real governorTimeConstant, Real turbineTimeConstant) {
  if (!std::isfinite(droop) || droop <= 0. ||
      !std::isfinite(governorTimeConstant) || governorTimeConstant <= 0. ||
      !std::isfinite(turbineTimeConstant) || turbineTimeConstant <= 0.)
    throw std::invalid_argument(
        "SSN generator governor/turbine parameters must be finite and "
        "positive.");
  mGovernorDroop = droop;
  mGovernorTime = governorTimeConstant;
  mTurbineTime = turbineTimeConstant;
  mGovernorTurbineEnabled = true;
}

void DP::Ph3::SSN::SynchronGeneratorFullOrder::updateLogAttributes(
    const Matrix &) const {
  const Real speed = (**mX)(kOmega, 0);
  **mRotorSpeedPu = speed;
  **mRotorFrequencyHz = mFrequency * speed;
}

Matrix DP::Ph3::SSN::SynchronGeneratorFullOrder::getState() const {
  return **mX;
}
