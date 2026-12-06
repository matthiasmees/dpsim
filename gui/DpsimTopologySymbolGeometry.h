// SPDX-License-Identifier: MPL-2.0
#pragma once

#include "DpsimTopologyLayoutModel.h"

#include <QRectF>

namespace DpsimTopologySymbolGeometry {

struct ComponentLayoutGeometry {
  QRectF symbolBounds;
  QRectF labelBounds;
  QRectF occupiedBounds;
  QVector<QPointF> connectionAnchors;
};

ComponentLayoutGeometry
layoutGeometry(const DpsimTopologyLayoutModel::LayoutDevice &device,
               const QPointF &center, int rotationDegrees, double clearance);

bool axisAlignedSegmentIntersectsRect(const QPointF &first,
                                      const QPointF &second,
                                      const QRectF &rectangle);

} // namespace DpsimTopologySymbolGeometry
