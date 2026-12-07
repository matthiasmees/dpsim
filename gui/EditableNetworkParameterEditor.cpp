// SPDX-License-Identifier: MPL-2.0

#include "EditableNetworkParameterEditor.h"

#include <QSet>
#include <QVariant>

#include <cmath>

namespace {
bool isSignedReactivePowerKey(const QString &key) {
  return key == QStringLiteral("reactivePowerVar") ||
         key == QStringLiteral("reactivePowerKvar") ||
         key == QStringLiteral("reactivePowerMvar");
}
} // namespace

namespace EditableNetworkParameterEditor {
bool supports(const QString &templateId, const QString &kind,
              const QString &componentId, const QString &key) {
  if (kind == QStringLiteral("shunt"))
    return key == QStringLiteral("conductanceS") ||
           key == QStringLiteral("susceptanceS");
  if (kind == QStringLiteral("load")) {
    if (templateId == QStringLiteral("ieee9-pf"))
      return key == QStringLiteral("activePowerMw") ||
             key == QStringLiteral("reactivePowerMvar") ||
             key == QStringLiteral("activePowerKw") ||
             key == QStringLiteral("reactivePowerKvar");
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
  if (kind == QStringLiteral("source")) {
    if (templateId == QStringLiteral("cim-import") &&
        componentId == QStringLiteral("source") &&
        (key == QStringLiteral("sourceVoltageKv") ||
         key == QStringLiteral("sourceResistanceOhm")))
      return true;
    if (templateId == QStringLiteral("ieee9-pf"))
      return false;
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
  if (kind == QStringLiteral("line"))
    return key == QStringLiteral("resistanceOhm") ||
           key == QStringLiteral("inductanceH") ||
           key == QStringLiteral("capacitanceF") ||
           key == QStringLiteral("conductanceS");
  if (kind == QStringLiteral("transformer") &&
      templateId == QStringLiteral("ieee9-pf"))
    return key == QStringLiteral("resistanceOhm") ||
           key == QStringLiteral("inductanceH");
  return false;
}

ComponentParameterEditResult apply(QVariantMap &configuration,
                                   const QString &templateId,
                                   const QString &kind,
                                   const QString &componentId,
                                   const QString &key, double value) {
  if (templateId == QStringLiteral("cim-import") &&
      kind == QStringLiteral("source") &&
      componentId == QStringLiteral("source")) {
    const bool voltage = key == QStringLiteral("sourceVoltageKv");
    const bool resistance = key == QStringLiteral("sourceResistanceOhm");
    if (!supports(templateId, kind, componentId, key) || value <= 0.0 ||
        (voltage && value > 1000.0) || (resistance && value > 1e12))
      return {};
    if (configuration.contains(key) &&
        configuration.value(key).toDouble() == value)
      return {false, true, {}};
    configuration.insert(key, value);
    return {true, true,
            QStringLiteral("Updated %1 on imported grid source; run the case "
                           "to refresh results.")
                .arg(key)};
  }
  if (kind == QStringLiteral("shunt")) {
    if (!supports(templateId, kind, componentId, key) ||
        (key == QStringLiteral("conductanceS") && value < 0.0) ||
        std::abs(value) > 1e12)
      return {};
    QVariantList shunts =
        configuration.value(QStringLiteral("shunts")).toList();
    for (QVariant &entry : shunts) {
      QVariantMap shunt = entry.toMap();
      if (shunt.value(QStringLiteral("id")).toString() != componentId)
        continue;
      if (shunt.contains(key) && shunt.value(key).toDouble() == value)
        return {false, true, {}};
      shunt.insert(key, value);
      entry = shunt;
      configuration.insert(QStringLiteral("shunts"), shunts);
      return {true, true,
              QStringLiteral("Updated %1 on shunt %2.").arg(key, componentId)};
    }
    return {};
  }
  if (kind == QStringLiteral("load") &&
      templateId != QStringLiteral("ieee9-pf")) {
    const bool signedReactivePower = isSignedReactivePowerKey(key);
    if (!supports(templateId, kind, componentId, key) ||
        (!signedReactivePower && value < 0.0) || std::abs(value) > 1e12)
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
    const bool signedReactivePower = isSignedReactivePowerKey(key);
    if (!supports(templateId, kind, componentId, key) ||
        (!signedReactivePower && value < 0.0) || std::abs(value) > 1e12 ||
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
  const bool ieee9 = templateId == QStringLiteral("ieee9-pf");
  const bool isLoad = kind == QStringLiteral("load");
  const bool isLine = kind == QStringLiteral("line");
  const bool isTransformer = kind == QStringLiteral("transformer");
  if (!supports(templateId, kind, componentId, key))
    return {};
  if (isLoad) {
    const bool active = key == QStringLiteral("activePowerMw") ||
                        key == QStringLiteral("activePowerKw");
    if (value < 0.0 || value > (active ? (ieee9 ? 100000.0 : 100000000.0)
                                       : (ieee9 ? 100000.0 : 100000000.0)))
      return {};
  } else if ((isLine && key != QStringLiteral("capacitanceF") &&
              key != QStringLiteral("conductanceS") && value <= 0.0) ||
             (isLine && key == QStringLiteral("capacitanceF") && value < 0.0) ||
             (isLine && key == QStringLiteral("conductanceS") && value < 0.0) ||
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
} // namespace EditableNetworkParameterEditor
