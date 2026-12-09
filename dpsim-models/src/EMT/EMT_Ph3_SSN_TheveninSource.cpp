// SPDX-License-Identifier: MPL-2.0

#include <dpsim-models/EMT/EMT_Ph3_SSN_TheveninSource.h>

#include <cmath>
#include <stdexcept>

using namespace CPS;

EMT::Ph3::SSN::TheveninSource::TheveninSource(String uid, String name,
                                              Logger::Level logLevel)
    : TwoTerminalVTypeVariableSSNComp(uid, name, logLevel) {}

SimPowerComp<Real>::Ptr
EMT::Ph3::SSN::TheveninSource::clone(String copySuffix) {
  auto copy = SharedFactory<TheveninSource>::make(copySuffix, mLogLevel);
  copy->setParameters(mSourceVoltage, mFrequency, mResistance);
  copy->setPowerFlowInitialCurrent(mPowerFlowInitialCurrent);
  return copy;
}

void EMT::Ph3::SSN::TheveninSource::setParameters(Complex phaseAPeakEnvelope,
                                                  Real frequencyHz,
                                                  Real resistanceOhm) {
  if (!std::isfinite(phaseAPeakEnvelope.real()) ||
      !std::isfinite(phaseAPeakEnvelope.imag()) || frequencyHz <= 0.0 ||
      resistanceOhm <= 0.0 || !std::isfinite(frequencyHz) ||
      !std::isfinite(resistanceOhm))
    throw std::invalid_argument(
        "SSN Thevenin source requires finite voltage, positive frequency, "
        "and positive resistance.");

  mSourceVoltage = phaseAPeakEnvelope;
  mFrequency = frequencyHz;
  mResistance = resistanceOhm;
  mConfigured = true;

  const Real omega = 2.0 * PI * frequencyHz;
  const Real conductance = 1.0 / resistanceOhm;
  Matrix a = Matrix::Zero(6, 6);
  Matrix b = Matrix::Zero(6, 3);
  Matrix c = Matrix::Zero(3, 6);
  Matrix d = conductance * Matrix::Identity(3, 3);
  for (Int phase = 0; phase < 3; ++phase) {
    const Int cosine = 2 * phase;
    const Int sine = cosine + 1;
    a(cosine, sine) = -omega;
    a(sine, cosine) = omega;
    c(phase, cosine) = -conductance;
  }
  VTypeVariableSSNComp::setParameters(a, b, c, d, Matrix::Zero(6, 1),
                                      Matrix::Zero(3, 1));
}

void EMT::Ph3::SSN::TheveninSource::setPowerFlowInitialCurrent(
    Complex phaseARmsCurrent) {
  if (!std::isfinite(phaseARmsCurrent.real()) ||
      !std::isfinite(phaseARmsCurrent.imag()))
    throw std::invalid_argument(
        "SSN Thevenin source initial current must be finite.");
  mPowerFlowInitialCurrent = phaseARmsCurrent;
}

void EMT::Ph3::SSN::TheveninSource::initializeFromNodesAndTerminals(
    Real frequency) {
  if (!mConfigured)
    throw std::logic_error("Configure the SSN Thevenin source before use.");
  if (frequency <= 0.0)
    throw std::invalid_argument("Source frequency must be positive.");

  const MatrixComp initialBusVoltage = buildInitialInputFromNodes(frequency);
  Matrix state = Matrix::Zero(6, 1);
  const Complex phaseAPeakCurrent = std::sqrt(2.0) * mPowerFlowInitialCurrent;
  for (Int phase = 0; phase < 3; ++phase) {
    const Complex phaseShift = phase == 0   ? Complex(1.0, 0.0)
                               : phase == 1 ? SHIFT_TO_PHASE_B
                                            : SHIFT_TO_PHASE_C;
    const Complex sourceVoltage = initialBusVoltage(phase, 0) +
                                  mResistance * phaseAPeakCurrent * phaseShift;
    state(2 * phase, 0) = sourceVoltage.real();
    state(2 * phase + 1, 0) = sourceVoltage.imag();
  }
  mSourceVoltage = initialBusVoltage(0, 0);
  mX->get() = state;
  *mIntfVoltageValue = initialBusVoltage.real();
  updateComponentParameters();
  *mIntfCurrentValue = mC * state + mD * (*mIntfVoltageValue) + outputOffset();
  updateLogAttributes(*mIntfVoltageValue);
}
