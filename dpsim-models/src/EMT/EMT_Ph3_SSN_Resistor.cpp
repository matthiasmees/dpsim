// SPDX-FileCopyrightText: 2026 Institute for Automation of Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0

#include <dpsim-models/EMT/EMT_Ph3_SSN_Resistor.h>

#include <stdexcept>

using namespace CPS;

EMT::Ph3::SSN::Resistor::Resistor(String uid, String name,
                                 Logger::Level logLevel)
    : TwoTerminalVTypeSSNComp(uid, name, logLevel),
      Base::Ph3::Resistor(mAttributes) {
  mPhaseType = PhaseType::ABC;
}

SimPowerComp<Real>::Ptr
EMT::Ph3::SSN::Resistor::clone(String copySuffix) {
  auto copy = SharedFactory<Resistor>::make(copySuffix, mLogLevel);
  copy->setParameters(**mResistance);
  return copy;
}

void EMT::Ph3::SSN::Resistor::setParameters(const Matrix &resistance) {
  if (resistance.rows() != 3 || resistance.cols() != 3 ||
      !resistance.allFinite() ||
      Eigen::FullPivLU<Matrix>(resistance).rank() != 3)
    throw std::invalid_argument("Resistor resistance matrix must be finite, "
                                "invertible, and 3 x 3.");
  Base::Ph3::Resistor::setParameters(resistance);
  SSNComp::setParameters(Matrix::Zero(0, 0), Matrix::Zero(0, 3),
                         Matrix::Zero(3, 0), resistance.inverse());
}

