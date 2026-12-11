#pragma once

#include <QPointF>

#include <cmath>

namespace ComponentGeometry {

inline int rotationSteps(double rotationDegrees) noexcept {
  if (!std::isfinite(rotationDegrees))
    return 0;
  const double roundedSteps = std::floor(rotationDegrees / 90.0 + 0.5);
  int normalizedSteps = static_cast<int>(std::fmod(roundedSteps, 4.0));
  if (normalizedSteps < 0)
    normalizedSteps += 4;
  return normalizedSteps;
}

inline int nextQuarterTurn(double rotationDegrees) noexcept {
  return ((rotationSteps(rotationDegrees) + 1) % 4) * 90;
}

inline bool hasOddQuarterTurn(double rotationDegrees) noexcept {
  return rotationSteps(rotationDegrees) % 2 != 0;
}

inline int rotatePortSide(int side, double rotationDegrees) noexcept {
  if (side < 0 || side > 3)
    return side;
  constexpr int rotatedSide[4] = {2, 3, 1, 0};
  for (int step = 0; step < rotationSteps(rotationDegrees); ++step)
    side = rotatedSide[side];
  return side;
}

inline bool componentPortsAreVertical(bool verticalArtwork,
                                      double rotationDegrees) noexcept {
  return verticalArtwork != hasOddQuarterTurn(rotationDegrees);
}

inline bool busbarIsVertical(double rotationDegrees) noexcept {
  return hasOddQuarterTurn(rotationDegrees);
}

inline QPointF componentPortOffset(bool iecStyle, bool orientedAsset,
                                   double rotationDegrees, int side,
                                   double blockSizeScale,
                                   double additionalScale) noexcept {
  if (side < 0 || side > 3)
    return {};
  const bool horizontalPort = side < 2;
  double reach = 0.0;
  if (iecStyle && orientedAsset) {
    reach = 50.0;
  } else if (iecStyle) {
    const bool verticalBox = hasOddQuarterTurn(rotationDegrees);
    reach = horizontalPort ? (verticalBox ? 25.0 : 43.0)
                           : (verticalBox ? 43.0 : 25.0);
  } else {
    reach = horizontalPort ? 43.0 : 25.0;
  }
  reach *= blockSizeScale * additionalScale;
  switch (side) {
  case 0:
    return QPointF(-reach, 0.0);
  case 1:
    return QPointF(reach, 0.0);
  case 2:
    return QPointF(0.0, -reach);
  default:
    return QPointF(0.0, reach);
  }
}

inline QPointF busbarPortOffset(int side, double rotationDegrees,
                                double blockSizeScale,
                                double additionalScale) noexcept {
  if (side < 0 || side > 3)
    return {};
  const double reach = 4.0 * blockSizeScale * additionalScale;
  if (busbarIsVertical(rotationDegrees))
    return QPointF(side == 0 ? -reach : reach, 0.0);
  return QPointF(0.0, side == 2 ? -reach : reach);
}

} // namespace ComponentGeometry
