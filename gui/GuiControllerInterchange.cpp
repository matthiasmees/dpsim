// SPDX-License-Identifier: MPL-2.0

#include "GuiController.h"

#include "DpsimCimExporter.h"
#include "DpsimCppExampleIntegration.h"
#include "GuiCimDemoCatalog.h"
#include "GuiCimImportJob.h"
#include "GuiCppExampleExport.h"
#include "GuiCppExampleImport.h"
#include "GuiLayoutConfiguration.h"
#include "GuiPaths.h"
#include "GuiSettingsStore.h"

#include <QDir>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QSignalBlocker>
#include <QtConcurrent/QtConcurrentRun>

#include <exception>

bool GuiController::exportCpp(const QUrl &fileUrl, bool integrateToDpsim) {
  QString path = fileUrl.toLocalFile();
  if (path.isEmpty())
    path = fileUrl.toString();
  if (path.isEmpty()) {
    appendLog(QStringLiteral("C++ export canceled: choose an output file."));
    return false;
  }

  const GuiCppExampleExport::Result exported = GuiCppExampleExport::write(
      m_templateId, m_configuration, m_adapter.templates(), m_dpsimSourceRoot,
      path, integrateToDpsim);
  return applyCppExampleExportResult(exported);
}

bool GuiController::exportCppAsync(const QUrl &fileUrl, bool integrateToDpsim) {
  QString path = fileUrl.toLocalFile();
  if (path.isEmpty())
    path = fileUrl.toString();
  if (path.isEmpty()) {
    appendLog(QStringLiteral("C++ export canceled: choose an output file."));
    return false;
  }
  if (m_cppExportInProgress || m_cppImportInProgress || m_cimImportInProgress) {
    appendLog(
        QStringLiteral("A conflicting C++ document operation is active."));
    return false;
  }

  m_cppExportInProgress = true;
  emit cppExportingChanged();
  m_status = QStringLiteral("Exporting DPsim C++ source…");
  emit statusChanged();
  appendLog(QStringLiteral("Exporting the current model as DPsim C++."));

  const QString templateId = m_templateId;
  const QVariantMap configuration = m_configuration;
  const QVariantList templates = m_adapter.templates();
  const QString sourceRootPath = m_dpsimSourceRoot;
  auto *watcher = new QFutureWatcher<GuiCppExampleExport::Result>(this);
  connect(watcher, &QFutureWatcher<GuiCppExampleExport::Result>::finished, this,
          [this, watcher]() {
            bool success = false;
            try {
              success = applyCppExampleExportResult(watcher->result());
            } catch (const std::exception &error) {
              reportError(QStringLiteral("Could not export DPsim C++ source"),
                          QString::fromUtf8(error.what()),
                          QStringLiteral("Choose a writable destination and "
                                         "try exporting again."));
            }
            m_status = success ? QStringLiteral("C++ source exported")
                               : QStringLiteral("C++ source export failed");
            emit statusChanged();
            m_cppExportInProgress = false;
            emit cppExportingChanged();
            watcher->deleteLater();
          });
  watcher->setFuture(QtConcurrent::run([templateId, configuration, templates,
                                        sourceRootPath, path,
                                        integrateToDpsim]() {
    return GuiCppExampleExport::write(templateId, configuration, templates,
                                      sourceRootPath, path, integrateToDpsim);
  }));
  return true;
}

