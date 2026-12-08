// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0

#include <dpsim-models/EMT/EMT_Ph3_SSN_SynchronGenerator4Order.h>
#include <dpsim-models/EMT/EMT_Ph3_SynchronGenerator4OrderVBR.h>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

using namespace CPS;

namespace {
class LegacyFourOrderVbrProbe : public EMT::Ph3::SynchronGenerator4OrderVBR {
public:
  using SynchronGenerator4OrderVBR::SynchronGenerator4OrderVBR;

  Real baseVoltagePeak() const { return mBase_V; }
  Real baseCurrentPeak() const { return mBase_I; }
  Real xd() const { return mLd; }
  Real xq() const { return mLq; }
  Real xdTransient() const { return mLd_t; }
  Real xqTransient() const { return mLq_t; }
  Real td0Transient() const { return mTd0_t; }
  Real tq0Transient() const { return mTq0_t; }
  Real inertia() const { return mH; }
  Real damping() const { return mDamping; }
};
} // namespace

namespace CPS::EMT::Ph3::SSN {
class SynchronGenerator4OrderJacobianCheck {
public:
  static Real
  verifyLegacyVbrEquationParity(const SynchronGenerator4Order &machine,
                                const Matrix &x, const Matrix &u) {
    LegacyFourOrderVbrProbe legacy("legacy_four_order_vbr_reference");
    legacy.setOperationalParametersPerUnit(100e6, 230e3, 50., 3.5, 1.9, 1.8, 0.,
                                           1.8, 1.7, 8., 0.4);
    legacy.setDamping(1.);

    Real vd = 0., vq = 0.;
    const Real phaseStep = 2. * PI / 3.;
    for (Int phase = 0; phase < 3; ++phase) {
      const Real angle = x(3, 0) - phaseStep * phase;
      vd +=
          (2. / 3.) * std::cos(angle) * u(phase, 0) / legacy.baseVoltagePeak();
      vq -=
          (2. / 3.) * std::sin(angle) * u(phase, 0) / legacy.baseVoltagePeak();
    }
    // The legacy EMT VBR model has no stator-resistance parameter. Compare
    // against the matching zero-resistance configuration of the SSN machine.
    constexpr Real ra = 0.;
    const Real xdp = legacy.xdTransient();
    const Real xqp = legacy.xqTransient();
    const Real determinant = ra * ra + xdp * xqp;
    const Real id = (ra * (vd - x(0, 0)) + xqp * (vq - x(1, 0))) / determinant;
    const Real iq = (-xdp * (vd - x(0, 0)) + ra * (vq - x(1, 0))) / determinant;
    MatrixFixedSize<4, 1> referenceDerivative;
    referenceDerivative(0, 0) = (-(x(0, 0) - machine.mEd0) -
                                 (legacy.xq() - xqp) * (iq - machine.mIq0)) /
                                legacy.tq0Transient();
    referenceDerivative(1, 0) = (-(x(1, 0) - machine.mEq0) +
                                 (legacy.xd() - xdp) * (id - machine.mId0)) /
                                legacy.td0Transient();
    referenceDerivative(2, 0) =
        (machine.mPm + vd * id + vq * iq - legacy.damping() * (x(2, 0) - 1.)) /
        (2. * legacy.inertia());
    referenceDerivative(3, 0) = 2. * PI * 50. * x(2, 0);

    MatrixFixedSize<3, 1> referenceCurrent;
    for (Int phase = 0; phase < 3; ++phase) {
      const Real angle = x(3, 0) - phaseStep * phase;
      referenceCurrent(phase, 0) =
          legacy.baseCurrentPeak() *
          (std::cos(angle) * id - std::sin(angle) * iq);
    }
    MatrixFixedSize<6, 1> derivative;
    MatrixFixedSize<3, 1> output;
    machine.evaluate(x, u, derivative, output);
    const Real derivativeError =
        (derivative.head(4) - referenceDerivative).lpNorm<Eigen::Infinity>();
    const Real currentError =
        (output - referenceCurrent).lpNorm<Eigen::Infinity>();
    if (derivativeError > 2e-12 || currentError > 2e-12)
      throw std::runtime_error(
          "EMT fourth-order SSN equations differ from the legacy VBR "
          "reference; derivative error=" +
          std::to_string(derivativeError) +
          ", current error=" + std::to_string(currentError));
    return std::max(derivativeError, currentError);
  }

