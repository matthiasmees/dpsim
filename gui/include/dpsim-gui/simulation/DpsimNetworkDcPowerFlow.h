// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "DpsimNetworkCaseSpec.h"

namespace GuiNetworkDcPowerFlow {

using GuiNetworkCase::Real;

struct Result {
  bool converged = false;
  int iterations = 0;
  Real maxKclResidualA = 0.0;
  std::vector<Real> busVoltagesV;
  std::vector<Real> converterPowersW;
  QString error;
};

/// Solve the steady DC network using imported resistive branches, constant-P
/// converter setpoints, and DC-voltage-regulating converter terminals.
Result solve(const GuiNetworkCase::CaseSpec &spec);

} // namespace GuiNetworkDcPowerFlow
