// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <QMap>
#include <QPair>
#include <QPointF>
#include <QSet>
#include <QString>
#include <QVector>

namespace DpsimTopologyMeshedCoreLayout {

QMap<QString, QPointF> refine(const QMap<QString, QSet<QString>> &neighbors,
                              const QSet<QString> &core,
                              const QVector<QPair<QString, QString>> &edges,
                              const QMap<QString, QPointF> &initialPositions,
                              double branchSpacing);

} // namespace DpsimTopologyMeshedCoreLayout
