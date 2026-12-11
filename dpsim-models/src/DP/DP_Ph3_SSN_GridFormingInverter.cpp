/* SPDX-FileCopyrightText: 2026 Institute for Automation of Power Systems, EONERC, RWTH Aachen University
 * SPDX-License-Identifier: MPL-2.0
 */

#include <dpsim-models/DP/DP_Ph3_SSN_GridFormingInverter.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <utility>

using namespace CPS;
namespace {
constexpr Real kThreeHalves = 1.5;
const Complex kAlpha = std::polar(1.0, 2.0 * PI / 3.0);

bool finiteParameter(Real value) {
  static_assert(sizeof(Real) == sizeof(std::uint64_t));
  static_assert(std::numeric_limits<Real>::is_iec559);
  std::uint64_t bits = 0;
  std::memcpy(&bits, &value, sizeof(bits));
  return (bits & UINT64_C(0x7ff0000000000000)) != UINT64_C(0x7ff0000000000000);
}

Complex positiveSequence(const MatrixComp &phases) {
  return (phases(0, 0) + kAlpha * phases(1, 0) +
          std::conj(kAlpha) * phases(2, 0)) /
         3.0;
}
} // namespace

DP::Ph3::SSN::GridFormingInverter::GridFormingInverter(String uid, String name,
                                                       Logger::Level level)
    : MixedVTypeVariableSSNComp(uid, name, RealStateCount, 2, level),
      mActivePower(mAttributes->create<Real>("active_power")),
      mReactivePower(mAttributes->create<Real>("reactive_power")),
      mActivePowerReferenceW(
          mAttributes->create<Real>("active_power_reference_w")),
      mReactivePowerReferenceVar(
          mAttributes->create<Real>("reactive_power_reference_var")),
      mGridFrequency(mAttributes->create<Real>("grid_frequency")),
      mActivePowerFiltered(mAttributes->create<Real>("active_power_filtered")),
      mReactivePowerFiltered(
          mAttributes->create<Real>("reactive_power_filtered")),
      mAngleDeviation(mAttributes->create<Real>("angle_deviation")),
      mVoltageMagnitude(mAttributes->create<Real>("voltage_magnitude")) {
  for (const String &stateName :
       {"p_filtered_W", "q_filtered_var", "omega_rad_per_s", "theta_rad",
        "voltage_magnitude_V", "voltage_integrator_d_Vs",
        "voltage_integrator_q_Vs", "current_integrator_d_As",
        "current_integrator_q_As", "delay_voltage_d_V", "delay_voltage_q_V",
        "capacitor_voltage_d_V", "capacitor_voltage_q_V", "grid_current_d_A",
        "grid_current_q_A", "filter_current_d_A", "filter_current_q_A"})
    mControllerStateAttributes.push_back(
        mAttributes->create<Real>("state_" + stateName));
  **mX = Matrix::Zero(StateCount, 1);
  **mActivePower = **mReactivePower = **mGridFrequency = 0.0;
  **mActivePowerReferenceW = **mReactivePowerReferenceVar = 0.0;
  **mActivePowerFiltered = **mReactivePowerFiltered = **mAngleDeviation =
      **mVoltageMagnitude = 0.0;
  MixedVTypeVariableSSNComp::setParameters(
      Matrix::Zero(StateCount, StateCount), Matrix::Zero(StateCount, 6),
      Matrix::Zero(6, StateCount), Matrix::Zero(6, 6));
}

