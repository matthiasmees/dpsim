// SPDX-License-Identifier: MPL-2.0

#include "CanvasComponentParameterEditor.h"

#include <QMetaType>
#include <QSet>
#include <QVariant>

namespace CanvasComponentParameterEditor {
ComponentParameterEditResult apply(QVariantMap &configuration,
                                   const QString &kind,
                                   const QString &componentId,
                                   const QString &key, double value) {
  const QVariantList canvasComponents =
      configuration.value(QStringLiteral("emt3Components")).toList();

  const QSet<QString> supportedKeys =
      kind == QStringLiteral("pi-line") ||
              kind == QStringLiteral("ssn-pi-line") ||
              kind == QStringLiteral("ssn-rlc") ||
              kind == QStringLiteral("half-decoupling-line")
          ? QSet<QString>{QStringLiteral("resistanceOhm"),
                          QStringLiteral("inductanceH"),
                          QStringLiteral("capacitanceF")}
      : kind == QStringLiteral("rx-line")
          ? QSet<QString>{QStringLiteral("resistanceOhm"),
                          QStringLiteral("inductanceH")}
      : kind == QStringLiteral("resistor")
          ? QSet<QString>{QStringLiteral("resistanceOhm")}
      : kind == QStringLiteral("series-resistor")
          ? QSet<QString>{QStringLiteral("resistanceOhm")}
      : kind == QStringLiteral("transformer") ||
              kind == QStringLiteral("ssn-transformer")
          ? (kind == QStringLiteral("ssn-transformer")
                 ? QSet<QString>{QStringLiteral("nominalVoltagePrimaryV"),
                                 QStringLiteral("nominalVoltageSecondaryV"),
                                 QStringLiteral("ratedPowerVA"),
                                 QStringLiteral("ratioAbs"),
                                 QStringLiteral("phaseShiftRad"),
                                 QStringLiteral("resistanceOhm"),
                                 QStringLiteral("inductanceH"),
                                 QStringLiteral("noLoadCurrentPu"),
                                 QStringLiteral("noLoadLossPu")}
                 : QSet<QString>{QStringLiteral("nominalVoltagePrimaryV"),
                                 QStringLiteral("nominalVoltageSecondaryV"),
                                 QStringLiteral("ratedPowerVA"),
                                 QStringLiteral("ratioAbs"),
                                 QStringLiteral("phaseShiftRad"),
                                 QStringLiteral("resistanceOhm"),
                                 QStringLiteral("inductanceH")})
      : kind == QStringLiteral("inductor")
          ? QSet<QString>{QStringLiteral("inductanceH")}
      : kind == QStringLiteral("piecewise-linear-inductor")
          ? QSet<QString>{QStringLiteral("inductanceH"),
                          QStringLiteral("kneeCurrentA"),
                          QStringLiteral("saturationCurrentA"),
                          QStringLiteral("saturationInductanceH")}
      : kind == QStringLiteral("ssn-inductor")
          ? QSet<QString>{QStringLiteral("inductanceH")}
      : kind == QStringLiteral("ssn-capacitor")
          ? QSet<QString>{QStringLiteral("capacitanceF")}
      : kind == QStringLiteral("capacitor")
          ? QSet<QString>{QStringLiteral("capacitanceF")}
      : kind == QStringLiteral("shunt")
          ? QSet<QString>{QStringLiteral("conductanceS"),
                          QStringLiteral("susceptanceS")}
      : kind == QStringLiteral("series-switch") ||
              kind == QStringLiteral("switch")
          ? QSet<QString>{QStringLiteral("openResistanceOhm"),
                          QStringLiteral("closedResistanceOhm"),
                          QStringLiteral("closed")}
      : kind == QStringLiteral("synchronous-generator-ideal")
          ? QSet<QString>{QStringLiteral("ratedApparentPowerVA"),
                          QStringLiteral("activePowerW"),
                          QStringLiteral("voltageV")}
      : kind == QStringLiteral("synchronous-generator-transient-stability")
          ? QSet<QString>{QStringLiteral("ratedApparentPowerVA"),
                          QStringLiteral("activePowerW"),
                          QStringLiteral("voltageV"),
                          QStringLiteral("inertiaSeconds"),
                          QStringLiteral("resistancePu"),
                          QStringLiteral("transientReactancePu"),
                          QStringLiteral("dampingPu")}
      : kind.startsWith(QStringLiteral("synchronous-generator-")) &&
              (kind.endsWith(QStringLiteral("vbr")) ||
               kind == QStringLiteral("synchronous-generator-4pcm") ||
               kind == QStringLiteral("synchronous-generator-dq-trapezoidal") ||
               kind == QStringLiteral("synchronous-generator-dq-ode"))
          ? ((kind == QStringLiteral("synchronous-generator-dq-trapezoidal") ||
              kind == QStringLiteral("synchronous-generator-dq-ode") ||
              kind == QStringLiteral("synchronous-generator-vbr"))
                 ? QSet<QString>{QStringLiteral("ratedApparentPowerVA"),
                                 QStringLiteral("activePowerW"),
                                 QStringLiteral("voltageV"),
                                 QStringLiteral("inertiaSeconds"),
                                 QStringLiteral("xdPu"), QStringLiteral("xqPu"),
                                 QStringLiteral("xdTransientPu"),
                                 QStringLiteral("xqTransientPu"),
                                 QStringLiteral("td0TransientSeconds"),
                                 QStringLiteral("tq0TransientSeconds"),
                                 QStringLiteral("xdSubtransientPu"),
                                 QStringLiteral("xqSubtransientPu"),
                                 QStringLiteral("td0SubtransientSeconds"),
                                 QStringLiteral("tq0SubtransientSeconds"),
                                 QStringLiteral("poleNumber"),
                                 QStringLiteral("nominalFieldCurrentA"),
                                 QStringLiteral("statorResistancePu"),
                                 QStringLiteral("leakageInductancePu")}
                 : QSet<QString>{QStringLiteral("ratedApparentPowerVA"),
                                 QStringLiteral("activePowerW"),
                                 QStringLiteral("voltageV"),
                                 QStringLiteral("inertiaSeconds"),
                                 QStringLiteral("xdPu"), QStringLiteral("xqPu"),
                                 QStringLiteral("x0Pu"),
                                 QStringLiteral("xdTransientPu"),
                                 QStringLiteral("xqTransientPu"),
                                 QStringLiteral("td0TransientSeconds"),
                                 QStringLiteral("tq0TransientSeconds"),
                                 QStringLiteral("xdSubtransientPu"),
                                 QStringLiteral("xqSubtransientPu"),
                                 QStringLiteral("td0SubtransientSeconds"),
                                 QStringLiteral("tq0SubtransientSeconds"),
                                 QStringLiteral("dampingPu")})
      : kind == QStringLiteral("ssn-gfm")
          ? QSet<QString>{QStringLiteral("ratedApparentPowerVA"),
                          QStringLiteral("activePowerW"),
                          QStringLiteral("voltageV"),
                          QStringLiteral("virtualInertia"),
                          QStringLiteral("dampingCoefficient"),
                          QStringLiteral("voltageDroopGain"),
                          QStringLiteral("reactiveIntegralGain"),
                          QStringLiteral("reactivePowerDroopGain"),
                          QStringLiteral("reactiveDroopCutoffHz"),
                          QStringLiteral("activeDampingGain"),
                          QStringLiteral("powerFilterCutoffHz"),
                          QStringLiteral("gridCurrentFeedforward"),
                          QStringLiteral("virtualResistanceOhm"),
                          QStringLiteral("virtualReactanceOhm")}
      : kind == QStringLiteral("vsi-state-space")
          ? QSet<QString>{QStringLiteral("activePowerW"),
                          QStringLiteral("reactivePowerVar"),
                          QStringLiteral("filterInductanceH"),
                          QStringLiteral("filterCapacitanceF"),
                          QStringLiteral("filterResistanceOhm"),
                          QStringLiteral("couplingResistanceOhm")}
      : kind == QStringLiteral("ssn-gfl") ||
              kind == QStringLiteral("ssn-gfl-split")
          ? QSet<QString>{QStringLiteral("activePowerW"),
                          QStringLiteral("reactivePowerVar"),
                          QStringLiteral("filterInductanceH"),
                          QStringLiteral("filterCapacitanceF"),
                          QStringLiteral("filterResistanceOhm"),
                          QStringLiteral("couplingResistanceOhm"),
                          QStringLiteral("pllKp"),
                          QStringLiteral("pllKi"),
                          QStringLiteral("powerFilterCutoffHz"),
                          QStringLiteral("powerKp"),
                          QStringLiteral("powerKi"),
                          QStringLiteral("currentKp"),
                          QStringLiteral("currentKi")}
      : kind == QStringLiteral("ssn-induction-motor")
          ? QSet<QString>{QStringLiteral("activePowerW"),
                          QStringLiteral("reactivePowerVar"),
                          QStringLiteral("polePairs"),
                          QStringLiteral("statorResistanceOhm"),
                          QStringLiteral("rotorResistanceOhm"),
                          QStringLiteral("statorInductanceH"),
                          QStringLiteral("rotorInductanceH"),
                          QStringLiteral("mutualInductanceH"),
                          QStringLiteral("rotorInertiaKgM2"),
                          QStringLiteral("mechanicalDampingNmS")}
      : kind == QStringLiteral("vsi-voltage-control-vco")
          ? QSet<QString>{QStringLiteral("ratedApparentPowerVA"),
                          QStringLiteral("activePowerW"),
                          QStringLiteral("voltageV"),
                          QStringLiteral("filterInductanceH"),
                          QStringLiteral("filterCapacitanceF"),
                          QStringLiteral("filterResistanceOhm"),
                          QStringLiteral("couplingResistanceOhm")}
      : kind == QStringLiteral("ssn-synchronous-generator") ||
              kind == QStringLiteral("ssn-synchronous-generator-full-order")
          ? QSet<QString>{QStringLiteral("ratedApparentPowerVA"),
                          QStringLiteral("activePowerW"),
                          QStringLiteral("voltageV"),
                          QStringLiteral("inertiaSeconds"),
                          QStringLiteral("resistancePu"),
                          QStringLiteral("xdTransientPu"),
                          QStringLiteral("xqTransientPu"),
                          QStringLiteral("xdPu"),
                          QStringLiteral("xqPu"),
                          QStringLiteral("td0TransientSeconds"),
                          QStringLiteral("tq0TransientSeconds"),
                          QStringLiteral("dampingPu"),
                          QStringLiteral("xdSubtransientPu"),
                          QStringLiteral("xqSubtransientPu"),
                          QStringLiteral("td0SubtransientSeconds"),
                          QStringLiteral("tq0SubtransientSeconds"),
                          QStringLiteral("poleNumber"),
                          QStringLiteral("nominalFieldCurrentA"),
                          QStringLiteral("leakageInductancePu"),
                          QStringLiteral("governorEnabled"),
                          QStringLiteral("governorDroop"),
                          QStringLiteral("governorTimeConstantSeconds"),
                          QStringLiteral("turbineTimeConstantSeconds")}
      : kind == QStringLiteral("pq-load") ||
              kind == QStringLiteral("rx-load") ||
              kind == QStringLiteral("gfl") ||
              kind == QStringLiteral("ssn-gfl") ||
              kind == QStringLiteral("ssn-gfl-split") ||
              kind == QStringLiteral("vsi-average-dq") ||
              kind == QStringLiteral("current-source") ||
              kind == QStringLiteral("controlled-current-source") ||
              kind == QStringLiteral("ssn-impedance-load")
          ? QSet<QString>{QStringLiteral("activePowerW"),
                          QStringLiteral("reactivePowerVar")}
      : kind == QStringLiteral("network-injection") ||
              kind == QStringLiteral("voltage-source") ||
              kind == QStringLiteral("controlled-voltage-source") ||
              kind == QStringLiteral("voltage-source-norton")
          ? (kind == QStringLiteral("voltage-source-norton")
                 ? QSet<QString>{QStringLiteral("voltageV"),
                                 QStringLiteral("resistanceOhm")}
                 : QSet<QString>{QStringLiteral("voltageV")})
          : QSet<QString>{};
  bool hasEditableNativeParameter = false;
  for (const QVariant &entry : canvasComponents) {
    const QVariantMap component = entry.toMap();
    if (component.value(QStringLiteral("id")).toString() != componentId)
      continue;
    const QVariant parameter =
        component.value(QStringLiteral("parameters")).toMap().value(key);
    hasEditableNativeParameter = parameter.isValid() &&
                                 parameter.metaType().id() != QMetaType::Bool &&
                                 parameter.canConvert<double>();
    break;
  }
  const bool signedParameter =
      key == QStringLiteral("susceptanceS") ||
      key == QStringLiteral("reactivePowerVar") ||
      key == QStringLiteral("phaseShiftRad") ||
      key == QStringLiteral("gridCurrentFeedforward") ||
      key == QStringLiteral("virtualReactanceOhm");
  const bool strictlyPositiveParameter =
      ((kind == QStringLiteral("inductor") ||
        kind == QStringLiteral("ssn-inductor")) &&
       key == QStringLiteral("inductanceH")) ||
      ((kind == QStringLiteral("capacitor") ||
        kind == QStringLiteral("ssn-capacitor")) &&
       key == QStringLiteral("capacitanceF")) ||
      ((kind == QStringLiteral("ssn-synchronous-generator") ||
        kind == QStringLiteral("ssn-synchronous-generator-full-order")) &&
       (key == QStringLiteral("governorDroop") ||
        key == QStringLiteral("governorTimeConstantSeconds") ||
        key == QStringLiteral("turbineTimeConstantSeconds")));
  const bool booleanParameter = key == QStringLiteral("closed") ||
                                key == QStringLiteral("governorEnabled");
  if ((!supportedKeys.contains(key) && !hasEditableNativeParameter) ||
      value > 1e12 || (!signedParameter && value < 0.0) || value < -1e12 ||
      (strictlyPositiveParameter && value <= 0.0) ||
      (key == QStringLiteral("governorEnabled") && value != 0.0 &&
       value != 1.0))
    return {};
  if (kind == QStringLiteral("ssn-gfm") &&
      key == QStringLiteral("powerFilterCutoffHz") && value <= 0.0)
    return {};
  QVariantList components =
      configuration.value(QStringLiteral("emt3Components")).toList();
  for (QVariant &entry : components) {
    QVariantMap component = entry.toMap();
    if (component.value(QStringLiteral("id")).toString() != componentId)
      continue;
    QVariantMap parameters =
        component.value(QStringLiteral("parameters")).toMap();
    const QVariant currentValue = parameters.value(key);
    if ((booleanParameter && currentValue.toBool() == (value != 0.0)) ||
        (!booleanParameter && currentValue.isValid() &&
         currentValue.toDouble() == value))
      return {false, true, {}};
    if (booleanParameter)
      parameters.insert(key, value != 0.0);
    else {
      parameters.insert(key, value);
      if ((kind == QStringLiteral("transformer") ||
           kind == QStringLiteral("ssn-transformer")) &&
          (key == QStringLiteral("nominalVoltagePrimaryV") ||
           key == QStringLiteral("nominalVoltageSecondaryV"))) {
        const double primary =
            parameters.value(QStringLiteral("nominalVoltagePrimaryV"), 0.0)
                .toDouble();
        const double secondary =
            parameters.value(QStringLiteral("nominalVoltageSecondaryV"), 0.0)
                .toDouble();
        if (primary > 0.0 && secondary > 0.0)
          parameters.insert(QStringLiteral("ratioAbs"), primary / secondary);
      }
    }
    component.insert(QStringLiteral("parameters"), parameters);
    entry = component;
    configuration.insert(QStringLiteral("emt3Components"), components);

    return {true, true,
            QStringLiteral("Updated %1 on %2.").arg(key, componentId)};
  }
  return {};
}
} // namespace CanvasComponentParameterEditor
