// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0

#include <dpsim-models/DP/DP_Ph3_SSN_PiecewiseLinearInductor.h>

#include <algorithm>
#include <cmath>
#include <stdexcept>

using namespace CPS;

DP::Ph3::SSN::PiecewiseLinearInductor::PiecewiseLinearInductor(
    String uid, String name, Logger::Level logLevel)
    : MixedVTypeVariableSSNComp(uid, name, 0, 3, logLevel) {
  mPhaseType = PhaseType::ABC;
}

SimPowerComp<Complex>::Ptr
DP::Ph3::SSN::PiecewiseLinearInductor::clone(String copySuffix) {
  auto copy = SharedFactory<PiecewiseLinearInductor>::make(copySuffix, mLogLevel);
  copy->setParameters(mNominalFrequency, mFluxBreakpoints,
                      mCurrentBreakpoints);
  return copy;
}

void DP::Ph3::SSN::PiecewiseLinearInductor::setParameters(
    Real nominalFrequency, const std::vector<Real> &fluxBreakpoints,
    const std::vector<Real> &currentBreakpoints) {
  if (!std::isfinite(nominalFrequency) || nominalFrequency <= 0.0)
    throw std::invalid_argument(
        "Saturable inductor nominal frequency must be positive and finite.");
  if (fluxBreakpoints.size() < 2 ||
      fluxBreakpoints.size() != currentBreakpoints.size())
    throw std::invalid_argument(
        "Saturable inductor needs matching flux and current breakpoint arrays "
        "with at least two points.");

  constexpr Real originTolerance = 1e-12;
  if (std::abs(fluxBreakpoints.front()) > originTolerance ||
      std::abs(currentBreakpoints.front()) > originTolerance)
    throw std::invalid_argument(
        "Saturable inductor characteristic must start at the origin.");
  for (std::size_t k = 0; k + 1 < fluxBreakpoints.size(); ++k) {
    if (!std::isfinite(fluxBreakpoints[k]) ||
        !std::isfinite(currentBreakpoints[k]) ||
        !std::isfinite(fluxBreakpoints[k + 1]) ||
        !std::isfinite(currentBreakpoints[k + 1]) ||
        fluxBreakpoints[k + 1] <= fluxBreakpoints[k] ||
        currentBreakpoints[k + 1] <= currentBreakpoints[k])
      throw std::invalid_argument(
          "Saturable inductor flux and current breakpoints must be finite and "
          "strictly increasing.");
  }

  mNominalFrequency = nominalFrequency;
  mFluxBreakpoints = fluxBreakpoints;
  mCurrentBreakpoints = currentBreakpoints;

  const Int stateCount = 6;
  Matrix a = Matrix::Zero(stateCount, stateCount);
  Matrix b = Matrix::Identity(stateCount, stateCount);
  Matrix c = Matrix::Zero(stateCount, stateCount);
  Matrix d = Matrix::Zero(stateCount, stateCount);
  const Real omega = 2.0 * PI * nominalFrequency;
  for (Int phase = 0; phase < 3; ++phase) {
    const Int re = 2 * phase;
    const Int im = re + 1;
    // Flux is integrated in the synchronous reference frame:
    // d(phi)/dt = v - j*omega*phi.
    a(re, im) = omega;
    a(im, re) = -omega;
  }
  MixedVTypeVariableSSNComp::setParameters(a, b, c, d);
  updateComponentParameters();
}

std::pair<Real, Real>
DP::Ph3::SSN::PiecewiseLinearInductor::slopeAndOffset(Real fluxPeak) const {
  const Real magnitude = std::abs(fluxPeak);
  std::size_t segment = mFluxBreakpoints.size() - 2;
  for (std::size_t k = 0; k + 1 < mFluxBreakpoints.size(); ++k) {
    if (magnitude <= mFluxBreakpoints[k + 1]) {
      segment = k;
      break;
    }
  }
  const Real slope =
      (mCurrentBreakpoints[segment + 1] - mCurrentBreakpoints[segment]) /
      (mFluxBreakpoints[segment + 1] - mFluxBreakpoints[segment]);
  const Real offset = mCurrentBreakpoints[segment] -
                      slope * mFluxBreakpoints[segment];
  return {slope, fluxPeak < 0.0 ? -offset : offset};
}

