// SPDX-License-Identifier: MPL-2.0

#include "GuiController.h"

#include "GuiPaths.h"
#include "GuiPlotRunSnapshots.h"
#include "GuiProjectStore.h"
#include "NetworkLibraryStore.h"

#include <QDir>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QtConcurrent/QtConcurrentRun>

#include <exception>

namespace {
struct GuiProjectSaveResult {
  GuiProjectStore::Error error;
  QString path;
  QString templateId;
  QVariantMap configuration;
  QByteArray fingerprint;
  bool includeRunResults = true;
  bool success = false;
};

struct GuiProjectLoadResult {
  GuiProjectStore::LoadedProject project;
  GuiProjectStore::Error error;
  QString path;
  QByteArray startingFingerprint;
  QString startingProjectPath;
  bool success = false;
};
} // namespace

bool GuiController::saveCase(const QUrl &fileUrl) {
  return saveCaseImpl(fileUrl, true);
}

bool GuiController::saveCaseImpl(const QUrl &fileUrl, bool includeRunResults) {
  const QString path = fileUrl.toLocalFile();
  if (path.isEmpty()) {
    appendLog(QStringLiteral("Save cancelled: choose a local case file."));
    return false;
  }
  GuiProjectStore::Error error;
  if (!GuiProjectStore::save(path, m_model.templateId, m_model.mode,
                             m_model.configuration, m_plotWorkspace.value,
                             m_uiPreferences.symbolStyle, &error,
                             includeRunResults)) {
    reportError(error.title, error.message, error.guidance);
    return false;
  }
  if (m_documentSession.writingRecoverySnapshot) {
    if (!m_documentSession.recoveryAvailable) {
      m_documentSession.recoveryAvailable = true;
      emit recoveryChanged();
    }
    appendLog(QStringLiteral("Autosaved an unsaved recovery copy."));
  } else {
    setProjectSaved(path);
    m_documentSession.includeRunResults = includeRunResults;
    NetworkLibraryStore::rememberProject(path, m_model.templateId,
                                         m_model.configuration);
    discardRecoverySnapshot();
    appendLog(QStringLiteral("Saved case to %1").arg(path));
  }
  return true;
}

bool GuiController::saveCurrentProject() {
  if (m_documentSession.path.isEmpty())
    return false;
  return saveCaseImpl(QUrl::fromLocalFile(m_documentSession.path),
                      m_documentSession.includeRunResults);
}

bool GuiController::saveCaseAsync(const QUrl &fileUrl) {
  return saveCaseAsyncImpl(fileUrl, true);
}

bool GuiController::saveModelCopyAsync(const QUrl &fileUrl) {
  return saveCaseAsyncImpl(fileUrl, false);
}

