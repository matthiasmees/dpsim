// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0

#include <dpsim-models/DP/DP_Ph3_SSN_Inductor.h>

#include <stdexcept>

using namespace CPS;

DP::Ph3::SSN::Inductor::Inductor(String uid, String name,
                                 Logger::Level logLevel)
    : TwoTerminalVTypeSSNComp(uid, name, logLevel),
      Base::Ph3::Inductor(mAttributes) {
  mPhaseType = PhaseType::ABC;
}

SimPowerComp<Complex>::Ptr DP::Ph3::SSN::Inductor::clone(String copySuffix) {
  auto copy = SharedFactory<Inductor>::make(copySuffix, mLogLevel);
  copy->setParameters(**mInductance);
  return copy;
}

void DP::Ph3::SSN::Inductor::setParameters(const Matrix &inductance) {
  if (inductance.rows() != 3 || inductance.cols() != 3)
    throw std::invalid_argument("Inductance matrix must have size 3 x 3.");
  Base::Ph3::Inductor::setParameters(inductance);

  const Matrix identity = Matrix::Identity(3, 3);
  SSNComp::setParameters(Matrix::Zero(3, 3), inductance.inverse(), identity,
                         Matrix::Zero(3, 3));
}
