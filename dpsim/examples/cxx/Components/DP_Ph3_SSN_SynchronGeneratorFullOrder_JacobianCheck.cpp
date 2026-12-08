// SPDX-License-Identifier: MPL-2.0
#include <dpsim-models/DP/DP_Ph3_SSN_SynchronGeneratorFullOrder.h>
#include <dpsim-models/EMT/EMT_Ph3_SynchronGeneratorVBR.h>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

using namespace CPS;
namespace {
class LegacyVbrBasisProbe : public EMT::Ph3::SynchronGeneratorVBR {
public:
  using SynchronGeneratorVBR::SynchronGeneratorVBR;

  void computeMatrices() { calcStateSpaceMatrixDQ(); }
  MatrixFixedSize<7, 7> fluxStateSpace() const { return mFluxStateSpaceMat; }
  MatrixFixedSize<7, 7> omegaFlux() const { return mOmegaFluxMat; }
  MatrixFixedSize<7, 7> fluxToCurrent() const { return mFluxToCurrentMat; }
  Real baseVoltagePeak() const { return mBase_V; }
  Real baseCurrentPeak() const { return mBase_I; }
  Real baseElectricalOmega() const { return mBase_OmElec; }
  Real baseMechanicalOmega() const { return mBase_OmMech; }
  Real fieldVoltagePu() const { return mVsr(1, 0); }
};
} // namespace

namespace CPS::DP::Ph3::SSN {
class DPFullOrderSynchronGeneratorJacobianCheck {
public:
  static Real verifyLegacyVbrEquationParity(const Matrix &x, const Matrix &u) {
    LegacyVbrBasisProbe legacy("legacy_vbr_equation_reference");
    legacy.setBaseAndOperationalPerUnitParameters(
        100e6, 230e3, 50., 2, 1300., 0.003, 1.8, 1.7, 0.3, 0.55, 0.2, 0.2, 0.15,
        8., 0.4, 0.03, 0.05, 3.5);
    legacy.computeMatrices();
    auto parityMachine =
        SynchronGeneratorFullOrder::make("full_order_legacy_vbr_parity");
    parityMachine->setParametersOperationalPerUnit(
        100e6, 230e3, 50., 2, 1300., 0.003, 1.8, 1.7, 0.3, 0.55, 0.2, 0.2, 0.15,
        8., 0.4, 0.03, 0.05, 3.5);
    parityMachine->calcStateSpaceMatrixDQ();
    **parityMachine->mMechTorque = 0.83;

    const Complex alpha = std::polar(1., 2. * PI / 3.);
    MatrixComp phaseVoltage(3, 1);
    for (Int phase = 0; phase < 3; ++phase)
      phaseVoltage(phase, 0) = Complex(u(2 * phase, 0), u(2 * phase + 1, 0));
    const Complex positiveSequence =
        (phaseVoltage(0, 0) + alpha * phaseVoltage(1, 0) +
         std::conj(alpha) * phaseVoltage(2, 0)) /
        3.;
    const Complex dqVoltage =
        positiveSequence * std::polar(1., -x(7, 0)) / legacy.baseVoltagePeak();
    const Real vd = dqVoltage.real(), vq = dqVoltage.imag();
    const MatrixFixedSize<7, 1> flux = x.topRows<7>();
    const MatrixFixedSize<7, 1> current = legacy.fluxToCurrent() * flux;
    MatrixFixedSize<11, 1> referenceDerivative = MatrixFixedSize<11, 1>::Zero();
    referenceDerivative.topRows<7>() =
        (legacy.fluxStateSpace() + legacy.omegaFlux() * x(8, 0)) * flux;
    referenceDerivative.topRows<7>() *= legacy.baseElectricalOmega();
    referenceDerivative(0, 0) += legacy.baseElectricalOmega() * vd;
    referenceDerivative(1, 0) +=
        legacy.baseElectricalOmega() * legacy.fieldVoltagePu();
    referenceDerivative(3, 0) += legacy.baseElectricalOmega() * vq;
    referenceDerivative(7, 0) = (x(8, 0) - 1.) * legacy.baseMechanicalOmega();
    referenceDerivative(8, 0) =
        (**parityMachine->mMechTorque -
         (x(3, 0) * current(0, 0) - x(0, 0) * current(3, 0))) /
        (2. * **legacy.mInertia);
    MatrixFixedSize<6, 1> referenceCurrent;
    const Complex positiveCurrent = legacy.baseCurrentPeak() *
                                    Complex(current(0, 0), current(3, 0)) *
                                    std::polar(1., x(7, 0));
    const std::array<Complex, 3> phaseCurrent = {
        positiveCurrent, std::conj(alpha) * positiveCurrent,
        alpha * positiveCurrent};
    for (Int phase = 0; phase < 3; ++phase) {
      referenceCurrent(2 * phase, 0) = phaseCurrent[phase].real();
      referenceCurrent(2 * phase + 1, 0) = phaseCurrent[phase].imag();
    }

    Matrix derivative, output;
    parityMachine->evaluate(x, u, derivative, output);
    const Real derivativeError =
        (derivative.topRows(9) - referenceDerivative.topRows(9))
            .lpNorm<Eigen::Infinity>();
    const Real currentError =
        (output - referenceCurrent).lpNorm<Eigen::Infinity>();
    if (derivativeError > 2e-12 || currentError > 2e-12)
      throw std::runtime_error(
          "DP full-order SSN equations differ from the legacy VBR flux-model "
          "reference; derivative error=" +
          std::to_string(derivativeError) +
          ", current error=" + std::to_string(currentError));
    return std::max(derivativeError, currentError);
  }

