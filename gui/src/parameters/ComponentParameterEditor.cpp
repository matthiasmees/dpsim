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
  if (templateId == QStringLiteral("hvdc-transmission") &&
      (kind == QStringLiteral("converter") ||
       kind == QStringLiteral("ssn-mmc"))) {
    static const QSet<QString> mmcSetpoints{
        QStringLiteral("activePowerW"), QStringLiteral("reactivePowerVar"),
        QStringLiteral("dcVoltageSetpointV")};
    if (!mmcSetpoints.contains(key) || std::abs(value) > 1e12 ||
        (key == QStringLiteral("dcVoltageSetpointV") && value <= 0.0))
      return {};
    QVariantList generators =
        configuration.value(QStringLiteral("generators")).toList();
    bool found = false;
    for (QVariant &entry : generators) {
      QVariantMap generator = entry.toMap();
      if (generator.value(QStringLiteral("id")).toString() != componentId ||
          generator.value(QStringLiteral("modelKind")).toString() !=
              QStringLiteral("ssn-mmc"))
        continue;
      generator.insert(key, value);
      entry = generator;
      found = true;
      break;
    }
    if (!found)
      return {};
    QVariantList converters =
        configuration.value(QStringLiteral("hvdcConverters")).toList();
    found = false;
    for (QVariant &entry : converters) {
      QVariantMap converter = entry.toMap();
      if (converter.value(QStringLiteral("id")).toString() != componentId)
        continue;
      if (key == QStringLiteral("activePowerW"))
        converter.insert(QStringLiteral("dcActivePowerInjectionW"), value);
      else if (key == QStringLiteral("reactivePowerVar"))
        converter.insert(key, value);
      else {
        if (converter.value(QStringLiteral("controls"))
                .toMap()
                .value(QStringLiteral("pPccControl"))
                .toString() != QStringLiteral("udc"))
          return {};
        QVariantMap controls =
            converter.value(QStringLiteral("controls")).toMap();
        controls.insert(QStringLiteral("targetUdcV"), value);
        controls.insert(QStringLiteral("pPccControl"), QStringLiteral("udc"));
        converter.insert(QStringLiteral("controls"), controls);
      }
      entry = converter;
      found = true;
      break;
    }
    if (!found)
      return {};
    configuration.insert(QStringLiteral("generators"), generators);
    configuration.insert(QStringLiteral("hvdcConverters"), converters);
    return {
        true, true,
        QStringLiteral("Updated %1 on MMC station %2.").arg(key, componentId)};
  }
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
  if (templateId == QStringLiteral("hvdc-transmission")) {
    const QVariantList generators =
        configuration.value(QStringLiteral("generators")).toList();
    const QVariantList converters =
        configuration.value(QStringLiteral("hvdcConverters")).toList();
    const bool isMmc = std::any_of(
        generators.cbegin(), generators.cend(),
        [&componentId](const QVariant &entry) {
          const QVariantMap item = entry.toMap();
          return item.value(QStringLiteral("id")).toString() == componentId &&
                 item.value(QStringLiteral("modelKind")).toString() ==
                     QStringLiteral("ssn-mmc");
        });
    if (isMmc) {
      const bool controlsDcVoltage = std::any_of(
          converters.cbegin(), converters.cend(),
          [&componentId](const QVariant &entry) {
            const QVariantMap converter = entry.toMap();
            return converter.value(QStringLiteral("id")).toString() ==
                       componentId &&
                   converter.value(QStringLiteral("controls"))
                           .toMap()
                           .value(QStringLiteral("pPccControl"))
                           .toString() == QStringLiteral("udc");
          });
      return key == QStringLiteral("activePowerW") ||
             key == QStringLiteral("reactivePowerVar") ||
             (key == QStringLiteral("dcVoltageSetpointV") && controlsDcVoltage);
    }
  }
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
    return EditableNetworkParameterEditor::supports(
        templateId, QStringLiteral("source"), componentId, key);

  const QVariantMap canvasComponent =
      itemForId(QStringLiteral("emt3Components"));
  if (!canvasComponent.isEmpty())
    return hasNumericValue(canvasComponent, true);

  if (templateId == QStringLiteral("ieee9-pf")) {
    const QVariantMap component = itemForId(QStringLiteral("baseComponents"));
    if (!component.isEmpty() && hasNumericValue(component, false)) {
      return Ieee9BaseComponentParameterEditor::supports(component, key);
    }
  }

  if (templateId == QStringLiteral("cim-import") &&
      !itemForId(QStringLiteral("transformers")).isEmpty())
    return CimTransformerParameterEditor::isEditableKey(key);

  const QVariantMap load = itemForId(QStringLiteral("loads"));
  const QVariantMap extraLoad = itemForId(QStringLiteral("extraLoads"));
  if ((!load.isEmpty() && hasNumericValue(load, false)) ||
      (!extraLoad.isEmpty() && hasNumericValue(extraLoad, false)))
    return EditableNetworkParameterEditor::supports(
        templateId, QStringLiteral("load"), componentId, key);

  const QVariantMap generator = itemForId(QStringLiteral("generators"));
  if (!generator.isEmpty() && hasNumericValue(generator, false))
    return EditableNetworkParameterEditor::supports(
        templateId, QStringLiteral("source"), componentId, key);

  const QVariantMap line = itemForId(QStringLiteral("lines"));
  const QVariantMap extraLine = itemForId(QStringLiteral("extraLines"));
  if ((!line.isEmpty() && hasNumericValue(line, false)) ||
      (!extraLine.isEmpty() && hasNumericValue(extraLine, false)))
    return EditableNetworkParameterEditor::supports(
        templateId, QStringLiteral("line"), componentId, key);

  const QVariantMap shunt = itemForId(QStringLiteral("shunts"));
  if (!shunt.isEmpty() && hasNumericValue(shunt, false))
    return EditableNetworkParameterEditor::supports(
        templateId, QStringLiteral("shunt"), componentId, key);

  const QVariantMap transformer = itemForId(QStringLiteral("transformers"));
  const QVariantMap extraTransformer =
      itemForId(QStringLiteral("extraTransformers"));
  if (((!transformer.isEmpty() && hasNumericValue(transformer, false)) ||
       (!extraTransformer.isEmpty() &&
        hasNumericValue(extraTransformer, false))) &&
      templateId == QStringLiteral("ieee9-pf"))
    return EditableNetworkParameterEditor::supports(
        templateId, QStringLiteral("transformer"), componentId, key);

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
  if (component.isEmpty() && kind == QStringLiteral("ssn-mmc") &&
      key == QStringLiteral("dcVoltageSetpointV")) {
    for (const QVariant &entry :
         configuration.value(QStringLiteral("hvdcConverters")).toList()) {
      const QVariantMap converter = entry.toMap();
      if (converter.value(QStringLiteral("id")).toString() != componentId)
        continue;
      const QVariantMap controls =
          converter.value(QStringLiteral("controls")).toMap();
      const QVariant target = controls.value(QStringLiteral("targetUdcV"));
      return target.isValid() && target.canConvert<double>();
    }
  }
  if (component.isEmpty())
    return false;

  const QVariantMap parameters =
      component.value(QStringLiteral("parameters")).toMap();
  // Read values from every supported schema location. Imported/CIM and
  // built-in component records do not all use the same nesting convention.
  QVariant value = parameters.value(key);
  if (!value.isValid())
    value = component.value(key);
  if (!value.isValid())
    value =
        component.value(QStringLiteral("modelParameters")).toMap().value(key);
  if (!value.isValid())
    value = component.value(QStringLiteral("controls")).toMap().value(key);
  if (!value.isValid() && key == QStringLiteral("dcVoltageSetpointV"))
    value = component.value(QStringLiteral("controls"))
                .toMap()
                .value(QStringLiteral("targetUdcV"));
  if (!value.isValid() || value.metaType().id() == QMetaType::Bool ||
      !value.canConvert<double>())
    return false;

  if (listKey == QStringLiteral("emt3Components")) {
    return !emt3ComponentDescriptor(kind).isEmpty();
  }

  // The parameter overview is also a model inspector. Keep it data-driven so
  // new SSN models and imported equipment expose their stored numeric values
  // without requiring a second hand-maintained field whitelist.
  if (listKey == QStringLiteral("buses") ||
      listKey == QStringLiteral("layoutBuses") ||
      listKey == QStringLiteral("extraBuses") ||
      listKey == QStringLiteral("dcBuses") ||
      listKey == QStringLiteral("lines") ||
      listKey == QStringLiteral("extraLines") ||
      listKey == QStringLiteral("dcLines") ||
      listKey == QStringLiteral("transformers") ||
      listKey == QStringLiteral("extraTransformers") ||
      listKey == QStringLiteral("loads") ||
      listKey == QStringLiteral("extraLoads") ||
      listKey == QStringLiteral("generators") ||
      listKey == QStringLiteral("shunts") ||
      listKey == QStringLiteral("switches") ||
      listKey == QStringLiteral("hvdcConverters")) {
    static const QSet<QString> layoutOnlyFields{
        QStringLiteral("x"), QStringLiteral("y"), QStringLiteral("rotation"),
        QStringLiteral("rotationDeg"), QStringLiteral("sequenceNumber")};
    if (!layoutOnlyFields.contains(key))
      return true;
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
