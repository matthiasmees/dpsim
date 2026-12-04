// SPDX-License-Identifier: MPL-2.0

#include "GuiController.h"

#include "ComponentGeometry.h"
#include "GuiSettingsStore.h"

#include <algorithm>
#include <cmath>

void GuiController::setCanvasFontScale(double value) {
  if (!std::isfinite(value))
    return;
  const double scale = std::clamp(value, 0.75, 1.5);
  if (std::abs(m_canvasFontScale - scale) < 1e-9)
    return;
  m_canvasFontScale = scale;
  GuiSettingsStore::saveCanvasFontScale(scale);
  emit canvasAppearanceChanged();
}

void GuiController::setBlockSizeScale(double value) {
  if (!std::isfinite(value))
    return;
  const double scale = std::clamp(value, 0.75, 1.5);
  if (std::abs(m_blockSizeScale - scale) < 1e-9)
    return;
  m_blockSizeScale = scale;
  GuiSettingsStore::saveBlockSizeScale(scale);
  emit canvasAppearanceChanged();
}

int GuiController::rotationSteps(double rotationDegrees) const {
  return ComponentGeometry::rotationSteps(rotationDegrees);
}

int GuiController::rotatePortSide(int side, double rotationDegrees) const {
  return ComponentGeometry::rotatePortSide(side, rotationDegrees);
}

bool GuiController::componentPortsAreVertical(bool verticalArtwork,
                                              double rotationDegrees) const {
  return ComponentGeometry::componentPortsAreVertical(verticalArtwork,
                                                      rotationDegrees);
}

QPointF GuiController::componentPortOffset(bool iecStyle, bool orientedAsset,
                                           double rotationDegrees, int side,
                                           double additionalScale) const {
  return ComponentGeometry::componentPortOffset(
      iecStyle, orientedAsset, rotationDegrees, side, m_blockSizeScale,
      additionalScale);
}

QPointF GuiController::busbarPortOffset(int side, double rotationDegrees,
                                        double additionalScale) const {
  return ComponentGeometry::busbarPortOffset(side, rotationDegrees,
                                             m_blockSizeScale, additionalScale);
}

void GuiController::setSymbolStyle(const QString &style) {
  const QString normalizedStyle =
      style == QStringLiteral("IEEE") ? QStringLiteral("IEC") : style;
  if (normalizedStyle != QStringLiteral("Rectangle") &&
      normalizedStyle != QStringLiteral("IEC"))
    return;
  if (m_symbolStyle == normalizedStyle)
    return;
  m_symbolStyle = normalizedStyle;
  GuiSettingsStore::saveSymbolStyle(normalizedStyle);
  emit canvasAppearanceChanged();
  updateProjectModified();
}

bool GuiController::loggingOptionEnabled(const QString &key) const {
  return m_loggingOptions.value(key, true).toBool();
}

void GuiController::setLoggingOption(const QString &key, bool enabled) {
  if (!GuiSettingsStore::setLoggingOption(m_loggingOptions, key, enabled))
    return;
  emit loggingOptionsChanged();
}

void GuiController::setTheme(const QString &theme) {
  if (m_theme == theme)
    return;
  m_theme = theme;
  emit themeChanged();
}
