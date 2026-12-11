// SPDX-FileCopyrightText: 2026 Institute for Automation of Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0

#include <dpsim-models/DP/DP_Ph3_SSN_GridFollowingInverter.h>

#include <algorithm>
#include <cmath>
#include <stdexcept>

using namespace CPS;
namespace {
constexpr Real kThreeHalves = 1.5;
constexpr Real kSqrtThreeHalves = 1.2247448713915890491;
constexpr Real kSqrtTwoThirds = 0.81649658092772603273;
const Complex kAlpha = std::polar(1.0, 2.0 * PI / 3.0);

Complex positiveSequence(const MatrixComp &phases) {
  return (phases(0, 0) + kAlpha * phases(1, 0) +
          std::conj(kAlpha) * phases(2, 0)) /
         3.0;
}
} // namespace

DP::Ph3::SSN::GridFollowingInverter::GridFollowingInverter(
    String uid, String name, Logger::Level logLevel)
    : MixedVTypeVariableSSNComp(uid, name, RealStateCount, ComplexStateCount,
                                logLevel),
      mActivePower(mAttributes->create<Real>("active_power")),
      mReactivePower(mAttributes->create<Real>("reactive_power")),
      mActivePowerReferenceW(
          mAttributes->create<Real>("active_power_reference_w")),
      mReactivePowerReferenceVar(
          mAttributes->create<Real>("reactive_power_reference_var")),
      mGridFrequency(mAttributes->create<Real>("grid_frequency")) {
  for (const String &stateName :
       {"theta_pll_rad", "pll_integrator", "p_filtered_W", "q_filtered_var",
        "active_power_integrator", "reactive_power_integrator",
        "current_d_integrator", "current_q_integrator"})
    mControllerStateAttributes.push_back(
        mAttributes->create<Real>("state_" + stateName));
  **mX = Matrix::Zero(StateCount, 1);
  **mActivePower = **mReactivePower = **mGridFrequency = 0.0;
  **mActivePowerReferenceW = **mReactivePowerReferenceVar = 0.0;
  MixedVTypeVariableSSNComp::setParameters(
      Matrix::Zero(StateCount, StateCount), Matrix::Zero(StateCount, 6),
      Matrix::Zero(6, StateCount), Matrix::Zero(6, 6));
}

void DP::Ph3::SSN::GridFollowingInverter::setParameters(
    Real lf, Real cf, Real rf, Real rc, Real nominalFrequencyHz, Real kpPll,
    Real kiPll, Real omegaCutoff, Real activePowerReference,
    Real reactivePowerReference, Real kpPower, Real kiPower, Real kpCurrent,
    Real kiCurrent) {
  const Real values[] = {lf,
                         cf,
                         rf,
                         rc,
                         nominalFrequencyHz,
                         kpPll,
                         kiPll,
                         omegaCutoff,
                         activePowerReference,
                         reactivePowerReference,
                         kpPower,
                         kiPower,
                         kpCurrent,
                         kiCurrent};
  if (!std::all_of(std::begin(values), std::end(values),
                   [](Real value) { return std::isfinite(value); }) ||
      lf <= 0.0 || cf <= 0.0 || rf < 0.0 || rc <= 0.0 ||
      nominalFrequencyHz <= 0.0 || kiPll == 0.0 || omegaCutoff < 0.0 ||
      kiPower == 0.0 || kiCurrent == 0.0)
    throw std::invalid_argument("Invalid three-phase DP SSN GFL parameters.");

  mLf = lf;
  mCf = cf;
  mRf = rf;
  mRc = rc;
  mOmegaNominal = 2.0 * PI * nominalFrequencyHz;
  mKpPll = kpPll;
  mKiPll = kiPll;
  mOmegaCutoff = omegaCutoff;
  mPReference = activePowerReference;
  mQReference = reactivePowerReference;
  **mActivePowerReferenceW = mPReference;
  **mReactivePowerReferenceVar = mQReference;
  mKpPower = kpPower;
  mKiPower = kiPower;
  mKpCurrent = kpCurrent;
  mKiCurrent = kiCurrent;
  mConfigured = true;
}

