/* SPDX-License-Identifier: MPL-2.0 */

#include <dpsim/SuperLUAdapter.h>

extern "C" {
#include <slu_ddefs.h>
}

#include <stdexcept>

namespace DPsim {

struct SuperLUAdapter::Impl {
  int_t n = 0;
  std::vector<int_t> rowPointers;
  std::vector<int_t> columnIndices;
  std::vector<double> values;
  std::vector<int_t> permC;
  std::vector<int_t> permR;
  std::vector<int_t> eliminationTree;
  std::vector<double> rowScale;
  std::vector<double> columnScale;
  superlu_options_t options{};
  char equilibration = 'N';
  SuperMatrix lower{};
  SuperMatrix upper{};
  GlobalLU_t globalLU{};
  mem_usage_t memoryUsage{};
  bool factorized = false;

  void destroyFactors() {
    if (lower.Store) {
      Destroy_SuperNode_Matrix(&lower);
      lower = {};
    }
    if (upper.Store) {
      Destroy_CompCol_Matrix(&upper);
      upper = {};
    }
    factorized = false;
  }

  void copyMatrixValues(const SparseMatrix &matrix) {
    CPS::SparseMatrix columnMatrix = matrix;
    columnMatrix.makeCompressed();
    if (columnMatrix.rows() != n ||
        columnMatrix.nonZeros() != static_cast<Eigen::Index>(values.size()))
      throw std::runtime_error("SuperLU matrix pattern changed after analysis");
    for (int_t column = 0; column <= n; ++column) {
      if (static_cast<int_t>(columnMatrix.outerIndexPtr()[column]) !=
          rowPointers[static_cast<std::size_t>(column)])
        throw std::runtime_error(
            "SuperLU matrix pattern changed after analysis");
    }
    for (Eigen::Index entry = 0; entry < columnMatrix.nonZeros(); ++entry) {
      if (static_cast<int_t>(columnMatrix.innerIndexPtr()[entry]) !=
          columnIndices[static_cast<std::size_t>(entry)])
        throw std::runtime_error(
            "SuperLU matrix pattern changed after analysis");
      values[static_cast<std::size_t>(entry)] = columnMatrix.valuePtr()[entry];
    }
  }

