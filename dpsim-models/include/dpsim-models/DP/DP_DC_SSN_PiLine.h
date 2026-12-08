// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <dpsim-models/Base/Base_DC_PiLine.h>
#include <dpsim-models/CompositePowerComp.h>
#include <dpsim-models/DP/DP_DC_SSN_Capacitor.h>
#include <dpsim-models/DP/DP_DC_SSN_Inductor.h>
#include <dpsim-models/DP/DP_DC_SSN_Resistor.h>

namespace CPS::DP::DC::SSN {

/// Scalar DC pi-line assembled from DP SSN series and shunt primitives.
/// Positive interface current flows from terminal 1 to terminal 0.
class PiLine final : public CompositePowerComp<Complex>,
                     public Base::DC::PiLine,
                     public SharedFactory<PiLine> {
public:
  using SharedFactory<PiLine>::make;

  PiLine(String uid, String name, Logger::Level logLevel = Logger::Level::off);
  PiLine(String name, Logger::Level logLevel = Logger::Level::off)
      : PiLine(name, name, logLevel) {}

  SimPowerComp<Complex>::Ptr clone(String name) override;
  void setParameters(Real seriesResistance, Real seriesInductance,
                     Real parallelCapacitance = 0.0,
                     Real parallelConductance = 0.0, Real initialCurrent = 0.0);

  void createSubComponents() override;
  void initializeParentFromNodesAndTerminals(Real frequency) override;
  void mnaCompUpdateVoltage(const Matrix &leftVector) override;
  void mnaCompUpdateCurrent(const Matrix &leftVector) override;
  void mnaParentPreStep(Real time, Int timeStepCount) override;
  void mnaParentPostStep(Real time, Int timeStepCount,
                         Attribute<Matrix>::Ptr &leftVector) override;
  void mnaParentAddPreStepDependencies(
      AttributeBase::List &prevStepDependencies,
      AttributeBase::List &attributeDependencies,
      AttributeBase::List &modifiedAttributes) override;
  void
  mnaParentAddPostStepDependencies(AttributeBase::List &prevStepDependencies,
                                   AttributeBase::List &attributeDependencies,
                                   AttributeBase::List &modifiedAttributes,
                                   Attribute<Matrix>::Ptr &leftVector) override;

private:
  std::shared_ptr<Resistor> mSeriesResistor;
  std::shared_ptr<Inductor> mSeriesInductor;
  std::shared_ptr<Resistor> mShuntResistor0;
  std::shared_ptr<Resistor> mShuntResistor1;
  std::shared_ptr<Capacitor> mShuntCapacitor0;
  std::shared_ptr<Capacitor> mShuntCapacitor1;

  void validateDCTerminals() const;
};

} // namespace CPS::DP::DC::SSN