  static void run() {
    constexpr Real nominalPower = 100e6;
    constexpr Real nominalVoltage = 230e3;
    constexpr Real baseVoltage = nominalVoltage * 0.8164965809277260327;

    auto machine = SynchronGenerator4Order::make("governor_jacobian_check");
    machine->setParametersOperationalPerUnit(nominalPower, nominalVoltage, 50.,
                                             3.5, 0.003, 1.8, 1.7, 1.9, 1.8, 8.,
                                             0.4, 1.);
    machine->setPowerflowInitialValues(0.8, 0.1, 1.0, 0.0);
    auto parityMachine = SynchronGenerator4Order::make("vbr_parity_generator");
    parityMachine->setParametersOperationalPerUnit(nominalPower, nominalVoltage,
                                                   50., 3.5, 0., 1.8, 1.7, 1.9,
                                                   1.8, 8., 0.4, 1.);
    parityMachine->setPowerflowInitialValues(0.8, 0.1, 1.0, 0.0);
    Matrix initialPhaseVoltage(3, 1);
    initialPhaseVoltage << baseVoltage, -0.5 * baseVoltage, -0.5 * baseVoltage;
    parityMachine->initializeState(initialPhaseVoltage);
    Matrix parityX(6, 1);
    parityX << 0.94, 1.03, 1.01, -0.2, 0.8, 0.8;
    Matrix parityU(3, 1);
    parityU << baseVoltage, baseVoltage * SHIFT_TO_PHASE_B.real(),
        baseVoltage * SHIFT_TO_PHASE_C.real();
    const Real legacyVbrParityError =
        verifyLegacyVbrEquationParity(*parityMachine, parityX, parityU);
    auto mechanicalPowerReference =
        machine->attributeTyped<Real>("mechanical_power_reference_w");
    if (std::abs(**mechanicalPowerReference - 0.8 * nominalPower) > 1e-6)
      throw std::runtime_error("SSN generator did not publish its initialized "
                               "mechanical-power reference in watts.");
    machine->setMechanicalPowerReferenceW(0.75 * nominalPower);
    if (std::abs(**mechanicalPowerReference - 0.75 * nominalPower) > 1e-6)
      throw std::runtime_error("SSN generator mechanical-power reference "
                               "attribute did not follow its setpoint update.");
    machine->setMechanicalPowerReferenceW(0.8 * nominalPower);
    machine->setMechanicalPowerReferenceW(0.8 * nominalPower);
    machine->setGovernorTurbineParameters(0.05, 0.2, 0.5);

    auto defaultMachine = SynchronGenerator4Order::make("default_generator");
    defaultMachine->setParametersOperationalPerUnit(
        nominalPower, nominalVoltage, 50., 3.5, 0.003, 1.8, 1.7, 1.9, 1.8, 8.,
        0.4, 1.);
    defaultMachine->setPowerflowInitialValues(0.8, 0.1, 1.0, 0.0);
    Matrix equilibriumX(6, 1);
    equilibriumX << 0.94, 1.03, 1.0, -0.2, 0.8, 0.8;
    Matrix equilibriumU(3, 1);
    equilibriumU << baseVoltage, -0.5 * baseVoltage, -0.5 * baseVoltage;
    MatrixFixedSize<6, 1> defaultF, governorF;
    MatrixFixedSize<3, 1> defaultY, governorY;
    defaultMachine->evaluate(equilibriumX, equilibriumU, defaultF, defaultY);
    machine->evaluate(equilibriumX, equilibriumU, governorF, governorY);
    if (!defaultF.head(4).isApprox(governorF.head(4), 1e-12) ||
        !defaultY.isApprox(governorY, 1e-12) ||
        std::abs(governorF(4, 0)) > 1e-12 || std::abs(governorF(5, 0)) > 1e-12)
      throw std::runtime_error(
          "Enabling the governor changed the steady operating point.");

    Matrix governorState = equilibriumX;
    governorState(2, 0) = 1.02;
    governorState(4, 0) = 0.9;
    governorState(5, 0) = 0.7;
    MatrixFixedSize<6, 1> dynamicGovernorF, dynamicDefaultF;
    MatrixFixedSize<3, 1> dynamicGovernorY, dynamicDefaultY;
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
          "EMT SSN generator governor/turbine equations do not match their "
          "droop and time-constant parameters.");

    Matrix x(6, 1);
    x << 0.94, 1.03, 1.01, -0.2, 0.98, 1.02;
    Matrix u(3, 1);
    u << baseVoltage, baseVoltage * SHIFT_TO_PHASE_B.real(),
        baseVoltage * SHIFT_TO_PHASE_C.real();
    Matrix A, B, C, D;
    machine->linearize(x, u, A, B, C, D);

    MatrixFixedSize<6, 1> fp, fm;
    MatrixFixedSize<3, 1> yp, ym;
    Real maxScaledError = 0.0;
    const auto recordError = [&maxScaledError](Real analytic, Real numerical) {
      maxScaledError =
          std::max(maxScaledError, std::abs(analytic - numerical) /
                                       std::max(1.0, std::abs(numerical)));
    };

    for (Int col = 0; col < 6; ++col) {
      const Real h = 1e-6 * std::max(1.0, std::abs(x(col, 0)));
      Matrix xp = x, xm = x;
      xp(col, 0) += h;
      xm(col, 0) -= h;
      machine->evaluate(xp, u, fp, yp);
      machine->evaluate(xm, u, fm, ym);
      for (Int row = 0; row < 6; ++row)
        recordError(A(row, col), (fp(row, 0) - fm(row, 0)) / (2.0 * h));
      for (Int row = 0; row < 3; ++row)
        recordError(C(row, col), (yp(row, 0) - ym(row, 0)) / (2.0 * h));
    }
    for (Int col = 0; col < 3; ++col) {
      const Real h = 1e-6 * std::max(1.0, std::abs(u(col, 0)));
      Matrix up = u, um = u;
      up(col, 0) += h;
      um(col, 0) -= h;
      machine->evaluate(x, up, fp, yp);
      machine->evaluate(x, um, fm, ym);
      for (Int row = 0; row < 6; ++row)
        recordError(B(row, col), (fp(row, 0) - fm(row, 0)) / (2.0 * h));
      for (Int row = 0; row < 3; ++row)
        recordError(D(row, col), (yp(row, 0) - ym(row, 0)) / (2.0 * h));
    }

    if (maxScaledError > 2e-5)
      throw std::runtime_error("EMT SSN governor Jacobian mismatch: " +
                               std::to_string(maxScaledError));
    std::cout << "EMT SSN generator governor Jacobian check passed; "
                 "max scaled error="
              << maxScaledError << "; legacy 4th-order VBR equation error="
              << legacyVbrParityError << '\n';
  }
};
} // namespace CPS::EMT::Ph3::SSN

int main() { CPS::EMT::Ph3::SSN::SynchronGenerator4OrderJacobianCheck::run(); }
