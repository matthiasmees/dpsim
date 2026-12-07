// SPDX-License-Identifier: MPL-2.0

#include "DpsimTopologyComponentPlacement.h"

#include "ComponentGeometry.h"
#include "DpsimTopologyBusLayout.h"
#include "DpsimTopologySpatialIndex.h"
#include "DpsimTopologySymbolGeometry.h"

#include <QRectF>

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <stdexcept>

namespace DpsimTopologyComponentPlacement {
namespace {
enum class ObstacleKind { Bus, Component, RoutingSymbol, TerminalCorridor };

using ObstacleIndex = DpsimTopologySpatialIndex::RectangleIndex<ObstacleKind>;

bool intersectsAny(const ObstacleIndex &index, const QRectF &bounds,
                   std::initializer_list<ObstacleKind> kinds) {
  return index.intersectsAny(bounds, [kinds](ObstacleKind kind) {
    return std::find(kinds.begin(), kinds.end(), kind) != kinds.end();
  });
}
} // namespace

QMap<QString, QPointF> resolveCollisions(
    const QVector<DpsimTopologyLayoutModel::LayoutDevice> &devices,
    const QMap<QString, QPointF> &preferredPositions,
    const QMap<QString, int> &rotations,
    const QMap<QString, QPointF> &busPositions,
    const QMap<QString, int> &busRotations,
    const QMap<QString, double> &busbarLengths, double gridSpacing,
    double clearance) {
  QMap<QString, DpsimTopologyLayoutModel::LayoutDevice> devicesById;
  for (const auto &device : devices)
    devicesById.insert(device.id, device);
  QMap<QString, DpsimTopologySymbolGeometry::ComponentLayoutGeometry>
      geometryAtOriginById;
  for (const QString &id : preferredPositions.keys()) {
    geometryAtOriginById.insert(id, DpsimTopologySymbolGeometry::layoutGeometry(
                                        devicesById.value(id), QPointF(),
                                        rotations.value(id, 0), clearance));
  }
  auto componentBounds = [&](const QString &id, const QPointF &center) {
    const auto geometry = geometryAtOriginById.constFind(id);
    return geometry == geometryAtOriginById.cend()
               ? QRectF{}
               : geometry->occupiedBounds.translated(center);
  };
  ObstacleIndex obstacleIndex;
  for (auto bus = busPositions.cbegin(); bus != busPositions.cend(); ++bus)
    obstacleIndex.insert(
        DpsimTopologyBusLayout::busbarBounds(bus.value(),
                                             busRotations.value(bus.key(), 0),
                                             busbarLengths.value(bus.key()))
            .adjusted(-clearance, -clearance, clearance, clearance),
        ObstacleKind::Bus);

  const QStringList componentOrder = [&] {
    QStringList ids = preferredPositions.keys();
    std::sort(ids.begin(), ids.end());
    return ids;
  }();
  QMap<QString, QPointF> resolvedPositions = preferredPositions;
  auto terminalCorridors = [&](const QString &id, const QPointF &center) {
    QVector<QRectF> corridors;
    if (!devicesById.contains(id))
      return corridors;
    const auto &device = devicesById[id];
    QStringList buses;
    if (!device.from.isEmpty())
      buses.push_back(device.from);
    if (!device.to.isEmpty())
      buses.push_back(device.to);
    if (!device.bus.isEmpty())
      buses.push_back(device.bus);
    for (const QString &busId : buses) {
      if (!busPositions.contains(busId))
        continue;
      const QPointF delta = busPositions.value(busId) - center;
      int side = 0;
      if (device.from.isEmpty() || device.to.isEmpty()) {
        side = std::abs(delta.x()) >= std::abs(delta.y())
                   ? (delta.x() < 0.0 ? 0 : 1)
                   : (delta.y() < 0.0 ? 2 : 3);
      } else if (ComponentGeometry::hasOddQuarterTurn(rotations.value(id, 0))) {
        side = delta.y() < 0.0 ? 2 : 3;
      } else {
        side = delta.x() < 0.0 ? 0 : 1;
      }
      QPointF direction;
      switch (side) {
      case 0:
        direction = QPointF(-1.0, 0.0);
        break;
      case 1:
        direction = QPointF(1.0, 0.0);
        break;
      case 2:
        direction = QPointF(0.0, -1.0);
        break;
      default:
        direction = QPointF(0.0, 1.0);
        break;
      }
      const QPointF anchor = ComponentGeometry::componentPortOffset(
          true, true, rotations.value(id, 0), side, 1.0, 1.0);
      const QRectF corridor(center + anchor, center + direction * 120.0);
      // Include extra placement clearance so a later symbol cannot occupy
      // the router's 20-unit terminal exit corridor.
      corridors.push_back(
          corridor.normalized().adjusted(-15.0, -15.0, 15.0, 15.0));
    }
    return corridors;
  };
  for (const QString &id : componentOrder) {
    const QPointF preferred = resolvedPositions.value(id);
    QPointF chosen = preferred;
    auto isFree = [&](const QPointF &candidate) {
      const QRectF bounds = componentBounds(id, candidate);
      if (intersectsAny(obstacleIndex, bounds,
                        {ObstacleKind::Bus, ObstacleKind::Component,
                         ObstacleKind::TerminalCorridor}))
        return false;
      const auto corridors = terminalCorridors(id, candidate);
      for (const QRectF &corridor : corridors) {
        if (intersectsAny(obstacleIndex, corridor,
                          {ObstacleKind::Bus, ObstacleKind::RoutingSymbol}))
          return false;
      }
      return true;
    };
    if (!isFree(chosen)) {
      bool found = false;
      for (int radius = 1; radius <= 120 && !found; ++radius) {
        for (int dx = -radius; dx <= radius && !found; ++dx) {
          for (int dy = -radius; dy <= radius; ++dy) {
            if (std::max(std::abs(dx), std::abs(dy)) != radius)
              continue;
            const QPointF candidate(preferred.x() + dx * gridSpacing,
                                    preferred.y() + dy * gridSpacing);
            if (isFree(candidate)) {
              chosen = candidate;
              found = true;
              break;
            }
          }
        }
      }
      if (!found)
        throw std::runtime_error(
            "SVG-aware grid placement could not resolve component collisions.");
    }
    resolvedPositions[id] = chosen;
    obstacleIndex.insert(componentBounds(id, chosen), ObstacleKind::Component);
    const auto geometry = geometryAtOriginById.constFind(id);
    obstacleIndex.insert(geometry->symbolBounds.translated(chosen).adjusted(
                             -clearance, -clearance, clearance, clearance),
                         ObstacleKind::RoutingSymbol);
    obstacleIndex.insert(geometry->labelBounds.translated(chosen).adjusted(
                             -clearance, -clearance, clearance, clearance),
                         ObstacleKind::RoutingSymbol);
    const auto corridors = terminalCorridors(id, chosen);
    for (const QRectF &corridor : corridors)
      obstacleIndex.insert(corridor, ObstacleKind::TerminalCorridor);
  }
  return resolvedPositions;
}

} // namespace DpsimTopologyComponentPlacement
