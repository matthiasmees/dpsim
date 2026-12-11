// SPDX-License-Identifier: MPL-2.0

#include "GuiController.h"

#include "DpsimCimExporter.h"
#include "GuiCimDemoCatalog.h"
#include "GuiCimImportJob.h"
#include "GuiLayoutConfiguration.h"

#include <QFutureWatcher>
#include <QSignalBlocker>
#include <QtConcurrent/QtConcurrentRun>

#include <exception>

void GuiController::exportCim(const QUrl &fileUrl) {
  QString path = fileUrl.toLocalFile();
  if (path.isEmpty())
    path = fileUrl.toString();
  if (path.isEmpty()) {
    reportError(
        QStringLiteral("Could not export CIM network"),
        QStringLiteral("No output file was selected."),
        QStringLiteral("Choose a destination for the CIM RDF/XML file."));
    return;
  }

  const DpsimCimExporter::Result result = DpsimCimExporter::exportNetwork(
      m_model.templateId, m_model.configuration, path);
  if (!result.success) {
    reportError(result.title, result.message, result.guidance);
    return;
  }
  appendLog(QStringLiteral("Exported CIM RDF/XML network to %1").arg(path));
  m_feedback.status = QStringLiteral("CIM network exported");
  emit statusChanged();
}

void GuiController::exportCimAsync(const QUrl &fileUrl) {
  QString path = fileUrl.toLocalFile();
  if (path.isEmpty())
    path = fileUrl.toString();
  if (path.isEmpty()) {
    reportError(
        QStringLiteral("Could not export CIM network"),
        QStringLiteral("No output file was selected."),
        QStringLiteral("Choose a destination for the CIM RDF/XML file."));
    return;
  }
  if (m_longOperations.cimExporting) {
    appendLog(QStringLiteral("A CIM export is already in progress."));
    return;
  }

  m_longOperations.cimExporting = true;
  emit cimExportingChanged();
  m_feedback.status = QStringLiteral("Exporting CIM network…");
  emit statusChanged();
  appendLog(QStringLiteral("Exporting the current network as CIM RDF/XML."));

  const QString templateId = m_model.templateId;
  const QVariantMap configuration = m_model.configuration;
  auto *watcher = new QFutureWatcher<DpsimCimExporter::Result>(this);
  connect(
      watcher, &QFutureWatcher<DpsimCimExporter::Result>::finished, this,
      [this, watcher, path]() {
        m_longOperations.cimExporting = false;
        emit cimExportingChanged();
        try {
          const DpsimCimExporter::Result result = watcher->result();
          if (!result.success) {
            reportError(result.title, result.message, result.guidance);
          } else {
            appendLog(
                QStringLiteral("Exported CIM RDF/XML network to %1").arg(path));
            m_feedback.status = QStringLiteral("CIM network exported");
            emit statusChanged();
          }
        } catch (const std::exception &error) {
          reportError(QStringLiteral("Could not export CIM network"),
                      QString::fromUtf8(error.what()),
                      QStringLiteral("Check the selected destination and "
                                     "try exporting again."));
        }
        watcher->deleteLater();
      });
  watcher->setFuture(QtConcurrent::run([templateId, configuration, path]() {
    return DpsimCimExporter::exportNetwork(templateId, configuration, path);
  }));
}

void GuiController::importCim(const QUrl &fileUrl) {
  importCimFiles(QVariantList{QVariant::fromValue(fileUrl)});
}

void GuiController::importCimFiles(const QVariantList &fileUrls) {
  applyCimImportResult(GuiCimImportJob::run(fileUrls));
}

void GuiController::importCimFilesAsync(const QVariantList &fileUrls) {
  importCimFilesAsyncImpl(fileUrls);
}

