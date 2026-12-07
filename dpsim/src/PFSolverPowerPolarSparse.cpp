// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0

#include <dpsim/PFSolverPowerPolarSparse.h>
#include <limits>

#if defined(WITH_KLU)
#include <dpsim/KLUAdapter.h>
#elif defined(WITH_SPARSE)
#include <dpsim/SparseLUAdapter.h>
#else
#include <dpsim/DenseLUAdapter.h>
#endif

using namespace DPsim;
using namespace CPS;

PFSolverPowerPolarSparse::PFSolverPowerPolarSparse(
    CPS::String name, const CPS::SystemTopology &system, CPS::Real timeStep,
    CPS::Logger::Level logLevel)
    : PFSolverPowerPolar(name, system, timeStep, logLevel) {}

void PFSolverPowerPolarSparse::cacheAdmittanceRows() {
  mAdmittanceRows.assign(mY.rows(), {});
  for (UInt row = 0; row < static_cast<UInt>(mY.rows()); ++row) {
    for (CPS::SparseMatrixCompRow::InnerIterator it(mY, row); it; ++it) {
      const auto value = it.value();
      if (value.real() != 0.0 || value.imag() != 0.0)
        mAdmittanceRows[row].push_back(
            {static_cast<UInt>(it.col()), value.real(), value.imag()});
    }
  }
}

void PFSolverPowerPolarSparse::buildJacobianPattern() {
  UInt npqpv = mNumPQBuses + mNumPVBuses;
  std::vector<Eigen::Triplet<Real>> triplets;
  std::vector<UInt> globalToLocal(mY.rows(), std::numeric_limits<UInt>::max());
  for (UInt a = 0; a < npqpv; ++a)
    globalToLocal[mPQPVBusIndices[a]] = a;

  // With zero skipping enabled, the pattern mirrors bus admittance sparsity.
  // Disabling it retains the dense off-diagonal pattern for comparison runs.
  for (UInt a = 0; a < npqpv; ++a) {
    triplets.emplace_back(a, a, 0.0); // J1 diagonal
    if (a < mNumPQBuses)
      triplets.emplace_back(a, a + npqpv, 0.0); // J2 diagonal
    if (mZeroSkipping) {
      for (const auto &entry : mAdmittanceRows[mPQPVBusIndices[a]]) {
        const UInt b = globalToLocal[entry.column];
        if (b != std::numeric_limits<UInt>::max() && b != a) {
          triplets.emplace_back(a, b, 0.0); // J1
          if (b < mNumPQBuses)
            triplets.emplace_back(a, b + npqpv, 0.0); // J2
        }
      }
    } else {
      for (UInt b = 0; b < npqpv; ++b)
        if (b != a) triplets.emplace_back(a, b, 0.0);
      for (UInt b = 0; b < mNumPQBuses; ++b)
        if (b != a) triplets.emplace_back(a, b + npqpv, 0.0);
    }
  }
  for (UInt a = 0; a < mNumPQBuses; ++a) {
    triplets.emplace_back(a + npqpv, a, 0.0);         // J3 diagonal
    triplets.emplace_back(a + npqpv, a + npqpv, 0.0); // J4 diagonal
    if (mZeroSkipping) {
      for (const auto &entry : mAdmittanceRows[mPQPVBusIndices[a]]) {
        const UInt b = globalToLocal[entry.column];
        if (b != std::numeric_limits<UInt>::max() && b != a) {
          triplets.emplace_back(a + npqpv, b, 0.0); // J3
          if (b < mNumPQBuses)
            triplets.emplace_back(a + npqpv, b + npqpv, 0.0); // J4
        }
      }
    } else {
      for (UInt b = 0; b < npqpv; ++b)
        if (b != a) triplets.emplace_back(a + npqpv, b, 0.0);
      for (UInt b = 0; b < mNumPQBuses; ++b)
        if (b != a) triplets.emplace_back(a + npqpv, b + npqpv, 0.0);
    }
  }

  mJsparse.resize(mNumUnknowns, mNumUnknowns);
  mJsparse.setFromTriplets(triplets.begin(), triplets.end());
  mJsparse.makeCompressed();
}

void PFSolverPowerPolarSparse::setUpJacobianStorage() {
  if (mNumUnknowns == 0)
    return;

  cacheAdmittanceRows();
  buildJacobianPattern();

#if defined(WITH_KLU)
  mLinearSolver = std::make_shared<KLUAdapter>(mSLog);
#elif defined(WITH_SPARSE)
  mLinearSolver = std::make_shared<SparseLUAdapter>(mSLog);
#else
  mLinearSolver = std::make_shared<DenseLUAdapter>(mSLog);
#endif

  // Analyze the fixed pattern once; values are refactorized each iteration.
  mLinearSolver->preprocessing(mJsparse, mVariableSystemMatrixEntries);
}

