// SPDX-License-Identifier: MPL-2.0
#include <dpsim-models/DP/DP_DC_SSN_ConstantPowerLoad.h>

#include <algorithm>
#include <cmath>
#include <stdexcept>

using namespace CPS;

DP::DC::SSN::ConstantPowerLoad::ConstantPowerLoad(String uid, String name,
                                                  Logger::Level logLevel)
    : DP::Ph1::MixedVTypeVariableSSNComp(uid, name, 0, 0, logLevel),
      mMeasuredPower(mAttributes->create<Real>("p")),
      mReactivePower(mAttributes->create<Real>("Q_ref")),
      mActivePower(mAttributes->create<Real>("P_ref")),
      mNominalVoltage(mAttributes->create<Real>("V_nom")) {
  mPhaseType = PhaseType::DC;
  **mMeasuredPower = 0.0;
  **mReactivePower = 0.0;
  **mActivePower = 0.0;
  **mNominalVoltage = 0.0;
  DP::Ph1::MixedVTypeVariableSSNComp::setParameters(
      Matrix::Zero(0, 0), Matrix::Zero(0, 2), Matrix::Zero(2, 0),
      Matrix::Zero(2, 2), Matrix::Zero(0, 1), Matrix::Zero(2, 1));
}

SimPowerComp<Complex>::Ptr DP::DC::SSN::ConstantPowerLoad::clone(String name) {
  auto copy = SharedFactory<ConstantPowerLoad>::make(name, mLogLevel);
  if (mConfigured)
    copy->setParameters(**mActivePower, **mNominalVoltage);
  return copy;
}

void DP::DC::SSN::ConstantPowerLoad::setParameters(Real activePowerW,
                                                   Real nominalVoltageV) {
  if (!std::isfinite(activePowerW) || activePowerW < 0.0 ||
      !std::isfinite(nominalVoltageV) || nominalVoltageV <= 0.0)
    throw std::invalid_argument(
        "DP DC SSN constant-power load requires finite nonnegative power and "
        "positive nominal voltage.");
  **mActivePower = activePowerW;
  **mNominalVoltage = nominalVoltageV;
  mMinimumLinearizationVoltage = std::max(1e-3, nominalVoltageV * 0.5);
  mConfigured = true;
  linearizeAt(nominalVoltageV);
}

void DP::DC::SSN::ConstantPowerLoad::linearizeAt(Real voltage) {
  const Real safeVoltage =
      std::copysign(std::max(std::abs(voltage), mMinimumLinearizationVoltage),
                    voltage == 0.0 ? 1.0 : voltage);
  const Real power = **mActivePower;
  const Real conductance = -power / (safeVoltage * safeVoltage);
  const Real currentOffset = 2.0 * power / safeVoltage;
  if (!std::isfinite(conductance) || !std::isfinite(currentOffset))
    throw std::runtime_error(
        "DP DC SSN constant-power load linearization is non-finite.");

  Matrix d = Matrix::Zero(2, 2), f = Matrix::Zero(2, 1);
  d(0, 0) = conductance;
  d(1, 1) = conductance;
  f(0, 0) = currentOffset;
  DP::Ph1::MixedVTypeVariableSSNComp::setParameters(
      Matrix::Zero(0, 0), Matrix::Zero(0, 2), Matrix::Zero(2, 0), d,
      Matrix::Zero(0, 1), f);
  const Real terminalVoltage = (**mIntfVoltage)(0, 0).real();
  **mMeasuredPower =
      terminalVoltage * (conductance * terminalVoltage + currentOffset);
}

Bool DP::DC::SSN::ConstantPowerLoad::updateComponentParameters() {
  if (!mConfigured)
    return false;
  const Real voltage = (**mIntfVoltage)(0, 0).real();
  if (!std::isfinite(voltage))
    throw std::runtime_error(
        "DP DC SSN constant-power load received non-finite voltage.");
  linearizeAt(voltage);
  return true;
}