void GuiController::importCimFilesAsyncImpl(const QVariantList &fileUrls,
                                            const QString &demoId) {
  if (fileUrls.isEmpty()) {
    appendLog(QStringLiteral("CIM import cancelled."));
    return;
  }
  if (m_longOperations.cimImporting || m_longOperations.cppImporting ||
      m_longOperations.cppExporting) {
    appendLog(QStringLiteral("A document import is already in progress."));
    return;
  }

  m_longOperations.cimImporting = true;
  emit cimImportingChanged();
  const quint64 caseRevision = m_documentSession.revision;
  m_feedback.status = QStringLiteral("Importing CIM profiles…");
  emit statusChanged();
  appendLog(QStringLiteral("Importing selected CIM profiles."));

  auto *watcher = new QFutureWatcher<GuiCimImportJob::Result>(this);
  connect(watcher, &QFutureWatcher<GuiCimImportJob::Result>::finished, this,
          [this, watcher, caseRevision, demoId]() {
            try {
              const GuiCimImportJob::Result result = watcher->result();
              if (caseRevision != m_documentSession.revision) {
                appendLog(QStringLiteral(
                    "Discarded CIM import because the project changed while "
                    "profiles were being read."));
              } else {
                const GuiCimDemoCatalog::Demo *demo =
                    GuiCimDemoCatalog::find(demoId);
                if (demo && result.errorTitle.isEmpty() && !result.cancelled) {
                  GuiCimImportJob::Result demoResult = result;
                  demoResult.configuration.insert(QStringLiteral("demoName"),
                                                  demo->name);
                  const bool hasCachedLayout =
                      GuiCimDemoCatalog::applyLayoutCache(
                          demoId, demoResult.configuration);
                  const bool signalsWereBlocked = signalsBlocked();
                  {
                    const QSignalBlocker signalBlocker(this);
                    applyCimImportResult(demoResult);
                    setMode(QStringLiteral("EMT"));
                    if (hasCachedLayout) {
                      m_topologyLayout.lastAutoTemplateId = m_model.templateId;
                      m_topologyLayout.lastAutoConfiguration =
                          GuiLayoutConfiguration::autoLayoutInputSignature(
                              m_model.configuration);
                      appendLog(QStringLiteral("Loaded the saved auto layout "
                                               "for %1.")
                                    .arg(demo->name));
                    }
                    rememberAuthoredLayout();
                    m_topologyLayout.freshCimImportNeedsFirstLayout = false;
                    setProjectSaved(QString{});
                    appendLog(
                        QStringLiteral("Loaded %1. Changes are temporary until "
                                       "saved as a separate model.")
                            .arg(demo->name));
                  }
                  if (!signalsWereBlocked) {
                    emit configurationChanged();
                    emit templateChanged();
                    emit modeChanged();
                    emit statusChanged();
                    emit logsChanged();
                    emit modifiedChanged();
                    emit projectPathChanged();
                  }
                } else {
                  applyCimImportResult(result);
                }
              }
            } catch (const std::exception &error) {
              reportError(QStringLiteral("Could not import CIM network"),
                          QString::fromUtf8(error.what()),
                          QStringLiteral("Check the selected profiles and "
                                         "try importing them again."));
            }
            m_longOperations.cimImporting = false;
            emit cimImportingChanged();
            watcher->deleteLater();
          });
  watcher->setFuture(QtConcurrent::run(
      [fileUrls]() { return GuiCimImportJob::run(fileUrls); }));
}

void GuiController::applyCimImportResult(
    const GuiCimImportJob::Result &result) {
  if (!result.errorTitle.isEmpty())
    reportError(result.errorTitle, result.errorMessage, result.errorGuidance);
  else if (result.cancelled)
    appendLog(QStringLiteral("CIM import cancelled."));
  else {
    m_model.configuration = result.configuration;
    setMode(QStringLiteral("PF"));
    setTemplateId(QStringLiteral("cim-import"));
    rememberAuthoredLayout();
    m_topologyLayout.freshCimImportNeedsFirstLayout =
        !m_model.configuration.contains(QStringLiteral("demoName"));
    emit configurationChanged();
    for (const QString &message : result.messages)
      appendLog(message);
  }

  if (result.selectEmtAfterImport)
    setMode(QStringLiteral("EMT"));
}
