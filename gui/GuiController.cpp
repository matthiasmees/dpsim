#include "GuiController.h"

#include "ComponentModelRegistry.h"
#include "Emt3ComponentCatalog.h"
#include "GuiDefaultNetworkConfiguration.h"
#include "GuiPaths.h"
#include "GuiSettingsStore.h"
#include "NetworkLibraryStore.h"

#include <QDir>
#include <QFileInfo>

#include <algorithm>

GuiController::GuiController(QObject *parent) : QObject(parent) {
  const QString appDataDirectory = GuiPaths::appDataDirectory();
  m_documentSession.recoverySnapshotPath =
      QDir(appDataDirectory)
          .filePath(QStringLiteral("recovery/unsaved-project.sim"));
  m_documentSession.recoveryAvailable =
      QFileInfo::exists(m_documentSession.recoverySnapshotPath);
  m_documentSession.recoveryDecisionMade = !m_documentSession.recoveryAvailable;
  const GuiSettingsStore::Preferences preferences =
      GuiSettingsStore::loadPreferences();
  QString sourceRootPath = preferences.dpsimSourceRoot;
  if (sourceRootPath.isEmpty())
    sourceRootPath = qEnvironmentVariable("DPSIM_SOURCE_DIR");
  if (sourceRootPath.isEmpty())
    sourceRootPath = QDir(QStringLiteral(DPSIM_GUI_DATA_DIR))
                         .absoluteFilePath(QStringLiteral("../.."));
  if (!GuiPaths::isDpsimSourceRoot(sourceRootPath))
    sourceRootPath = QDir(QStringLiteral(DPSIM_GUI_DATA_DIR))
                         .absoluteFilePath(QStringLiteral("../.."));
  m_sourceCatalog.dpsimSourceRoot =
      QFileInfo(sourceRootPath).canonicalFilePath();
  if (!m_sourceCatalog.dpsimSourceRoot.isEmpty())
    m_sourceCatalog.reloadIntegratedCppExamples();
  m_uiPreferences.loggingOptions = preferences.loggingOptions;
  m_uiPreferences.theme = preferences.theme;
  m_uiPreferences.canvasFontScale = preferences.canvasFontScale;
  m_uiPreferences.blockSizeScale = preferences.blockSizeScale;
  m_uiPreferences.symbolStyle = preferences.symbolStyle;
  const auto invalidate = [this]() { invalidateResults(); };
  connect(this, &GuiController::modeChanged, this, invalidate);
  connect(this, &GuiController::templateChanged, this, invalidate);
  connect(this, &GuiController::configurationChanged, this, invalidate);
  connect(this, &GuiController::modeChanged, this,
          [this]() { updateProjectModified(); });
  connect(this, &GuiController::templateChanged, this,
          [this]() { updateProjectModified(); });
  connect(this, &GuiController::configurationChanged, this,
          [this]() { updateProjectModified(); });
  connect(this, &GuiController::modeChanged, this,
          [this]() { recordUndoSnapshot(); });
  connect(this, &GuiController::templateChanged, this,
          [this]() { recordUndoSnapshot(); });
  connect(this, &GuiController::configurationChanged, this,
          [this]() { recordUndoSnapshot(); });
  connect(&m_editHistory.stack, &QUndoStack::canUndoChanged, this,
          [this]() { emit undoStateChanged(); });
  connect(&m_editHistory.stack, &QUndoStack::canRedoChanged, this,
          [this]() { emit undoStateChanged(); });
  // Start with an empty editable canvas. Built-in grids are loaded explicitly
  // from Simulation → Load built-in, so opening the application never builds
  // or lays out a benchmark network before the user asks for one.
  setTemplateId(QStringLiteral("emt3-canvas"));
  m_editHistory.initializing = false;
  m_documentSession.savedFingerprint = projectFingerprint();
  m_editHistory.lastSnapshot = editorSnapshot();
}

GuiController::~GuiController() {
  if (m_simulationRun.stopRequested)
    m_simulationRun.stopRequested->store(true);
  if (m_longOperations.stopTopologyPreviewRequested)
    m_longOperations.stopTopologyPreviewRequested->store(true);
}

QVariantList GuiController::networkLibraryEntries() const {
  const QVariantList availableTemplates = m_sourceCatalog.adapter.templates();
  return NetworkLibraryStore::buildEntries(
      availableTemplates, m_documentSession.path, m_model.templateId,
      m_model.configuration, m_feedback.status,
      !m_simulationResult.values.isEmpty(),
      m_simulationResult.values.value(QStringLiteral("mode")).toString());
}

QString GuiController::componentModelDisplayLabel(const QString &kind) const {
  return componentModelMapping(kind)
      .value(QStringLiteral("parameterLabel"))
      .toString();
}

QVariantList GuiController::emt3Components() const {
  return emt3ComponentCatalog();
}

QStringList GuiController::logs() const {
  QStringList messages;
  messages.reserve(m_feedback.logEntries.size());
  for (const QVariant &entry : m_feedback.logEntries)
    messages.push_back(
        entry.toMap().value(QStringLiteral("message")).toString());
  return messages;
}

void GuiController::setProgress(double progress) {
  const double bounded = std::clamp(progress, 0.0, 1.0);
  if (bounded <= m_simulationRun.progress + 1e-6)
    return;
  m_simulationRun.progress = bounded;
  emit progressChanged();
}

void GuiController::appendLog(const QString &message) {
  const QString severity =
      message.startsWith(QStringLiteral("Warning:"), Qt::CaseInsensitive)
          ? QStringLiteral("warning")
      : message.startsWith(QStringLiteral("Error:"), Qt::CaseInsensitive)
          ? QStringLiteral("error")
          : QStringLiteral("activity");
  appendActivityLog(message, severity);
}

void GuiController::appendActivityLog(const QString &message,
                                      const QString &severity) {
  m_feedback.appendActivityLog(message, severity);
  emit logsChanged();
}

void GuiController::reportError(const QString &title, const QString &details,
                                const QString &guidance) {
  if (m_documentSession.writingRecoverySnapshot) {
    appendActivityLog(
        QStringLiteral("Recovery autosave failed: %1").arg(details),
        QStringLiteral("error"));
    return;
  }
  m_feedback.setError(title, details, guidance);
  appendActivityLog(QStringLiteral("%1: %2").arg(title, details),
                    QStringLiteral("error"));
  emit errorChanged();
  emit errorRaised();
}

void GuiController::clearError() {
  if (!m_feedback.clearError())
    return;
  emit errorChanged();
}
