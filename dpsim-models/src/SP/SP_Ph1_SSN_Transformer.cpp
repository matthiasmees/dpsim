// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0
#include <dpsim-models/SP/SP_Ph1_SSN_Transformer.h>

using namespace CPS;

SP::Ph1::SSN::Transformer::Transformer(String uid, String name,
                                       Logger::Level logLevel,
                                       Bool withResistiveLosses)
    : Base::Ph1::Transformer(mAttributes),
      CompositePowerComp<Complex>(uid, name, true, true, logLevel),
      mWithResistiveLosses(withResistiveLosses) {
  setVirtualNodeNumber(withResistiveLosses ? 5 : 3);
  setTerminalNumber(2);
  **mIntfVoltage = MatrixComp::Zero(1, 1);
  **mIntfCurrent = MatrixComp::Zero(1, 1);
}

SimPowerComp<Complex>::Ptr SP::Ph1::SSN::Transformer::clone(String name) {
  auto copy = SharedFactory<Transformer>::make(name, name, mLogLevel,
                                               mWithResistiveLosses);
  copy->setParameters(mNominalVoltagePrimary, mNominalVoltageSecondary,
                      **mRatedPower, std::abs(**mRatio), std::arg(**mRatio),
                      **mResistance, **mInductance);
  copy->setTapRatio(tapRatio());
  copy->setMagnetizingBranch(mNoLoadCurrent, mNoLoadLoss);
  copy->setReferenceWinding(mReferenceWinding);
  return copy;
}

void SP::Ph1::SSN::Transformer::setParameters(
    Real nominalVoltagePrimary, Real nominalVoltageSecondary, Real ratedPower,
    Real ratioMagnitude, Real ratioPhase, Real resistanceOhm,
    Real inductanceHenry) {
  if (!Math::isFinite(nominalVoltagePrimary) || nominalVoltagePrimary <= 0.0 ||
      !Math::isFinite(nominalVoltageSecondary) ||
      nominalVoltageSecondary <= 0.0 || !Math::isFinite(ratedPower) ||
      ratedPower <= 0.0 || !Math::isFinite(ratioMagnitude) ||
      ratioMagnitude <= 0.0 || !Math::isFinite(ratioPhase) ||
      !Math::isFinite(resistanceOhm) || resistanceOhm < 0.0 ||
      !Math::isFinite(inductanceHenry) || inductanceHenry == 0.0) {
    throw std::invalid_argument(
        "Invalid SP SSN transformer parameters (Vpri=" +
        std::to_string(nominalVoltagePrimary) +
        ", Vsec=" + std::to_string(nominalVoltageSecondary) +
        ", Sn=" + std::to_string(ratedPower) +
        ", ratio=" + std::to_string(ratioMagnitude) + ", phase=" +
        std::to_string(ratioPhase) + ", R=" + std::to_string(resistanceOhm) +
        ", L=" + std::to_string(inductanceHenry) + ").");
  }
  Base::Ph1::Transformer::setParameters(
      nominalVoltagePrimary, nominalVoltageSecondary, ratioMagnitude,
      ratioPhase, resistanceOhm, inductanceHenry);
  **mRatedPower = ratedPower;
  // Split winding-resistor nodes are unnecessary for a lossless winding.
  // Keeping them would leave floating MNA nodes when R is exactly zero.
  setVirtualNodeNumber(mWithResistiveLosses && resistanceOhm > 0.0 ? 5 : 3);
  mParametersSet = true;
}

void SP::Ph1::SSN::Transformer::setMagnetizingBranch(Real noLoadCurrent,
                                                     Real noLoadLoss) {
  if (!Math::isFinite(noLoadCurrent) || !Math::isFinite(noLoadLoss) ||
      noLoadLoss <= 0.0 || noLoadCurrent <= noLoadLoss)
    throw std::invalid_argument(
        "Invalid SP SSN transformer magnetizing branch.");
  mNoLoadCurrent = noLoadCurrent;
  mNoLoadLoss = noLoadLoss;
}

void SP::Ph1::SSN::Transformer::setReferenceWinding(
    WindingReference referenceWinding) {
  if (referenceWinding == WindingReference::Tertiary)
    throw std::invalid_argument("Three-winding transformers are unsupported.");
  mReferenceWinding = referenceWinding;
}

void SP::Ph1::SSN::Transformer::resolveWindingRoles() {
  if (mReferenceWinding == WindingReference::Primary)
    mReferenceTerminal = 0;
  else if (mReferenceWinding == WindingReference::Secondary)
    mReferenceTerminal = 1;
  else
    mReferenceTerminal =
        mNominalVoltagePrimary >= mNominalVoltageSecondary ? 0 : 1;
  mOrientationSign = mReferenceTerminal == 0 ? 1.0 : -1.0;
  const Complex ratio = effectiveRatio();
  mRatioFromReference = mReferenceTerminal == 0 ? ratio : 1.0 / ratio;
}

