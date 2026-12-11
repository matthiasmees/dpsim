// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <QString>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>

struct CanvasEventCreation {
  bool created = false;
  QVariantMap event;
  QString message;
};

class CanvasEventEditor {
public:
  static bool supportsTemplate(const QString &templateId);
  static QVariantList targets(const QString &templateId, const QString &mode,
                              const QVariantMap &configuration,
                              const QString &type);
  static CanvasEventCreation createDefault(const QString &templateId,
                                           const QString &mode,
                                           const QVariantMap &configuration,
                                           const QString &type);
  static bool update(QVariantMap &configuration, int index, const QString &key,
                     const QVariant &value, const QString &templateId,
                     const QString &mode);
  static bool remove(QVariantMap &configuration, int index);
};
