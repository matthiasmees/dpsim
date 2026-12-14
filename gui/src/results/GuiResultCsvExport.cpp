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
#include <QStringList>
#include <QTextStream>
#include <QUuid>
#include <QVariantList>

#include <memory>

namespace GuiResultCsvExport {

SaveResult saveToDownloads(const QString &templateId, const QString &mode,
                           const QVariantMap &results,
                           const QString &destinationDirectory) {
  SaveResult result;
  QStringList destinationCandidates;
  if (!destinationDirectory.isEmpty()) {
    destinationCandidates.push_back(destinationDirectory);
  } else {
    for (const QString &candidate :
         {QStandardPaths::writableLocation(QStandardPaths::DownloadLocation),
          QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation),
          QDir::homePath()}) {
      if (!candidate.isEmpty() && !destinationCandidates.contains(candidate))
        destinationCandidates.push_back(candidate);
    }
  }

  QString caseName = templateId;
  caseName.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_-]")),
                   QStringLiteral("-"));
  QString runId = results.value(QStringLiteral("runId")).toString();
  runId.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_-]")),
                QStringLiteral("-"));
  if (runId.isEmpty())
    runId = QStringLiteral("unidentified");
  const QString fileName =
      QStringLiteral("dpsim-%1-%2-%3-%4.csv")
          .arg(caseName,
               QDateTime::currentDateTime().toString(
                   QStringLiteral("yyyyMMdd-HHmmss-zzz")),
               runId, QUuid::createUuid().toString(QUuid::WithoutBraces));

  QString path;
  QString lastOpenError;
  std::unique_ptr<QSaveFile> output;
  for (const QString &candidate : destinationCandidates) {
    if (!QDir().mkpath(candidate))
      continue;
    const QString candidatePath = QDir(candidate).filePath(fileName);
    auto candidateOutput = std::make_unique<QSaveFile>(candidatePath);
    if (!candidateOutput->open(QIODevice::WriteOnly | QIODevice::Text)) {
      lastOpenError = candidateOutput->errorString();
      continue;
    }
    path = candidatePath;
    output = std::move(candidateOutput);
    break;
  }
  if (!output) {
    result.error =
        lastOpenError.isEmpty()
            ? QStringLiteral("Could not create a writable CSV destination.")
            : QStringLiteral("Could not save results CSV: %1")
                  .arg(lastOpenError);
    return result;
  }

  // Display samples are decimated. Prefer the original solver CSV whenever it
  // is available so export retains the run's full resolution.
  if (mode != QStringLiteral("PF") && mode != QStringLiteral("SP")) {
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
            output->cancelWriting();
            result.error =
                QStringLiteral("Could not read the full-resolution run CSV: %1")
                    .arg(source.errorString());
            return result;
          }
          if (output->write(chunk) != chunk.size()) {
            output->cancelWriting();
            result.error =
                QStringLiteral(
                    "Could not write the full-resolution run CSV: %1")
                    .arg(output->errorString());
            return result;
          }
        }
        if (!output->commit()) {
          result.error = QStringLiteral("Could not finish results CSV: %1")
                             .arg(output->errorString());
          return result;
        }
        result.path = path;
        result.fullResolution = true;
        return result;
      }
    }
  }

  QTextStream stream(output.get());
  if (!GuiCsvExport::writeRunResultsCsv(stream, mode, results, &result.error))
    return result;
  stream.flush();
  if (stream.status() != QTextStream::Ok || !output->commit()) {
    result.error = QStringLiteral("Could not finish results CSV: %1")
                       .arg(output->errorString());
    return result;
  }
  result.path = path;
  return result;
}

} // namespace GuiResultCsvExport
