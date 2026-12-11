// SPDX-License-Identifier: MPL-2.0

#include "DpsimTopologyMeshedCoreLayout.h"

#include <QLineF>
#include <QStringList>

#include <algorithm>
#include <cmath>
#include <functional>
#include <utility>

namespace DpsimTopologyMeshedCoreLayout {
namespace {
QVector<QStringList>
biconnectedBusBlocks(const QMap<QString, QSet<QString>> &neighbors,
                     const QSet<QString> &core) {
  QMap<QString, int> discovery;
  QMap<QString, int> low;
  QMap<QString, QString> parent;
  QVector<QPair<QString, QString>> edgeStack;
  QVector<QStringList> blocks;
  int time = 0;

  auto emitBlock = [&](const QString &stopFirst, const QString &stopSecond) {
    QSet<QString> members;
    while (!edgeStack.isEmpty()) {
      const auto edge = edgeStack.takeLast();
      members.insert(edge.first);
      members.insert(edge.second);
      if ((edge.first == stopFirst && edge.second == stopSecond) ||
          (edge.first == stopSecond && edge.second == stopFirst))
        break;
    }
    if (members.size() < 2)
      return;
    QStringList block = members.values();
    std::sort(block.begin(), block.end());
    blocks.push_back(std::move(block));
  };

  std::function<void(const QString &)> visit = [&](const QString &bus) {
    discovery.insert(bus, ++time);
    low.insert(bus, time);
    QStringList adjacent = neighbors.value(bus).values();
    std::sort(adjacent.begin(), adjacent.end());
    for (const QString &neighbor : adjacent) {
      if (!core.contains(neighbor))
        continue;
      if (!discovery.contains(neighbor)) {
        parent.insert(neighbor, bus);
        edgeStack.push_back({bus, neighbor});
        visit(neighbor);
        low[bus] = std::min(low.value(bus), low.value(neighbor));
        if (low.value(neighbor) >= discovery.value(bus))
          emitBlock(bus, neighbor);
      } else if (parent.value(bus) != neighbor &&
                 discovery.value(neighbor) < discovery.value(bus)) {
        low[bus] = std::min(low.value(bus), discovery.value(neighbor));
        edgeStack.push_back({bus, neighbor});
      }
    }
  };

  QStringList orderedCore = core.values();
  std::sort(orderedCore.begin(), orderedCore.end());
  for (const QString &bus : orderedCore) {
    if (discovery.contains(bus))
      continue;
    parent.insert(bus, {});
    visit(bus);
    if (!edgeStack.isEmpty()) {
      QSet<QString> members;
      while (!edgeStack.isEmpty()) {
        const auto edge = edgeStack.takeLast();
        members.insert(edge.first);
        members.insert(edge.second);
      }
      QStringList block = members.values();
      std::sort(block.begin(), block.end());
      if (block.size() >= 2)
        blocks.push_back(std::move(block));
    }
  }
  return blocks;
}
} // namespace

QMap<QString, QPointF> refine(const QMap<QString, QSet<QString>> &neighbors,
                              const QSet<QString> &core,
                              const QVector<QPair<QString, QString>> &edges,
                              const QMap<QString, QPointF> &initialPositions,
                              double branchSpacing) {
  QStringList orderedCore = core.values();
  std::sort(orderedCore.begin(), orderedCore.end());
  if (orderedCore.size() < 3)
    return initialPositions;

  const double lengthScale = branchSpacing / 108.0;
  const double repulsionStrength = 15500.0 * lengthScale * lengthScale;
  const double springRestLength = branchSpacing;
  constexpr double springStrength = 0.045;
  constexpr double blockCohesion = 0.010;
  constexpr double gravityStrength = 0.010;
  const double maximumStep = 11.0 * lengthScale;
  constexpr int maximumIterations = 35;
  constexpr double convergenceTolerance = 0.10;
  constexpr int stableIterationsRequired = 3;

  QPointF initialCenter;
  QMap<QString, QPointF> position;
  for (const QString &bus : orderedCore)
    initialCenter += initialPositions.value(bus);
  initialCenter /= orderedCore.size();
  for (const QString &bus : orderedCore)
    position.insert(bus, (initialPositions.value(bus) - initialCenter) * 0.85);

  const QVector<QStringList> blocks = biconnectedBusBlocks(neighbors, core);
  QMap<QString, int> blockMultiplicity;
  for (const QStringList &block : blocks)
    for (const QString &bus : block)
      ++blockMultiplicity[bus];

  int stableIterations = 0;
  for (int iteration = 0; iteration < maximumIterations; ++iteration) {
    QMap<QString, QPointF> force;
    for (const QString &bus : orderedCore)
      force.insert(bus, {});

    for (qsizetype first = 0; first < orderedCore.size(); ++first) {
      for (qsizetype second = first + 1; second < orderedCore.size();
           ++second) {
        const QString &firstBus = orderedCore[first];
        const QString &secondBus = orderedCore[second];
        QPointF delta = position.value(firstBus) - position.value(secondBus);
        double distanceSquared = QPointF::dotProduct(delta, delta);
        if (distanceSquared < 25.0) {
          delta +=
              QPointF(first < second ? -5.0 : 5.0, first < second ? 5.0 : -5.0);
          distanceSquared = QPointF::dotProduct(delta, delta);
        }
        const double distance = std::sqrt(distanceSquared);
        const QPointF repulsion =
            delta *
            (repulsionStrength / std::max(1e-9, distanceSquared * distance));
        force[firstBus] += repulsion;
        force[secondBus] -= repulsion;
      }
    }

    for (const auto &edge : edges) {
      if (!core.contains(edge.first) || !core.contains(edge.second) ||
          edge.first == edge.second)
        continue;
      const QPointF delta =
          position.value(edge.second) - position.value(edge.first);
      const double distance = std::max(1.0, QLineF(QPointF(), delta).length());
      const QPointF spring =
          delta * (springStrength * (distance - springRestLength) / distance);
      force[edge.first] += spring;
      force[edge.second] -= spring;
    }

    for (const QStringList &block : blocks) {
      if (block.size() < 2)
        continue;
      QPointF center;
      for (const QString &bus : block)
        center += position.value(bus);
      center /= block.size();
      for (const QString &bus : block) {
        const double articulationFactor =
            blockMultiplicity.value(bus) > 1 ? 0.45 : 1.0;
        force[bus] += (center - position.value(bus)) *
                      (articulationFactor * blockCohesion);
      }
    }

    QPointF center;
    for (const QString &bus : orderedCore)
      center += position.value(bus);
    center /= orderedCore.size();
    double maximumMovement = 0.0;
    for (const QString &bus : orderedCore) {
      force[bus] += (center - position.value(bus)) * gravityStrength;
      const double articulationDamping =
          blockMultiplicity.value(bus) > 1 ? 0.55 : 1.0;
      QPointF step = force.value(bus) * articulationDamping;
      step.setX(std::clamp(step.x(), -maximumStep, maximumStep));
      step.setY(std::clamp(step.y(), -maximumStep, maximumStep));
      maximumMovement =
          std::max(maximumMovement, QLineF(QPointF(), step).length());
      position[bus] += step;
    }
    if (maximumMovement <= convergenceTolerance) {
      if (++stableIterations >= stableIterationsRequired)
        break;
    } else {
      stableIterations = 0;
    }
  }

  QPointF refinedCenter;
  for (const QString &bus : orderedCore)
    refinedCenter += position.value(bus);
  refinedCenter /= orderedCore.size();
  for (const QString &bus : orderedCore)
    position[bus] += initialCenter - refinedCenter;
  return position;
}

} // namespace DpsimTopologyMeshedCoreLayout
