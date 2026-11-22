// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0

#include <dpsim-models/EMT/EMT_Ph3_TwoTerminalVTypeVariableSSNComp.h>

using namespace CPS;

EMT::Ph3::TwoTerminalVTypeVariableSSNComp::TwoTerminalVTypeVariableSSNComp(
    String uid, String name, Logger::Level logLevel)
    : VTypeVariableSSNComp(uid, name, 3, 3, logLevel) {
  mPhaseType = PhaseType::ABC;
  setTerminalNumber(2);
}

MatrixComp
EMT::Ph3::TwoTerminalVTypeVariableSSNComp::buildInitialInputFromNodes(Real) {
  MatrixComp vInitABC = MatrixComp::Zero(3, 1);

  // Interface voltage convention: v = v_terminal1 - v_terminal0
  vInitABC(0, 0) = RMS3PH_TO_PEAK1PH * initialSingleVoltage(1) -
                   RMS3PH_TO_PEAK1PH * initialSingleVoltage(0);
  vInitABC(1, 0) = vInitABC(0, 0) * SHIFT_TO_PHASE_B;
  vInitABC(2, 0) = vInitABC(0, 0) * SHIFT_TO_PHASE_C;

  return vInitABC;
}

Bool EMT::Ph3::TwoTerminalVTypeVariableSSNComp::
    mnaInitializeVariableSystemMatrixEntries() {
  mVariableSystemMatrixEntries.clear();
  mStampValueIndicesCached = false;
  mCachedStampMatrix = nullptr;
  mCachedStampValues = nullptr;
  const Bool terminal0 = terminalNotGrounded(0);
  const Bool terminal1 = terminalNotGrounded(1);
  if (!terminal0 && !terminal1)
    return true;

  for (UInt rowPhase = 0; rowPhase < 3; ++rowPhase) {
    for (UInt colPhase = 0; colPhase < 3; ++colPhase) {
      if (terminal0) {
        const UInt row = matrixNodeIndex(0, rowPhase);
        const UInt col = matrixNodeIndex(0, colPhase);
        mVariableSystemMatrixEntries.emplace_back(row, col);
      }
      if (terminal1) {
        const UInt row = matrixNodeIndex(1, rowPhase);
        const UInt col = matrixNodeIndex(1, colPhase);
        mVariableSystemMatrixEntries.emplace_back(row, col);
      }
      if (terminal0 && terminal1) {
        mVariableSystemMatrixEntries.emplace_back(matrixNodeIndex(0, rowPhase),
                                                  matrixNodeIndex(1, colPhase));
        mVariableSystemMatrixEntries.emplace_back(matrixNodeIndex(1, rowPhase),
                                                  matrixNodeIndex(0, colPhase));
      }
    }
  }
  return true;
}

void EMT::Ph3::TwoTerminalVTypeVariableSSNComp::mnaCompApplySystemMatrixStamp(
    SparseMatrixRow &systemMatrix) {
  const Bool terminal0 = terminalNotGrounded(0);
  const Bool terminal1 = terminalNotGrounded(1);
  if (!mStampValueIndicesCached || mCachedStampMatrix != &systemMatrix ||
      mCachedStampValues != systemMatrix.valuePtr()) {
    auto valueOffset = [&systemMatrix](UInt row, UInt col) {
      for (SparseMatrixRow::InnerIterator it(systemMatrix, row); it; ++it) {
        if (it.col() == col)
          return static_cast<Eigen::Index>(&it.valueRef() -
                                           systemMatrix.valuePtr());
      }
      throw SystemError(
          "Variable conductance stamp is missing from the matrix pattern");
    };

    std::size_t offset = 0;
    const UInt node0 = terminal0 ? matrixNodeIndex(0, 0) : 0;
    const UInt node1 = terminal1 ? matrixNodeIndex(1, 0) : 0;
    for (UInt rowPhase = 0; rowPhase < 3; ++rowPhase) {
      for (UInt colPhase = 0; colPhase < 3; ++colPhase) {
        const UInt n0r = node0 + rowPhase;
        const UInt n0c = node0 + colPhase;
        const UInt n1r = node1 + rowPhase;
        const UInt n1c = node1 + colPhase;
        if (terminal0 && terminal1) {
          mStampValueIndices[offset++] = valueOffset(n0r, n0c);
          mStampValueIndices[offset++] = valueOffset(n0r, n1c);
          mStampValueIndices[offset++] = valueOffset(n1r, n0c);
          mStampValueIndices[offset++] = valueOffset(n1r, n1c);
        } else if (terminal0) {
          mStampValueIndices[rowPhase * 3 + colPhase] = valueOffset(n0r, n0c);
        } else if (terminal1) {
          mStampValueIndices[rowPhase * 3 + colPhase] = valueOffset(n1r, n1c);
        }
      }
    }
    mCachedStampMatrix = &systemMatrix;
    mCachedStampValues = systemMatrix.valuePtr();
    mStampValueIndicesCached = true;
  }

  Real *values = systemMatrix.valuePtr();
  if (terminal0 && terminal1) {
    std::size_t offset = 0;
    for (UInt rowPhase = 0; rowPhase < 3; ++rowPhase) {
      for (UInt colPhase = 0; colPhase < 3; ++colPhase) {
        const Real conductance = mW(rowPhase, colPhase);
        values[mStampValueIndices[offset++]] += conductance;
        values[mStampValueIndices[offset++]] -= conductance;
        values[mStampValueIndices[offset++]] -= conductance;
        values[mStampValueIndices[offset++]] += conductance;
      }
    }
  } else if (terminal0 || terminal1) {
    for (UInt rowPhase = 0; rowPhase < 3; ++rowPhase) {
      for (UInt colPhase = 0; colPhase < 3; ++colPhase) {
        const auto valueIndex = mStampValueIndices[rowPhase * 3 + colPhase];
        values[valueIndex] += mW(rowPhase, colPhase);
      }
    }
  }
}

void EMT::Ph3::TwoTerminalVTypeVariableSSNComp::
    mnaCompApplyRightSideVectorStamp(Matrix &rightVector) {
  if (terminalNotGrounded(0)) {
    for (Int phase = 0; phase < 3; ++phase) {
      Math::setVectorElement(rightVector, matrixNodeIndex(0, phase),
                             mYHist(phase, 0));
    }
  }

  if (terminalNotGrounded(1)) {
    for (Int phase = 0; phase < 3; ++phase) {
      Math::setVectorElement(rightVector, matrixNodeIndex(1, phase),
                             -mYHist(phase, 0));
    }
  }
}

void EMT::Ph3::TwoTerminalVTypeVariableSSNComp::mnaCompUpdateVoltage(
    const Matrix &leftVector) {
  // Interface voltage convention: v = v_terminal1 - v_terminal0
  (**mIntfVoltage).setZero();

  if (terminalNotGrounded(1)) {
    for (Int phase = 0; phase < 3; ++phase) {
      (**mIntfVoltage)(phase, 0) =
          Math::realFromVectorElement(leftVector, matrixNodeIndex(1, phase));
    }
  }

  if (terminalNotGrounded(0)) {
    for (Int phase = 0; phase < 3; ++phase) {
      (**mIntfVoltage)(phase, 0) -=
          Math::realFromVectorElement(leftVector, matrixNodeIndex(0, phase));
    }
  }
}
