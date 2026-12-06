// SPDX-License-Identifier: MPL-2.0

#include "DpsimTopologyConnectionRouting.h"

#include "ComponentGeometry.h"
#include "DpsimTopologyBusLayout.h"
#include "DpsimTopologyRouter.h"
#include "DpsimTopologySymbolGeometry.h"

#include <QHash>
#include <QLineF>

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>

namespace DpsimTopologyConnectionRouting {
namespace {

struct IndexedRoutingObstacle {
  QRectF bounds;
  QString id;
  bool isBus = false;
};

constexpr double obstacleBucketSize = 256.0;

qint64 obstacleBucketKey(int x, int y) {
  return static_cast<qint64>(
      (static_cast<quint64>(static_cast<quint32>(x)) << 32) |
      static_cast<quint32>(y));
}

int obstacleBucketCoordinate(double coordinate) {
  return static_cast<int>(std::floor(coordinate / obstacleBucketSize));
}

} // namespace

Result route(const QVector<DpsimTopologyLayoutModel::LayoutDevice> &devices,
             const QMap<QString, QPointF> &busPositions,
             const QMap<QString, int> &busRotations,
             const QMap<QString, double> &busbarLengths,
             const QMap<QString, QPointF> &componentPositions,
             const QMap<QString, int> &componentRotations,
             double requestedWidth, double requestedHeight, double gridSpacing,
             double clearance) {
  using DpsimTopologyLayoutModel::LayoutDevice;
  const QMap<QString, QPointF> &settledBuses = busPositions;
  const QMap<QString, QPointF> &componentPoints = componentPositions;
  const double grid = gridSpacing;
  QMap<QString, LayoutDevice> devicesById;
  for (const LayoutDevice &device : devices)
    devicesById.insert(device.id, device);
  QStringList componentOrder = componentPoints.keys();
  std::sort(componentOrder.begin(), componentOrder.end());
  // Component position, rotation, and symbol dimensions stay fixed for the
  // duration of routing. Candidate port/tap searches can request this same
  // geometry many times, so calculate it once and reuse the exact rectangles
  // and anchors throughout obstacle and route evaluation.
  QMap<QString, DpsimTopologySymbolGeometry::ComponentLayoutGeometry>
      componentGeometries;
  for (const QString &id : componentOrder)
    componentGeometries.insert(
        id, DpsimTopologySymbolGeometry::layoutGeometry(
                devicesById.value(id), componentPoints.value(id),
                componentRotations.value(id, 0), clearance));
  const auto componentGeometry = [&componentGeometries](const QString &id)
      -> const DpsimTopologySymbolGeometry::ComponentLayoutGeometry & {
    return componentGeometries.constFind(id).value();
  };

  QVector<QRectF> routingObstacles;
  QMap<QString, QRectF> busRoutingObstacles;
  for (auto bus = settledBuses.cbegin(); bus != settledBuses.cend(); ++bus) {
    const QRectF obstacle =
        DpsimTopologyBusLayout::busbarBounds(bus.value(),
                                             busRotations.value(bus.key(), 0),
                                             busbarLengths.value(bus.key()))
            .adjusted(-clearance, -clearance, clearance, clearance);
    busRoutingObstacles.insert(bus.key(), obstacle);
    routingObstacles.push_back(obstacle);
  }
  QMap<QString, QVector<QRectF>> componentRoutingObstacles;
  for (const QString &id : componentOrder) {
    const auto &geometry = componentGeometry(id);
    const QVector<QRectF> obstacles{
        geometry.symbolBounds.adjusted(-clearance, -clearance, clearance,
                                       clearance),
        geometry.labelBounds.adjusted(-clearance, -clearance, clearance,
                                      clearance)};
    componentRoutingObstacles.insert(id, obstacles);
    routingObstacles += obstacles;
  }
  // Escape checks only inspect obstacles close to a short axis-aligned lead.
  // Bucket the fixed rectangles once so each candidate can preserve the same
  // exact intersection test without scanning every symbol in a large case.
  QVector<IndexedRoutingObstacle> indexedObstacles;
  QHash<qint64, QVector<int>> obstacleBuckets;
  auto indexObstacle = [&](const QRectF &bounds, const QString &id,
                           bool isBus) {
    const int obstacleIndex = indexedObstacles.size();
    indexedObstacles.push_back({bounds, id, isBus});
    const int left = obstacleBucketCoordinate(bounds.left());
    const int right = obstacleBucketCoordinate(bounds.right());
    const int top = obstacleBucketCoordinate(bounds.top());
    const int bottom = obstacleBucketCoordinate(bounds.bottom());
    for (int x = left; x <= right; ++x)
      for (int y = top; y <= bottom; ++y)
        obstacleBuckets[obstacleBucketKey(x, y)].push_back(obstacleIndex);
  };
  for (auto obstacle = busRoutingObstacles.cbegin();
       obstacle != busRoutingObstacles.cend(); ++obstacle)
    indexObstacle(obstacle.value(), obstacle.key(), true);
  for (auto obstacle = componentRoutingObstacles.cbegin();
       obstacle != componentRoutingObstacles.cend(); ++obstacle)
    for (const QRectF &rectangle : obstacle.value())
      indexObstacle(rectangle, obstacle.key(), false);
  auto segmentIsClear = [&](const QPointF &first, const QPointF &second,
                            const QString &ignoredBusId,
                            const QString &ignoredComponentId) {
    const int left = obstacleBucketCoordinate(std::min(first.x(), second.x()));
    const int right = obstacleBucketCoordinate(std::max(first.x(), second.x()));
    const int top = obstacleBucketCoordinate(std::min(first.y(), second.y()));
    const int bottom =
        obstacleBucketCoordinate(std::max(first.y(), second.y()));
    for (int x = left; x <= right; ++x) {
      for (int y = top; y <= bottom; ++y) {
        const auto bucket = obstacleBuckets.constFind(obstacleBucketKey(x, y));
        if (bucket == obstacleBuckets.cend())
          continue;
        for (const int index : bucket.value()) {
          const IndexedRoutingObstacle &obstacle = indexedObstacles[index];
          if ((obstacle.isBus && obstacle.id == ignoredBusId) ||
              (!obstacle.isBus && obstacle.id == ignoredComponentId))
            continue;
          if (DpsimTopologySymbolGeometry::axisAlignedSegmentIntersectsRect(
                  first, second, obstacle.bounds))
            return false;
        }
      }
    }
    return true;
  };
  // Rasterize once for the full layout; routes share the same fixed symbol
  // obstacles while only their wire-crossing costs change.
  QSet<qint64> blockedRouteCells;
  for (const QRectF &obstacle : routingObstacles) {
    // Store only lattice points that lie inside the rectangle. Rounding the
    // outer edges away from the symbol incorrectly blocked the first grid
    // point beyond each expanded obstacle, trapping terminal escape points.
    const int left = static_cast<int>(std::ceil(obstacle.left() / grid));
    const int right = static_cast<int>(std::floor(obstacle.right() / grid));
    const int top = static_cast<int>(std::ceil(obstacle.top() / grid));
    const int bottom = static_cast<int>(std::floor(obstacle.bottom() / grid));
    for (int x = left; x <= right; ++x)
      for (int y = top; y <= bottom; ++y)
        blockedRouteCells.insert(DpsimTopologyRouter::cellKey(x, y));
  }

  auto directionFor = [](int side) {
    switch (side) {
    case 0:
      return QPointF(-1.0, 0.0);
    case 1:
      return QPointF(1.0, 0.0);
    case 2:
      return QPointF(0.0, -1.0);
    default:
      return QPointF(0.0, 1.0);
    }
  };
  auto sideToward = [](const QPointF &from, const QPointF &toward,
                       bool verticalAxisOnly = false,
                       bool horizontalAxisOnly = false) {
    const QPointF delta = toward - from;
    if (verticalAxisOnly ||
        (!horizontalAxisOnly && std::abs(delta.y()) > std::abs(delta.x())))
      return delta.y() < 0.0 ? 2 : 3;
    return delta.x() < 0.0 ? 0 : 1;
  };
  auto componentSide = [&](const LayoutDevice &device, int /*terminal*/,
                           const QString &busId) {
    const QPointF center = componentPoints.value(device.id);
    const QPointF bus = settledBuses.value(busId);
    const bool oneTerminal = device.from.isEmpty() || device.to.isEmpty();
    if (oneTerminal)
      return sideToward(center, bus);
    const bool verticalAxis = ComponentGeometry::hasOddQuarterTurn(
        componentRotations.value(device.id, 0));
    return sideToward(center, bus, verticalAxis, !verticalAxis);
  };
  auto busSide = [&](const QString &busId, const QPointF &toward) {
    const QPointF center = settledBuses.value(busId);
    return ComponentGeometry::busbarIsVertical(busRotations.value(busId, 0))
               ? sideToward(center, toward, false, true)
               : sideToward(center, toward, true, false);
  };
  auto validComponentPorts = [](const LayoutDevice &component, int rotation) {
    const bool verticalArtwork = component.kind == QStringLiteral("source") ||
                                 component.kind == QStringLiteral("generator");
    const bool verticalTerminals =
        ComponentGeometry::componentPortsAreVertical(verticalArtwork, rotation);
    return verticalTerminals ? QVector<int>{2, 3} : QVector<int>{0, 1};
  };
  QMap<QString, int> pairedComponentPorts;
  auto connectionKey = [](const QString &componentId, const QString &busId) {
    return componentId + QLatin1Char('|') + busId;
  };
  auto branchPortDistance =
      [&](const LayoutDevice &device, const QString &busId,
          const QPointF &componentCenter, int componentPort) {
        const QPointF busCenter = settledBuses.value(busId);
        const QPointF busAnchor =
            busCenter + ComponentGeometry::busbarPortOffset(
                            busSide(busId, componentCenter),
                            busRotations.value(busId, 0), 1.0, 1.0);
        const QPointF componentAnchor =
            componentCenter + ComponentGeometry::componentPortOffset(
                                  true, true,
                                  componentRotations.value(device.id, 0),
                                  componentPort, 1.0, 1.0);
        return std::abs(busAnchor.x() - componentAnchor.x()) +
               std::abs(busAnchor.y() - componentAnchor.y());
      };
  for (const LayoutDevice &device : devices) {
    if (device.from.isEmpty() || device.to.isEmpty() ||
        !componentPoints.contains(device.id))
      continue;
    const QPointF center = componentPoints.value(device.id);
    const QVector<int> ports =
        validComponentPorts(device, componentRotations.value(device.id, 0));
    if (ports.size() != 2)
      continue;
    const int fromPreferred = componentSide(device, 0, device.from);
    const int toPreferred = componentSide(device, 1, device.to);
    const double directCost =
        branchPortDistance(device, device.from, center, ports[0]) +
        branchPortDistance(device, device.to, center, ports[1]);
    const double swappedCost =
        branchPortDistance(device, device.from, center, ports[1]) +
        branchPortDistance(device, device.to, center, ports[0]);
    const int directPreferenceMatches =
        static_cast<int>(ports[0] == fromPreferred) +
        static_cast<int>(ports[1] == toPreferred);
    const int swappedPreferenceMatches =
        static_cast<int>(ports[1] == fromPreferred) +
        static_cast<int>(ports[0] == toPreferred);
    const bool swap = swappedCost < directCost - 1e-7 ||
                      (std::abs(swappedCost - directCost) <= 1e-7 &&
                       swappedPreferenceMatches > directPreferenceMatches);
    pairedComponentPorts.insert(connectionKey(device.id, device.from),
                                swap ? ports[1] : ports[0]);
    pairedComponentPorts.insert(connectionKey(device.id, device.to),
                                swap ? ports[0] : ports[1]);
  }
  auto validBusPorts = [](int rotation) {
    // The long edge of the vertical asset accepts left/right taps; the
    // horizontal asset accepts top/bottom taps.
    return ComponentGeometry::busbarIsVertical(rotation) ? QVector<int>{0, 1}
                                                         : QVector<int>{2, 3};
  };
  struct BusTapRequest {
    QString componentId;
    QString busId;
    int side = 0;
  };
  QMap<QString, QVector<BusTapRequest>> tapRequestsBySide;
  auto addTapRequest = [&](const LayoutDevice &device, const QString &busId) {
    if (!settledBuses.contains(busId) || !componentPoints.contains(device.id))
      return;
    for (const int side : validBusPorts(busRotations.value(busId, 0))) {
      const QString key = busId + QLatin1Char('|') + QString::number(side);
      tapRequestsBySide[key].push_back({device.id, busId, side});
    }
  };
  for (const LayoutDevice &device : devices) {
    if (!device.from.isEmpty() && !device.to.isEmpty()) {
      addTapRequest(device, device.from);
      addTapRequest(device, device.to);
    } else if (!device.bus.isEmpty()) {
      addTapRequest(device, device.bus);
    }
  }
  QMap<QString, QPointF> allocatedBusTapAnchors;
  for (auto group = tapRequestsBySide.begin(); group != tapRequestsBySide.end();
       ++group) {
    QVector<BusTapRequest> &requests = group.value();
    const BusTapRequest &first = requests.front();
    const QPointF busCenter = settledBuses.value(first.busId);
    // IEC bus symbols expose one connector at the midpoint of each long
    // edge. Keep wires on that actual port instead of spreading taps along
    // the bar, where they do not meet the visible connector markers.
    for (const BusTapRequest &request : requests) {
      const QPointF anchor =
          busCenter +
          ComponentGeometry::busbarPortOffset(
              first.side, busRotations.value(first.busId, 0), 1.0, 1.0);
      const QString key = request.componentId + QLatin1Char('|') +
                          request.busId + QLatin1Char('|') +
                          QString::number(request.side);
      allocatedBusTapAnchors.insert(key, anchor);
    }
  }
  auto busEscapeIsClear = [&](const QString &busId, const QPointF &anchor,
                              const QPointF &escape) {
    return segmentIsClear(anchor, escape, busId, QString());
  };
  auto appendRoute = [&](QVariantMap &routes, const LayoutDevice &device,
                         const QString &busId, int terminal, int forcedBusPort,
                         int forcedComponentPort) {
    if (!settledBuses.contains(busId) || !componentPoints.contains(device.id))
      return;
    const QPointF busCenter = settledBuses.value(busId);
    const QPointF componentCenter = componentPoints.value(device.id);
    const int preferredBusPort = busSide(busId, componentCenter);
    const int preferredComponentPort =
        forcedComponentPort >= 0 ? forcedComponentPort
                                 : pairedComponentPorts.value(
                                       connectionKey(device.id, busId),
                                       componentSide(device, terminal, busId));
    QVector<int> busPorts = forcedBusPort >= 0
                                ? QVector<int>{forcedBusPort}
                                : validBusPorts(busRotations.value(busId, 0));
    QVector<int> componentPorts =
        forcedComponentPort >= 0 ? QVector<int>{forcedComponentPort}
        : pairedComponentPorts.contains(connectionKey(device.id, busId))
            ? QVector<int>{preferredComponentPort}
            : validComponentPorts(device,
                                  componentRotations.value(device.id, 0));
    auto prioritize = [](QVector<int> &ports, int preferred) {
      std::stable_sort(ports.begin(), ports.end(), [preferred](int a, int b) {
        return a == preferred && b != preferred;
      });
    };
    prioritize(busPorts, preferredBusPort);
    prioritize(componentPorts, preferredComponentPort);

    QPointF busAnchor, busEscape, componentAnchor, componentEscape;
    QVector<QPointF> path;
    double bestRouteLength = std::numeric_limits<double>::infinity();
    int busEscapeCandidates = 0;
    int blockedBusEscapeCandidates = 0;
    int clearEscapeWithoutRouteCandidates = 0;
    for (int candidateBusPort : busPorts) {
      const QPointF busDirection = directionFor(candidateBusPort);
      const QString tapKey = device.id + QLatin1Char('|') + busId +
                             QLatin1Char('|') +
                             QString::number(candidateBusPort);
      if (!allocatedBusTapAnchors.contains(tapKey))
        continue;
      const QPointF allocatedAnchor = allocatedBusTapAnchors.value(tapKey);
      QVector<QPointF> candidateBusAnchors{allocatedAnchor};
      for (const QPointF &candidateBusAnchor : candidateBusAnchors) {
        QPointF candidateBusEscape;
        bool foundClearBusEscape = false;
        for (double distance = 76.0;
             distance <= std::max(requestedWidth, requestedHeight);
             distance += grid) {
          const QPointF escape = candidateBusAnchor + busDirection * distance;
          if (!busEscapeIsClear(busId, candidateBusAnchor, escape))
            break;
          const int escapeGridX =
              static_cast<int>(std::llround(escape.x() / grid));
          const int escapeGridY =
              static_cast<int>(std::llround(escape.y() / grid));
          if (!blockedRouteCells.contains(
                  DpsimTopologyRouter::cellKey(escapeGridX, escapeGridY))) {
            candidateBusEscape = escape;
            foundClearBusEscape = true;
            break;
          }
        }
        ++busEscapeCandidates;
        if (!foundClearBusEscape) {
          ++blockedBusEscapeCandidates;
          continue;
        }
        for (int candidateComponentPort : componentPorts) {
          const QPointF componentDirection =
              directionFor(candidateComponentPort);
          const auto &symbolGeometry = componentGeometry(device.id);
          const int anchorIndex =
              candidateComponentPort == 1 || candidateComponentPort == 3 ? 1
                                                                         : 0;
          const QPointF candidateComponentAnchor =
              symbolGeometry.connectionAnchors[anchorIndex];
          const QRectF symbolObstacle = symbolGeometry.symbolBounds.adjusted(
              -clearance, -clearance, clearance, clearance);
          const double escapeDistance =
              candidateComponentPort == 0
                  ? componentCenter.x() - symbolObstacle.left() + grid
              : candidateComponentPort == 1
                  ? symbolObstacle.right() - componentCenter.x() + grid
              : candidateComponentPort == 2
                  ? componentCenter.y() - symbolObstacle.top() + grid
                  : symbolObstacle.bottom() - componentCenter.y() + grid;
          const double snappedEscapeDistance =
              std::max(grid, std::ceil(escapeDistance / grid) * grid);
          const QPointF firstComponentEscape =
              componentCenter + componentDirection * snappedEscapeDistance;
          if (DpsimTopologySymbolGeometry::axisAlignedSegmentIntersectsRect(
                  candidateComponentAnchor, firstComponentEscape,
                  symbolGeometry.labelBounds))
            continue;
          QVector<QPointF> candidatePath;
          QPointF candidateComponentEscape;
          // A component escape may land on a blocked lattice cell when the
          // symbol is offset from the routing grid or a nearby obstacle clips
          // the first nominal escape point. Advance along the same terminal
          // axis to the first free cell, but never extend the lead through
          // another bus, symbol, or label.
          for (double distance = snappedEscapeDistance;
               distance <= std::max(requestedWidth, requestedHeight);
               distance += grid) {
            const QPointF escape =
                componentCenter + componentDirection * distance;
            if (DpsimTopologySymbolGeometry::axisAlignedSegmentIntersectsRect(
                    candidateComponentAnchor, escape,
                    symbolGeometry.labelBounds))
              break;
            const int targetGridX =
                static_cast<int>(std::llround(escape.x() / grid));
            const int targetGridY =
                static_cast<int>(std::llround(escape.y() / grid));
            if (blockedRouteCells.contains(
                    DpsimTopologyRouter::cellKey(targetGridX, targetGridY)))
              continue;
            bool leadIsClear = true;
            leadIsClear = segmentIsClear(firstComponentEscape, escape,
                                         QString(), device.id);
            if (!leadIsClear)
              break;
            const double routeLowerBound =
                std::abs(candidateBusAnchor.x() - candidateBusEscape.x()) +
                std::abs(candidateBusAnchor.y() - candidateBusEscape.y()) +
                std::abs(candidateBusEscape.x() - escape.x()) +
                std::abs(candidateBusEscape.y() - escape.y()) +
                std::abs(escape.x() - candidateComponentAnchor.x()) +
                std::abs(escape.y() - candidateComponentAnchor.y());
            // A* returns a shortest obstacle-free path between the two escape
            // points. If even the Manhattan lower bound plus both terminal leads
            // cannot beat the best route already found, this candidate cannot
            // change the selected visual path and needs no search.
            if (routeLowerBound >= bestRouteLength)
              continue;
            QVector<QPointF> route = DpsimTopologyRouter::route(
                candidateBusEscape, escape, blockedRouteCells, grid);
            if (!route.isEmpty()) {
              candidateComponentEscape = escape;
              candidatePath = std::move(route);
              break;
            }
            ++clearEscapeWithoutRouteCandidates;
          }
          if (candidatePath.isEmpty())
            continue;
          auto manhattanLength = [](const QVector<QPointF> &points) {
            double length = 0.0;
            for (int i = 1; i < points.size(); ++i)
              length += std::abs(points[i].x() - points[i - 1].x()) +
                        std::abs(points[i].y() - points[i - 1].y());
            return length;
          };
          QVector<QPointF> completeCandidate{candidateBusAnchor,
                                             candidateBusEscape};
          completeCandidate += candidatePath;
          completeCandidate += candidateComponentEscape;
          completeCandidate += candidateComponentAnchor;
          const double candidateLength = manhattanLength(completeCandidate);
          if (candidateLength >= bestRouteLength)
            continue;
          const QPointF componentAnchorOffset =
              candidateComponentAnchor - componentCenter;
          const bool verticalArtwork =
              device.kind == QStringLiteral("source") ||
              device.kind == QStringLiteral("generator");
          const bool verticalTerminals =
              verticalArtwork != ComponentGeometry::hasOddQuarterTurn(
                                     componentRotations.value(device.id, 0));
          const bool componentAnchorMatchesAsset =
              verticalTerminals
                  ? std::abs(componentAnchorOffset.x()) < 1e-7 &&
                        std::abs(std::abs(componentAnchorOffset.y()) - 50.0) <
                            1e-7
                  : std::abs(componentAnchorOffset.y()) < 1e-7 &&
                        std::abs(std::abs(componentAnchorOffset.x()) - 50.0) <
                            1e-7;
          const QPointF busAnchorOffset = candidateBusAnchor - busCenter;
          const bool busAnchorMatchesAsset =
              ComponentGeometry::busbarIsVertical(busRotations.value(busId, 0))
                  ? std::abs(std::abs(busAnchorOffset.x()) - 4.0) < 1e-7 &&
                        std::abs(busAnchorOffset.y()) < 1e-7
                  : std::abs(std::abs(busAnchorOffset.y()) - 4.0) < 1e-7 &&
                        std::abs(busAnchorOffset.x()) < 1e-7;
          if (!componentAnchorMatchesAsset || !busAnchorMatchesAsset)
            throw std::runtime_error("The selected wire terminal does not "
                                     "match its IEC symbol orientation.");
          busAnchor = candidateBusAnchor;
          busEscape = candidateBusEscape;
          componentEscape = candidateComponentEscape;
          componentAnchor = candidateComponentAnchor;
          path = std::move(candidatePath);
          bestRouteLength = candidateLength;
        }
        // Keep each connection on the long-edge bus port facing its remote
        // equipment whenever that route is feasible. Choosing the globally
        // shortest alternative independently per connection can collapse
        // every tap onto one side of a bus even when both ports are available.
        if (candidateBusPort == preferredBusPort && !path.isEmpty())
          break;
      }
      if (candidateBusPort == preferredBusPort && !path.isEmpty())
        break;
    }
    if (path.isEmpty()) {
      const QString preferredTapKey = device.id + QLatin1Char('|') + busId +
                                      QLatin1Char('|') +
                                      QString::number(preferredBusPort);
      const QPointF preferredBusAnchor =
          allocatedBusTapAnchors.value(preferredTapKey, busCenter);
      const QPointF preferredBusEscape =
          preferredBusAnchor + directionFor(preferredBusPort) * 76.0;
      const auto &preferredGeometry = componentGeometry(device.id);
      const QRectF preferredSymbolObstacle =
          preferredGeometry.symbolBounds.adjusted(-clearance, -clearance,
                                                  clearance, clearance);
      const double preferredEscapeDistance =
          preferredComponentPort == 0
              ? componentCenter.x() - preferredSymbolObstacle.left() + grid
          : preferredComponentPort == 1
              ? preferredSymbolObstacle.right() - componentCenter.x() + grid
          : preferredComponentPort == 2
              ? componentCenter.y() - preferredSymbolObstacle.top() + grid
              : preferredSymbolObstacle.bottom() - componentCenter.y() + grid;
      const QPointF preferredComponentEscape =
          componentCenter +
          directionFor(preferredComponentPort) *
              std::max(grid, std::ceil(preferredEscapeDistance / grid) * grid);
      const bool busEscapeBlocked =
          blockedRouteCells.contains(DpsimTopologyRouter::cellKey(
              static_cast<int>(std::llround(preferredBusEscape.x() / grid)),
              static_cast<int>(std::llround(preferredBusEscape.y() / grid))));
      const bool componentEscapeBlocked =
          blockedRouteCells.contains(DpsimTopologyRouter::cellKey(
              static_cast<int>(
                  std::llround(preferredComponentEscape.x() / grid)),
              static_cast<int>(
                  std::llround(preferredComponentEscape.y() / grid))));
      throw std::runtime_error(
          ("No obstacle-free orthogonal route was found for component " +
           device.id.toStdString() + " at bus " + busId.toStdString() +
           " (bus escape blocked: " + (busEscapeBlocked ? "yes" : "no") +
           ", component escape blocked: " +
           (componentEscapeBlocked ? "yes" : "no") +
           ", candidates: " + std::to_string(busEscapeCandidates) +
           ", blocked: " + std::to_string(blockedBusEscapeCandidates) +
           ", clear without route: " +
           std::to_string(clearEscapeWithoutRouteCandidates) + ")."));
    }
    QVariantList points;
    auto appendPoint = [&](const QPointF &point) {
      if (!points.isEmpty()) {
        const QVariantMap last = points.last().toMap();
        const QPointF previous(last.value(QStringLiteral("x")).toDouble(),
                               last.value(QStringLiteral("y")).toDouble());
        if (QLineF(previous, point).length() < 1e-6)
          return;
      }
      points.push_back(QVariantMap{{QStringLiteral("x"), point.x()},
                                   {QStringLiteral("y"), point.y()}});
    };
    appendPoint(busAnchor);
    appendPoint(busEscape);
    for (const QPointF &point : path)
      appendPoint(point);
    appendPoint(componentEscape);
    appendPoint(componentAnchor);
    routes.insert(device.id + QLatin1Char('|') + busId, points);
  };

  // The geometric preselection above is a fast estimate. For PiLines, route
  // both ends against both busbar ports and both line terminals. Choose the
  // combination with the shortest complete pair of obstacle-free wires.
  QMap<QString, QVariantMap> selectedPiLineRoutes;
  for (const LayoutDevice &device : devices) {
    const bool isPiLine =
        device.kind == QStringLiteral("line") ||
        device.id.contains(QStringLiteral("line"), Qt::CaseInsensitive);
    if (!isPiLine || device.from.isEmpty() || device.to.isEmpty() ||
        !componentPoints.contains(device.id))
      continue;
    const QVector<int> ports =
        validComponentPorts(device, componentRotations.value(device.id, 0));
    if (ports.size() != 2)
      continue;
    auto optionKey = [](const QString &busId, int componentPort, int busPort) {
      return busId + QLatin1Char('|') + QString::number(componentPort) +
             QLatin1Char('|') + QString::number(busPort);
    };
    QMap<QString, QVariantMap> routeOptions;
    QMap<QString, double> routeOptionLengths;
    auto collectRouteOptions = [&](const QString &busId, int terminal) {
      const QVector<int> busPorts = validBusPorts(busRotations.value(busId, 0));
      for (const int componentPort : ports) {
        for (const int busPort : busPorts) {
          const QString key = optionKey(busId, componentPort, busPort);
          QVariantMap candidateRoutes;
          try {
            appendRoute(candidateRoutes, device, busId, terminal, busPort,
                        componentPort);
          } catch (const std::runtime_error &) {
            continue;
          }
          if (candidateRoutes.size() != 1)
            continue;
          double length = 0.0;
          const QVariantList points =
              candidateRoutes.constBegin().value().toList();
          for (qsizetype index = 1; index < points.size(); ++index) {
            const QVariantMap previous = points[index - 1].toMap();
            const QVariantMap current = points[index].toMap();
            length += std::abs(current.value(QStringLiteral("x")).toDouble() -
                               previous.value(QStringLiteral("x")).toDouble()) +
                      std::abs(current.value(QStringLiteral("y")).toDouble() -
                               previous.value(QStringLiteral("y")).toDouble());
          }
          routeOptions.insert(key, candidateRoutes);
          routeOptionLengths.insert(key, length);
        }
      }
    };
    collectRouteOptions(device.from, 0);
    collectRouteOptions(device.to, 1);

    const int preferredFromComponentPort =
        pairedComponentPorts.value(connectionKey(device.id, device.from),
                                   componentSide(device, 0, device.from));
    const int preferredToComponentPort =
        pairedComponentPorts.value(connectionKey(device.id, device.to),
                                   componentSide(device, 1, device.to));
    const int preferredFromBusPort =
        busSide(device.from, componentPoints.value(device.id));
    const int preferredToBusPort =
        busSide(device.to, componentPoints.value(device.id));
    const QVector<int> fromBusPorts =
        validBusPorts(busRotations.value(device.from, 0));
    const QVector<int> toBusPorts =
        validBusPorts(busRotations.value(device.to, 0));
    double bestLength = std::numeric_limits<double>::infinity();
    int bestPreferenceMatches = -1;
    QVariantMap bestRoutes;
    int bestFromComponentPort = ports[0];
    int bestToComponentPort = ports[1];
    for (int pairing = 0; pairing < 2; ++pairing) {
      const int fromComponentPort = pairing == 0 ? ports[0] : ports[1];
      const int toComponentPort = pairing == 0 ? ports[1] : ports[0];
      for (const int fromBusPort : fromBusPorts) {
        for (const int toBusPort : toBusPorts) {
          const QString fromKey =
              optionKey(device.from, fromComponentPort, fromBusPort);
          const QString toKey =
              optionKey(device.to, toComponentPort, toBusPort);
          if (!routeOptionLengths.contains(fromKey) ||
              !routeOptionLengths.contains(toKey))
            continue;
          const double totalLength = routeOptionLengths.value(fromKey) +
                                     routeOptionLengths.value(toKey);
          const int preferenceMatches =
              static_cast<int>(fromComponentPort ==
                               preferredFromComponentPort) +
              static_cast<int>(toComponentPort == preferredToComponentPort) +
              static_cast<int>(fromBusPort == preferredFromBusPort) +
              static_cast<int>(toBusPort == preferredToBusPort);
          // PiLine terminal identity is electrical-model metadata; visually
          // the two ends may be swapped. Compare every terminal/bus-port
          // pairing by the complete orthogonal wire length first. Facing-port
          // preferences only break equal-length ties, so a long detour cannot
          // win merely because both bus taps point toward the line's center.
          if (totalLength > bestLength + 1e-7 ||
              (std::abs(totalLength - bestLength) <= 1e-7 &&
               preferenceMatches <= bestPreferenceMatches))
            continue;
          bestLength = totalLength;
          bestPreferenceMatches = preferenceMatches;
          bestFromComponentPort = fromComponentPort;
          bestToComponentPort = toComponentPort;
          bestRoutes = routeOptions.value(fromKey);
          const QVariantMap toRoutes = routeOptions.value(toKey);
          for (auto route = toRoutes.cbegin(); route != toRoutes.cend();
               ++route)
            bestRoutes.insert(route.key(), route.value());
        }
      }
    }
    if (std::isfinite(bestLength) && bestRoutes.size() == 2) {
      pairedComponentPorts.insert(connectionKey(device.id, device.from),
                                  bestFromComponentPort);
      pairedComponentPorts.insert(connectionKey(device.id, device.to),
                                  bestToComponentPort);
      selectedPiLineRoutes.insert(device.id, bestRoutes);
    }
  }

  QVariantMap routedConnections;
  for (const LayoutDevice &device : devices) {
    if (!device.from.isEmpty() && !device.to.isEmpty()) {
      if (selectedPiLineRoutes.contains(device.id)) {
        const QVariantMap routes = selectedPiLineRoutes.value(device.id);
        for (auto route = routes.cbegin(); route != routes.cend(); ++route)
          routedConnections.insert(route.key(), route.value());
      } else {
        appendRoute(routedConnections, device, device.from, 0, -1, -1);
        appendRoute(routedConnections, device, device.to, 1, -1, -1);
      }
    } else if (!device.bus.isEmpty()) {
      appendRoute(routedConnections, device, device.bus, 0, -1, -1);
    }
  }

  // A PiLine is a two-terminal branch: it must land on two different buses,
  // and each bus route must terminate on its own opposite IEC terminal. Do
  // not let a partial route or a same-terminal fallback silently render as a
  // connected line.
  for (const LayoutDevice &device : devices) {
    const bool isPiLine =
        device.kind == QStringLiteral("line") ||
        device.id.contains(QStringLiteral("line"), Qt::CaseInsensitive);
    if (!isPiLine)
      continue;
    if (device.from.isEmpty() || device.to.isEmpty() ||
        device.from == device.to || !componentPoints.contains(device.id))
      throw std::runtime_error(("PiLine " + device.id.toStdString() +
                                " must connect two distinct buses.")
                                   .c_str());
    const QString fromKey = device.id + QLatin1Char('|') + device.from;
    const QString toKey = device.id + QLatin1Char('|') + device.to;
    if (!routedConnections.contains(fromKey) ||
        !routedConnections.contains(toKey))
      throw std::runtime_error(("PiLine " + device.id.toStdString() +
                                " is missing one of its two bus connections.")
                                   .c_str());
    auto terminalAnchor = [&](const QString &key) {
      const QVariantList points = routedConnections.value(key).toList();
      if (points.size() < 2)
        throw std::runtime_error("A PiLine bus route is incomplete.");
      const QVariantMap last = points.back().toMap();
      return QPointF(last.value(QStringLiteral("x")).toDouble(),
                     last.value(QStringLiteral("y")).toDouble());
    };
    const QPointF center = componentPoints.value(device.id);
    const QPointF fromTerminal = terminalAnchor(fromKey) - center;
    const QPointF toTerminal = terminalAnchor(toKey) - center;
    const auto isIECLineTerminal = [](const QPointF &offset) {
      return (std::abs(std::abs(offset.x()) - 50.0) < 1e-7 &&
              std::abs(offset.y()) < 1e-7) ||
             (std::abs(std::abs(offset.y()) - 50.0) < 1e-7 &&
              std::abs(offset.x()) < 1e-7);
    };
    const bool oppositePorts =
        isIECLineTerminal(fromTerminal) && isIECLineTerminal(toTerminal) &&
        std::abs(fromTerminal.x() + toTerminal.x()) < 1e-7 &&
        std::abs(fromTerminal.y() + toTerminal.y()) < 1e-7;
    if (!oppositePorts)
      throw std::runtime_error(
          ("PiLine " + device.id.toStdString() +
           " must use one distinct IEC terminal for each bus.")
              .c_str());
  }

  return {std::move(routedConnections), std::move(blockedRouteCells)};
}

} // namespace DpsimTopologyConnectionRouting
