// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0

#include <dpsim-models/DP/DP_Ph3_SSN_MMC.h>

#include <algorithm>
#include <cmath>
#include <stdexcept>

using namespace CPS;

DP::Ph3::SSN::MMC::MMC(String uid, String name, Logger::Level logLevel)
    : MixedPhaseVTypeVariableSSNComp(
          uid, name, {PhaseType::ABC, PhaseType::DC, PhaseType::DC}, StateCount,
          0, logLevel),
      mActivePower(mAttributes->create<Real>("active_power")),
      mReactivePower(mAttributes->create<Real>("reactive_power")),
      mDcVoltage(mAttributes->create<Real>("dc_voltage")),
      mDcCurrent(mAttributes->create<Real>("dc_current")) {
  mPhaseType = PhaseType::ABC;
  setParameters(0.0, 0.0, mActivePowerTimeConstant, mReactivePowerTimeConstant);
  **mActivePower = **mReactivePower = **mDcVoltage = **mDcCurrent = 0.0;
}

void DP::Ph3::SSN::MMC::setParameters(Real activePowerReference,
                                      Real reactivePowerReference,
                                      Real activePowerTimeConstant,
                                      Real reactivePowerTimeConstant,
                                      Real converterLossPower) {
  if (!std::isfinite(activePowerReference) ||
      !std::isfinite(reactivePowerReference) ||
      !std::isfinite(activePowerTimeConstant) ||
      !std::isfinite(reactivePowerTimeConstant) ||
      !std::isfinite(converterLossPower) || activePowerTimeConstant <= 0.0 ||
      reactivePowerTimeConstant <= 0.0 || converterLossPower < 0.0)
    throw std::invalid_argument("DP SSN MMC parameters are invalid.");

  mActivePowerReference = activePowerReference;
  mReactivePowerReference = reactivePowerReference;
  mActivePowerTimeConstant = activePowerTimeConstant;
  mReactivePowerTimeConstant = reactivePowerTimeConstant;
  mConverterLossPower = converterLossPower;
  mDcVoltageControlEnabled = false;
  mDcVoltageReference = 0.0;
  mDcVoltageProportionalGain = 0.0;
  mDcVoltageIntegralGain = 0.0;

  MixedPhaseVTypeVariableSSNComp::setParameters(
      Matrix::Zero(StateCount, StateCount),
      Matrix::Zero(StateCount, PackedInputCount),
      Matrix::Zero(PackedInputCount, StateCount),
      Matrix::Zero(PackedInputCount, PackedInputCount),
      Matrix::Zero(StateCount, 1), Matrix::Zero(PackedInputCount, 1));
  **mX = Matrix::Zero(StateCount, 1);
  mConfigured = true;
}

void DP::Ph3::SSN::MMC::setActivePowerControl(Real activePowerReference) {
  if (!std::isfinite(activePowerReference))
    throw std::invalid_argument("MMC active-power reference must be finite.");
  mActivePowerReference = activePowerReference;
  mDcVoltageControlEnabled = false;
}

void DP::Ph3::SSN::MMC::setDcVoltageControl(Real dcVoltageReference,
                                            Real activePowerBias,
                                            Real proportionalGain,
                                            Real integralGain) {
  if (!std::isfinite(dcVoltageReference) || dcVoltageReference <= 1.0 ||
      !std::isfinite(activePowerBias) || !std::isfinite(proportionalGain) ||
      proportionalGain < 0.0 || !std::isfinite(integralGain) ||
      integralGain < 0.0)
    throw std::invalid_argument(
        "MMC DC-voltage control parameters are invalid.");
  mDcVoltageReference = dcVoltageReference;
  mActivePowerReference = activePowerBias;
  mDcVoltageProportionalGain = proportionalGain;
  mDcVoltageIntegralGain = integralGain;
  mDcVoltageControlEnabled = true;
}

void DP::Ph3::SSN::MMC::setActivePowerReference(Real reference) {
  if (!std::isfinite(reference))
    throw std::invalid_argument("MMC active-power reference must be finite.");
  mActivePowerReference = reference;
}

