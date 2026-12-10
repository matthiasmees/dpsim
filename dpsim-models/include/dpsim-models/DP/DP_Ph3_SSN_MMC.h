// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <dpsim-models/DP/DP_MixedPhaseVTypeVariableSSNComp.h>

namespace CPS::DP::Ph3::SSN {

/// Averaged DP MMC station with one three-phase AC terminal and two scalar DC
/// pole terminals. The model preserves converter active/reactive power states
/// and supports either active-power or DC-voltage control.
class MMC final : public MixedPhaseVTypeVariableSSNComp,
                  public SharedFactory<MMC> {
public:
  using SharedFactory<MMC>::make;

  MMC(String uid, String name, Logger::Level logLevel = Logger::Level::off);
  MMC(String name, Logger::Level logLevel = Logger::Level::off)
      : MMC(name, name, logLevel) {}

  void setParameters(Real activePowerReference, Real reactivePowerReference,
                     Real activePowerTimeConstant,
                     Real reactivePowerTimeConstant,
                     Real converterLossPower = 0.0);
  void setActivePowerControl(Real activePowerReference);
  void setDcVoltageControl(Real dcVoltageReference, Real activePowerBias,
                           Real proportionalGain, Real integralGain);
  void setActivePowerReference(Real reference);
  void setReactivePowerReference(Real reference);
  void setInitialOperatingPoint(Real activePower, Real reactivePower);
  void initializeFromNodesAndTerminals(Real frequency) override;

  Attribute<Real>::Ptr activePowerAttribute() const { return mActivePower; }
  Attribute<Real>::Ptr reactivePowerAttribute() const { return mReactivePower; }
  Attribute<Real>::Ptr dcVoltageAttribute() const { return mDcVoltage; }
  Attribute<Real>::Ptr dcCurrentAttribute() const { return mDcCurrent; }

protected:
  Bool updateComponentParameters() override;
  void updateLogAttributes(const Matrix &packedInput) const override;

private:
  static constexpr Int ActivePowerState = 0;
  static constexpr Int ReactivePowerState = 1;
  static constexpr Int DcVoltageIntegratorState = 2;
  static constexpr Int StateCount = 3;
  static constexpr Int PackedInputCount = 10;

  void evaluate(const Matrix &state, const Matrix &input, Matrix &derivative,
                Matrix &output) const;
  Real dcVoltage(const Matrix &input) const;

  Real mActivePowerReference = 0.0;
  Real mReactivePowerReference = 0.0;
  Real mActivePowerTimeConstant = 0.01;
  Real mReactivePowerTimeConstant = 0.01;
  Real mConverterLossPower = 0.0;
  Real mDcVoltageReference = 0.0;
  Real mDcVoltageProportionalGain = 0.0;
  Real mDcVoltageIntegralGain = 0.0;
  Bool mDcVoltageControlEnabled = false;
  Bool mConfigured = false;

  const Attribute<Real>::Ptr mActivePower;
  const Attribute<Real>::Ptr mReactivePower;
  const Attribute<Real>::Ptr mDcVoltage;
  const Attribute<Real>::Ptr mDcCurrent;
};

} // namespace CPS::DP::Ph3::SSN