void DP::Ph3::SSN::GridFollowingInverter::setActivePowerReference(
    Real reference) {
  if (!std::isfinite(reference))
    throw std::invalid_argument(
        "DP SSN GFL active-power reference must be finite.");
  mPReference = reference;
  **mActivePowerReferenceW = reference;
}

void DP::Ph3::SSN::GridFollowingInverter::setReactivePowerReference(
    Real reference) {
  if (!std::isfinite(reference))
    throw std::invalid_argument(
        "DP SSN GFL reactive-power reference must be finite.");
  mQReference = reference;
  **mReactivePowerReferenceVar = reference;
}

MatrixComp
DP::Ph3::SSN::GridFollowingInverter::unpackPhaseInput(const Matrix &u) const {
  if (u.rows() != 6 || u.cols() != 1)
    throw std::invalid_argument("DP SSN GFL input vector has invalid size.");
  return unpackComplex(u);
}

Matrix
DP::Ph3::SSN::GridFollowingInverter::packPhaseOutput(const MatrixComp &y) {
  return packComplex(y);
}

void DP::Ph3::SSN::GridFollowingInverter::evaluate(const Matrix &x,
                                                   const Matrix &u, Matrix &f,
                                                   Matrix &y) const {
  if (x.rows() != StateCount || x.cols() != 1 || u.rows() != 6 || u.cols() != 1)
    throw std::invalid_argument("DP SSN GFL state or input size is invalid.");
  f.setZero(StateCount, 1);

  const MatrixComp phaseVoltage = unpackPhaseInput(u);
  const Complex terminalVoltage = positiveSequence(phaseVoltage);
  const Complex capacitorVoltage(x(CapacitorVoltage, 0),
                                 x(CapacitorVoltage + 1, 0));
  const Complex filterCurrent(x(FilterCurrent, 0), x(FilterCurrent + 1, 0));
  const Real delta = x(Delta, 0);
  const Complex toDq = std::polar(1.0, -delta);
  const Complex vcDq = kSqrtThreeHalves * capacitorVoltage * toDq;
  const Complex gridCurrent = (capacitorVoltage - terminalVoltage) / mRc;
  const Complex gridCurrentDq = kSqrtThreeHalves * gridCurrent * toDq;
  const Real vcD = vcDq.real();
  const Real vcQ = vcDq.imag();
  const Real igD = gridCurrentDq.real();
  const Real igQ = gridCurrentDq.imag();
  const Real p = vcD * igD + vcQ * igQ;
  const Real q = -vcD * igQ + vcQ * igD;

  f(Delta, 0) = mKpPll * vcQ + mKiPll * x(PllIntegrator, 0);
  f(PllIntegrator, 0) = vcQ;
  f(ActivePowerFiltered, 0) = mOmegaCutoff * (p - x(ActivePowerFiltered, 0));
  f(ReactivePowerFiltered, 0) =
      mOmegaCutoff * (q - x(ReactivePowerFiltered, 0));
  f(ActivePowerIntegrator, 0) = mPReference - x(ActivePowerFiltered, 0);
  f(ReactivePowerIntegrator, 0) = x(ReactivePowerFiltered, 0) - mQReference;

  const Real currentReferenceD =
      mKpPower * (mPReference - x(ActivePowerFiltered, 0)) +
      mKiPower * x(ActivePowerIntegrator, 0);
  const Real currentReferenceQ =
      mKpPower * (x(ReactivePowerFiltered, 0) - mQReference) +
      mKiPower * x(ReactivePowerIntegrator, 0);
  const Real errorD = currentReferenceD - igD;
  const Real errorQ = currentReferenceQ - igQ;
  f(CurrentDIntegrator, 0) = errorD;
  f(CurrentQIntegrator, 0) = errorQ;
  const Real converterVoltageD =
      mKpCurrent * errorD + mKiCurrent * x(CurrentDIntegrator, 0);
  const Real converterVoltageQ =
      mKpCurrent * errorQ + mKiCurrent * x(CurrentQIntegrator, 0);
  const Complex converterVoltage =
      kSqrtTwoThirds * Complex(converterVoltageD, converterVoltageQ) *
      std::polar(1.0, delta);

  const Complex j(0.0, 1.0);
  const Complex dVc =
      (filterCurrent + (terminalVoltage - capacitorVoltage) / mRc) / mCf -
      j * mOmegaNominal * capacitorVoltage;
  const Complex dIf =
      (converterVoltage - capacitorVoltage - mRf * filterCurrent) / mLf -
      j * mOmegaNominal * filterCurrent;
  f(CapacitorVoltage, 0) = dVc.real();
  f(CapacitorVoltage + 1, 0) = dVc.imag();
  f(FilterCurrent, 0) = dIf.real();
  f(FilterCurrent + 1, 0) = dIf.imag();

  MatrixComp output(3, 1);
  output(0, 0) = (terminalVoltage - capacitorVoltage) / mRc;
  output(1, 0) = output(0, 0) * std::conj(kAlpha);
  output(2, 0) = output(0, 0) * kAlpha;
  y = packPhaseOutput(output);
}

