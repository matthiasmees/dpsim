// SPDX-License-Identifier: MPL-2.0
#include <dpsim-fmi/CoSimulationSSN.h>

#include <algorithm>
#include <cmath>
#include <stdexcept>

using namespace CPS;
namespace DPsim::FMI {
namespace {
std::size_t indexOf(const std::vector<std::string> &names,
                    const std::string &name) {
  const auto found = std::find(names.begin(), names.end(), name);
  if (found == names.end())
    throw std::invalid_argument("FMI variable does not exist: " + name);
  return static_cast<std::size_t>(found - names.begin());
}
} // namespace

CoSimulationSSN::CoSimulationSSN(String name, CoSimulation::Ptr model,
                                 CoSimulationElectricalPort port,
                                 CoSimulationCouplingMode couplingMode,
                                 CoSimulationNewtonSettings newtonSettings)
    : MNASimPowerComp(std::move(name), true, true), mModel(std::move(model)),
      mPort(std::move(port)), mCouplingMode(couplingMode),
      mNewtonSettings(newtonSettings), mSign(mPort.currentSignToPassive) {
  if (!mModel)
    throw std::invalid_argument("CoSimulationSSN requires an imported FMU");
  if (mSign != 1 && mSign != -1)
    throw std::invalid_argument("Current sign must be +1 or -1");
  if (mNewtonSettings.maxIterations < 0 ||
      !std::isfinite(mNewtonSettings.absoluteCurrentTolerance) ||
      mNewtonSettings.absoluteCurrentTolerance <= 0 ||
      !std::isfinite(mNewtonSettings.relativeCurrentTolerance) ||
      mNewtonSettings.relativeCurrentTolerance <= 0 ||
      !std::isfinite(mNewtonSettings.relativeJacobianPerturbation) ||
      mNewtonSettings.relativeJacobianPerturbation <= 0)
    throw std::invalid_argument("Invalid Co-Simulation Newton settings");
  if (mNewtonSettings.voltageInputSubsteps < 1)
    throw std::invalid_argument(
        "Co-Simulation voltage input substeps must be positive");
  if (mCouplingMode == CoSimulationCouplingMode::RollbackNewton &&
      !mModel->supportsRollback())
    throw std::invalid_argument(
        "RollbackNewton requires CoSimulationOptions::enableRollback and an "
        "FMU that supports get/set/free FMU state");
  const auto channels = mPort.voltageInputs.size();
  if ((channels != 1 && channels != 3) ||
      mPort.currentOutputs.size() != channels)
    throw std::invalid_argument(
        "CoSimulationSSN requires one or three terminal channels");
  const auto &description = mModel->description();
  std::vector<bool> usedInput(description.inputNames.size(), false);
  std::vector<bool> usedOutput(description.outputNames.size(), false);
  for (const auto &name : mPort.voltageInputs) {
    const auto index = indexOf(description.inputNames, name);
    if (usedInput[index])
      throw std::invalid_argument("terminal input mappings must be distinct");
    usedInput[index] = true;
    mVoltageIndices.push_back(index);
  }
  for (const auto &name : mPort.currentOutputs) {
    const auto index = indexOf(description.outputNames, name);
    if (usedOutput[index])
      throw std::invalid_argument("terminal output mappings must be distinct");
    usedOutput[index] = true;
    mCurrentIndices.push_back(index);
  }
  mPhaseType = channels == 3 ? PhaseType::ABC : PhaseType::Single;
  setTerminalNumber(2);
  mInputs = mAttributes->create<Matrix>("fmi.inputs");
  mOutputs = mAttributes->create<Matrix>("fmi.outputs");
  **mIntfVoltage = Matrix::Zero(channels, 1);
  **mIntfCurrent = Matrix::Zero(channels, 1);
  mStepAttribute = mAttributes->create<Real>("cosim_do_steps");
  mInternalStepAttribute = mAttributes->create<Real>("fmi_internal_steps");
  mIterationAttribute = mAttributes->create<Real>("newton_iterations");
  mResidualAttribute = mAttributes->create<Real>("newton_residual");
  mControls.resize(description.inputNames.size());
  mInputFunctions.resize(description.inputNames.size());
  mInputEvents.resize(description.inputNames.size());
  **mInputs = mModel->inputs();
  **mOutputs = mModel->outputs();
  for (std::size_t index = 0; index < description.inputNames.size(); ++index) {
    auto input = mAttributes->createDynamic<Real>(
        "fmi.input." + description.inputNames[index]);
    input->setReference(mInputs->deriveCoeff<Real>(index, 0));
    if (!usedInput[index]) {
      mControls[index] =
          mAttributes->create<Real>("control." + description.inputNames[index]);
      **mControls[index] = description.initialInputs(index, 0);
    }
  }
  for (std::size_t index = 0; index < description.outputNames.size(); ++index) {
    auto output = mAttributes->createDynamic<Real>(
        "fmi.output." + description.outputNames[index]);
    output->setReference(mOutputs->deriveCoeff<Real>(index, 0));
  }
  for (std::size_t phase = 0; phase < channels; ++phase)
    (**mIntfCurrent)(phase, 0) =
        mSign * (**mOutputs)(mCurrentIndices[phase], 0);
  **mStepAttribute = 0;
  **mInternalStepAttribute = 0;
  **mIterationAttribute = 0;
  **mResidualAttribute = 0;
  mTrialVoltage = Matrix::Zero(channels, 1);
  mTrialInputs = **mInputs;
  mTrialOutputs = **mOutputs;
  mTrialCurrent = **mIntfCurrent;
  mNortonConductance = Matrix::Zero(channels, channels);
  mNortonHistory = **mIntfCurrent;
}

std::shared_ptr<CoSimulationSSN> CoSimulationSSN::importFMU(
    String name, const std::string &path, CoSimulationElectricalPort port,
    CoSimulationOptions options, CoSimulationCouplingMode couplingMode,
    CoSimulationNewtonSettings newtonSettings) {
  return CoSimulationSSN::make(std::move(name),
                               std::make_shared<CoSimulation>(path, options),
                               std::move(port), couplingMode, newtonSettings);
}

SimPowerComp<Real>::Ptr CoSimulationSSN::clone(String name) {
  throw std::logic_error(
      "A running Co-Simulation FMU cannot be cloned implicitly; import a "
      "separate FMU instance for each component");
}

void CoSimulationSSN::connect(SimNode<Real>::Ptr node) {
  if (!node)
    throw std::invalid_argument("cannot connect a Co-Simulation FMU to null");
  SimPowerComp<Real>::connect({SimNode<Real>::GND, std::move(node)});
}

void CoSimulationSSN::initialize(Matrix frequencies) {
  SimPowerComp<Real>::initialize(std::move(frequencies));
}

void CoSimulationSSN::validateTerminals() {
  for (UInt terminalIndex = 0; terminalIndex < 2; ++terminalIndex) {
    const auto terminalNode = node(terminalIndex);
    if (!terminalNode ||
        (!terminalNode->isGround() && terminalNode->phaseType() != mPhaseType))
      throw std::invalid_argument(
          "Co-Simulation FMU terminal phase type does not match its port");
  }
}

void CoSimulationSSN::initializeFromNodesAndTerminals(Real) {
  validateTerminals();
  const auto channels = static_cast<Eigen::Index>(mVoltageIndices.size());
  Matrix terminalVoltage = Matrix::Zero(channels, 1);
  if (!node(1)->isGround())
    terminalVoltage += initialVoltage(1).real();
  if (!node(0)->isGround())
    terminalVoltage -= initialVoltage(0).real();
  if (channels == 3)
    terminalVoltage *= RMS3PH_TO_PEAK1PH;
  if (terminalVoltage.allFinite()) {
    **mIntfVoltage = terminalVoltage;
    for (Eigen::Index phase = 0; phase < channels; ++phase)
      (**mInputs)(mVoltageIndices[phase], 0) = terminalVoltage(phase, 0);
  }
  if (mModel->initializeFromPowerflow()) {
    if (terminalVoltage.cwiseAbs().maxCoeff() <= 1.0)
      throw std::invalid_argument(
          "FMI powerflow initialization requires a nonzero network terminal "
          "voltage; initialize the topology from a powerflow first");
    for (std::size_t index = 0; index < mControls.size(); ++index)
      if (mControls[index].getPtr()) {
        double value = **mControls[index];
        if (mInputFunctions[index])
          value = mInputFunctions[index](0);
        (**mInputs)(index, 0) = value;
      }
    mModel->reinitializeFromInputs(**mInputs);
    **mOutputs = mModel->outputs();
  }
  for (std::size_t phase = 0; phase < mCurrentIndices.size(); ++phase)
    (**mIntfCurrent)(phase, 0) =
        mSign * (**mOutputs)(mCurrentIndices[phase], 0);
}

void CoSimulationSSN::setInputFunction(const std::string &name,
                                       std::function<double(double)> function,
                                       std::vector<double> events) {
  const auto index = indexOf(mModel->description().inputNames, name);
  if (mControls[index].getPtr() == nullptr || !function)
    throw std::invalid_argument(
        "Co-Simulation input functions require an external control input");
  const double initial = function(0);
  const double declared = mModel->description().initialInputs(index, 0);
  if (!std::isfinite(initial) ||
      std::abs(initial - declared) > 1e-12 * (1 + std::abs(initial)))
    throw std::invalid_argument(
        "control function at t=0 must match the FMI input start value");
  std::sort(events.begin(), events.end());
  if (std::adjacent_find(events.begin(), events.end()) != events.end())
    throw std::invalid_argument("input discontinuity times must be unique");
  for (double event : events)
    if (!std::isfinite(event) || event <= 0)
      throw std::invalid_argument(
          "input discontinuity times must be finite and positive");
  mInputFunctions[index] = std::move(function);
  mInputEvents[index] = std::move(events);
}

void CoSimulationSSN::setVoltageDiscontinuities(std::vector<double> events) {
  std::sort(events.begin(), events.end());
  if (std::adjacent_find(events.begin(), events.end()) != events.end())
    throw std::invalid_argument("voltage discontinuity times must be unique");
  for (double event : events)
    if (!std::isfinite(event) || event <= 0)
      throw std::invalid_argument(
          "voltage discontinuity times must be finite and positive");
  mVoltageDiscontinuities = std::move(events);
}

void CoSimulationSSN::setVoltageDerivativeFunction(
    std::function<Matrix(double, const Matrix &, const Matrix &)> function) {
  mVoltageDerivativeFunction = std::move(function);
}

void CoSimulationSSN::mnaCompInitialize(Real, Real step,
                                        Attribute<Matrix>::Ptr) {
  validateTerminals();
  if (!std::isfinite(step) || step <= 0)
    throw std::invalid_argument("Co-Simulation communication step is invalid");
  mTimeStep = step;
  if (mCouplingMode == CoSimulationCouplingMode::RollbackNewton &&
      mNewtonSettings.voltageInterpolation ==
          CoSimulationVoltageInterpolation::ImplicitCubicHermite)
    recordAcceptedVoltage(**mIntfVoltage, **mIntfCurrent, 0.0);
  for (const auto &events : mInputEvents)
    for (double event : events)
      if (std::abs(event / step - std::round(event / step)) > 1e-7)
        throw std::invalid_argument(
            "Co-Simulation input events must align with the DPsim timestep");
  updateMatrixNodeIndices();
  mVariableSystemMatrixEntries.clear();
  if (mCouplingMode == CoSimulationCouplingMode::RollbackNewton) {
    for (UInt a = 0; a < 2; ++a)
      for (UInt b = 0; b < 2; ++b)
        if (terminalNotGrounded(a) && terminalNotGrounded(b))
          for (UInt i = 0; i < mVoltageIndices.size(); ++i)
            for (UInt j = 0; j < mVoltageIndices.size(); ++j) {
              const UInt row = mPhaseType == PhaseType::ABC
                                   ? matrixNodeIndex(a, i)
                                   : matrixNodeIndex(a);
              const UInt col = mPhaseType == PhaseType::ABC
                                   ? matrixNodeIndex(b, j)
                                   : matrixNodeIndex(b);
              mVariableSystemMatrixEntries.emplace_back(row, col);
            }
  }
}

Matrix CoSimulationSSN::voltageFromSolution(const Matrix &solution) {
  const auto channels = static_cast<Eigen::Index>(mVoltageIndices.size());
  Matrix voltage = Matrix::Zero(channels, 1);
  for (UInt phase = 0; phase < mVoltageIndices.size(); ++phase) {
    const UInt row0 = mPhaseType == PhaseType::ABC ? matrixNodeIndex(0, phase)
                                                   : matrixNodeIndex(0);
    const UInt row1 = mPhaseType == PhaseType::ABC ? matrixNodeIndex(1, phase)
                                                   : matrixNodeIndex(1);
    if (terminalNotGrounded(1))
      voltage(phase, 0) += Math::realFromVectorElement(solution, row1);
    if (terminalNotGrounded(0))
      voltage(phase, 0) -= Math::realFromVectorElement(solution, row0);
  }
  return voltage;
}

Matrix CoSimulationSSN::currents(const Matrix &outputs) const {
  Matrix current = Matrix::Zero(mCurrentIndices.size(), 1);
  for (std::size_t phase = 0; phase < mCurrentIndices.size(); ++phase)
    current(phase, 0) = mSign * outputs(mCurrentIndices[phase], 0);
  return current;
}

Matrix CoSimulationSSN::inputsAt(const Matrix &voltage,
                                 double controlTime) const {
  Matrix values = **mInputs;
  for (std::size_t index = 0; index < mInputFunctions.size(); ++index) {
    if (!mControls[index].getPtr())
      continue;
    if (mInputFunctions[index]) {
      const double value = mInputFunctions[index](controlTime);
      if (!std::isfinite(value))
        throw std::runtime_error(
            "Co-Simulation control returned non-finite input");
      values(index, 0) = value;
    } else {
      values(index, 0) = **mControls[index];
    }
  }
  for (std::size_t phase = 0; phase < mVoltageIndices.size(); ++phase)
    values(mVoltageIndices[phase], 0) = voltage(phase, 0);
  return values;
}

Matrix CoSimulationSSN::voltageAtFraction(const Matrix &endVoltage,
                                          double fraction) const {
  if (mNewtonSettings.voltageInterpolation !=
          CoSimulationVoltageInterpolation::CubicHermite ||
      mAcceptedVoltageSlopeHistory.empty())
    return mStepStartVoltage + fraction * (endVoltage - mStepStartVoltage);

  const Matrix &startSlope = mAcceptedVoltageSlopeHistory.back();
  const Matrix endSlope =
      mAcceptedVoltageSlopeHistory.size() > 1
          ? 2 * startSlope - mAcceptedVoltageSlopeHistory
                                 [mAcceptedVoltageSlopeHistory.size() - 2]
          : startSlope;
  const double s2 = fraction * fraction;
  const double s3 = s2 * fraction;
  const double h00 = 2 * s3 - 3 * s2 + 1;
  const double h10 = s3 - 2 * s2 + fraction;
  const double h01 = -2 * s3 + 3 * s2;
  const double h11 = s3 - s2;
  return h00 * mStepStartVoltage + h10 * mTimeStep * startSlope +
         h01 * endVoltage + h11 * mTimeStep * endSlope;
}

CPS::Matrix CoSimulationSSN::extrapolatedVoltageAt(double time) const {
  if (mAcceptedVoltageHistory.empty())
    throw std::logic_error(
        "cubic extrapolation has no accepted voltage support");
  const Matrix &uK = mAcceptedVoltageHistory.back();
  const double tK = mAcceptedVoltageTimes.back();
  if (mAcceptedVoltageHistory.size() < 2 ||
      mAcceptedVoltageSlopeHistory.size() < 2)
    return uK + (time - tK) * mAcceptedVoltageSlopeHistory.back();

  const Matrix &uKm1 =
      mAcceptedVoltageHistory[mAcceptedVoltageHistory.size() - 2];
  const Matrix &duK = mAcceptedVoltageSlopeHistory.back();
  const Matrix &duKm1 =
      mAcceptedVoltageSlopeHistory[mAcceptedVoltageSlopeHistory.size() - 2];
  const double h = tK - mAcceptedVoltageTimes[mAcceptedVoltageTimes.size() - 2];
  const double tau = time - tK;
  const double tau2 = tau * tau;
  const Matrix c2 = (h * duK - uK + uKm1) / (h * h);
  const Matrix c3 = (h * (duK + duKm1) + 2 * uKm1 - 2 * uK) / (h * h * h);
  return uK + tau * duK + tau2 * c2 + tau2 * (tau + h) * c3;
}

Matrix CoSimulationSSN::voltageDerivativeAt(double time, const Matrix &voltage,
                                            const Matrix &current) const {
  if (mVoltageDerivativeFunction) {
    Matrix derivative = mVoltageDerivativeFunction(time, voltage, current);
    if (derivative.rows() != voltage.rows() || derivative.cols() != 1 ||
        !derivative.allFinite())
      throw std::runtime_error(
          "terminal-voltage derivative function returned invalid values");
    return derivative;
  }
  const auto count = mAcceptedVoltageHistory.size();
  if (count >= 3) {
    const Matrix &u1 = mAcceptedVoltageHistory[count - 1];
    const Matrix &u2 = mAcceptedVoltageHistory[count - 2];
    const Matrix &u3 = mAcceptedVoltageHistory[count - 3];
    return (11 * voltage - 18 * u1 + 9 * u2 - 2 * u3) / (6 * mTimeStep);
  }
  if (count >= 2) {
    const Matrix &u1 = mAcceptedVoltageHistory[count - 1];
    const Matrix &u2 = mAcceptedVoltageHistory[count - 2];
    return (3 * voltage - 4 * u1 + u2) / (2 * mTimeStep);
  }
  if (count == 1)
    return (voltage - mAcceptedVoltageHistory.back()) / mTimeStep;
  return Matrix::Zero(voltage.rows(), 1);
}

void CoSimulationSSN::recordAcceptedVoltage(const Matrix &voltage,
                                            const Matrix &current,
                                            double time) {
  if (mNewtonSettings.voltageInterpolation !=
      CoSimulationVoltageInterpolation::ImplicitCubicHermite)
    return;
  const Matrix slope = voltageDerivativeAt(time, voltage, current);
  if (!mAcceptedVoltageHistory.empty() &&
      std::abs(time - mAcceptedVoltageTimes.back()) <=
          1e-10 * std::max(1.0, std::abs(time))) {
    mAcceptedVoltageHistory.back() = voltage;
    mAcceptedVoltageSlopeHistory.back() = slope;
    return;
  }
  mAcceptedVoltageHistory.push_back(voltage);
  mAcceptedVoltageSlopeHistory.push_back(slope);
  mAcceptedVoltageTimes.push_back(time);
  while (mAcceptedVoltageSlopeHistory.size() > 5)
    mAcceptedVoltageSlopeHistory.pop_front();
  while (mAcceptedVoltageHistory.size() > 5)
    mAcceptedVoltageHistory.pop_front();
  while (mAcceptedVoltageTimes.size() > 5)
    mAcceptedVoltageTimes.pop_front();
}

Matrix CoSimulationSSN::replayAtVoltage(const Matrix &voltage) {
  if (!mRollbackStep)
    throw std::logic_error(
        "CS interval replay requested outside RollbackNewton");
  mModel->restoreCheckpoint();
  const double startTime = mCurrentTime - mTimeStep;
  const bool implicitCubic =
      mNewtonSettings.voltageInterpolation ==
      CoSimulationVoltageInterpolation::ImplicitCubicHermite;
  const auto voltageAtTime = [this, &voltage, startTime,
                              implicitCubic](double time) {
    if (implicitCubic)
      return extrapolatedVoltageAt(time);
    const double fraction =
        std::clamp((time - startTime) / mTimeStep, 0.0, 1.0);
    return voltageAtFraction(voltage, fraction);
  };
  const int voltageInputSubsteps = mNewtonSettings.voltageInputSubsteps;
  if ((mNewtonSettings.voltageInterpolation ==
           CoSimulationVoltageInterpolation::CubicHermite ||
       implicitCubic) &&
      mModel->supportsIntermediateInputUpdates()) {
    mTrialInputs = inputsAt(voltageAtTime(startTime), mControlTime);
    mModel->setInputs(mTrialInputs);
    mModel->doStepInterpolated(
        startTime, mTimeStep, [this, &voltage, startTime](double time) {
          const double fraction =
              std::clamp((time - startTime) / mTimeStep, 0.0, 1.0);
          const Matrix sampleVoltage =
              mNewtonSettings.voltageInterpolation ==
                      CoSimulationVoltageInterpolation::ImplicitCubicHermite
                  ? extrapolatedVoltageAt(time)
                  : voltageAtFraction(voltage, fraction);
          mTrialInputs =
              inputsAt(sampleVoltage, mControlTime + fraction * mTimeStep);
          return mTrialInputs;
        });
  } else {
    const double substep = mTimeStep / voltageInputSubsteps;
    for (int index = 0; index < voltageInputSubsteps; ++index) {
      const double fraction =
          (static_cast<double>(index) + 0.5) / voltageInputSubsteps;
      const Matrix sampleVoltage =
          voltageAtTime(startTime + fraction * mTimeStep);
      mTrialInputs =
          inputsAt(sampleVoltage, mControlTime + fraction * mTimeStep);
      mModel->setInputs(mTrialInputs);
      mModel->doStep(startTime + index * substep, substep);
    }
  }
  // The extrapolated input drives the FMU state over the macrostep. For an
  // implicit coupling, evaluate its endpoint output with the current network
  // iterate, as in y_{k+1} = C x_{k+1} + D y_{k+1} (Acosta et al., (9)).
  // This is what lets the rollback/Newton loop account for direct feedthrough.
  if (implicitCubic) {
    mTrialInputs = inputsAt(voltage, mControlTime + mTimeStep);
    mModel->setInputs(mTrialInputs);
  }
  mTrialOutputs = mModel->outputs();
  mTrialCurrent = currents(mTrialOutputs);
  if (!mTrialCurrent.allFinite())
    throw std::runtime_error("Co-Simulation returned non-finite current");
  return mTrialCurrent;
}

void CoSimulationSSN::prepareRollbackLinearization() {
  const Matrix linearizationVoltage = mTrialVoltage;
  const Matrix baseCurrent = replayAtVoltage(linearizationVoltage);
  mNortonConductance.setZero();
  for (Eigen::Index phase = 0; phase < linearizationVoltage.rows(); ++phase) {
    const double perturbation =
        mNewtonSettings.relativeJacobianPerturbation *
        std::max(1.0, std::abs(linearizationVoltage(phase, 0)));
    Matrix plus = linearizationVoltage, minus = linearizationVoltage;
    plus(phase, 0) += perturbation;
    minus(phase, 0) -= perturbation;
    mNortonConductance.col(phase) =
        (replayAtVoltage(plus) - replayAtVoltage(minus)) / (2 * perturbation);
  }
  // Leave the FMU at the base trial endpoint so the accepted state is ready
  // if this is the last nonlinear iteration.
  replayAtVoltage(linearizationVoltage);
  mNortonHistory = baseCurrent - mNortonConductance * linearizationVoltage;
  if (!mNortonConductance.allFinite() || !mNortonHistory.allFinite())
    throw std::runtime_error("Nonfinite Co-Simulation Norton linearization");
}

void CoSimulationSSN::mnaCompApplySystemMatrixStamp(SparseMatrixRow &matrix) {
  if (mCouplingMode != CoSimulationCouplingMode::RollbackNewton)
    return;
  MNAStampUtils::stampConductanceMatrix(
      mNortonConductance, matrix, matrixNodeIndex(0), matrixNodeIndex(1),
      terminalNotGrounded(0), terminalNotGrounded(1), mSLog);
}

void CoSimulationSSN::mnaCompApplyRightSideVectorStamp(Matrix &vector) {
  const Matrix &current =
      mCouplingMode == CoSimulationCouplingMode::RollbackNewton
          ? mNortonHistory
          : **mIntfCurrent;
  for (UInt channel = 0; channel < mVoltageIndices.size(); ++channel) {
    const UInt row0 = mPhaseType == PhaseType::ABC ? matrixNodeIndex(0, channel)
                                                   : matrixNodeIndex(0);
    const UInt row1 = mPhaseType == PhaseType::ABC ? matrixNodeIndex(1, channel)
                                                   : matrixNodeIndex(1);
    if (terminalNotGrounded(0))
      Math::setVectorElement(vector, row0, current(channel, 0));
    if (terminalNotGrounded(1))
      Math::setVectorElement(vector, row1, -current(channel, 0));
  }
}

void CoSimulationSSN::updateTerminalVoltage(const Matrix &solution) {
  const auto channels = static_cast<Eigen::Index>(mVoltageIndices.size());
  **mIntfVoltage = Matrix::Zero(channels, 1);
  for (UInt channel = 0; channel < mVoltageIndices.size(); ++channel) {
    const UInt row0 = mPhaseType == PhaseType::ABC ? matrixNodeIndex(0, channel)
                                                   : matrixNodeIndex(0);
    const UInt row1 = mPhaseType == PhaseType::ABC ? matrixNodeIndex(1, channel)
                                                   : matrixNodeIndex(1);
    if (terminalNotGrounded(1))
      (**mIntfVoltage)(channel, 0) =
          Math::realFromVectorElement(solution, row1);
    if (terminalNotGrounded(0))
      (**mIntfVoltage)(channel, 0) -=
          Math::realFromVectorElement(solution, row0);
  }
}

void CoSimulationSSN::mnaCompUpdateVoltage(const Matrix &solution) {
  updateTerminalVoltage(solution);
}

void CoSimulationSSN::mnaCompPreStep(Real time, Int) {
  if (!std::isfinite(time) || time < -1e-12)
    throw std::invalid_argument("Co-Simulation received an invalid DPsim time");
  mCurrentTime = std::max(0.0, time);
  mIterations = 0;
  mCurrentResidual = 0;
  if (mCouplingMode == CoSimulationCouplingMode::RollbackNewton) {
    mRollbackStep = false;
    mStepStartVoltage = **mIntfVoltage;
    mTrialVoltage = mStepStartVoltage;
    mControlTime = std::max(0.0, mCurrentTime - mTimeStep);
    if (mCurrentTime <= 1e-12 && mAcceptedVoltageHistory.empty())
      recordAcceptedVoltage(mStepStartVoltage, **mIntfCurrent, 0.0);
    const double intervalStart = mControlTime;
    if (std::binary_search(mVoltageDiscontinuities.begin(),
                           mVoltageDiscontinuities.end(), intervalStart)) {
      mAcceptedVoltageHistory.clear();
      mAcceptedVoltageSlopeHistory.clear();
      mAcceptedVoltageTimes.clear();
      recordAcceptedVoltage(mStepStartVoltage, **mIntfCurrent, intervalStart);
    }
    if (mCurrentTime <= 1e-12) {
      mTrialInputs = inputsAt(mTrialVoltage, mCurrentTime);
      mModel->setInputs(mTrialInputs);
      **mInputs = mTrialInputs;
      mTrialOutputs = mModel->outputs();
      mTrialCurrent = currents(mTrialOutputs);
      mNortonConductance.setZero();
      mNortonHistory = mTrialCurrent;
      **mInternalStepAttribute = 0;
    } else {
      const double startTime = mCurrentTime - mTimeStep;
      if (std::abs(startTime - mModel->time()) >
          1e-10 * std::max(1.0, std::abs(startTime)))
        throw std::runtime_error("Co-Simulation time grid diverged from the "
                                 "DPsim communication grid");
      mModel->saveCheckpoint();
      mRollbackStep = true;
      prepareRollbackLinearization();
      **mInternalStepAttribute = 1;
    }
    **mRightVector = Matrix::Zero((**mRightVector).rows(), 1);
    mnaCompApplyRightSideVectorStamp(**mRightVector);
    return;
  }
  const double communicationTime = std::max(0.0, time);
  const double inputTime =
      time > 1e-12 ? std::max(0.0, time - mTimeStep) : communicationTime;
  Matrix values = **mInputs;
  for (std::size_t index = 0; index < mInputFunctions.size(); ++index) {
    if (mControls[index].getPtr()) {
      if (mInputFunctions[index]) {
        const double value = mInputFunctions[index](inputTime);
        if (!std::isfinite(value))
          throw std::runtime_error(
              "Co-Simulation control returned non-finite input");
        values(index, 0) = value;
      } else {
        values(index, 0) = **mControls[index];
      }
    }
  }
  for (std::size_t phase = 0; phase < mVoltageIndices.size(); ++phase)
    values(mVoltageIndices[phase], 0) = (**mIntfVoltage)(phase, 0);

  // The first DPsim solve is the initialized t=0 point. Each later pre-step
  // advances the FMU over the preceding interval with the last accepted PCC
  // voltage held constant; the completed output current is stamped now.
  if (time > 1e-12) {
    const double startTime = time - mTimeStep;
    if (std::abs(startTime - mModel->time()) >
        1e-10 * std::max(1.0, std::abs(startTime)))
      throw std::runtime_error(
          "Co-Simulation time grid diverged from the DPsim communication grid");
    mModel->setInputs(values);
    mModel->doStep(startTime, mTimeStep);
    **mOutputs = mModel->outputs();
    **mInputs = values;
    for (std::size_t phase = 0; phase < mCurrentIndices.size(); ++phase)
      (**mIntfCurrent)(phase, 0) =
          mSign * (**mOutputs)(mCurrentIndices[phase], 0);
    **mStepAttribute += 1;
    **mInternalStepAttribute = 1;
  } else {
    mModel->setInputs(values);
    **mInputs = values;
    **mInternalStepAttribute = 0;
  }
  **mRightVector = Matrix::Zero((**mRightVector).rows(), 1);
  mnaCompApplyRightSideVectorStamp(**mRightVector);
}

void CoSimulationSSN::mnaCompPostStep(Real, Int,
                                      Attribute<Matrix>::Ptr &solution) {
  if (mRollbackStep) {
    if (mCurrentResidual > 1)
      throw std::runtime_error(
          "Co-Simulation Newton post-step reached before current convergence");
    mModel->discardCheckpoint();
    **mInputs = mTrialInputs;
    **mOutputs = mTrialOutputs;
    **mIntfVoltage = mTrialVoltage;
    **mIntfCurrent = mTrialCurrent;
    **mStepAttribute += 1;
    **mInternalStepAttribute = 1;
    **mIterationAttribute = static_cast<Real>(mIterations);
    **mResidualAttribute = mCurrentResidual;
    recordAcceptedVoltage(**mIntfVoltage, **mIntfCurrent, mCurrentTime);
    mRollbackStep = false;
    return;
  }
  updateTerminalVoltage(**solution);
  recordAcceptedVoltage(**mIntfVoltage, **mIntfCurrent, mCurrentTime);
}

bool CoSimulationSSN::mnaCheckNonlinearConvergence(const Matrix &solution) {
  if (!mRollbackStep)
    return true;
  ++mIterations;
  mTrialVoltage = voltageFromSolution(solution);
  const Matrix actual = replayAtVoltage(mTrialVoltage);
  const Matrix predicted = mNortonConductance * mTrialVoltage + mNortonHistory;
  mCurrentResidual = 0;
  for (Eigen::Index phase = 0; phase < actual.rows(); ++phase) {
    const double scale = mNewtonSettings.absoluteCurrentTolerance +
                         mNewtonSettings.relativeCurrentTolerance *
                             std::max({1.0, std::abs(actual(phase, 0)),
                                       std::abs(predicted(phase, 0))});
    mCurrentResidual =
        std::max(mCurrentResidual,
                 std::abs(actual(phase, 0) - predicted(phase, 0)) / scale);
  }
  if (!std::isfinite(mCurrentResidual))
    throw std::runtime_error("Nonfinite Co-Simulation Newton residual");
  if (mCurrentResidual <= 1)
    return true;
  if (mNewtonSettings.maxIterations > 0 &&
      mIterations >= mNewtonSettings.maxIterations)
    throw std::runtime_error(
        "Co-Simulation Newton convergence limit at t=" +
        std::to_string(mCurrentTime) +
        " (current residual=" + std::to_string(mCurrentResidual) + ")");
  return false;
}

void CoSimulationSSN::mnaPrepareNonlinearIteration() {
  if (!mRollbackStep)
    return;
  prepareRollbackLinearization();
  **mRightVector = Matrix::Zero((**mRightVector).rows(), 1);
  mnaCompApplyRightSideVectorStamp(**mRightVector);
}

void CoSimulationSSN::mnaCompAddPreStepDependencies(
    AttributeBase::List &previous, AttributeBase::List &dependencies,
    AttributeBase::List &modified) {
  previous.push_back(mIntfVoltage);
  for (const auto &control : mControls)
    if (control.getPtr())
      dependencies.push_back(control);
  modified.push_back(mRightVector);
  modified.push_back(mInputs);
  modified.push_back(mOutputs);
  modified.push_back(mIntfCurrent);
  modified.push_back(mStepAttribute);
  modified.push_back(mInternalStepAttribute);
  modified.push_back(mIterationAttribute);
  modified.push_back(mResidualAttribute);
}

void CoSimulationSSN::mnaCompAddPostStepDependencies(
    AttributeBase::List &, AttributeBase::List &dependencies,
    AttributeBase::List &modified, Attribute<Matrix>::Ptr &solution) {
  dependencies.push_back(solution);
  modified.push_back(mIntfVoltage);
}

} // namespace DPsim::FMI
