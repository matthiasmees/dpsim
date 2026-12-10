// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0

#include <dpsim-models/DP/DP_MixedPhaseVTypeVariableSSNComp.h>
#include <dpsim-models/MathUtils.h>

#include <algorithm>
#include <stdexcept>
#include <vector>

using namespace CPS;

namespace {
Int channelsFor(const DP::MixedPhaseVTypeVariableSSNComp::PortLayout &layout) {
  if (layout.empty())
    throw std::invalid_argument("A mixed-phase SSN component needs terminals.");
  Int count = 0;
  for (PhaseType phaseType : layout) {
    if (phaseType == PhaseType::ABC)
      count += 3;
    else if (phaseType == PhaseType::DC || phaseType == PhaseType::Single ||
             phaseType == PhaseType::A || phaseType == PhaseType::B ||
             phaseType == PhaseType::C)
      ++count;
    else
      throw std::invalid_argument("Unsupported mixed-phase SSN terminal type.");
  }
  return count;
}

std::vector<PhaseType>
channelPhases(const DP::MixedPhaseVTypeVariableSSNComp::PortLayout &layout) {
  std::vector<PhaseType> phases;
  phases.reserve(static_cast<std::size_t>(channelsFor(layout)));
  for (PhaseType phaseType : layout) {
    if (phaseType == PhaseType::ABC) {
      phases.push_back(PhaseType::A);
      phases.push_back(PhaseType::B);
      phases.push_back(PhaseType::C);
    } else {
      phases.push_back(phaseType);
    }
  }
  return phases;
}

std::vector<UInt>
channelTerminals(const DP::MixedPhaseVTypeVariableSSNComp::PortLayout &layout) {
  std::vector<UInt> terminals;
  terminals.reserve(static_cast<std::size_t>(channelsFor(layout)));
  for (UInt terminal = 0; terminal < layout.size(); ++terminal) {
    const Int count = layout[terminal] == PhaseType::ABC ? 3 : 1;
    for (Int phase = 0; phase < count; ++phase)
      terminals.push_back(terminal);
  }
  return terminals;
}
} // namespace

DP::MixedPhaseVTypeVariableSSNComp::MixedPhaseVTypeVariableSSNComp(
    String uid, String name, const PortLayout &portLayout, Int realStateCount,
    Int complexStateCount, Logger::Level logLevel)
    : MNASimPowerComp<Complex>(uid, name, true, true, logLevel),
      mRealStateCount(realStateCount), mComplexStateCount(complexStateCount),
      mChannelCount(channelsFor(portLayout)), mPortLayout(portLayout),
      mX(mAttributes->create<Matrix>("x")),
      mW(Matrix::Zero(2 * mChannelCount, 2 * mChannelCount)),
      mYHist(MatrixComp::Zero(mChannelCount, 1)) {
  if (realStateCount < 0 || complexStateCount < 0)
    throw std::invalid_argument(
        "Mixed-phase SSN state counts cannot be negative.");
  mPhaseType = portLayout.front();
  setTerminalNumber(static_cast<UInt>(portLayout.size()));
  **mIntfVoltage = MatrixComp::Zero(mChannelCount, 1);
  **mIntfCurrent = MatrixComp::Zero(mChannelCount, 1);
  **mX = Matrix::Zero(stateSize(), 1);
}

Int DP::MixedPhaseVTypeVariableSSNComp::stateSize() const {
  return mRealStateCount + 2 * mComplexStateCount;
}

UInt DP::MixedPhaseVTypeVariableSSNComp::getStateCount() const {
  return static_cast<UInt>(stateSize());
}

Matrix
DP::MixedPhaseVTypeVariableSSNComp::packPorts(const MatrixComp &values) const {
  if (values.rows() != mChannelCount || values.cols() != 1)
    throw std::invalid_argument(
        "Mixed-phase SSN port vector has invalid size.");
  Matrix packed = Matrix::Zero(2 * mChannelCount, 1);
  for (Int channel = 0; channel < mChannelCount; ++channel) {
    packed(2 * channel, 0) = values(channel, 0).real();
    packed(2 * channel + 1, 0) = values(channel, 0).imag();
  }
  return packed;
}

