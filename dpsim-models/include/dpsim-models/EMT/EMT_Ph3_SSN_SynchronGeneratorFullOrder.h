// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <dpsim-models/Base/Base_SynchronGenerator.h>
#include <dpsim-models/EMT/EMT_Ph3_TwoTerminalVTypeVariableSSNComp.h>

namespace CPS::EMT::Ph3::SSN {

/// Full flux-winding synchronous machine as an instantaneous EMT SSN port.
/// Its states are seven winding fluxes, rotor angle, and per-unit speed.
class SynchronGeneratorFullOrder : public TwoTerminalVTypeVariableSSNComp,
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
  std::vector<String> getLocalStateNames() const override;
  void updateLogAttributes(const Matrix &u) const override;

private:
  friend class EMTFullOrderSynchronGeneratorJacobianCheck;
  void evaluate(const Matrix &x, const Matrix &u, Matrix &f, Matrix &y) const;
  void linearize(const Matrix &x, const Matrix &u, Matrix &A, Matrix &B,
                 Matrix &C, Matrix &D) const;
  void initializeState();

  bool mConfigured = false;
  bool mGovernorTurbineEnabled = false;
  Real mNominalPower = 0.;
  Real mFrequency = 0.;
  Real mMechanicalPowerReferencePu = 0.;
  Real mGovernorDroop = 0.;
  Real mGovernorTime = 0.;
  Real mTurbineTime = 0.;
  const Attribute<Real>::Ptr mRotorSpeedPu;
  const Attribute<Real>::Ptr mRotorFrequencyHz;
  const Attribute<Real>::Ptr mMechanicalPowerReferenceW;
  Matrix mPackedVoltage = Matrix::Zero(3, 1);
  Matrix mEvaluationDerivative = Matrix::Zero(9, 1);
  Matrix mEvaluationOutput = Matrix::Zero(3, 1);
};

} // namespace CPS::EMT::Ph3::SSN
