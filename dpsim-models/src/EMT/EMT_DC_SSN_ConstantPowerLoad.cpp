// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0

#include <dpsim-models/EMT/EMT_DC_SSN_ConstantPowerLoad.h>

#include <algorithm>
#include <cmath>
#include <stdexcept>

using namespace CPS;

EMT::DC::SSN::ConstantPowerLoad::ConstantPowerLoad(String uid, String name,
                                                   Logger::Level logLevel)
    : TwoTerminalVTypeVariableSSNComp(uid, name, logLevel),
      mMeasuredPower(mAttributes->create<Real>("p")),
      mMeasuredReactivePower(mAttributes->create<Real>("q")),
      mActivePower(mAttributes->create<Real>("P_ref")),
      mReactivePowerReference(mAttributes->create<Real>("Q_ref")),
      mNominalVoltage(mAttributes->create<Real>("V_nom")) {
  **mMeasuredPower = 0.0;
  **mMeasuredReactivePower = 0.0;
  **mActivePower = 0.0;
  **mReactivePowerReference = 0.0;
  **mNominalVoltage = 0.0;
  **mX = Matrix::Zero(0, 1);
}

SimPowerComp<Real>::Ptr EMT::DC::SSN::ConstantPowerLoad::clone(String name) {
  auto copy = SharedFactory<ConstantPowerLoad>::make(name, mLogLevel);
  if (mConfigured)
    copy->setParameters(**mActivePower, **mNominalVoltage);
  return copy;
}

void EMT::DC::SSN::ConstantPowerLoad::setParameters(Real activePowerW,
                                                    Real nominalVoltageV) {
  if (!Math::isFinite(activePowerW) || activePowerW < 0.0)
    throw std::invalid_argument(
        "DC constant-power load must have finite nonnegative active power.");
  if (!Math::isFinite(nominalVoltageV) || nominalVoltageV <= 0.0)
    throw std::invalid_argument(
        "DC constant-power load needs a positive nominal voltage.");

  **mActivePower = activePowerW;
  **mNominalVoltage = nominalVoltageV;
  mMinimumLinearizationVoltage = std::max(1e-3, nominalVoltageV * 0.5);
  mConfigured = true;
  linearizeAt(nominalVoltageV);
}

void EMT::DC::SSN::ConstantPowerLoad::linearizeAt(Real voltage) {
  const Real power = **mActivePower;
  const Real safeVoltage =
      std::copysign(std::max(std::abs(voltage), mMinimumLinearizationVoltage),
                    voltage == 0.0 ? 1.0 : voltage);
  const Real conductance = -power / (safeVoltage * safeVoltage);
  const Real currentOffset = 2.0 * power / safeVoltage;
  if (!Math::isFinite(conductance) || !Math::isFinite(currentOffset))
    throw std::runtime_error(
        "DC constant-power load linearization produced a non-finite value.");

  Matrix a(0, 0), b(0, 1), c(1, 0), d(1, 1), e(0, 1), f(1, 1);
  d(0, 0) = conductance;
  f(0, 0) = currentOffset;
  VTypeVariableSSNComp::setParameters(a, b, c, d, e, f);
  const Real terminalVoltage = (**mIntfVoltage)(0, 0);
  **mMeasuredPower =
      terminalVoltage * (conductance * terminalVoltage + currentOffset);
}

Bool EMT::DC::SSN::ConstantPowerLoad::updateComponentParameters() {
  if (!mConfigured)
    return false;
  const Real voltage = (**mIntfVoltage)(0, 0);
  if (!Math::isFinite(voltage))
    throw std::runtime_error(
        "DC constant-power load received a non-finite terminal voltage.");
  linearizeAt(voltage);
  return true;
}