MatrixComp
DP::MixedPhaseVTypeVariableSSNComp::unpackPorts(const Matrix &values) const {
  if (values.rows() != 2 * mChannelCount || values.cols() != 1)
    throw std::invalid_argument(
        "Mixed-phase SSN packed vector has invalid size.");
  MatrixComp unpacked(mChannelCount, 1);
  for (Int channel = 0; channel < mChannelCount; ++channel)
    unpacked(channel, 0) =
        Complex(values(2 * channel, 0), values(2 * channel + 1, 0));
  return unpacked;
}

Attribute<MatrixComp>::Ptr
DP::MixedPhaseVTypeVariableSSNComp::inputAttribute() const {
  return mIntfVoltage;
}

Attribute<MatrixComp>::Ptr
DP::MixedPhaseVTypeVariableSSNComp::outputAttribute() const {
  return mIntfCurrent;
}

MatrixComp
DP::MixedPhaseVTypeVariableSSNComp::buildInitialInputFromNodes(Real) {
  MatrixComp initial = MatrixComp::Zero(mChannelCount, 1);
  const std::vector<PhaseType> phases = channelPhases(mPortLayout);
  const std::vector<UInt> terminals = channelTerminals(mPortLayout);
  Int channel = 0;
  for (UInt terminal = 0; terminal < mPortLayout.size(); ++terminal) {
    if (node(terminal)->isGround()) {
      channel += mPortLayout[terminal] == PhaseType::ABC ? 3 : 1;
      continue;
    }
    const bool threePhase = mPortLayout[terminal] == PhaseType::ABC;
    const Real scale = threePhase ? RMS3PH_TO_PEAK1PH : 1.0;
    while (channel < mChannelCount && terminals[channel] == terminal) {
      initial(channel, 0) =
          scale * node(terminal)->initialSingleVoltage(phases[channel]);
      ++channel;
    }
  }
  return initial;
}

void DP::MixedPhaseVTypeVariableSSNComp::setParameters(const Matrix &A,
                                                       const Matrix &B,
                                                       const Matrix &C,
                                                       const Matrix &D) {
  setParameters(A, B, C, D, Matrix::Zero(A.rows(), 1),
                Matrix::Zero(2 * mChannelCount, 1));
}

void DP::MixedPhaseVTypeVariableSSNComp::setParameters(
    const Matrix &A, const Matrix &B, const Matrix &C, const Matrix &D,
    const Matrix &E, const Matrix &F) {
  const Int n = stateSize();
  const Int packedChannels = 2 * mChannelCount;
  if (A.rows() != n || A.cols() != n || B.rows() != n ||
      B.cols() != packedChannels || C.rows() != packedChannels ||
      C.cols() != n || D.rows() != packedChannels ||
      D.cols() != packedChannels || E.rows() != n || E.cols() != 1 ||
      F.rows() != packedChannels || F.cols() != 1)
    throw std::invalid_argument(
        "Mixed-phase SSN state-space matrix dimensions are inconsistent "
        "with the port layout and state counts.");
  if (!A.allFinite() || !B.allFinite() || !C.allFinite() || !D.allFinite() ||
      !E.allFinite() || !F.allFinite())
    throw std::invalid_argument("Mixed-phase SSN matrices must be finite.");

  mA = A;
  mB = B;
  mC = C;
  mD = D;
  mE = E;
  mF = F;
  mdA = Matrix::Zero(n, n);
  mdB = Matrix::Zero(n, packedChannels);
  mdE = Matrix::Zero(n, 1);
  mW = Matrix::Zero(packedChannels, packedChannels);
  mYHist = MatrixComp::Zero(mChannelCount, 1);
  **mX = Matrix::Zero(n, 1);
  mParametersSet = true;
}

void DP::MixedPhaseVTypeVariableSSNComp::recomputeDiscreteModel() {
  Math::calculateStateSpaceTrapezoidalMatrices(carrierShiftedStateMatrix(), mB,
                                               mE, mTimeStep, mdA, mdB, mdE);
  mW = mC * mdB + mD;
}

