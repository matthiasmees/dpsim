// SPDX-License-Identifier: MPL-2.0

#include "GuiCimArchiveImport.h"

#include "GuiZipArchive.h"

#include <QFileInfo>
#include <QTemporaryDir>
#include <QUrl>

#include <exception>
#include <memory>
#include <utility>

GuiCimArchiveImport::Result
GuiCimArchiveImport::expand(const QVariantList &fileUrls) {
  Result result;
  for (const QVariant &fileValue : fileUrls) {
    const QUrl fileUrl = fileValue.toUrl();
    QString path = fileUrl.toLocalFile();
    if (path.isEmpty())
      path = fileValue.toString();
    if (QFileInfo(path).suffix().compare(QStringLiteral("zip"),
                                         Qt::CaseInsensitive) != 0) {
      result.files.push_back(fileValue);
      continue;
    }

    result.containsArchive = true;
    auto extracted = std::make_unique<QTemporaryDir>();
    if (!extracted->isValid()) {
      result.errorTitle = QStringLiteral("Could not open CIM demo archive");
      result.errorMessage =
          QStringLiteral("A temporary folder could not be created.");
      result.errorGuidance =
          QStringLiteral("Check available disk space and try again.");
      return result;
    }
    QStringList profiles;
    try {
      profiles = GuiZipArchive::extractCimProfiles(path, extracted->path());
    } catch (const std::exception &error) {
      result.errorTitle = QStringLiteral("Could not open CIM demo archive");
      result.errorMessage = QString::fromUtf8(error.what());
      result.errorGuidance =
          QStringLiteral("Choose a valid ZIP containing XML or RDF profiles.");
      return result;
    }
    for (const QString &profile : profiles)
      result.files.push_back(QVariant::fromValue(QUrl::fromLocalFile(profile)));
    result.temporaryDirectories.push_back(std::move(extracted));
  }
  return result;
}