void DP::Ph3::SSN::GridFormingInverter::setParameters(
    Real lf, Real cf, Real rf, Real rc, Real nominalVoltagePeakPhase,
    Real nominalFrequencyHz, Real activePowerReference,
    Real reactivePowerReference, Real virtualInertia, Real dampingCoefficient,
    Real voltageDroopGain, Real reactiveIntegralGain, Real kpVoltage,
    Real kiVoltage, Real kpCurrent, Real kiCurrent, Real activeDampingGain,
    Real powerFilterCutoff, Real delayBandwidth) {
  const Real values[] = {lf,
                         cf,
                         rf,
                         rc,
                         nominalVoltagePeakPhase,
                         nominalFrequencyHz,
                         activePowerReference,
                         reactivePowerReference,
                         virtualInertia,
                         dampingCoefficient,
                         voltageDroopGain,
                         reactiveIntegralGain,
                         kpVoltage,
                         kiVoltage,
                         kpCurrent,
                         kiCurrent,
                         activeDampingGain,
                         powerFilterCutoff,
                         delayBandwidth};
  if (!std::all_of(std::begin(values), std::end(values),
                   [](Real value) { return finiteParameter(value); }) ||
      lf <= 0.0 || cf <= 0.0 || rf < 0.0 || rc <= 0.0 ||
      nominalVoltagePeakPhase <= 0.0 || nominalFrequencyHz <= 0.0 ||
      virtualInertia <= 0.0 || dampingCoefficient < 0.0 ||
      voltageDroopGain < 0.0 || reactiveIntegralGain < 0.0 || kpVoltage < 0.0 ||
      kiVoltage <= 0.0 || kpCurrent < 0.0 || kiCurrent <= 0.0 ||
      activeDampingGain < 0.0 || powerFilterCutoff <= 0.0 ||
      delayBandwidth <= 0.0)
    throw std::invalid_argument("Invalid three-phase DP SSN GFM parameters.");
  mLf = lf;
  mCf = cf;
  mRf = rf;
  mRc = rc;
  mVoltageNominal = nominalVoltagePeakPhase;
  mOmegaNominal = 2.0 * PI * nominalFrequencyHz;
  mPReference = activePowerReference;
  mQReference = reactivePowerReference;
  **mActivePowerReferenceW = mPReference;
  **mReactivePowerReferenceVar = mQReference;
  mVirtualInertia = virtualInertia;
  mDamping = dampingCoefficient;
  mVoltageDroop = voltageDroopGain;
  mReactiveIntegralGain = reactiveIntegralGain;
  mKpVoltage = kpVoltage;
  mKiVoltage = kiVoltage;
  mKpCurrent = kpCurrent;
  mKiCurrent = kiCurrent;
  mActiveDamping = activeDampingGain;
  mPowerFilterCutoff = powerFilterCutoff;
  mDelayBandwidth = delayBandwidth;
  mConfigured = true;
}

void DP::Ph3::SSN::GridFormingInverter::setVirtualImpedance(Real resistance,
                                                            Real reactance) {
  if (!finiteParameter(resistance) || !finiteParameter(reactance) ||
      resistance < 0.0)
    throw std::invalid_argument("Invalid DP SSN GFM virtual impedance.");
  mVirtualResistance = resistance;
  mVirtualReactance = reactance;
}

void DP::Ph3::SSN::GridFormingInverter::setGridCurrentFeedforward(Real scale) {
  if (!finiteParameter(scale))
    throw std::invalid_argument("Invalid DP SSN GFM feedforward scale.");
  mGridCurrentFeedforward = scale;
}

void DP::Ph3::SSN::GridFormingInverter::setReactivePowerDroop(Real gain,
                                                              Real cutoff) {
  if (!finiteParameter(gain) || !finiteParameter(cutoff) || cutoff < 0.0)
    throw std::invalid_argument("Invalid DP SSN GFM reactive-power droop.");
  mReactivePowerDroop = gain;
  mReactiveDroopCutoff = cutoff;
  mDroopConfigured = true;
}

void DP::Ph3::SSN::GridFormingInverter::setActivePowerReference(
    Real reference) {
  if (!finiteParameter(reference))
    throw std::invalid_argument("Invalid DP SSN GFM active-power reference.");
  mPReference = reference;
  **mActivePowerReferenceW = reference;
}

void DP::Ph3::SSN::GridFormingInverter::setReactivePowerReference(
    Real reference) {
  if (!finiteParameter(reference))
    throw std::invalid_argument("Invalid DP SSN GFM reactive-power reference.");
  mQReference = reference;
  **mReactivePowerReferenceVar = reference;
}

