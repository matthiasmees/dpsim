/* SPDX-FileCopyrightText: 2026 Institute for Automation of Power Systems, EONERC, RWTH Aachen University
 * SPDX-License-Identifier: MPL-2.0
 */

#pragma once

#include <dpsim-models/DP/DP_Ph3_MixedVTypeVariableSSNComp.h>
#include <vector>

namespace CPS::DP::Ph3::SSN {

/// Balanced positive-sequence dynamic-phasor grid-forming inverter.
///
/// The voltage and filter-current states are complex envelopes at the
/// configured nominal carrier. Controller and dq states remain real. The
/// fundamental carrier derivative is removed from the electrical envelope
/// states, while the virtual synchronous-machine and cascaded PI dynamics are
/// retained in the controller reference frame.
class GridFormingInverter final : public MixedVTypeVariableSSNComp,
                                  public SharedFactory<GridFormingInverter> {
public:
  using SharedFactory<GridFormingInverter>::make;

  GridFormingInverter(String uid, String name,
                      Logger::Level logLevel = Logger::Level::off);
  GridFormingInverter(String name, Logger::Level logLevel = Logger::Level::off)
      : GridFormingInverter(name, name, logLevel) {}

  void setParameters(Real filterInductance, Real filterCapacitance,
                     Real filterResistance, Real converterResistance,
                     Real nominalVoltagePeakPhase, Real nominalFrequencyHz,
                     Real activePowerReference, Real reactivePowerReference,
                     Real virtualInertia, Real dampingCoefficient,
                     Real voltageDroopGain, Real reactiveIntegralGain,
                     Real kpVoltage, Real kiVoltage, Real kpCurrent,
                     Real kiCurrent, Real activeDampingGain,
                     Real powerFilterCutoff, Real delayBandwidth);
  void setVirtualImpedance(Real resistance, Real reactance = 0.0);
  void setGridCurrentFeedforward(Real scale);
  void setReactivePowerDroop(Real gainVoltsPerVar, Real cutoffRadPerSecond);
  void setActivePowerReference(Real reference);
  void setReactivePowerReference(Real reference);
  void initializeFromNodesAndTerminals(Real frequency) override;
  Matrix getState() const;

protected:
  Bool updateComponentParameters() override;
  void updateLogAttributes(const Matrix &u) const override;

private:
  static constexpr Int RealStateCount = 11;
  static constexpr Int StateCount = 15;
  enum State : Int {
    PFiltered = 0,
    QFiltered,
    Omega,
    Delta,
    VoltageMagnitude,
    VoltageIntegratorD,
    VoltageIntegratorQ,
    CurrentIntegratorD,
    CurrentIntegratorQ,
    DelayVoltageD,
    DelayVoltageQ,
    CapacitorVoltage = RealStateCount,
    FilterCurrent = RealStateCount + 2
  };

  void evaluate(const Matrix &x, const Matrix &u, Matrix &derivative,
                Matrix &output) const;
  void linearize(const Matrix &x, const Matrix &u, Matrix &a, Matrix &b,
                 Matrix &c, Matrix &d) const;
  MatrixComp unpackPhaseInput(const Matrix &u) const;
  static Matrix packPhaseOutput(const MatrixComp &y);

  Real mLf = 0.0, mCf = 0.0, mRf = 0.0, mRc = 0.0;
  Real mVoltageNominal = 0.0, mOmegaNominal = 0.0;
  Real mPReference = 0.0, mQReference = 0.0;
  Real mVirtualInertia = 0.0, mDamping = 0.0;
  Real mVoltageDroop = 0.0, mReactiveIntegralGain = 0.0;
  Real mKpVoltage = 0.0, mKiVoltage = 0.0;
  Real mKpCurrent = 0.0, mKiCurrent = 0.0;
  Real mActiveDamping = 0.0, mPowerFilterCutoff = 0.0;
  Real mDelayBandwidth = 0.0;
  Real mVirtualResistance = 0.0, mVirtualReactance = 0.0;
  Real mGridCurrentFeedforward = 1.0;
  Real mReactivePowerDroop = 0.0, mReactiveDroopCutoff = 0.0;
  Real mVoltageSetpoint = 0.0;
  Bool mConfigured = false;
  Bool mDroopConfigured = false;

  const Attribute<Real>::Ptr mActivePower;
  const Attribute<Real>::Ptr mReactivePower;
  const Attribute<Real>::Ptr mActivePowerReferenceW;
  const Attribute<Real>::Ptr mReactivePowerReferenceVar;
  const Attribute<Real>::Ptr mGridFrequency;
  const Attribute<Real>::Ptr mActivePowerFiltered;
  const Attribute<Real>::Ptr mReactivePowerFiltered;
  const Attribute<Real>::Ptr mAngleDeviation;
  const Attribute<Real>::Ptr mVoltageMagnitude;
  std::vector<Attribute<Real>::Ptr> mControllerStateAttributes;
};

} // namespace CPS::DP::Ph3::SSN
