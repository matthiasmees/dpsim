// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0

#include <dpsim-models/DP/DP_MixedPhaseVTypeVariableSSNComp.h>
#include <dpsim-models/MathUtils.h>

#include <cmath>
#include <iostream>
#include <stdexcept>

using namespace CPS;

namespace {
class MixedPhaseProbe final : public DP::MixedPhaseVTypeVariableSSNComp {
public:
  MixedPhaseProbe()
      : MixedPhaseVTypeVariableSSNComp(
            "mixed_phase_probe", "mixed_phase_probe",
            {PhaseType::ABC, PhaseType::DC, PhaseType::DC}, 0, 1) {
    Matrix a = -2.0 * Matrix::Identity(2, 2);
    Matrix b = Matrix::Zero(2, 10);
    Matrix c = Matrix::Zero(10, 2);
    Matrix d = Matrix::Zero(10, 10);

    // A resistive DC branch with one deliberately non-symmetric real-linear
    // cross block, so the stamp test catches accidental complex-casting.
    const Real conductance = 0.25;
    for (Int channel : {3, 4}) {
      d.block(2 * channel, 2 * channel, 2, 2) =
          conductance * Matrix::Identity(2, 2);
    }
    d.block(6, 8, 2, 2) << -conductance, 0.125, -0.25, -conductance;
    d.block(8, 6, 2, 2) = -conductance * Matrix::Identity(2, 2);
    setParameters(a, b, c, d);
  }

  using MixedPhaseVTypeVariableSSNComp::getDiscreteA;

protected:
  Bool updateComponentParameters() override { return false; }
};

void requireNear(Real actual, Real expected, Real tolerance,
                 const char *description) {
  if (std::abs(actual - expected) > tolerance)
    throw std::runtime_error(std::string(description) + ": got " +
                             std::to_string(actual) + ", expected " +
                             std::to_string(expected));
}
} // namespace

int main() {
  MixedPhaseProbe component;
  auto ac = DP::SimNode::make("ac", PhaseType::ABC);
  auto dcPositive = DP::SimNode::make("dc_positive", PhaseType::DC);
  auto dcNegative = DP::SimNode::make("dc_negative", PhaseType::DC);
  ac->setMatrixNodeIndex(0, 0);
  ac->setMatrixNodeIndex(1, 1);
  ac->setMatrixNodeIndex(2, 2);
  dcPositive->setMatrixNodeIndex(0, 3);
  dcNegative->setMatrixNodeIndex(0, 4);
  component.connect({ac, dcPositive, dcNegative});

  constexpr Real omega = 2.0 * PI * 50.0;
  constexpr Real timeStep = 50e-6;
  component.initializeFromNodesAndTerminals(50.0);
  component.mnaCompInitialize(omega, timeStep, nullptr);

  const Matrix shiftedA =
      (Matrix(2, 2) << -2.0, omega, -omega, -2.0).finished();
  const Matrix identity = Matrix::Identity(2, 2);
  const Matrix expectedAd = (identity - 0.5 * timeStep * shiftedA).inverse() *
                            (identity + 0.5 * timeStep * shiftedA);
  if (!component.getDiscreteA().isApprox(expectedAd, 1e-12))
    throw std::runtime_error(
        "Mixed-phase DP base did not apply the carrier shift to its complex "
        "state.");

  SparseMatrixRow systemMatrix(10, 10);
  component.mnaCompApplySystemMatrixStamp(systemMatrix);
  systemMatrix.makeCompressed();
  requireNear(systemMatrix.coeff(3, 4), -0.25, 1e-12,
              "DC positive-to-negative real conductance stamp");
  requireNear(systemMatrix.coeff(3, 9), 0.125, 1e-12,
              "DC real-to-imaginary cross stamp");
  requireNear(systemMatrix.coeff(8, 4), -0.25, 1e-12,
              "DC imaginary-to-real cross stamp");
  requireNear(systemMatrix.coeff(8, 9), -0.25, 1e-12,
              "DC imaginary conductance stamp");
  requireNear(systemMatrix.coeff(0, 0), 0.0, 1e-12,
              "unconnected AC phase stamp");

  std::cout << "DP mixed-phase SSN base check passed: carrier shift and full "
               "real-linear AC/DC MNA blocks.\n";
  return 0;
}
