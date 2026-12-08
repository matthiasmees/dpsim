// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0

#include <dpsim-models/SP/SP_Ph1_SSN_PiLine.h>

using namespace CPS;

SP::Ph1::SSN::PiLine::PiLine(String uid, String name, Logger::Level logLevel)
    : Base::Ph1::PiLine(mAttributes),
      CompositePowerComp<Complex>(uid, name, false, true, logLevel) {
  setVirtualNodeNumber(1);
  setTerminalNumber(2);
  **mIntfVoltage = MatrixComp::Zero(1, 1);
  **mIntfCurrent = MatrixComp::Zero(1, 1);
}

SimPowerComp<Complex>::Ptr SP::Ph1::SSN::PiLine::clone(String name) {
  auto copy = SharedFactory<PiLine>::make(name, mLogLevel);
  copy->setParameters(**mSeriesRes, **mSeriesInd, **mParallelCap,
                      **mParallelCond);
  return copy;
}

void SP::Ph1::SSN::PiLine::setParameters(Real resistanceOhm,
                                         Real inductanceHenry,
                                         Real capacitanceFarad,
                                         Real conductanceSiemens) {
  if (!Math::isFinite(resistanceOhm) || resistanceOhm < 0.0 ||
      !Math::isFinite(inductanceHenry) || inductanceHenry <= 0.0 ||
      !Math::isFinite(capacitanceFarad) || capacitanceFarad < 0.0 ||
      !Math::isFinite(conductanceSiemens) || conductanceSiemens < 0.0)
    throw std::invalid_argument(
        "SP SSN pi line requires non-negative finite series R, positive "
        "finite series L, and finite "
        "non-negative shunt C/G.");
  Base::Ph1::PiLine::setParameters(resistanceOhm, inductanceHenry,
                                   capacitanceFarad, conductanceSiemens);
  // The intermediate node is needed only for a series resistor. Avoid
  // allocating a floating MNA node for lossless lines.
  setVirtualNodeNumber(resistanceOhm > 0.0 ? 1 : 0);
  mParametersSet = true;
}

void SP::Ph1::SSN::PiLine::createSubComponents() {
  if (mSubCompCreated)
    return;
  if (!mParametersSet)
    throw std::logic_error("SP SSN pi-line parameters were not set.");
  mSubCompCreated = true;

  const String name = **mName;
  SimNode::Ptr inductorFrom = mTerminals[0]->node();
  if (**mSeriesRes > 0.0) {
    mSeriesResistor = Resistor::make(name + "_ssn_series_r", mLogLevel);
    mSeriesResistor->setParameters(**mSeriesRes);
    mSeriesResistor->connect({mTerminals[0]->node(), mVirtualNodes[0]});
    addMNASubComponent(mSeriesResistor, MNA_SUBCOMP_TASK_ORDER::NO_TASK,
                       MNA_SUBCOMP_TASK_ORDER::TASK_BEFORE_PARENT, false);
    inductorFrom = mVirtualNodes[0];
  }

  mSeriesInductor = Inductor::make(name + "_ssn_series_l", mLogLevel);
  mSeriesInductor->setParameters(**mSeriesInd);
  mSeriesInductor->connect({inductorFrom, mTerminals[1]->node()});
  addMNASubComponent(mSeriesInductor, MNA_SUBCOMP_TASK_ORDER::NO_TASK,
                     MNA_SUBCOMP_TASK_ORDER::TASK_BEFORE_PARENT, true);

  if (**mParallelCond > 0.0) {
    mShuntResistor0 = Resistor::make(name + "_ssn_shunt_g0", mLogLevel);
    mShuntResistor0->setParameters(2.0 / **mParallelCond);
    mShuntResistor0->connect({SimNode::GND, mTerminals[0]->node()});
    addMNASubComponent(mShuntResistor0, MNA_SUBCOMP_TASK_ORDER::NO_TASK,
                       MNA_SUBCOMP_TASK_ORDER::TASK_BEFORE_PARENT, false);

    mShuntResistor1 = Resistor::make(name + "_ssn_shunt_g1", mLogLevel);
    mShuntResistor1->setParameters(2.0 / **mParallelCond);
    mShuntResistor1->connect({SimNode::GND, mTerminals[1]->node()});
    addMNASubComponent(mShuntResistor1, MNA_SUBCOMP_TASK_ORDER::NO_TASK,
                       MNA_SUBCOMP_TASK_ORDER::TASK_BEFORE_PARENT, false);
  }

  if (**mParallelCap > 0.0) {
    mShuntCapacitor0 = Capacitor::make(name + "_ssn_shunt_c0", mLogLevel);
    mShuntCapacitor0->setParameters(**mParallelCap / 2.0);
    mShuntCapacitor0->connect({SimNode::GND, mTerminals[0]->node()});
    addMNASubComponent(mShuntCapacitor0, MNA_SUBCOMP_TASK_ORDER::NO_TASK,
                       MNA_SUBCOMP_TASK_ORDER::TASK_BEFORE_PARENT, true);

    mShuntCapacitor1 = Capacitor::make(name + "_ssn_shunt_c1", mLogLevel);
    mShuntCapacitor1->setParameters(**mParallelCap / 2.0);
    mShuntCapacitor1->connect({SimNode::GND, mTerminals[1]->node()});
    addMNASubComponent(mShuntCapacitor1, MNA_SUBCOMP_TASK_ORDER::NO_TASK,
                       MNA_SUBCOMP_TASK_ORDER::TASK_BEFORE_PARENT, true);
  }
}