void DP::Ph3::SSN::MMC::setReactivePowerReference(Real reference) {
  if (!std::isfinite(reference))
    throw std::invalid_argument("MMC reactive-power reference must be finite.");
  mReactivePowerReference = reference;
}

void DP::Ph3::SSN::MMC::setInitialOperatingPoint(Real activePower,
                                                 Real reactivePower) {
  if (!std::isfinite(activePower) || !std::isfinite(reactivePower))
    throw std::invalid_argument("MMC initial power must be finite.");
  **mX = Matrix::Zero(StateCount, 1);
  (**mX)(ActivePowerState, 0) = activePower;
  (**mX)(ReactivePowerState, 0) = reactivePower;
  if (mDcVoltageControlEnabled && mDcVoltageIntegralGain > 0.0)
    (**mX)(DcVoltageIntegratorState, 0) =
        (mActivePowerReference - activePower) / mDcVoltageIntegralGain;
}

Real DP::Ph3::SSN::MMC::dcVoltage(const Matrix &input) const {
  if (input.rows() != PackedInputCount || input.cols() != 1)
    throw std::invalid_argument("DP SSN MMC input vector has invalid size.");
  return input(6, 0) - input(8, 0);
}

void DP::Ph3::SSN::MMC::evaluate(const Matrix &state, const Matrix &input,
                                 Matrix &derivative, Matrix &output) const {
  if (state.rows() != StateCount || state.cols() != 1 ||
      input.rows() != PackedInputCount || input.cols() != 1)
    throw std::invalid_argument(
        "DP SSN MMC evaluation dimensions are invalid.");
  derivative = Matrix::Zero(StateCount, 1);
  output = Matrix::Zero(PackedInputCount, 1);

  const Real dcVoltageValue = dcVoltage(input);
  if (!(dcVoltageValue > 1.0))
    throw std::runtime_error(
        "DP SSN MMC requires positive pole-to-pole DC voltage; received " +
        std::to_string(input(6, 0)) + " V at the positive pole and " +
        std::to_string(input(8, 0)) + " V at the negative pole.");

  const Real activePower = state(ActivePowerState, 0);
  const Real reactivePower = state(ReactivePowerState, 0);
  Real activeCommand = mActivePowerReference;
  if (mDcVoltageControlEnabled) {
    const Real voltageError = dcVoltageValue - mDcVoltageReference;
    // Positive active power in this model consumes DC power. If Udc is below
    // its reference, the controller must therefore reduce active power (a
    // negative error reduces the command); the previous negative feedback
    // sign drove the DC voltage away from its setpoint.
    activeCommand +=
        mDcVoltageProportionalGain * voltageError +
        mDcVoltageIntegralGain * state(DcVoltageIntegratorState, 0);
    derivative(DcVoltageIntegratorState, 0) = voltageError;
  }
  derivative(ActivePowerState, 0) =
      (activeCommand - activePower) / mActivePowerTimeConstant;
  derivative(ReactivePowerState, 0) =
      (mReactivePowerReference - reactivePower) / mReactivePowerTimeConstant;

  const Complex apparentPower(activePower, reactivePower);
  for (Int phase = 0; phase < 3; ++phase) {
    const Complex voltage(input(2 * phase, 0), input(2 * phase + 1, 0));
    if (std::abs(voltage) < 1e-6)
      throw std::runtime_error("DP SSN MMC AC terminal voltage is near zero.");
    // DP Ph3 SSN values are peak phase envelopes; S = 3/2 * V * conj(I).
    const Complex currentIntoConverter =
        -std::conj(apparentPower / (1.5 * voltage));
    output(2 * phase, 0) = currentIntoConverter.real();
    output(2 * phase + 1, 0) = currentIntoConverter.imag();
  }

  const Real dcCurrent = (activePower + mConverterLossPower) / dcVoltageValue;
  output(6, 0) = dcCurrent;
  output(8, 0) = -dcCurrent;
}

