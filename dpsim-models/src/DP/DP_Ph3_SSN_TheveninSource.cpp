// SPDX-License-Identifier: MPL-2.0

#include <dpsim-models/DP/DP_Ph3_SSN_TheveninSource.h>

#include <cmath>
#include <stdexcept>

using namespace CPS;

DP::Ph3::SSN::TheveninSource::TheveninSource(String uid, String name,
                                             Logger::Level logLevel)
    : MixedVTypeVariableSSNComp(uid, name, 6, 0, logLevel) {
  mPhaseType = PhaseType::ABC;
  MixedVTypeVariableSSNComp::setParameters(
      Matrix::Zero(6, 6), Matrix::Zero(6, 6), Matrix::Zero(6, 6),
      Matrix::Zero(6, 6), Matrix::Zero(6, 1), Matrix::Zero(6, 1));
}

SimPowerComp<Complex>::Ptr
DP::Ph3::SSN::TheveninSource::clone(String copySuffix) {
  auto copy = SharedFactory<TheveninSource>::make(copySuffix, mLogLevel);
  copy->setParameters(mSourceVoltage, mFrequency, mResistance);
  copy->setPowerFlowInitialCurrent(mPowerFlowInitialCurrent);
  return copy;
}

void DP::Ph3::SSN::TheveninSource::setParameters(Complex phaseAPeakEnvelope,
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

  const Real conductance = 1.0 / resistanceOhm;
  Matrix a = Matrix::Zero(6, 6);
  Matrix b = Matrix::Zero(6, 6);
  Matrix c = Matrix::Zero(6, 6);
  Matrix d = Matrix::Zero(6, 6);
  for (Int phase = 0; phase < 3; ++phase) {
    c(2 * phase, 2 * phase) = -conductance;
    c(2 * phase + 1, 2 * phase + 1) = -conductance;
    d(2 * phase, 2 * phase) = conductance;
    d(2 * phase + 1, 2 * phase + 1) = conductance;
  }
  MixedVTypeVariableSSNComp::setParameters(a, b, c, d, Matrix::Zero(6, 1),
                                           Matrix::Zero(6, 1));
}

void DP::Ph3::SSN::TheveninSource::setPowerFlowInitialCurrent(
    Complex phaseARmsCurrent) {
  if (!std::isfinite(phaseARmsCurrent.real()) ||
      !std::isfinite(phaseARmsCurrent.imag()))
    throw std::invalid_argument(
        "SSN Thevenin source initial current must be finite.");
  mPowerFlowInitialCurrent = phaseARmsCurrent;
}

void DP::Ph3::SSN::TheveninSource::initializeFromNodesAndTerminals(
    Real frequency) {
  if (!mConfigured)
    throw std::logic_error("Configure the SSN Thevenin source before use.");
  if (frequency <= 0.0)
    throw std::invalid_argument("Source frequency must be positive.");

  const MatrixComp initialBusVoltage = buildInitialInputFromNodes(frequency);
  // Preserve the PF source injection through the finite Thevenin impedance.
  // The component current is positive into the source, so E = V + R * Iinj.
  const Complex phaseAPeakCurrent = std::sqrt(2.0) * mPowerFlowInitialCurrent;
  MatrixComp sourceVoltage = initialBusVoltage;
  sourceVoltage(0, 0) += mResistance * phaseAPeakCurrent;
  sourceVoltage(1, 0) += mResistance * phaseAPeakCurrent * SHIFT_TO_PHASE_B;
  sourceVoltage(2, 0) += mResistance * phaseAPeakCurrent * SHIFT_TO_PHASE_C;
  **mX = packComplex(sourceVoltage);
  **mIntfVoltage = initialBusVoltage;
  updateComponentParameters();
  recomputeDiscreteModel();
  const Matrix input = packComplex(initialBusVoltage);
  **mIntfCurrent = unpackComplex(mC * (**mX) + mD * input + mF);
}
