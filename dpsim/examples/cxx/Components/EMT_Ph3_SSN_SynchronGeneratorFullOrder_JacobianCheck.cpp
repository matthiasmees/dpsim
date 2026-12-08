// SPDX-License-Identifier: MPL-2.0
#include <dpsim-models/EMT/EMT_Ph3_SSN_SynchronGeneratorFullOrder.h>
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

namespace CPS::EMT::Ph3::SSN {
class EMTFullOrderSynchronGeneratorJacobianCheck {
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

    constexpr Real phaseStep = 2. * PI / 3.;
    Real vd = 0., vq = 0., v0 = 0.;
    for (Int phase = 0; phase < 3; ++phase) {
      const Real angle = x(7, 0) - phaseStep * phase;
      const Real voltage = u(phase, 0) / legacy.baseVoltagePeak();
      vd += (2. / 3.) * std::cos(angle) * voltage;
      vq -= (2. / 3.) * std::sin(angle) * voltage;
      v0 += voltage / 3.;
    }

    const MatrixFixedSize<7, 1> flux = x.topRows<7>();
    const MatrixFixedSize<7, 1> current = legacy.fluxToCurrent() * flux;
    MatrixFixedSize<11, 1> referenceDerivative = MatrixFixedSize<11, 1>::Zero();
    MatrixFixedSize<3, 1> referenceCurrent = MatrixFixedSize<3, 1>::Zero();
    referenceDerivative.topRows(7) =
        (legacy.fluxStateSpace() + legacy.omegaFlux() * x(8, 0)) * flux;
    referenceDerivative.topRows(7) *= legacy.baseElectricalOmega();
    referenceDerivative(0, 0) += legacy.baseElectricalOmega() * vd;
    referenceDerivative(1, 0) +=
        legacy.baseElectricalOmega() * legacy.fieldVoltagePu();
    referenceDerivative(3, 0) += legacy.baseElectricalOmega() * vq;
    referenceDerivative(6, 0) += legacy.baseElectricalOmega() * v0;
    referenceDerivative(7, 0) = x(8, 0) * legacy.baseMechanicalOmega();
    referenceDerivative(8, 0) =
        (**parityMachine->mMechTorque -
         (x(3, 0) * current(0, 0) - x(0, 0) * current(3, 0))) /
        (2. * **legacy.mInertia);
    for (Int phase = 0; phase < 3; ++phase) {
      const Real angle = x(7, 0) - phaseStep * phase;
      referenceCurrent(phase, 0) =
          legacy.baseCurrentPeak() *
          (std::cos(angle) * current(0, 0) - std::sin(angle) * current(3, 0) +
           current(6, 0));
    }

    Matrix derivative, output;
    parityMachine->evaluate(x, u, derivative, output);
    const Real derivativeError =
        (derivative.topRows(9) - referenceDerivative.topRows(9))
            .lpNorm<Eigen::Infinity>();
    const Real outputError =
        (output - referenceCurrent).lpNorm<Eigen::Infinity>();
    if (derivativeError > 2e-12 || outputError > 2e-12)
      throw std::runtime_error(
          "EMT full-order SSN equations differ from the legacy VBR flux-model "
          "reference; derivative error=" +
          std::to_string(derivativeError) +
          ", current error=" + std::to_string(outputError));
    return std::max(derivativeError, outputError);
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
    Matrix u(3, 1);
    for (Int p = 0; p < 3; ++p)
      u(p, 0) = base * std::cos(-2. * PI * p / 3.);
    const Real legacyVbrParityError = verifyLegacyVbrEquationParity(x, u);
    Matrix A, B, C, D, fp, fm, yp, ym;
    machine->linearize(x, u, A, B, C, D);
    Real maxError = 0.;
    const auto check = [&maxError](Real a, Real n) {
      maxError =
          std::max(maxError, std::abs(a - n) / std::max(1., std::abs(n)));
    };
    for (Int c = 0; c < 11; ++c) {
      const Real h = 1e-6 * std::max(1., std::abs(x(c, 0)));
      Matrix xp = x, xm = x;
      xp(c, 0) += h;
      xm(c, 0) -= h;
      machine->evaluate(xp, u, fp, yp);
      machine->evaluate(xm, u, fm, ym);
      for (Int r = 0; r < 11; ++r)
        check(A(r, c), (fp(r, 0) - fm(r, 0)) / (2. * h));
      for (Int r = 0; r < 3; ++r)
        check(C(r, c), (yp(r, 0) - ym(r, 0)) / (2. * h));
    }
    for (Int c = 0; c < 3; ++c) {
      const Real h = 1e-5;
      Matrix up = u, um = u;
      up(c, 0) += h;
      um(c, 0) -= h;
      machine->evaluate(x, up, fp, yp);
      machine->evaluate(x, um, fm, ym);
      for (Int r = 0; r < 11; ++r)
        check(B(r, c), (fp(r, 0) - fm(r, 0)) / (2. * h));
      for (Int r = 0; r < 3; ++r)
        check(D(r, c), (yp(r, 0) - ym(r, 0)) / (2. * h));
    }
    if (maxError > 3e-5 || !fp.allFinite() || !yp.allFinite())
      throw std::runtime_error("EMT full-order SSN generator Jacobian failed.");
    std::cout << "EMT full-order SSN Jacobian passed; max scaled error="
              << maxError
              << "; legacy VBR equation error=" << legacyVbrParityError << '\n';
  }
};
} // namespace CPS::EMT::Ph3::SSN
int main() {
  CPS::EMT::Ph3::SSN::EMTFullOrderSynchronGeneratorJacobianCheck::run();
}
