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
  const QString path = fileUrl.toLocalFile();
  if (path.isEmpty()) {
    appendLog(QStringLiteral("Save cancelled: choose a local case file."));
    return false;
  }
  GuiProjectStore::Error error;
  if (!GuiProjectStore::save(path, m_templateId, m_mode, m_configuration,
                             m_workspaceState, m_symbolStyle, &error)) {
    reportError(error.title, error.message, error.guidance);
    return false;
  }
  if (m_writingRecoverySnapshot) {
    if (!m_recoveryAvailable) {
      m_recoveryAvailable = true;
      emit recoveryChanged();
    }
    appendLog(QStringLiteral("Autosaved an unsaved recovery copy."));
  } else {
    setProjectSaved(path);
    NetworkLibraryStore::rememberProject(path, m_templateId, m_configuration);
    discardRecoverySnapshot();
    appendLog(QStringLiteral("Saved case to %1").arg(path));
  }
  return true;
}

bool GuiController::saveCurrentProject() {
  if (m_projectPath.isEmpty())
    return false;
  return saveCase(QUrl::fromLocalFile(m_projectPath));
}

bool GuiController::saveCaseAsync(const QUrl &fileUrl) {
  const QString path = fileUrl.toLocalFile();
  if (path.isEmpty()) {
    appendLog(QStringLiteral("Save cancelled: choose a local case file."));
    return false;
  }
  if (m_projectSaveInProgress || m_projectLoadInProgress) {
    appendLog(QStringLiteral("A project operation is already in progress."));
    return false;
  }

  GuiProjectSaveResult snapshot;
  snapshot.path = path;
  snapshot.templateId = m_templateId;
  snapshot.configuration = m_configuration;
  snapshot.fingerprint = projectFingerprint();
  const QString mode = m_mode;
  const QVariantMap workspace = m_workspaceState;
  const QString symbolStyle = m_symbolStyle;

  m_projectSaveInProgress = true;
  emit projectSavingChanged();
  m_status = QStringLiteral("Saving project…");
  emit statusChanged();
  appendLog(QStringLiteral("Saving project to %1").arg(path));

  auto *watcher = new QFutureWatcher<GuiProjectSaveResult>(this);
  connect(watcher, &QFutureWatcher<GuiProjectSaveResult>::finished, this,
          [this, watcher]() {
            m_projectSaveInProgress = false;
            emit projectSavingChanged();
            bool success = false;
            try {
              const GuiProjectSaveResult result = watcher->result();
              if (!result.success) {
                reportError(result.error.title, result.error.message,
                            result.error.guidance);
              } else {
                setProjectSaved(result.path, result.fingerprint);
                NetworkLibraryStore::rememberProject(
                    result.path, result.templateId, result.configuration);
                discardRecoverySnapshot();
                appendLog(QStringLiteral("Saved case to %1").arg(result.path));
                m_status = QStringLiteral("Project saved");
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
  watcher->setFuture(
      QtConcurrent::run([snapshot, mode, workspace, symbolStyle]() mutable {
        snapshot.success = GuiProjectStore::save(
            snapshot.path, snapshot.templateId, mode, snapshot.configuration,
            workspace, symbolStyle, &snapshot.error);
        return snapshot;
      }));
  return true;
}

bool GuiController::saveCurrentProjectAsync() {
  if (m_projectPath.isEmpty())
    return false;
  return saveCaseAsync(QUrl::fromLocalFile(m_projectPath));
}

bool GuiController::autosaveRecoverySnapshot() {
  // Never replace a previous session's draft until the user has chosen to
  // restore or discard it from the startup dialog.
  if ((m_recoveryAvailable && !m_recoveryDecisionMade) || !m_modified)
    return false;
  if (m_running || m_previewing || m_layouting || m_projectSaveInProgress ||
      m_projectLoadInProgress)
    return false;
  if (!QDir().mkpath(QFileInfo(m_recoverySnapshotPath).absolutePath())) {
    appendActivityLog(QStringLiteral("Could not create the recovery folder."),
                      QStringLiteral("error"));
    return false;
  }
  m_writingRecoverySnapshot = true;
  const bool saved = saveCase(QUrl::fromLocalFile(m_recoverySnapshotPath));
  m_writingRecoverySnapshot = false;
  if (saved)
    m_recoveryDecisionMade = true;
  return saved;
}

bool GuiController::restoreRecoverySnapshot() {
  if (!m_recoveryAvailable || !QFileInfo::exists(m_recoverySnapshotPath)) {
    reportError(QStringLiteral("No recovery copy found"),
                QStringLiteral("The autosaved draft is no longer available."),
                QStringLiteral("Continue with the current project."));
    return false;
  }
  m_restoringRecoverySnapshot = true;
  const bool loaded = loadCase(QUrl::fromLocalFile(m_recoverySnapshotPath));
  m_restoringRecoverySnapshot = false;
  if (!loaded)
    return false;
  if (!m_projectPath.isEmpty()) {
    m_projectPath.clear();
    emit projectPathChanged();
  }
  m_savedProjectFingerprint.clear();
  m_recoveryDecisionMade = true;
  if (!m_modified) {
    m_modified = true;
    emit modifiedChanged();
  }
  appendLog(QStringLiteral("Restored the autosaved draft as an unsaved "
                           "project."));
  return true;
}

void GuiController::discardRecoverySnapshot() {
  if (!m_recoverySnapshotPath.isEmpty() &&
      QFileInfo::exists(m_recoverySnapshotPath) &&
      !QFile::remove(m_recoverySnapshotPath)) {
    appendActivityLog(QStringLiteral("Could not remove the recovery copy."),
                      QStringLiteral("error"));
    return;
  }
  if (m_recoveryAvailable) {
    m_recoveryAvailable = false;
    emit recoveryChanged();
  }
  m_recoveryDecisionMade = true;
}

bool GuiController::loadCase(const QUrl &fileUrl) {
  if (m_running || m_previewing || m_layouting) {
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
  for (const QVariant &value : m_adapter.templates())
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
  if (m_running || m_previewing || m_layouting) {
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
  const bool previewWillComplete = m_previewing || m_templateId != templateId;
  setTemplateId(templateId);
  setMode(mode);
  m_configuration = project.configuration.toVariantMap();
  m_workspaceState = workspaceToLoad;
  if (savedSymbolStyle == QStringLiteral("Rectangle") ||
      savedSymbolStyle == QStringLiteral("IEC") ||
      savedSymbolStyle == QStringLiteral("IEEE"))
    setSymbolStyle(savedSymbolStyle);
  emit workspaceStateChanged();
  if (templateId.startsWith(QStringLiteral("cpp-")) &&
      !m_genericTopologyLayouts.contains(templateId) && previewWillComplete) {
    m_topologyToRestoreTemplateId = templateId;
    m_topologyToRestore =
        m_configuration.value(QStringLiteral("genericTopology")).toMap();
  }
  emit configurationChanged();
  setProjectSaved(path);
  NetworkLibraryStore::rememberProject(path, templateId, m_configuration);
  if (!m_restoringRecoverySnapshot)
    discardRecoverySnapshot();
  m_undoStack.clear();
  m_lastUndoSnapshot = editorSnapshot();
  appendLog(QStringLiteral("Loaded case from %1").arg(path));
  return true;
}

bool GuiController::loadCaseAsync(const QUrl &fileUrl) {
  if (m_running || m_previewing || m_layouting) {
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
  if (m_projectLoadInProgress || m_projectSaveInProgress) {
    appendLog(QStringLiteral("A project operation is already in progress."));
    return false;
  }

  QStringList availableTemplateIds;
  for (const QVariant &value : m_adapter.templates())
    availableTemplateIds.push_back(
        value.toMap().value(QStringLiteral("id")).toString());
  const QString dataDirectory = GuiPaths::appDataDirectory();
  GuiProjectLoadResult snapshot;
  snapshot.path = path;
  snapshot.startingFingerprint = projectFingerprint();
  snapshot.startingProjectPath = m_projectPath;

  m_projectLoadInProgress = true;
  emit projectLoadingChanged();
  m_status = QStringLiteral("Opening project…");
  emit statusChanged();
  appendLog(QStringLiteral("Opening project from %1").arg(path));

  auto *watcher = new QFutureWatcher<GuiProjectLoadResult>(this);
  connect(watcher, &QFutureWatcher<GuiProjectLoadResult>::finished, this,
          [this, watcher]() {
            m_projectLoadInProgress = false;
            emit projectLoadingChanged();
            bool success = false;
            try {
              const GuiProjectLoadResult result = watcher->result();
              if (!result.success) {
                reportError(result.error.title, result.error.message,
                            result.error.guidance);
              } else if (projectFingerprint() != result.startingFingerprint ||
                         m_projectPath != result.startingProjectPath) {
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
                  m_status = QStringLiteral("Project opened");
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
