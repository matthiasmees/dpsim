// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <QMetaType>
#include <QVariant>
#include <QVariantMap>

#include <cmath>
#include <limits>

inline bool isValidGfmControllerConfiguration(const QVariantMap &parameters) {
  const auto value = [&parameters](const QString &key, double fallback) {
    if (!parameters.contains(key))
      return fallback;
    const QVariant raw = parameters.value(key);
    if (raw.metaType().id() == QMetaType::Bool)
      return std::numeric_limits<double>::quiet_NaN();
    bool ok = false;
    const double result = raw.toDouble(&ok);
    return ok ? result : std::numeric_limits<double>::quiet_NaN();
  };
  const double activeDampingGain =
      value(QStringLiteral("activeDampingGain"), 0.0);
  const double powerFilterCutoffHz =
      value(QStringLiteral("powerFilterCutoffHz"), 100.0);
  const double reactiveDroopCutoffHz =
      value(QStringLiteral("reactiveDroopCutoffHz"), 10.0);
  const double gridCurrentFeedforward =
      value(QStringLiteral("gridCurrentFeedforward"), 0.0);
  const double virtualResistanceOhm =
      value(QStringLiteral("virtualResistanceOhm"), 0.0);
  const double virtualReactanceOhm =
      value(QStringLiteral("virtualReactanceOhm"), 0.0);
  return std::isfinite(activeDampingGain) && activeDampingGain >= 0.0 &&
         std::isfinite(powerFilterCutoffHz) && powerFilterCutoffHz > 0.0 &&
         std::isfinite(reactiveDroopCutoffHz) &&
         reactiveDroopCutoffHz >= 0.0 &&
         std::isfinite(gridCurrentFeedforward) &&
         std::isfinite(virtualResistanceOhm) && virtualResistanceOhm >= 0.0 &&
         std::isfinite(virtualReactanceOhm);
}

struct GfmPhysicalParameters {
  double filterInductanceH = 0.0;
  double filterCapacitanceF = 0.0;
  double filterResistanceOhm = 0.0;
  double converterResistanceOhm = 0.0;
  double virtualInertiaKgM2 = 0.0;
  double dampingCoefficient = 0.0;
  double reactivePowerDroopVoltsPerVar = 0.0;
};

// Controller values shared by the DP and EMT GUI builders. Keeping the
// parameter-to-model mapping here prevents the two simulation domains from
// silently acquiring different defaults as the editor evolves.
struct GfmControllerParameters {
  double kpVoltage = 0.0;
  double kiVoltage = 0.0;
  double kpCurrent = 0.0;
  double kiCurrent = 0.0;
  double activeDampingGain = 0.0;
  double powerFilterCutoffHz = 100.0;
  double delayBandwidthRadPerSecond = 0.0;
  double gridCurrentFeedforward = 0.0;
  double virtualResistanceOhm = 0.0;
  double virtualReactanceOhm = 0.0;
  double reactiveDroopCutoffHz = 10.0;
};

inline GfmControllerParameters
scaleGfmControllerParameters(const QVariantMap &parameters,
                             const GfmPhysicalParameters &physical) {
  constexpr double twoPi = 2.0 * 3.14159265358979323846;
  const double voltageBandwidthRadPerSecond =
      twoPi *
      parameters.value(QStringLiteral("voltageBandwidthHz"), 200.0 / twoPi)
          .toDouble();
  const double currentBandwidthRadPerSecond =
      twoPi *
      parameters.value(QStringLiteral("currentBandwidthHz"), 1683.0 / twoPi)
          .toDouble();
  const double damping =
      parameters
          .value(QStringLiteral("controllerDamping"), 1.0 / std::sqrt(2.0))
          .toDouble();

  GfmControllerParameters result;
  result.kpVoltage = 2.0 * damping * voltageBandwidthRadPerSecond *
                     physical.filterCapacitanceF;
  result.kiVoltage = voltageBandwidthRadPerSecond *
                     voltageBandwidthRadPerSecond * physical.filterCapacitanceF;
  result.kpCurrent = currentBandwidthRadPerSecond * physical.filterInductanceH;
  result.kiCurrent =
      currentBandwidthRadPerSecond * physical.filterResistanceOhm;
  result.activeDampingGain =
      parameters.value(QStringLiteral("activeDampingGain"), 0.0).toDouble();
  result.powerFilterCutoffHz =
      parameters.value(QStringLiteral("powerFilterCutoffHz"), 100.0).toDouble();
  result.delayBandwidthRadPerSecond = twoPi * 20e3 / 1.5;
  result.gridCurrentFeedforward =
      parameters.value(QStringLiteral("gridCurrentFeedforward"), 0.0)
          .toDouble();
  result.virtualResistanceOhm =
      parameters.value(QStringLiteral("virtualResistanceOhm"), 0.0).toDouble();
  result.virtualReactanceOhm =
      parameters.value(QStringLiteral("virtualReactanceOhm"), 0.0).toDouble();
  result.reactiveDroopCutoffHz =
      parameters.value(QStringLiteral("reactiveDroopCutoffHz"), 10.0)
          .toDouble();
  return result;
}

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
