// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0

#include <dpsim-models/EMT/EMT_Ph3_SSN_CurrentSource.h>

#include <cmath>
#include <stdexcept>

using namespace CPS;

EMT::Ph3::SSN::CurrentSource::CurrentSource(String uid, String name,
                                            Logger::Level logLevel)
    : TwoTerminalVTypeVariableSSNComp(uid, name, logLevel) {}

SimPowerComp<Real>::Ptr EMT::Ph3::SSN::CurrentSource::clone(String copySuffix) {
  auto copy = SharedFactory<CurrentSource>::make(copySuffix, mLogLevel);
  copy->setParameters(mPhaseACurrent, mFrequency);
  return copy;
}

void EMT::Ph3::SSN::CurrentSource::setParameters(
    Complex phaseACurrentPeakEnvelope, Real frequencyHz) {
  if (!std::isfinite(phaseACurrentPeakEnvelope.real()) ||
      !std::isfinite(phaseACurrentPeakEnvelope.imag()) ||
      !std::isfinite(frequencyHz) || frequencyHz <= 0.0)
    throw std::invalid_argument(
        "SSN current source requires a finite current and positive frequency.");

  mPhaseACurrent = phaseACurrentPeakEnvelope;
  mFrequency = frequencyHz;
  mConfigured = true;
  const Real omega = 2.0 * PI * frequencyHz;
  Matrix a = Matrix::Zero(6, 6);
  Matrix b = Matrix::Zero(6, 3);
  Matrix c = Matrix::Zero(3, 6);
  Matrix d = Matrix::Zero(3, 3);
  for (Int phase = 0; phase < 3; ++phase) {
    const Int cosine = 2 * phase;
    const Int sine = cosine + 1;
    a(cosine, sine) = -omega;
    a(sine, cosine) = omega;
    c(phase, cosine) = std::abs(mPhaseACurrent);
  }
  VTypeVariableSSNComp::setParameters(a, b, c, d, Matrix::Zero(6, 1),
                                      Matrix::Zero(3, 1));
}

void EMT::Ph3::SSN::CurrentSource::initializeFromNodesAndTerminals(
    Real frequency) {
  if (!mConfigured)
    throw std::logic_error("Configure the SSN current source before use.");
  if (!std::isfinite(frequency) || frequency <= 0.0)
    throw std::invalid_argument("Source frequency must be positive.");

  const MatrixComp initialVoltage = buildInitialInputFromNodes(frequency);
  const Real phaseAngle = std::arg(mPhaseACurrent);
  Matrix state = Matrix::Zero(6, 1);
  for (Int phase = 0; phase < 3; ++phase) {
    const Real shift = phase == 0 ? 0.0 : (phase == 1 ? -2.0 : 2.0) * PI / 3.0;
    state(2 * phase, 0) = std::cos(phaseAngle + shift);
    state(2 * phase + 1, 0) = std::sin(phaseAngle + shift);
  }
  mX->get() = state;
  *mIntfVoltageValue = initialVoltage.real();
  updateComponentParameters();
  *mIntfCurrentValue = mC * state + mD * (*mIntfVoltageValue) + outputOffset();
  updateLogAttributes(*mIntfVoltageValue);
}
