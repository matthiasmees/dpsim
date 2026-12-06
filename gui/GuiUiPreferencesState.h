// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QString>
#include <QVariantMap>

/// User-facing preferences shared by settings, canvas, and simulation paths.
struct GuiUiPreferencesState {
  QString theme = QStringLiteral("System");
  double canvasFontScale = 1.0;
  double blockSizeScale = 1.0;
  QString symbolStyle = QStringLiteral("IEC");
  QVariantMap loggingOptions;
};
