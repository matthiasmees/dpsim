// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QString>
#include <QTemporaryDir>
#include <QVariantList>

#include <memory>
#include <vector>

class GuiCimArchiveImport {
public:
  struct Result {
    QVariantList files;
    std::vector<std::unique_ptr<QTemporaryDir>> temporaryDirectories;
    QString errorTitle;
    QString errorMessage;
    QString errorGuidance;
    bool containsArchive = false;
  };

  static Result expand(const QVariantList &fileUrls);
};
