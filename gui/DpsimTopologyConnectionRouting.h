// SPDX-License-Identifier: MPL-2.0
#pragma once

#include "DpsimTopologyLayoutModel.h"

#include <QSet>
#include <QVariantMap>

namespace DpsimTopologyConnectionRouting {

struct Result {
  QVariantMap routes;
  QSet<qint64> blockedRouteCells;
};

Result route(const QVector<DpsimTopologyLayoutModel::LayoutDevice> &devices,
             const QMap<QString, QPointF> &busPositions,
             const QMap<QString, int> &busRotations,
             const QMap<QString, double> &busbarLengths,
             const QMap<QString, QPointF> &componentPositions,
             const QMap<QString, int> &componentRotations,
             double requestedWidth, double requestedHeight, double gridSpacing,
             double clearance);

} // namespace DpsimTopologyConnectionRouting
