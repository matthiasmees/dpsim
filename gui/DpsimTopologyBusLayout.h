// SPDX-License-Identifier: MPL-2.0
#pragma once

#include "DpsimTopologyLayoutModel.h"

#include <QRectF>

namespace DpsimTopologyBusLayout {

struct Result {
  QMap<QString, QPointF> positions;
  QMap<QString, int> rotations;
};

/// Return the collision footprint used for a busbar of the supplied length.
QRectF busbarBounds(const QPointF &center, int rotationDegrees, double length);

/// Derive busbar orientations and separate overlapping buses on the layout grid.
Result resolve(const QStringList &busIds,
               const QVector<DpsimTopologyLayoutModel::LayoutDevice> &devices,
               const QMap<QString, QPointF> &initialPositions,
               const QMap<QString, double> &busbarLengths, double gridSpacing,
               double clearance, double minimumBranchSpacing);

} // namespace DpsimTopologyBusLayout