  static void run() {
    auto machine = SynchronGeneratorFullOrder::make("full_order_jacobian");
    machine->setParametersOperationalPerUnit(100e6, 230e3, 50., 2, 1300., 0.003,
                                             1.8, 1.7, 0.3, 0.55, 0.2, 0.2,
                                             0.15, 8., 0.4, 0.03, 0.05, 3.5);
    machine->setGovernorTurbineParameters(0.05, 0.2, 0.5);
    machine->calcStateSpaceMatrixDQ();
    const Real base = 230e3 * std::sqrt(2. / 3.);
    Matrix x(11, 1);
    x << 0.92, 0.18, -0.07, 0.84, 0.11, -0.04, 0.02, 0.23, 1.015, 0.7, 0.8;
    Matrix u(6, 1);
    u << base, 0., -0.5 * base, std::sqrt(3.) * 0.5 * base, -0.5 * base,
        -std::sqrt(3.) * 0.5 * base;
    const Real legacyVbrParityError = verifyLegacyVbrEquationParity(x, u);
    Matrix A, B, C, D, fp, fm, yp, ym;
    machine->linearize(x, u, A, B, C, D);
    Real maxError = 0.;
    Int maxRow = -1, maxColumn = -1;
    const auto check = [&maxError, &maxRow, &maxColumn](Real a, Real n, Int row,
                                                        Int col) {
      const Real error = std::abs(a - n) / std::max(1., std::abs(n));
      if (error > maxError) {
        maxError = error;
        maxRow = row;
        maxColumn = col;
      }
    };
    for (Int c = 0; c < 11; ++c) {
      const Real h = 1e-6 * std::max(1., std::abs(x(c, 0)));
      Matrix xp = x, xm = x;
      xp(c, 0) += h;
      xm(c, 0) -= h;
      machine->evaluate(xp, u, fp, yp);
      machine->evaluate(xm, u, fm, ym);
      for (Int r = 0; r < 11; ++r)
        check(A(r, c), (fp(r, 0) - fm(r, 0)) / (2. * h), r, c);
      for (Int r = 0; r < 6; ++r)
        check(C(r, c), (yp(r, 0) - ym(r, 0)) / (2. * h), 9 + r, c);
    }
    for (Int c = 0; c < 6; ++c) {
      const Real h = 1e-6 * std::max(1., std::abs(u(c, 0)));
      Matrix up = u, um = u;
      up(c, 0) += h;
      um(c, 0) -= h;
      machine->evaluate(x, up, fp, yp);
      machine->evaluate(x, um, fm, ym);
      for (Int r = 0; r < 11; ++r)
        check(B(r, c), (fp(r, 0) - fm(r, 0)) / (2. * h), r, 9 + c);
      for (Int r = 0; r < 6; ++r)
        check(D(r, c), (yp(r, 0) - ym(r, 0)) / (2. * h), 9 + r, 9 + c);
    }
    if (maxError > 3e-5 || !fp.allFinite() || !yp.allFinite())
      throw std::runtime_error(
          "DP full-order SSN generator Jacobian failed; max scaled error=" +
          std::to_string(maxError) + " at " + std::to_string(maxRow) + "," +
          std::to_string(maxColumn));
    std::cout << "DP full-order SSN Jacobian passed; max scaled error="
              << maxError
              << "; legacy VBR equation error=" << legacyVbrParityError << '\n';
  }
};
} // namespace CPS::DP::Ph3::SSN
int main() {
  CPS::DP::Ph3::SSN::DPFullOrderSynchronGeneratorJacobianCheck::run();
}