Matrix DP::MixedPhaseVTypeVariableSSNComp::carrierShiftedStateMatrix() const {
  Matrix shifted = mA;
  // The packed state is [real states, complex-state Re/Im pairs]. In the
  // dynamic-phasor frame, each complex envelope has xdot -= j*omega*x;
  // scalar control/DC states remain in the stationary frame.
  for (Int state = 0; state < mComplexStateCount; ++state) {
    const Int realIndex = mRealStateCount + 2 * state;
    const Int imagIndex = realIndex + 1;
    shifted(realIndex, imagIndex) += mOmega;
    shifted(imagIndex, realIndex) -= mOmega;
  }
  return shifted;
}

void DP::MixedPhaseVTypeVariableSSNComp::validatePortLayout() {
  for (UInt terminal = 0; terminal < mPortLayout.size(); ++terminal) {
    if (node(terminal)->isGround())
      continue;
    const PhaseType actual = node(terminal)->phaseType();
    if (actual != mPortLayout[terminal])
      throw std::invalid_argument(
          "Mixed-phase SSN terminal " + std::to_string(terminal) +
          " requires phase type " +
          std::to_string(static_cast<int>(mPortLayout[terminal])) +
          " but is connected to " + std::to_string(static_cast<int>(actual)) +
          ".");
  }
}

Matrix DP::MixedPhaseVTypeVariableSSNComp::calculateHistoryVectorReal() const {
  return mC * (mdA * (**mX) + mdB * packPorts(**mIntfVoltage) + mdE) + mF;
}

void DP::MixedPhaseVTypeVariableSSNComp::updateState(const MatrixComp &uOld,
                                                     const MatrixComp &uNew) {
  **mX = mdA * (**mX) + mdB * (packPorts(uNew) + packPorts(uOld)) + mdE;
}

void DP::MixedPhaseVTypeVariableSSNComp::updateStateSpaceModel() {
  mParameterChanged = updateComponentParameters();
  if (mParameterChanged)
    recomputeDiscreteModel();
}

void DP::MixedPhaseVTypeVariableSSNComp::updateLogAttributes(
    const Matrix &) const {}

Bool DP::MixedPhaseVTypeVariableSSNComp::hasParameterChanged() {
  return mParameterChanged;
}

void DP::MixedPhaseVTypeVariableSSNComp::initializeFromNodesAndTerminals(
    Real frequency) {
  if (!mParametersSet)
    throw std::logic_error(
        "setParameters() must be called before initialization.");
  if (mRealStateCount != 0)
    throw std::logic_error(
        "Mixed-phase components with real states must provide an explicit "
        "operating-point initializer.");

  validatePortLayout();
  mOmega = 2.0 * M_PI * frequency;

  **mIntfVoltage = buildInitialInputFromNodes(frequency);
  **mX = Matrix::Zero(stateSize(), 1);
  const Matrix u = packPorts(**mIntfVoltage);
  for (Int iteration = 0; iteration < 10 && stateSize() > 0; ++iteration) {
    const Matrix previous = **mX;
    updateComponentParameters();
    const Matrix solution =
        carrierShiftedStateMatrix().fullPivLu().solve(-(mB * u + mE));
    if (!solution.allFinite())
      throw std::runtime_error("Mixed-phase SSN initial state is non-finite.");
    **mX = solution;
    if ((**mX).isApprox(previous, 1e-9))
      break;
  }
  updateComponentParameters();
  **mIntfCurrent = unpackPorts(mC * (**mX) + mD * u + mF);
  mParameterChanged = false;
}

void DP::MixedPhaseVTypeVariableSSNComp::mnaCompInitialize(
    Real omega, Real timeStep, Attribute<Matrix>::Ptr) {
  if (!mParametersSet)
    throw std::logic_error(
        "setParameters() must be called before MNA initialization.");
  mTimeStep = timeStep;
  mOmega = omega;
  updateMatrixNodeIndices();
  updateComponentParameters();
  recomputeDiscreteModel();
  mYHist = unpackPorts(calculateHistoryVectorReal());
}

void DP::MixedPhaseVTypeVariableSSNComp::mnaCompAddPreStepDependencies(
    AttributeBase::List &prevStepDependencies, AttributeBase::List &,
    AttributeBase::List &modifiedAttributes) {
  modifiedAttributes.push_back(mRightVector);
  prevStepDependencies.push_back(mX);
  prevStepDependencies.push_back(mIntfVoltage);
}

