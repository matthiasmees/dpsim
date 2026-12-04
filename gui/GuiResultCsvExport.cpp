// SPDX-License-Identifier: MPL-2.0

#include "GuiResultCsvExport.h"

#include "GuiCsvExport.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileDevice>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTextStream>
#include <QVariantList>

namespace GuiResultCsvExport {

SaveResult saveToDownloads(const QString &templateId, const QString &mode,
                           const QVariantMap &results,
                           const QString &destinationDirectory) {
  SaveResult result;
  QString downloads = destinationDirectory;
  if (downloads.isEmpty()) {
    downloads =
        QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    if (downloads.isEmpty())
      downloads =
          QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (downloads.isEmpty())
      downloads = QDir::homePath();
  }
  if (!QDir().mkpath(downloads)) {
    result.error =
        QStringLiteral("Could not create the Downloads folder for the CSV.");
    return result;
  }

  QString caseName = templateId;
  caseName.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_-]")),
                   QStringLiteral("-"));
  const QString fileName =
      QStringLiteral("dpsim-%1-%2.csv")
          .arg(caseName, QDateTime::currentDateTime().toString(
                             QStringLiteral("yyyyMMdd-HHmmss")));
  const QString path = QDir(downloads).filePath(fileName);
  QSaveFile output(path);
  if (!output.open(QIODevice::WriteOnly | QIODevice::Text)) {
    result.error =
        QStringLiteral("Could not save results CSV: %1")
            .arg(output.errorString());
    return result;
  }

  // Display samples are decimated. Prefer the original solver CSV whenever it
  // is available so export retains the run's full resolution.
  if (mode != QStringLiteral("PF")) {
    const QVariantList sources =
        results.value(QStringLiteral("rawDataSources")).toList();
    if (!sources.isEmpty()) {
      const QString sourcePath =
          sources.first().toMap().value(QStringLiteral("path")).toString();
      QFile source(sourcePath);
      if (!sourcePath.isEmpty() && source.open(QIODevice::ReadOnly)) {
        while (!source.atEnd()) {
          const QByteArray chunk = source.read(1024 * 1024);
          if (chunk.isEmpty() && source.error() != QFileDevice::NoError) {
            output.cancelWriting();
            result.error =
                QStringLiteral("Could not read the full-resolution run CSV: %1")
                    .arg(source.errorString());
            return result;
          }
          if (output.write(chunk) != chunk.size()) {
            output.cancelWriting();
            result.error =
                QStringLiteral("Could not write the full-resolution run CSV: %1")
                    .arg(output.errorString());
            return result;
          }
        }
        if (!output.commit()) {
          result.error = QStringLiteral("Could not finish results CSV: %1")
                             .arg(output.errorString());
          return result;
        }
        result.path = path;
        result.fullResolution = true;
        return result;
      }
    }
  }

  QTextStream stream(&output);
  if (!GuiCsvExport::writeRunResultsCsv(stream, mode, results,
                                        &result.error))
    return result;
  stream.flush();
  if (stream.status() != QTextStream::Ok || !output.commit()) {
    result.error = QStringLiteral("Could not finish results CSV: %1")
                       .arg(output.errorString());
    return result;
  }
  result.path = path;
  return result;
}

} // namespace GuiResultCsvExport
