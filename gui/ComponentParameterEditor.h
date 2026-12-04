// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <QString>
#include <QVariantMap>

struct ComponentParameterEditResult {
  bool changed = false;
  QString logMessage;
};

class ComponentParameterEditor {
public:
  static ComponentParameterEditResult apply(QVariantMap &configuration,
                                            const QString &templateId,
                                            const QString &kind,
                                            const QString &componentId,
                                            const QString &key, double value);
  static QVariant currentValue(const QVariantMap &configuration,
                               const QString &componentId,
                               const QString &key);
  static bool isValidBatchEdit(const QVariantMap &configuration,
                               const QVariantMap &edit);
};
