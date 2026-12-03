#pragma once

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

} // namespace ComponentGeometry
