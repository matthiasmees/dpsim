// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0
#include <dpsim-models/DP/DP_DC_SSN_PiLine.h>

#include <cmath>
#include <stdexcept>

using namespace CPS;

DP::DC::SSN::PiLine::PiLine(String uid, String name, Logger::Level logLevel)
    : CompositePowerComp<Complex>(uid, name, true, true, logLevel),
      Base::DC::PiLine(mAttributes) {
  mPhaseType = PhaseType::DC;
  setVirtualNodeNumber(1);
  setTerminalNumber(2);
  **mIntfVoltage = MatrixComp::Zero(1, 1);
  **mIntfCurrent = MatrixComp::Zero(1, 1);
}

SimPowerComp<Complex>::Ptr DP::DC::SSN::PiLine::clone(String name) {
  auto copy = SharedFactory<PiLine>::make(name, mLogLevel);
  copy->setParameters(**mSeriesResistance, **mSeriesInductance,
                      **mParallelCapacitance, **mParallelConductance,
                      **mInitialCurrent);
  return copy;
}

void DP::DC::SSN::PiLine::setParameters(Real seriesResistance,
                                        Real seriesInductance,
                                        Real parallelCapacitance,
                                        Real parallelConductance,
                                        Real initialCurrent) {
  if (!std::isfinite(seriesResistance) || seriesResistance <= 0.0 ||
      !std::isfinite(seriesInductance) || seriesInductance < 0.0 ||
      !std::isfinite(parallelCapacitance) || parallelCapacitance < 0.0 ||
      !std::isfinite(parallelConductance) || parallelConductance < 0.0 ||
      !std::isfinite(initialCurrent))
    throw std::invalid_argument(
        "DP DC SSN pi-line requires positive series resistance, nonnegative "
        "inductance/shunt values, and finite initial current.");
  **mSeriesResistance = seriesResistance;
  **mSeriesInductance = seriesInductance;
  **mParallelCapacitance = parallelCapacitance;
  **mParallelConductance = parallelConductance;
  **mInitialCurrent = initialCurrent;
  setVirtualNodeNumber(seriesInductance > 0.0 ? 1 : 0);
  mParametersSet = true;
}

void DP::DC::SSN::PiLine::validateDCTerminals() const {
  for (UInt terminalIdx = 0; terminalIdx < 2; ++terminalIdx) {
    const auto terminalNode = const_cast<PiLine *>(this)->node(terminalIdx);
    if (!terminalNode->isGround() && terminalNode->phaseType() != PhaseType::DC)
      throw std::invalid_argument(
          "DP DC SSN pi-line requires DC nodes or ground at both terminals.");
  }
}

void DP::DC::SSN::PiLine::createSubComponents() {
  if (mSubCompCreated)
    return;
  if (!mParametersSet)
    throw std::logic_error("Configure the DP DC SSN pi-line before use.");
  validateDCTerminals();
  mSubCompCreated = true;

  const auto terminal0 = mTerminals[0]->node();
  const auto terminal1 = mTerminals[1]->node();
  const auto add = [this](const SimPowerComp<Complex>::Ptr &component,
                          bool contributesToRightVector) {
    addMNASubComponent(component, MNA_SUBCOMP_TASK_ORDER::TASK_BEFORE_PARENT,
                       MNA_SUBCOMP_TASK_ORDER::TASK_BEFORE_PARENT,
                       contributesToRightVector);
  };

  mSeriesResistor = Resistor::make(**mName + "_series_R", mLogLevel);
  mSeriesResistor->setParameters(**mSeriesResistance);
  if (**mSeriesInductance > 0.0) {
    mSeriesResistor->connect({terminal0, mVirtualNodes[0]});
    add(mSeriesResistor, false);

    mSeriesInductor = Inductor::make(**mName + "_series_L", mLogLevel);
    mSeriesInductor->setParameters(**mSeriesInductance, **mInitialCurrent);
    mSeriesInductor->connect({mVirtualNodes[0], terminal1});
    add(mSeriesInductor, true);
  } else {
    mSeriesResistor->connect({terminal0, terminal1});
    add(mSeriesResistor, false);
  }

  if (**mParallelConductance > 0.0) {
    const Real halfShuntResistance = 2.0 / **mParallelConductance;
    mShuntResistor0 = Resistor::make(**mName + "_shunt_R0", mLogLevel);
    mShuntResistor0->setParameters(halfShuntResistance);
    mShuntResistor0->connect({DP::SimNode::GND, terminal0});
    add(mShuntResistor0, false);
    mShuntResistor1 = Resistor::make(**mName + "_shunt_R1", mLogLevel);
    mShuntResistor1->setParameters(halfShuntResistance);
    mShuntResistor1->connect({DP::SimNode::GND, terminal1});
    add(mShuntResistor1, false);
  }

  if (**mParallelCapacitance > 0.0) {
    const Real halfShuntCapacitance = **mParallelCapacitance / 2.0;
    mShuntCapacitor0 = Capacitor::make(**mName + "_shunt_C0", mLogLevel);
    mShuntCapacitor0->setParameters(halfShuntCapacitance);
    mShuntCapacitor0->connect({DP::SimNode::GND, terminal0});
    add(mShuntCapacitor0, true);
    mShuntCapacitor1 = Capacitor::make(**mName + "_shunt_C1", mLogLevel);
    mShuntCapacitor1->setParameters(halfShuntCapacitance);
    mShuntCapacitor1->connect({DP::SimNode::GND, terminal1});
    add(mShuntCapacitor1, true);
  }
}