void DP::Ph3::SSN::MMC::initializeFromNodesAndTerminals(Real frequency) {
  if (!mConfigured)
    throw std::logic_error("Configure the DP SSN MMC before initialization.");
  if (!std::isfinite(frequency) || frequency <= 0.0)
    throw std::invalid_argument("DP SSN MMC requires positive frequency.");
  validatePortLayout();
  **mIntfVoltage = buildInitialInputFromNodes(frequency);
  setInitialOperatingPoint(mActivePowerReference, mReactivePowerReference);
  const Matrix input = packPorts(**mIntfVoltage);
  Matrix derivative, output;
  evaluate(**mX, input, derivative, output);
  **mIntfCurrent = unpackPorts(output);
  updateComponentParameters();
  mParameterChanged = false;
}

Bool DP::Ph3::SSN::MMC::updateComponentParameters() {
  if (!mConfigured)
    return false;
  const Matrix state = **mX;
  const Matrix input = packPorts(**mIntfVoltage);
  Matrix derivative, output;
  evaluate(state, input, derivative, output);

  mA = Matrix::Zero(StateCount, StateCount);
  mB = Matrix::Zero(StateCount, PackedInputCount);
  mC = Matrix::Zero(PackedInputCount, StateCount);
  mD = Matrix::Zero(PackedInputCount, PackedInputCount);
  mE = Matrix::Zero(StateCount, 1);
  mF = Matrix::Zero(PackedInputCount, 1);

  const auto perturbation = [](Real value) {
    return 1e-6 * std::max<Real>(1.0, std::abs(value));
  };
  for (Int column = 0; column < StateCount; ++column) {
    const Real delta = perturbation(state(column, 0));
    Matrix plusState = state, minusState = state;
    plusState(column, 0) += delta;
    minusState(column, 0) -= delta;
    Matrix fPlus, yPlus, fMinus, yMinus;
    evaluate(plusState, input, fPlus, yPlus);
    evaluate(minusState, input, fMinus, yMinus);
    mA.col(column) = (fPlus - fMinus) / (2.0 * delta);
    mC.col(column) = (yPlus - yMinus) / (2.0 * delta);
  }
  for (Int column = 0; column < PackedInputCount; ++column) {
    const Real delta = perturbation(input(column, 0));
    Matrix plusInput = input, minusInput = input;
    plusInput(column, 0) += delta;
    minusInput(column, 0) -= delta;
    Matrix fPlus, yPlus, fMinus, yMinus;
    evaluate(state, plusInput, fPlus, yPlus);
    evaluate(state, minusInput, fMinus, yMinus);
    mB.col(column) = (fPlus - fMinus) / (2.0 * delta);
    mD.col(column) = (yPlus - yMinus) / (2.0 * delta);
  }
  mE = derivative - mA * state - mB * input;
  mF = output - mC * state - mD * input;
  return true;
}

void DP::Ph3::SSN::MMC::updateLogAttributes(const Matrix &packedInput) const {
  Matrix derivative, output;
  evaluate(**mX, packedInput, derivative, output);
  const MatrixComp voltages = unpackPorts(packedInput);
  const MatrixComp currents = unpackPorts(output);
  const Complex positiveSequence =
      (voltages(0, 0) + std::polar(1.0, 2.0 * PI / 3.0) * voltages(1, 0) +
       std::polar(1.0, -2.0 * PI / 3.0) * voltages(2, 0)) /
      3.0;
  const Complex injectedCurrent =
      -(currents(0, 0) + std::polar(1.0, 2.0 * PI / 3.0) * currents(1, 0) +
        std::polar(1.0, -2.0 * PI / 3.0) * currents(2, 0)) /
      3.0;
  const Complex power = 1.5 * positiveSequence * std::conj(injectedCurrent);
  **mActivePower = power.real();
  **mReactivePower = power.imag();
  **mDcVoltage = dcVoltage(packedInput);
  **mDcCurrent = output(6, 0);
}
