// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QStringList>
#include <QVariantMap>

namespace GuiModelIdentifiers {
inline QStringList fromConfiguration(const QVariantMap &configuration) {
  QStringList identifiers;
  for (const QString &key :
       {QStringLiteral("emt3Components"), QStringLiteral("buses"),
        QStringLiteral("lines"), QStringLiteral("loads"),
        QStringLiteral("extraLines"), QStringLiteral("extraLoads"),
        QStringLiteral("extraTransformers")}) {
    for (const QVariant &value : configuration.value(key).toList()) {
      const QVariantMap item = value.toMap();
      const QString id = item.value(QStringLiteral("id")).toString();
      if (!id.isEmpty() && !identifiers.contains(id))
        identifiers.push_back(id);
    }
  }
  const QVariantMap topology =
      configuration.value(QStringLiteral("genericTopology")).toMap();
  for (const QString &key :
       {QStringLiteral("buses"), QStringLiteral("components")}) {
    for (const QVariant &value : topology.value(key).toList()) {
      const QString id = value.toMap().value(QStringLiteral("id")).toString();
      if (!id.isEmpty() && !identifiers.contains(id))
        identifiers.push_back(id);
    }
  }
  return identifiers;
}
} // namespace GuiModelIdentifiers
