// SPDX-License-Identifier: MPL-2.0
#pragma once

#include "DpsimTopologyLayoutModel.h"

namespace DpsimTopologyBackboneLayout {

/// Position a meshed core and its attached radial branches on the layout grid.
QMap<QString, QPointF>
refine(const QStringList &busIds,
       const QVector<DpsimTopologyLayoutModel::LayoutDevice> &devices,
       QMap<QString, QPointF> busPoints, double branchSpacing,
       double horizontalSpread, double gridSpacing, bool hasSeededPositions);

} // namespace DpsimTopologyBackboneLayout
