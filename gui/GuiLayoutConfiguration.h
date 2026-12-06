// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QVariantMap>

namespace GuiLayoutConfiguration {
inline void markCppTopologyLayoutEdited(QVariantMap &configuration) {
  configuration.insert(QStringLiteral("_cppLayoutEdited"), true);
}

inline void clearCppTopologyLayoutEdited(QVariantMap &configuration) {
  configuration.remove(QStringLiteral("_cppLayoutEdited"));
}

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

inline void clearCppLayoutConnectionPorts(QVariantMap &topology) {
  topology.insert(QStringLiteral("connectionPorts"), QVariantMap{});
  QVariantList components =
      topology.value(QStringLiteral("components")).toList();
  for (QVariant &value : components) {
    QVariantMap component = value.toMap();
    for (const QString &field :
         {QStringLiteral("busPort"), QStringLiteral("fromBusPort"),
          QStringLiteral("toBusPort"), QStringLiteral("componentPortSide"),
          QStringLiteral("fromComponentPortSide"),
          QStringLiteral("toComponentPortSide")})
      component.remove(field);
    value = component;
  }
  topology.insert(QStringLiteral("components"), components);
}
} // namespace GuiLayoutConfiguration
