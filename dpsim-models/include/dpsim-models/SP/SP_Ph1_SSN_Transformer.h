// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <dpsim-models/Base/Base_Ph1_Transformer.h>
#include <dpsim-models/CompositePowerComp.h>
#include <dpsim-models/SP/SP_Ph1_SSN_Primitives.h>

namespace CPS::SP::Ph1::SSN {

/// Single-phase SSN transformer built from SSN leakage and magnetizing
/// primitives, with an ideal complex turns-ratio constraint.
class Transformer final : public CompositePowerComp<Complex>,
                          public Base::Ph1::Transformer,
                          public SharedFactory<Transformer> {
public:
  using SharedFactory<Transformer>::make;

  Transformer(String uid, String name,
              Logger::Level logLevel = Logger::Level::off,
              Bool withResistiveLosses = false);
  Transformer(String name, Logger::Level logLevel = Logger::Level::off)
      : Transformer(name, name, logLevel) {}

  SimPowerComp<Complex>::Ptr clone(String name) override;
  void setParameters(Real nominalVoltagePrimary, Real nominalVoltageSecondary,
                     Real ratedPower, Real ratioMagnitude, Real ratioPhase,
                     Real resistanceOhm, Real inductanceHenry);
  void setMagnetizingBranch(Real noLoadCurrent, Real noLoadLoss);
  void setReferenceWinding(WindingReference referenceWinding);
  void createSubComponents() override;
  void initializeParentFromNodesAndTerminals(Real frequency) override;

  void mnaCompApplySystemMatrixStamp(SparseMatrixRow &systemMatrix) override;
  void mnaCompUpdateCurrent(const Matrix &leftVector) override;
  void mnaCompUpdateVoltage(const Matrix &leftVector) override;
  void
  mnaParentAddPostStepDependencies(AttributeBase::List &prevStepDependencies,
                                   AttributeBase::List &attributeDependencies,
                                   AttributeBase::List &modifiedAttributes,
                                   Attribute<Matrix>::Ptr &leftVector) override;
  void mnaParentPostStep(Real time, Int timeStepCount,
                         Attribute<Matrix>::Ptr &leftVector) override;

private:
  void resolveWindingRoles();

  std::shared_ptr<Resistor> mSeriesResistor;
  std::shared_ptr<Inductor> mSeriesInductor;
  std::shared_ptr<Resistor> mSeriesResistor2;
  std::shared_ptr<Inductor> mSeriesInductor2;
  std::shared_ptr<Capacitor> mSeriesCapacitor;
  std::shared_ptr<Capacitor> mSeriesCapacitor2;
  std::shared_ptr<Resistor> mMagnetizingResistor;
  std::shared_ptr<Inductor> mMagnetizingInductor;
  Real mNoLoadCurrent = 0.01;
  Real mNoLoadLoss = 1e-3;
  Real mMagnetizingResistance = 0.0;
  Real mMagnetizingInductance = 0.0;
  Real mOmega = 0.0;
  Complex mRatioFromReference = Complex(1.0, 0.0);
  Real mOrientationSign = 1.0;
  UInt mReferenceTerminal = 0;
  WindingReference mReferenceWinding = WindingReference::Auto;
  Bool mWithResistiveLosses = false;
};

} // namespace CPS::SP::Ph1::SSN
