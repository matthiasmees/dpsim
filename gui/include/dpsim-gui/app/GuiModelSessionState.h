// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QString>
#include <QVariantMap>

/// Authoritative domain/model state shared by GUI, persistence, and runners.
struct GuiModelSessionState {
  QString mode = QStringLiteral("EMT");
  // An empty initial ID lets setTemplateId() apply the first selected model.
  QString templateId;
  QVariantMap configuration;
};
