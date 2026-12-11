// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

struct ComponentParameterEditResult {
  bool changed = false;
  bool accepted = false;
  QString logMessage;
};

class ComponentParameterEditor {
public:
  static ComponentParameterEditResult apply(QVariantMap &configuration,
                                            const QString &templateId,
                                            const QString &kind,
                                            const QString &componentId,
                                            const QString &key, double value);
  static bool isEditable(const QVariantMap &configuration,
                         const QString &templateId, const QString &componentId,
                         const QString &key);
  static bool isDisplayable(const QVariantMap &configuration,
                            const QString &componentId, const QString &key,
                            const QString &kind, const QString &listKey);
  static bool applyBatch(QVariantMap &configuration, const QString &templateId,
                         const QVariantList &edits,
                         QStringList *logMessages = nullptr);
};
