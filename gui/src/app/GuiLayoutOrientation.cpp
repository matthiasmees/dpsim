// SPDX-License-Identifier: MPL-2.0

#include "GuiLayoutOrientation.h"

#include <QMap>
#include <QPointF>

#include <cmath>

namespace GuiLayoutOrientation {

QString layoutBusListKey(const QVariantMap &configuration,
                         const QString &templateId) {
  if (templateId == QStringLiteral("ieee9-pf") &&
      !configuration.value(QStringLiteral("layoutBuses")).toList().isEmpty())
    return QStringLiteral("layoutBuses");
  return configuration.value(QStringLiteral("buses")).toList().isEmpty() &&
                 !configuration.value(QStringLiteral("layoutBuses"))
                      .toList()
                      .isEmpty()
             ? QStringLiteral("layoutBuses")
             : QStringLiteral("buses");
}

void annotateRenderedOrientations(QVariantMap &positions,
                                  const QVariantMap &configuration,
                                  double canvasWidth, double canvasHeight) {
  QMap<QString, QVariantMap> components;
  const auto collect = [&components](const QVariantList &items,
                                     const QString &kind = QString()) {
    for (const QVariant &value : items) {
      QVariantMap item = value.toMap();
      if (!item.contains(QStringLiteral("kind")) && !kind.isEmpty())
        item.insert(QStringLiteral("kind"), kind);
      const QVariantList connections =
          item.value(QStringLiteral("connections")).toList();
      if (item.value(QStringLiteral("from")).toString().isEmpty() &&
          connections.size() > 1)
        item.insert(QStringLiteral("from"), connections[0].toString());
      if (item.value(QStringLiteral("to")).toString().isEmpty() &&
          connections.size() > 1)
        item.insert(QStringLiteral("to"), connections[1].toString());
      if (item.value(QStringLiteral("bus")).toString().isEmpty() &&
          connections.size() == 1)
        item.insert(QStringLiteral("bus"), connections.front().toString());
      const QString id = item.value(QStringLiteral("id")).toString();
      if (!id.isEmpty())
        components.insert(id, item);
    }
  };
  collect(configuration.value(QStringLiteral("baseComponents")).toList());
  collect(configuration.value(QStringLiteral("emt3Components")).toList(),
          QStringLiteral("component"));
  collect(configuration.value(QStringLiteral("lines")).toList(),
          QStringLiteral("line"));
  collect(configuration.value(QStringLiteral("transformers")).toList(),
          QStringLiteral("transformer"));
  collect(configuration.value(QStringLiteral("generators")).toList(),
          QStringLiteral("generator"));
  collect(configuration.value(QStringLiteral("loads")).toList(),
          QStringLiteral("load"));
  collect(configuration.value(QStringLiteral("extraLines")).toList(),
          QStringLiteral("line"));
  collect(configuration.value(QStringLiteral("extraTransformers")).toList(),
          QStringLiteral("transformer"));
  collect(configuration.value(QStringLiteral("extraLoads")).toList(),
          QStringLiteral("load"));

  QMap<QString, QPointF> busCenters;
  for (auto it = positions.cbegin(); it != positions.cend(); ++it) {
    if (!it.key().startsWith(QStringLiteral("bus:")))
      continue;
    const QVariantMap point = it.value().toMap();
    busCenters.insert(it.key().mid(4),
                      QPointF(point.value(QStringLiteral("x")).toDouble(),
                              point.value(QStringLiteral("y")).toDouble()));
  }
  struct BusAxisEvidence {
    double xx = 0.0;
    double xy = 0.0;
    double yy = 0.0;
  };
  QMap<QString, BusAxisEvidence> busAxes;
  const auto busPoint = [&busCenters](const QString &id) {
    const auto found = busCenters.constFind(id);
    return found == busCenters.cend() ? QPointF(0.5, 0.5) : found.value();
  };
  for (auto it = components.cbegin(); it != components.cend(); ++it) {
    const QVariantMap component = it.value();
    const QString fromId = component.value(QStringLiteral("from")).toString();
    const QString toId = component.value(QStringLiteral("to")).toString();
    const QString busId = component.value(QStringLiteral("bus")).toString();
    const QString kind = component.value(QStringLiteral("kind")).toString();
    const bool oneTerminal =
        !busId.isEmpty() || kind == QStringLiteral("load") ||
        kind == QStringLiteral("generator") || kind == QStringLiteral("source");
    if (!oneTerminal && !fromId.isEmpty() && !toId.isEmpty()) {
      const QPointF from = busPoint(fromId);
      const QPointF to = busPoint(toId);
      const double dx = (to.x() - from.x()) * canvasWidth;
      const double dy = (to.y() - from.y()) * canvasHeight;
      busAxes[fromId].xx += dx * dx;
      busAxes[fromId].xy += dx * dy;
      busAxes[fromId].yy += dy * dy;
      busAxes[toId].xx += dx * dx;
      busAxes[toId].xy += dx * dy;
      busAxes[toId].yy += dy * dy;
    }

    QVariantMap point =
        positions.value(QStringLiteral("component:") + it.key()).toMap();
    if (point.isEmpty())
      continue;
    bool verticalBranch = false;
    if (oneTerminal) {
      QString attachedBus = busId;
      if (attachedBus.isEmpty())
        attachedBus =
            configuration.value(QStringLiteral("sourceBus")).toString();
      const QPointF center(point.value(QStringLiteral("x")).toDouble(),
                           point.value(QStringLiteral("y")).toDouble());
      const QPointF bus = busPoint(attachedBus);
      verticalBranch = std::abs((bus.y() - center.y()) * canvasHeight) >
                       std::abs((bus.x() - center.x()) * canvasWidth);
    } else {
      const QPointF from = busPoint(fromId);
      const QPointF to = busPoint(toId);
      verticalBranch = std::abs((to.y() - from.y()) * canvasHeight) >
                       std::abs((to.x() - from.x()) * canvasWidth);
    }
    const bool symbolVertical =
        kind == QStringLiteral("source") || kind == QStringLiteral("generator");
    point.insert(QStringLiteral("rotationDeg"),
                 verticalBranch == symbolVertical ? 0 : 90);
    positions.insert(QStringLiteral("component:") + it.key(), point);
  }

  for (auto it = busAxes.cbegin(); it != busAxes.cend(); ++it) {
    const double angle = 0.5 * std::atan2(2.0 * it->xy, it->xx - it->yy);
    const bool branchHorizontal =
        std::abs(std::cos(angle)) >= std::abs(std::sin(angle));
    QVariantMap point =
        positions.value(QStringLiteral("bus:") + it.key()).toMap();
    if (!point.isEmpty()) {
      // Orient the busbar across the dominant branch flow so the wires
      // pass through the bar and attach at the midpoint of its long edges.
      point.insert(QStringLiteral("rotationDeg"), branchHorizontal ? 90 : 0);
      positions.insert(QStringLiteral("bus:") + it.key(), point);
    }
  }
}

} // namespace GuiLayoutOrientation
