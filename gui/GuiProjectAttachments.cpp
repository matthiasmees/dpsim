#include "GuiProjectAttachments.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QMap>
#include <QRegularExpression>
#include <QSaveFile>
#include <QVariantList>

#include <functional>

namespace GuiProjectAttachments {
namespace {

constexpr quint32 MaximumEmbeddedArtifactBytes = 128u * 1024u * 1024u;
constexpr quint64 MaximumEmbeddedProjectBytes = 256ull * 1024ull * 1024ull;

QByteArray readEmbeddedArtifact(QFile &file) {
  // Read one byte past the accepted size so a file that grows after size()
  // cannot make attachment packaging allocate without bound.
  return file.read(static_cast<qint64>(MaximumEmbeddedArtifactBytes) + 1);
}

QString compressedBase64(const QByteArray &bytes) {
  return QString::fromLatin1(qCompress(bytes, 6).toBase64());
}

bool decompressBase64(const QString &encoded, QByteArray *bytes,
                      QString *error) {
  const QByteArray base64 = encoded.toLatin1();
  const QByteArray compressed = QByteArray::fromBase64(base64);
  if (compressed.size() < 4 || compressed.toBase64() != base64) {
    *error =
        QStringLiteral("An embedded result attachment is not valid base64.");
    return false;
  }
  const auto byte = [&compressed](qsizetype index) {
    return static_cast<quint32>(
        static_cast<unsigned char>(compressed.at(index)));
  };
  const quint32 expectedSize =
      (byte(0) << 24) | (byte(1) << 16) | (byte(2) << 8) | byte(3);
  if (expectedSize > MaximumEmbeddedArtifactBytes) {
    *error = QStringLiteral("An embedded result attachment exceeds the "
                            "128 MiB project limit.");
    return false;
  }
  *bytes = qUncompress(compressed);
  if (bytes->size() != static_cast<qsizetype>(expectedSize)) {
    *error = QStringLiteral("An embedded result attachment is truncated or "
                            "corrupt.");
    return false;
  }
  return true;
}

void setError(QString *error, QString *guidance, const QString &message,
              const QString &nextStep) {
  if (error)
    *error = message;
  if (guidance)
    *guidance = nextStep;
}

} // namespace

bool prepareWorkspaceForSave(QVariantMap *workspace, QString *error,
                             QString *guidance) {
  if (!workspace) {
    setError(error, guidance,
             QStringLiteral("No project workspace was provided."),
             QStringLiteral("Retry saving the project."));
    return false;
  }

  QVariantList plotRuns = workspace->value(QStringLiteral("plotRuns")).toList();
  quint64 embeddedBytes = 0;
  const auto includeAttachment = [&embeddedBytes, error,
                                  guidance](qint64 size) {
    if (size < 0 || size > MaximumEmbeddedArtifactBytes) {
      setError(error, guidance,
               QStringLiteral(
                   "A result attachment exceeds the 128 MiB per-file limit."),
               QStringLiteral("Reduce the retained run history or export the "
                              "results separately before saving."));
      return false;
    }
    embeddedBytes += static_cast<quint64>(size);
    if (embeddedBytes > MaximumEmbeddedProjectBytes) {
      setError(
          error, guidance,
          QStringLiteral(
              "Result attachments exceed the 256 MiB `.sim` project limit."),
          QStringLiteral("Reduce the retained run history or export the "
                         "results separately before saving."));
      return false;
    }
    return true;
  };

  for (QVariant &plotRunValue : plotRuns) {
    QVariantMap plotRun = plotRunValue.toMap();
    const QString runId = plotRun.value(QStringLiteral("runId")).toString();
    const QString reference =
        plotRun.value(QStringLiteral("resultReference")).toString();
    if (runId.isEmpty() || reference.isEmpty())
      continue;
    if (!QFileInfo::exists(reference)) {
      plotRun.remove(QStringLiteral("resultReference"));
      plotRunValue = plotRun;
      continue;
    }

    QFile snapshotFile(reference);
    if (!snapshotFile.open(QIODevice::ReadOnly)) {
      setError(error, guidance, snapshotFile.errorString(),
               QStringLiteral("Check that the archived result file is "
                              "readable, then save the project again."));
      return false;
    }
    QString attachmentError;
    const qint64 originalSnapshotSize = snapshotFile.size();
    if (!includeAttachment(originalSnapshotSize))
      return false;
    const QByteArray snapshotBytes = readEmbeddedArtifact(snapshotFile);
    if (snapshotBytes.size() != originalSnapshotSize) {
      setError(
          error, guidance,
          QStringLiteral(
              "The archived plot snapshot changed while it was being read."),
          QStringLiteral("Run the case again to create a stable plot snapshot "
                         "before saving."));
      return false;
    }
    QJsonParseError snapshotParseError{};
    const QJsonDocument snapshotDocument =
        QJsonDocument::fromJson(snapshotBytes, &snapshotParseError);
    if (snapshotParseError.error != QJsonParseError::NoError ||
        !snapshotDocument.isObject() ||
        snapshotDocument.object().value(QStringLiteral("runId")).toString() !=
            runId) {
      setError(error, guidance,
               QStringLiteral("The saved plot snapshot does not match run %1.")
                   .arg(runId),
               QStringLiteral("Run the case again to create a valid plot "
                              "snapshot before saving."));
      return false;
    }

    QVariantMap snapshot = snapshotDocument.object().toVariantMap();
    QVariantList rawSources =
        snapshot.value(QStringLiteral("rawDataSources")).toList();
    QVariantList embeddedRawFiles;
    for (qsizetype sourceIndex = 0; sourceIndex < rawSources.size();
         ++sourceIndex) {
      QVariantMap source = rawSources[sourceIndex].toMap();
      const QString sourcePath =
          source.value(QStringLiteral("path")).toString();
      if (sourcePath.isEmpty())
        continue;
      if (!QFileInfo::exists(sourcePath)) {
        source.remove(QStringLiteral("path"));
        source.insert(QStringLiteral("unavailableAtSave"), true);
        rawSources[sourceIndex] = source;
        continue;
      }
      QFile rawFile(sourcePath);
      if (!rawFile.open(QIODevice::ReadOnly)) {
        setError(error, guidance, rawFile.errorString(),
                 QStringLiteral("Check that the full-resolution result file is "
                                "readable, then save again."));
        return false;
      }
      const qint64 rawFileSize = rawFile.size();
      if (!includeAttachment(rawFileSize))
        return false;
      const QByteArray rawBytes = readEmbeddedArtifact(rawFile);
      if (rawBytes.size() != rawFileSize) {
        setError(error, guidance,
                 QStringLiteral("A full-resolution result file changed while "
                                "it was being read."),
                 QStringLiteral("Wait for the simulation output to stop "
                                "changing, then save again."));
        return false;
      }
      embeddedRawFiles.push_back(QVariantMap{
          {QStringLiteral("sourceIndex"), sourceIndex},
          {QStringLiteral("fileName"), QFileInfo(sourcePath).fileName()},
          {QStringLiteral("contentsZ"), compressedBase64(rawBytes)}});
      source.remove(QStringLiteral("path"));
      source.insert(QStringLiteral("embeddedRawIndex"), sourceIndex);
      rawSources[sourceIndex] = source;
    }
    snapshot.insert(QStringLiteral("rawDataSources"), rawSources);
    const QByteArray portableSnapshotBytes =
        QJsonDocument(QJsonObject::fromVariantMap(snapshot))
            .toJson(QJsonDocument::Compact);
    embeddedBytes -= static_cast<quint64>(originalSnapshotSize);
    if (!includeAttachment(portableSnapshotBytes.size()))
      return false;
    plotRun.insert(QStringLiteral("embeddedSnapshotZ"),
                   compressedBase64(portableSnapshotBytes));
    plotRun.insert(QStringLiteral("embeddedRawFiles"), embeddedRawFiles);
    plotRun.remove(QStringLiteral("resultReference"));
    plotRunValue = plotRun;
  }
  workspace->insert(QStringLiteral("plotRuns"), plotRuns);
  return true;
}

bool restoreWorkspace(QVariantMap *workspace, const QString &dataDirectory,
                      const ArchiveSnapshot &archiveSnapshot, QString *error) {
  if (!workspace)
    return false;
  QString localError;
  if (!error)
    error = &localError;
  QVariantMap workspaceToLoad = *workspace;
  QVariantList plotRunsToLoad =
      workspaceToLoad.value(QStringLiteral("plotRuns")).toList();
  QStringList extractedRawFiles;
  QStringList materializedSnapshots;
  quint64 restoredBytes = 0;
  QString embeddedResultsError;
  for (QVariant &plotRunValue : plotRunsToLoad) {
    QVariantMap plotRun = plotRunValue.toMap();
    const QString encodedSnapshot =
        plotRun.value(QStringLiteral("embeddedSnapshotZ")).toString();
    if (encodedSnapshot.isEmpty())
      continue;
    const QString runId = plotRun.value(QStringLiteral("runId")).toString();
    QByteArray snapshotBytes;
    if (runId.isEmpty() || !decompressBase64(encodedSnapshot, &snapshotBytes,
                                             &embeddedResultsError)) {
      if (embeddedResultsError.isEmpty())
        embeddedResultsError =
            QStringLiteral("An embedded result has no run identifier.");
      break;
    }
    restoredBytes += static_cast<quint64>(snapshotBytes.size());
    if (restoredBytes > MaximumEmbeddedProjectBytes) {
      embeddedResultsError = QStringLiteral(
          "Embedded result attachments exceed the 256 MiB `.sim` project "
          "limit.");
      break;
    }
    QJsonParseError snapshotParseError{};
    const QJsonDocument snapshotDocument =
        QJsonDocument::fromJson(snapshotBytes, &snapshotParseError);
    if (snapshotParseError.error != QJsonParseError::NoError ||
        !snapshotDocument.isObject() ||
        snapshotDocument.object().value(QStringLiteral("runId")).toString() !=
            runId) {
      embeddedResultsError =
          QStringLiteral(
              "Embedded plot data is invalid or does not match run %1.")
              .arg(runId);
      break;
    }
    QVariantMap snapshot = snapshotDocument.object().toVariantMap();
    QVariantList rawSources =
        snapshot.value(QStringLiteral("rawDataSources")).toList();
    QMap<qsizetype, QString> restoredRawPaths;
    const QVariantList embeddedRawFiles =
        plotRun.value(QStringLiteral("embeddedRawFiles")).toList();
    for (const QVariant &rawFileValue : embeddedRawFiles) {
      const QVariantMap rawFile = rawFileValue.toMap();
      bool sourceIndexOk = false;
      const qsizetype sourceIndex = rawFile.value(QStringLiteral("sourceIndex"))
                                        .toLongLong(&sourceIndexOk);
      QByteArray rawBytes;
      if (!sourceIndexOk || sourceIndex < 0 ||
          sourceIndex >= rawSources.size() ||
          restoredRawPaths.contains(sourceIndex) ||
          !decompressBase64(
              rawFile.value(QStringLiteral("contentsZ")).toString(), &rawBytes,
              &embeddedResultsError)) {
        if (embeddedResultsError.isEmpty())
          embeddedResultsError = QStringLiteral(
              "An embedded full-resolution result file has an invalid index.");
        break;
      }
      restoredBytes += static_cast<quint64>(rawBytes.size());
      if (restoredBytes > MaximumEmbeddedProjectBytes) {
        embeddedResultsError = QStringLiteral(
            "Embedded result attachments exceed the 256 MiB `.sim` project "
            "limit.");
        break;
      }
      const QString sourceRunId = [&runId]() {
        QString safe = runId;
        safe.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_-]")),
                     QStringLiteral("-"));
        return safe;
      }();
      QString suffix =
          QFileInfo(rawFile.value(QStringLiteral("fileName")).toString())
              .suffix()
              .toLower();
      static const QRegularExpression safeSuffix(
          QStringLiteral("^[a-z0-9]{1,8}$"));
      if (!safeSuffix.match(suffix).hasMatch())
        suffix = QStringLiteral("dat");
      const QString rawDirectory =
          QDir(dataDirectory).filePath(QStringLiteral("plot-results/raw"));
      if (!QDir().mkpath(rawDirectory)) {
        embeddedResultsError =
            QStringLiteral("Could not create the result-data folder.");
        break;
      }
      const QString rawPath = QDir(rawDirectory)
                                  .filePath(QStringLiteral("%1-%2.%3")
                                                .arg(sourceRunId)
                                                .arg(sourceIndex)
                                                .arg(suffix));
      QSaveFile rawOutput(rawPath);
      if (!rawOutput.open(QIODevice::WriteOnly) ||
          rawOutput.write(rawBytes) != rawBytes.size() || !rawOutput.commit()) {
        embeddedResultsError =
            QStringLiteral("Could not restore full-resolution result data: "
                           "%1")
                .arg(rawOutput.errorString());
        break;
      }
      extractedRawFiles.push_back(rawPath);
      restoredRawPaths.insert(sourceIndex, rawPath);
    }
    if (!embeddedResultsError.isEmpty())
      break;
    for (qsizetype sourceIndex = 0; sourceIndex < rawSources.size();
         ++sourceIndex) {
      QVariantMap source = rawSources[sourceIndex].toMap();
      if (restoredRawPaths.contains(sourceIndex)) {
        source.insert(QStringLiteral("path"),
                      restoredRawPaths.value(sourceIndex));
        source.remove(QStringLiteral("embeddedRawIndex"));
        rawSources[sourceIndex] = source;
      } else if (source.contains(QStringLiteral("embeddedRawIndex"))) {
        embeddedResultsError = QStringLiteral(
            "Embedded plot data refers to a missing full-resolution result "
            "file.");
        break;
      }
    }
    if (!embeddedResultsError.isEmpty())
      break;
    snapshot.insert(QStringLiteral("rawDataSources"), rawSources);
    const QString resultReference = archiveSnapshot(runId, snapshot);
    if (resultReference.isEmpty()) {
      embeddedResultsError =
          QStringLiteral("Could not materialize archived plot data for run "
                         "%1.")
              .arg(runId);
      break;
    }
    materializedSnapshots.push_back(resultReference);
    plotRun.insert(QStringLiteral("resultReference"), resultReference);
    plotRun.remove(QStringLiteral("embeddedSnapshotZ"));
    plotRun.remove(QStringLiteral("embeddedRawFiles"));
    plotRunValue = plotRun;
  }
  if (!embeddedResultsError.isEmpty()) {
    for (const QString &path : extractedRawFiles)
      QFile::remove(path);
    for (const QString &path : materializedSnapshots)
      QFile::remove(path);
    if (error)
      *error = embeddedResultsError;
    return false;
  }
  workspaceToLoad.insert(QStringLiteral("plotRuns"), plotRunsToLoad);
  *workspace = workspaceToLoad;
  return true;
}

} // namespace GuiProjectAttachments
