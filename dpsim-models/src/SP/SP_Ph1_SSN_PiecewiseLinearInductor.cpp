// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0

#include <dpsim-models/SP/SP_Ph1_SSN_Primitives.h>

#include <algorithm>
#include <cmath>
#include <stdexcept>

using namespace CPS;

SP::Ph1::SSN::PiecewiseLinearInductor::PiecewiseLinearInductor(
    String uid, String name, Logger::Level logLevel)
    : SSNTypeV2T(uid, name, logLevel) {}

SimPowerComp<Complex>::Ptr
SP::Ph1::SSN::PiecewiseLinearInductor::clone(String name) {
  auto copy = SharedFactory<PiecewiseLinearInductor>::make(name, mLogLevel);
  copy->setParameters(mNominalFrequency, mFluxBreakpoints, mCurrentBreakpoints);
  return copy;
}

void SP::Ph1::SSN::PiecewiseLinearInductor::setParameters(
    Real nominalFrequency, const std::vector<Real> &fluxBreakpoints,
    const std::vector<Real> &currentBreakpoints) {
  if (!std::isfinite(nominalFrequency) || nominalFrequency <= 0.0)
    throw std::invalid_argument(
        "SP saturable inductor nominal frequency must be positive and finite.");
  if (fluxBreakpoints.size() < 2 ||
      fluxBreakpoints.size() != currentBreakpoints.size())
    throw std::invalid_argument(
        "SP saturable inductor needs matching flux and current breakpoint "
        "arrays with at least two points.");
  constexpr Real originTolerance = 1e-12;
  if (!std::isfinite(fluxBreakpoints.front()) ||
      !std::isfinite(currentBreakpoints.front()) ||
      std::abs(fluxBreakpoints.front()) > originTolerance ||
      std::abs(currentBreakpoints.front()) > originTolerance)
    throw std::invalid_argument(
        "SP saturable inductor characteristic must start at the origin.");
  for (std::size_t k = 0; k + 1 < fluxBreakpoints.size(); ++k) {
    if (!std::isfinite(fluxBreakpoints[k + 1]) ||
        !std::isfinite(currentBreakpoints[k + 1]) ||
        fluxBreakpoints[k + 1] <= fluxBreakpoints[k] ||
        currentBreakpoints[k + 1] <= currentBreakpoints[k])
      throw std::invalid_argument(
          "SP saturable inductor breakpoints must be finite and strictly "
          "increasing.");
  }

  mNominalFrequency = nominalFrequency;
  mFluxBreakpoints = fluxBreakpoints;
  mCurrentBreakpoints = currentBreakpoints;
  const Real omega = 2.0 * PI * nominalFrequency;
  const Real inductance = (fluxBreakpoints[1] - fluxBreakpoints[0]) /
                          (currentBreakpoints[1] - currentBreakpoints[0]);
  MatrixComp a(0, 0), b(0, 1), c(1, 0), d(1, 1), e(0, 1), f(1, 1);
  d(0, 0) = Complex(0.0, -1.0 / (omega * inductance));
  SSNTypeV2T::setParameters(a, b, c, d, e, f);
}

void SP::Ph1::SSN::PiecewiseLinearInductor::initializeFromNodesAndTerminals(
    Real frequency) {
  if (mFluxBreakpoints.size() < 2)
    throw std::logic_error("SP saturable inductor parameters were not set.");
  if (!std::isfinite(frequency) || frequency <= 0.0)
    throw std::invalid_argument(
        "SP saturable inductor frequency must be positive and finite.");

  const Real omega = 2.0 * PI * frequency;
  // SP phasors are RMS, while the piecewise characteristic is defined in
  // peak flux/current. Convert before evaluating its fundamental describing
  // function, then convert the ratio back to RMS admittance.
  const Complex voltage = initialSingleVoltage(1) - initialSingleVoltage(0);
  const Real fluxPeak = std::sqrt(2.0) * std::abs(voltage) / omega;
  const Real gain = fundamentalGain(fluxPeak);
  MatrixComp a(0, 0), b(0, 1), c(1, 0), d(1, 1), e(0, 1), f(1, 1);
  d(0, 0) = Complex(0.0, -gain / omega);
  SSNTypeV2T::setParameters(a, b, c, d, e, f);
  SSNTypeV2T::initializeFromNodesAndTerminals(frequency);
}

Real SP::Ph1::SSN::PiecewiseLinearInductor::fundamentalCurrent(
    Real fluxPeak) const {
  const Real amplitude = std::abs(fluxPeak);
  if (amplitude <= 1e-15)
    return 0.0;

  // Fundamental cosine coefficient for the odd-symmetric i(phi) curve.
  // Integrate each linear segment analytically to avoid timestep-dependent
  // quadrature.
  Real integral = 0.0;
  Real lower = 0.0;
  for (std::size_t segment = 0; segment + 1 < mFluxBreakpoints.size();
       ++segment) {
    const Real upper = std::min(amplitude, mFluxBreakpoints[segment + 1]);
    if (upper > lower) {
      const Real slope =
          (mCurrentBreakpoints[segment + 1] - mCurrentBreakpoints[segment]) /
          (mFluxBreakpoints[segment + 1] - mFluxBreakpoints[segment]);
      const Real offset =
          mCurrentBreakpoints[segment] - slope * mFluxBreakpoints[segment];
      const auto root = [amplitude](Real x) {
        return std::sqrt(std::max(0.0, amplitude * amplitude - x * x));
      };
      const auto x2Primitive = [amplitude](Real x) {
        const Real ratio = std::clamp(x / amplitude, -1.0, 1.0);
        return 0.5 * amplitude * amplitude *
               (std::asin(ratio) -
                ratio * std::sqrt(std::max(0.0, 1.0 - ratio * ratio)));
      };
      integral += slope * (x2Primitive(upper) - x2Primitive(lower)) +
                  offset * (root(lower) - root(upper));
      lower = upper;
    }
    if (lower >= amplitude)
      break;
  }
  if (lower < amplitude) {
    const std::size_t last = mFluxBreakpoints.size() - 2;
    const Real slope =
        (mCurrentBreakpoints[last + 1] - mCurrentBreakpoints[last]) /
        (mFluxBreakpoints[last + 1] - mFluxBreakpoints[last]);
    const Real offset =
        mCurrentBreakpoints[last] - slope * mFluxBreakpoints[last];
    const Real ratio = lower / amplitude;
    const Real x2Lower =
        0.5 * amplitude * amplitude *
        (std::asin(ratio) -
         ratio * std::sqrt(std::max(0.0, 1.0 - ratio * ratio)));
    const Real x2Upper = 0.25 * PI * amplitude * amplitude;
    const Real rootLower =
        std::sqrt(std::max(0.0, amplitude * amplitude - lower * lower));
    integral += slope * (x2Upper - x2Lower) + offset * rootLower;
  }
  return (4.0 / (PI * amplitude)) * integral;
}

Real SP::Ph1::SSN::PiecewiseLinearInductor::fundamentalGain(
    Real fluxPeak) const {
  const Real amplitude = std::abs(fluxPeak);
  if (amplitude <= 1e-12)
    return (mCurrentBreakpoints[1] - mCurrentBreakpoints[0]) /
           (mFluxBreakpoints[1] - mFluxBreakpoints[0]);
  return fundamentalCurrent(amplitude) / amplitude;
}
