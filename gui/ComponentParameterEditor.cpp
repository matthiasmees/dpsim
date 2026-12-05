// SPDX-License-Identifier: MPL-2.0

#include "ComponentParameterEditor.h"

#include <QMetaType>
#include <QSet>
#include <QVariant>

#include <algorithm>
#include <cmath>

ComponentParameterEditResult ComponentParameterEditor::apply(
    QVariantMap &configuration, const QString &templateId, const QString &kind,
    const QString &componentId, const QString &key, double value) {
  if (!std::isfinite(value))
    return {};
  const QVariantList canvasComponents =
      configuration.value(QStringLiteral("emt3Components")).toList();
  const bool isCanvasComponent =
      templateId == QStringLiteral("emt3-canvas") ||
      std::any_of(canvasComponents.cbegin(), canvasComponents.cend(),
                  [&componentId](const QVariant &entry) {
                    return entry.toMap().value(QStringLiteral("id")) ==
                           componentId;
                  });
  if (isCanvasComponent) {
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
                 kind ==
                     QStringLiteral("synchronous-generator-dq-trapezoidal") ||
                 kind == QStringLiteral("synchronous-generator-dq-ode"))
            ? ((kind ==
                    QStringLiteral("synchronous-generator-dq-trapezoidal") ||
                kind == QStringLiteral("synchronous-generator-dq-ode") ||
                kind == QStringLiteral("synchronous-generator-vbr"))
                   ? QSet<QString>{QStringLiteral("ratedApparentPowerVA"),
                                   QStringLiteral("activePowerW"),
                                   QStringLiteral("voltageV"),
                                   QStringLiteral("inertiaSeconds"),
                                   QStringLiteral("xdPu"),
                                   QStringLiteral("xqPu"),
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
                                   QStringLiteral("xdPu"),
                                   QStringLiteral("xqPu"),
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
        : kind == QStringLiteral("ssn-synchronous-generator")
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
                            QStringLiteral("dampingPu")}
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
      hasEditableNativeParameter =
          parameter.isValid() && parameter.metaType().id() != QMetaType::Bool &&
          parameter.canConvert<double>();
      break;
    }
    const bool signedParameter =
        key == QStringLiteral("susceptanceS") ||
        key == QStringLiteral("phaseShiftRad") ||
        key == QStringLiteral("gridCurrentFeedforward") ||
        key == QStringLiteral("virtualReactanceOhm");
    if ((!supportedKeys.contains(key) && !hasEditableNativeParameter) ||
        value > 1e12 || (!signedParameter && value < 0.0) || value < -1e12)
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
      if ((key == QStringLiteral("closed") &&
           currentValue.toBool() == (value != 0.0)) ||
          (key != QStringLiteral("closed") && currentValue.isValid() &&
           currentValue.toDouble() == value))
        return {false, true, {}};
      if (key == QStringLiteral("closed"))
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
  if (kind == QStringLiteral("transformer") &&
      templateId == QStringLiteral("cim-import")) {
    static const QSet<QString> supportedKeys{
        QStringLiteral("resistanceOhm"),   QStringLiteral("inductanceH"),
        QStringLiteral("ratioAbs"),        QStringLiteral("ratedPowerVA"),
        QStringLiteral("noLoadCurrentPu"), QStringLiteral("noLoadLossPu")};
    if (!supportedKeys.contains(key) || value < 0.0 || value > 1e12 ||
        ((key == QStringLiteral("ratioAbs") ||
          key == QStringLiteral("ratedPowerVA") ||
          key == QStringLiteral("noLoadCurrentPu") ||
          key == QStringLiteral("noLoadLossPu")) &&
         value <= 0.0))
      return {};
    QVariantList transformers =
        configuration.value(QStringLiteral("transformers")).toList();
    for (QVariant &entry : transformers) {
      QVariantMap transformer = entry.toMap();
      if (transformer.value(QStringLiteral("id")).toString() != componentId)
        continue;
      if (transformer.value(key).isValid() &&
          transformer.value(key).toDouble() == value)
        return {false, true, {}};
      transformer.insert(key, value);
      const double resistance =
          transformer.value(QStringLiteral("resistanceOhm")).toDouble();
      const double inductance =
          transformer.value(QStringLiteral("inductanceH")).toDouble();
      const double noLoadCurrent =
          transformer.value(QStringLiteral("noLoadCurrentPu"), 0.01).toDouble();
      const double noLoadLoss =
          transformer.value(QStringLiteral("noLoadLossPu"), 1e-3).toDouble();
      if ((resistance == 0.0 && inductance == 0.0) ||
          !std::isfinite(noLoadCurrent) || !std::isfinite(noLoadLoss) ||
          noLoadLoss <= 0.0 || noLoadCurrent <= noLoadLoss)
        return {};
      entry = transformer;
      configuration.insert(QStringLiteral("transformers"), transformers);
      return {true, true,
              QStringLiteral("Updated %1 on CIM transformer %2; run the case "
                             "to refresh results.")
                  .arg(key, componentId)};
    }
    return {};
  }
  if (kind == QStringLiteral("load")) {
    const QSet<QString> supportedKeys = {QStringLiteral("activePowerW"),
                                         QStringLiteral("activePowerKw"),
                                         QStringLiteral("activePowerMw"),
                                         QStringLiteral("reactivePowerVar"),
                                         QStringLiteral("reactivePowerKvar"),
                                         QStringLiteral("reactivePowerMvar"),
                                         QStringLiteral("resistanceOhm"),
                                         QStringLiteral("reactanceOhm")};
    if (!supportedKeys.contains(key) || value < 0.0 || value > 1e12)
      return {};
    QVariantList loads = configuration.value(QStringLiteral("loads")).toList();
    for (QVariant &entry : loads) {
      QVariantMap load = entry.toMap();
      if (load.value(QStringLiteral("id")).toString() != componentId)
        continue;
      if (load.contains(key) && load.value(key).toDouble() == value)
        return {false, true, {}};
      load.insert(key, value);
      entry = load;
      configuration.insert(QStringLiteral("loads"), loads);

      return {true, true,
              QStringLiteral(
                  "Updated %1 on load %2; run the case to refresh results.")
                  .arg(key, componentId)};
    }
    return {};
  }
  if (kind == QStringLiteral("source") &&
      templateId != QStringLiteral("ieee9-pf")) {
    const QSet<QString> supportedKeys = {
        QStringLiteral("activePowerW"),
        QStringLiteral("activePowerKw"),
        QStringLiteral("activePowerMw"),
        QStringLiteral("reactivePowerVar"),
        QStringLiteral("reactivePowerKvar"),
        QStringLiteral("reactivePowerMvar"),
        QStringLiteral("activePowerSetpointW"),
        QStringLiteral("activePowerSetpointKw"),
        QStringLiteral("activePowerSetpointMw"),
        QStringLiteral("reactivePowerSetpointVar"),
        QStringLiteral("reactivePowerSetpointKvar"),
        QStringLiteral("reactivePowerSetpointMvar"),
        QStringLiteral("voltageV"),
        QStringLiteral("voltageSetpointV"),
        QStringLiteral("ratedPowerVA"),
        QStringLiteral("ratedPowerKVA"),
        QStringLiteral("ratedPowerMVA"),
        QStringLiteral("resistanceOhm"),
        QStringLiteral("reactanceOhm"),
        QStringLiteral("reactancePu")};
    if (!supportedKeys.contains(key) || value < 0.0 || value > 1e12 ||
        ((key.contains(QStringLiteral("voltage"), Qt::CaseInsensitive) ||
          key.startsWith(QStringLiteral("ratedPower"))) &&
         value <= 0.0))
      return {};
    QVariantList generators =
        configuration.value(QStringLiteral("generators")).toList();
    for (QVariant &entry : generators) {
      QVariantMap generator = entry.toMap();
      if (generator.value(QStringLiteral("id")).toString() != componentId)
        continue;
      if (generator.contains(key) && generator.value(key).toDouble() == value)
        return {false, true, {}};
      generator.insert(key, value);
      entry = generator;
      configuration.insert(QStringLiteral("generators"), generators);

      return {
          true, true,
          QStringLiteral(
              "Updated %1 on generator %2; run the case to refresh results.")
              .arg(key, componentId)};
    }
    return {};
  }
  if (templateId == QStringLiteral("ieee9-pf")) {
    QVariantList baseComponents =
        configuration.value(QStringLiteral("baseComponents")).toList();
    for (QVariant &entry : baseComponents) {
      QVariantMap component = entry.toMap();
      if (component.value(QStringLiteral("id")).toString() != componentId)
        continue;
      const QString componentKind =
          component.value(QStringLiteral("kind")).toString();
      const QSet<QString> supported =
          componentKind == QStringLiteral("load")
              ? QSet<QString>{QStringLiteral("activePowerMw"),
                              QStringLiteral("reactivePowerMvar")}
          : componentKind == QStringLiteral("line")
              ? QSet<QString>{QStringLiteral("resistanceOhm"),
                              QStringLiteral("inductanceH"),
                              QStringLiteral("capacitanceF"),
                              QStringLiteral("conductanceS")}
          : componentKind == QStringLiteral("transformer")
              ? QSet<QString>{QStringLiteral("nominalVoltagePrimaryV"),
                              QStringLiteral("nominalVoltageSecondaryV"),
                              QStringLiteral("ratioAbs"),
                              QStringLiteral("resistanceOhm"),
                              QStringLiteral("inductanceH")}
          : componentKind == QStringLiteral("source")
              ? QSet<QString>{QStringLiteral("activePowerKw"),
                              QStringLiteral("voltageV"),
                              QStringLiteral("ratedPowerKVA")}
              : QSet<QString>{};
      if (componentKind == QStringLiteral("source") &&
          key == QStringLiteral("activePowerKw") &&
          component.value(QStringLiteral("busType")).toString() ==
              QStringLiteral("Slack"))
        return {};
      if (!supported.contains(key) || value < 0.0 || value > 1e12 ||
          ((key.contains(QStringLiteral("Voltage")) ||
            key == QStringLiteral("voltageV") ||
            key == QStringLiteral("inductanceH") ||
            key == QStringLiteral("resistanceOhm") ||
            key == QStringLiteral("ratioAbs")) &&
           value <= 0.0))
        return {};
      if (component.contains(key) && component.value(key).toDouble() == value)
        return {false, true, {}};
      component.insert(key, value);
      if (componentKind == QStringLiteral("transformer") &&
          (key == QStringLiteral("nominalVoltagePrimaryV") ||
           key == QStringLiteral("nominalVoltageSecondaryV"))) {
        const double primary =
            component.value(QStringLiteral("nominalVoltagePrimaryV"))
                .toDouble();
        const double secondary =
            component.value(QStringLiteral("nominalVoltageSecondaryV"))
                .toDouble();
        if (primary > 0.0 && secondary > 0.0)
          component.insert(QStringLiteral("ratioAbs"), primary / secondary);
      }
      entry = component;
      configuration.insert(QStringLiteral("baseComponents"), baseComponents);

      return {
          true, true,
          QStringLiteral("Updated %1 on %2; run the case to refresh results.")
              .arg(key, componentId)};
    }
  }
  const bool ieee9 = templateId == QStringLiteral("ieee9-pf");
  const bool isLoad = kind == QStringLiteral("load");
  const bool isLine = kind == QStringLiteral("line");
  const bool isTransformer = kind == QStringLiteral("transformer");
  if ((isLoad && key != QStringLiteral("activePowerMw") &&
       key != QStringLiteral("reactivePowerMvar") &&
       key != QStringLiteral("activePowerKw") &&
       key != QStringLiteral("reactivePowerKvar")) ||
      (isLine && key != QStringLiteral("resistanceOhm") &&
       key != QStringLiteral("inductanceH") &&
       key != QStringLiteral("capacitanceF")) ||
      (isTransformer && (!ieee9 || (key != QStringLiteral("resistanceOhm") &&
                                    key != QStringLiteral("inductanceH")))) ||
      (!isLoad && !isLine && !isTransformer))
    return {};
  if (isLoad) {
    const bool active = key == QStringLiteral("activePowerMw") ||
                        key == QStringLiteral("activePowerKw");
    if (value < 0.0 || value > (active ? (ieee9 ? 100000.0 : 100000000.0)
                                       : (ieee9 ? 100000.0 : 100000000.0)))
      return {};
  } else if ((isLine && key != QStringLiteral("capacitanceF") &&
              value <= 0.0) ||
             (isLine && key == QStringLiteral("capacitanceF") && value < 0.0) ||
             (isTransformer && value < 0.0) || value > 1000.0) {
    return {};
  }
  const QString listKey =
      isLoad ? (ieee9 ? QStringLiteral("extraLoads") : QStringLiteral("loads"))
             : (isTransformer ? QStringLiteral("extraTransformers")
                              : (ieee9 ? QStringLiteral("extraLines")
                                       : QStringLiteral("lines")));
  QVariantList items = configuration.value(listKey).toList();
  for (QVariant &entry : items) {
    QVariantMap item = entry.toMap();
    if (item.value(QStringLiteral("id")).toString() != componentId)
      continue;
    if (item.contains(key) && item.value(key).toDouble() == value)
      return {false, true, {}};
    item.insert(key, value);
    entry = item;
    configuration.insert(listKey, items);

    return {true, true,
            QStringLiteral("Updated %1 on %2.").arg(key, componentId)};
  }

  return {};
}

