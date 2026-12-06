// SPDX-License-Identifier: MPL-2.0
#pragma once

#include "DpsimTopologyLayoutModel.h"

#include <QSet>
#include <QVariantMap>

namespace DpsimTopologyLayoutFinalizer {

QVariantMap
finalize(const QVector<DpsimTopologyLayoutModel::LayoutDevice> &devices,
         const QMap<QString, QPointF> &busPositions,
         const QMap<QString, int> &busRotations,
         const QMap<QString, double> &busbarLengths,
         const QMap<QString, QPointF> &componentPositions,
         const QMap<QString, int> &componentRotations,
         const QVariantMap &routes, const QSet<qint64> &blockedRouteCells,
         double requestedWidth, double requestedHeight, double gridSpacing,
         double clearance);

} // namespace DpsimTopologyLayoutFinalizer
