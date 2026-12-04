#include "GuiController.h"

#include "ComponentModelRegistry.h"
#include "DpsimPowerFlow.h"
#include "GuiCimDemoCatalog.h"
#include "GuiLayoutConfiguration.h"
#include "GuiPaths.h"
#include "GuiSettingsStore.h"
#include "NetworkLibraryStore.h"

#include <QDir>
#include <QFileInfo>

#include <algorithm>

GuiController::GuiController(QObject *parent) : QObject(parent) {
  const QString appDataDirectory = GuiPaths::appDataDirectory();
  m_recoverySnapshotPath =
      QDir(appDataDirectory)
          .filePath(QStringLiteral("recovery/unsaved-project.sim"));
  m_recoveryAvailable = QFileInfo::exists(m_recoverySnapshotPath);
  m_recoveryDecisionMade = !m_recoveryAvailable;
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
  m_dpsimSourceRoot = QFileInfo(sourceRootPath).canonicalFilePath();
  if (!m_dpsimSourceRoot.isEmpty())
    loadIntegratedCppExamples();
  m_loggingOptions = preferences.loggingOptions;
  m_canvasFontScale = preferences.canvasFontScale;
  m_blockSizeScale = preferences.blockSizeScale;
  m_symbolStyle = preferences.symbolStyle;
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
  connect(&m_undoStack, &QUndoStack::canUndoChanged, this,
          [this]() { emit undoStateChanged(); });
  connect(&m_undoStack, &QUndoStack::canRedoChanged, this,
          [this]() { emit undoStateChanged(); });
  connect(this, &GuiController::configurationChanged, this, [this]() {
    if (m_validationComponentIds.isEmpty())
      return;
    m_validationComponentIds.clear();
    emit validationChanged();
  });
  m_configuration.insert(
      QStringLiteral("buses"),
      QVariantList{
          QVariantMap{
              {"id", "bus1"}, {"name", "Bus 1"}, {"x", 0.18}, {"y", 0.5}},
          QVariantMap{
              {"id", "bus2"}, {"name", "Bus 2"}, {"x", 0.82}, {"y", 0.5}}});
  m_configuration.insert(
      QStringLiteral("lines"),
      QVariantList{
          QVariantMap{{"id", "line1"}, {"from", "bus1"}, {"to", "bus2"}}});
  m_configuration.insert(
      QStringLiteral("loads"),
      QVariantList{QVariantMap{{"id", "load1"}, {"bus", "bus2"}}});
  m_configuration.insert(QStringLiteral("extraLoads"), QVariantList{});
  m_configuration.insert(QStringLiteral("extraLines"), QVariantList{});
  m_configuration.insert(QStringLiteral("extraTransformers"), QVariantList{});
  m_configuration.insert(QStringLiteral("diagramRoutes"), QVariantMap{});
  m_configuration.insert(QStringLiteral("extraBuses"), QVariantList{});
  m_configuration.insert(QStringLiteral("baseComponents"),
                         DpsimPowerFlow{}.ieee9BaseComponents());
  m_configuration.insert(
      QStringLiteral("layoutBuses"),
      QVariantList{
          QVariantMap{
              {"id", "BUS1"}, {"name", "Bus 1"}, {"x", 0.12}, {"y", 0.26}},
          QVariantMap{
              {"id", "BUS2"}, {"name", "Bus 2"}, {"x", 0.35}, {"y", 0.26}},
          QVariantMap{
              {"id", "BUS3"}, {"name", "Bus 3"}, {"x", 0.62}, {"y", 0.26}},
          QVariantMap{
              {"id", "BUS4"}, {"name", "Bus 4"}, {"x", 0.23}, {"y", 0.51}},
          QVariantMap{
              {"id", "BUS5"}, {"name", "Bus 5"}, {"x", 0.49}, {"y", 0.51}},
          QVariantMap{
              {"id", "BUS6"}, {"name", "Bus 6"}, {"x", 0.76}, {"y", 0.51}},
          QVariantMap{
              {"id", "BUS7"}, {"name", "Bus 7"}, {"x", 0.12}, {"y", 0.76}},
          QVariantMap{
              {"id", "BUS8"}, {"name", "Bus 8"}, {"x", 0.49}, {"y", 0.76}},
          QVariantMap{
              {"id", "BUS9"}, {"name", "Bus 9"}, {"x", 0.82}, {"y", 0.76}}});
  m_ieee9BaseConfiguration = m_configuration;
  // Start with an empty editable canvas. Built-in grids are loaded explicitly
  // from Simulation → Load built-in, so opening the application never builds
  // or lays out a benchmark network before the user asks for one.
  setTemplateId(QStringLiteral("emt3-canvas"));
  m_initializing = false;
  m_savedProjectFingerprint = projectFingerprint();
  m_lastUndoSnapshot = editorSnapshot();
}

GuiController::~GuiController() {
  if (m_stopRequested)
    m_stopRequested->store(true);
  if (m_stopPreviewRequested)
    m_stopPreviewRequested->store(true);
}