void SP::Ph1::SSN::PiLine::initializeParentFromNodesAndTerminals(
    Real frequency) {
  mOmega = 2.0 * PI * frequency;
  const Complex impedance(**mSeriesRes, mOmega * **mSeriesInd);
  const Complex voltage = initialSingleVoltage(1) - initialSingleVoltage(0);
  const Complex current = voltage / impedance;
  (**mIntfVoltage)(0, 0) = voltage;
  (**mIntfCurrent)(0, 0) = current;
  if (**mSeriesRes > 0.0)
    mVirtualNodes[0]->setInitialVoltage(initialSingleVoltage(0) +
                                        current * **mSeriesRes);
}

void SP::Ph1::SSN::PiLine::mnaParentAddPostStepDependencies(
    AttributeBase::List &, AttributeBase::List &attributeDependencies,
    AttributeBase::List &modifiedAttributes,
    Attribute<Matrix>::Ptr &leftVector) {
  attributeDependencies.push_back(leftVector);
  modifiedAttributes.push_back(mIntfVoltage);
  modifiedAttributes.push_back(mIntfCurrent);
}

void SP::Ph1::SSN::PiLine::mnaParentPostStep(
    Real, Int, Attribute<Matrix>::Ptr &leftVector) {
  mnaCompUpdateVoltage(**leftVector);
  mnaCompUpdateCurrent(**leftVector);
}

void SP::Ph1::SSN::PiLine::mnaCompUpdateVoltage(const Matrix &leftVector) {
  (**mIntfVoltage)(0, 0) = 0.0;
  if (terminalNotGrounded(1))
    (**mIntfVoltage)(0, 0) =
        Math::complexFromVectorElement(leftVector, matrixNodeIndex(1));
  if (terminalNotGrounded(0))
    (**mIntfVoltage)(0, 0) -=
        Math::complexFromVectorElement(leftVector, matrixNodeIndex(0));
}

void SP::Ph1::SSN::PiLine::mnaCompUpdateCurrent(const Matrix &) {
  const Complex impedance(**mSeriesRes, mOmega * **mSeriesInd);
  if (std::abs(impedance) <= DOUBLE_EPSILON)
    throw std::runtime_error("SP SSN pi line has zero series impedance.");
  (**mIntfCurrent)(0, 0) = (**mIntfVoltage)(0, 0) / impedance;
}
