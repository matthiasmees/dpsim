// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QByteArray>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

class GuiCppExampleExport {
public:
  struct Result {
    bool success = false;
    QString errorTitle;
    QString errorMessage;
    QString errorGuidance;
    QString outputPath;
    QString logMessage;
    QVariantMap registration;
  };

  static Result write(const QString &templateId,
                      const QVariantMap &configuration,
                      const QVariantList &templates,
                      const QString &sourceRootPath,
                      const QString &requestedPath, bool integrateToDpsim);
};
