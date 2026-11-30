/* SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
 * SPDX-License-Identifier: MPL-2.0
 */

#pragma once

#include <dpsim-models/DP/DP_VTypeSSNComp.h>
#include <dpsim-models/Solver/MNAVariableCompInterface.h>

namespace CPS {
namespace DP {
namespace Ph3 {
namespace SSN {

/// Balanced fixed-impedance load and bus shunt as one SSN MNA component.
class ImpedanceLoad final : public VTypeSSNComp,
                            public MNAVariableCompInterface,
                            public SharedFactory<ImpedanceLoad> {
public:
  using SharedFactory<ImpedanceLoad>::make;

  const Attribute<Real>::Ptr mActivePowerAttribute;
  const Attribute<Real>::Ptr mReactivePowerAttribute;

  ImpedanceLoad(String uid, String name,
                Logger::Level logLevel = Logger::Level::off);
  ImpedanceLoad(String name, Logger::Level logLevel = Logger::Level::off)
      : ImpedanceLoad(name, name, logLevel) {}

  SimPowerComp<Complex>::Ptr clone(String copySuffix) override;

  /// Powers are total three-phase values; voltage is line-to-line RMS.
  /// Shunt conductance and susceptance are per-phase Siemens.
  void setParameters(Real activePower, Real reactivePower, Real nominalVoltage,
                     Real shuntConductance = 0., Real shuntSusceptance = 0.);

  void initializeFromNodesAndTerminals(Real frequency) override;
  void mnaCompApplySystemMatrixStamp(SparseMatrixRow &systemMatrix) override;
  void mnaCompApplyRightSideVectorStamp(Matrix &rightVector) override;
  void mnaCompUpdateVoltage(const Matrix &leftVector) override;
  void mnaCompInitialize(Real omega, Real timeStep,
                         Attribute<Matrix>::Ptr leftVector) override;
  Bool hasParameterChanged() override;

private:
  using PhaseVector = Eigen::Matrix<Complex, 3, 1>;

  Real mActivePower = 0.;
  Real mReactivePower = 0.;
  Real mNominalVoltage = 0.;
  Real mFrequency = 0.;
  Real mShuntConductance = 0.;
  Real mShuntSusceptance = 0.;
  Real mLoadConductance = 0.;
  Real mLoadInductance = 0.;
  Real mLoadCapacitance = 0.;
  Bool mParameterChanged = false;
  MatrixComp mNodalAdmittance;
  MatrixComp mInductorAdmittance;
  Complex mInductorPreviousCurrent = Complex(1., 0.);
  MatrixComp mCapacitorAdmittance;
  MatrixComp mCapacitorPreviousVoltage;
  mutable MatrixComp mHistoryLoad;
  mutable MatrixComp mHistoryShunt;

protected:
  MatrixComp buildInitialInputFromNodes(Real frequency) override;
  void recomputeDiscreteModel(Real omega) override;
  void updateStateSpaceModel() override;
  MatrixComp calculateHistoryVector() const override;
  void updateHistoryVector(MatrixComp &history) override;
  void updateState(const MatrixComp &uOld, const MatrixComp &uNew) override;
};

} // namespace SSN
} // namespace Ph3
} // namespace DP
} // namespace CPS
