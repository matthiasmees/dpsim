// SPDX-License-Identifier: MPL-2.0

#include "GuiLayoutResultApplier.h"

#include "GuiLayoutOrientation.h"

#include <QVariantList>

namespace GuiLayoutResultApplier {
namespace {

void applyConnectionPort(QVariantMap &component,
                         const QVariantMap &connectionPorts,
                         const QString &componentId, const QString &busId,
                         const QString &busPortField,
                         const QString &componentPortField) {
  const QVariantMap ports =
      connectionPorts.value(componentId + QLatin1Char('|') + busId).toMap();
  if (ports.isEmpty())
    return;
  component.insert(busPortField, ports.value(QStringLiteral("busPort")));
  component.insert(componentPortField,
                   ports.value(QStringLiteral("componentPort")));
}

} // namespace

void applyCppTopology(QVariantMap &configuration, const QVariantMap &rendered) {
  QVariantMap topology =
      configuration.value(QStringLiteral("genericTopology")).toMap();
  QVariantMap positions = rendered.value(QStringLiteral("positions")).toMap();
  QVariantList buses = topology.value(QStringLiteral("buses")).toList();
  for (QVariant &value : buses) {
    QVariantMap bus = value.toMap();
    const QString key =
        QStringLiteral("bus:") + bus.value(QStringLiteral("id")).toString();
    if (!positions.contains(key))
      continue;
    const QVariantMap point = positions.take(key).toMap();
    for (const QString &field :
         {QStringLiteral("x"), QStringLiteral("y"),
          QStringLiteral("rotationDeg"), QStringLiteral("busbarLength")}) {
      if (point.contains(field))
        bus.insert(field, point.value(field));
    }
    value = bus;
  }

  QVariantList components =
      topology.value(QStringLiteral("components")).toList();
  const QVariantMap connectionPorts =
      rendered.value(QStringLiteral("connectionPorts")).toMap();
  for (QVariant &value : components) {
    QVariantMap component = value.toMap();
    const QString id = component.value(QStringLiteral("id")).toString();
    const QString key = QStringLiteral("component:") + id;
    if (!positions.contains(key))
      continue;
    const QVariantMap point = positions.value(key).toMap();
    for (const QString &field : {QStringLiteral("x"), QStringLiteral("y"),
                                 QStringLiteral("rotationDeg")}) {
      if (point.contains(field))
        component.insert(field, point.value(field));
    }

    const QString from = component.value(QStringLiteral("from")).toString();
    const QString to = component.value(QStringLiteral("to")).toString();
    const QString bus = component.value(QStringLiteral("bus")).toString();
    if (!from.isEmpty() && !to.isEmpty()) {
      applyConnectionPort(component, connectionPorts, id, from,
                          QStringLiteral("fromBusPort"),
                          QStringLiteral("fromComponentPortSide"));
      applyConnectionPort(component, connectionPorts, id, to,
                          QStringLiteral("toBusPort"),
                          QStringLiteral("toComponentPortSide"));
    } else if (!bus.isEmpty()) {
      applyConnectionPort(component, connectionPorts, id, bus,
                          QStringLiteral("busPort"),
                          QStringLiteral("componentPortSide"));
    }
    value = component;
  }

  topology.insert(QStringLiteral("buses"), buses);
  topology.insert(QStringLiteral("components"), components);
  // Keep the selected terminal/side assignments; the canvas draws live routes
  // from these values, including after the first frame and subsequent edits.
  topology.insert(QStringLiteral("routes"),
                  rendered.value(QStringLiteral("routes")));
  topology.insert(QStringLiteral("connectionPorts"), connectionPorts);
  topology.insert(QStringLiteral("routesUseIecPorts"), false);
  topology.insert(QStringLiteral("canvasWidth"),
                  rendered.value(QStringLiteral("canvasWidth")));
  topology.insert(QStringLiteral("canvasHeight"),
                  rendered.value(QStringLiteral("canvasHeight")));
  configuration.insert(QStringLiteral("genericTopology"), topology);
}

void applyDiagram(QVariantMap &configuration, const QString &templateId,
                  const QVariantMap &rendered, double fallbackCanvasWidth,
                  double fallbackCanvasHeight) {
  QVariantMap positions = rendered.value(QStringLiteral("positions")).toMap();
  const QString busesKey =
      GuiLayoutOrientation::layoutBusListKey(configuration, templateId);
  QVariantList buses = configuration.value(busesKey).toList();
  for (QVariant &value : buses) {
    QVariantMap bus = value.toMap();
    const QString key =
        QStringLiteral("bus:") + bus.value(QStringLiteral("id")).toString();
    if (!positions.contains(key))
      continue;
    const QVariantMap point = positions.take(key).toMap();
    bus.insert(QStringLiteral("x"), point.value(QStringLiteral("x")));
    bus.insert(QStringLiteral("y"), point.value(QStringLiteral("y")));
    bus.insert(QStringLiteral("rotationDeg"),
               point.value(QStringLiteral("rotationDeg"), 0));
    bus.insert(QStringLiteral("busbarLength"),
               point.value(QStringLiteral("busbarLength"), 100.0));
    value = bus;
  }

  QVariantMap diagramPositions =
      configuration.value(QStringLiteral("diagramPositions")).toMap();
  for (auto it = positions.cbegin(); it != positions.cend(); ++it) {
    if (it.key().startsWith(QStringLiteral("component:")))
      diagramPositions.insert(it.key().mid(10), it.value());
  }

  configuration.insert(busesKey, buses);
  configuration.insert(QStringLiteral("diagramPositions"), diagramPositions);
  configuration.insert(QStringLiteral("diagramRoutes"),
                       rendered.value(QStringLiteral("routes")));
  configuration.insert(
      QStringLiteral("diagramCanvasWidth"),
      rendered.value(QStringLiteral("canvasWidth"), fallbackCanvasWidth));
  configuration.insert(
      QStringLiteral("diagramCanvasHeight"),
      rendered.value(QStringLiteral("canvasHeight"), fallbackCanvasHeight));
}

} // namespace GuiLayoutResultApplier
