// SPDX-License-Identifier: MPL-2.0

#include "GuiController.h"

#include "GuiCsvExport.h"
#include "GuiPaths.h"
#include "GuiPlotImageExport.h"
#include "GuiPlotRunSnapshots.h"
#include "GuiResultCsvExport.h"
#include "GuiSettingsStore.h"

#include <QFutureWatcher>
#include <QtConcurrent/QtConcurrentRun>

#include <exception>

namespace {
struct GuiPlotImageExportResult {
  bool success = false;
  QString error;
};
} // namespace

void GuiController::setWorkspaceState(const QVariantMap &state) {
  if (!m_plotWorkspace.replace(state))
    return;
  emit workspaceStateChanged();
  updateProjectModified();
}

QString GuiController::archivePlotRunSnapshot(const QString &runId,
                                              const QVariantMap &result) {
  QString error;
  const QString path = GuiPlotRunSnapshots::archive(
      GuiPaths::appDataDirectory(), runId, result, &error);
  if (!error.isEmpty())
    appendLog(error);
  return path;
}

QVariantMap GuiController::loadPlotRunSnapshot(const QString &filePath) {
  const GuiPlotRunSnapshots::ReadResult response =
      GuiPlotRunSnapshots::read(filePath);
  if (!response.error.isEmpty())
    appendLog(response.error);
  if (!response.warning.isEmpty())
    appendLog(response.warning);
  return response.snapshot;
}

void GuiController::loadPlotRunSnapshotAsync(const QString &runId,
                                             const QString &filePath) {
  if (runId.trimmed().isEmpty() || filePath.trimmed().isEmpty()) {
    emit plotRunSnapshotLoaded(
        runId, {}, QStringLiteral("The saved plot reference is empty."));
    return;
  }
  auto *watcher = new QFutureWatcher<QVariantMap>(this);
  connect(watcher, &QFutureWatcher<QVariantMap>::finished, this,
          [this, watcher, runId]() {
            const QVariantMap response = watcher->result();
            emit plotRunSnapshotLoaded(
                runId, response.value(QStringLiteral("result")).toMap(),
                response.value(QStringLiteral("error")).toString());
            watcher->deleteLater();
          });
  watcher->setFuture(QtConcurrent::run([filePath]() {
    const GuiPlotRunSnapshots::ReadResult response =
        GuiPlotRunSnapshots::read(filePath);
    QVariantMap result{{QStringLiteral("result"), response.snapshot}};
    if (!response.error.isEmpty())
      result.insert(QStringLiteral("error"), response.error);
    else if (!response.warning.isEmpty())
      result.insert(QStringLiteral("error"), response.warning);
    return result;
  }));
}

QString GuiController::saveResultsCsv() {
  if (m_simulationRun.running || m_simulationResult.values.isEmpty()) {
    appendLog(
        QStringLiteral("There is no completed simulation run to export."));
    return {};
  }
  const GuiResultCsvExport::SaveResult saved =
      GuiResultCsvExport::saveToDownloads(m_model.templateId, m_model.mode,
                                          m_simulationResult.values);
  if (saved.path.isEmpty()) {
    appendLog(saved.error);
    return {};
  }
  m_feedback.status = saved.fullResolution
                          ? QStringLiteral("Full-resolution run CSV saved")
                          : QStringLiteral("Results CSV saved");
  appendLog(
      saved.fullResolution
          ? QStringLiteral("Saved full-resolution run CSV to %1")
                .arg(saved.path)
          : QStringLiteral("Saved current run results to %1").arg(saved.path));
  emit statusChanged();
  return saved.path;
}

bool GuiController::saveResultsCsvAsync() {
  if (m_longOperations.resultsExporting) {
    appendLog(QStringLiteral("A results CSV export is already in progress."));
    return false;
  }
  if (m_simulationRun.running || m_simulationResult.values.isEmpty()) {
    appendLog(
        QStringLiteral("There is no completed simulation run to export."));
    return false;
  }

  m_longOperations.resultsExporting = true;
  emit resultsExportingChanged();
  m_feedback.status = QStringLiteral("Saving run CSV…");
  emit statusChanged();
  appendLog(QStringLiteral("Saving the completed run to a CSV file."));

  const QString templateId = m_model.templateId;
  const QString mode = m_model.mode;
  const QVariantMap results = m_simulationResult.values;
  auto *watcher = new QFutureWatcher<GuiResultCsvExport::SaveResult>(this);
  connect(watcher, &QFutureWatcher<GuiResultCsvExport::SaveResult>::finished,
          this, [this, watcher]() {
            try {
              const GuiResultCsvExport::SaveResult saved = watcher->result();
              if (saved.path.isEmpty()) {
                appendLog(saved.error.isEmpty()
                              ? QStringLiteral("Could not save results CSV.")
                              : saved.error);
                m_feedback.status = QStringLiteral("Results CSV export failed");
              } else {
                m_feedback.status =
                    saved.fullResolution
                        ? QStringLiteral("Full-resolution run CSV saved")
                        : QStringLiteral("Results CSV saved");
                appendLog(
                    saved.fullResolution
                        ? QStringLiteral("Saved full-resolution run CSV to %1")
                              .arg(saved.path)
                        : QStringLiteral("Saved current run results to %1")
                              .arg(saved.path));
              }
              emit statusChanged();
            } catch (const std::exception &error) {
              m_feedback.status = QStringLiteral("Results CSV export failed");
              appendLog(QStringLiteral("Could not save results CSV: %1")
                            .arg(QString::fromUtf8(error.what())));
              emit statusChanged();
            }
            m_longOperations.resultsExporting = false;
            emit resultsExportingChanged();
            watcher->deleteLater();
          });
  watcher->setFuture(QtConcurrent::run([templateId, mode, results]() {
    return GuiResultCsvExport::saveToDownloads(templateId, mode, results);
  }));
  return true;
}

