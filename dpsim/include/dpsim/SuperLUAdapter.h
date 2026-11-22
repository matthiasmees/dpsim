/* SPDX-License-Identifier: MPL-2.0 */

#pragma once

#include <memory>

#include <dpsim/DirectLinearSolver.h>

namespace DPsim {

/// SuperLU adapter with symbolic-pattern reuse for repeated EMT solves.
class SuperLUAdapter final : public DirectLinearSolver {
  struct Impl;
  std::unique_ptr<Impl> mImpl;

public:
  SuperLUAdapter();
  explicit SuperLUAdapter(CPS::Logger::Log log);
  ~SuperLUAdapter() override;

  void preprocessing(SparseMatrix &systemMatrix,
                     std::vector<std::pair<UInt, UInt>> &variableEntries)
      override;
  void factorize(SparseMatrix &systemMatrix) override;
  void refactorize(SparseMatrix &systemMatrix) override;
  void partialRefactorize(
      SparseMatrix &systemMatrix,
      std::vector<std::pair<UInt, UInt>> &variableEntries) override;
  Matrix solve(Matrix &rightSideVector) override;
  void solveInto(Matrix &rightSideVector, Matrix &solution) override;
};

} // namespace DPsim