MatrixComp
DP::Ph3::SSN::GridFormingInverter::unpackPhaseInput(const Matrix &u) const {
  if (u.rows() != 6 || u.cols() != 1)
    throw std::invalid_argument("DP SSN GFM input vector has invalid size.");
  return unpackComplex(u);
}

Matrix DP::Ph3::SSN::GridFormingInverter::packPhaseOutput(const MatrixComp &y) {
  return packComplex(y);
}

void DP::Ph3::SSN::GridFormingInverter::evaluate(const Matrix &x,
                                                 const Matrix &u, Matrix &f,
                                                 Matrix &y) const {
  if (x.rows() != StateCount || x.cols() != 1 || u.rows() != 6 || u.cols() != 1)
    throw std::invalid_argument("DP SSN GFM state or input size is invalid.");
  f.setZero(StateCount, 1);
  const MatrixComp phaseVoltage = unpackPhaseInput(u);
  const Complex terminalVoltage = positiveSequence(phaseVoltage);
  const Complex capacitorVoltage(x(CapacitorVoltage, 0),
                                 x(CapacitorVoltage + 1, 0));
  const Complex filterCurrent(x(FilterCurrent, 0), x(FilterCurrent + 1, 0));
  const Real delta = x(Delta, 0);
  const Complex dqRotation = std::polar(1.0, -delta);
  const Complex vcDqPhasor = capacitorVoltage * dqRotation;
  const Complex gridCurrent = (capacitorVoltage - terminalVoltage) / mRc;
  const Complex gridCurrentDq = gridCurrent * dqRotation;
  const Complex filterCurrentDq = filterCurrent * dqRotation;
  const Real vcD = vcDqPhasor.real();
  const Real vcQ = vcDqPhasor.imag();
  const Complex terminalVoltageDq = terminalVoltage * dqRotation;
  const Real terminalD = terminalVoltageDq.real();
  const Real terminalQ = terminalVoltageDq.imag();
  const Real igD = gridCurrentDq.real();
  const Real igQ = gridCurrentDq.imag();
  const Real ifD = filterCurrentDq.real();
  const Real ifQ = filterCurrentDq.imag();
  // The GFM setpoints describe power delivered at its network terminals.
  // Use terminal voltage here, matching the power exposed by updateLogAttributes,
  // rather than the internal capacitor voltage.
  const Real p = kThreeHalves * (terminalD * igD + terminalQ * igQ);
  const Real q = kThreeHalves * (terminalQ * igD - terminalD * igQ);
  const Real omega = x(Omega, 0);
  const Real voltageMagnitude = x(VoltageMagnitude, 0);
  const Real voltageErrorD =
      voltageMagnitude - (mVirtualResistance * ifD - mVirtualReactance * ifQ) -
      vcD;
  const Real voltageErrorQ =
      -(mVirtualResistance * ifQ + mVirtualReactance * ifD) - vcQ;
  const Real iCapD = ifD - igD;
  const Real iCapQ = ifQ - igQ;
  const Real iReferenceD = mGridCurrentFeedforward * igD - omega * mCf * vcQ +
                           mKpVoltage * voltageErrorD +
                           mKiVoltage * x(VoltageIntegratorD, 0);
  const Real iReferenceQ = mGridCurrentFeedforward * igQ + omega * mCf * vcD +
                           mKpVoltage * voltageErrorQ +
                           mKiVoltage * x(VoltageIntegratorQ, 0);
  const Real iErrorD = iReferenceD - ifD;
  const Real iErrorQ = iReferenceQ - ifQ;
  const Real converterVoltageD =
      vcD - omega * mLf * ifQ + mKpCurrent * iErrorD +
      mKiCurrent * x(CurrentIntegratorD, 0) - mActiveDamping * iCapD;
  const Real converterVoltageQ =
      vcQ + omega * mLf * ifD + mKpCurrent * iErrorQ +
      mKiCurrent * x(CurrentIntegratorQ, 0) - mActiveDamping * iCapQ;
  const Complex j(0.0, 1.0);

  f(PFiltered, 0) = mPowerFilterCutoff * (p - x(PFiltered, 0));
  f(QFiltered, 0) = mPowerFilterCutoff * (q - x(QFiltered, 0));
  const Real safeOmega =
      std::abs(omega) >= 1.0 ? omega : (omega >= 0 ? 1.0 : -1.0);
  f(Omega, 0) = ((mPReference - x(PFiltered, 0)) / safeOmega -
                 mDamping * (omega - mOmegaNominal)) /
                mVirtualInertia;
  f(Delta, 0) = omega - mOmegaNominal;
  if (mReactiveDroopCutoff > 0.0 && mDroopConfigured) {
    f(VoltageMagnitude, 0) =
        mReactiveDroopCutoff *
        (mVoltageSetpoint +
         mReactivePowerDroop * (mQReference - x(QFiltered, 0)) -
         voltageMagnitude);
  } else {
    f(VoltageMagnitude, 0) =
        mReactiveIntegralGain * (mQReference - x(QFiltered, 0)) +
        mVoltageDroop * (mVoltageNominal - std::abs(vcDqPhasor));
  }
  f(VoltageIntegratorD, 0) = voltageErrorD;
  f(VoltageIntegratorQ, 0) = voltageErrorQ;
  f(CurrentIntegratorD, 0) = iErrorD;
  f(CurrentIntegratorQ, 0) = iErrorQ;
  const Complex converterVoltage =
      Complex(x(DelayVoltageD, 0), x(DelayVoltageQ, 0)) *
      std::polar(1.0, delta);
  f(DelayVoltageD, 0) =
      mDelayBandwidth * (converterVoltageD - x(DelayVoltageD, 0));
  f(DelayVoltageQ, 0) =
      mDelayBandwidth * (converterVoltageQ - x(DelayVoltageQ, 0));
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
  MatrixComp outputPhases(3, 1);
  outputPhases(0, 0) = (terminalVoltage - capacitorVoltage) / mRc;
  outputPhases(1, 0) = outputPhases(0, 0) * std::conj(kAlpha);
  outputPhases(2, 0) = outputPhases(0, 0) * kAlpha;
  y = packPhaseOutput(outputPhases);
}

