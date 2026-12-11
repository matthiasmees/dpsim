// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0
#include <dpsim-models/EMT/EMT_Ph3_SSN_SynchronGeneratorFullOrder.h>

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
constexpr Real kPhaseStep = 2. * PI / 3.;
} // namespace

EMT::Ph3::SSN::SynchronGeneratorFullOrder::SynchronGeneratorFullOrder(
    String uid, String name, Logger::Level level)
    : TwoTerminalVTypeVariableSSNComp(uid, name, level),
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
                Matrix::Zero(kStateCount, 3), Matrix::Zero(3, kStateCount),
                Matrix::Zero(3, 3));
}

void EMT::Ph3::SSN::SynchronGeneratorFullOrder::setParametersOperationalPerUnit(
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
  mFrequency = nominalFrequency;
  mNominalPower = nominalPower;
  Base::SynchronGenerator::setBaseAndOperationalPerUnitParameters(
      nominalPower, nominalVoltage, nominalFrequency, nominalFieldCurrent,
      poleNumber, resistance, xd, xq, xdTransient, xqTransient, xdSubtransient,
      xqSubtransient, leakageReactance, td0Transient, tq0Transient,
      td0Subtransient, tq0Subtransient, inertia);
  if (mNumDampingWindings != 2)
    throw std::invalid_argument(
        "Full-order SSN synchronous generator requires two q-axis damper "
        "windings.");
  mConfigured = true;
}

void EMT::Ph3::SSN::SynchronGeneratorFullOrder::evaluate(const Matrix &x,
                                                         const Matrix &u,
                                                         Matrix &f,
                                                         Matrix &y) const {
  f.setZero(kStateCount, 1);
  y.setZero(3, 1);
  const Real theta = x(kTheta, 0), speed = x(kOmega, 0);
  Real vd = 0., vq = 0., v0 = 0.;
  for (Int p = 0; p < 3; ++p) {
    const Real angle = theta - kPhaseStep * p;
    const Real voltage = u(p, 0) / mBase_V;
    vd += (2. / 3.) * std::cos(angle) * voltage;
    vq -= (2. / 3.) * std::sin(angle) * voltage;
    v0 += voltage / 3.;
  }
  const Matrix psi = x.topRows(kFluxCount);
  const Matrix current = mFluxToCurrentMat * psi;
  f.topRows(kFluxCount).noalias() =
      (mFluxStateSpaceMat + mOmegaFluxMat * speed) * psi;
  f.topRows(kFluxCount) *= mBase_OmElec;
  f(0, 0) += mBase_OmElec * vd;
  f(1, 0) += mBase_OmElec * mVsr(1, 0);
  f(3, 0) += mBase_OmElec * vq;
  f(6, 0) += mBase_OmElec * v0;
  f(kTheta, 0) = speed * mBase_OmMech;
  const Real mechanicalPower =
      mGovernorTurbineEnabled ? x(kTurbine, 0) : **mMechTorque;
  f(kOmega, 0) =
      (mechanicalPower - (x(3, 0) * current(0, 0) - x(0, 0) * current(3, 0))) /
      (2. * **mInertia);
  if (mGovernorTurbineEnabled) {
    f(kGovernor, 0) = (mMechanicalPowerReferencePu -
                       (speed - 1.) / mGovernorDroop - x(kGovernor, 0)) /
                      mGovernorTime;
    f(kTurbine, 0) = (x(kGovernor, 0) - x(kTurbine, 0)) / mTurbineTime;
  }
  for (Int p = 0; p < 3; ++p) {
    const Real angle = theta - kPhaseStep * p;
    y(p, 0) = mBase_I * (std::cos(angle) * current(0, 0) -
                         std::sin(angle) * current(3, 0) + current(6, 0));
  }
}

void EMT::Ph3::SSN::SynchronGeneratorFullOrder::linearize(const Matrix &x,
                                                          const Matrix &u,
                                                          Matrix &A, Matrix &B,
                                                          Matrix &C,
                                                          Matrix &D) const {
  A.setZero(kStateCount, kStateCount);
  B.setZero(kStateCount, 3);
  C.setZero(3, kStateCount);
  D.setZero(3, 3);
  const Real theta = x(kTheta, 0);
  Real vd = 0., vq = 0.;
  std::array<Real, 3> dvd{}, dvq{};
  for (Int p = 0; p < 3; ++p) {
    const Real angle = theta - kPhaseStep * p;
    const Real voltage = u(p, 0) / mBase_V;
    vd += (2. / 3.) * std::cos(angle) * voltage;
    vq -= (2. / 3.) * std::sin(angle) * voltage;
    dvd[p] = (2. / 3.) * std::cos(angle) / mBase_V;
    dvq[p] = -(2. / 3.) * std::sin(angle) / mBase_V;
  }
  const Matrix psi = x.topRows(kFluxCount);
  const Matrix current = mFluxToCurrentMat * psi;
  const Real id = current(0, 0), iq = current(3, 0);
  A.topLeftCorner(kFluxCount, kFluxCount) =
      mBase_OmElec * (mFluxStateSpaceMat + mOmegaFluxMat * x(kOmega, 0));
  A.block(0, kOmega, kFluxCount, 1).noalias() =
      mBase_OmElec * mOmegaFluxMat * psi;
  A(0, kTheta) = mBase_OmElec * vq;
  A(3, kTheta) = -mBase_OmElec * vd;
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
  for (Int p = 0; p < 3; ++p) {
    B(0, p) = mBase_OmElec * dvd[p];
    B(3, p) = mBase_OmElec * dvq[p];
    B(6, p) = mBase_OmElec / (3. * mBase_V);
  }

  for (Int p = 0; p < 3; ++p) {
    const Real angle = theta - kPhaseStep * p;
    const Real cosine = std::cos(angle), sine = std::sin(angle);
    for (Int j = 0; j < kFluxCount; ++j)
      C(p, j) =
          mBase_I * (cosine * mFluxToCurrentMat(0, j) -
                     sine * mFluxToCurrentMat(3, j) + mFluxToCurrentMat(6, j));
    C(p, kTheta) = mBase_I * (-sine * id - cosine * iq);
  }
}

