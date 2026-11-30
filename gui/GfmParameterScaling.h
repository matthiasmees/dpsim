// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <QVariantMap>

#include <cmath>

struct GfmPhysicalParameters {
  double filterInductanceH = 0.0;
  double filterCapacitanceF = 0.0;
  double filterResistanceOhm = 0.0;
  double converterResistanceOhm = 0.0;
  double virtualInertiaKgM2 = 0.0;
  double dampingCoefficient = 0.0;
  double reactivePowerDroopVoltsPerVar = 0.0;
};

inline GfmPhysicalParameters scaleGfmParameters(const QVariantMap &parameters,
                                                double ratedVoltageV,
                                                double ratedPowerVA,
                                                double frequencyHz) {
  constexpr double referenceVoltageV = 400.0;
  constexpr double referencePowerVA = 100e3;
  constexpr double referenceFrequencyHz = 50.0;
  constexpr double referenceOmega =
      2.0 * 3.14159265358979323846 * referenceFrequencyHz;
  const double omega = 2.0 * 3.14159265358979323846 * frequencyHz;
  const double impedanceScale = std::pow(ratedVoltageV / referenceVoltageV, 2) *
                                (referencePowerVA / ratedPowerVA);
  const double frequencyScale = referenceOmega / omega;
  const double phasePeakVoltage = std::sqrt(2.0 / 3.0) * ratedVoltageV;

  GfmPhysicalParameters result;
  result.filterInductanceH = parameters
                                 .value(QStringLiteral("filterInductanceH"),
                                        3e-3 * impedanceScale * frequencyScale)
                                 .toDouble();
  result.filterCapacitanceF =
      parameters
          .value(QStringLiteral("filterCapacitanceF"),
                 20e-6 / (impedanceScale * frequencyScale))
          .toDouble();
  result.filterResistanceOhm =
      parameters
          .value(QStringLiteral("filterResistanceOhm"), 0.05 * impedanceScale)
          .toDouble();
  result.converterResistanceOhm =
      parameters
          .value(QStringLiteral("converterResistanceOhm"),
                 0.05 * impedanceScale)
          .toDouble();

  const double inertiaConstantSeconds =
      parameters.value(QStringLiteral("virtualInertia"), 0.2).toDouble();
  result.virtualInertiaKgM2 =
      2.0 * inertiaConstantSeconds * ratedPowerVA / (omega * omega);
  result.dampingCoefficient =
      parameters.value(QStringLiteral("dampingCoefficient"), 25.0).toDouble() *
      (ratedPowerVA / referencePowerVA) * std::pow(referenceOmega / omega, 2);
  result.reactivePowerDroopVoltsPerVar =
      parameters.value(QStringLiteral("reactivePowerDroopGain"), 1.0 / 15.0)
          .toDouble() *
      (phasePeakVoltage / ratedPowerVA);
  return result;
}
