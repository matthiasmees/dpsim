// SPDX-FileCopyrightText: 2026 Institute for Automation of Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <dpsim-models/DP/DP_Ph3_MixedVTypeVariableSSNComp.h>
#include <vector>

namespace CPS::DP::Ph3::SSN {

/// Balanced positive-sequence dynamic-phasor grid-following inverter.
///
/// PLL, power filters, and cascaded controller integrators are real states;
/// filter capacitor voltage and inductor current are complex envelopes at the
/// configured carrier frequency.
class GridFollowingInverter final
    : public MixedVTypeVariableSSNComp,
      public SharedFactory<GridFollowingInverter> {
public:
  using SharedFactory<GridFollowingInverter>::make;

  GridFollowingInverter(String uid, String name,
                        Logger::Level logLevel = Logger::Level::off);
  GridFollowingInverter(String name,
                        Logger::Level logLevel = Logger::Level::off)
      : GridFollowingInverter(name, name, logLevel) {}

  void setParameters(Real filterInductance, Real filterCapacitance,
                     Real filterResistance, Real converterResistance,
                     Real nominalFrequencyHz, Real pllKp, Real pllKi,
                     Real powerFilterCutoff, Real activePowerReference,
                     Real reactivePowerReference, Real powerKp, Real powerKi,
                     Real currentKp, Real currentKi);
  void setActivePowerReference(Real reference);
  void setReactivePowerReference(Real reference);
  void initializeFromNodesAndTerminals(Real frequency) override;

  Matrix getState() const;
  Matrix getStateDerivative() const;
  Matrix getInterfaceVoltage() const;
  Matrix getInterfaceCurrent() const;

protected:
  Bool updateComponentParameters() override;
  void updateLogAttributes(const Matrix &u) const override;

private:
  static constexpr Int RealStateCount = 8;
  static constexpr Int ComplexStateCount = 2;
  static constexpr Int StateCount = RealStateCount + 2 * ComplexStateCount;

  enum State : Int {
    Delta = 0,
    PllIntegrator,
    ActivePowerFiltered,
    ReactivePowerFiltered,
    ActivePowerIntegrator,
    ReactivePowerIntegrator,
    CurrentDIntegrator,
    CurrentQIntegrator,
    CapacitorVoltage = RealStateCount,
    FilterCurrent = RealStateCount + 2
  };

  void evaluate(const Matrix &x, const Matrix &u, Matrix &derivative,
                Matrix &output) const;
  void linearize(const Matrix &x, const Matrix &u, Matrix &a, Matrix &b,
                 Matrix &c, Matrix &d) const;
  MatrixComp unpackPhaseInput(const Matrix &u) const;
  static Matrix packPhaseOutput(const MatrixComp &y);

  Real mLf = 0.0;
  Real mCf = 0.0;
  Real mRf = 0.0;
  Real mRc = 0.0;
  Real mOmegaNominal = 0.0;
  Real mPReference = 0.0;
  Real mQReference = 0.0;
  Real mKpPll = 0.0;
  Real mKiPll = 0.0;
  Real mOmegaCutoff = 0.0;
  Real mKpPower = 0.0;
  Real mKiPower = 0.0;
  Real mKpCurrent = 0.0;
  Real mKiCurrent = 0.0;
  Bool mConfigured = false;

  const Attribute<Real>::Ptr mActivePower;
  const Attribute<Real>::Ptr mReactivePower;
  const Attribute<Real>::Ptr mActivePowerReferenceW;
  const Attribute<Real>::Ptr mReactivePowerReferenceVar;
  const Attribute<Real>::Ptr mGridFrequency;
  std::vector<Attribute<Real>::Ptr> mControllerStateAttributes;
};

} // namespace CPS::DP::Ph3::SSN