void SP::Ph1::SSN::Transformer::createSubComponents() {
  if (mSubCompCreated)
    return;
  if (!mParametersSet)
    throw std::logic_error("SP SSN transformer parameters were not set.");
  mSubCompCreated = true;

  const String componentName = **mName;
  const auto midpoint = mVirtualNodes[2];
  const auto addLeakageBranch = [this, &componentName](
                                    const SimNode::Ptr &from,
                                    const SimNode::Ptr &to,
                                    const String &suffix,
                                    std::shared_ptr<Inductor> &inductor,
                                    std::shared_ptr<Capacitor> &capacitor) {
    if (**mInductance > 0.0) {
      inductor = Inductor::make(componentName + suffix + "_ssn_l", mLogLevel);
      inductor->setParameters(**mInductance / 2.0);
      inductor->connect({from, to});
      addMNASubComponent(inductor, MNA_SUBCOMP_TASK_ORDER::TASK_BEFORE_PARENT,
                         MNA_SUBCOMP_TASK_ORDER::TASK_BEFORE_PARENT, true);
    } else {
      capacitor = Capacitor::make(componentName + suffix + "_ssn_c", mLogLevel);
      capacitor->connect({from, to});
      addMNASubComponent(capacitor, MNA_SUBCOMP_TASK_ORDER::TASK_BEFORE_PARENT,
                         MNA_SUBCOMP_TASK_ORDER::TASK_BEFORE_PARENT, true);
    }
  };
  if (mWithResistiveLosses && **mResistance > 0.0) {
    mSeriesResistor = Resistor::make(componentName + "_ssn_r0", mLogLevel);
    mSeriesResistor->setParameters(**mResistance / 2.0);
    mSeriesResistor->connect(
        {mTerminals[mReferenceTerminal]->node(), mVirtualNodes[3]});
    addMNASubComponent(mSeriesResistor,
                       MNA_SUBCOMP_TASK_ORDER::TASK_BEFORE_PARENT,
                       MNA_SUBCOMP_TASK_ORDER::TASK_BEFORE_PARENT, true);
    mSeriesResistor2 = Resistor::make(componentName + "_ssn_r1", mLogLevel);
    mSeriesResistor2->setParameters(**mResistance / 2.0);
    mSeriesResistor2->connect({mVirtualNodes[2], mVirtualNodes[4]});
    addMNASubComponent(mSeriesResistor2,
                       MNA_SUBCOMP_TASK_ORDER::TASK_BEFORE_PARENT,
                       MNA_SUBCOMP_TASK_ORDER::TASK_BEFORE_PARENT, true);
    addLeakageBranch(mVirtualNodes[3], midpoint, "_0", mSeriesInductor,
                     mSeriesCapacitor);
    addLeakageBranch(mVirtualNodes[4], mVirtualNodes[0], "_1", mSeriesInductor2,
                     mSeriesCapacitor2);
  } else {
    addLeakageBranch(mTerminals[mReferenceTerminal]->node(), midpoint, "_0",
                     mSeriesInductor, mSeriesCapacitor);
    addLeakageBranch(midpoint, mVirtualNodes[0], "_1", mSeriesInductor2,
                     mSeriesCapacitor2);
  }

  mMagnetizingResistor =
      Resistor::make(componentName + "_ssn_mag_r", mLogLevel);
  mMagnetizingInductor =
      Inductor::make(componentName + "_ssn_mag_l", mLogLevel);
  mMagnetizingResistor->connect({midpoint, SimNode::GND});
  mMagnetizingInductor->connect({midpoint, SimNode::GND});
  addMNASubComponent(mMagnetizingResistor,
                     MNA_SUBCOMP_TASK_ORDER::TASK_BEFORE_PARENT,
                     MNA_SUBCOMP_TASK_ORDER::TASK_BEFORE_PARENT, true);
  addMNASubComponent(mMagnetizingInductor,
                     MNA_SUBCOMP_TASK_ORDER::TASK_BEFORE_PARENT,
                     MNA_SUBCOMP_TASK_ORDER::TASK_BEFORE_PARENT, true);
}

