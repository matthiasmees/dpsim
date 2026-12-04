// SPDX-License-Identifier: MPL-2.0

#include "GuiCppExamplePreviewWorkspace.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>

namespace GuiCppExamplePreviewWorkspace {
namespace {

bool copyDirectory(const QString &sourcePath, const QString &destinationPath,
                   QString *error) {
  const QDir source(sourcePath);
  if (!source.exists()) {
    if (error)
      *error = QStringLiteral("Preview input directory is missing: %1")
                   .arg(sourcePath);
    return false;
  }
  if (!QDir().mkpath(destinationPath)) {
    if (error)
      *error = QStringLiteral("Could not create preview input directory: %1")
                   .arg(destinationPath);
    return false;
  }

  QDirIterator entries(source.absolutePath(),
                       QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden |
                           QDir::System,
                       QDirIterator::Subdirectories);
  while (entries.hasNext()) {
    const QString sourceEntryPath = entries.next();
    const QFileInfo sourceEntry(sourceEntryPath);
    if (sourceEntry.isSymLink()) {
      if (error)
        *error = QStringLiteral("Preview input contains an unsupported link: "
                                "%1")
                     .arg(sourceEntryPath);
      return false;
    }
    const QString relativePath =
        source.relativeFilePath(sourceEntryPath);
    const QString destinationEntryPath =
        QDir(destinationPath).filePath(relativePath);
    if (sourceEntry.isDir()) {
      if (!QDir().mkpath(destinationEntryPath)) {
        if (error)
          *error = QStringLiteral("Could not create preview input directory: "
                                  "%1")
                       .arg(destinationEntryPath);
        return false;
      }
      continue;
    }
    if (!sourceEntry.isFile())
      continue;
    if (!QDir().mkpath(QFileInfo(destinationEntryPath).absolutePath()) ||
        !QFile::copy(sourceEntryPath, destinationEntryPath)) {
      if (error)
        *error = QStringLiteral("Could not copy preview input file '%1' to "
                                "'%2'.")
                     .arg(sourceEntryPath, destinationEntryPath);
      return false;
    }
  }
  return true;
}

} // namespace

bool prepare(const QString &runDirectory, const QString &sourceRoot,
            QString *error) {
  if (error)
    error->clear();
  if (!QDir().mkpath(QDir(runDirectory).filePath(QStringLiteral("logs")))) {
    if (error)
      *error = QStringLiteral("Could not create the preview log directory.");
    return false;
  }
  for (const QString &relativePath :
       {QStringLiteral("configs"), QStringLiteral("dpsim")}) {
    if (!copyDirectory(QDir(sourceRoot).filePath(relativePath),
                       QDir(runDirectory).filePath(relativePath), error))
      return false;
  }
  return true;
}

} // namespace GuiCppExamplePreviewWorkspace
