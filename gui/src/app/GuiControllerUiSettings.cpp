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
  if (std::abs(m_uiPreferences.canvasFontScale - scale) < 1e-9)
    return;
  m_uiPreferences.canvasFontScale = scale;
  GuiSettingsStore::saveCanvasFontScale(scale);
  emit canvasAppearanceChanged();
}

void GuiController::setBlockSizeScale(double value) {
  if (!std::isfinite(value))
    return;
  const double scale = std::clamp(value, 0.75, 1.5);
  if (std::abs(m_uiPreferences.blockSizeScale - scale) < 1e-9)
    return;
  m_uiPreferences.blockSizeScale = scale;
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
      iecStyle, orientedAsset, rotationDegrees, side,
      m_uiPreferences.blockSizeScale, additionalScale);
}

QPointF GuiController::busbarPortOffset(int side, double rotationDegrees,
                                        double additionalScale) const {
  return ComponentGeometry::busbarPortOffset(
      side, rotationDegrees, m_uiPreferences.blockSizeScale, additionalScale);
}

void GuiController::setSymbolStyle(const QString &style) {
  const QString normalizedStyle =
      style == QStringLiteral("IEEE") ? QStringLiteral("IEC") : style;
  if (normalizedStyle != QStringLiteral("Rectangle") &&
      normalizedStyle != QStringLiteral("IEC"))
    return;
  if (m_uiPreferences.symbolStyle == normalizedStyle)
    return;
  m_uiPreferences.symbolStyle = normalizedStyle;
  GuiSettingsStore::saveSymbolStyle(normalizedStyle);
  emit canvasAppearanceChanged();
  updateProjectModified();
}

bool GuiController::loggingOptionEnabled(const QString &key) const {
  return m_uiPreferences.loggingOptions.value(key, true).toBool();
}

void GuiController::setLoggingOption(const QString &key, bool enabled) {
  if (!GuiSettingsStore::setLoggingOption(m_uiPreferences.loggingOptions, key,
                                          enabled))
    return;
  emit loggingOptionsChanged();
}

void GuiController::setTheme(const QString &theme) {
  if (theme != QStringLiteral("System") && theme != QStringLiteral("Light") &&
      theme != QStringLiteral("Dark"))
    return;
  if (m_uiPreferences.theme == theme)
    return;
  m_uiPreferences.theme = theme;
  GuiSettingsStore::saveTheme(theme);
  emit themeChanged();
}