void DP::DC::SSN::PiLine::initializeParentFromNodesAndTerminals(Real) {
  validateDCTerminals();
  const Complex voltage0 = initialSingleVoltage(0);
  const Complex voltage1 = initialSingleVoltage(1);
  if (!std::isfinite(voltage0.real()) || !std::isfinite(voltage0.imag()) ||
      !std::isfinite(voltage1.real()) || !std::isfinite(voltage1.imag()) ||
      std::abs(voltage0.imag()) > 1e-12 || std::abs(voltage1.imag()) > 1e-12)
    throw std::invalid_argument(
        "DP DC SSN pi-line initial voltages must be finite real values.");

  const Real current = **mInitialCurrent;
  (**mIntfVoltage)(0, 0) = voltage1 - voltage0;
  (**mIntfCurrent)(0, 0) = current;
  if (mSeriesInductor)
    mVirtualNodes[0]->setInitialVoltage(
        Complex(voltage0.real() + **mSeriesResistance * current, 0.0));
}

void DP::DC::SSN::PiLine::mnaCompUpdateVoltage(const Matrix &leftVector) {
  Complex voltage = 0.0;
  if (terminalNotGrounded(1))
    voltage += Math::complexFromVectorElement(leftVector, matrixNodeIndex(1));
  if (terminalNotGrounded(0))
    voltage -= Math::complexFromVectorElement(leftVector, matrixNodeIndex(0));
  (**mIntfVoltage)(0, 0) = voltage;
}

void DP::DC::SSN::PiLine::mnaCompUpdateCurrent(const Matrix &) {
  if (mSeriesInductor)
    (**mIntfCurrent)(0, 0) = mSeriesInductor->intfCurrent()(0, 0);
  else if (mSeriesResistor)
    (**mIntfCurrent)(0, 0) = mSeriesResistor->intfCurrent()(0, 0);
}

void DP::DC::SSN::PiLine::mnaParentPreStep(Real, Int) {
  mnaCompApplyRightSideVectorStamp(**mRightVector);
}

void DP::DC::SSN::PiLine::mnaParentPostStep(
    Real, Int, Attribute<Matrix>::Ptr &leftVector) {
  mnaCompUpdateVoltage(**leftVector);
  mnaCompUpdateCurrent(**leftVector);
}

void DP::DC::SSN::PiLine::mnaParentAddPreStepDependencies(
    AttributeBase::List &, AttributeBase::List &,
    AttributeBase::List &modifiedAttributes) {
  modifiedAttributes.push_back(mRightVector);
}

void DP::DC::SSN::PiLine::mnaParentAddPostStepDependencies(
    AttributeBase::List &, AttributeBase::List &attributeDependencies,
    AttributeBase::List &modifiedAttributes,
    Attribute<Matrix>::Ptr &leftVector) {
  attributeDependencies.push_back(leftVector);
  modifiedAttributes.push_back(mIntfVoltage);
  modifiedAttributes.push_back(mIntfCurrent);
}