void PFSolverPowerPolarSparse::calculateJacobian() {
  UInt npqpv = mNumPQBuses + mNumPVBuses;
  std::vector<UInt> globalToLocal(mY.rows(), std::numeric_limits<UInt>::max());
  for (UInt a = 0; a < npqpv; ++a)
    globalToLocal[mPQPVBusIndices[a]] = a;

  // Pattern is fixed; clear values and refill the existing entries in place.
  mJsparse.coeffs().setZero();

  // J1: dP/dTheta
  for (UInt a = 0; a < npqpv; ++a) {
    const UInt k = mPQPVBusIndices[a];
    mJsparse.coeffRef(a, a) = -Q(k) - B(k, k) * sol_V.coeff(k) * sol_V.coeff(k);
    if (mZeroSkipping) {
      for (const auto &entry : mAdmittanceRows[k]) {
        const UInt b = globalToLocal[entry.column];
        if (b == std::numeric_limits<UInt>::max() || b == a) continue;
        const UInt j = entry.column;
        const Real angle = sol_D.coeff(k) - sol_D.coeff(j);
        mJsparse.coeffRef(a, b) = sol_V.coeff(k) * sol_V.coeff(j) *
            (entry.conductance * sin(angle) - entry.susceptance * cos(angle));
      }
    } else {
      for (UInt b = 0; b < npqpv; ++b) {
        if (b == a) continue;
        const UInt j = mPQPVBusIndices[b];
        const Real angle = sol_D.coeff(k) - sol_D.coeff(j);
        mJsparse.coeffRef(a, b) = sol_V.coeff(k) * sol_V.coeff(j) *
            (G(k, j) * sin(angle) - B(k, j) * cos(angle));
      }
    }
  }

  // J2: dP/dV
  for (UInt a = 0; a < npqpv; ++a) {
    const UInt k = mPQPVBusIndices[a];
    if (a < mNumPQBuses)
      mJsparse.coeffRef(a, a + npqpv) =
          P(k) + G(k, k) * sol_V.coeff(k) * sol_V.coeff(k);
    if (mZeroSkipping) {
      for (const auto &entry : mAdmittanceRows[k]) {
        const UInt b = globalToLocal[entry.column];
        if (b == std::numeric_limits<UInt>::max() || b == a || b >= mNumPQBuses) continue;
        const UInt j = entry.column;
        const Real angle = sol_D.coeff(k) - sol_D.coeff(j);
        mJsparse.coeffRef(a, b + npqpv) = sol_V.coeff(k) * sol_V.coeff(j) *
            (entry.conductance * cos(angle) + entry.susceptance * sin(angle));
      }
    } else {
      for (UInt b = 0; b < mNumPQBuses; ++b) {
        if (b == a) continue;
        const UInt j = mPQPVBusIndices[b];
        const Real angle = sol_D.coeff(k) - sol_D.coeff(j);
        mJsparse.coeffRef(a, b + npqpv) = sol_V.coeff(k) * sol_V.coeff(j) *
            (G(k, j) * cos(angle) + B(k, j) * sin(angle));
      }
    }
  }

  // J3: dQ/dTheta
  for (UInt a = 0; a < mNumPQBuses; ++a) {
    const UInt k = mPQPVBusIndices[a];
    mJsparse.coeffRef(a + npqpv, a) =
        P(k) - G(k, k) * sol_V.coeff(k) * sol_V.coeff(k);
    if (mZeroSkipping) {
      for (const auto &entry : mAdmittanceRows[k]) {
        const UInt b = globalToLocal[entry.column];
        if (b == std::numeric_limits<UInt>::max() || b == a) continue;
        const UInt j = entry.column;
        const Real angle = sol_D.coeff(k) - sol_D.coeff(j);
        mJsparse.coeffRef(a + npqpv, b) = -sol_V.coeff(k) * sol_V.coeff(j) *
            (entry.conductance * cos(angle) + entry.susceptance * sin(angle));
      }
    } else {
      for (UInt b = 0; b < npqpv; ++b) {
        if (b == a) continue;
        const UInt j = mPQPVBusIndices[b];
        const Real angle = sol_D.coeff(k) - sol_D.coeff(j);
        mJsparse.coeffRef(a + npqpv, b) = -sol_V.coeff(k) * sol_V.coeff(j) *
            (G(k, j) * cos(angle) + B(k, j) * sin(angle));
      }
    }
  }

  // J4: dQ/dV
  for (UInt a = 0; a < mNumPQBuses; ++a) {
    const UInt k = mPQPVBusIndices[a];
    mJsparse.coeffRef(a + npqpv, a + npqpv) =
        Q(k) - B(k, k) * sol_V.coeff(k) * sol_V.coeff(k);
    if (mZeroSkipping) {
      for (const auto &entry : mAdmittanceRows[k]) {
        const UInt b = globalToLocal[entry.column];
        if (b == std::numeric_limits<UInt>::max() || b == a || b >= mNumPQBuses) continue;
        const UInt j = entry.column;
        const Real angle = sol_D.coeff(k) - sol_D.coeff(j);
        mJsparse.coeffRef(a + npqpv, b + npqpv) = sol_V.coeff(k) * sol_V.coeff(j) *
            (entry.conductance * sin(angle) - entry.susceptance * cos(angle));
      }
    } else {
      for (UInt b = 0; b < mNumPQBuses; ++b) {
        if (b == a) continue;
        const UInt j = mPQPVBusIndices[b];
        const Real angle = sol_D.coeff(k) - sol_D.coeff(j);
        mJsparse.coeffRef(a + npqpv, b + npqpv) = sol_V.coeff(k) * sol_V.coeff(j) *
            (G(k, j) * sin(angle) - B(k, j) * cos(angle));
      }
    }
  }
}

void PFSolverPowerPolarSparse::solveJacobianSystem() {
  // Full numeric factorization with pivoting on the first iteration of each run;
  // refactorize (reuse ordering + symbolic) afterwards. mIterations is 0 only on
  // the first iteration (set after the solve in PFSolver::solvePowerflow).
  if (mIterations == 0)
    mLinearSolver->factorize(mJsparse);
  else
    mLinearSolver->refactorize(mJsparse);

  Matrix rhs = mF;
  mX = mLinearSolver->solve(rhs);
}