void SP::Ph1::SSN::Transformer::initializeParentFromNodesAndTerminals(
    Real frequency) {
  resolveWindingRoles();
  mOmega = 2.0 * PI * frequency;
  if (mOmega <= 0.0)
    throw std::invalid_argument(
        "SP SSN transformer requires positive frequency.");
  if (**mInductance < 0.0) {
    // At the configured SP frequency, a series capacitor represents the
    // imported negative leakage reactance. Each of the two branches models
    // half of the total signed leakage inductance.
    const Real capacitance = -2.0 / (mOmega * mOmega * **mInductance);
    if (mSeriesCapacitor)
      mSeriesCapacitor->setParameters(capacitance);
    if (mSeriesCapacitor2)
      mSeriesCapacitor2->setParameters(capacitance);
  }
  const Real referenceVoltage = nominalVoltageAt(mReferenceTerminal);
  mMagnetizingResistance =
      referenceVoltage * referenceVoltage / (mNoLoadLoss * **mRatedPower);
  const Real magnetizingSusceptance =
      std::sqrt(mNoLoadCurrent * mNoLoadCurrent - mNoLoadLoss * mNoLoadLoss) *
      **mRatedPower / (referenceVoltage * referenceVoltage);
  mMagnetizingInductance = 1.0 / (mOmega * magnetizingSusceptance);
  mMagnetizingResistor->setParameters(mMagnetizingResistance);
  mMagnetizingInductor->setParameters(mMagnetizingInductance);

  const UInt otherTerminal = 1 - mReferenceTerminal;
  const Complex referenceV = initialSingleVoltage(mReferenceTerminal);
  const Complex referredOtherV =
      mRatioFromReference * initialSingleVoltage(otherTerminal);
  mVirtualNodes[0]->setInitialVoltage(referredOtherV);
  mVirtualNodes[2]->setInitialVoltage((referenceV + referredOtherV) / 2.0);
  if (mWithResistiveLosses && **mResistance > 0.0) {
    mVirtualNodes[3]->setInitialVoltage(referenceV);
    mVirtualNodes[4]->setInitialVoltage(referredOtherV);
  }
  (**mIntfVoltage)(0, 0) = initialSingleVoltage(1) - initialSingleVoltage(0);
  const Complex impedance(**mResistance, mOmega * **mInductance);
  const Complex leakageCurrent =
      mOrientationSign * (referredOtherV - referenceV) / (2.0 * impedance);
  (**mIntfCurrent)(0, 0) = leakageCurrent;
}

void SP::Ph1::SSN::Transformer::mnaCompApplySystemMatrixStamp(
    SparseMatrixRow &systemMatrix) {
  if (terminalNotGrounded(mReferenceTerminal)) {
    Math::setMatrixElement(systemMatrix, mVirtualNodes[0]->matrixNodeIndex(),
                           mVirtualNodes[1]->matrixNodeIndex(),
                           Complex(-1.0, 0.0));
    Math::setMatrixElement(systemMatrix, mVirtualNodes[1]->matrixNodeIndex(),
                           mVirtualNodes[0]->matrixNodeIndex(),
                           Complex(1.0, 0.0));
  }
  if (terminalNotGrounded(1 - mReferenceTerminal)) {
    Math::setMatrixElement(
        systemMatrix, matrixNodeIndex(1 - mReferenceTerminal),
        mVirtualNodes[1]->matrixNodeIndex(), std::conj(mRatioFromReference));
    Math::setMatrixElement(systemMatrix, mVirtualNodes[1]->matrixNodeIndex(),
                           matrixNodeIndex(1 - mReferenceTerminal),
                           -mRatioFromReference);
  }
  for (const auto &subcomponent : mSubComponents)
    if (auto mna = std::dynamic_pointer_cast<MNAInterface>(subcomponent))
      mna->mnaApplySystemMatrixStamp(systemMatrix);
}

void SP::Ph1::SSN::Transformer::mnaCompUpdateCurrent(const Matrix &) {
  const Complex leakageCurrent = mSeriesInductor
                                     ? mSeriesInductor->intfCurrent()(0, 0)
                                     : mSeriesCapacitor->intfCurrent()(0, 0);
  (**mIntfCurrent)(0, 0) = mOrientationSign * leakageCurrent;
}

void SP::Ph1::SSN::Transformer::mnaCompUpdateVoltage(const Matrix &leftVector) {
  (**mIntfVoltage)(0, 0) = 0.0;
  if (terminalNotGrounded(1))
    (**mIntfVoltage)(0, 0) =
        Math::complexFromVectorElement(leftVector, matrixNodeIndex(1));
  if (terminalNotGrounded(0))
    (**mIntfVoltage)(0, 0) -=
        Math::complexFromVectorElement(leftVector, matrixNodeIndex(0));
}

void SP::Ph1::SSN::Transformer::mnaParentAddPostStepDependencies(
    AttributeBase::List &, AttributeBase::List &attributeDependencies,
    AttributeBase::List &modifiedAttributes,
    Attribute<Matrix>::Ptr &leftVector) {
  attributeDependencies.push_back(leftVector);
  modifiedAttributes.push_back(mIntfVoltage);
  modifiedAttributes.push_back(mIntfCurrent);
}

void SP::Ph1::SSN::Transformer::mnaParentPostStep(
    Real, Int, Attribute<Matrix>::Ptr &leftVector) {
  mnaCompUpdateVoltage(**leftVector);
  mnaCompUpdateCurrent(**leftVector);
}
