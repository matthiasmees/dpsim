// SPDX-License-Identifier: MPL-2.0

#include "DpsimTopologyGridLayout.h"
#include "DpsimTopologyBackboneLayout.h"
#include "DpsimTopologyBusLayout.h"
#include "DpsimTopologyComponentPlacement.h"
#include "DpsimTopologyConnectionRouting.h"
#include "DpsimTopologyInputBuilder.h"
#include "DpsimTopologyLayoutFinalizer.h"
#include "DpsimTopologyLayoutModel.h"
#include "DpsimTopologySymbolGeometry.h"

#include "ComponentGeometry.h"
#include "DpsimTopologyGraphvizLayout.h"
#include "DpsimTopologyRouter.h"

#include <dpsim-models/Config.h>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QLineF>
#include <QMap>
#include <QPointF>
#include <QRectF>
#include <QRegularExpression>
#include <QQueue>
#include <QSet>
#include <QStandardPaths>
#include <QStringList>
#include <QVariantMap>
#include <QVector>

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>

using DpsimTopologyLayoutModel::LayoutDevice;
using DpsimTopologyLayoutModel::LayoutTopologyInput;

namespace {
// Keep very large imported grids interactive. The detailed SVG collision and
// obstacle router is intended for editable diagrams; its all-pairs geometry
// work is disproportionate for thousands of buses. This layered overview is
// deterministic, linear in the topology size, and still emits a routed
// connection from every device terminal to its bus.
QVariantMap layeredOverviewLayout(const LayoutTopologyInput &topology,
                                  double requestedWidth,
                                  double requestedHeight) {
  constexpr double layerSpacing = 320.0;
  constexpr double rowSpacing = 180.0;
  constexpr double componentOffset = 120.0;
  QMap<QString, QStringList> adjacency;
  for (const QString &busId : topology.busIds)
    adjacency.insert(busId, {});
  for (const LayoutDevice &device : topology.devices) {
    if (!device.from.isEmpty() && !device.to.isEmpty() &&
        device.from != device.to && adjacency.contains(device.from) &&
        adjacency.contains(device.to)) {
      adjacency[device.from].push_back(device.to);
      adjacency[device.to].push_back(device.from);
    }
  }
  for (auto it = adjacency.begin(); it != adjacency.end(); ++it) {
    auto &neighbors = it.value();
    std::sort(neighbors.begin(), neighbors.end());
    neighbors.erase(std::unique(neighbors.begin(), neighbors.end()),
                    neighbors.end());
  }

  QMap<QString, int> depth;
  QMap<int, QStringList> layers;
  QStringList roots = topology.busIds;
  std::sort(roots.begin(), roots.end());
  for (const QString &root : roots) {
    if (depth.contains(root))
      continue;
    QQueue<QString> queue;
    depth.insert(root, 0);
    queue.enqueue(root);
    while (!queue.isEmpty()) {
      const QString current = queue.dequeue();
      for (const QString &neighbor : adjacency.value(current)) {
        if (depth.contains(neighbor))
          continue;
        depth.insert(neighbor, depth.value(current) + 1);
        queue.enqueue(neighbor);
      }
    }
  }
  for (const QString &busId : roots)
    layers[depth.value(busId)].push_back(busId);
  int maxRows = 1;
  int maxDepth = 0;
  for (auto it = layers.begin(); it != layers.end(); ++it) {
    std::sort(it.value().begin(), it.value().end());
    maxRows = std::max(maxRows, static_cast<int>(it.value().size()));
    maxDepth = std::max(maxDepth, it.key());
  }
  const double width = std::max(requestedWidth,
                                (maxDepth + 1) * layerSpacing + 240.0);
  const double height = std::max(requestedHeight, maxRows * rowSpacing + 240.0);
  QMap<QString, QPointF> busPoints;
  for (auto it = layers.cbegin(); it != layers.cend(); ++it) {
    const double layerHeight = (it.value().size() - 1) * rowSpacing;
    for (qsizetype row = 0; row < it.value().size(); ++row)
      busPoints.insert(it.value().at(row),
                       QPointF(120.0 + it.key() * layerSpacing,
                               (height - layerHeight) * 0.5 + row * rowSpacing));
  }

  QVariantMap positions;
  for (auto it = busPoints.cbegin(); it != busPoints.cend(); ++it)
    positions.insert(QStringLiteral("bus:") + it.key(),
                     QVariantMap{{QStringLiteral("x"), it.value().x() / width},
                                 {QStringLiteral("y"), it.value().y() / height},
                                 {QStringLiteral("rotationDeg"), 0}});
  QVariantMap routes;
  QMap<QString, int> terminalLanes;
  for (const LayoutDevice &device : topology.devices) {
    QStringList terminals;
    if (!device.from.isEmpty() && busPoints.contains(device.from))
      terminals.push_back(device.from);
    if (!device.to.isEmpty() && device.to != device.from &&
        busPoints.contains(device.to))
      terminals.push_back(device.to);
    if (terminals.isEmpty() && !device.bus.isEmpty() &&
        busPoints.contains(device.bus))
      terminals.push_back(device.bus);
    if (terminals.isEmpty())
      continue;
    QPointF componentPoint;
    if (terminals.size() > 1) {
      componentPoint = (busPoints.value(terminals[0]) +
                        busPoints.value(terminals[1])) * 0.5;
    } else {
      const QString &bus = terminals.front();
      const int lane = terminalLanes[bus]++;
      componentPoint = busPoints.value(bus) +
                       QPointF(componentOffset, (lane % 5 - 2) * 34.0);
    }
    positions.insert(QStringLiteral("component:") + device.id,
                     QVariantMap{{QStringLiteral("x"), componentPoint.x() / width},
                                 {QStringLiteral("y"), componentPoint.y() / height},
                                 {QStringLiteral("rotationDeg"), 0}});
    for (const QString &bus : terminals) {
      const QPointF busPoint = busPoints.value(bus);
      const double bendX = (busPoint.x() + componentPoint.x()) * 0.5;
      QVariantList path;
      path << QVariantMap{{QStringLiteral("x"), busPoint.x() / width},
                          {QStringLiteral("y"), busPoint.y() / height}}
           << QVariantMap{{QStringLiteral("x"), bendX / width},
                          {QStringLiteral("y"), busPoint.y() / height}}
           << QVariantMap{{QStringLiteral("x"), bendX / width},
                          {QStringLiteral("y"), componentPoint.y() / height}}
           << QVariantMap{{QStringLiteral("x"), componentPoint.x() / width},
                          {QStringLiteral("y"), componentPoint.y() / height}};
      routes.insert(device.id + QLatin1Char('|') + bus, path);
    }
  }
  return {{QStringLiteral("positions"), positions},
          {QStringLiteral("routes"), routes},
          {QStringLiteral("canvasWidth"), width},
          {QStringLiteral("canvasHeight"), height},
          {QStringLiteral("gridSpacing"), 10.0},
          {QStringLiteral("minimumClearance"), 20.0}};
}
} // namespace

