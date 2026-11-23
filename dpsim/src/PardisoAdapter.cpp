/* SPDX-License-Identifier: MPL-2.0 */

#include <dpsim/PardisoAdapter.h>

#include <algorithm>
#include <stdexcept>

using namespace DPsim;

namespace DPsim {

PardisoAdapter::~PardisoAdapter() {
  if (mAnalyzed) {
    const MKL_INT phase = -1;
    try {
      call(phase);
    } catch (...) {
    }
  }
}

void PardisoAdapter::preprocessing(
    SparseMatrix &systemMatrix,
    std::vector<std::pair<UInt, UInt>> &variableEntries) {
  (void)variableEntries;
  if (mAnalyzed) {
    const MKL_INT releasePhase = -1;
    call(releasePhase);
    std::fill(mPt, mPt + 64, nullptr);
    mAnalyzed = false;
  }
  mFactorized = false;
  mN = static_cast<MKL_INT>(systemMatrix.rows());
  CPS::SparseMatrixRow rowMatrix = systemMatrix;
  rowMatrix.makeCompressed();

  mRowPointers.resize(static_cast<std::size_t>(mN) + 1);
  mColumnIndices.resize(static_cast<std::size_t>(rowMatrix.nonZeros()));
  mValues.resize(static_cast<std::size_t>(rowMatrix.nonZeros()));
  for (MKL_INT row = 0; row <= mN; ++row)
    mRowPointers[static_cast<std::size_t>(row)] =
        static_cast<MKL_INT>(rowMatrix.outerIndexPtr()[row]);
  for (MKL_INT entry = 0; entry < rowMatrix.nonZeros(); ++entry) {
    mColumnIndices[static_cast<std::size_t>(entry)] =
        static_cast<MKL_INT>(rowMatrix.innerIndexPtr()[entry]);
    mValues[static_cast<std::size_t>(entry)] = rowMatrix.valuePtr()[entry];
  }

  pardisoinit(mPt, &mMatrixType, mIparm);
  mIparm[0] = 1;  // Use the user-supplied iparm array.
  mIparm[1] = 2;  // METIS fill-reducing ordering.
  mIparm[7] = 2;  // Iterative refinement steps.
  mIparm[9] = 13; // Pivot perturbation exponent.
  mIparm[10] = 1; // Scale the matrix.
  mIparm[12] = 1; // Maximum weighted matching for nonsymmetric matrices.
  mIparm[34] = 1; // The CSR indices use zero-based indexing.

  mAnalyzed = true;
  call(11);
}

void PardisoAdapter::call(MKL_INT phase, Matrix *rightHandSide,
                          Matrix *solution) {
  void *b =
      rightHandSide ? static_cast<void *>(rightHandSide->data()) : nullptr;
  void *x = solution ? static_cast<void *>(solution->data()) : nullptr;
  pardiso(mPt, &mMaxfct, &mMnum, &mMatrixType, &phase, &mN, mValues.data(),
          mRowPointers.data(), mColumnIndices.data(), nullptr, &mNrhs, mIparm,
          &mMessageLevel, b, x, &mError);
  if (mError != 0)
    throw std::runtime_error("oneMKL PARDISO failed in phase " +
                             std::to_string(phase) + " with error " +
                             std::to_string(mError));
}

void PardisoAdapter::updateValues(const SparseMatrix &systemMatrix) {
  CPS::SparseMatrixRow rowMatrix = systemMatrix;
  rowMatrix.makeCompressed();
  if (rowMatrix.rows() != mN ||
      rowMatrix.nonZeros() != static_cast<Eigen::Index>(mValues.size()))
    throw std::runtime_error("PARDISO matrix pattern changed after analysis");
  for (MKL_INT row = 0; row <= mN; ++row) {
    if (static_cast<MKL_INT>(rowMatrix.outerIndexPtr()[row]) !=
        mRowPointers[static_cast<std::size_t>(row)])
      throw std::runtime_error("PARDISO matrix pattern changed after analysis");
  }
  for (Eigen::Index entry = 0; entry < rowMatrix.nonZeros(); ++entry) {
    if (static_cast<MKL_INT>(rowMatrix.innerIndexPtr()[entry]) !=
        mColumnIndices[static_cast<std::size_t>(entry)])
      throw std::runtime_error("PARDISO matrix pattern changed after analysis");
    mValues[static_cast<std::size_t>(entry)] = rowMatrix.valuePtr()[entry];
  }
}

void PardisoAdapter::factorize(SparseMatrix &systemMatrix) {
  if (!mAnalyzed)
    throw std::logic_error("PARDISO factorization requested before analysis");
  updateValues(systemMatrix);
  call(22);
  mFactorized = true;
}

void PardisoAdapter::refactorize(SparseMatrix &systemMatrix) {
  factorize(systemMatrix);
}

void PardisoAdapter::partialRefactorize(
    SparseMatrix &systemMatrix,
    std::vector<std::pair<UInt, UInt>> &variableEntries) {
  (void)variableEntries;
  factorize(systemMatrix);
}

Matrix PardisoAdapter::solve(Matrix &rightSideVector) {
  Matrix solution;
  solveInto(rightSideVector, solution);
  return solution;
}

void PardisoAdapter::solveInto(Matrix &rightSideVector, Matrix &solution) {
  if (!mFactorized)
    throw std::logic_error("PARDISO solve requested before factorization");
  if (rightSideVector.rows() != mN)
    throw std::invalid_argument("PARDISO right-hand side has wrong row count");
  mNrhs = static_cast<MKL_INT>(rightSideVector.cols());
  solution.resize(mN, mNrhs);
  call(33, &rightSideVector, &solution);
}

} // namespace DPsim