bool GuiController::exportPlotWorkspaceCsv(const QString &path,
                                           const QVariantList &columns) {
  if (path.isEmpty() || columns.isEmpty()) {
    appendLog(QStringLiteral(
        "Choose a local CSV file and select at least one plotted signal."));
    return false;
  }
  QString error;
  if (!GuiCsvExport::savePlotWorkspaceCsv(path, columns, &error)) {
    appendLog(error);
    return false;
  }
  m_feedback.status = QStringLiteral("Plot Workspace CSV exported");
  appendLog(
      QStringLiteral("Exported selected Plot Workspace data to %1").arg(path));
  emit statusChanged();
  return true;
}

bool GuiController::exportPlotWorkspaceCsvAsync(const QString &path,
                                                const QVariantList &columns) {
  if (m_longOperations.plotWorkspaceCsvExporting) {
    appendLog(
        QStringLiteral("A Plot Workspace CSV export is already in progress."));
    return false;
  }
  if (path.isEmpty() || columns.isEmpty()) {
    appendLog(QStringLiteral(
        "Choose a local CSV file and select at least one plotted signal."));
    return false;
  }

  m_longOperations.plotWorkspaceCsvExporting = true;
  emit plotWorkspaceCsvExportingChanged();
  auto *watcher = new QFutureWatcher<QString>(this);
  connect(watcher, &QFutureWatcher<QString>::finished, this,
          [this, watcher, path]() {
            const QString error = watcher->result();
            if (error.isEmpty()) {
              m_feedback.status = QStringLiteral("Plot Workspace CSV exported");
              appendLog(
                  QStringLiteral("Exported selected Plot Workspace data to %1")
                      .arg(path));
              emit statusChanged();
            } else {
              appendLog(error);
            }
            m_longOperations.plotWorkspaceCsvExporting = false;
            emit plotWorkspaceCsvExportingChanged();
            watcher->deleteLater();
          });
  watcher->setFuture(QtConcurrent::run([path, columns]() {
    try {
      QString error;
      GuiCsvExport::savePlotWorkspaceCsv(path, columns, &error);
      return error;
    } catch (const std::exception &error) {
      return QStringLiteral("Could not export Plot Workspace CSV: %1")
          .arg(QString::fromUtf8(error.what()));
    } catch (...) {
      return QStringLiteral("Could not export Plot Workspace CSV.");
    }
  }));
  return true;
}

bool GuiController::exportPlotWorkspaceImage(const QString &pngPath,
                                             const QString &path) {
  QString errorMessage;
  if (!GuiPlotImageExport::exportSnapshot(pngPath, path, &errorMessage)) {
    appendLog(errorMessage);
    return false;
  }
  appendLog(QStringLiteral("Exported Plot Workspace snapshot to %1").arg(path));
  return true;
}

bool GuiController::exportPlotWorkspaceImageAsync(const QString &pngPath,
                                                  const QString &path) {
  if (m_longOperations.plotWorkspaceImageExporting) {
    appendLog(QStringLiteral(
        "A Plot Workspace image export is already in progress."));
    GuiPlotImageExport::removeTemporarySnapshot(pngPath);
    return false;
  }
  m_longOperations.plotWorkspaceImageExporting = true;
  emit plotWorkspaceImageExportingChanged();
  auto *watcher = new QFutureWatcher<GuiPlotImageExportResult>(this);
  connect(watcher, &QFutureWatcher<GuiPlotImageExportResult>::finished, this,
          [this, watcher, path]() {
            const GuiPlotImageExportResult result = watcher->result();
            if (result.success) {
              appendLog(QStringLiteral("Exported Plot Workspace snapshot to %1")
                            .arg(path));
            } else {
              appendLog(result.error);
            }
            m_longOperations.plotWorkspaceImageExporting = false;
            emit plotWorkspaceImageExportingChanged();
            watcher->deleteLater();
          });
  watcher->setFuture(QtConcurrent::run([pngPath, path]() {
    GuiPlotImageExportResult result;
    try {
      result.success =
          GuiPlotImageExport::exportSnapshot(pngPath, path, &result.error);
    } catch (const std::exception &error) {
      result.error = QStringLiteral("Could not export Plot Workspace image: %1")
                         .arg(QString::fromUtf8(error.what()));
    } catch (...) {
      result.error = QStringLiteral("Could not export Plot Workspace image.");
    }
    GuiPlotImageExport::removeTemporarySnapshot(pngPath);
    return result;
  }));
  return true;
}

QString GuiController::temporaryPlotWorkspaceImagePath() const {
  return GuiPlotImageExport::temporarySnapshotPath();
}

void GuiController::removeTemporaryPlotWorkspaceImage(const QString &path) {
  GuiPlotImageExport::removeTemporarySnapshot(path);
}

QStringList GuiController::plotWorkspaceLayoutNames() const {
  return GuiSettingsStore::names();
}

QVariantMap GuiController::plotWorkspaceLayout(const QString &name) const {
  return GuiSettingsStore::load(name);
}

void GuiController::savePlotWorkspaceLayout(const QString &name,
                                            const QVariantMap &layout) {
  GuiSettingsStore::save(name, layout);
}

void GuiController::removePlotWorkspaceLayout(const QString &name) {
  GuiSettingsStore::remove(name);
}