  void run(SuperMatrix *rightHandSide, SuperMatrix *solution, fact_t fact) {
    SuperMatrix matrix{};
    dCreate_CompCol_Matrix(&matrix, n, n, static_cast<int_t>(values.size()),
                           values.data(), columnIndices.data(),
                           rowPointers.data(), SLU_NC, SLU_D, SLU_GE);
    options.Fact = fact;
    SuperLUStat_t statistics;
    StatInit(&statistics);
    double reciprocalPivotGrowth = 0.0;
    double reciprocalCondition = 0.0;
    double forwardError = 0.0;
    double backwardError = 0.0;
    int_t info = 0;
    dgssvx(&options, &matrix, permC.data(), permR.data(),
           eliminationTree.data(), &equilibration, rowScale.data(),
           columnScale.data(), &lower, &upper, nullptr, 0, rightHandSide,
           solution, &reciprocalPivotGrowth, &reciprocalCondition,
           &forwardError, &backwardError, &globalLU, &memoryUsage, &statistics,
           &info);
    StatFree(&statistics);
    Destroy_SuperMatrix_Store(&matrix);
    // SuperLU reports n + 1 when its reciprocal-condition estimate is below
    // machine precision; it still completes the factorization/solve. Treat
    // that documented near-singularity warning separately from zero pivots
    // and allocation failures.
    if (info != 0 && info != n + 1)
      throw std::runtime_error("SuperLU failed with error " +
                               std::to_string(info) + " for matrix size " +
                               std::to_string(n));
    factorized = true;
  }
};

SuperLUAdapter::SuperLUAdapter() : mImpl(std::make_unique<Impl>()) {}

SuperLUAdapter::SuperLUAdapter(CPS::Logger::Log log)
    : DirectLinearSolver(log), mImpl(std::make_unique<Impl>()) {}

SuperLUAdapter::~SuperLUAdapter() { mImpl->destroyFactors(); }

void SuperLUAdapter::preprocessing(
    SparseMatrix &systemMatrix,
    std::vector<std::pair<UInt, UInt>> &variableEntries) {
  (void)variableEntries;
  auto &impl = *mImpl;
  impl.destroyFactors();
  impl.n = static_cast<int_t>(systemMatrix.rows());
  CPS::SparseMatrix columnMatrix = systemMatrix;
  columnMatrix.makeCompressed();
  impl.rowPointers.resize(static_cast<std::size_t>(impl.n) + 1);
  impl.columnIndices.resize(static_cast<std::size_t>(columnMatrix.nonZeros()));
  impl.values.resize(static_cast<std::size_t>(columnMatrix.nonZeros()));
  for (int_t row = 0; row <= impl.n; ++row)
    impl.rowPointers[static_cast<std::size_t>(row)] =
        static_cast<int_t>(columnMatrix.outerIndexPtr()[row]);
  for (int_t entry = 0; entry < columnMatrix.nonZeros(); ++entry) {
    impl.columnIndices[static_cast<std::size_t>(entry)] =
        static_cast<int_t>(columnMatrix.innerIndexPtr()[entry]);
    impl.values[static_cast<std::size_t>(entry)] =
        columnMatrix.valuePtr()[entry];
  }
  impl.permC.resize(static_cast<std::size_t>(impl.n));
  impl.permR.resize(static_cast<std::size_t>(impl.n));
  impl.eliminationTree.resize(static_cast<std::size_t>(impl.n));
  impl.rowScale.resize(static_cast<std::size_t>(impl.n));
  impl.columnScale.resize(static_cast<std::size_t>(impl.n));
  set_default_options(&impl.options);
  impl.options.Equil = YES;
  impl.options.ColPerm = COLAMD;
  impl.options.SymmetricMode = NO;
  impl.options.PrintStat = NO;
}

void SuperLUAdapter::factorize(SparseMatrix &systemMatrix) {
  auto &impl = *mImpl;
  impl.copyMatrixValues(systemMatrix);
  const fact_t fact = impl.factorized ? SamePattern : DOFACT;
  Matrix rhs = Matrix::Zero(impl.n, 1);
  Matrix solution(impl.n, 1);
  SuperMatrix rightHandSide{};
  SuperMatrix solutionMatrix{};
  dCreate_Dense_Matrix(&rightHandSide, impl.n, 1, rhs.data(), impl.n, SLU_DN,
                       SLU_D, SLU_GE);
  dCreate_Dense_Matrix(&solutionMatrix, impl.n, 1, solution.data(), impl.n,
                       SLU_DN, SLU_D, SLU_GE);
  try {
    impl.run(&rightHandSide, &solutionMatrix, fact);
  } catch (...) {
    Destroy_SuperMatrix_Store(&rightHandSide);
    Destroy_SuperMatrix_Store(&solutionMatrix);
    throw;
  }
  Destroy_SuperMatrix_Store(&rightHandSide);
  Destroy_SuperMatrix_Store(&solutionMatrix);
}

void SuperLUAdapter::refactorize(SparseMatrix &systemMatrix) {
  factorize(systemMatrix);
}

void SuperLUAdapter::partialRefactorize(
    SparseMatrix &systemMatrix,
    std::vector<std::pair<UInt, UInt>> &variableEntries) {
  (void)variableEntries;
  factorize(systemMatrix);
}

Matrix SuperLUAdapter::solve(Matrix &rightSideVector) {
  Matrix solution;
  solveInto(rightSideVector, solution);
  return solution;
}

void SuperLUAdapter::solveInto(Matrix &rightSideVector, Matrix &solution) {
  auto &impl = *mImpl;
  if (!impl.factorized)
    throw std::logic_error("SuperLU solve requested before factorization");
  if (rightSideVector.rows() != impl.n)
    throw std::invalid_argument("SuperLU right-hand side has wrong row count");
  solution.resize(impl.n, rightSideVector.cols());
  SuperMatrix rightHandSide{};
  SuperMatrix solutionMatrix{};
  dCreate_Dense_Matrix(&rightHandSide, impl.n,
                       static_cast<int>(rightSideVector.cols()),
                       rightSideVector.data(), impl.n, SLU_DN, SLU_D, SLU_GE);
  dCreate_Dense_Matrix(&solutionMatrix, impl.n,
                       static_cast<int>(solution.cols()), solution.data(),
                       impl.n, SLU_DN, SLU_D, SLU_GE);
  try {
    impl.run(&rightHandSide, &solutionMatrix, FACTORED);
  } catch (...) {
    Destroy_SuperMatrix_Store(&rightHandSide);
    Destroy_SuperMatrix_Store(&solutionMatrix);
    throw;
  }
  Destroy_SuperMatrix_Store(&rightHandSide);
  Destroy_SuperMatrix_Store(&solutionMatrix);
}

} // namespace DPsim
