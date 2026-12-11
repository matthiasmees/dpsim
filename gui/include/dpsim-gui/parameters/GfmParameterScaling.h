// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <QMetaType>
#include <QVariant>
#include <QVariantMap>

#include <cmath>
#include <limits>

inline constexpr double gfmRadiansPerSecondPerHertz =
    2.0 * 3.14159265358979323846;
inline constexpr double gfmReferencePowerFilterCutoffRadPerSecond = 100.0;
inline constexpr double gfmDefaultPowerFilterCutoffHz =
    gfmReferencePowerFilterCutoffRadPerSecond / gfmRadiansPerSecondPerHertz;

namespace GfmParameterDefaults {
inline constexpr double referenceVoltageV = 400.0;
inline constexpr double referencePowerVA = 100000.0;
inline constexpr double referenceFrequencyHz = 50.0;
inline constexpr double filterInductanceH = 3e-3;
inline constexpr double filterCapacitanceF = 20e-6;
inline constexpr double filterResistanceOhm = 0.05;
inline constexpr double converterResistanceOhm = 0.05;
inline constexpr double virtualInertiaSeconds = 0.2;
inline constexpr double dampingCoefficient = 25.0;
inline constexpr double voltageDroopGain = 1.0 / 15.0;
inline constexpr double reactiveIntegralGain = 0.3;
inline constexpr double reactivePowerDroopGain = 1.0 / 15.0;
inline constexpr double reactiveDroopCutoffHz = 10.0;
inline constexpr double activeDampingGain = 0.0;
inline constexpr double gridCurrentFeedforward = 0.0;
inline constexpr double virtualResistanceOhm = 0.0;
inline constexpr double virtualReactanceOhm = 0.0;
inline constexpr double voltageBandwidthHz = 200.0 / 6.28318530717958647692;
inline constexpr double currentBandwidthHz = 1683.0 / 6.28318530717958647692;
inline constexpr double controllerDamping = 0.70710678118654752440;
} // namespace GfmParameterDefaults

namespace NetworkGeneratorDefaults {
inline constexpr double ratedApparentPowerVA = 100000.0;
inline constexpr double activePowerW = 30000.0;
} // namespace NetworkGeneratorDefaults

namespace GfmParameterDefaults {
inline constexpr double ratedApparentPowerVA =
    NetworkGeneratorDefaults::ratedApparentPowerVA;
inline constexpr double activePowerW = NetworkGeneratorDefaults::activePowerW;
} // namespace GfmParameterDefaults