bool GuiController::applyCppExampleExportResult(
    const GuiCppExampleExport::Result &exported) {
  if (!exported.success) {
    reportError(exported.errorTitle, exported.errorMessage,
                exported.errorGuidance);
    return false;
  }
  if (!exported.registration.isEmpty()) {
    m_adapter.registerCppExample(exported.registration);
    emit templatesChanged();
  }
  appendLog(exported.logMessage);
  return true;
}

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

  const DpsimCimExporter::Result result =
      DpsimCimExporter::exportNetwork(m_templateId, m_configuration, path);
  if (!result.success) {
    reportError(result.title, result.message, result.guidance);
    return;
  }
  appendLog(QStringLiteral("Exported CIM RDF/XML network to %1").arg(path));
  m_status = QStringLiteral("CIM network exported");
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
  if (m_cimExportInProgress) {
    appendLog(QStringLiteral("A CIM export is already in progress."));
    return;
  }

  m_cimExportInProgress = true;
  emit cimExportingChanged();
  m_status = QStringLiteral("Exporting CIM network…");
  emit statusChanged();
  appendLog(QStringLiteral("Exporting the current network as CIM RDF/XML."));

  const QString templateId = m_templateId;
  const QVariantMap configuration = m_configuration;
  auto *watcher = new QFutureWatcher<DpsimCimExporter::Result>(this);
  connect(
      watcher, &QFutureWatcher<DpsimCimExporter::Result>::finished, this,
      [this, watcher, path]() {
        m_cimExportInProgress = false;
        emit cimExportingChanged();
        try {
          const DpsimCimExporter::Result result = watcher->result();
          if (!result.success) {
            reportError(result.title, result.message, result.guidance);
          } else {
            appendLog(
                QStringLiteral("Exported CIM RDF/XML network to %1").arg(path));
            m_status = QStringLiteral("CIM network exported");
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

void GuiController::importDpsimCpp(const QUrl &fileUrl) {
  const GuiCppExampleImport::Result imported = GuiCppExampleImport::resolve(
      fileUrl, m_adapter.templates(), m_dpsimSourceRoot);
  applyCppExampleImportResult(imported);
}

bool GuiController::importDpsimCppAsync(const QUrl &fileUrl) {
  if (m_cppImportInProgress || m_cppExportInProgress || m_cimImportInProgress) {
    appendLog(QStringLiteral("A document import is already in progress."));
    return false;
  }

  m_cppImportInProgress = true;
  emit cppImportingChanged();
  m_status = QStringLiteral("Opening DPsim C++ source…");
  emit statusChanged();
  appendLog(QStringLiteral("Opening selected DPsim C++ source."));

  const QVariantList templates = m_adapter.templates();
  const QString sourceRootPath = m_dpsimSourceRoot;
  const quint64 caseRevision = m_caseRevision;
  auto *watcher = new QFutureWatcher<GuiCppExampleImport::Result>(this);
  connect(watcher, &QFutureWatcher<GuiCppExampleImport::Result>::finished, this,
          [this, watcher, caseRevision]() {
            try {
              const GuiCppExampleImport::Result imported = watcher->result();
              if (caseRevision != m_caseRevision) {
                appendLog(QStringLiteral(
                    "Discarded C++ import because the project changed while "
                    "the source was being read."));
              } else {
                applyCppExampleImportResult(imported);
              }
            } catch (const std::exception &error) {
              reportError(QStringLiteral("Could not import DPsim C++ source"),
                          QString::fromUtf8(error.what()),
                          QStringLiteral("Choose a readable DPsim C++ source "
                                         "file and try again."));
            }
            m_cppImportInProgress = false;
            emit cppImportingChanged();
            watcher->deleteLater();
          });
  watcher->setFuture(QtConcurrent::run([fileUrl, templates, sourceRootPath]() {
    return GuiCppExampleImport::resolve(fileUrl, templates, sourceRootPath);
  }));
  return true;
}

void GuiController::applyCppExampleImportResult(
    const GuiCppExampleImport::Result &imported) {
  if (!imported.errorTitle.isEmpty()) {
    reportError(imported.errorTitle, imported.errorMessage,
                imported.errorGuidance);
    return;
  }
  if (!imported.registration.isEmpty()) {
    m_adapter.registerCppExample(imported.registration);
    emit templatesChanged();
  }

  setProjectSaved(QString{});
  if (imported.readOnlySource) {
    m_templateId = imported.templateId;
    m_mode = QStringLiteral("EMT");
    m_configuration = imported.readOnlyConfiguration;
    m_results.clear();
    invalidateResults();
    emit configurationChanged();
    emit templateChanged();
    emit modeChanged();
    emit statusChanged();
    appendLog(QStringLiteral("Opened DPsim C++ source %1 read-only because it "
                             "cannot be represented as an editable GUI model.")
                  .arg(imported.sourceFileName));
    return;
  }

  setTemplateId(imported.templateId);
  appendLog(QStringLiteral("Imported DPsim C++ topology from %1.")
                .arg(imported.sourceFileName));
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
  if (m_cimImportInProgress || m_cppImportInProgress || m_cppExportInProgress) {
    appendLog(QStringLiteral("A document import is already in progress."));
    return;
  }

  m_cimImportInProgress = true;
  emit cimImportingChanged();
  const quint64 caseRevision = m_caseRevision;
  m_status = QStringLiteral("Importing CIM profiles…");
  emit statusChanged();
  appendLog(QStringLiteral("Importing selected CIM profiles."));

  auto *watcher = new QFutureWatcher<GuiCimImportJob::Result>(this);
  connect(watcher, &QFutureWatcher<GuiCimImportJob::Result>::finished, this,
          [this, watcher, caseRevision, demoId]() {
            try {
              const GuiCimImportJob::Result result = watcher->result();
              if (caseRevision != m_caseRevision) {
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
                      m_lastAutoLayoutTemplateId = m_templateId;
                      m_lastAutoLayoutConfiguration =
                          GuiLayoutConfiguration::autoLayoutInputSignature(
                              m_configuration);
                      appendLog(QStringLiteral("Loaded the saved auto layout "
                                               "for %1.")
                                    .arg(demo->name));
                    }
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
            m_cimImportInProgress = false;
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
    m_configuration = result.configuration;
    setMode(QStringLiteral("PF"));
    setTemplateId(QStringLiteral("cim-import"));
    emit configurationChanged();
    for (const QString &message : result.messages)
      appendLog(message);
  }

  if (result.selectEmtAfterImport)
    setMode(QStringLiteral("EMT"));
}

void GuiController::setDpsimSourceRoot(const QString &path) {
  const QString canonical = QFileInfo(path).canonicalFilePath();
  if (canonical.isEmpty() || !GuiPaths::isDpsimSourceRoot(canonical)) {
    reportError(
        QStringLiteral("Could not select DPsim source checkout"),
        QStringLiteral("The selected folder does not contain "
                       "dpsim/examples/cxx/CMakeLists.txt."),
        QStringLiteral("Choose the root folder of a DPsim source checkout."));
    return;
  }
  if (m_dpsimSourceRoot == canonical)
    return;
  m_dpsimSourceRoot = canonical;
  GuiSettingsStore::saveDpsimSourceRoot(m_dpsimSourceRoot);
  loadIntegratedCppExamples();
  emit templatesChanged();
  emit dpsimSourceRootChanged();
}

void GuiController::loadIntegratedCppExamples() {
  m_adapter.clearRegisteredCppExamples();
  const QDir importedDirectory(
      QDir(m_dpsimSourceRoot)
          .absoluteFilePath(QStringLiteral("dpsim/examples/cxx/Imported")));
  if (!importedDirectory.exists())
    return;
  for (const QString &fileName : importedDirectory.entryList(
           QStringList{QStringLiteral("*.cpp")}, QDir::Files, QDir::Name)) {
    const QVariantMap entry =
        DpsimCppExampleIntegration::registrationForImportedSource(
            m_dpsimSourceRoot, importedDirectory.filePath(fileName));
    if (!entry.isEmpty())
      m_adapter.registerCppExample(entry);
  }
}
