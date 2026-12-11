// SPDX-License-Identifier: MPL-2.0

#include "DpsimTopologySymbolGeometry.h"

#include "ComponentGeometry.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace DpsimTopologySymbolGeometry {

ComponentLayoutGeometry
layoutGeometry(const DpsimTopologyLayoutModel::LayoutDevice &device,
               const QPointF &center, int rotationDegrees, double clearance) {
  const bool piLine =
      device.kind == QStringLiteral("line") ||
      device.id.contains(QStringLiteral("line"), Qt::CaseInsensitive);
  double width = 100.0;
  double height = piLine ? 20.0 : 100.0;
  if (ComponentGeometry::hasOddQuarterTurn(rotationDegrees))
    std::swap(width, height);
  const double labelWidth = std::clamp(device.label.size() * 6.0, 60.0, 180.0);
  const QRectF symbol(center.x() - width / 2.0, center.y() - height / 2.0,
                      width, height);
  const bool verticalArtwork = device.kind == QStringLiteral("source") ||
                               device.kind == QStringLiteral("generator");
  const bool verticalTerminals = ComponentGeometry::componentPortsAreVertical(
      verticalArtwork, rotationDegrees);
  // Place text beside a vertical two-port symbol so it cannot cover the
  // lower terminal's exit corridor. Horizontal symbols keep their label
  // underneath, clear of the left/right terminal axis.
  const QRectF label =
      verticalTerminals
          ? QRectF(symbol.right() + 2.0, center.y() - 8.0, labelWidth, 16.0)
          : QRectF(center.x() - labelWidth / 2.0, symbol.bottom() + 2.0,
                   labelWidth, 16.0);
  QVector<QPointF> anchors;
  if (verticalTerminals) {
    anchors = {center + ComponentGeometry::componentPortOffset(
                            true, true, rotationDegrees, 2, 1.0, 1.0),
               center + ComponentGeometry::componentPortOffset(
                            true, true, rotationDegrees, 3, 1.0, 1.0)};
  } else {
    anchors = {center + ComponentGeometry::componentPortOffset(
                            true, true, rotationDegrees, 0, 1.0, 1.0),
               center + ComponentGeometry::componentPortOffset(
                            true, true, rotationDegrees, 1, 1.0, 1.0)};
  }
  // The legacy canvas card keeps a fixed outer footprint even when its
  // symbol artwork rotates. Reserve that footprint alongside the IEC symbol
  // and label so layouts remain collision-free in either display style.
  const QRectF legacyCard(center.x() - 46.0, center.y() - 27.0, 92.0, 54.0);
  const QRectF occupied = symbol.united(label)
                              .united(legacyCard)
                              .adjusted(-clearance / 2.0, -clearance / 2.0,
                                        clearance / 2.0, clearance / 2.0);
  return {symbol, label, occupied, anchors};
}

bool axisAlignedSegmentIntersectsRect(const QPointF &first,
                                      const QPointF &second,
                                      const QRectF &rectangle) {
  if (std::abs(first.x() - second.x()) < 1e-7) {
    const double low = std::min(first.y(), second.y());
    const double high = std::max(first.y(), second.y());
    return first.x() >= rectangle.left() && first.x() <= rectangle.right() &&
           high >= rectangle.top() && low <= rectangle.bottom();
  }
  if (std::abs(first.y() - second.y()) < 1e-7) {
    const double low = std::min(first.x(), second.x());
    const double high = std::max(first.x(), second.x());
    return first.y() >= rectangle.top() && first.y() <= rectangle.bottom() &&
           high >= rectangle.left() && low <= rectangle.right();
  }
  return true;
}

} // namespace DpsimTopologySymbolGeometry
