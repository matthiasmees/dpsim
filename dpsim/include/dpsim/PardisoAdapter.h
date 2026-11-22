/* SPDX-License-Identifier: MPL-2.0 */

#pragma once

#include <mkl_pardiso.h>

#include <dpsim/DirectLinearSolver.h>

namespace DPsim {

/// oneMKL PARDISO adapter for real nonsymmetric MNA matrices.
class PardisoAdapter final : public DirectLinearSolver {
  void *mPt[64]{};
  MKL_INT mIparm[64]{};
  MKL_INT mMaxfct = 1;
  MKL_INT mMnum = 1;
  MKL_INT mMatrixType = 11;
  MKL_INT mN = 0;
  MKL_INT mNrhs = 1;
  MKL_INT mMessageLevel = 0;
  MKL_INT mError = 0;
  bool mAnalyzed = false;
  bool mFactorized = false;

  std::vector<MKL_INT> mRowPointers;
  std::vector<MKL_INT> mColumnIndices;
  std::vector<double> mValues;

  void updateValues(const SparseMatrix &systemMatrix);
  void call(MKL_INT phase, Matrix *rightHandSide = nullptr,
            Matrix *solution = nullptr);

public:
  using DirectLinearSolver::DirectLinearSolver;
  ~PardisoAdapter() override;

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
