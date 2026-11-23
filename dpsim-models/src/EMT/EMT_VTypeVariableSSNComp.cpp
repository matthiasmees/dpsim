// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0

#include <dpsim-models/EMT/EMT_VTypeVariableSSNComp.h>

#include <chrono>

using namespace CPS;

EMT::VTypeVariableSSNComp::VTypeVariableSSNComp(String uid, String name,
                                                Int inputSize, Int outputSize,
                                                Logger::Level logLevel)
    : VTypeSSNComp(uid, name, inputSize, outputSize, logLevel),
      mParameterChanged(false), mE(Matrix::Zero(0, 1)), mdE(Matrix::Zero(0, 1)),
      mF(Matrix::Zero(outputSize, 1)) {}

void EMT::VTypeVariableSSNComp::calculateHistoryVector(Matrix &history) const {
  const Bool profile = SSNComp::isSsnProfilingEnabled();
  const auto start = profile ? std::chrono::steady_clock::now()
                             : std::chrono::steady_clock::time_point{};
  mHistoryState.setZero();
  mHistoryState.noalias() += mdA * stateValue();
  mHistoryState.noalias() += mdB * inputValue();
  mHistoryState += mdE;
  history.setZero();
  history.noalias() += mC * mHistoryState;
  history += mF;
  if (profile) {
    mProfileMatVecNanoseconds += static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now() - start)
            .count());
    ++mProfileMatVecCalls;
  }
}

MatrixComp EMT::VTypeVariableSSNComp::calculateSteadyStateStateFromInput(
    const MatrixComp &u, Real frequency) const {
  const Real omega = 2.0 * PI * frequency;
  MatrixComp h =
      Complex(0.0, omega) * MatrixComp::Identity(mA.rows(), mA.cols()) -
      mA.cast<Complex>();

  return h.inverse() * (mB.cast<Complex>() * u + mE.cast<Complex>());
}

MatrixComp EMT::VTypeVariableSSNComp::calculateSteadyStateOutputFromInput(
    const MatrixComp &x, const MatrixComp &u) const {
  return mC.cast<Complex>() * x + mD.cast<Complex>() * u + mF.cast<Complex>();
}

void EMT::VTypeVariableSSNComp::updateState(const Matrix &uOld,
                                            const Matrix &uNew) {
  const Bool profile = SSNComp::isSsnProfilingEnabled();
  mUpdateInput = uNew;
  mUpdateInput += uOld;
  const auto start = profile ? std::chrono::steady_clock::now()
                             : std::chrono::steady_clock::time_point{};
  mHistoryState.setZero();
  mHistoryState.noalias() += mdA * mX->get();
  mHistoryState.noalias() += mdB * mUpdateInput;
  mHistoryState += mdE;
  if (profile) {
    mProfileMatVecNanoseconds += static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now() - start)
            .count());
    ++mProfileMatVecCalls;
  }
  mX->get() = mHistoryState;
}

void EMT::VTypeVariableSSNComp::recomputeDiscreteModel() {
  const Eigen::Index states = mA.rows();
  const Eigen::Index inputs = mB.cols();
  const Eigen::Index offsets = mE.cols();
  const Real halfTimeStep = mTimeStep / 2.0;

  // The three-phase GFL uses a fixed 14-state, 3-input model. Keeping this
  // small factorization in compile-time-sized Eigen objects avoids dynamic
  // matrix dispatch and heap-backed LU workspaces in its per-step update.
  if (states == 14 && inputs == 3 && offsets == 1) {
    using FixedF2 = Eigen::Matrix<Real, 14, 14>;
    using FixedRhs = Eigen::Matrix<Real, 14, 18>;

    FixedF2 f2;
    f2.noalias() = -halfTimeStep * mA;
    f2.diagonal().array() += 1.0;

    FixedRhs rhs;
    rhs.leftCols<14>().noalias() = halfTimeStep * mA;
    rhs.leftCols<14>().diagonal().array() += 1.0;
    rhs.middleCols<3>(14).noalias() = halfTimeStep * mB;
    rhs.rightCols<1>().noalias() = mTimeStep * mE;

    Eigen::PartialPivLU<FixedF2> lu(f2);
    const FixedRhs solution = lu.solve(rhs);
    mdA = solution.leftCols<14>();
    mdB = solution.middleCols<3>(14);
    mdE = solution.rightCols<1>();
    mW.noalias() = mC * mdB;
    mW += mD;
    return;
  }

  mTrapezoidalF2.resize(states, states);
  mTrapezoidalF2.noalias() = -halfTimeStep * mA;
  mTrapezoidalF2.diagonal().array() += 1.0;

  mTrapezoidalRhs.resize(states, states + inputs + offsets);
  mTrapezoidalRhs.leftCols(states).noalias() = halfTimeStep * mA;
  mTrapezoidalRhs.leftCols(states).diagonal().array() += 1.0;
  mTrapezoidalRhs.middleCols(states, inputs).noalias() = halfTimeStep * mB;
  mTrapezoidalRhs.rightCols(offsets).noalias() = mTimeStep * mE;

  mTrapezoidalLu.compute(mTrapezoidalF2);
  mTrapezoidalSolution.resize(states, states + inputs + offsets);
  mTrapezoidalSolution.noalias() = mTrapezoidalLu.solve(mTrapezoidalRhs);

  mdA = mTrapezoidalSolution.leftCols(states);
  mdB = mTrapezoidalSolution.middleCols(states, inputs);
  mdE = mTrapezoidalSolution.rightCols(offsets);

  mW.noalias() = mC * mdB;
  mW += mD;
}

const Matrix &EMT::VTypeVariableSSNComp::stateOffset() const { return mE; }

const Matrix &EMT::VTypeVariableSSNComp::outputOffset() const { return mF; }

