// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QString>
#include <QVariantList>
#include <QVariantMap>

class QUrl;

class GuiCppExampleImport {
public:
  struct Result {
    QString errorTitle;
    QString errorMessage;
    QString errorGuidance;
    QString templateId;
    QString sourceFileName;
    QVariantMap registration;
    QVariantMap readOnlyConfiguration;
    bool readOnlySource = false;
  };

  static Result resolve(const QUrl &fileUrl, const QVariantList &templates,
                        const QString &sourceRootPath);
};
