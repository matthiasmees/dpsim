// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QSet>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

#include <algorithm>

namespace GuiModelIdentifiers {
inline QString nextSequentialId(const QVariantList &entries,
                                const QString &prefix) {
  int candidate = 1;
  for (;;) {
    const QString id = prefix + QString::number(candidate);
    const bool exists = std::any_of(
        entries.cbegin(), entries.cend(), [&id](const QVariant &entry) {
          return entry.toMap().value(QStringLiteral("id")).toString() == id;
        });
    if (!exists)
      return id;
    ++candidate;
  }
}

inline QStringList fromConfiguration(const QVariantMap &configuration) {
  QStringList identifiers;
  QSet<QString> seen;
  const auto appendIdentifier = [&identifiers, &seen](const QString &id) {
    if (!id.isEmpty() && !seen.contains(id)) {
      seen.insert(id);
      identifiers.push_back(id);
    }
  };

  for (const QString &key :
       {QStringLiteral("emt3Components"), QStringLiteral("buses"),
        QStringLiteral("lines"), QStringLiteral("extraLines"),
        QStringLiteral("loads"), QStringLiteral("extraLoads"),
        QStringLiteral("generators"), QStringLiteral("transformers"),
        QStringLiteral("extraTransformers"), QStringLiteral("shunts"),
        QStringLiteral("switches")}) {
    for (const QVariant &value : configuration.value(key).toList()) {
      const QVariantMap item = value.toMap();
      appendIdentifier(item.value(QStringLiteral("id")).toString());
    }
  }
  const QVariantMap topology =
      configuration.value(QStringLiteral("genericTopology")).toMap();
  for (const QString &key :
       {QStringLiteral("buses"), QStringLiteral("components")}) {
    for (const QVariant &value : topology.value(key).toList()) {
      appendIdentifier(value.toMap().value(QStringLiteral("id")).toString());
    }
  }
  return identifiers;
}
} // namespace GuiModelIdentifiers
