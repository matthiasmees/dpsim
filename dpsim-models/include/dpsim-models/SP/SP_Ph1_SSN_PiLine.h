// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <dpsim-models/Base/Base_Ph1_PiLine.h>
#include <dpsim-models/CompositePowerComp.h>
#include <dpsim-models/SP/SP_Ph1_SSN_Primitives.h>

namespace CPS::SP::Ph1::SSN {

/// Single-phase SSN pi line assembled from SSN series and shunt primitives.
class PiLine final : public CompositePowerComp<Complex>,
                     public Base::Ph1::PiLine,
                     public SharedFactory<PiLine> {
public:
  using SharedFactory<PiLine>::make;

  PiLine(String uid, String name, Logger::Level logLevel = Logger::Level::off);
  PiLine(String name, Logger::Level logLevel = Logger::Level::off)
      : PiLine(name, name, logLevel) {}

  SimPowerComp<Complex>::Ptr clone(String name) override;
  void setParameters(Real resistanceOhm, Real inductanceHenry,
                     Real capacitanceFarad = 0.0,
                     Real conductanceSiemens = 0.0);
  void createSubComponents() override;
  void initializeParentFromNodesAndTerminals(Real frequency) override;
  void
  mnaParentAddPostStepDependencies(AttributeBase::List &prevStepDependencies,
                                   AttributeBase::List &attributeDependencies,
                                   AttributeBase::List &modifiedAttributes,
                                   Attribute<Matrix>::Ptr &leftVector) override;
  void mnaParentPostStep(Real time, Int timeStepCount,
                         Attribute<Matrix>::Ptr &leftVector) override;
  void mnaCompUpdateVoltage(const Matrix &leftVector) override;
  void mnaCompUpdateCurrent(const Matrix &leftVector) override;

private:
  Real mOmega = 0.0;
  std::shared_ptr<Resistor> mSeriesResistor;
  std::shared_ptr<Inductor> mSeriesInductor;
  std::shared_ptr<Resistor> mShuntResistor0;
  std::shared_ptr<Resistor> mShuntResistor1;
  std::shared_ptr<Capacitor> mShuntCapacitor0;
  std::shared_ptr<Capacitor> mShuntCapacitor1;
};

} // namespace CPS::SP::Ph1::SSN
