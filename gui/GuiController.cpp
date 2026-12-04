#include "GuiController.h"
#include "CanvasEventEditor.h"
#include "ComponentGeometry.h"
#include "ComponentModelRegistry.h"
#include "ComponentParameterEditor.h"
#include "DpsimEmt3CaseGenerator.h"
#include "DpsimPowerFlow.h"
#include "GuiCimDemoCatalog.h"
#include "GuiLayoutConfiguration.h"
#include "GuiPaths.h"
#include "GuiPlotRunSnapshots.h"
#include "GuiProjectDocument.h"
#include "GuiSettingsStore.h"
#include "NetworkLibraryStore.h"
#include "SimulationEventSupport.h"

#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QJsonObject>
#include <QMap>
#include <QPointF>
#include <QPointer>
#include <QSaveFile>
#include <QSet>
#include <QSignalBlocker>
#include <QTextStream>
#include <QTimer>
#include <QUndoCommand>
#include <QUuid>
#include <QXmlStreamReader>
#include <QtConcurrent/QtConcurrentRun>

#include <algorithm>
#include <cmath>
#include <exception>
#include <limits>
#include <memory>
#include <utility>

namespace {

QStringList changedSnapshotPaths(const QVariant &before, const QVariant &after,
                                 const QString &path = QString{}) {
  if (before == after)
    return {};
  if (before.metaType().id() == QMetaType::QVariantMap &&
      after.metaType().id() == QMetaType::QVariantMap) {
    const QVariantMap beforeMap = before.toMap();
    const QVariantMap afterMap = after.toMap();
    QSet<QString> keys;
    for (auto it = beforeMap.cbegin(); it != beforeMap.cend(); ++it)
      keys.insert(it.key());
    for (auto it = afterMap.cbegin(); it != afterMap.cend(); ++it)
      keys.insert(it.key());
    QStringList paths;
    for (const QString &key : keys) {
      if (!beforeMap.contains(key) || !afterMap.contains(key))
        return {path + QLatin1Char('.') + key + QStringLiteral("[structure]")};
      paths.append(changedSnapshotPaths(
          beforeMap.value(key), afterMap.value(key),
          path.isEmpty() ? key : path + QLatin1Char('.') + key));
      if (paths.size() > 1)
        return paths;
    }
    return paths;
  }
  if (before.metaType().id() == QMetaType::QVariantList &&
      after.metaType().id() == QMetaType::QVariantList) {
    const QVariantList beforeList = before.toList();
    const QVariantList afterList = after.toList();
    if (beforeList.size() != afterList.size())
      return {path + QStringLiteral("[structure]")};
    QStringList paths;
    for (qsizetype i = 0; i < beforeList.size(); ++i) {
      const QVariantMap item = beforeList[i].toMap();
      const QString id = item.value(QStringLiteral("id")).toString();
      const QString itemPath = path + QLatin1Char('[') +
                               (id.isEmpty() ? QString::number(i) : id) +
                               QLatin1Char(']');
      paths.append(changedSnapshotPaths(beforeList[i], afterList[i], itemPath));
      if (paths.size() > 1)
        return paths;
    }
    return paths;
  }
  return {path};
}

QString undoMergeKey(const QVariantMap &before, const QVariantMap &after) {
  const QStringList paths = changedSnapshotPaths(before, after);
  if (paths.size() != 1 ||
      paths.first().contains(QStringLiteral("[structure]")))
    return {};
  return paths.first();
}

} // namespace

class SnapshotUndoCommand final : public QUndoCommand {
public:
  SnapshotUndoCommand(GuiController *controller, QVariantMap before,
                      QVariantMap after, QString mergeKey, quint64 mergeEpoch)
      : QUndoCommand(mergeKey.isEmpty()
                         ? QStringLiteral("Edit network")
                         : QStringLiteral("Edit %1").arg(mergeKey)),
        m_controller(controller), m_before(std::move(before)),
        m_after(std::move(after)), m_mergeKey(std::move(mergeKey)),
        m_mergeEpoch(mergeEpoch) {
    m_mergeTimer.start();
  }

  int id() const override { return 1; }

  bool mergeWith(const QUndoCommand *command) override {
    const auto *other = dynamic_cast<const SnapshotUndoCommand *>(command);
    if (!other || m_mergeKey.isEmpty() || other->m_mergeKey != m_mergeKey ||
        other->m_controller != m_controller ||
        other->m_mergeEpoch != m_mergeEpoch || m_mergeTimer.elapsed() > 1500)
      return false;
    m_after = other->m_after;
    m_mergeTimer.restart();
    setText(QStringLiteral("Edit %1").arg(m_mergeKey));
    return true;
  }