void DP::Ph3::SSN::GridFollowingInverter::linearize(const Matrix &x,
                                                    const Matrix &u, Matrix &a,
                                                    Matrix &b, Matrix &c,
                                                    Matrix &d) const {
  a.resize(StateCount, StateCount);
  b.resize(StateCount, 6);
  c.resize(6, StateCount);
  d.resize(6, 6);
  Matrix xp = x;
  Matrix up = u;
  Matrix fp(StateCount, 1), fm(StateCount, 1), yp(6, 1), ym(6, 1);
  for (Int column = 0; column < StateCount; ++column) {
    const Real h = 1e-7 * std::max(1.0, std::abs(x(column, 0)));
    xp(column, 0) = x(column, 0) + h;
    evaluate(xp, u, fp, yp);
    xp(column, 0) = x(column, 0) - h;
    evaluate(xp, u, fm, ym);
    a.col(column) = (fp - fm) / (2.0 * h);
    c.col(column) = (yp - ym) / (2.0 * h);
    xp(column, 0) = x(column, 0);
  }
  for (Int column = 0; column < 6; ++column) {
    const Real h = 1e-7 * std::max(1.0, std::abs(u(column, 0)));
    up(column, 0) = u(column, 0) + h;
    evaluate(x, up, fp, yp);
    up(column, 0) = u(column, 0) - h;
    evaluate(x, up, fm, ym);
    b.col(column) = (fp - fm) / (2.0 * h);
    d.col(column) = (yp - ym) / (2.0 * h);
    up(column, 0) = u(column, 0);
  }
}

Bool DP::Ph3::SSN::GridFollowingInverter::updateComponentParameters() {
  if (!mConfigured)
    throw std::logic_error("Configure the DP SSN GFL before simulation.");
  const Matrix input = packComplex(**inputAttribute());
  Matrix f(StateCount, 1), y(6, 1);
  linearize(**mX, input, mA, mB, mC, mD);
  evaluate(**mX, input, f, y);
  mE = f - mA * (**mX) - mB * input;
  mF = y - mC * (**mX) - mD * input;
  return true;
}

void DP::Ph3::SSN::GridFollowingInverter::updateLogAttributes(
    const Matrix &u) const {
  Matrix derivative(StateCount, 1), output(6, 1);
  evaluate(**mX, u, derivative, output);
  const MatrixComp phases = unpackComplex(u);
  const MatrixComp currents = unpackComplex(output);
  const Complex voltage = positiveSequence(phases);
  const Complex injectionCurrent = -positiveSequence(currents);
  const Complex power = kThreeHalves * voltage * std::conj(injectionCurrent);
  **mActivePower = power.real();
  **mReactivePower = power.imag();
  **mGridFrequency = (mOmegaNominal + derivative(Delta, 0)) / (2.0 * PI);
  for (Int state = 0; state < RealStateCount; ++state)
    **mControllerStateAttributes[static_cast<std::size_t>(state)] =
        (**mX)(state, 0);
}