QVariantList GuiController::networkLibraryEntries() const {
  const QVariantList availableTemplates = m_adapter.templates();
  return NetworkLibraryStore::buildEntries(
      availableTemplates, m_projectPath, m_templateId, m_configuration,
      m_status, !m_results.isEmpty(),
      m_results.value(QStringLiteral("mode")).toString());
}

QString GuiController::componentModelDisplayLabel(const QString &kind) const {
  return componentModelMapping(kind)
      .value(QStringLiteral("parameterLabel"))
      .toString();
}

void GuiController::setProgress(double progress) {
  const double bounded = std::clamp(progress, 0.0, 1.0);
  if (bounded <= m_progress + 1e-6)
    return;
  m_progress = bounded;
  emit progressChanged();
}

void GuiController::loadCimDemo(const QString &demoId) {
  const GuiCimDemoCatalog::Demo *demo = GuiCimDemoCatalog::find(demoId);
  if (!demo) {
    reportError(QStringLiteral("Unknown CIM demo"),
                QStringLiteral("No built-in CIM demo is named %1.").arg(demoId),
                QStringLiteral("Choose IEEE 9, IEEE 39, or IEEE 118."));
    return;
  }
  // Importing first emits configuration/template changes before the cached
  // drawing is applied. For a large case that makes the QML scene build twice
  // (once at its unlaid positions, then again after the cache). Hold those
  // notifications until the model and its saved layout are both ready.
  const bool signalsWereBlocked = signalsBlocked();
  blockSignals(true);
  importCim(QUrl::fromLocalFile(GuiPaths::dataFile(demo->profileFile)));
  if (!errorTitle().isEmpty()) {
    blockSignals(signalsWereBlocked);
    if (!signalsWereBlocked) {
      emit errorChanged();
      emit configurationChanged();
      emit templateChanged();
      emit modeChanged();
      emit statusChanged();
      emit logsChanged();
      emit errorRaised();
    }
    return;
  }
  m_configuration.insert(QStringLiteral("demoName"), demo->name);
  setMode(QStringLiteral("EMT"));
  if (GuiCimDemoCatalog::applyLayoutCache(demoId, m_configuration)) {
    m_lastAutoLayoutTemplateId = m_templateId;
    m_lastAutoLayoutConfiguration =
        GuiLayoutConfiguration::autoLayoutInputSignature(m_configuration);
    appendLog(
        QStringLiteral("Loaded the saved auto layout for %1.").arg(demo->name));
  }
  setProjectSaved(QString{});
  appendLog(
      QStringLiteral(
          "Loaded %1. Changes are temporary until saved as a separate model.")
          .arg(demo->name));
  blockSignals(signalsWereBlocked);
  if (!signalsWereBlocked) {
    emit configurationChanged();
    emit templateChanged();
    emit modeChanged();
    emit statusChanged();
    emit logsChanged();
    emit modifiedChanged();
    emit projectPathChanged();
  }
}

bool GuiController::loadCimDemoAsync(const QString &demoId) {
  const GuiCimDemoCatalog::Demo *demo = GuiCimDemoCatalog::find(demoId);
  if (!demo) {
    reportError(QStringLiteral("Unknown CIM demo"),
                QStringLiteral("No built-in CIM demo is named %1.").arg(demoId),
                QStringLiteral("Choose IEEE 9, IEEE 39, or IEEE 118."));
    return false;
  }
  if (m_cimImportInProgress || m_cppImportInProgress || m_cppExportInProgress) {
    appendLog(QStringLiteral("A document import is already in progress."));
    return false;
  }
  importCimFilesAsyncImpl(QVariantList{QVariant::fromValue(QUrl::fromLocalFile(
                              GuiPaths::dataFile(demo->profileFile)))},
                          demoId);
  return true;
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
  m_logs.prepend(message);
  m_logEntries.prepend(QVariantMap{{QStringLiteral("message"), message},
                                   {QStringLiteral("severity"), severity}});
  while (m_logs.size() > 100)
    m_logs.removeLast();
  while (m_logEntries.size() > 100)
    m_logEntries.removeLast();
  emit logsChanged();
}

void GuiController::reportError(const QString &title, const QString &details,
                                const QString &guidance) {
  if (m_writingRecoverySnapshot) {
    appendActivityLog(
        QStringLiteral("Recovery autosave failed: %1").arg(details),
        QStringLiteral("error"));
    return;
  }
  m_errorTitle = title;
  m_errorDetails = details;
  m_errorGuidance = guidance;
  appendActivityLog(QStringLiteral("%1: %2").arg(title, details),
                    QStringLiteral("error"));
  emit errorChanged();
  emit errorRaised();
}

void GuiController::clearError() {
  if (m_errorTitle.isEmpty() && m_errorDetails.isEmpty() &&
      m_errorGuidance.isEmpty())
    return;
  m_errorTitle.clear();
  m_errorDetails.clear();
  m_errorGuidance.clear();
  emit errorChanged();
}