bool GuiController::saveCaseAsyncImpl(const QUrl &fileUrl,
                                      bool includeRunResults) {
  const QString path = fileUrl.toLocalFile();
  if (path.isEmpty()) {
    appendLog(QStringLiteral("Save cancelled: choose a local case file."));
    return false;
  }
  if (m_documentSession.saving || m_documentSession.loading) {
    appendLog(QStringLiteral("A project operation is already in progress."));
    return false;
  }

  GuiProjectSaveResult snapshot;
  snapshot.path = path;
  snapshot.templateId = m_model.templateId;
  snapshot.configuration = m_model.configuration;
  snapshot.fingerprint = projectFingerprint();
  snapshot.includeRunResults = includeRunResults;
  const QString mode = m_model.mode;
  const QVariantMap workspace = m_plotWorkspace.value;
  const QString symbolStyle = m_uiPreferences.symbolStyle;

  m_documentSession.saving = true;
  emit projectSavingChanged();
  m_feedback.status = QStringLiteral("Saving project…");
  emit statusChanged();
  appendLog(QStringLiteral("Saving project to %1").arg(path));

  auto *watcher = new QFutureWatcher<GuiProjectSaveResult>(this);
  connect(watcher, &QFutureWatcher<GuiProjectSaveResult>::finished, this,
          [this, watcher]() {
            m_documentSession.saving = false;
            emit projectSavingChanged();
            bool success = false;
            try {
              const GuiProjectSaveResult result = watcher->result();
              if (!result.success) {
                reportError(result.error.title, result.error.message,
                            result.error.guidance);
              } else {
                setProjectSaved(result.path, result.fingerprint);
                m_documentSession.includeRunResults = result.includeRunResults;
                NetworkLibraryStore::rememberProject(
                    result.path, result.templateId, result.configuration);
                discardRecoverySnapshot();
                appendLog(QStringLiteral("Saved case to %1").arg(result.path));
                m_feedback.status = QStringLiteral("Project saved");
                emit statusChanged();
                success = true;
              }
            } catch (const std::exception &error) {
              reportError(QStringLiteral("Could not save model"),
                          QString::fromUtf8(error.what()),
                          QStringLiteral("Choose a writable local folder and "
                                         "try saving again."));
            }
            emit projectSaveFinished(success);
            watcher->deleteLater();
          });
  watcher->setFuture(QtConcurrent::run([snapshot, mode, workspace,
                                        symbolStyle]() mutable {
    snapshot.success = GuiProjectStore::save(
        snapshot.path, snapshot.templateId, mode, snapshot.configuration,
        workspace, symbolStyle, &snapshot.error, snapshot.includeRunResults);
    return snapshot;
  }));
  return true;
}

bool GuiController::saveCurrentProjectAsync() {
  if (m_documentSession.path.isEmpty())
    return false;
  return saveCaseAsyncImpl(QUrl::fromLocalFile(m_documentSession.path),
                           m_documentSession.includeRunResults);
}

bool GuiController::autosaveRecoverySnapshot() {
  // Never replace a previous session's draft until the user has chosen to
  // restore or discard it from the startup dialog.
  if ((m_documentSession.recoveryAvailable &&
       !m_documentSession.recoveryDecisionMade) ||
      !m_documentSession.modified)
    return false;
  if (m_simulationRun.running || m_longOperations.topologyPreviewing ||
      m_topologyLayout.layouting || m_documentSession.saving ||
      m_documentSession.loading)
    return false;
  if (!QDir().mkpath(
          QFileInfo(m_documentSession.recoverySnapshotPath).absolutePath())) {
    appendActivityLog(QStringLiteral("Could not create the recovery folder."),
                      QStringLiteral("error"));
    return false;
  }
  m_documentSession.writingRecoverySnapshot = true;
  const bool saved = saveCaseImpl(
      QUrl::fromLocalFile(m_documentSession.recoverySnapshotPath), false);
  m_documentSession.writingRecoverySnapshot = false;
  if (saved)
    m_documentSession.recoveryDecisionMade = true;
  return saved;
}

bool GuiController::restoreRecoverySnapshot() {
  if (!m_documentSession.recoveryAvailable ||
      !QFileInfo::exists(m_documentSession.recoverySnapshotPath)) {
    reportError(QStringLiteral("No recovery copy found"),
                QStringLiteral("The autosaved draft is no longer available."),
                QStringLiteral("Continue with the current project."));
    return false;
  }
  m_documentSession.restoringRecoverySnapshot = true;
  const bool loaded =
      loadCase(QUrl::fromLocalFile(m_documentSession.recoverySnapshotPath));
  m_documentSession.restoringRecoverySnapshot = false;
  if (!loaded)
    return false;
  if (!m_documentSession.path.isEmpty()) {
    m_documentSession.path.clear();
    emit projectPathChanged();
  }
  m_documentSession.savedFingerprint.clear();
  m_documentSession.recoveryDecisionMade = true;
  if (!m_documentSession.modified) {
    m_documentSession.modified = true;
    emit modifiedChanged();
  }
  appendLog(QStringLiteral("Restored the autosaved draft as an unsaved "
                           "project."));
  return true;
}

