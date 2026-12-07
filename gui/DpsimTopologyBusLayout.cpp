// SPDX-License-Identifier: MPL-2.0

#include "DpsimTopologyBusLayout.h"

#include "ComponentGeometry.h"

#include <QHash>
#include <QLineF>
#include <QSet>

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>

namespace DpsimTopologyBusLayout {

QRectF busbarBounds(const QPointF &center, int rotationDeg, double length) {
  // Rotation 90 uses a vertical bar with its long connection edges on the
  // left/right; rotation 0 uses a horizontal bar with top/bottom edges.
  const bool verticalBar = ComponentGeometry::busbarIsVertical(rotationDeg);
  const double width = verticalBar ? 100.0 : length;
  const double height = verticalBar ? length : 100.0;
  return QRectF(center.x() - width / 2.0, center.y() - height / 2.0 - 5.0,
                width, height + 12.0);
}

Result resolve(const QStringList &busIds,
               const QVector<DpsimTopologyLayoutModel::LayoutDevice> &devices,
               const QMap<QString, QPointF> &initialPositions,
               const QMap<QString, double> &busbarLengths, double grid,
               double clearance, double branchSpacing) {
  auto calculateBusRotations = [&](const QMap<QString, QPointF> &coordinates) {
    QMap<QString, int> rotations;
    QMap<QString, std::array<double, 3>> evidenceByBus;
    for (const DpsimTopologyLayoutModel::LayoutDevice &device : devices) {
      if (device.from.isEmpty() || device.to.isEmpty() ||
          !coordinates.contains(device.from) ||
          !coordinates.contains(device.to))
        continue;
      const QPointF delta =
          coordinates.value(device.to) - coordinates.value(device.from);
      for (const QString &id : {device.from, device.to}) {
        if (!evidenceByBus.contains(id))
          evidenceByBus.insert(id, {0.0, 0.0, 0.0});
        auto &evidence = evidenceByBus[id];
        evidence[0] += delta.x() * delta.x();
        evidence[1] += delta.x() * delta.y();
        evidence[2] += delta.y() * delta.y();
      }
    }
    for (const QString &id : busIds) {
      const auto evidence = evidenceByBus.value(id, {0.0, 0.0, 0.0});
      const double angle =
          0.5 * std::atan2(2.0 * evidence[1], evidence[0] - evidence[2]);
      const bool branchHorizontal =
          std::abs(std::cos(angle)) >= std::abs(std::sin(angle));
      rotations.insert(id, branchHorizontal ? 90 : 0);
    }
    return rotations;
  };
  QMap<QString, int> busRotations = calculateBusRotations(initialPositions);

  QHash<QString, int> deviceCountByBus;
  QHash<QString, QSet<QString>> connectedBuses;
  for (const QString &id : busIds) {
    deviceCountByBus.insert(id, 0);
    connectedBuses.insert(id, {});
  }
  for (const DpsimTopologyLayoutModel::LayoutDevice &device : devices) {
    const std::array<QString, 3> incidentBuses{device.from, device.to,
                                               device.bus};
    for (std::size_t index = 0; index < incidentBuses.size(); ++index) {
      const QString &id = incidentBuses[index];
      if (id.isEmpty() || !deviceCountByBus.contains(id))
        continue;
      bool alreadyCounted = false;
      for (std::size_t previous = 0; previous < index; ++previous)
        if (incidentBuses[previous] == id) {
          alreadyCounted = true;
          break;
        }
      if (!alreadyCounted)
        ++deviceCountByBus[id];
    }
    if (!device.from.isEmpty() && !device.to.isEmpty() &&
        device.from != device.to && connectedBuses.contains(device.from) &&
        connectedBuses.contains(device.to)) {
      connectedBuses[device.from].insert(device.to);
      connectedBuses[device.to].insert(device.from);
    }
  }

  // Resolve bus symbol overlaps on the same logical grid. The deterministic
  // order and fixed search rings keep repeated Auto Layout runs stable.
  QStringList orderedBusIds = busIds;
  std::stable_sort(orderedBusIds.begin(), orderedBusIds.end(),
                   [&](const QString &a, const QString &b) {
                     const int da = deviceCountByBus.value(a);
                     const int db = deviceCountByBus.value(b);
                     return da == db ? a < b : da > db;
                   });
  QMap<QString, QPointF> settledBuses;
  QMap<QString, QRectF> settledBusBounds;
  for (const QString &id : orderedBusIds) {
    const QPointF origin = initialPositions.value(id);
    QPointF chosen = origin;
    auto isFree = [&](const QPointF &candidate) {
      const QRectF candidateBounds =
          busbarBounds(candidate, busRotations.value(id, 0),
                       busbarLengths.value(id))
              .adjusted(-clearance, -clearance, clearance, clearance);
      for (auto it = settledBusBounds.cbegin(); it != settledBusBounds.cend();
           ++it) {
        // Reserve room for each bus symbol plus its obstacle-aware wire
        // clearance. Tighter spacing can make adjacent routing obstacles form
        // a continuous wall even when the bus artwork itself does not touch.
        if (candidateBounds.intersects(it.value()))
          return false;
      }
      for (const QString &neighbor : connectedBuses.value(id)) {
        if (settledBuses.contains(neighbor) &&
            QLineF(candidate, settledBuses.value(neighbor)).length() <
                branchSpacing)
          return false;
      }
      return true;
    };
    if (!isFree(chosen)) {
      bool found = false;
      for (int radius = 1; radius <= 100 && !found; ++radius) {
        for (int dx = -radius; dx <= radius && !found; ++dx) {
          for (int dy = -radius; dy <= radius; ++dy) {
            if (std::max(std::abs(dx), std::abs(dy)) != radius)
              continue;
            const QPointF candidate(origin.x() + dx * grid,
                                    origin.y() + dy * grid);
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
            "Grid placement could not separate overlapping buses.");
    }
    settledBuses.insert(id, chosen);
    settledBusBounds.insert(
        id,
        busbarBounds(chosen, busRotations.value(id, 0), busbarLengths.value(id))
            .adjusted(-clearance, -clearance, clearance, clearance));
  }
  busRotations = calculateBusRotations(settledBuses);

  return {settledBuses, busRotations};
}

} // namespace DpsimTopologyBusLayout