bool ComponentParameterEditor::isEditable(const QVariantMap &configuration,
                                          const QString &templateId,
                                          const QString &componentId,
                                          const QString &key) {
  const auto itemForId = [&configuration,
                          &componentId](const QString &listKey) -> QVariantMap {
    for (const QVariant &entry : configuration.value(listKey).toList()) {
      const QVariantMap item = entry.toMap();
      if (item.value(QStringLiteral("id")).toString() == componentId)
        return item;
    }
    return {};
  };
  const auto hasNumericValue = [&key](const QVariantMap &item,
                                      bool nestedParameters) {
    const QVariantMap values =
        nestedParameters ? item.value(QStringLiteral("parameters")).toMap()
                         : item;
    const QVariant value = values.value(key);
    return value.isValid() && value.metaType().id() != QMetaType::Bool &&
           value.canConvert<double>();
  };

  const QVariantMap canvasComponent =
      itemForId(QStringLiteral("emt3Components"));
  if (!canvasComponent.isEmpty())
    return hasNumericValue(canvasComponent, true);

  if (templateId == QStringLiteral("ieee9-pf")) {
    const QVariantMap component = itemForId(QStringLiteral("baseComponents"));
    if (!component.isEmpty() && hasNumericValue(component, false)) {
      const QString kind = component.value(QStringLiteral("kind")).toString();
      const QSet<QString> supported =
          kind == QStringLiteral("load")
              ? QSet<QString>{QStringLiteral("activePowerMw"),
                              QStringLiteral("reactivePowerMvar")}
          : kind == QStringLiteral("line")
              ? QSet<QString>{QStringLiteral("resistanceOhm"),
                              QStringLiteral("inductanceH"),
                              QStringLiteral("capacitanceF"),
                              QStringLiteral("conductanceS")}
          : kind == QStringLiteral("transformer")
              ? QSet<QString>{QStringLiteral("nominalVoltagePrimaryV"),
                              QStringLiteral("nominalVoltageSecondaryV"),
                              QStringLiteral("ratioAbs"),
                              QStringLiteral("resistanceOhm"),
                              QStringLiteral("inductanceH")}
          : kind == QStringLiteral("source")
              ? QSet<QString>{QStringLiteral("activePowerKw"),
                              QStringLiteral("voltageV"),
                              QStringLiteral("ratedPowerKVA")}
              : QSet<QString>{};
      if (kind == QStringLiteral("source") &&
          key == QStringLiteral("activePowerKw") &&
          component.value(QStringLiteral("busType")).toString() ==
              QStringLiteral("Slack"))
        return false;
      return supported.contains(key);
    }
  }

  const QVariantMap load = itemForId(QStringLiteral("loads"));
  if (!load.isEmpty() && hasNumericValue(load, false)) {
    static const QSet<QString> keys{QStringLiteral("activePowerW"),
                                    QStringLiteral("activePowerKw"),
                                    QStringLiteral("activePowerMw"),
                                    QStringLiteral("reactivePowerVar"),
                                    QStringLiteral("reactivePowerKvar"),
                                    QStringLiteral("reactivePowerMvar"),
                                    QStringLiteral("resistanceOhm"),
                                    QStringLiteral("reactanceOhm")};
    return keys.contains(key);
  }

  const QVariantMap generator = itemForId(QStringLiteral("generators"));
  if (!generator.isEmpty() && hasNumericValue(generator, false) &&
      templateId != QStringLiteral("ieee9-pf")) {
    static const QSet<QString> keys{QStringLiteral("activePowerW"),
                                    QStringLiteral("activePowerKw"),
                                    QStringLiteral("activePowerMw"),
                                    QStringLiteral("reactivePowerVar"),
                                    QStringLiteral("reactivePowerKvar"),
                                    QStringLiteral("reactivePowerMvar"),
                                    QStringLiteral("activePowerSetpointW"),
                                    QStringLiteral("activePowerSetpointKw"),
                                    QStringLiteral("activePowerSetpointMw"),
                                    QStringLiteral("reactivePowerSetpointVar"),
                                    QStringLiteral("reactivePowerSetpointKvar"),
                                    QStringLiteral("reactivePowerSetpointMvar"),
                                    QStringLiteral("voltageV"),
                                    QStringLiteral("voltageSetpointV"),
                                    QStringLiteral("ratedPowerVA"),
                                    QStringLiteral("ratedPowerKVA"),
                                    QStringLiteral("ratedPowerMVA"),
                                    QStringLiteral("resistanceOhm"),
                                    QStringLiteral("reactanceOhm"),
                                    QStringLiteral("reactancePu")};
    return keys.contains(key);
  }

  const QVariantMap line = itemForId(QStringLiteral("lines"));
  const QVariantMap extraLine = itemForId(QStringLiteral("extraLines"));
  if ((!line.isEmpty() && hasNumericValue(line, false)) ||
      (!extraLine.isEmpty() && hasNumericValue(extraLine, false)))
    return key == QStringLiteral("resistanceOhm") ||
           key == QStringLiteral("inductanceH") ||
           key == QStringLiteral("capacitanceF");

  const QVariantMap transformer = itemForId(QStringLiteral("transformers"));
  const QVariantMap extraTransformer =
      itemForId(QStringLiteral("extraTransformers"));
  if (!transformer.isEmpty() && hasNumericValue(transformer, false) &&
      templateId == QStringLiteral("cim-import")) {
    static const QSet<QString> keys{
        QStringLiteral("resistanceOhm"),   QStringLiteral("inductanceH"),
        QStringLiteral("ratioAbs"),        QStringLiteral("ratedPowerVA"),
        QStringLiteral("noLoadCurrentPu"), QStringLiteral("noLoadLossPu")};
    return keys.contains(key);
  }
  if (((!transformer.isEmpty() && hasNumericValue(transformer, false)) ||
       (!extraTransformer.isEmpty() &&
        hasNumericValue(extraTransformer, false))) &&
      templateId == QStringLiteral("ieee9-pf"))
    return key == QStringLiteral("resistanceOhm") ||
           key == QStringLiteral("inductanceH");

  return false;
}