Real DP::Ph3::SSN::PiecewiseLinearInductor::fundamentalCurrent(
    Real fluxPeak) const {
  const Real amplitude = std::abs(fluxPeak);
  if (amplitude <= 1e-15)
    return 0.0;

  // For phi=A*cos(theta), the fundamental cosine coefficient is
  // (4/(pi*A))*integral_0^A i(phi)*phi/sqrt(A^2-phi^2) dphi.
  // Integrate each linear segment analytically to avoid timestep-dependent
  // numerical quadrature and retain the exact piecewise characteristic.
  Real integral = 0.0;
  Real lower = 0.0;
  for (std::size_t segment = 0; segment < mFluxBreakpoints.size() - 1;
       ++segment) {
    const Real upper = std::min(amplitude, mFluxBreakpoints[segment + 1]);
    if (upper > lower) {
      const Real slope =
          (mCurrentBreakpoints[segment + 1] - mCurrentBreakpoints[segment]) /
          (mFluxBreakpoints[segment + 1] - mFluxBreakpoints[segment]);
      const Real offset = mCurrentBreakpoints[segment] -
                           slope * mFluxBreakpoints[segment];
      const auto root = [amplitude](Real x) {
        return std::sqrt(std::max(0.0, amplitude * amplitude - x * x));
      };
      const auto x2Primitive = [amplitude](Real x) {
        const Real ratio = std::clamp(x / amplitude, -1.0, 1.0);
        return 0.5 * amplitude * amplitude *
               (std::asin(ratio) - ratio * std::sqrt(std::max(0.0, 1.0 - ratio * ratio)));
      };
      integral += slope * (x2Primitive(upper) - x2Primitive(lower)) +
                  offset * (root(lower) - root(upper));
      lower = upper;
    }
    if (lower >= amplitude)
      break;
  }
  if (lower < amplitude) {
    const auto [slope, offset] =
        slopeAndOffset(mFluxBreakpoints.back() + 1.0);
    const Real ratio = lower / amplitude;
    const Real x2Lower = 0.5 * amplitude * amplitude *
                         (std::asin(ratio) -
                          ratio * std::sqrt(std::max(0.0, 1.0 - ratio * ratio)));
    const Real x2Upper = 0.25 * PI * amplitude * amplitude;
    const Real rootLower =
        std::sqrt(std::max(0.0, amplitude * amplitude - lower * lower));
    integral += slope * (x2Upper - x2Lower) + offset * rootLower;
  }
  return (4.0 / (PI * amplitude)) * integral;
}

Real DP::Ph3::SSN::PiecewiseLinearInductor::fundamentalGain(
    Real fluxPeak) const {
  const Real amplitude = std::abs(fluxPeak);
  if (amplitude <= 1e-12)
    return (mCurrentBreakpoints[1] - mCurrentBreakpoints[0]) /
           (mFluxBreakpoints[1] - mFluxBreakpoints[0]);
  return fundamentalCurrent(amplitude) / amplitude;
}

Bool DP::Ph3::SSN::PiecewiseLinearInductor::updateComponentParameters() {
  Matrix nextC = Matrix::Zero(6, 6);
  Matrix nextF = Matrix::Zero(6, 1);
  for (Int phase = 0; phase < 3; ++phase) {
    const Int re = 2 * phase;
    const Int im = re + 1;
    const Real phiRe = (**mX)(re, 0);
    const Real phiIm = (**mX)(im, 0);
    const Real amplitude = std::hypot(phiRe, phiIm);
    const Real gain = fundamentalGain(amplitude);
    Real gainDerivative = 0.0;
    if (amplitude > 1e-9) {
      const Real delta = std::max(1e-9, amplitude * 1e-5);
      const Real lower = std::max(0.0, amplitude - delta);
      const Real upper = amplitude + delta;
      gainDerivative = (fundamentalGain(upper) - fundamentalGain(lower)) /
                       (upper - lower);
    }
    const Real outer = amplitude > 1e-12 ? gainDerivative / amplitude : 0.0;
    nextC(re, re) = gain + outer * phiRe * phiRe;
    nextC(re, im) = outer * phiRe * phiIm;
    nextC(im, re) = outer * phiIm * phiRe;
    nextC(im, im) = gain + outer * phiIm * phiIm;
    const Real currentRe = gain * phiRe;
    const Real currentIm = gain * phiIm;
    nextF(re, 0) = currentRe -
                   nextC(re, re) * phiRe - nextC(re, im) * phiIm;
    nextF(im, 0) = currentIm -
                   nextC(im, re) * phiRe - nextC(im, im) * phiIm;
  }
  const Bool changed = !mC.isApprox(nextC, 1e-10) || !mF.isApprox(nextF, 1e-10);
  if (changed) {
    mC = std::move(nextC);
    setOutputOffset(nextF);
  }
  return changed;
}