  void undo() override {
    if (m_controller)
      m_controller->restoreUndoSnapshot(m_before);
  }

  void redo() override {
    if (m_firstRedo) {
      m_firstRedo = false;
      return;
    }
    if (m_controller)
      m_controller->restoreUndoSnapshot(m_after);
  }

private:
  QPointer<GuiController> m_controller;
  QVariantMap m_before;
  QVariantMap m_after;
  QString m_mergeKey;
  quint64 m_mergeEpoch = 0;
  QElapsedTimer m_mergeTimer;
  bool m_firstRedo = true;
};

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

QByteArray GuiController::projectFingerprint() const {
  return GuiProjectDocument::fingerprint(
      m_templateId, m_mode, QJsonObject::fromVariantMap(m_configuration),
      QJsonObject::fromVariantMap(m_workspaceState), m_symbolStyle);
}

void GuiController::updateProjectModified() {
  if (m_initializing)
    return;
  const bool modified = projectFingerprint() != m_savedProjectFingerprint;
  if (modified == m_modified)
    return;
  m_modified = modified;
  emit modifiedChanged();
}

void GuiController::setProjectSaved(const QString &path) {
  setProjectSaved(path, projectFingerprint());
}

void GuiController::setProjectSaved(const QString &path,
                                    const QByteArray &savedFingerprint) {
  const bool pathChanged = m_projectPath != path;
  m_projectPath = path;
  m_savedProjectFingerprint = savedFingerprint;
  updateProjectModified();
  if (pathChanged)
    emit projectPathChanged();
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

QVariantMap GuiController::editorSnapshot() const {
  return {{QStringLiteral("templateId"), m_templateId},
          {QStringLiteral("mode"), m_mode},
          {QStringLiteral("configuration"), m_configuration}};
}

void GuiController::recordUndoSnapshot() {
  if (m_initializing || m_restoringEdit || m_batchEditing)
    return;
  const QVariantMap current = editorSnapshot();
  if (current == m_lastUndoSnapshot)
    return;
  const QVariantMap previous = m_lastUndoSnapshot;
  m_lastUndoSnapshot = current;
  m_undoStack.push(new SnapshotUndoCommand(
      this, previous, current, undoMergeKey(previous, current), m_undoEpoch));
}

void GuiController::restoreUndoSnapshot(const QVariantMap &snapshot) {
  if (snapshot == editorSnapshot())
    return;
  const QString previousMode = m_mode;
  const QString previousTemplate = m_templateId;
  m_restoringEdit = true;
  m_mode = snapshot.value(QStringLiteral("mode")).toString();
  m_templateId = snapshot.value(QStringLiteral("templateId")).toString();
  m_configuration = snapshot.value(QStringLiteral("configuration")).toMap();
  m_lastUndoSnapshot = snapshot;
  invalidateResults();
  if (previousMode != m_mode)
    emit modeChanged();
  if (previousTemplate != m_templateId)
    emit templateChanged();
  emit configurationChanged();
  appendLog(QStringLiteral("Restored an earlier network edit."));
  m_restoringEdit = false;
}

void GuiController::undo() {
  ++m_undoEpoch;
  m_undoStack.undo();
}

void GuiController::redo() {
  ++m_undoEpoch;
  m_undoStack.redo();
}

void GuiController::invalidateResults() {
  ++m_caseRevision;
  if (!m_results.isEmpty()) {
    m_results.clear();
    emit resultsChanged();
  }
  m_status =
      m_running ? QStringLiteral("Case changed · current run will be discarded")
                : QStringLiteral("Case changed · run to refresh results");
  emit statusChanged();
}

void GuiController::setMode(const QString &mode) {
  if (m_mode == mode)
    return;
  m_mode = mode;
  emit modeChanged();
  appendLog(QStringLiteral("Mode selected: %1").arg(mode));
}

void GuiController::setTemplateId(const QString &templateId) {
  if (m_templateId == templateId)
    return;
  if (!m_topologyToRestoreTemplateId.isEmpty() &&
      m_topologyToRestoreTemplateId != templateId) {
    m_topologyToRestoreTemplateId.clear();
    m_topologyToRestore.clear();
  }
  m_templateId = templateId;
  if (templateId == QStringLiteral("ieee9-pf"))
    setMode(QStringLiteral("PF"));
  if (templateId == QStringLiteral("emt3-canvas")) {
    m_configuration.clear();
    m_configuration.insert(QStringLiteral("buses"), QVariantList{});
    m_configuration.insert(QStringLiteral("emt3Components"), QVariantList{});
    m_configuration.insert(QStringLiteral("events"), QVariantList{});
    m_configuration.insert(QStringLiteral("frequencyHz"), 50.0);
    m_configuration.insert(QStringLiteral("timeStepSeconds"), 50e-6);
    m_configuration.insert(QStringLiteral("simulationTimeSeconds"), 0.1);
    m_configuration.insert(QStringLiteral("nominalVoltageV"), 400.0);
    setMode(QStringLiteral("EMT"));
    emit configurationChanged();
    emit templateChanged();
    appendLog(QStringLiteral("Started a blank three-phase EMT case."));
    return;
  }
  for (const QVariant &value : m_adapter.templates()) {
    const QVariantMap entry = value.toMap();
    if (entry.value(QStringLiteral("id")).toString() != templateId)
      continue;
    const QVariantMap initial =
        entry.value(QStringLiteral("initialConfiguration")).toMap();
    if (!initial.isEmpty()) {
      m_configuration = initial;
      m_configuration.insert(QStringLiteral("diagramPositions"), QVariantMap{});
      const QVariantList buses =
          m_configuration.value(QStringLiteral("buses")).toList();
      if (!buses.isEmpty()) {
        const QString firstBus =
            buses.first().toMap().value(QStringLiteral("id")).toString();
        m_configuration.insert(QStringLiteral("plotBus"), firstBus);
      }
      const QVariantList lines =
          m_configuration.value(QStringLiteral("lines")).toList();
      if (!lines.isEmpty())
        m_configuration.insert(
            QStringLiteral("plotLine"),
            lines.first().toMap().value(QStringLiteral("id")));
      emit configurationChanged();
      emit templateChanged();
      appendLog(QStringLiteral("Loaded benchmark network: %1")
                    .arg(entry.value(QStringLiteral("name")).toString()));
      return;
    }
  }
  if (templateId.startsWith(QStringLiteral("cpp-"))) {
    m_configuration.remove(QStringLiteral("genericTopology"));
    // Clear the old example's canvas immediately while the new native
    // topology preview is being prepared asynchronously.
    emit configurationChanged();
    const QVariantMap cachedLayouts =
        m_genericTopologyLayouts.value(templateId);
    if (cachedLayouts.contains(m_topologyLayoutName))
      m_configuration.insert(QStringLiteral("genericTopology"),
                             cachedLayouts.value(m_topologyLayoutName));
    emit templateChanged();
    appendLog(QStringLiteral("C++ executable example selected: %1")
                  .arg(templateId.mid(4)));
    if (cachedLayouts.contains(m_topologyLayoutName)) {
      emit configurationChanged();
    } else {
      QTimer::singleShot(0, this, &GuiController::previewTopology);
    }
    return;
  }
  if (templateId == QStringLiteral("slack-piline-load")) {
    // The application now starts with a blank EMT canvas. Restore the built-in
    // editable two-bus case when the user explicitly selects its template.
    // The constructor's initial configuration also contains IEEE9 layout
    // metadata, which does not belong to this generic network.
    m_configuration = m_ieee9BaseConfiguration;
    m_configuration.remove(QStringLiteral("layoutBuses"));
    m_configuration.remove(QStringLiteral("baseComponents"));
  }
  if (templateId == QStringLiteral("ieee9-pf")) {
    m_configuration = m_ieee9BaseConfiguration;
    m_configuration.insert(QStringLiteral("plotBus"), QStringLiteral("BUS5"));
    m_configuration.insert(QStringLiteral("plotLine"),
                           QStringLiteral("baseLine54"));
    QVariantList layout =
        m_configuration.value(QStringLiteral("layoutBuses")).toList();
    while (layout.size() > 9)
      layout.removeLast();
    m_configuration.insert(QStringLiteral("layoutBuses"), layout);
  } else if (!m_configuration.value(QStringLiteral("plotBus"))
                  .toString()
                  .startsWith(QStringLiteral("bus")))
    m_configuration.insert(QStringLiteral("plotBus"), QStringLiteral("bus2"));
  if (templateId != QStringLiteral("ieee9-pf"))
    m_configuration.insert(QStringLiteral("plotLine"), QStringLiteral("line1"));
  m_configuration.insert(QStringLiteral("extraLoads"), QVariantList{});
  m_configuration.insert(QStringLiteral("extraLines"), QVariantList{});
  m_configuration.insert(QStringLiteral("extraTransformers"), QVariantList{});
  m_configuration.insert(QStringLiteral("extraBuses"), QVariantList{});
  emit configurationChanged();
  emit templateChanged();
  appendLog(QStringLiteral("C++ case template selected: %1").arg(templateId));
}

void GuiController::createNewModel() {
  setProjectSaved(QString{});
  if (m_templateId != QStringLiteral("emt3-canvas")) {
    setTemplateId(QStringLiteral("emt3-canvas"));
    m_undoStack.clear();
    m_lastUndoSnapshot = editorSnapshot();
    return;
  }
  m_configuration.clear();
  m_configuration.insert(QStringLiteral("buses"), QVariantList{});
  m_configuration.insert(QStringLiteral("emt3Components"), QVariantList{});
  m_configuration.insert(QStringLiteral("events"), QVariantList{});
  m_configuration.insert(QStringLiteral("frequencyHz"), 50.0);
  m_configuration.insert(QStringLiteral("timeStepSeconds"), 50e-6);
  m_configuration.insert(QStringLiteral("simulationTimeSeconds"), 0.1);
  m_configuration.insert(QStringLiteral("nominalVoltageV"), 400.0);
  emit configurationChanged();
  m_undoStack.clear();
  m_lastUndoSnapshot = editorSnapshot();
  appendLog(QStringLiteral("Created a new blank three-phase EMT model."));
}

void GuiController::createStarterModel() {
  setProjectSaved(QString{});
  setTemplateId(QStringLiteral("emt3-canvas"));
  setMode(QStringLiteral("EMT"));
  const auto bus = [](const QString &id, const QString &name, double x) {
    return QVariantMap{{QStringLiteral("id"), id},
                       {QStringLiteral("name"), name},
                       {QStringLiteral("x"), x},
                       {QStringLiteral("y"), 0.5}};
  };
  QVariantList components{
      QVariantMap{
          {QStringLiteral("id"), QStringLiteral("voltage-source_1")},
          {QStringLiteral("kind"), QStringLiteral("network-injection")},
          {QStringLiteral("title"), QStringLiteral("Grid source")},
          {QStringLiteral("terminalCount"), 1},
          {QStringLiteral("connections"), QVariantList{QStringLiteral("bus1")}},
          {QStringLiteral("parameters"),
           QVariantMap{{QStringLiteral("voltageV"), 400.0}}},
          {QStringLiteral("x"), 0.2},
          {QStringLiteral("y"), 0.5}},
      QVariantMap{
          {QStringLiteral("id"), QStringLiteral("pi-line_1")},
          {QStringLiteral("kind"), QStringLiteral("pi-line")},
          {QStringLiteral("title"), QStringLiteral("Feeder line")},
          {QStringLiteral("terminalCount"), 2},
          {QStringLiteral("connections"),
           QVariantList{QStringLiteral("bus1"), QStringLiteral("bus2")}},
          {QStringLiteral("parameters"),
           QVariantMap{{QStringLiteral("resistanceOhm"), 0.01},
                       {QStringLiteral("inductanceH"), 0.0001},
                       {QStringLiteral("capacitanceF"), 1e-6}}},
          {QStringLiteral("x"), 0.5},
          {QStringLiteral("y"), 0.5}},
      QVariantMap{
          {QStringLiteral("id"), QStringLiteral("pq-load_1")},
          {QStringLiteral("kind"), QStringLiteral("pq-load")},
          {QStringLiteral("title"), QStringLiteral("PQ load")},
          {QStringLiteral("terminalCount"), 1},
          {QStringLiteral("connections"), QVariantList{QStringLiteral("bus2")}},
          {QStringLiteral("parameters"),
           QVariantMap{{QStringLiteral("activePowerW"), 30000.0},
                       {QStringLiteral("reactivePowerVar"), 10000.0}}},
          {QStringLiteral("x"), 0.8},
          {QStringLiteral("y"), 0.5}}};
  QVariantList buses{
      bus(QStringLiteral("bus1"), QStringLiteral("Source bus"), 0.2),
      bus(QStringLiteral("bus2"), QStringLiteral("Load bus"), 0.8)};
  m_configuration.insert(QStringLiteral("buses"), buses);
  m_configuration.insert(QStringLiteral("emt3Components"), components);
  m_configuration.insert(QStringLiteral("events"), QVariantList{});
  m_configuration.insert(QStringLiteral("timeStepSeconds"), 50e-6);
  m_configuration.insert(QStringLiteral("simulationTimeSeconds"), 0.02);
  m_configuration.insert(QStringLiteral("frequencyHz"), 50.0);
  m_configuration.insert(QStringLiteral("nominalVoltageV"), 400.0);
  m_configuration.insert(QStringLiteral("plotBus"), QStringLiteral("bus2"));
  emit configurationChanged();
  m_undoStack.clear();
  m_lastUndoSnapshot = editorSnapshot();
  appendLog(QStringLiteral("Created a guided EMT starter case: voltage source, "
                           "PiLine, and PQ load with power-flow setpoints."));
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