inline bool isValidGfmModelParameters(const QVariantMap &parameters) {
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
      value(QStringLiteral("activeDampingGain"),
            GfmParameterDefaults::activeDampingGain);
  const double powerFilterCutoffHz = value(
      QStringLiteral("powerFilterCutoffHz"), gfmDefaultPowerFilterCutoffHz);
  const double reactiveDroopCutoffHz =
      value(QStringLiteral("reactiveDroopCutoffHz"),
            GfmParameterDefaults::reactiveDroopCutoffHz);
  const double gridCurrentFeedforward =
      value(QStringLiteral("gridCurrentFeedforward"),
            GfmParameterDefaults::gridCurrentFeedforward);
  const double virtualResistanceOhm =
      value(QStringLiteral("virtualResistanceOhm"),
            GfmParameterDefaults::virtualResistanceOhm);
  const double virtualReactanceOhm =
      value(QStringLiteral("virtualReactanceOhm"),
            GfmParameterDefaults::virtualReactanceOhm);
  const double virtualInertia =
      value(QStringLiteral("virtualInertia"),
            GfmParameterDefaults::virtualInertiaSeconds);
  const double dampingCoefficient =
      value(QStringLiteral("dampingCoefficient"),
            GfmParameterDefaults::dampingCoefficient);
  const double voltageDroopGain = value(QStringLiteral("voltageDroopGain"),
                                        GfmParameterDefaults::voltageDroopGain);
  const double reactiveIntegralGain =
      value(QStringLiteral("reactiveIntegralGain"),
            GfmParameterDefaults::reactiveIntegralGain);
  const double reactivePowerDroopGain =
      value(QStringLiteral("reactivePowerDroopGain"),
            GfmParameterDefaults::reactivePowerDroopGain);
  const double voltageBandwidthHz =
      value(QStringLiteral("voltageBandwidthHz"),
            GfmParameterDefaults::voltageBandwidthHz);
  const double currentBandwidthHz =
      value(QStringLiteral("currentBandwidthHz"),
            GfmParameterDefaults::currentBandwidthHz);
  const double controllerDamping =
      value(QStringLiteral("controllerDamping"),
            GfmParameterDefaults::controllerDamping);
  const auto optionalPositive = [&value, &parameters](const QString &key) {
    if (!parameters.contains(key))
      return true;
    const double candidate = value(key, 0.0);
    return std::isfinite(candidate) && candidate > 0.0;
  };
  const auto optionalNonNegative = [&value, &parameters](const QString &key) {
    if (!parameters.contains(key))
      return true;
    const double candidate = value(key, 0.0);
    return std::isfinite(candidate) && candidate >= 0.0;
  };

  return std::isfinite(virtualInertia) && virtualInertia > 0.0 &&
         std::isfinite(dampingCoefficient) && dampingCoefficient >= 0.0 &&
         std::isfinite(voltageDroopGain) && voltageDroopGain >= 0.0 &&
         std::isfinite(reactiveIntegralGain) && reactiveIntegralGain >= 0.0 &&
         std::isfinite(reactivePowerDroopGain) &&
         reactivePowerDroopGain >= 0.0 && std::isfinite(voltageBandwidthHz) &&
         voltageBandwidthHz > 0.0 && std::isfinite(currentBandwidthHz) &&
         currentBandwidthHz > 0.0 && std::isfinite(controllerDamping) &&
         controllerDamping >= 0.0 && std::isfinite(activeDampingGain) &&
         activeDampingGain >= 0.0 && std::isfinite(powerFilterCutoffHz) &&
         powerFilterCutoffHz > 0.0 && std::isfinite(reactiveDroopCutoffHz) &&
         reactiveDroopCutoffHz >= 0.0 &&
         std::isfinite(gridCurrentFeedforward) &&
         std::isfinite(virtualResistanceOhm) && virtualResistanceOhm >= 0.0 &&
         std::isfinite(virtualReactanceOhm) &&
         optionalPositive(QStringLiteral("filterInductanceH")) &&
         optionalPositive(QStringLiteral("filterCapacitanceF")) &&
         optionalNonNegative(QStringLiteral("filterResistanceOhm")) &&
         optionalPositive(QStringLiteral("converterResistanceOhm"));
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
  double powerFilterCutoffRadPerSecond =
      gfmReferencePowerFilterCutoffRadPerSecond;
  double delayBandwidthRadPerSecond = 0.0;
  double gridCurrentFeedforward = 0.0;
  double virtualResistanceOhm = 0.0;
  double virtualReactanceOhm = 0.0;
  double reactiveDroopCutoffRadPerSecond =
      gfmRadiansPerSecondPerHertz * GfmParameterDefaults::reactiveDroopCutoffHz;
};

