// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0

#include <dpsim-models/DP/DP_Ph3_SSN_SynchronGenerator4Order.h>
#include <dpsim-models/DP/DP_Ph3_SynchronGenerator4OrderVBR.h>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

using namespace CPS;

namespace {
class LegacyFourOrderVbrProbe : public DP::Ph3::SynchronGenerator4OrderVBR {
public:
  using SynchronGenerator4OrderVBR::SynchronGenerator4OrderVBR;

  Real baseVoltagePeak() const { return mBase_V; }
  Real baseCurrentPeak() const { return mBase_I; }
};
} // namespace

namespace CPS::DP::Ph3::SSN {
class SynchronGenerator4OrderJacobianCheck {
public:
  static Real verifyLegacyVbrEquationParity(const Matrix &x, const Matrix &u) {
    LegacyFourOrderVbrProbe legacy("legacy_four_order_vbr_reference");
    legacy.setParametersOperationalPerUnit(100e6, 230e3, 50., 2, 1300., 0.003,
                                           1.9, 1.8, 1.8, 1.7, 0.15, 8., 0.4,
                                           3.5);
    auto parityMachine =
        SynchronGenerator4Order::make("four_order_legacy_vbr_parity");
    parityMachine->setParametersOperationalPerUnit(
        100e6, 230e3, 50., 3.5, 0.003, 1.8, 1.7, 1.9, 1.8, 8., 0.4, 1.);
    parityMachine->setPowerflowInitialValues(0.8, 0.1, 1.0, 0.0);

    const Complex alpha = std::polar(1., 2. * PI / 3.);
    MatrixComp phaseVoltage(3, 1);
    for (Int phase = 0; phase < 3; ++phase)
      phaseVoltage(phase, 0) = Complex(u(2 * phase, 0), u(2 * phase + 1, 0));
    const Complex positiveSequence =
        (phaseVoltage(0, 0) + alpha * phaseVoltage(1, 0) +
         std::conj(alpha) * phaseVoltage(2, 0)) /
        (3. * legacy.baseVoltagePeak());
    const Complex dqVoltage = positiveSequence * std::polar(1., -x(3, 0));
    const Real vd = dqVoltage.real(), vq = dqVoltage.imag();
    const Real ra = **legacy.mRs;
    const Real xdp = **legacy.mLd_t;
    const Real xqp = **legacy.mLq_t;
    const Real determinant = ra * ra + xdp * xqp;
    const Real id = (ra * (vd - x(0, 0)) + xqp * (vq - x(1, 0))) / determinant;
    const Real iq = (-xdp * (vd - x(0, 0)) + ra * (vq - x(1, 0))) / determinant;
    MatrixFixedSize<6, 1> referenceDerivative = MatrixFixedSize<6, 1>::Zero();
    referenceDerivative(0, 0) =
        (-(x(0, 0) - parityMachine->mEd0) -
         (**legacy.mLq - xqp) * (iq - parityMachine->mIq0)) /
        **legacy.mTq0_t;
    referenceDerivative(1, 0) =
        (-(x(1, 0) - parityMachine->mEq0) +
         (**legacy.mLd - xdp) * (id - parityMachine->mId0)) /
        **legacy.mTd0_t;
    referenceDerivative(2, 0) = (parityMachine->mPm + vd * id + vq * iq -
                                 parityMachine->mDamping * (x(2, 0) - 1.)) /
                                (2. * **legacy.mInertia);
    referenceDerivative(3, 0) = 2. * PI * 50. * (x(2, 0) - 1.);
    const Complex positiveCurrent =
        legacy.baseCurrentPeak() * Complex(id, iq) * std::polar(1., x(3, 0));
    const std::array<Complex, 3> phaseCurrent = {
        positiveCurrent, std::conj(alpha) * positiveCurrent,
        alpha * positiveCurrent};
    MatrixFixedSize<6, 1> referenceCurrent;
    for (Int phase = 0; phase < 3; ++phase) {
      referenceCurrent(2 * phase, 0) = phaseCurrent[phase].real();
      referenceCurrent(2 * phase + 1, 0) = phaseCurrent[phase].imag();
    }

    Matrix derivative, output;
    parityMachine->evaluate(x, u, derivative, output);
    const Real derivativeError =
        (derivative.topRows(4) - referenceDerivative.topRows(4))
            .lpNorm<Eigen::Infinity>();
    const Real currentError =
        (output - referenceCurrent).lpNorm<Eigen::Infinity>();
    if (derivativeError > 2e-12 || currentError > 2e-12)
      throw std::runtime_error(
          "DP fourth-order SSN equations differ from the legacy VBR reference; "
          "derivative error=" +
          std::to_string(derivativeError) +
          ", current error=" + std::to_string(currentError));
    return std::max(derivativeError, currentError);
  }

