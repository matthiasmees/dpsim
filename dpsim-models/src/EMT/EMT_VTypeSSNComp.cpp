// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0

#include <dpsim-models/EMT/EMT_VTypeSSNComp.h>

#include <chrono>

using namespace CPS;

EMT::VTypeSSNComp::VTypeSSNComp(String uid, String name, Int inputSize,
                                Int outputSize, Logger::Level logLevel)
    : SSNComp(uid, name, inputSize, outputSize, logLevel) {
  *mIntfVoltageValue = Matrix::Zero(inputSize, 1);
  *mIntfCurrentValue = Matrix::Zero(outputSize, 1);

  // Some nonlinear SSN components assemble their initial history while
  // initializing from the power-flow operating point, before the MNA solver
  // calls mnaCompInitialize(). Bind the stable attribute storage here so
  // stateValue()/inputValue() are valid during that initialization path too.
  mXValue = &mX->get();
  mInputValue = &mIntfVoltage->get();
}

Attribute<Matrix>::Ptr EMT::VTypeSSNComp::inputAttribute() const {
  return mIntfVoltage;
}

Attribute<Matrix>::Ptr EMT::VTypeSSNComp::outputAttribute() const {
  return mIntfCurrent;
}

void EMT::VTypeSSNComp::initializeFromNodesAndTerminals(Real frequency) {
  if (!mParametersSet)
    throw std::logic_error("setParameters() must be called before "
                           "initializeFromNodesAndTerminals().");

  MatrixComp uInit = buildInitialInputFromNodes(frequency);
  MatrixComp xInit = calculateSteadyStateStateFromInput(uInit, frequency);
  MatrixComp yInit = calculateSteadyStateOutputFromInput(xInit, uInit);
  yInit += Complex(0., 2. * PI * frequency) * mD1.cast<Complex>() * uInit;

  mX->get() = xInit.real();
  *mIntfVoltageValue = uInit.real();
  *mIntfCurrentValue = yInit.real();
  updateLogAttributes(*mIntfVoltageValue);

  SPDLOG_LOGGER_INFO(
      mSLog,
      "\n--- Initialization from nodes and terminals ---"
      "\nInput u: {:s}"
      "\nOutput y: {:s}"
      "\nState x: {:s}"
      "\n--- Initialization from nodes and terminals finished ---",
      Logger::matrixToString(*mIntfVoltageValue),
      Logger::matrixToString(*mIntfCurrentValue),
      Logger::matrixToString(mX->get()));
}

void EMT::VTypeSSNComp::mnaCompUpdateCurrent(const Matrix &) {
  *mIntfCurrentValue = mW * (*mIntfVoltageValue) + mYHist;
}

void EMT::VTypeSSNComp::mnaCompPostStep(Real, Int,
                                        Attribute<Matrix>::Ptr &leftVector) {
  mPreviousInput = *mIntfVoltageValue;
  mnaCompUpdateVoltage(**leftVector);
  mnaCompUpdateCurrent(**leftVector);
  const Bool profile = SSNComp::isSsnProfilingEnabled();
  const auto stateUpdateStart = profile
                                    ? std::chrono::steady_clock::now()
                                    : std::chrono::steady_clock::time_point{};
  updateState(mPreviousInput, *mIntfVoltageValue);
  if (profile)
    mProfileStateUpdateNanoseconds += static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now() - stateUpdateStart)
            .count());
  updateLogAttributes(*mIntfVoltageValue);
}
