#include "GuiPlotRunSnapshots.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QRegularExpression>
#include <QSaveFile>
#include <QVariantList>

namespace GuiPlotRunSnapshots {

QString archive(const QString &dataDirectory, const QString &runId,
                const QVariantMap &result, QString *error) {
  if (runId.trimmed().isEmpty() || result.isEmpty())
    return {};
  const QString archiveDirectory =
      QDir(dataDirectory).filePath(QStringLiteral("plot-results"));
  if (!QDir().mkpath(archiveDirectory)) {
    if (error)
      *error =
          QStringLiteral("Could not create the plot result archive folder.");
    return {};
  }
  QString safeRunId = runId;
  safeRunId.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_-]")),
                    QStringLiteral("-"));
  const QString path =
      QDir(archiveDirectory).filePath(safeRunId + QStringLiteral(".json"));
  const QByteArray bytes = QJsonDocument(QJsonObject::fromVariantMap(result))
                               .toJson(QJsonDocument::Compact);
  QSaveFile output(path);
  if (!output.open(QIODevice::WriteOnly) ||
      output.write(bytes) != bytes.size() || !output.commit()) {
    if (error)
      *error = QStringLiteral("Could not archive plot data for run %1: %2")
                   .arg(runId, output.errorString());
    return {};
  }
  return path;
}

ReadResult read(const QString &filePath) {
  ReadResult result;
  QFile input(filePath);
  if (!input.open(QIODevice::ReadOnly)) {
    result.error =
        QStringLiteral("Saved plot data is unavailable at %1.").arg(filePath);
    return result;
  }
  QJsonParseError parseError{};
  const QJsonDocument document =
      QJsonDocument::fromJson(input.readAll(), &parseError);
  if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
    result.error = QStringLiteral("Saved plot data at %1 is invalid: %2")
                       .arg(filePath, parseError.errorString());
    return result;
  }

  result.snapshot = document.object().toVariantMap();
  for (const QVariant &sourceValue :
       result.snapshot.value(QStringLiteral("rawDataSources")).toList()) {
    const QVariantMap source = sourceValue.toMap();
    if (source.value(QStringLiteral("unavailableAtSave")).toBool()) {
      result.warning =
          QStringLiteral("Full-resolution CSV data was unavailable when this "
                         "project was saved; archived plot samples are still "
                         "available.");
      break;
    }
    const QString sourcePath = source.value(QStringLiteral("path")).toString();
    if (!sourcePath.isEmpty() && !QFileInfo::exists(sourcePath)) {
      result.warning =
          QStringLiteral("Full-resolution CSV data is unavailable at %1; "
                         "the archived plot samples are still available.")
              .arg(sourcePath);
      break;
    }
  }
  return result;
}

} // namespace GuiPlotRunSnapshots
