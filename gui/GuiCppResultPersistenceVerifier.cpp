// SPDX-License-Identifier: MPL-2.0

#include "GuiCppResultPersistenceVerifier.h"

#include "GuiPlotRunSnapshots.h"
#include "GuiProjectStore.h"

#include <QDir>
#include <QFileInfo>
#include <QStringList>
#include <QTemporaryDir>
#include <QUuid>

namespace GuiCppResultPersistenceVerifier {

Result verify(const QString &templateId, const QVariantList &templates,
              const QVariantMap &configuration, const QVariantMap &results) {
  Result verification;
  const QVariantList sourceFiles =
      results.value(QStringLiteral("rawDataSources")).toList();
  if (sourceFiles.isEmpty()) {
    verification.error =
        QStringLiteral("The C++ run did not retain any full-resolution CSV "
                       "source files.");
    return verification;
  }
  for (const QVariant &sourceValue : sourceFiles) {
    const QString path =
        sourceValue.toMap().value(QStringLiteral("path")).toString();
    if (path.isEmpty() || !QFileInfo::exists(path)) {
      verification.error = QStringLiteral(
          "The C++ run's full-resolution CSV source is missing.");
      return verification;
    }
  }

  QTemporaryDir temporaryDirectory;
  if (!temporaryDirectory.isValid()) {
    verification.error =
        QStringLiteral("Could not create the C++ result persistence fixture.");
    return verification;
  }
  const QString runId = QUuid::createUuid().toString(QUuid::WithoutBraces);
  QVariantMap runResults = results;
  runResults.insert(QStringLiteral("runId"), runId);
  runResults.insert(QStringLiteral("runSequence"), 1);
  QString archiveError;
  const QString originalReference = GuiPlotRunSnapshots::archive(
      temporaryDirectory.path(), runId, runResults, &archiveError);
  if (originalReference.isEmpty()) {
    verification.error =
        archiveError.isEmpty()
            ? QStringLiteral("Could not archive C++ run plots.")
            : archiveError;
    return verification;
  }

  const QVariantMap runRecord{
      {QStringLiteral("runId"), runId},
      {QStringLiteral("sequence"), 1},
      {QStringLiteral("mode"), QStringLiteral("PF")},
      {QStringLiteral("templateId"), templateId},
      {QStringLiteral("resultReference"), originalReference},
      {QStringLiteral("available"), true}};
  QVariantMap workspace{{QStringLiteral("plotRuns"), QVariantList{runRecord}}};
  const QString projectPath = QDir(temporaryDirectory.path())
                                  .filePath(QStringLiteral("cpp-results.sim"));
  GuiProjectStore::Error projectError;
  if (!GuiProjectStore::save(projectPath, templateId, QStringLiteral("PF"),
                             configuration, workspace, QStringLiteral("IEC"),
                             &projectError)) {
    verification.error =
        QStringLiteral("Could not save C++ results in the project: %1")
            .arg(projectError.message);
    return verification;
  }

  QStringList availableTemplateIds;
  for (const QVariant &templateValue : templates)
    availableTemplateIds.push_back(
        templateValue.toMap().value(QStringLiteral("id")).toString());
  const QString restoredDataDirectory =
      QDir(temporaryDirectory.path()).filePath(QStringLiteral("restored-data"));
  GuiProjectStore::LoadedProject loadedProject;
  GuiProjectStore::Error loadError;
  const auto archiveRestoredSnapshot =
      [&restoredDataDirectory](const QString &restoredRunId,
                               const QVariantMap &snapshot) {
        QString error;
        return GuiPlotRunSnapshots::archive(restoredDataDirectory,
                                            restoredRunId, snapshot, &error);
      };
  if (!GuiProjectStore::load(projectPath, availableTemplateIds,
                             restoredDataDirectory, archiveRestoredSnapshot,
                             &loadedProject, &loadError)) {
    verification.error =
        QStringLiteral("Could not reload C++ project results: %1")
            .arg(loadError.message);
    return verification;
  }
  const QVariantList restoredRuns =
      loadedProject.workspace.value(QStringLiteral("plotRuns")).toList();
  if (loadedProject.templateId != templateId || restoredRuns.size() != 1) {
    verification.error =
        QStringLiteral("The reloaded C++ project lost its plot run.");
    return verification;
  }
  const QVariantMap restoredRun = restoredRuns.first().toMap();
  if (restoredRun.value(QStringLiteral("runId")).toString() != runId) {
    verification.error =
        QStringLiteral("The reloaded C++ project changed the plot run ID.");
    return verification;
  }
  const GuiPlotRunSnapshots::ReadResult restoredSnapshot =
      GuiPlotRunSnapshots::read(
          restoredRun.value(QStringLiteral("resultReference")).toString());
  if (!restoredSnapshot.error.isEmpty()) {
    verification.error = restoredSnapshot.error;
    return verification;
  }
  const QVariantList originalSeries =
      runResults.value(QStringLiteral("plotSeries")).toList();
  const QVariantList restoredSeries =
      restoredSnapshot.snapshot.value(QStringLiteral("plotSeries")).toList();
  if (restoredSnapshot.snapshot.value(QStringLiteral("runId")).toString() !=
          runId ||
      restoredSeries.size() != originalSeries.size()) {
    verification.error =
        QStringLiteral("The reloaded C++ project changed its plotted signals.");
    return verification;
  }
  for (qsizetype i = 0; i < originalSeries.size(); ++i) {
    const QVariantMap original = originalSeries.at(i).toMap();
    const QVariantMap restored = restoredSeries.at(i).toMap();
    if (original.value(QStringLiteral("name")) !=
            restored.value(QStringLiteral("name")) ||
        original.value(QStringLiteral("unit")) !=
            restored.value(QStringLiteral("unit")) ||
        original.value(QStringLiteral("times")).toList() !=
            restored.value(QStringLiteral("times")).toList() ||
        original.value(QStringLiteral("values")).toList() !=
            restored.value(QStringLiteral("values")).toList()) {
      verification.error =
          QStringLiteral("The reloaded C++ plot signal %1 changed.").arg(i + 1);
      return verification;
    }
  }

  const QVariantList restoredSources =
      restoredSnapshot.snapshot.value(QStringLiteral("rawDataSources"))
          .toList();
  if (restoredSources.size() != sourceFiles.size()) {
    verification.error = QStringLiteral(
        "The reloaded C++ project lost full-resolution result sources.");
    return verification;
  }
  for (const QVariant &sourceValue : restoredSources) {
    const QString path =
        sourceValue.toMap().value(QStringLiteral("path")).toString();
    if (path.isEmpty() || !QFileInfo::exists(path)) {
      verification.error = QStringLiteral(
          "A C++ full-resolution CSV file was not restored from the project.");
      return verification;
    }
    ++verification.retainedRawFiles;
  }
  return verification;
}

} // namespace GuiCppResultPersistenceVerifier
