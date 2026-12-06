// SPDX-License-Identifier: MPL-2.0

#include "DpsimTopologyRouter.h"

#include <QHash>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <queue>
#include <vector>

namespace DpsimTopologyRouter {
namespace {
struct RouteState {
  int x = 0;
  int y = 0;
};

struct RouteQueueEntry {
  double score = 0.0;
  int nodeIndex = -1;
};

struct RouteSearchNode {
  RouteState state;
  double cost = std::numeric_limits<double>::infinity();
  int previousIndex = -1;
};

struct RouteQueueLater {
  bool operator()(const RouteQueueEntry &a, const RouteQueueEntry &b) const {
    return a.score > b.score;
  }
};

} // namespace

qint64 cellKey(int x, int y) {
  return static_cast<qint64>(
      (static_cast<quint64>(static_cast<quint32>(x)) << 32) |
      static_cast<quint32>(y));
}

QVector<QPointF> route(const QPointF &start, const QPointF &goal,
                       const QSet<qint64> &blockedCells, double grid) {
  const RouteState initial{static_cast<int>(std::llround(start.x() / grid)),
                           static_cast<int>(std::llround(start.y() / grid))};
  const RouteState target{static_cast<int>(std::llround(goal.x() / grid)),
                          static_cast<int>(std::llround(goal.y() / grid))};
  if (blockedCells.contains(cellKey(initial.x, initial.y)) ||
      blockedCells.contains(cellKey(target.x, target.y)))
    return {};
  auto clearManhattanCandidate = [&](const QVector<RouteState> &candidate) {
    for (qsizetype segment = 1; segment < candidate.size(); ++segment) {
      const RouteState a = candidate[segment - 1];
      const RouteState b = candidate[segment];
      const int dx = (b.x > a.x) - (b.x < a.x);
      const int dy = (b.y > a.y) - (b.y < a.y);
      if (dx != 0 && dy != 0)
        return false;
      int x = a.x, y = a.y;
      while (true) {
        if (blockedCells.contains(cellKey(x, y)))
          return false;
        if (x == b.x && y == b.y)
          break;
        x += dx;
        y += dy;
      }
    }
    return true;
  };
  QVector<QVector<RouteState>> directCandidates;
  if (initial.x == target.x || initial.y == target.y)
    directCandidates.push_back({initial, target});
  else {
    directCandidates.push_back({initial, {target.x, initial.y}, target});
    directCandidates.push_back({initial, {initial.x, target.y}, target});
  }
  QVector<RouteState> bestDirect;
  for (const QVector<RouteState> &candidate : directCandidates) {
    if (!clearManhattanCandidate(candidate))
      continue;
    // Wire crossings are allowed in a power-system diagram. Prefer the first
    // clear Manhattan path deterministically instead of bending around wires
    // that were routed earlier.
    bestDirect = candidate;
    break;
  }
  if (!bestDirect.isEmpty()) {
    QVector<QPointF> directRoute;
    for (const RouteState &state : bestDirect)
      directRoute.push_back(QPointF(state.x * grid, state.y * grid));
    return directRoute;
  }

  const std::array<int, 4> dx{1, 0, -1, 0};
  const std::array<int, 4> dy{0, 1, 0, -1};
  auto heuristic = [&](int x, int y) {
    return (std::abs(x - target.x) + std::abs(y - target.y)) * grid;
  };
  constexpr int maximumVisitedStates = 100000;
  constexpr qint64 maximumDenseCells = 65536;
  for (int padding : {300, 600, 1200, 2400}) {
    const int minX =
        std::min(initial.x, target.x) - static_cast<int>(padding / grid);
    const int maxX =
        std::max(initial.x, target.x) + static_cast<int>(padding / grid);
    const int minY =
        std::min(initial.y, target.y) - static_cast<int>(padding / grid);
    const int maxY =
        std::max(initial.y, target.y) + static_cast<int>(padding / grid);
    const int width = maxX - minX + 1;
    const int height = maxY - minY + 1;
    const qint64 cellCount = static_cast<qint64>(width) * height;
    const bool useDenseStateIndices =
        width > 0 && height > 0 && cellCount <= maximumDenseCells;
    QVector<int> denseStateIndices;
    QHash<qint64, int> sparseStateIndices;
    if (useDenseStateIndices)
      denseStateIndices.fill(-1, static_cast<qsizetype>(cellCount));
    else
      sparseStateIndices.reserve(1024);
    const auto stateIndex = [&](const RouteState &state) {
      if (useDenseStateIndices) {
        const qsizetype index =
            static_cast<qsizetype>(state.x - minX) * height + (state.y - minY);
        return denseStateIndices[index];
      }
      return sparseStateIndices.value(cellKey(state.x, state.y), -1);
    };
    const auto setStateIndex = [&](const RouteState &state, int index) {
      if (useDenseStateIndices) {
        const qsizetype cell =
            static_cast<qsizetype>(state.x - minX) * height + (state.y - minY);
        denseStateIndices[cell] = index;
      } else {
        sparseStateIndices.insert(cellKey(state.x, state.y), index);
      }
    };
    std::priority_queue<RouteQueueEntry, std::vector<RouteQueueEntry>,
                        RouteQueueLater>
        open;
    QVector<RouteSearchNode> searchNodes;
    searchNodes.push_back({initial, 0.0, -1});
    setStateIndex(initial, 0);
    // Keep the heuristic admissible so the first route found is shortest in
    // physical wire length, rather than trading distance for fewer bends.
    constexpr double heuristicWeight = 1.0;
    open.push({heuristicWeight * heuristic(initial.x, initial.y), 0});
    int reached = -1;
    // Bound each route search and keep one compact record per distinct state.
    int visited = 0;
    while (!open.empty() && visited < maximumVisitedStates) {
      const RouteQueueEntry entry = open.top();
      open.pop();
      const RouteSearchNode &currentNode = searchNodes[entry.nodeIndex];
      const int currentIndex = entry.nodeIndex;
      const RouteState current = currentNode.state;
      const double currentCost = currentNode.cost;
      const double queuedScore = entry.score;
      if (queuedScore > currentCost +
                            heuristicWeight * heuristic(current.x, current.y) +
                            1e-9)
        continue;
      ++visited;
      if (current.x == target.x && current.y == target.y) {
        reached = currentIndex;
        break;
      }
      for (int direction = 0; direction < 4; ++direction) {
        const RouteState next{current.x + dx[direction],
                              current.y + dy[direction]};
        if (next.x < minX || next.x > maxX || next.y < minY || next.y > maxY)
          continue;
        if (blockedCells.contains(cellKey(next.x, next.y)))
          continue;
        const double candidateCost = currentCost + grid;
        int nextIndex = stateIndex(next);
        if (nextIndex < 0) {
          nextIndex = searchNodes.size();
          setStateIndex(next, nextIndex);
          searchNodes.push_back({next, candidateCost, currentIndex});
        } else {
          if (candidateCost >= searchNodes[nextIndex].cost)
            continue;
          searchNodes[nextIndex].cost = candidateCost;
          searchNodes[nextIndex].previousIndex = currentIndex;
        }
        open.push({candidateCost + heuristicWeight * heuristic(next.x, next.y),
                   nextIndex});
      }
    }
    if (reached < 0)
      continue;
    QVector<QPointF> path;
    int nodeIndex = reached;
    while (nodeIndex != 0) {
      const RouteSearchNode &node = searchNodes[nodeIndex];
      const RouteState state = node.state;
      path.prepend(QPointF(state.x * grid, state.y * grid));
      nodeIndex = node.previousIndex;
      if (nodeIndex < 0 || nodeIndex >= searchNodes.size())
        return {};
    }
    path.prepend(QPointF(initial.x * grid, initial.y * grid));
    QVector<QPointF> simplified;
    for (const QPointF &point : path) {
      while (simplified.size() >= 2) {
        const QPointF a = simplified[simplified.size() - 2];
        const QPointF b = simplified.last();
        if ((a.x() == b.x() && b.x() == point.x()) ||
            (a.y() == b.y() && b.y() == point.y()))
          simplified.removeLast();
        else
          break;
      }
      simplified.push_back(point);
    }
    return simplified;
  }
  return {};
}

} // namespace DpsimTopologyRouter