void GuiController::discardRecoverySnapshot() {
  if (!m_documentSession.recoverySnapshotPath.isEmpty() &&
      QFileInfo::exists(m_documentSession.recoverySnapshotPath) &&
      !QFile::remove(m_documentSession.recoverySnapshotPath)) {
    appendActivityLog(QStringLiteral("Could not remove the recovery copy."),
                      QStringLiteral("error"));
    return;
  }
  if (m_documentSession.recoveryAvailable) {
    m_documentSession.recoveryAvailable = false;
    emit recoveryChanged();
  }
  m_documentSession.recoveryDecisionMade = true;
}

bool GuiController::loadCase(const QUrl &fileUrl) {
  if (m_simulationRun.running || m_longOperations.topologyPreviewing ||
      m_topologyLayout.layouting) {
    reportError(QStringLiteral("Could not open model"),
                QStringLiteral("A simulation, preview, or layout is active."),
                QStringLiteral("Wait for the current activity to finish, then "
                               "open the project again."));
    return false;
  }
  const QString path = fileUrl.toLocalFile();
  if (path.isEmpty()) {
    appendLog(QStringLiteral("Open cancelled: choose a local case file."));
    return false;
  }
  QStringList availableTemplateIds;
  for (const QVariant &value : m_sourceCatalog.adapter.templates())
    availableTemplateIds.push_back(
        value.toMap().value(QStringLiteral("id")).toString());
  GuiProjectStore::LoadedProject project;
  GuiProjectStore::Error error;
  if (!GuiProjectStore::load(
          path, availableTemplateIds, GuiPaths::appDataDirectory(),
          [this](const QString &runId, const QVariantMap &snapshot) {
            return archivePlotRunSnapshot(runId, snapshot);
          },
          &project, &error)) {
    reportError(error.title, error.message, error.guidance);
    return false;
  }
  return applyLoadedProject(path, project);
}

bool GuiController::applyLoadedProject(
    const QString &path, const GuiProjectStore::LoadedProject &project) {
  if (m_simulationRun.running || m_longOperations.topologyPreviewing ||
      m_topologyLayout.layouting) {
    reportError(QStringLiteral("Could not finish opening project"),
                QStringLiteral("A simulation, preview, or layout became "
                               "active while the project was loading."),
                QStringLiteral("Wait for the current activity to finish, then "
                               "open the project again."));
    return false;
  }
  if (project.upgradedFrom > 0) {
    appendLog(QStringLiteral("Upgraded version %1 project data in memory.")
                  .arg(project.upgradedFrom));
  }
  const QString &templateId = project.templateId;
  const QString &mode = project.mode;
  const QVariantMap &workspaceToLoad = project.workspace;
  const QString &savedSymbolStyle = project.symbolStyle;
  const bool previewWillComplete =
      m_longOperations.topologyPreviewing || m_model.templateId != templateId;
  setTemplateId(templateId);
  setMode(mode);
  m_model.configuration = project.configuration.toVariantMap();
  rememberAuthoredLayout();
  m_topologyLayout.freshCimImportNeedsFirstLayout = false;
  m_plotWorkspace.replace(workspaceToLoad);
  if (savedSymbolStyle == QStringLiteral("Rectangle") ||
      savedSymbolStyle == QStringLiteral("IEC") ||
      savedSymbolStyle == QStringLiteral("IEEE"))
    setSymbolStyle(savedSymbolStyle);
  emit workspaceStateChanged();
  if (templateId.startsWith(QStringLiteral("cpp-")) &&
      templateId != QStringLiteral("cpp-readonly") &&
      !m_topologyLayout.genericLayouts.contains(templateId) &&
      previewWillComplete) {
    m_topologyLayout.topologyToRestoreTemplateId = templateId;
    m_topologyLayout.topologyToRestore =
        m_model.configuration.value(QStringLiteral("genericTopology")).toMap();
  }
  emit configurationChanged();
  setProjectSaved(path);
  m_documentSession.includeRunResults = project.hasRunResults;
  NetworkLibraryStore::rememberProject(path, templateId, m_model.configuration);
  if (!m_documentSession.restoringRecoverySnapshot)
    discardRecoverySnapshot();
  m_editHistory.stack.clear();
  m_editHistory.lastSnapshot = editorSnapshot();
  appendLog(QStringLiteral("Loaded case from %1").arg(path));
  return true;
}

