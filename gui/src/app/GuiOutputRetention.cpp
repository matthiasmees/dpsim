// SPDX-License-Identifier: MPL-2.0

#include "GuiOutputRetention.h"

#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QFileInfoList>

#include <algorithm>

namespace {
constexpr qsizetype kRetainedEditableCsvFiles = 10;
constexpr qsizetype kRetainedRunDirectories = 8;

bool newerFirst(const QFileInfo &left, const QFileInfo &right) {
  const QDateTime leftModified = left.lastModified();
  const QDateTime rightModified = right.lastModified();
  if (leftModified == rightModified)
    return left.fileName() > right.fileName();
  return leftModified > rightModified;
}

void pruneFiles(const QString &directoryPath, const QString &nameFilter,
                GuiOutputRetentionResult &result) {
  QDir directory(directoryPath);
  QFileInfoList files = directory.entryInfoList(
      {nameFilter}, QDir::Files | QDir::Readable | QDir::NoDotAndDotDot);
  std::sort(files.begin(), files.end(), newerFirst);
  for (qsizetype i = kRetainedEditableCsvFiles; i < files.size(); ++i) {
    const QFileInfo &file = files.at(i);
    const quint64 bytes = static_cast<quint64>(file.size());
    if (QFile::remove(file.absoluteFilePath())) {
      ++result.removedFiles;
      result.removedBytes += bytes;
    }
  }
}

void pruneRunDirectories(const QString &directoryPath,
                         GuiOutputRetentionResult &result) {
  QDir directory(directoryPath);
  QFileInfoList runDirectories = directory.entryInfoList(
      QDir::Dirs | QDir::NoDotAndDotDot | QDir::Readable);
  std::sort(runDirectories.begin(), runDirectories.end(), newerFirst);
  for (qsizetype i = kRetainedRunDirectories; i < runDirectories.size(); ++i) {
    const QFileInfo &runDirectory = runDirectories.at(i);
    const QString path = runDirectory.absoluteFilePath();
    QDirIterator iterator(path, QDir::Files | QDir::NoDotAndDotDot,
                          QDirIterator::Subdirectories);
    quint64 bytes = 0;
    while (iterator.hasNext()) {
      iterator.next();
      bytes += static_cast<quint64>(iterator.fileInfo().size());
    }
    if (QDir(path).removeRecursively()) {
      ++result.removedDirectories;
      result.removedBytes += bytes;
    }
  }
}
} // namespace

GuiOutputRetentionResult
GuiOutputRetention::prune(const QString &appDataDirectory) {
  GuiOutputRetentionResult result;
  if (appDataDirectory.trimmed().isEmpty())
    return result;

  const QDir appData(appDataDirectory);
  pruneFiles(appData.filePath(QStringLiteral("results")),
             QStringLiteral("DPsimGUI_Editable_*.csv"), result);
  pruneRunDirectories(appData.filePath(QStringLiteral("emt3-canvas")), result);
  pruneRunDirectories(appData.filePath(QStringLiteral("cxx-runs")), result);
  return result;
}
