// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0

#include <dpsim-models/DP/DP_Ph3_SSN_MMC.h>

#include <cmath>
#include <iostream>
#include <stdexcept>
#include <vector>

using namespace CPS;

namespace {
void requireNear(Real actual, Real expected, Real tolerance,
                 const char *description) {
  if (std::abs(actual - expected) > tolerance)
    throw std::runtime_error(std::string(description) + ": got " +
                             std::to_string(actual) + ", expected " +
                             std::to_string(expected));
}
} // namespace

int main() {
  const Real voltageRmsPhase = 230e3 / std::sqrt(3.0);
  const Complex phaseA = std::sqrt(2.0) * voltageRmsPhase;
  const std::vector<Complex> acInitial{
      phaseA, phaseA * std::polar(1.0, -2.0 * PI / 3.0),
      phaseA * std::polar(1.0, 2.0 * PI / 3.0)};
  const std::vector<Complex> dcPositiveInitial{Complex(400e3, 0.0)};
  const std::vector<Complex> dcNegativeInitial{Complex(0.0, 0.0)};
  auto ac = DP::SimNode::make("ac", PhaseType::ABC, acInitial);
  auto dcPositive =
      DP::SimNode::make("dc_positive", PhaseType::DC, dcPositiveInitial);
  auto dcNegative =
      DP::SimNode::make("dc_negative", PhaseType::DC, dcNegativeInitial);
  auto mmc = DP::Ph3::SSN::MMC::make("mmc_check");
  mmc->setParameters(120e6, 25e6, 1e-3, 1e-3, 2e6);
  mmc->setInitialOperatingPoint(120e6, 25e6);
  mmc->connect({ac, dcPositive, dcNegative});
  mmc->initializeFromNodesAndTerminals(50.0);

  const MatrixComp voltages = **mmc->mIntfVoltage;
  const MatrixComp currents = **mmc->mIntfCurrent;
  Complex positiveVoltage =
      (voltages(0, 0) + std::polar(1.0, 2.0 * PI / 3.0) * voltages(1, 0) +
       std::polar(1.0, -2.0 * PI / 3.0) * voltages(2, 0)) /
      3.0;
  Complex injectedCurrent =
      -(currents(0, 0) + std::polar(1.0, 2.0 * PI / 3.0) * currents(1, 0) +
        std::polar(1.0, -2.0 * PI / 3.0) * currents(2, 0)) /
      3.0;
  const Complex apparentPower =
      1.5 * positiveVoltage * std::conj(injectedCurrent);
  requireNear(apparentPower.real(), 120e6, 5.0,
              "DP MMC AC active-power injection");
  requireNear(apparentPower.imag(), 25e6, 5.0,
              "DP MMC AC reactive-power injection");
  requireNear(currents(3, 0).real() *
                  (voltages(3, 0).real() - voltages(4, 0).real()),
              122e6, 5.0, "DP MMC DC power draw including losses");
  requireNear(currents(3, 0).real() + currents(4, 0).real(), 0.0, 1e-12,
              "DP MMC pole-current balance");

  std::cout << "DP SSN MMC check passed: 120 MW / 25 Mvar AC injection, "
               "122 MW DC draw, and balanced pole currents.\n";
  return 0;
}
