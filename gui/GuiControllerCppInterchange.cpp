// SPDX-License-Identifier: MPL-2.0

#include "GuiController.h"

#include "GuiCppExampleExport.h"
#include "GuiCppExampleImport.h"
#include "GuiPaths.h"
#include "GuiSettingsStore.h"

#include <QFileInfo>
#include <QFutureWatcher>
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
      m_model.templateId, m_model.configuration,
      m_sourceCatalog.adapter.templates(), m_sourceCatalog.dpsimSourceRoot,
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
  if (m_longOperations.cppExporting || m_longOperations.cppImporting ||
      m_longOperations.cimImporting) {
    appendLog(
        QStringLiteral("A conflicting C++ document operation is active."));
    return false;
  }

  m_longOperations.cppExporting = true;
  emit cppExportingChanged();
  m_feedback.status = QStringLiteral("Exporting DPsim C++ source…");
  emit statusChanged();
  appendLog(QStringLiteral("Exporting the current model as DPsim C++."));

  const QString templateId = m_model.templateId;
  const QVariantMap configuration = m_model.configuration;
  const QVariantList templates = m_sourceCatalog.adapter.templates();
  const QString sourceRootPath = m_sourceCatalog.dpsimSourceRoot;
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
            m_feedback.status =
                success ? QStringLiteral("C++ source exported")
                        : QStringLiteral("C++ source export failed");
            emit statusChanged();
            m_longOperations.cppExporting = false;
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
    m_sourceCatalog.adapter.registerCppExample(exported.registration);
    emit templatesChanged();
  }
  appendLog(exported.logMessage);
  return true;
}

void GuiController::importDpsimCpp(const QUrl &fileUrl) {
  const GuiCppExampleImport::Result imported =
      GuiCppExampleImport::resolve(fileUrl, m_sourceCatalog.adapter.templates(),
                                   m_sourceCatalog.dpsimSourceRoot);
  applyCppExampleImportResult(imported);
}

bool GuiController::importDpsimCppAsync(const QUrl &fileUrl) {
  if (m_longOperations.cppImporting || m_longOperations.cppExporting ||
      m_longOperations.cimImporting) {
    appendLog(QStringLiteral("A document import is already in progress."));
    return false;
  }

  m_longOperations.cppImporting = true;
  emit cppImportingChanged();
  m_feedback.status = QStringLiteral("Opening DPsim C++ source…");
  emit statusChanged();
  appendLog(QStringLiteral("Opening selected DPsim C++ source."));

  const QVariantList templates = m_sourceCatalog.adapter.templates();
  const QString sourceRootPath = m_sourceCatalog.dpsimSourceRoot;
  const quint64 caseRevision = m_documentSession.revision;
  auto *watcher = new QFutureWatcher<GuiCppExampleImport::Result>(this);
  connect(watcher, &QFutureWatcher<GuiCppExampleImport::Result>::finished, this,
          [this, watcher, caseRevision]() {
            try {
              const GuiCppExampleImport::Result imported = watcher->result();
              if (caseRevision != m_documentSession.revision) {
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
            m_longOperations.cppImporting = false;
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
    m_sourceCatalog.adapter.registerCppExample(imported.registration);
    emit templatesChanged();
  }

  setProjectSaved(QString{});
  if (imported.readOnlySource) {
    m_model.templateId = imported.templateId;
    m_model.mode = QStringLiteral("EMT");
    m_model.configuration = imported.readOnlyConfiguration;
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
  if (m_sourceCatalog.dpsimSourceRoot == canonical)
    return;
  m_sourceCatalog.dpsimSourceRoot = canonical;
  GuiSettingsStore::saveDpsimSourceRoot(m_sourceCatalog.dpsimSourceRoot);
  m_sourceCatalog.reloadIntegratedCppExamples();
  emit templatesChanged();
  emit dpsimSourceRootChanged();
}
