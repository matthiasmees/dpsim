// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

class GuiCimImportJob {
public:
  struct Result {
    QVariantMap configuration;
    QStringList messages;
    QString errorTitle;
    QString errorMessage;
    QString errorGuidance;
    bool cancelled = false;
    bool selectEmtAfterImport = false;
  };

  static Result run(const QVariantList &fileUrls);
};
