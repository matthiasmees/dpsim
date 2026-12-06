// SPDX-License-Identifier: MPL-2.0

#include "ComponentParameterEditor.h"
#include "CanvasComponentParameterEditor.h"
#include "CimTransformerParameterEditor.h"
#include "EditableNetworkParameterEditor.h"
#include "Emt3ComponentCatalog.h"
#include "Ieee9BaseComponentParameterEditor.h"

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
  if (isCanvasComponent)
    return CanvasComponentParameterEditor::apply(configuration, kind,
                                                 componentId, key, value);
  if (kind == QStringLiteral("transformer") &&
      templateId == QStringLiteral("cim-import"))
    return CimTransformerParameterEditor::apply(configuration, componentId, key,
                                                value);
  const QVariantList baseComponents =
      configuration.value(QStringLiteral("baseComponents")).toList();
  const bool isIeee9BaseComponent =
      templateId == QStringLiteral("ieee9-pf") &&
      std::any_of(baseComponents.cbegin(), baseComponents.cend(),
                  [&componentId](const QVariant &entry) {
                    return entry.toMap().value(QStringLiteral("id")) ==
                           componentId;
                  });
  if (isIeee9BaseComponent)
    return Ieee9BaseComponentParameterEditor::apply(configuration, componentId,
                                                    key, value);
  return EditableNetworkParameterEditor::apply(configuration, templateId, kind,
                                               componentId, key, value);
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

  if (templateId == QStringLiteral("cim-import") &&
      componentId == QStringLiteral("source"))
    return key == QStringLiteral("sourceVoltageKv") ||
           key == QStringLiteral("sourceResistanceOhm");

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

  if (templateId == QStringLiteral("cim-import") &&
      !itemForId(QStringLiteral("transformers")).isEmpty())
    return CimTransformerParameterEditor::isEditableKey(key);

  const QVariantMap load = itemForId(QStringLiteral("loads"));
  const QVariantMap extraLoad = itemForId(QStringLiteral("extraLoads"));
  if ((!load.isEmpty() && hasNumericValue(load, false)) ||
      (!extraLoad.isEmpty() && hasNumericValue(extraLoad, false))) {
    static const QSet<QString> keys{QStringLiteral("activePowerW"),
                                    QStringLiteral("activePowerKw"),
                                    QStringLiteral("activePowerMw"),
                                    QStringLiteral("reactivePowerVar"),
                                    QStringLiteral("reactivePowerKvar"),
                                    QStringLiteral("reactivePowerMvar"),
                                    QStringLiteral("resistanceOhm"),
                                    QStringLiteral("reactanceOhm")};
    if (templateId == QStringLiteral("ieee9-pf"))
      return key == QStringLiteral("activePowerMw") ||
             key == QStringLiteral("reactivePowerMvar") ||
             key == QStringLiteral("activePowerKw") ||
             key == QStringLiteral("reactivePowerKvar");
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
           key == QStringLiteral("capacitanceF") ||
           key == QStringLiteral("conductanceS");

  const QVariantMap shunt = itemForId(QStringLiteral("shunts"));
  if (!shunt.isEmpty() && hasNumericValue(shunt, false))
    return key == QStringLiteral("conductanceS") ||
           key == QStringLiteral("susceptanceS");

  const QVariantMap transformer = itemForId(QStringLiteral("transformers"));
  const QVariantMap extraTransformer =
      itemForId(QStringLiteral("extraTransformers"));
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
    return !emt3ComponentDescriptor(kind).isEmpty();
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
  static const QSet<QString> shuntFields{QStringLiteral("conductanceS"),
                                         QStringLiteral("susceptanceS")};
  static const QSet<QString> transformerFields{
      QStringLiteral("resistanceOhm"),
      QStringLiteral("inductanceH"),
      QStringLiteral("nominalVoltagePrimaryV"),
      QStringLiteral("nominalVoltageSecondaryV"),
      QStringLiteral("ratioAbs"),
      QStringLiteral("phaseShiftRad"),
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
  if (listKey == QStringLiteral("shunts") || kind == QStringLiteral("shunt"))
    return shuntFields.contains(key);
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
