// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <QPointF>
#include <QSet>
#include <QVector>

namespace DpsimTopologyRouter {

qint64 cellKey(int x, int y);
QVector<QPointF> route(const QPointF &start, const QPointF &goal,
                       const QSet<qint64> &blockedCells, double grid);

} // namespace DpsimTopologyRouter