namespace {
#ifdef WITH_GRAPHVIZ
QVariantMap graphvizGridLayout(const QVariantMap &configuration,
                               double requestedWidth, double requestedHeight) {
  struct LayoutParameters {
    double gridSpacing = 10.0;
    double minimumClearance = 20.0;
    // Keep a readable 400-unit span between bus attachment centers. The robust
    // scale below prevents an isolated short Graphviz edge from inflating
    // every branch; SVG-aware placement and routing enforce local clearances.
    double minimumBranchSpan = 400.0;
  };
  const LayoutParameters parameters;
  const double grid = parameters.gridSpacing;
  const double clearance = parameters.minimumClearance;
  const double branchSpacing = parameters.minimumBranchSpan;
  const LayoutTopologyInput topology =
      DpsimTopologyInputBuilder::build(configuration);
  const QStringList &busIds = topology.busIds;
  const QVector<LayoutDevice> &devices = topology.devices;
  if (busIds.isEmpty())
    return {};
  if (busIds.size() > 1000 || devices.size() > 3000)
    return layeredOverviewLayout(topology, requestedWidth, requestedHeight);
  QMap<QString, double> busbarLengths;
  for (const QString &id : busIds) {
    // Every IEC bus has fixed terminals at the midpoint of its long edges.
    // Do not enlarge or distribute ports along the bar based on its degree.
    busbarLengths.insert(id, 100.0);
  }
  QVector<DpsimTopologyGraphvizLayout::Component> graphvizComponents;
  graphvizComponents.reserve(topology.devices.size());
  for (const LayoutDevice &device : topology.devices)
    graphvizComponents.push_back(
        {device.id, device.kind, device.from, device.to, device.bus});
  QMap<QString, QPointF> rawPositions;
  QMap<QString, QPointF> rawComponentPositions;
  bool hasSeededPositions = true;
  for (const QString &id : busIds) {
    const QVariantMap bus = topology.busRecords.value(id);
    bool xValid = false;
    bool yValid = false;
    const double x = bus.value(QStringLiteral("x")).toDouble(&xValid);
    const double y = bus.value(QStringLiteral("y")).toDouble(&yValid);
    if (!xValid || !yValid || !std::isfinite(x) || !std::isfinite(y) ||
        x < 0.0 || x > 1.0 || y < 0.0 || y > 1.0) {
      hasSeededPositions = false;
      break;
    }
  }
  if (hasSeededPositions) {
    for (const LayoutDevice &device : devices)
      if (!device.hasInitialPosition) {
        hasSeededPositions = false;
        break;
      }
  }
  if (hasSeededPositions) {
    // The native C++ renderer provides a topology-aware starting diagram.
    // Preserve its structure when it is complete, while recalculating IEC
    // orientations and all orthogonal wire routes below. Rebuilding a known
    // good imported graph from an unseeded force layout can make it much less
    // readable, especially for compact meshed networks.
    for (const QString &id : busIds) {
      const QVariantMap bus = topology.busRecords.value(id);
      rawPositions.insert(
          id,
          QPointF(bus.value(QStringLiteral("x")).toDouble() * requestedWidth,
                  bus.value(QStringLiteral("y")).toDouble() * requestedHeight));
    }
    for (const LayoutDevice &device : devices)
      rawComponentPositions.insert(
          device.id, QPointF(device.initialPosition.x() * requestedWidth,
                             device.initialPosition.y() * requestedHeight));
  } else {
    // Graphviz is only a starting-point generator for networks without a
    // complete saved topology. Running it for a fully seeded network wastes
    // time because its coordinates would immediately be replaced above.
    const DpsimTopologyGraphvizLayout::Coordinates graphviz =
        DpsimTopologyGraphvizLayout::run(topology.busIds, graphvizComponents);
    rawPositions = graphviz.buses;
    rawComponentPositions = graphviz.components;
  }

  // Neato's force layout often returns a nearly square embedding even when
  // the canvas and imported grid are substantially wider. Spread the bus
  // embedding horizontally toward the requested canvas aspect before grid
  // snapping, collision resolution, and routing. This remains topology
  // generic and bounded, and all resulting geometry still lands on the same
  // logical grid.
  double rawMinX = std::numeric_limits<double>::infinity();
  double rawMinY = rawMinX;
  double rawMaxX = -rawMinX;
  double rawMaxY = -rawMinX;
  for (const QPointF &point : rawPositions) {
    rawMinX = std::min(rawMinX, point.x());
    rawMaxX = std::max(rawMaxX, point.x());
    rawMinY = std::min(rawMinY, point.y());
    rawMaxY = std::max(rawMaxY, point.y());
  }
  const double rawWidth = std::max(1.0, rawMaxX - rawMinX);
  const double rawHeight = std::max(1.0, rawMaxY - rawMinY);
  const double requestedAspect = requestedWidth > 0.0 && requestedHeight > 0.0
                                     ? requestedWidth / requestedHeight
                                     : 1.0;
  const double horizontalSpread =
      hasSeededPositions
          ? 1.0
          : std::clamp(requestedAspect / (rawWidth / rawHeight), 1.0, 1.8);
  auto scaledRawPosition = [horizontalSpread](const QPointF &point,
                                              double scale) {
    return QPointF(point.x() * scale * horizontalSpread, point.y() * scale);
  };

  double minimumLinkedDistance = std::numeric_limits<double>::infinity();
  for (const LayoutDevice &device : devices) {
    if (device.from.isEmpty() || device.to.isEmpty() ||
        !rawPositions.contains(device.from) ||
        !rawPositions.contains(device.to))
      continue;
    minimumLinkedDistance =
        std::min(minimumLinkedDistance, QLineF(rawPositions.value(device.from),
                                               rawPositions.value(device.to))
                                            .length());
  }
  double scale = 0.65;
  if (std::isfinite(minimumLinkedDistance) && minimumLinkedDistance > 0)
    scale = std::max(scale, branchSpacing / minimumLinkedDistance);

  QMap<QString, QPointF> busPoints;
  double minX = std::numeric_limits<double>::infinity();
  double minY = minX;
  double maxX = -minX;
  double maxY = -minX;
  for (const QString &id : busIds) {
    const QPointF raw = scaledRawPosition(rawPositions.value(id), scale);
    const QPointF point(std::round(raw.x() / grid) * grid,
                        std::round(raw.y() / grid) * grid);
    busPoints.insert(id, point);
    minX = std::min(minX, point.x());
    maxX = std::max(maxX, point.x());
    minY = std::min(minY, point.y());
    maxY = std::max(maxY, point.y());
  }

  busPoints = DpsimTopologyBackboneLayout::refine(
      busIds, devices, busPoints, branchSpacing, horizontalSpread, grid,
      hasSeededPositions);
  const DpsimTopologyBusLayout::Result busLayout =
      DpsimTopologyBusLayout::resolve(busIds, devices, busPoints, busbarLengths,
                                      grid, clearance, branchSpacing);
  QMap<QString, QPointF> settledBuses = busLayout.positions;
  QMap<QString, int> busRotations = busLayout.rotations;
  QMap<QString, QPointF> componentPoints;
  QMap<QString, int> componentRotations;
  for (const LayoutDevice &device : devices) {
    if (!rawComponentPositions.contains(device.id))
      continue;
    QPointF busDisplacement;
    int connectedBusCount = 0;
    for (const QString &busId : {device.from, device.to, device.bus}) {
      if (busId.isEmpty() || !rawPositions.contains(busId) ||
          !settledBuses.contains(busId))
        continue;
      // Graphviz's equipment node is positioned relative to its terminals.
      // Bus collision resolution may move those terminals afterwards. Carry
      // the equipment by their mean displacement so the electrical branch
      // remains attached to the same part of the topology rather than being
      // left behind at the stale Graphviz coordinate.
      busDisplacement += settledBuses.value(busId) -
                         scaledRawPosition(rawPositions.value(busId), scale);
      ++connectedBusCount;
    }
    if (connectedBusCount > 0)
      busDisplacement /= connectedBusCount;
    QPointF rawComponent =
        scaledRawPosition(rawComponentPositions.value(device.id), scale) +
        busDisplacement;
    if (!device.from.isEmpty() && !device.to.isEmpty() &&
        settledBuses.contains(device.from) && settledBuses.contains(device.to))
      rawComponent =
          (settledBuses.value(device.from) + settledBuses.value(device.to)) *
          0.5;
    QPointF point(std::round(rawComponent.x() / grid) * grid,
                  std::round(rawComponent.y() / grid) * grid);
    double angle = 0.0;
    if (!device.from.isEmpty() && !device.to.isEmpty() &&
        settledBuses.contains(device.from) &&
        settledBuses.contains(device.to)) {
      const QPointF a = settledBuses.value(device.from);
      const QPointF b = settledBuses.value(device.to);
      const QPointF delta = b - a;
      angle = std::atan2(delta.y(), delta.x());
    } else {
      const QString busId =
          !device.bus.isEmpty()
              ? device.bus
              : (!device.from.isEmpty() ? device.from : device.to);
      if (!settledBuses.contains(busId))
        continue;
      const QPointF delta = point - settledBuses.value(busId);
      angle = std::atan2(delta.y(), delta.x());
    }
    componentPoints.insert(device.id, point);
    const bool oneTerminal = device.from.isEmpty() || device.to.isEmpty();
    const bool verticalBranch =
        std::abs(std::sin(angle)) > std::abs(std::cos(angle));
    const bool symbolVertical = device.kind == QStringLiteral("source") ||
                                device.kind == QStringLiteral("generator");
    componentRotations.insert(
        device.id, oneTerminal ? (verticalBranch == symbolVertical ? 0 : 90)
                               : (verticalBranch ? 90 : 0));
  }

  componentPoints = DpsimTopologyComponentPlacement::resolveCollisions(
      devices, componentPoints, componentRotations, settledBuses, busRotations,
      busbarLengths, grid, clearance);

  const DpsimTopologyConnectionRouting::Result routing =
      DpsimTopologyConnectionRouting::route(
          devices, settledBuses, busRotations, busbarLengths, componentPoints,
          componentRotations, requestedWidth, requestedHeight, grid, clearance);
  return DpsimTopologyLayoutFinalizer::finalize(
      devices, settledBuses, busRotations, busbarLengths, componentPoints,
      componentRotations, routing.routes, routing.blockedRouteCells,
      requestedWidth, requestedHeight, grid, clearance);
}
#endif
} // namespace

QVariantMap DpsimTopologyGridLayout::render(const QVariantMap &configuration,
                                            double width, double height) {
#ifdef WITH_GRAPHVIZ
  return graphvizGridLayout(configuration, width, height);
#else
  Q_UNUSED(configuration);
  Q_UNUSED(width);
  Q_UNUSED(height);
  return {};
#endif
}

QVariantMap DpsimTopologyGridLayout::renderOverview(
    const QVariantMap &configuration, double width, double height) {
  return layeredOverviewLayout(DpsimTopologyInputBuilder::build(configuration),
                               width, height);
}