void DP::Ph3::SSN::GridFormingInverter::linearize(const Matrix &x,
                                                  const Matrix &u, Matrix &a,
                                                  Matrix &b, Matrix &c,
                                                  Matrix &d) const {
  a.resize(StateCount, StateCount);
  b.resize(StateCount, 6);
  c.resize(6, StateCount);
  d.resize(6, 6);
  Matrix xPerturbed = x, uPerturbed = u;
  Matrix fPlus(StateCount, 1), fMinus(StateCount, 1);
  Matrix yPlus(6, 1), yMinus(6, 1);
  for (Int column = 0; column < StateCount; ++column) {
    const Real h = 1e-7 * std::max(1.0, std::abs(x(column, 0)));
    xPerturbed(column, 0) = x(column, 0) + h;
    evaluate(xPerturbed, u, fPlus, yPlus);
    xPerturbed(column, 0) = x(column, 0) - h;
    evaluate(xPerturbed, u, fMinus, yMinus);
    a.col(column) = (fPlus - fMinus) / (2.0 * h);
    c.col(column) = (yPlus - yMinus) / (2.0 * h);
    xPerturbed(column, 0) = x(column, 0);
  }
  for (Int column = 0; column < 6; ++column) {
    const Real h = 1e-7 * std::max(1.0, std::abs(u(column, 0)));
    uPerturbed(column, 0) = u(column, 0) + h;
    evaluate(x, uPerturbed, fPlus, yPlus);
    uPerturbed(column, 0) = u(column, 0) - h;
    evaluate(x, uPerturbed, fMinus, yMinus);
    b.col(column) = (fPlus - fMinus) / (2.0 * h);
    d.col(column) = (yPlus - yMinus) / (2.0 * h);
    uPerturbed(column, 0) = u(column, 0);
  }
}

