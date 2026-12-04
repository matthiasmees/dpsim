#include "GuiProjectAttachments.h"

#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QVariantList>

namespace GuiProjectAttachments {
namespace {

constexpr quint32 MaximumEmbeddedArtifactBytes = 128u * 1024u * 1024u;
constexpr quint64 MaximumEmbeddedProjectBytes = 256ull * 1024ull * 1024ull;

QString compressedBase64(const QByteArray &bytes) {
  return QString::fromLatin1(qCompress(bytes, 6).toBase64());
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
    setError(error, guidance, QStringLiteral("No project workspace was provided."),
             QStringLiteral("Retry saving the project."));
    return false;
  }

  QVariantList plotRuns = workspace->value(QStringLiteral("plotRuns")).toList();
  quint64 embeddedBytes = 0;
  const auto includeAttachment = [&embeddedBytes, error, guidance](qint64 size) {
    if (size < 0 || size > MaximumEmbeddedArtifactBytes) {
      setError(error, guidance,
               QStringLiteral("A result attachment exceeds the 128 MiB per-file limit."),
               QStringLiteral("Reduce the retained run history or export the results separately before saving."));
      return false;
    }
    embeddedBytes += static_cast<quint64>(size);
    if (embeddedBytes > MaximumEmbeddedProjectBytes) {
      setError(error, guidance,
               QStringLiteral("Result attachments exceed the 256 MiB `.sim` project limit."),
               QStringLiteral("Reduce the retained run history or export the results separately before saving."));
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
               QStringLiteral("Check that the archived result file is readable, then save the project again."));
      return false;
    }
    QString attachmentError;
    const qint64 originalSnapshotSize = snapshotFile.size();
    if (!includeAttachment(originalSnapshotSize))
      return false;
    const QByteArray snapshotBytes = snapshotFile.readAll();
    if (snapshotBytes.size() != originalSnapshotSize) {
      setError(error, guidance,
               QStringLiteral("The archived plot snapshot changed while it was being read."),
               QStringLiteral("Run the case again to create a stable plot snapshot before saving."));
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
               QStringLiteral("The saved plot snapshot does not match run %1.").arg(runId),
               QStringLiteral("Run the case again to create a valid plot snapshot before saving."));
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
                 QStringLiteral("Check that the full-resolution result file is readable, then save again."));
        return false;
      }
      const qint64 rawFileSize = rawFile.size();
      if (!includeAttachment(rawFileSize))
        return false;
      const QByteArray rawBytes = rawFile.readAll();
      if (rawBytes.size() != rawFileSize) {
        setError(error, guidance,
                 QStringLiteral("A full-resolution result file changed while it was being read."),
                 QStringLiteral("Wait for the simulation output to stop changing, then save again."));
        return false;
      }
      embeddedRawFiles.push_back(
          QVariantMap{{QStringLiteral("sourceIndex"), sourceIndex},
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

} // namespace GuiProjectAttachments