void DP::Ph3::SSN::GridFollowingInverter::initializeFromNodesAndTerminals(
    Real frequency) {
  if (!mConfigured || !std::isfinite(frequency) || frequency <= 0.0)
    throw std::logic_error("Configure the DP SSN GFL before initialization.");
  const MatrixComp inputPhases = buildInitialInputFromNodes(frequency);
  const Complex terminalVoltage = positiveSequence(inputPhases);
  Complex capacitorVoltage = terminalVoltage;
  Complex gridCurrent = 0.0;
  const Complex power(mPReference, mQReference);
  for (Int iteration = 0; iteration < mInitializationMaxIterations;
       ++iteration) {
    if (std::abs(capacitorVoltage) < mInitializationTolerance)
      throw std::runtime_error("DP SSN GFL cannot initialize at zero voltage.");
    gridCurrent = std::conj(power / (kThreeHalves * capacitorVoltage));
    const Complex nextVoltage = terminalVoltage + mRc * gridCurrent;
    if (std::abs(nextVoltage - capacitorVoltage) < mInitializationTolerance) {
      capacitorVoltage = nextVoltage;
      break;
    }
    capacitorVoltage = nextVoltage;
  }
  const Complex filterCurrent =
      gridCurrent + Complex(0.0, 1.0) * mOmegaNominal * mCf * capacitorVoltage;
  const Complex converterVoltage =
      capacitorVoltage + Complex(mRf, mOmegaNominal * mLf) * filterCurrent;
  const Real delta = std::arg(capacitorVoltage);
  const Complex toDq = std::polar(1.0, -delta);
  const Complex vcDq = kSqrtThreeHalves * capacitorVoltage * toDq;
  const Complex igDq = kSqrtThreeHalves * gridCurrent * toDq;
  const Complex ifDq = kSqrtThreeHalves * filterCurrent * toDq;
  const Complex converterDq = kSqrtThreeHalves * converterVoltage * toDq;
  const Real p = (vcDq.real() * igDq.real() + vcDq.imag() * igDq.imag());
  const Real q = (-vcDq.real() * igDq.imag() + vcDq.imag() * igDq.real());

  Matrix x = Matrix::Zero(StateCount, 1);
  x(Delta, 0) = delta;
  x(ActivePowerFiltered, 0) = p;
  x(ReactivePowerFiltered, 0) = q;
  x(ActivePowerIntegrator, 0) = igDq.real() / mKiPower;
  x(ReactivePowerIntegrator, 0) = igDq.imag() / mKiPower;
  x(CurrentDIntegrator, 0) = converterDq.real() / mKiCurrent;
  x(CurrentQIntegrator, 0) = converterDq.imag() / mKiCurrent;
  MatrixComp electricalStates(2, 1);
  electricalStates(0, 0) = capacitorVoltage;
  electricalStates(1, 0) = filterCurrent;
  x.block(RealStateCount, 0, 4, 1) = packComplex(electricalStates);
  **mX = x;
  **mIntfVoltage = inputPhases;
  Matrix derivative(StateCount, 1), output(6, 1);
  evaluate(x, packComplex(inputPhases), derivative, output);
  **mIntfCurrent = unpackComplex(output);
  updateComponentParameters();
  updateLogAttributes(packComplex(inputPhases));
}

Matrix DP::Ph3::SSN::GridFollowingInverter::getState() const { return **mX; }

Matrix DP::Ph3::SSN::GridFollowingInverter::getStateDerivative() const {
  Matrix derivative(StateCount, 1), output(6, 1);
  evaluate(**mX, packComplex(**mIntfVoltage), derivative, output);
  return derivative;
}

Matrix DP::Ph3::SSN::GridFollowingInverter::getInterfaceVoltage() const {
  const MatrixComp voltage = **mIntfVoltage;
  Matrix realVoltage(voltage.rows(), 1);
  for (Matrix::Index phase = 0; phase < voltage.rows(); ++phase)
    realVoltage(phase, 0) = voltage(phase, 0).real();
  return realVoltage;
}

Matrix DP::Ph3::SSN::GridFollowingInverter::getInterfaceCurrent() const {
  const MatrixComp current = **mIntfCurrent;
  Matrix realCurrent(current.rows(), 1);
  for (Matrix::Index phase = 0; phase < current.rows(); ++phase)
    realCurrent(phase, 0) = current(phase, 0).real();
  return realCurrent;
}