inline GfmControllerParameters
scaleGfmControllerParameters(const QVariantMap &parameters,
                             const GfmPhysicalParameters &physical) {
  const double voltageBandwidthRadPerSecond =
      gfmRadiansPerSecondPerHertz *
      parameters
          .value(QStringLiteral("voltageBandwidthHz"),
                 GfmParameterDefaults::voltageBandwidthHz)
          .toDouble();
  const double currentBandwidthRadPerSecond =
      gfmRadiansPerSecondPerHertz *
      parameters
          .value(QStringLiteral("currentBandwidthHz"),
                 GfmParameterDefaults::currentBandwidthHz)
          .toDouble();
  const double damping = parameters
                             .value(QStringLiteral("controllerDamping"),
                                    GfmParameterDefaults::controllerDamping)
                             .toDouble();

  GfmControllerParameters result;
  result.kpVoltage = 2.0 * damping * voltageBandwidthRadPerSecond *
                     physical.filterCapacitanceF;
  result.kiVoltage = voltageBandwidthRadPerSecond *
                     voltageBandwidthRadPerSecond * physical.filterCapacitanceF;
  result.kpCurrent = currentBandwidthRadPerSecond * physical.filterInductanceH;
  result.kiCurrent =
      currentBandwidthRadPerSecond * physical.filterResistanceOhm;
  result.activeDampingGain = parameters
                                 .value(QStringLiteral("activeDampingGain"),
                                        GfmParameterDefaults::activeDampingGain)
                                 .toDouble();
  result.powerFilterCutoffRadPerSecond =
      gfmRadiansPerSecondPerHertz *
      parameters
          .value(QStringLiteral("powerFilterCutoffHz"),
                 gfmDefaultPowerFilterCutoffHz)
          .toDouble();
  result.delayBandwidthRadPerSecond = gfmRadiansPerSecondPerHertz * 20e3 / 1.5;
  result.gridCurrentFeedforward =
      parameters
          .value(QStringLiteral("gridCurrentFeedforward"),
                 GfmParameterDefaults::gridCurrentFeedforward)
          .toDouble();
  result.virtualResistanceOhm =
      parameters
          .value(QStringLiteral("virtualResistanceOhm"),
                 GfmParameterDefaults::virtualResistanceOhm)
          .toDouble();
  result.virtualReactanceOhm =
      parameters
          .value(QStringLiteral("virtualReactanceOhm"),
                 GfmParameterDefaults::virtualReactanceOhm)
          .toDouble();
  result.reactiveDroopCutoffRadPerSecond =
      gfmRadiansPerSecondPerHertz *
      parameters
          .value(QStringLiteral("reactiveDroopCutoffHz"),
                 GfmParameterDefaults::reactiveDroopCutoffHz)
          .toDouble();
  return result;
}

inline GfmPhysicalParameters scaleGfmParameters(const QVariantMap &parameters,
                                                double ratedVoltageV,
                                                double ratedPowerVA,
                                                double frequencyHz) {
  constexpr double referenceOmega =
      2.0 * 3.14159265358979323846 * GfmParameterDefaults::referenceFrequencyHz;
  const double omega = 2.0 * 3.14159265358979323846 * frequencyHz;
  const double impedanceScale =
      std::pow(ratedVoltageV / GfmParameterDefaults::referenceVoltageV, 2) *
      (GfmParameterDefaults::referencePowerVA / ratedPowerVA);
  const double frequencyScale = referenceOmega / omega;
  const double phasePeakVoltage = std::sqrt(2.0 / 3.0) * ratedVoltageV;

  GfmPhysicalParameters result;
  result.filterInductanceH =
      parameters
          .value(QStringLiteral("filterInductanceH"),
                 GfmParameterDefaults::filterInductanceH * impedanceScale *
                     frequencyScale)
          .toDouble();
  result.filterCapacitanceF =
      parameters
          .value(QStringLiteral("filterCapacitanceF"),
                 GfmParameterDefaults::filterCapacitanceF /
                     (impedanceScale * frequencyScale))
          .toDouble();
  result.filterResistanceOhm =
      parameters
          .value(QStringLiteral("filterResistanceOhm"),
                 GfmParameterDefaults::filterResistanceOhm * impedanceScale)
          .toDouble();
  result.converterResistanceOhm =
      parameters
          .value(QStringLiteral("converterResistanceOhm"),
                 GfmParameterDefaults::converterResistanceOhm * impedanceScale)
          .toDouble();

  const double inertiaConstantSeconds =
      parameters
          .value(QStringLiteral("virtualInertia"),
                 GfmParameterDefaults::virtualInertiaSeconds)
          .toDouble();
  result.virtualInertiaKgM2 =
      2.0 * inertiaConstantSeconds * ratedPowerVA / (omega * omega);
  result.dampingCoefficient =
      parameters
          .value(QStringLiteral("dampingCoefficient"),
                 GfmParameterDefaults::dampingCoefficient)
          .toDouble() *
      (ratedPowerVA / GfmParameterDefaults::referencePowerVA) *
      std::pow(referenceOmega / omega, 2);
  result.reactivePowerDroopVoltsPerVar =
      parameters
          .value(QStringLiteral("reactivePowerDroopGain"),
                 GfmParameterDefaults::reactivePowerDroopGain)
          .toDouble() *
      (phasePeakVoltage / ratedPowerVA);
  return result;
}
