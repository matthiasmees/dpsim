// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QVariantMap>

namespace GuiLayoutConfiguration {
inline QVariantMap autoLayoutInputSignature(const QVariantMap &configuration) {
  QVariantMap signature = configuration;
  for (const QString &key :
       {QStringLiteral("diagramPositions"), QStringLiteral("diagramRoutes"),
        QStringLiteral("diagramCanvasWidth"),
        QStringLiteral("diagramCanvasHeight")})
    signature.remove(key);
  for (const QString &key :
       {QStringLiteral("buses"), QStringLiteral("layoutBuses")}) {
    QVariantList buses = signature.value(key).toList();
    for (QVariant &value : buses) {
      QVariantMap bus = value.toMap();
      bus.remove(QStringLiteral("x"));
      bus.remove(QStringLiteral("y"));
      bus.remove(QStringLiteral("rotationDeg"));
      value = bus;
    }
    if (!buses.isEmpty())
      signature.insert(key, buses);
  }
  return signature;
}
} // namespace GuiLayoutConfiguration
