// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0

#include <dpsim-models/DP/DP_Ph3_SSN_Capacitor.h>
#include <dpsim-models/MathUtils.h>

#include <stdexcept>

using namespace CPS;

DP::Ph3::SSN::Capacitor::Capacitor(String uid, String name,
                                   Logger::Level logLevel)
    : TwoTerminalITypeSSNComp(uid, name, logLevel),
      Base::Ph3::Capacitor(mAttributes) {
  mPhaseType = PhaseType::ABC;
}

SimPowerComp<Complex>::Ptr DP::Ph3::SSN::Capacitor::clone(String copySuffix) {
  auto copy = SharedFactory<Capacitor>::make(copySuffix, mLogLevel);
  copy->setParameters(**mCapacitance);
  return copy;
}

void DP::Ph3::SSN::Capacitor::setParameters(const Matrix &capacitance) {
  if (capacitance.rows() != 3 || capacitance.cols() != 3)
    throw std::invalid_argument("Capacitance matrix must have size 3 x 3.");
  Base::Ph3::Capacitor::setParameters(capacitance);

  const Matrix identity = Matrix::Identity(3, 3);
  SSNComp::setParameters(Matrix::Zero(3, 3), capacitance.inverse(), identity,
                         Matrix::Zero(3, 3));
}

MatrixComp DP::Ph3::SSN::Capacitor::buildInitialInputFromNodes(Real frequency) {
  const Real omega = 2.0 * PI * frequency;
  MatrixComp voltage = MatrixComp::Zero(3, 1);
  // The I-type port voltage is terminal 1 minus terminal 0, matching the
  // EMT capacitor's interface convention. Initialize with the full C matrix
  // so asymmetric phase coupling starts at its actual steady-state current
  // instead of the balanced bus-power estimate used by generic I-type ports.
  voltage(0, 0) = RMS3PH_TO_PEAK1PH *
                  (initialSingleVoltage(1) - initialSingleVoltage(0));
  voltage(1, 0) = voltage(0, 0) * SHIFT_TO_PHASE_B;
  voltage(2, 0) = voltage(0, 0) * SHIFT_TO_PHASE_C;

  const MatrixComp admittance =
      Complex(0.0, omega) * (**mCapacitance).cast<Complex>();
  return admittance * voltage;
}