void DP::MixedPhaseVTypeVariableSSNComp::mnaCompPreStep(Real, Int) {
  (**mRightVector).setZero();
  updateStateSpaceModel();
  mYHist = unpackPorts(calculateHistoryVectorReal());
  mnaCompApplyRightSideVectorStamp(**mRightVector);
}

void DP::MixedPhaseVTypeVariableSSNComp::mnaCompAddPostStepDependencies(
    AttributeBase::List &, AttributeBase::List &attributeDependencies,
    AttributeBase::List &modifiedAttributes,
    Attribute<Matrix>::Ptr &leftVector) {
  attributeDependencies.push_back(leftVector);
  modifiedAttributes.push_back(mIntfVoltage);
  modifiedAttributes.push_back(mIntfCurrent);
  modifiedAttributes.push_back(mX);
}

void DP::MixedPhaseVTypeVariableSSNComp::mnaCompApplySystemMatrixStamp(
    SparseMatrixRow &systemMatrix) {
  const std::vector<PhaseType> phases = channelPhases(mPortLayout);
  const std::vector<UInt> terminals = channelTerminals(mPortLayout);
  for (Int row = 0; row < mChannelCount; ++row) {
    if (!terminalNotGrounded(terminals[row]))
      continue;
    for (Int col = 0; col < mChannelCount; ++col) {
      if (!terminalNotGrounded(terminals[col]))
        continue;
      const UInt rowPhase = phases[row] == PhaseType::B   ? 1
                            : phases[row] == PhaseType::C ? 2
                                                          : 0;
      const UInt colPhase = phases[col] == PhaseType::B   ? 1
                            : phases[col] == PhaseType::C ? 2
                                                          : 0;
      // Unlike an ordinary complex admittance, an AC/DC converter can have
      // real-linear (Re/Im coupled) small-signal terms. Stamp its full 2x2
      // real block so that DP's doubled real MNA system retains those terms.
      const Matrix block = mW.block(2 * row, 2 * col, 2, 2);
      Math::addToMatrixElement(
          systemMatrix, matrixNodeIndex(terminals[row], rowPhase),
          matrixNodeIndex(terminals[col], colPhase), block);
    }
  }
}

void DP::MixedPhaseVTypeVariableSSNComp::mnaCompApplyRightSideVectorStamp(
    Matrix &rightVector) {
  const std::vector<PhaseType> phases = channelPhases(mPortLayout);
  const std::vector<UInt> terminals = channelTerminals(mPortLayout);
  for (Int channel = 0; channel < mChannelCount; ++channel)
    if (terminalNotGrounded(terminals[channel])) {
      const UInt phase = phases[channel] == PhaseType::B   ? 1
                         : phases[channel] == PhaseType::C ? 2
                                                           : 0;
      Math::addToVectorElement(rightVector,
                               matrixNodeIndex(terminals[channel], phase),
                               -mYHist(channel, 0));
    }
}

void DP::MixedPhaseVTypeVariableSSNComp::mnaCompUpdateVoltage(
    const Matrix &leftVector) {
  const std::vector<PhaseType> phases = channelPhases(mPortLayout);
  const std::vector<UInt> terminals = channelTerminals(mPortLayout);
  **mIntfVoltage = MatrixComp::Zero(mChannelCount, 1);
  for (Int channel = 0; channel < mChannelCount; ++channel)
    if (terminalNotGrounded(terminals[channel])) {
      const UInt phase = phases[channel] == PhaseType::B   ? 1
                         : phases[channel] == PhaseType::C ? 2
                                                           : 0;
      (**mIntfVoltage)(channel, 0) = Math::complexFromVectorElement(
          leftVector, matrixNodeIndex(terminals[channel], phase));
    }
}

void DP::MixedPhaseVTypeVariableSSNComp::mnaCompUpdateCurrent(const Matrix &) {
  **mIntfCurrent = unpackPorts(mW * packPorts(**mIntfVoltage)) + mYHist;
}

void DP::MixedPhaseVTypeVariableSSNComp::mnaCompPostStep(
    Real, Int, Attribute<Matrix>::Ptr &leftVector) {
  const MatrixComp previous = **mIntfVoltage;
  mnaCompUpdateVoltage(**leftVector);
  mnaCompUpdateCurrent(**leftVector);
  updateState(previous, **mIntfVoltage);
  updateLogAttributes(packPorts(**mIntfVoltage));
}