  static void run() {
    constexpr Real nominalPower = 100e6;
    constexpr Real nominalVoltage = 230e3;
    constexpr Real baseVoltage = nominalVoltage * 0.8164965809277260327;

    auto machine = SynchronGenerator4Order::make("jacobian_check");
    machine->setParametersOperationalPerUnit(nominalPower, nominalVoltage, 50.,
                                             3.5, 0.003, 1.8, 1.7, 1.9, 1.8, 8.,
                                             0.4, 1.);
    machine->setPowerflowInitialValues(0.8, 0.1, 1.0, 0.0);
    machine->setGovernorTurbineParameters(0.05, 0.2, 0.5);

    auto defaultMachine = SynchronGenerator4Order::make("default_generator");
    defaultMachine->setParametersOperationalPerUnit(
        nominalPower, nominalVoltage, 50., 3.5, 0.003, 1.8, 1.7, 1.9, 1.8, 8.,
        0.4, 1.);
    defaultMachine->setPowerflowInitialValues(0.8, 0.1, 1.0, 0.0);
    Matrix equilibriumX(6, 1);
    equilibriumX << 0.92, 1.08, 1.0, -0.85, 0.8, 0.8;
    const Matrix equilibriumU =
        (Matrix(6, 1) << baseVoltage, 0.0, -0.5 * baseVoltage,
         std::sqrt(3.0) * 0.5 * baseVoltage, -0.5 * baseVoltage,
         -std::sqrt(3.0) * 0.5 * baseVoltage)
            .finished();
    const Real legacyVbrParityError =
        verifyLegacyVbrEquationParity(equilibriumX, equilibriumU);
    Matrix defaultF, governorF, defaultY, governorY;
    defaultMachine->evaluate(equilibriumX, equilibriumU, defaultF, defaultY);
    machine->evaluate(equilibriumX, equilibriumU, governorF, governorY);
    if (!defaultF.topRows(4).isApprox(governorF.topRows(4), 1e-12) ||
        !defaultY.isApprox(governorY, 1e-12) ||
        std::abs(governorF(4, 0)) > 1e-12 || std::abs(governorF(5, 0)) > 1e-12)
      throw std::runtime_error(
          "Enabling the governor changed the steady operating point.");

    Matrix governorState = equilibriumX;
    governorState(2, 0) = 1.02;
    governorState(4, 0) = 0.9;
    governorState(5, 0) = 0.7;
    Matrix dynamicGovernorF, dynamicGovernorY, dynamicDefaultF, dynamicDefaultY;
    machine->evaluate(governorState, equilibriumU, dynamicGovernorF,
                      dynamicGovernorY);
    defaultMachine->evaluate(governorState, equilibriumU, dynamicDefaultF,
                             dynamicDefaultY);
    const Real expectedGovernorRate = (0.8 - (1.02 - 1.0) / 0.05 - 0.9) / 0.2;
    const Real expectedTurbineRate = (0.9 - 0.7) / 0.5;
    const Real expectedMechanicalPowerEffect =
        (0.7 - 0.8) / (2.0 * machine->mH);
    if (std::abs(dynamicGovernorF(4, 0) - expectedGovernorRate) > 1e-12 ||
        std::abs(dynamicGovernorF(5, 0) - expectedTurbineRate) > 1e-12 ||
        std::abs(dynamicDefaultF(4, 0)) > 1e-12 ||
        std::abs(dynamicDefaultF(5, 0)) > 1e-12 ||
        std::abs(dynamicGovernorF(2, 0) - dynamicDefaultF(2, 0) -
                 expectedMechanicalPowerEffect) > 1e-12)
      throw std::runtime_error(
          "DP SSN generator governor/turbine equations do not match their "
          "droop and time-constant parameters.");

    Real maxScaledError = 0.;
    for (Int test = 0; test < 3; ++test) {
      Matrix x(6, 1);
      x << 0.92 + 0.03 * test, 1.08 - 0.02 * test, 0.98 + 0.01 * test,
          -2.1 + 1.25 * test, 0.95 + 0.02 * test, 1.01 - 0.01 * test;

      const Complex va(baseVoltage * (0.91 + 0.02 * test),
                       baseVoltage * (0.07 - 0.01 * test));
      const Complex vb = va * SHIFT_TO_PHASE_B +
                         Complex(baseVoltage * 0.013, -baseVoltage * 0.009);
      const Complex vc = va * SHIFT_TO_PHASE_C +
                         Complex(-baseVoltage * 0.008, baseVoltage * 0.011);
      Matrix u(6, 1);
      u << va.real(), va.imag(), vb.real(), vb.imag(), vc.real(), vc.imag();

      Matrix A, B, C, D;
      machine->linearize(x, u, A, B, C, D);
      Matrix fp, fm, yp, ym;

      const auto recordError = [&](Real analytic, Real numerical) {
        maxScaledError =
            std::max(maxScaledError, std::abs(analytic - numerical) /
                                         std::max(1., std::abs(numerical)));
      };

      for (Int col = 0; col < 6; ++col) {
        const Real h = 1e-6 * std::max(1., std::abs(x(col, 0)));
        Matrix xp = x, xm = x;
        xp(col, 0) += h;
        xm(col, 0) -= h;
        machine->evaluate(xp, u, fp, yp);
        machine->evaluate(xm, u, fm, ym);
        for (Int row = 0; row < 6; ++row)
          recordError(A(row, col), (fp(row, 0) - fm(row, 0)) / (2. * h));
        for (Int row = 0; row < 6; ++row)
          recordError(C(row, col), (yp(row, 0) - ym(row, 0)) / (2. * h));
      }

      for (Int col = 0; col < 6; ++col) {
        const Real h = 1e-6 * std::max(1., std::abs(u(col, 0)));
        Matrix up = u, um = u;
        up(col, 0) += h;
        um(col, 0) -= h;
        machine->evaluate(x, up, fp, yp);
        machine->evaluate(x, um, fm, ym);
        for (Int row = 0; row < 6; ++row)
          recordError(B(row, col), (fp(row, 0) - fm(row, 0)) / (2. * h));
        for (Int row = 0; row < 6; ++row)
          recordError(D(row, col), (yp(row, 0) - ym(row, 0)) / (2. * h));
      }
    }

    if (maxScaledError > 2e-5)
      throw std::runtime_error("Analytic generator Jacobian mismatch: " +
                               std::to_string(maxScaledError));

    std::cout << "Analytic DP SSN generator Jacobian check passed; max scaled "
                 "error="
              << maxScaledError << "; legacy 4th-order VBR equation error="
              << legacyVbrParityError << '\n';
  }
};
} // namespace CPS::DP::Ph3::SSN

int main() { CPS::DP::Ph3::SSN::SynchronGenerator4OrderJacobianCheck::run(); }
