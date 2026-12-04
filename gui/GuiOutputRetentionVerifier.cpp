// SPDX-License-Identifier: MPL-2.0

#include "GuiOutputRetentionVerifier.h"

#include "GuiOutputRetention.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTextStream>

#include <cstdlib>

int verifyOutputRetention() {
  QTemporaryDir temporaryDirectory;
  if (!temporaryDirectory.isValid())
    return EXIT_FAILURE;
  const QDir root(temporaryDirectory.path());
  const QString resultsPath = root.filePath(QStringLiteral("results"));
  const QString emtPath = root.filePath(QStringLiteral("emt3-canvas"));
  const QString cxxPath = root.filePath(QStringLiteral("cxx-runs"));
  const QString archivesPath = root.filePath(QStringLiteral("plot-results"));
  if (!QDir().mkpath(resultsPath) || !QDir().mkpath(emtPath) ||
      !QDir().mkpath(cxxPath) || !QDir().mkpath(archivesPath))
    return EXIT_FAILURE;
  for (int i = 0; i < 12; ++i) {
    QFile file(
        QDir(resultsPath)
            .filePath(QStringLiteral("DPsimGUI_Editable_EMT_%1.csv").arg(i)));
    if (!file.open(QIODevice::WriteOnly) || file.write("data") != 4)
      return EXIT_FAILURE;
    file.close();
    file.setFileTime(QDateTime::fromSecsSinceEpoch(1000 + i),
                     QFileDevice::FileModificationTime);
  }
  for (int i = 0; i < 10; ++i) {
    for (const QString &parent : {emtPath, cxxPath}) {
      const QString path = QDir(parent).filePath(QString::number(i));
      if (!QDir().mkpath(path))
        return EXIT_FAILURE;
      QFile payload(QDir(path).filePath(QStringLiteral("run.csv")));
      if (!payload.open(QIODevice::WriteOnly) || payload.write("data") != 4)
        return EXIT_FAILURE;
    }
  }
  QFile archivedSnapshot(
      QDir(archivesPath).filePath(QStringLiteral("kept.json")));
  if (!archivedSnapshot.open(QIODevice::WriteOnly) ||
      archivedSnapshot.write("snapshot") != 8)
    return EXIT_FAILURE;
  const GuiOutputRetentionResult cleanup =
      GuiOutputRetention::prune(temporaryDirectory.path());
  const bool passed =
      cleanup.removedFiles == 2 && cleanup.removedDirectories == 4 &&
      QDir(resultsPath)
              .entryList({QStringLiteral("DPsimGUI_Editable_*.csv")},
                         QDir::Files)
              .size() == 10 &&
      QDir(emtPath).entryList(QDir::Dirs | QDir::NoDotAndDotDot).size() ==
          8 &&
      QDir(cxxPath).entryList(QDir::Dirs | QDir::NoDotAndDotDot).size() ==
          8 &&
      QFileInfo::exists(archivedSnapshot.fileName());
  QTextStream(stdout)
      << "Output retention " << (passed ? "passed" : "failed")
      << " (old generated files pruned; plot archive preserved)\n";
  return passed ? EXIT_SUCCESS : EXIT_FAILURE;
}
