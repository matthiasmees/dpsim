// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <QVariantMap>

#include <cmath>

namespace GflParameterDefaults {
inline constexpr double referenceVoltageV = 400.0;
inline constexpr double referencePowerVA = 100000.0;
inline constexpr double referenceFrequencyHz = 50.0;
inline constexpr double filterInductanceH = 2e-3;
inline constexpr double filterCapacitanceF = 10e-6;
inline constexpr double filterResistanceOhm = 0.2;
inline constexpr double couplingResistanceOhm = 0.2;
inline constexpr double pllKp = 0.1;
inline constexpr double pllKi = 10.0;
inline constexpr double powerFilterCutoffHz = 20.0;
inline constexpr double powerKp = 1e-3;
inline constexpr double powerKi = 0.1;
inline constexpr double currentKp = 0.2;
inline constexpr double currentKi = 100.0;
} // namespace GflParameterDefaults

struct GflParameters {
  double filterInductanceH = 0.0;
  double filterCapacitanceF = 0.0;
  double filterResistanceOhm = 0.0;
  double couplingResistanceOhm = 0.0;
  double pllKp = 0.0;
  double pllKi = 0.0;
  double powerFilterCutoffHz = 0.0;
  double powerKp = 0.0;
  double powerKi = 0.0;
  double currentKp = 0.0;
  double currentKi = 0.0;
};

// Missing controller values use the same normalized design at any voltage,
// power and frequency base. Explicit values remain in the units entered by
// the model author and are never rescaled.
inline GflParameters scaleGflParameters(const QVariantMap &parameters,
                                        double ratedVoltageV,
                                        double ratedPowerVA,
                                        double frequencyHz) {
  const double voltage = std::isfinite(ratedVoltageV) && ratedVoltageV > 0.0
                             ? ratedVoltageV
                             : GflParameterDefaults::referenceVoltageV;
  const double power = std::isfinite(ratedPowerVA) && ratedPowerVA > 0.0
                           ? ratedPowerVA
                           : GflParameterDefaults::referencePowerVA;
  const double frequency = std::isfinite(frequencyHz) && frequencyHz > 0.0
                               ? frequencyHz
                               : GflParameterDefaults::referenceFrequencyHz;
  const double impedanceScale =
      (voltage / GflParameterDefaults::referenceVoltageV) *
      (voltage / GflParameterDefaults::referenceVoltageV) *
      (GflParameterDefaults::referencePowerVA / power);
  const double frequencyScale =
      GflParameterDefaults::referenceFrequencyHz / frequency;
  const double inverseVoltageScale =
      GflParameterDefaults::referenceVoltageV / voltage;
  const auto value = [&parameters](const QString &key, double fallback) {
    return parameters.value(key, fallback).toDouble();
  };

  GflParameters result;
  result.filterInductanceH = value(QStringLiteral("filterInductanceH"),
                                   GflParameterDefaults::filterInductanceH *
                                       impedanceScale * frequencyScale);
  result.filterCapacitanceF = value(QStringLiteral("filterCapacitanceF"),
                                    GflParameterDefaults::filterCapacitanceF /
                                        (impedanceScale * frequencyScale));
  result.filterResistanceOhm =
      value(QStringLiteral("filterResistanceOhm"),
            GflParameterDefaults::filterResistanceOhm * impedanceScale);
  result.couplingResistanceOhm =
      value(QStringLiteral("couplingResistanceOhm"),
            GflParameterDefaults::couplingResistanceOhm * impedanceScale);
  result.pllKp = value(QStringLiteral("pllKp"),
                       GflParameterDefaults::pllKp * inverseVoltageScale);
  result.pllKi = value(QStringLiteral("pllKi"),
                       GflParameterDefaults::pllKi * inverseVoltageScale);
  result.powerFilterCutoffHz = value(QStringLiteral("powerFilterCutoffHz"),
                                     GflParameterDefaults::powerFilterCutoffHz);
  result.powerKp = value(QStringLiteral("powerKp"),
                         GflParameterDefaults::powerKp * inverseVoltageScale);
  result.powerKi = value(QStringLiteral("powerKi"),
                         GflParameterDefaults::powerKi * inverseVoltageScale);
  result.currentKp = value(QStringLiteral("currentKp"),
                           GflParameterDefaults::currentKp * impedanceScale);
  result.currentKi = value(QStringLiteral("currentKi"),
                           GflParameterDefaults::currentKi * impedanceScale);
  return result;
}
