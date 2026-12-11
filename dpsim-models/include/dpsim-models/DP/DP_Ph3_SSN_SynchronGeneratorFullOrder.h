// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <dpsim-models/Base/Base_SynchronGenerator.h>
#include <dpsim-models/DP/DP_Ph3_MixedVTypeVariableSSNComp.h>

namespace CPS::DP::Ph3::SSN {

/// Full flux-winding synchronous machine as a positive-sequence SSN port.
/// The state contains seven winding fluxes, rotor angle, and per-unit speed.
class SynchronGeneratorFullOrder : public MixedVTypeVariableSSNComp,
                                   public Base::SynchronGenerator {
public:
  using Ptr = std::shared_ptr<SynchronGeneratorFullOrder>;
  static Ptr make(String uid, String name,
                  Logger::Level level = Logger::Level::off) {
    return std::make_shared<SynchronGeneratorFullOrder>(uid, name, level);
  }
  static Ptr make(String name, Logger::Level level = Logger::Level::off) {
    return make(name, name, level);
  }

  SynchronGeneratorFullOrder(String uid, String name,
                             Logger::Level level = Logger::Level::off);
  SynchronGeneratorFullOrder(String name,
                             Logger::Level level = Logger::Level::off)
      : SynchronGeneratorFullOrder(name, name, level) {}

  void setParametersOperationalPerUnit(Real nominalPower, Real nominalVoltage,
                                       Real nominalFrequency, Int poleNumber,
                                       Real nominalFieldCurrent,
                                       Real resistance, Real xd, Real xq,
                                       Real xdTransient, Real xqTransient,
                                       Real xdSubtransient, Real xqSubtransient,
                                       Real leakageReactance, Real td0Transient,
                                       Real tq0Transient, Real td0Subtransient,
                                       Real tq0Subtransient, Real inertia);
  void initializeFromNodesAndTerminals(Real frequency) override;
  void setMechanicalPowerReferenceW(Real activePowerW);
  void setGovernorTurbineParameters(Real droop, Real governorTimeConstant,
                                    Real turbineTimeConstant);
  Matrix getState() const;

protected:
  Bool updateComponentParameters() override;
  void updateLogAttributes(const Matrix &u) const override;

private:
  friend class DPFullOrderSynchronGeneratorJacobianCheck;
  void evaluate(const Matrix &x, const Matrix &u, Matrix &f, Matrix &y) const;
  void linearize(const Matrix &x, const Matrix &u, Matrix &A, Matrix &B,
                 Matrix &C, Matrix &D) const;
  void initializeState();

  bool mConfigured = false;
  bool mGovernorTurbineEnabled = false;
  Real mFrequency = 0.;
  Real mNominalPower = 0.;
  Real mMechanicalPowerReferencePu = 0.;
  Real mGovernorDroop = 0.;
  Real mGovernorTime = 0.;
  Real mTurbineTime = 0.;
  Real mBaseV = 0.;
  Real mBaseI = 0.;
  Real mOmega = 0.;
  const Attribute<Real>::Ptr mRotorSpeedPu;
  const Attribute<Real>::Ptr mRotorFrequencyHz;
  const Attribute<Real>::Ptr mMechanicalPowerReferenceW;
  Matrix mPackedVoltage = Matrix::Zero(6, 1);
  Matrix mEvaluationDerivative = Matrix::Zero(9, 1);
  Matrix mEvaluationOutput = Matrix::Zero(6, 1);
};

} // namespace CPS::DP::Ph3::SSN