Bool DP::Ph3::SSN::GridFormingInverter::updateComponentParameters() {
  if (!mConfigured)
    throw std::logic_error("Configure the DP SSN GFM before simulation.");
  const Matrix input = packComplex(**inputAttribute());
  Matrix f(StateCount, 1), y(6, 1);
  linearize(**mX, input, mA, mB, mC, mD);
  evaluate(**mX, input, f, y);
  mE = f - mA * (**mX) - mB * input;
  mF = y - mC * (**mX) - mD * input;
  return true;
}

void DP::Ph3::SSN::GridFormingInverter::updateLogAttributes(
    const Matrix &u) const {
  Matrix derivative(StateCount, 1), output(6, 1);
  evaluate(**mX, u, derivative, output);
  const MatrixComp voltage = unpackComplex(u);
  const MatrixComp current = unpackComplex(output);
  const Complex v = positiveSequence(voltage);
  const Complex i = -positiveSequence(current);
  const Complex s = kThreeHalves * v * std::conj(i);
  **mActivePower = s.real();
  **mReactivePower = s.imag();
  **mGridFrequency = (**mX)(Omega, 0) / (2.0 * PI);
  **mActivePowerFiltered = (**mX)(PFiltered, 0);
  **mReactivePowerFiltered = (**mX)(QFiltered, 0);
  **mAngleDeviation = (**mX)(Delta, 0);
  **mVoltageMagnitude = (**mX)(VoltageMagnitude, 0);
  for (Int state = 0; state < RealStateCount; ++state)
    **mControllerStateAttributes[static_cast<std::size_t>(state)] =
        (**mX)(state, 0);

  const Real delta = (**mX)(Delta, 0);
  const Complex dqRotation = std::polar(1.0, -delta);
  const Complex capacitorVoltage((**mX)(CapacitorVoltage, 0),
                                 (**mX)(CapacitorVoltage + 1, 0));
  const Complex filterCurrent((**mX)(FilterCurrent, 0),
                              (**mX)(FilterCurrent + 1, 0));
  const Complex terminalVoltage = positiveSequence(voltage);
  const Complex gridCurrent = (capacitorVoltage - terminalVoltage) / mRc;
  const Complex capacitorVoltageDq = capacitorVoltage * dqRotation;
  const Complex gridCurrentDq = gridCurrent * dqRotation;
  const Complex filterCurrentDq = filterCurrent * dqRotation;
  for (const auto &[index, value] :
       {std::pair<Int, Real>{0, capacitorVoltageDq.real()},
        {1, capacitorVoltageDq.imag()},
        {2, gridCurrentDq.real()},
        {3, gridCurrentDq.imag()},
        {4, filterCurrentDq.real()},
        {5, filterCurrentDq.imag()}})
    **mControllerStateAttributes[static_cast<std::size_t>(RealStateCount +
                                                          index)] = value;
}

