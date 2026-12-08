// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0

#include <dpsim-models/DP/DP_Ph3_SSN_CurrentSource.h>

#include <cmath>
#include <stdexcept>

using namespace CPS;

DP::Ph3::SSN::CurrentSource::CurrentSource(String uid, String name,
                                           Logger::Level logLevel)
    : MixedVTypeVariableSSNComp(uid, name, 6, 0, logLevel) {
  mPhaseType = PhaseType::ABC;
  MixedVTypeVariableSSNComp::setParameters(
      Matrix::Zero(6, 6), Matrix::Zero(6, 6), Matrix::Zero(6, 6),
      Matrix::Zero(6, 6), Matrix::Zero(6, 1), Matrix::Zero(6, 1));
}

SimPowerComp<Complex>::Ptr
DP::Ph3::SSN::CurrentSource::clone(String copySuffix) {
  auto copy = SharedFactory<CurrentSource>::make(copySuffix, mLogLevel);
  copy->setParameters(mPhaseACurrent, mFrequency);
  return copy;
}

void DP::Ph3::SSN::CurrentSource::setParameters(
    Complex phaseACurrentPeakEnvelope, Real frequencyHz) {
  if (!std::isfinite(phaseACurrentPeakEnvelope.real()) ||
      !std::isfinite(phaseACurrentPeakEnvelope.imag()) ||
      !std::isfinite(frequencyHz) || frequencyHz <= 0.0)
    throw std::invalid_argument(
        "SSN current source requires a finite current and positive frequency.");

  mPhaseACurrent = phaseACurrentPeakEnvelope;
  mFrequency = frequencyHz;
  mConfigured = true;

  MatrixComp current = MatrixComp::Zero(3, 1);
  current(0, 0) = mPhaseACurrent;
  current(1, 0) = mPhaseACurrent *
                  Complex(std::cos(-2.0 * PI / 3.0), std::sin(-2.0 * PI / 3.0));
  current(2, 0) = mPhaseACurrent *
                  Complex(std::cos(2.0 * PI / 3.0), std::sin(2.0 * PI / 3.0));
  Matrix outputOffset = Matrix::Zero(6, 1);
  for (Int phase = 0; phase < 3; ++phase) {
    outputOffset(2 * phase, 0) = current(phase, 0).real();
    outputOffset(2 * phase + 1, 0) = current(phase, 0).imag();
  }
  MixedVTypeVariableSSNComp::setParameters(
      Matrix::Zero(6, 6), Matrix::Zero(6, 6), Matrix::Zero(6, 6),
      Matrix::Zero(6, 6), Matrix::Zero(6, 1), outputOffset);
}

void DP::Ph3::SSN::CurrentSource::initializeFromNodesAndTerminals(
    Real frequency) {
  if (!mConfigured)
    throw std::logic_error("Configure the SSN current source before use.");
  if (!std::isfinite(frequency) || frequency <= 0.0)
    throw std::invalid_argument("Source frequency must be positive.");

  const MatrixComp initialVoltage = buildInitialInputFromNodes(frequency);
  **mX = Matrix::Zero(6, 1);
  **mIntfVoltage = initialVoltage;
  recomputeDiscreteModel();
  **mIntfCurrent =
      unpackComplex(mC * (**mX) + mD * packComplex(initialVoltage) + mF);
}
