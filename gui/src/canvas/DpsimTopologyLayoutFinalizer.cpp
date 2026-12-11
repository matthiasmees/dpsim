// SPDX-License-Identifier: MPL-2.0

#include "DpsimTopologyLayoutFinalizer.h"

#include "ComponentGeometry.h"
#include "DpsimTopologyBusLayout.h"
#include "DpsimTopologyRouter.h"
#include "DpsimTopologySymbolGeometry.h"

#include <QLineF>

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <string>

namespace DpsimTopologyLayoutFinalizer {

QVariantMap
finalize(const QVector<DpsimTopologyLayoutModel::LayoutDevice> &devices,
         const QMap<QString, QPointF> &busPositions,
         const QMap<QString, int> &busRotations,
         const QMap<QString, double> &busbarLengths,
         const QMap<QString, QPointF> &componentPositions,
         const QMap<QString, int> &componentRotations,
         const QVariantMap &routes, const QSet<qint64> &blockedRouteCells,
         double requestedWidth, double requestedHeight, double gridSpacing,
         double clearance) {
  using DpsimTopologyLayoutModel::LayoutDevice;
  const double grid = gridSpacing;
  const QMap<QString, QPointF> &settledBuses = busPositions;
  const QMap<QString, QPointF> &componentPoints = componentPositions;
  const QVariantMap &routedConnections = routes;
  QMap<QString, LayoutDevice> devicesById;
  for (const LayoutDevice &device : devices)
    devicesById.insert(device.id, device);
  auto componentGeometry = [&](const QString &id, const QPointF &center) {
    return DpsimTopologySymbolGeometry::layoutGeometry(
        devicesById.value(id), center, componentRotations.value(id, 0),
        clearance);
  };
  auto componentBounds = [&](const QString &id, const QPointF &center) {
    return componentGeometry(id, center).occupiedBounds;
  };
  QStringList componentOrder = componentPoints.keys();
  std::sort(componentOrder.begin(), componentOrder.end());
  QVector<QRectF> fixedObstacles;
  for (auto bus = settledBuses.cbegin(); bus != settledBuses.cend(); ++bus)
    fixedObstacles.push_back(
        DpsimTopologyBusLayout::busbarBounds(bus.value(),
                                             busRotations.value(bus.key(), 0),
                                             busbarLengths.value(bus.key()))
            .adjusted(-clearance, -clearance, clearance, clearance));

  const auto isGridAligned = [grid](double value) {
    return std::abs(value / grid - std::round(value / grid)) < 1e-7;
  };
  for (const QPointF &point : settledBuses)
    if (!isGridAligned(point.x()) || !isGridAligned(point.y()))
      throw std::runtime_error(
          "A bus position is not aligned to the canvas grid.");
  for (const QPointF &point : componentPoints)
    if (!isGridAligned(point.x()) || !isGridAligned(point.y()))
      throw std::runtime_error(
          "A component position is not aligned to the canvas grid.");
  for (auto first = settledBuses.cbegin(); first != settledBuses.cend();
       ++first) {
    for (auto second = std::next(first); second != settledBuses.cend();
         ++second) {
      const QRectF firstBounds =
          DpsimTopologyBusLayout::busbarBounds(
              first.value(), busRotations.value(first.key(), 0),
              busbarLengths.value(first.key()))
              .adjusted(-clearance, -clearance, clearance, clearance);
      const QRectF secondBounds =
          DpsimTopologyBusLayout::busbarBounds(
              second.value(), busRotations.value(second.key(), 0),
              busbarLengths.value(second.key()))
              .adjusted(-clearance, -clearance, clearance, clearance);
      if (firstBounds.intersects(secondBounds))
        throw std::runtime_error(("Bus symbol clearance was violated by " +
                                  first.key().toStdString() + " and " +
                                  second.key().toStdString() + "."));
    }
  }
  for (qsizetype i = 0; i < componentOrder.size(); ++i) {
    const QString &firstId = componentOrder[i];
    const QRectF firstBounds =
        componentBounds(firstId, componentPoints.value(firstId));
    for (const QRectF &busObstacle : fixedObstacles)
      if (firstBounds.intersects(busObstacle))
        throw std::runtime_error(
            ("Component " + firstId.toStdString() +
             " overlaps a bus symbol or its clearance region."));
    for (qsizetype j = i + 1; j < componentOrder.size(); ++j) {
      const QString &secondId = componentOrder[j];
      if (firstBounds.intersects(
              componentBounds(secondId, componentPoints.value(secondId))))
        throw std::runtime_error(("Component clearance was violated by " +
                                  firstId.toStdString() + " and " +
                                  secondId.toStdString() + "."));
    }
  }
  for (auto route = routedConnections.cbegin();
       route != routedConnections.cend(); ++route) {
    const QVariantList points = route.value().toList();
    if (points.size() < 2)
      throw std::runtime_error("A generated electrical route is incomplete.");
    QPointF previous;
    for (qsizetype i = 0; i < points.size(); ++i) {
      const QVariantMap point = points[i].toMap();
      const QPointF current(point.value(QStringLiteral("x")).toDouble(),
                            point.value(QStringLiteral("y")).toDouble());
      // Terminal anchors may be four logical units outside the busbar artwork;
      // all router bends and escape points must lie on the shared 10-unit grid.
      if (i > 0 && i + 1 < points.size() &&
          (!isGridAligned(current.x()) || !isGridAligned(current.y())))
        throw std::runtime_error(
            "A wire bend is not aligned to the canvas grid.");
      if (i > 0 && std::abs(previous.x() - current.x()) > 1e-7 &&
          std::abs(previous.y() - current.y()) > 1e-7)
        throw std::runtime_error("A generated wire segment is not orthogonal.");
      previous = current;
    }
    // The first and last segments intentionally enter their own bus and
    // component anchors. Every segment between the two escape points must
    // stay outside all expanded SVG and label obstacles.
    for (qsizetype i = 1; i + 2 < points.size(); ++i) {
      const QVariantMap startMap = points[i].toMap();
      const QVariantMap endMap = points[i + 1].toMap();
      const QPointF start(startMap.value(QStringLiteral("x")).toDouble(),
                          startMap.value(QStringLiteral("y")).toDouble());
      const QPointF end(endMap.value(QStringLiteral("x")).toDouble(),
                        endMap.value(QStringLiteral("y")).toDouble());
      const int dx = (end.x() > start.x()) - (end.x() < start.x());
      const int dy = (end.y() > start.y()) - (end.y() < start.y());
      QPointF sample = start;
      while (true) {
        const int gridX = static_cast<int>(std::llround(sample.x() / grid));
        const int gridY = static_cast<int>(std::llround(sample.y() / grid));
        if (blockedRouteCells.contains(
                DpsimTopologyRouter::cellKey(gridX, gridY)))
          throw std::runtime_error(
              "A routed connection intersects an unrelated symbol or label.");
        if (std::abs(sample.x() - end.x()) < 1e-7 &&
            std::abs(sample.y() - end.y()) < 1e-7)
          break;
        sample += QPointF(dx * grid, dy * grid);
      }
    }
  }

  double minX = std::numeric_limits<double>::infinity();
  double minY = minX;
  double maxX = -minX;
  double maxY = -minX;
  auto include = [&](const QPointF &p) {
    minX = std::min(minX, p.x());
    maxX = std::max(maxX, p.x());
    minY = std::min(minY, p.y());
    maxY = std::max(maxY, p.y());
  };
  for (auto bus = settledBuses.cbegin(); bus != settledBuses.cend(); ++bus) {
    const QRectF bounds = DpsimTopologyBusLayout::busbarBounds(
        bus.value(), busRotations.value(bus.key(), 0),
        busbarLengths.value(bus.key()));
    include(bounds.topLeft());
    include(bounds.bottomRight());
  }
  for (const QString &id : componentOrder) {
    const QRectF bounds = componentBounds(id, componentPoints.value(id));
    include(bounds.topLeft());
    include(bounds.bottomRight());
  }
  for (auto route = routedConnections.cbegin();
       route != routedConnections.cend(); ++route) {
    for (const QVariant &value : route.value().toList()) {
      const QVariantMap point = value.toMap();
      include(QPointF(point.value(QStringLiteral("x")).toDouble(),
                      point.value(QStringLiteral("y")).toDouble()));
    }
  }
  const double targetWidth =
      std::ceil(std::max(requestedWidth, maxX - minX + 240.0) / grid) * grid;
  const double targetHeight =
      std::ceil(std::max(requestedHeight, maxY - minY + 240.0) / grid) * grid;
  const double originX =
      std::round((targetWidth - (maxX - minX)) / 2.0 / grid) * grid - minX;
  const double originY =
      std::round((targetHeight - (maxY - minY)) / 2.0 / grid) * grid - minY;
  QVariantMap positions;
  for (auto it = settledBuses.cbegin(); it != settledBuses.cend(); ++it) {
    const QPointF point = it.value() + QPointF(originX, originY);
    positions.insert(
        QStringLiteral("bus:") + it.key(),
        QVariantMap{
            {QStringLiteral("x"), point.x() / targetWidth},
            {QStringLiteral("y"), point.y() / targetHeight},
            {QStringLiteral("rotationDeg"), busRotations.value(it.key(), 0)},
            {QStringLiteral("busbarLength"), busbarLengths.value(it.key())}});
  }
  for (const LayoutDevice &device : devices) {
    if (!componentPoints.contains(device.id))
      continue;
    const QPointF point =
        componentPoints.value(device.id) + QPointF(originX, originY);
    positions.insert(
        QStringLiteral("component:") + device.id,
        QVariantMap{{QStringLiteral("x"), point.x() / targetWidth},
                    {QStringLiteral("y"), point.y() / targetHeight},
                    {QStringLiteral("rotationDeg"),
                     componentRotations.value(device.id, 0)}});
  }
  QVariantMap normalizedRoutes;
  QVariantMap connectionPorts;
  for (auto route = routedConnections.cbegin();
       route != routedConnections.cend(); ++route) {
    QVariantList points;
    for (const QVariant &value : route.value().toList()) {
      const QVariantMap point = value.toMap();
      points.push_back(
          QVariantMap{{QStringLiteral("x"),
                       (point.value(QStringLiteral("x")).toDouble() + originX) /
                           targetWidth},
                      {QStringLiteral("y"),
                       (point.value(QStringLiteral("y")).toDouble() + originY) /
                           targetHeight}});
    }
    normalizedRoutes.insert(route.key(), points);

    const QString componentId = route.key().section(QLatin1Char('|'), 0, 0);
    const QString busId = route.key().section(QLatin1Char('|'), 1, 1);
    if (points.size() < 2 || !settledBuses.contains(busId) ||
        !componentPoints.contains(componentId))
      continue;
    const QVariantMap busPosition =
        positions.value(QStringLiteral("bus:") + busId).toMap();
    const QVariantMap componentPosition =
        positions.value(QStringLiteral("component:") + componentId).toMap();
    const QPointF busCenter(
        busPosition.value(QStringLiteral("x")).toDouble() * targetWidth,
        busPosition.value(QStringLiteral("y")).toDouble() * targetHeight);
    const QPointF componentCenter(
        componentPosition.value(QStringLiteral("x")).toDouble() * targetWidth,
        componentPosition.value(QStringLiteral("y")).toDouble() * targetHeight);
    const QVariantMap busAnchor = points.front().toMap();
    const QVariantMap componentAnchor = points.back().toMap();
    const QPointF busOffset(
        busAnchor.value(QStringLiteral("x")).toDouble() * targetWidth -
            busCenter.x(),
        busAnchor.value(QStringLiteral("y")).toDouble() * targetHeight -
            busCenter.y());
    const QPointF componentOffset(
        componentAnchor.value(QStringLiteral("x")).toDouble() * targetWidth -
            componentCenter.x(),
        componentAnchor.value(QStringLiteral("y")).toDouble() * targetHeight -
            componentCenter.y());
    const bool verticalBar =
        ComponentGeometry::busbarIsVertical(busRotations.value(busId, 0));
    const int busPort = verticalBar ? (busOffset.x() < 0.0 ? 0 : 1)
                                    : (busOffset.y() < 0.0 ? 2 : 3);
    const int componentPort =
        std::abs(componentOffset.x()) >= std::abs(componentOffset.y())
            ? (componentOffset.x() < 0.0 ? 0 : 1)
            : (componentOffset.y() < 0.0 ? 2 : 3);
    connectionPorts.insert(
        route.key(),
        QVariantMap{{QStringLiteral("busPort"), busPort},
                    {QStringLiteral("componentPort"), componentPort}});
  }
  return {{QStringLiteral("positions"), positions},
          {QStringLiteral("routes"), normalizedRoutes},
          {QStringLiteral("connectionPorts"), connectionPorts},
          {QStringLiteral("canvasWidth"), targetWidth},
          {QStringLiteral("canvasHeight"), targetHeight},
          {QStringLiteral("gridSpacing"), grid},
          {QStringLiteral("minimumClearance"), clearance}};
}

} // namespace DpsimTopologyLayoutFinalizer
