// SPDX-License-Identifier: MPL-2.0
#pragma once

#include "DpsimTopologyLayoutModel.h"

namespace DpsimTopologyComponentPlacement {

QMap<QString, QPointF> resolveCollisions(
    const QVector<DpsimTopologyLayoutModel::LayoutDevice> &devices,
    const QMap<QString, QPointF> &preferredPositions,
    const QMap<QString, int> &rotations,
    const QMap<QString, QPointF> &busPositions,
    const QMap<QString, int> &busRotations,
    const QMap<QString, double> &busbarLengths, double gridSpacing,
    double clearance);

} // namespace DpsimTopologyComponentPlacement