void EMT::VTypeVariableSSNComp::setStateOffset(const Matrix &E) {
  if (E.rows() != mA.rows() || E.cols() != 1)
    throw std::invalid_argument("State offset vector has invalid dimensions.");

  mE = E;
}

void EMT::VTypeVariableSSNComp::setOutputOffset(const Matrix &F) {
  if (F.rows() != mF.rows() || F.cols() != 1)
    throw std::invalid_argument("Output offset vector has invalid dimensions.");

  mF = F;
}

void EMT::VTypeVariableSSNComp::setParameters(const Matrix &A, const Matrix &B,
                                              const Matrix &C,
                                              const Matrix &D) {
  setParameters(A, B, C, D, Matrix::Zero(A.rows(), 1),
                Matrix::Zero(C.rows(), 1));
}

void EMT::VTypeVariableSSNComp::setParameters(const Matrix &A, const Matrix &B,
                                              const Matrix &C, const Matrix &D,
                                              const Matrix &E) {
  setParameters(A, B, C, D, E, Matrix::Zero(C.rows(), 1));
}

void EMT::VTypeVariableSSNComp::setParameters(const Matrix &A, const Matrix &B,
                                              const Matrix &C, const Matrix &D,
                                              const Matrix &E,
                                              const Matrix &F) {
  SSNComp::setParameters(A, B, C, D);
  setStateOffset(E);
  setOutputOffset(F);
  mdE = Matrix::Zero(mE.rows(), 1);
  mUpdateInput.resize(B.cols(), 1);
}

void EMT::VTypeVariableSSNComp::updateStateSpaceModel() {
  const Bool profile = SSNComp::isSsnProfilingEnabled();
  const auto modelUpdateStart = profile
                                    ? std::chrono::steady_clock::now()
                                    : std::chrono::steady_clock::time_point{};
  mParameterChanged = updateComponentParameters();
  if (profile) {
    mProfileModelUpdateNanoseconds += static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now() - modelUpdateStart)
            .count());
    ++mProfileModelUpdateCalls;
  }

  if (mParameterChanged) {
    const auto discretizationStart =
        profile ? std::chrono::steady_clock::now()
                : std::chrono::steady_clock::time_point{};
    recomputeDiscreteModel();
    if (profile) {
      mProfileDiscretizationNanoseconds += static_cast<std::uint64_t>(
          std::chrono::duration_cast<std::chrono::nanoseconds>(
              std::chrono::steady_clock::now() - discretizationStart)
              .count());
      ++mProfileDiscretizationCalls;
    }
  }
}

Bool EMT::VTypeVariableSSNComp::hasParameterChanged() {
  return mParameterChanged;
}

void EMT::VTypeVariableSSNComp::mnaWriteProfile(std::ostream &profile) const {
  SSNComp::mnaWriteProfile(profile);
  profile << "ssn_model_update_ns,0,0,0,0," << mProfileModelUpdateNanoseconds
          << '\n';
  profile << "ssn_model_update_calls,0,0,0,0," << mProfileModelUpdateCalls
          << '\n';
  profile << "ssn_discretization_ns,0,0,0,0,"
          << mProfileDiscretizationNanoseconds << '\n';
  profile << "ssn_discretization_calls,0,0,0,0," << mProfileDiscretizationCalls
          << '\n';
  profile << "ssn_matvec_ns,0,0,0,0," << mProfileMatVecNanoseconds << '\n';
  profile << "ssn_matvec_calls,0,0,0,0," << mProfileMatVecCalls << '\n';
}

void EMT::VTypeVariableSSNComp::initializeFromNodesAndTerminals(
    Real frequency) {
  if (!mParametersSet)
    throw std::logic_error("setParameters() must be called before "
                           "initializeFromNodesAndTerminals().");

  const MatrixComp uInit = buildInitialInputFromNodes(frequency);

  *mIntfVoltageValue = uInit.real();
  mX->get() = Matrix::Zero(mX->get().rows(), 1);

  SPDLOG_LOGGER_INFO(mSLog,
                     "\n--- Initialization from nodes and terminals ---");

  // Fixed-point initialization for operating-point-dependent SSN models.
  // The initial input is reconstructed from terminal quantities, then the
  // component parameters are updated from the current state estimate and the
  // steady-state state is recomputed. This is repeated until the state no
  // longer changes noticeably or until the iteration limit is reached.
  Bool converged = false;

  for (Int iter = 0; iter < mInitializationMaxIterations; ++iter) {
    const Matrix xPrev = mX->get();

    updateComponentParameters();

    const MatrixComp xInit =
        calculateSteadyStateStateFromInput(uInit, frequency);
    mX->get() = xInit.real();

    if (mX->get().isApprox(xPrev, mInitializationTolerance)) {
      converged = true;
      break;
    }
  }

  if (!converged) {
    SPDLOG_LOGGER_WARN(
        mSLog,
        "Fixed-point initialization did not converge within {} iterations.",
        mInitializationMaxIterations);
  }

  // Ensure the local model corresponds to the final initialized state.
  updateComponentParameters();

  const MatrixComp xInit = mX->get().cast<Complex>();
  const MatrixComp yInit = calculateSteadyStateOutputFromInput(xInit, uInit);

  *mIntfCurrentValue = yInit.real();
  updateLogAttributes(*mIntfVoltageValue);
  mParameterChanged = false;

  SPDLOG_LOGGER_INFO(
      mSLog,
      "\nInput u: {:s}"
      "\nOutput y: {:s}"
      "\nState x: {:s}"
      "\n--- Initialization from nodes and terminals finished ---",
      Logger::matrixToString(*mIntfVoltageValue),
      Logger::matrixToString(*mIntfCurrentValue),
      Logger::matrixToString(mX->get()));
}
