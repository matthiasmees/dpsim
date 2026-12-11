// SPDX-License-Identifier: MPL-2.0

#include "Ieee9BaseComponentParameterEditor.h"

#include <QSet>
#include <QVariant>

#include <cmath>

namespace Ieee9BaseComponentParameterEditor {
bool supports(const QVariantMap &component, const QString &key) {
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
    return false;
  return supported.contains(key);
}

ComponentParameterEditResult apply(QVariantMap &configuration,
                                   const QString &componentId,
                                   const QString &key, double value) {

  QVariantList baseComponents =
      configuration.value(QStringLiteral("baseComponents")).toList();
  for (QVariant &entry : baseComponents) {
    QVariantMap component = entry.toMap();
    if (component.value(QStringLiteral("id")).toString() != componentId)
      continue;
    const QString componentKind =
        component.value(QStringLiteral("kind")).toString();
    const bool signedReactivePower = key == QStringLiteral("reactivePowerMvar");
    if (!supports(component, key) || (!signedReactivePower && value < 0.0) ||
        std::abs(value) > 1e12 ||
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
          component.value(QStringLiteral("nominalVoltagePrimaryV")).toDouble();
      const double secondary =
          component.value(QStringLiteral("nominalVoltageSecondaryV"))
              .toDouble();
      if (primary > 0.0 && secondary > 0.0)
        component.insert(QStringLiteral("ratioAbs"), primary / secondary);
    }
    entry = component;
    configuration.insert(QStringLiteral("baseComponents"), baseComponents);

    return {true, true,
            QStringLiteral("Updated %1 on %2; run the case to refresh results.")
                .arg(key, componentId)};
  }

  return {};
}
} // namespace Ieee9BaseComponentParameterEditor