bool GuiController::loadCaseAsync(const QUrl &fileUrl) {
  if (m_simulationRun.running || m_longOperations.topologyPreviewing ||
      m_topologyLayout.layouting) {
    reportError(QStringLiteral("Could not open model"),
                QStringLiteral("A simulation, preview, or layout is active."),
                QStringLiteral("Wait for the current activity to finish, then "
                               "open the project again."));
    return false;
  }
  const QString path = fileUrl.toLocalFile();
  if (path.isEmpty()) {
    appendLog(QStringLiteral("Open cancelled: choose a local case file."));
    return false;
  }
  if (m_documentSession.loading || m_documentSession.saving) {
    appendLog(QStringLiteral("A project operation is already in progress."));
    return false;
  }

  QStringList availableTemplateIds;
  for (const QVariant &value : m_sourceCatalog.adapter.templates())
    availableTemplateIds.push_back(
        value.toMap().value(QStringLiteral("id")).toString());
  const QString dataDirectory = GuiPaths::appDataDirectory();
  GuiProjectLoadResult snapshot;
  snapshot.path = path;
  snapshot.startingFingerprint = projectFingerprint();
  snapshot.startingProjectPath = m_documentSession.path;

  m_documentSession.loading = true;
  emit projectLoadingChanged();
  m_feedback.status = QStringLiteral("Opening project…");
  emit statusChanged();
  appendLog(QStringLiteral("Opening project from %1").arg(path));

  auto *watcher = new QFutureWatcher<GuiProjectLoadResult>(this);
  connect(watcher, &QFutureWatcher<GuiProjectLoadResult>::finished, this,
          [this, watcher]() {
            m_documentSession.loading = false;
            emit projectLoadingChanged();
            bool success = false;
            try {
              const GuiProjectLoadResult result = watcher->result();
              if (!result.success) {
                reportError(result.error.title, result.error.message,
                            result.error.guidance);
              } else if (projectFingerprint() != result.startingFingerprint ||
                         m_documentSession.path != result.startingProjectPath) {
                reportError(
                    QStringLiteral("Could not finish opening project"),
                    QStringLiteral(
                        "The current project changed while the selected file "
                        "was being prepared."),
                    QStringLiteral(
                        "Retry opening the project after the current action "
                        "has finished."));
              } else {
                success = applyLoadedProject(result.path, result.project);
                if (success) {
                  m_feedback.status = QStringLiteral("Project opened");
                  emit statusChanged();
                }
              }
            } catch (const std::exception &error) {
              reportError(QStringLiteral("Could not open model"),
                          QString::fromUtf8(error.what()),
                          QStringLiteral("Choose a readable DPsim project and "
                                         "try opening it again."));
            }
            emit projectLoadFinished(success);
            watcher->deleteLater();
          });
  watcher->setFuture(QtConcurrent::run([snapshot, availableTemplateIds,
                                        dataDirectory]() mutable {
    const auto archiveSnapshot = [&dataDirectory](const QString &runId,
                                                  const QVariantMap &result) {
      return GuiPlotRunSnapshots::archive(dataDirectory, runId, result,
                                          nullptr);
    };
    snapshot.success = GuiProjectStore::load(
        snapshot.path, availableTemplateIds, dataDirectory, archiveSnapshot,
        &snapshot.project, &snapshot.error);
    return snapshot;
  }));
  return true;
}