bool ComponentParameterEditor::isDisplayable(const QVariantMap &configuration,
                                             const QString &componentId,
                                             const QString &key,
                                             const QString &kind,
                                             const QString &listKey) {
  QVariantMap component;
  for (const QVariant &entry : configuration.value(listKey).toList()) {
    const QVariantMap candidate = entry.toMap();
    if (candidate.value(QStringLiteral("id")).toString() == componentId) {
      component = candidate;
      break;
    }
  }
  if (component.isEmpty())
    return false;

  const QVariantMap parameters =
      component.value(QStringLiteral("parameters")).toMap();
  const QVariant value = component.contains(QStringLiteral("parameters"))
                             ? parameters.value(key)
                             : component.value(key);
  if (!value.isValid() || value.metaType().id() == QMetaType::Bool ||
      !value.canConvert<double>())
    return false;

  if (listKey == QStringLiteral("emt3Components")) {
    static const QSet<QString> kinds{
        QStringLiteral("pi-line"),
        QStringLiteral("ssn-pi-line"),
        QStringLiteral("ssn-rlc"),
        QStringLiteral("half-decoupling-line"),
        QStringLiteral("rx-line"),
        QStringLiteral("resistor"),
        QStringLiteral("series-resistor"),
        QStringLiteral("transformer"),
        QStringLiteral("ssn-transformer"),
        QStringLiteral("inductor"),
        QStringLiteral("piecewise-linear-inductor"),
        QStringLiteral("ssn-inductor"),
        QStringLiteral("ssn-capacitor"),
        QStringLiteral("capacitor"),
        QStringLiteral("shunt"),
        QStringLiteral("series-switch"),
        QStringLiteral("switch"),
        QStringLiteral("synchronous-generator-ideal"),
        QStringLiteral("synchronous-generator-transient-stability"),
        QStringLiteral("ssn-synchronous-generator"),
        QStringLiteral("ssn-gfm"),
        QStringLiteral("ssn-induction-motor"),
        QStringLiteral("gfl"),
        QStringLiteral("ssn-gfl"),
        QStringLiteral("ssn-gfl-split"),
        QStringLiteral("vsi-average-dq"),
        QStringLiteral("vsi-state-space"),
        QStringLiteral("vsi-voltage-control-vco"),
        QStringLiteral("pq-load"),
        QStringLiteral("rx-load"),
        QStringLiteral("current-source"),
        QStringLiteral("controlled-current-source"),
        QStringLiteral("ssn-impedance-load"),
        QStringLiteral("network-injection"),
        QStringLiteral("voltage-source"),
        QStringLiteral("controlled-voltage-source"),
        QStringLiteral("voltage-source-norton")};
    return kinds.contains(kind);
  }

  static const QSet<QString> loadFields{
      QStringLiteral("activePowerW"),      QStringLiteral("activePowerKw"),
      QStringLiteral("activePowerMw"),     QStringLiteral("reactivePowerVar"),
      QStringLiteral("reactivePowerKvar"), QStringLiteral("reactivePowerMvar"),
      QStringLiteral("resistanceOhm"),     QStringLiteral("reactanceOhm"),
      QStringLiteral("impedanceOhm")};
  static const QSet<QString> lineFields{
      QStringLiteral("resistanceOhm"), QStringLiteral("inductanceH"),
      QStringLiteral("capacitanceF"), QStringLiteral("conductanceS")};
  static const QSet<QString> transformerFields{
      QStringLiteral("resistanceOhm"),
      QStringLiteral("inductanceH"),
      QStringLiteral("nominalVoltagePrimaryV"),
      QStringLiteral("nominalVoltageSecondaryV"),
      QStringLiteral("ratioAbs"),
      QStringLiteral("ratedPowerVA"),
      QStringLiteral("noLoadCurrentPu"),
      QStringLiteral("noLoadLossPu")};
  static const QSet<QString> sourceFields{
      QStringLiteral("activePowerW"),
      QStringLiteral("activePowerKw"),
      QStringLiteral("activePowerMw"),
      QStringLiteral("reactivePowerVar"),
      QStringLiteral("reactivePowerKvar"),
      QStringLiteral("reactivePowerMvar"),
      QStringLiteral("activePowerSetpointW"),
      QStringLiteral("activePowerSetpointKw"),
      QStringLiteral("activePowerSetpointMw"),
      QStringLiteral("reactivePowerSetpointVar"),
      QStringLiteral("reactivePowerSetpointKvar"),
      QStringLiteral("reactivePowerSetpointMvar"),
      QStringLiteral("voltageV"),
      QStringLiteral("voltageSetpointV"),
      QStringLiteral("ratedPowerVA"),
      QStringLiteral("ratedPowerKVA"),
      QStringLiteral("ratedPowerMVA"),
      QStringLiteral("resistanceOhm"),
      QStringLiteral("reactanceOhm"),
      QStringLiteral("reactancePu")};
  if (kind == QStringLiteral("load"))
    return loadFields.contains(key);
  if (kind == QStringLiteral("line"))
    return lineFields.contains(key);
  if (kind == QStringLiteral("transformer"))
    return transformerFields.contains(key);
  if (kind == QStringLiteral("source"))
    return sourceFields.contains(key);
  return false;
}

bool ComponentParameterEditor::applyBatch(QVariantMap &configuration,
                                          const QString &templateId,
                                          const QVariantList &edits,
                                          QStringList *logMessages) {
  if (edits.isEmpty())
    return false;

  QVariantMap candidate = configuration;
  QStringList messages;
  for (const QVariant &entry : edits) {
    const QVariantMap edit = entry.toMap();
    const QString kind = edit.value(QStringLiteral("kind")).toString();
    const QString componentId = edit.value(QStringLiteral("id")).toString();
    const QString key = edit.value(QStringLiteral("key")).toString();
    bool ok = false;
    const double value = edit.value(QStringLiteral("value")).toDouble(&ok);
    if (!ok || componentId.isEmpty() || key.isEmpty())
      return false;

    const ComponentParameterEditResult result =
        apply(candidate, templateId, kind, componentId, key, value);
    if (!result.accepted)
      return false;
    if (result.changed && logMessages && !result.logMessage.isEmpty())
      messages.push_back(result.logMessage);
  }

  configuration.swap(candidate);
  if (logMessages)
    *logMessages = messages;
  return true;
}