void DP::Ph3::SSN::GridFormingInverter::initializeFromNodesAndTerminals(
    Real frequency) {
  if (!mConfigured || frequency <= 0.0)
    throw std::logic_error("Configure the DP SSN GFM before initialization.");
  const MatrixComp phaseInput = buildInitialInputFromNodes(frequency);
  const Complex terminalVoltage = positiveSequence(phaseInput);
  if (std::abs(terminalVoltage) < mInitializationTolerance)
    throw std::runtime_error("DP SSN GFM cannot initialize at zero voltage.");
  const Complex power(mPReference, mQReference);
  // The P/Q controller measures power at the network terminals, so derive the
  // initial current from terminal voltage. The capacitor voltage then follows
  // from the coupling resistor instead of shifting the initialized power.
  const Complex gridCurrent =
      std::conj(power / (kThreeHalves * terminalVoltage));
  const Complex capacitorVoltage = terminalVoltage + mRc * gridCurrent;
  const Complex filterCurrent =
      gridCurrent + Complex(0.0, mOmegaNominal * mCf) * capacitorVoltage;
  const Complex converterVoltage =
      capacitorVoltage + Complex(mRf, mOmegaNominal * mLf) * filterCurrent;
  const Complex emf =
      capacitorVoltage +
      Complex(mVirtualResistance, mVirtualReactance) * filterCurrent;
  const Real delta = std::arg(emf);
  const Complex toDq = std::polar(1.0, -delta);
  const Complex vcDq = capacitorVoltage * toDq;
  const Complex ifDq = filterCurrent * toDq;
  const Complex igDq = gridCurrent * toDq;
  const Real vcD = vcDq.real(), vcQ = vcDq.imag();
  const Real ifD = ifDq.real(), ifQ = ifDq.imag();
  const Real igD = igDq.real(), igQ = igDq.imag();
  const Complex terminalVoltageDq = terminalVoltage * toDq;
  const Real terminalD = terminalVoltageDq.real();
  const Real terminalQ = terminalVoltageDq.imag();
  const Real p = kThreeHalves * (terminalD * igD + terminalQ * igQ);
  const Real q = kThreeHalves * (terminalQ * igD - terminalD * igQ);
  const Real iCapD = ifD - igD, iCapQ = ifQ - igQ;
  const Real eMagnitude = std::abs(emf);
  // Center the proportional Q/V droop on the PF operating point, matching the
  // EMT SSN GFM initializer. Leaving this at its constructor default drives
  // the DP voltage magnitude toward zero as soon as the first step is solved.
  mVoltageSetpoint = eMagnitude;
  const Real vErrorD =
      eMagnitude - (mVirtualResistance * ifD - mVirtualReactance * ifQ) - vcD;
  const Real vErrorQ =
      -(mVirtualResistance * ifQ + mVirtualReactance * ifD) - vcQ;
  const Real voltageLoopD = mGridCurrentFeedforward * igD -
                            mOmegaNominal * mCf * vcQ + mKpVoltage * vErrorD;
  const Real voltageLoopQ = mGridCurrentFeedforward * igQ +
                            mOmegaNominal * mCf * vcD + mKpVoltage * vErrorQ;
  const Real converterDqD = (converterVoltage * toDq).real();
  const Real converterDqQ = (converterVoltage * toDq).imag();
  Matrix x = Matrix::Zero(StateCount, 1);
  x(PFiltered, 0) = p;
  x(QFiltered, 0) = q;
  x(Omega, 0) = mOmegaNominal;
  x(Delta, 0) = delta;
  x(VoltageMagnitude, 0) = eMagnitude;
  x(VoltageIntegratorD, 0) = (ifD - voltageLoopD) / mKiVoltage;
  x(VoltageIntegratorQ, 0) = (ifQ - voltageLoopQ) / mKiVoltage;
  x(CurrentIntegratorD, 0) = (converterDqD - vcD + mOmegaNominal * mLf * ifQ +
                              mActiveDamping * iCapD) /
                             mKiCurrent;
  x(CurrentIntegratorQ, 0) = (converterDqQ - vcQ - mOmegaNominal * mLf * ifD +
                              mActiveDamping * iCapQ) /
                             mKiCurrent;
  x(DelayVoltageD, 0) = converterDqD;
  x(DelayVoltageQ, 0) = converterDqQ;
  MatrixComp dynamicStates(2, 1);
  dynamicStates(0, 0) = capacitorVoltage;
  dynamicStates(1, 0) = filterCurrent;
  x.block(RealStateCount, 0, 4, 1) = packComplex(dynamicStates);
  **mX = x;
  **mIntfVoltage = phaseInput;
  Matrix derivative(StateCount, 1), output(6, 1);
  evaluate(**mX, packComplex(phaseInput), derivative, output);
  **mIntfCurrent = unpackComplex(output);
  updateLogAttributes(packComplex(phaseInput));
}

Matrix DP::Ph3::SSN::GridFormingInverter::getState() const { return **mX; }