Bool EMT::Ph3::SSN::SynchronGeneratorFullOrder::updateComponentParameters() {
  mPackedVoltage = **mIntfVoltage;
  linearize(**mX, mPackedVoltage, mA, mB, mC, mD);
  evaluate(**mX, mPackedVoltage, mEvaluationDerivative, mEvaluationOutput);
  setStateOffset(mEvaluationDerivative - mA * (**mX) - mB * mPackedVoltage);
  setOutputOffset(mEvaluationOutput - mC * (**mX) - mD * mPackedVoltage);
  return true;
}

void EMT::Ph3::SSN::SynchronGeneratorFullOrder::initializeState() {
  calcStateSpaceMatrixDQ();
  initPerUnitStates();
  **mX = Matrix::Zero(kStateCount, 1);
  (**mX).topRows(kFluxCount) = mPsisr;
  (**mX)(kTheta, 0) = mThetaMech;
  (**mX)(kOmega, 0) = **mOmMech;
  (**mX)(kGovernor, 0) = mMechanicalPowerReferencePu;
  (**mX)(kTurbine, 0) = mMechanicalPowerReferencePu;
}

void EMT::Ph3::SSN::SynchronGeneratorFullOrder::initializeFromNodesAndTerminals(
    Real) {
  if (!mConfigured)
    throw std::logic_error("Full-order SSN generator parameters are unset.");
  const Complex voltagePhasor = initialSingleVoltage(1);
  const Complex terminalPower = -terminal(0)->singlePower();
  const Real terminalPeak = RMS3PH_TO_PEAK1PH * std::abs(voltagePhasor);
  Base::SynchronGenerator::setInitialValues(
      terminalPower.real(), terminalPower.imag(), terminalPeak,
      std::arg(voltagePhasor), terminalPower.real());
  mMechanicalPowerReferencePu = terminalPower.real() / mNominalPower;
  initializeState();
  for (Int p = 0; p < 3; ++p) {
    const Real angle = mThetaMech - kPhaseStep * p;
    (**mIntfVoltage)(p, 0) =
        mBase_V * (std::cos(angle) * mVsr(0, 0) - std::sin(angle) * mVsr(3, 0) +
                   mVsr(6, 0));
  }
  mPackedVoltage = **mIntfVoltage;
  updateComponentParameters();
  evaluate(**mX, mPackedVoltage, mEvaluationDerivative, mEvaluationOutput);
  **mIntfCurrent = mEvaluationOutput;
  updateLogAttributes(mPackedVoltage);
  **mMechanicalPowerReferenceW = mMechanicalPowerReferencePu * mNominalPower;
}

void EMT::Ph3::SSN::SynchronGeneratorFullOrder::setMechanicalPowerReferenceW(
    Real activePowerW) {
  if (!mConfigured || !std::isfinite(activePowerW))
    throw std::invalid_argument(
        "The full-order SSN generator power reference must be finite and the "
        "model must be configured.");
  mMechanicalPowerReferencePu = activePowerW / mNominalPower;
  **mMechanicalPowerReferenceW = activePowerW;
  **mMechTorque = mMechanicalPowerReferencePu;
}

void EMT::Ph3::SSN::SynchronGeneratorFullOrder::setGovernorTurbineParameters(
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

std::vector<String>
EMT::Ph3::SSN::SynchronGeneratorFullOrder::getLocalStateNames() const {
  return {"psi_d",
          "psi_fd",
          "psi_kd",
          "psi_q",
          "psi_kq1",
          "psi_kq2",
          "psi_0",
          "rotor_angle",
          "speed_pu",
          "governor_power_pu",
          "turbine_mechanical_power_pu"};
}

void EMT::Ph3::SSN::SynchronGeneratorFullOrder::updateLogAttributes(
    const Matrix &) const {
  const Real speed = (**mX)(kOmega, 0);
  **mRotorSpeedPu = speed;
  **mRotorFrequencyHz = mFrequency * speed;
}

Matrix EMT::Ph3::SSN::SynchronGeneratorFullOrder::getState() const {
  return **mX;
}
