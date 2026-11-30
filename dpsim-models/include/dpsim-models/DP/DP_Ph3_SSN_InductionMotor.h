// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <dpsim-models/DP/DP_Ph3_MixedVTypeVariableSSNComp.h>

namespace CPS::DP::Ph3::SSN {

/// Balanced positive-sequence dynamic-phasor induction motor.
///
/// The electrical states are stator and rotor space-vector flux envelopes in
/// the synchronous reference frame. The model includes rotor slip and a real
/// mechanical-speed state; zero and negative sequence behavior is not modeled.
class InductionMotor : public MixedVTypeVariableSSNComp {
public:
  using Ptr = std::shared_ptr<InductionMotor>;
  static Ptr make(String uid, String name,
                  Logger::Level level = Logger::Level::off) {
    return std::make_shared<InductionMotor>(uid, name, level);
  }
  static Ptr make(String name, Logger::Level level = Logger::Level::off) {
    return make(name, name, level);
  }

  InductionMotor(String uid, String name,
                 Logger::Level level = Logger::Level::off);
  InductionMotor(String name, Logger::Level level = Logger::Level::off)
      : InductionMotor(name, name, level) {}

  /// Parameters use Hz, ohm, H, kg m^2, N m s/rad, and N m.
  void setParameters(Real nominalFrequency, Int polePairs,
                     Real statorResistance, Real rotorResistance,
                     Real statorInductance, Real rotorInductance,
                     Real mutualInductance, Real rotorInertia,
                     Real mechanicalDamping, Real mechanicalTorque = 0.0,
                     Bool autoInitializeMechanicalTorque = true);
  void setMechanicalTorque(Real mechanicalTorque);
  void initializeFromNodesAndTerminals(Real frequency) override;
  Matrix getState() const;

protected:
  Bool updateComponentParameters() override;

private:
  enum StateIndex {
    PsiSd = 0,
    PsiSq,
    PsiRd,
    PsiRq,
    MechanicalSpeed,
    StateCount
  };
  void evaluate(const Matrix &x, const Matrix &u, Matrix &f, Matrix &y) const;
  void linearize(const Matrix &x, const Matrix &u, Matrix &A, Matrix &B,
                 Matrix &C, Matrix &D) const;

  Int mPolePairs = 0;
  Real mNominalFrequency = 0.0;
  Real mFrequency = 0.0;
  Real mNominalMechanicalSpeed = 0.0;
  Real mStatorResistance = 0.0;
  Real mRotorResistance = 0.0;
  Real mStatorInductance = 0.0;
  Real mRotorInductance = 0.0;
  Real mMutualInductance = 0.0;
  Real mRotorInertia = 0.0;
  Real mMechanicalDamping = 0.0;
  Real mMechanicalTorque = 0.0;
  Bool mAutoInitializeMechanicalTorque = true;
  Bool mConfigured = false;
  Matrix mInverseInductance = Matrix::Zero(4, 4);
  Matrix mPackedVoltage = Matrix::Zero(6, 1);
  Matrix mEvaluationDerivative = Matrix::Zero(StateCount, 1);
  Matrix mEvaluationOutput = Matrix::Zero(6, 1);
  Attribute<Real>::Ptr mActivePower;
  Attribute<Real>::Ptr mReactivePower;
  Attribute<Real>::Ptr mMechanicalSpeedLog;
  Attribute<Real>::Ptr mSlip;
};

} // namespace CPS::DP::Ph3::SSN
