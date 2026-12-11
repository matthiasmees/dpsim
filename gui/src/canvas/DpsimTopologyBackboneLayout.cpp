// SPDX-License-Identifier: MPL-2.0

#include "DpsimTopologyBackboneLayout.h"

#include "DpsimTopologyMeshedCoreLayout.h"

#include <QLineF>
#include <QMap>
#include <QPointF>
#include <QSet>
#include <QStringList>
#include <QVector>

#include <algorithm>
#include <cmath>
#include <queue>

namespace DpsimTopologyBackboneLayout {

QMap<QString, QPointF>
refine(const QStringList &busIds,
       const QVector<DpsimTopologyLayoutModel::LayoutDevice> &devices,
       QMap<QString, QPointF> busPoints, double branchSpacing,
       double horizontalSpread, double grid, bool hasSeededPositions) {
  using DpsimTopologyLayoutModel::LayoutDevice;
  // Separate the meshed backbone from its radial branches. Neato gives us a
  // stable starting embedding for a meshed core; terminal trees are then
  // arranged outside that core in deterministic lanes. Simple-cycle cores use
  // an explicit ellipse, which preserves the closed-loop structure of compact
  // transmission grids such as IEEE9 without benchmark-specific coordinates.
  QMap<QString, QSet<QString>> neighborSets;
  QVector<QPair<QString, QString>> networkEdges;
  for (const QString &id : busIds)
    neighborSets.insert(id, {});
  for (const LayoutDevice &device : devices) {
    if (device.from.isEmpty() || device.to.isEmpty() ||
        device.from == device.to || !neighborSets.contains(device.from) ||
        !neighborSets.contains(device.to))
      continue;
    neighborSets[device.from].insert(device.to);
    neighborSets[device.to].insert(device.from);
    networkEdges.push_back({device.from, device.to});
  }
  QMap<QString, int> remainingDegree;
  QSet<QString> coreBuses;
  std::queue<QString> leafBuses;
  for (const QString &id : busIds) {
    const int degree = neighborSets.value(id).size();
    remainingDegree.insert(id, degree);
    if (degree <= 1)
      leafBuses.push(id);
    else
      coreBuses.insert(id);
  }
  while (!leafBuses.empty()) {
    const QString leaf = leafBuses.front();
    leafBuses.pop();
    if (!coreBuses.remove(leaf))
      continue;
    for (const QString &neighbor : neighborSets.value(leaf)) {
      if (!coreBuses.contains(neighbor))
        continue;
      const int degree = remainingDegree.value(neighbor) - 1;
      remainingDegree.insert(neighbor, degree);
      if (degree <= 1)
        leafBuses.push(neighbor);
    }
  }
  if (coreBuses.size() >= 3 && !hasSeededPositions) {
    QStringList orderedCore = coreBuses.values();
    std::sort(orderedCore.begin(), orderedCore.end());
    bool simpleCycle = std::all_of(
        orderedCore.cbegin(), orderedCore.cend(), [&](const QString &id) {
          int coreDegree = 0;
          for (const QString &neighbor : neighborSets.value(id))
            if (coreBuses.contains(neighbor))
              ++coreDegree;
          return coreDegree == 2;
        });
    QStringList cycleOrder;
    if (simpleCycle) {
      const QString start = orderedCore.front();
      QString previous;
      QString current = start;
      QSet<QString> visited;
      for (qsizetype step = 0; step <= orderedCore.size(); ++step) {
        if (visited.contains(current))
          break;
        visited.insert(current);
        cycleOrder.push_back(current);
        QStringList nextCandidates = neighborSets.value(current).values();
        nextCandidates.removeAll(previous);
        std::sort(nextCandidates.begin(), nextCandidates.end());
        if (nextCandidates.isEmpty())
          break;
        const QString next = nextCandidates.front();
        previous = current;
        current = next;
        if (current == start)
          break;
      }
      simpleCycle = cycleOrder.size() == orderedCore.size() && current == start;
    }
    QPointF coreCenter;
    for (const QString &id : orderedCore)
      coreCenter += busPoints.value(id);
    coreCenter /= orderedCore.size();
    if (simpleCycle) {
      constexpr double pi = 3.14159265358979323846;
      const double radius =
          std::max(branchSpacing,
                   branchSpacing / (2.0 * std::sin(pi / cycleOrder.size())));
      for (qsizetype index = 0; index < cycleOrder.size(); ++index) {
        const double angle = -0.5 * pi + 2.0 * pi * static_cast<double>(index) /
                                             cycleOrder.size();
        const QPointF point(coreCenter.x() +
                                radius * horizontalSpread * std::cos(angle),
                            coreCenter.y() + radius * std::sin(angle));
        busPoints.insert(cycleOrder[index],
                         QPointF(std::round(point.x() / grid) * grid,
                                 std::round(point.y() / grid) * grid));
      }
    } else {
      const QMap<QString, QPointF> refinedCore =
          DpsimTopologyMeshedCoreLayout::refine(
              neighborSets, coreBuses, networkEdges, busPoints, branchSpacing);
      coreCenter = {};
      for (const QString &id : orderedCore) {
        const QPointF point = refinedCore.value(id, busPoints.value(id));
        busPoints.insert(id, QPointF(std::round(point.x() / grid) * grid,
                                     std::round(point.y() / grid) * grid));
        coreCenter += busPoints.value(id);
      }
      coreCenter /= orderedCore.size();
      struct RadialBranch {
        QString bus;
        QString parent;
        QPointF outward;
        QPointF side;
      };
      QVector<RadialBranch> frontier;
      QSet<QString> placedExternal;
      for (const QString &parent : orderedCore) {
        QPointF outward = busPoints.value(parent) - coreCenter;
        if (QLineF(QPointF(), outward).length() < grid) {
          outward = QPointF(1.0, 0.0);
          const QStringList coreNeighbors = [&]() {
            QStringList result;
            for (const QString &neighbor : neighborSets.value(parent))
              if (coreBuses.contains(neighbor))
                result.push_back(neighbor);
            std::sort(result.begin(), result.end());
            return result;
          }();
          if (coreNeighbors.size() >= 2)
            outward = busPoints.value(coreNeighbors.last()) -
                      busPoints.value(coreNeighbors.front());
        }
        const double length =
            std::max(1.0, QLineF(QPointF(), outward).length());
        outward /= length;
        const QPointF side(-outward.y(), outward.x());
        QStringList children;
        for (const QString &neighbor : neighborSets.value(parent))
          if (!coreBuses.contains(neighbor))
            children.push_back(neighbor);
        std::sort(children.begin(), children.end());
        for (const QString &child : children) {
          if (placedExternal.contains(child))
            continue;
          placedExternal.insert(child);
          frontier.push_back({child, parent, outward, side});
        }
      }
      while (!frontier.isEmpty()) {
        const RadialBranch branch = frontier.front();
        frontier.pop_front();
        const QPointF parentPoint = busPoints.value(branch.parent);
        QStringList siblings;
        for (const QString &neighbor : neighborSets.value(branch.parent))
          if (!coreBuses.contains(neighbor))
            siblings.push_back(neighbor);
        std::sort(siblings.begin(), siblings.end());
        const qsizetype siblingIndex = siblings.indexOf(branch.bus);
        const double lane = (static_cast<double>(siblingIndex) -
                             0.5 * static_cast<double>(siblings.size() - 1)) *
                            branchSpacing * 0.55;
        const QPointF point =
            parentPoint + branch.outward * branchSpacing + branch.side * lane;
        busPoints.insert(branch.bus,
                         QPointF(std::round(point.x() / grid) * grid,
                                 std::round(point.y() / grid) * grid));
        QStringList children;
        for (const QString &neighbor : neighborSets.value(branch.bus))
          if (!coreBuses.contains(neighbor) && neighbor != branch.parent &&
              !placedExternal.contains(neighbor))
            children.push_back(neighbor);
        std::sort(children.begin(), children.end());
        for (const QString &child : children) {
          placedExternal.insert(child);
          frontier.push_back({child, branch.bus, branch.outward, branch.side});
        }
      }
    }
  }
  return busPoints;
}

} // namespace DpsimTopologyBackboneLayout
