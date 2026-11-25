#include "GuiController.h"
#include "DpsimEmt3CaseGenerator.h"
#include "DpsimPowerFlow.h"
#include "GuiPaths.h"
#include "NetworkValidator.h"
#include "SimulationErrorDetails.h"

#include <QBuffer>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QPageSize>
#include <QPainter>
#include <QPair>
#include <QPdfWriter>
#include <QPointF>
#include <QPointer>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QSettings>
#include <QSizeF>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTextStream>
#include <QTimer>
#include <QUndoCommand>
#include <QUuid>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QtConcurrent/QtConcurrentRun>

#include <algorithm>
#include <cmath>
#include <exception>
#include <limits>
#include <memory>
#include <utility>

namespace {
constexpr int CurrentProjectSchemaVersion = 2;
constexpr int FirstProjectSchemaVersion = 1;

bool supportsMechanicalPowerEvent(const QString &kind) {
  static const QSet<QString> supported{
      QStringLiteral("synchronous-generator-transient-stability"),
      QStringLiteral("synchronous-generator-3vbr"),
      QStringLiteral("synchronous-generator-4vbr"),
      QStringLiteral("synchronous-generator-5vbr"),
      QStringLiteral("synchronous-generator-6avbr"),
      QStringLiteral("synchronous-generator-6bvbr"),
      QStringLiteral("synchronous-generator-vbr"),
      QStringLiteral("synchronous-generator-dq-ode"),
      QStringLiteral("synchronous-generator-dq-trapezoidal"),
      QStringLiteral("synchronous-generator-4pcm")};
  return supported.contains(kind);
}

QString validateProjectCollections(const QJsonObject &configuration,
                                   const QJsonObject &workspace,
                                   const QJsonObject &appearance) {
  static const QSet<QString> collectionKeys{
      QStringLiteral("baseComponents"), QStringLiteral("buses"),
      QStringLiteral("emt3Components"), QStringLiteral("events"),
      QStringLiteral("extraBuses"),     QStringLiteral("extraLines"),
      QStringLiteral("extraLoads"),     QStringLiteral("extraTransformers"),
      QStringLiteral("generators"),     QStringLiteral("layoutBuses"),
      QStringLiteral("lines"),          QStringLiteral("loads"),
      QStringLiteral("switches"),       QStringLiteral("transformers")};
  for (const QString &key : collectionKeys) {
    if (!configuration.contains(key))
      continue;
    const QJsonValue value = configuration.value(key);
    if (!value.isArray())
      return QStringLiteral("configuration.%1 must be an array.").arg(key);
    const QJsonArray entries = value.toArray();
    QSet<QString> identifiers;
    for (qsizetype index = 0; index < entries.size(); ++index) {
      const QJsonValue entry = entries.at(index);
      if (!entry.isObject())
        return QStringLiteral("configuration.%1[%2] must be an object.")
            .arg(key)
            .arg(index);
      const QJsonObject object = entry.toObject();
      const QJsonValue idValue = object.value(QStringLiteral("id"));
      if (key != QStringLiteral("events") &&
          (!idValue.isString() || idValue.toString().trimmed().isEmpty()))
        return QStringLiteral("configuration.%1[%2].id must be a non-empty "
                              "string.")
            .arg(key)
            .arg(index);
      if (idValue.isString()) {
        const QString id = idValue.toString().trimmed();
        if (!id.isEmpty() && identifiers.contains(id))
          return QStringLiteral("configuration.%1 contains duplicate id "
                                "'%2'.")
              .arg(key, id);
        if (!id.isEmpty())
          identifiers.insert(id);
      }
    }
  }

  for (const QString &key :
       {QStringLiteral("genericTopology"), QStringLiteral("diagramPositions"),
        QStringLiteral("diagramRoutes")}) {
    if (configuration.contains(key) && !configuration.value(key).isObject())
      return QStringLiteral("configuration.%1 must be an object.").arg(key);
  }

  if (workspace.contains(QStringLiteral("plotRuns"))) {
    const QJsonValue runsValue = workspace.value(QStringLiteral("plotRuns"));
    if (!runsValue.isArray())
      return QStringLiteral("workspace.plotRuns must be an array.");
    const QJsonArray runs = runsValue.toArray();
    for (qsizetype index = 0; index < runs.size(); ++index) {
      if (!runs.at(index).isObject())
        return QStringLiteral("workspace.plotRuns[%1] must be an object.")
            .arg(index);
    }
  }
  if (workspace.contains(QStringLiteral("tiles"))) {
    const QJsonValue tilesValue = workspace.value(QStringLiteral("tiles"));
    if (!tilesValue.isArray())
      return QStringLiteral("workspace.tiles must be an array.");
    const QJsonArray tiles = tilesValue.toArray();
    for (qsizetype index = 0; index < tiles.size(); ++index) {
      if (!tiles.at(index).isObject() && !tiles.at(index).isNull())
        return QStringLiteral("workspace.tiles[%1] must be an object or null.")
            .arg(index);
    }
  }
  if (appearance.contains(QStringLiteral("canvasSymbolStyle"))) {
    const QString style =
        appearance.value(QStringLiteral("canvasSymbolStyle")).toString();
    if (style != QStringLiteral("Rectangle") &&
        style != QStringLiteral("IEC") && style != QStringLiteral("IEEE"))
      return QStringLiteral("appearance.canvasSymbolStyle is unsupported.");
  }
  return {};
}

QStringList modelIdentifiers(const QVariantMap &configuration) {
  QStringList identifiers;
  for (const QString &key :
       {QStringLiteral("emt3Components"), QStringLiteral("buses"),
        QStringLiteral("lines"), QStringLiteral("loads"),
        QStringLiteral("extraLines"), QStringLiteral("extraLoads"),
        QStringLiteral("extraTransformers")}) {
    for (const QVariant &value : configuration.value(key).toList()) {
      const QVariantMap item = value.toMap();
      const QString id = item.value(QStringLiteral("id")).toString();
      if (!id.isEmpty() && !identifiers.contains(id))
        identifiers.push_back(id);
    }
  }
  const QVariantMap topology =
      configuration.value(QStringLiteral("genericTopology")).toMap();
  for (const QString &key :
       {QStringLiteral("buses"), QStringLiteral("components")}) {
    for (const QVariant &value : topology.value(key).toList()) {
      const QString id = value.toMap().value(QStringLiteral("id")).toString();
      if (!id.isEmpty() && !identifiers.contains(id))
        identifiers.push_back(id);
    }
  }
  return identifiers;
}

QString nextId(const QVariantList &entries, const QString &prefix) {
  int candidate = 1;
  for (;;) {
    const QString id = prefix + QString::number(candidate);
    bool exists = false;
    for (const auto &entry : entries)
      if (entry.toMap().value(QStringLiteral("id")).toString() == id) {
        exists = true;
        break;
      }
    if (!exists)
      return id;
    ++candidate;
  }
}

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
  QSettings settings;
  const double storedFontScale =
      settings.value(QStringLiteral("canvas/fontScale"), 1.0).toDouble();
  const double storedBlockScale =
      settings.value(QStringLiteral("canvas/blockScale"), 1.0).toDouble();
  if (std::isfinite(storedFontScale))
    m_canvasFontScale = std::clamp(storedFontScale, 0.75, 1.5);
  if (std::isfinite(storedBlockScale))
    m_blockSizeScale = std::clamp(storedBlockScale, 0.75, 1.5);
  const QString storedSymbolStyle =
      settings.value(QStringLiteral("canvas/symbolStyle"), m_symbolStyle)
          .toString();
  if (storedSymbolStyle == QStringLiteral("Rectangle"))
    m_symbolStyle = storedSymbolStyle;
  else if (storedSymbolStyle == QStringLiteral("IEC") ||
           storedSymbolStyle == QStringLiteral("IEEE"))
    m_symbolStyle = QStringLiteral("IEC");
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
  // Load the default example through the same path used when the user picks
  // it from the case selector. Previously m_templateId already contained
  // "ieee9-pf", so the first selection was treated as a no-op and the UI
  // kept this constructor's placeholder two-bus configuration.
  setTemplateId(QStringLiteral("ieee9-pf"));
  m_initializing = false;
  m_savedProjectFingerprint = projectFingerprint();
  m_lastUndoSnapshot = editorSnapshot();
}

QByteArray GuiController::projectFingerprint() const {
  QJsonObject configuration = QJsonObject::fromVariantMap(m_configuration);
  // Runtime topology snapshots and prebuilt backend payloads are caches rather
  // than edits to the user's model.
  configuration.remove(QStringLiteral("genericTopology"));
  configuration.remove(QStringLiteral("_generatedCppSource"));
  configuration.remove(QStringLiteral("_canvasNetworkConfiguration"));
  configuration.remove(QStringLiteral("_guiTopologyLayout"));
  QJsonObject state{
      {QStringLiteral("schemaVersion"), CurrentProjectSchemaVersion},
      {QStringLiteral("templateId"), m_templateId},
      {QStringLiteral("mode"), m_mode},
      {QStringLiteral("configuration"), configuration},
      {QStringLiteral("workspace"),
       QJsonObject::fromVariantMap(m_workspaceState)},
      {QStringLiteral("appearance"),
       QJsonObject{{QStringLiteral("canvasSymbolStyle"), m_symbolStyle}}}};
  return QJsonDocument(state).toJson(QJsonDocument::Compact);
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
  const bool pathChanged = m_projectPath != path;
  m_projectPath = path;
  m_savedProjectFingerprint = projectFingerprint();
  if (m_modified) {
    m_modified = false;
    emit modifiedChanged();
  }
  if (pathChanged)
    emit projectPathChanged();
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
  if (m_initializing || m_restoringEdit)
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

void GuiController::setCanvasFontScale(double value) {
  if (!std::isfinite(value))
    return;
  const double scale = std::clamp(value, 0.75, 1.5);
  if (std::abs(m_canvasFontScale - scale) < 1e-9)
    return;
  m_canvasFontScale = scale;
  QSettings().setValue(QStringLiteral("canvas/fontScale"), scale);
  emit canvasAppearanceChanged();
}

void GuiController::setBlockSizeScale(double value) {
  if (!std::isfinite(value))
    return;
  const double scale = std::clamp(value, 0.75, 1.5);
  if (std::abs(m_blockSizeScale - scale) < 1e-9)
    return;
  m_blockSizeScale = scale;
  QSettings().setValue(QStringLiteral("canvas/blockScale"), scale);
  emit canvasAppearanceChanged();
}

void GuiController::setSymbolStyle(const QString &style) {
  const QString normalizedStyle =
      style == QStringLiteral("IEEE") ? QStringLiteral("IEC") : style;
  if (normalizedStyle != QStringLiteral("Rectangle") &&
      normalizedStyle != QStringLiteral("IEC"))
    return;
  if (m_symbolStyle == normalizedStyle)
    return;
  m_symbolStyle = normalizedStyle;
  QSettings().setValue(QStringLiteral("canvas/symbolStyle"), normalizedStyle);
  emit canvasAppearanceChanged();
  updateProjectModified();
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
  if (templateId == QStringLiteral("emt3-canvas")) {
    m_configuration.clear();
    m_configuration.insert(QStringLiteral("buses"), QVariantList{});
    m_configuration.insert(QStringLiteral("emt3Components"), QVariantList{});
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
      if (m_configuration.value(QStringLiteral("buses")).toList().size() >=
          39) {
        // Benchmark data ships with a broad circular overview. Give the canvas
        // a readable grid on the very first paint, then refine it with the
        // asynchronous topology-aware layout once the view has settled.
        m_skipRendererForNextLayout = true;
        autoLayout(m_topologyLayoutName, 0.0, 0.0);
      }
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
          {QStringLiteral("kind"), QStringLiteral("voltage-source")},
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

void GuiController::setComponentName(const QString &componentId,
                                     const QString &name) {
  const QString cleanName = name.trimmed();
  if (componentId.isEmpty() || cleanName.isEmpty())
    return;
  QVariantList components =
      m_configuration.value(QStringLiteral("emt3Components")).toList();
  for (QVariant &value : components) {
    QVariantMap component = value.toMap();
    if (component.value(QStringLiteral("id")).toString() != componentId)
      continue;
    if (component.value(QStringLiteral("title")).toString() == cleanName)
      return;
    component.insert(QStringLiteral("title"), cleanName);
    value = component;
    m_configuration.insert(QStringLiteral("emt3Components"), components);
    emit configurationChanged();
    appendLog(QStringLiteral("Renamed %1 to %2.").arg(componentId, cleanName));
    return;
  }
}

void GuiController::previewTopology() {
  if (m_running || m_previewing ||
      !m_templateId.startsWith(QStringLiteral("cpp-")))
    return;
  m_previewing = true;
  emit previewingChanged();
  const QString templateId = m_templateId;
  QVariantMap configuration = m_configuration;
  configuration.insert(QStringLiteral("_guiTopologyLayout"),
                       m_topologyLayoutName);
  configuration.insert(QStringLiteral("_previewOnly"), true);
  appendLog(QStringLiteral("Preparing the native topology preview for %1.")
                .arg(templateId.mid(4)));
  auto *watcher = new QFutureWatcher<QVariantMap>(this);
  connect(
      watcher, &QFutureWatcher<QVariantMap>::finished, this,
      [this, watcher, templateId]() {
        try {
          const QVariantMap preview = watcher->result();
          if (templateId == m_templateId) {
            const QVariantMap topologyLayouts =
                preview.value(QStringLiteral("topologyLayouts")).toMap();
            if (!topologyLayouts.isEmpty())
              m_genericTopologyLayouts.insert(templateId, topologyLayouts);
            QVariantMap topology;
            if (m_topologyToRestoreTemplateId == templateId) {
              topology = m_topologyToRestore;
              m_topologyToRestoreTemplateId.clear();
              m_topologyToRestore.clear();
            }
            if (topology.isEmpty()) {
              topology = topologyLayouts.value(m_topologyLayoutName).toMap();
              if (topology.isEmpty())
                topology = preview.value(QStringLiteral("topology")).toMap();
            }
            if (!topology.value(QStringLiteral("buses")).toList().isEmpty()) {
              m_configuration.insert(QStringLiteral("genericTopology"),
                                     topology);
              emit configurationChanged();
              appendLog(
                  QStringLiteral(
                      "Rendered %1 buses and %2 components as native blocks.")
                      .arg(topology.value(QStringLiteral("buses"))
                               .toList()
                               .size())
                      .arg(topology.value(QStringLiteral("components"))
                               .toList()
                               .size()));
            } else {
              appendLog(QStringLiteral(
                  "This example does not expose a renderable SystemTopology."));
            }
          }
        } catch (const std::exception &error) {
          if (templateId == m_templateId)
            reportError(
                QStringLiteral("Topology preview failed"),
                QString::fromUtf8(error.what()),
                QStringLiteral(
                    "The selected example could not provide a renderable "
                    "topology. You can still try running it as authored."));
        }
        m_previewing = false;
        emit previewingChanged();
        watcher->deleteLater();
        if (templateId != m_templateId &&
            m_templateId.startsWith(QStringLiteral("cpp-")) &&
            !m_genericTopologyLayouts.contains(m_templateId))
          QTimer::singleShot(0, this, &GuiController::previewTopology);
      });
  watcher->setFuture(QtConcurrent::run([this, templateId, configuration]() {
    return m_adapter.run(QStringLiteral("Preview"), templateId, configuration,
                         {});
  }));
}

void GuiController::setGenericTopologyLayout(const QString &layoutName) {
  if (layoutName != QStringLiteral("Quadratic") &&
      layoutName != QStringLiteral("Left to right") &&
      layoutName != QStringLiteral("Top to bottom"))
    return;
  m_topologyLayoutName = layoutName;
  if (!m_templateId.startsWith(QStringLiteral("cpp-")))
    return;
  const QVariantMap layouts = m_genericTopologyLayouts.value(m_templateId);
  const QVariantMap topology = layouts.value(layoutName).toMap();
  if (!topology.value(QStringLiteral("buses")).toList().isEmpty()) {
    m_configuration.insert(QStringLiteral("genericTopology"), topology);
    emit configurationChanged();
    appendLog(
        QStringLiteral("Switched the canvas to the cached %1 topology layout.")
            .arg(layoutName));
    return;
  }
  if (!m_previewing && !m_running)
    previewTopology();
}

void GuiController::setConfigurationValue(const QString &key, double value) {
  if (!std::isfinite(value))
    return;
  if (m_configuration.value(key).toDouble() == value)
    return;
  m_configuration.insert(key, value);
  emit configurationChanged();
  appendLog(
      QStringLiteral("Case parameter changed: %1 = %2").arg(key).arg(value));
}

int GuiController::addCanvasEvent(const QString &type) {
  const QSet<QString> supportedTemplates{
      QStringLiteral("emt3-canvas"), QStringLiteral("ieee9-pf"),
      QStringLiteral("ieee39"),      QStringLiteral("ieee118"),
      QStringLiteral("cim-import"),  QStringLiteral("slack-piline-load")};
  if (!supportedTemplates.contains(m_templateId))
    return -1;
  const bool switchEvent = type == QStringLiteral("switch");
  if (!switchEvent && type != QStringLiteral("load-step") &&
      type != QStringLiteral("setpoint"))
    return -1;
  QVariantList targets;
  QSet<QString> seen;
  QSet<QString> buses;
  for (const QVariant &value :
       m_configuration.value(QStringLiteral("buses")).toList())
    buses.insert(value.toMap().value(QStringLiteral("id")).toString());
  auto appendTarget = [&targets, &seen, &buses, type,
                       this](const QString &id, const QString &kind,
                             const QString &bus, double activePowerW,
                             double ratedPowerVA = 0.0) {
    const bool isSwitch = kind == QStringLiteral("switch") ||
                          kind == QStringLiteral("series-switch");
    const bool isLoad = kind == QStringLiteral("load") ||
                        kind == QStringLiteral("pq-load") ||
                        kind == QStringLiteral("rx-load");
    const bool isSetpointInverter = m_mode == QStringLiteral("EMT") &&
                                    (kind == QStringLiteral("vsi-average-dq") ||
                                     kind == QStringLiteral("ssn-gfm"));
    const bool isSetpointGenerator =
        m_templateId == QStringLiteral("emt3-canvas") &&
        m_mode == QStringLiteral("EMT") && supportsMechanicalPowerEvent(kind);
    const bool typeAllows =
        (type == QStringLiteral("switch") && isSwitch) ||
        (type == QStringLiteral("load-step") && isLoad) ||
        (type == QStringLiteral("setpoint") &&
         (isLoad || isSetpointInverter || isSetpointGenerator));
    if (id.isEmpty() || seen.contains(id) || !typeAllows ||
        (!buses.isEmpty() &&
         ((isLoad || isSwitch || isSetpointInverter || isSetpointGenerator) &&
          bus.isEmpty())) ||
        (!buses.isEmpty() && !bus.isEmpty() && !buses.contains(bus)))
      return;
    seen.insert(id);
    targets.push_back(QVariantMap{
        {QStringLiteral("id"), id},
        {QStringLiteral("kind"),
         isSwitch ? QStringLiteral("switch")
                  : (isSetpointGenerator
                         ? QStringLiteral("generator")
                         : (isSetpointInverter ? QStringLiteral("inverter")
                                               : QStringLiteral("load")))},
        {QStringLiteral("activePowerW"), std::max(0.0, activePowerW)},
        {QStringLiteral("ratedPowerVA"), ratedPowerVA}});
  };
  for (const QVariant &value :
       m_configuration.value(QStringLiteral("baseComponents")).toList()) {
    const QVariantMap component = value.toMap();
    appendTarget(component.value(QStringLiteral("id")).toString(),
                 component.value(QStringLiteral("kind")).toString(),
                 component.value(QStringLiteral("bus")).toString(),
                 component.value(QStringLiteral("activePowerMw")).toDouble() *
                     1e6);
  }
  QStringList loadKeys{QStringLiteral("loads")};
  if (m_templateId == QStringLiteral("ieee9-pf"))
    loadKeys.push_back(QStringLiteral("extraLoads"));
  for (const QString &listKey : loadKeys) {
    for (const QVariant &value : m_configuration.value(listKey).toList()) {
      const QVariantMap component = value.toMap();
      const double activePowerW =
          component
              .value(QStringLiteral("activePowerW"),
                     component.value(QStringLiteral("activePowerMw"), 0.0)
                             .toDouble() *
                         1e6)
              .toDouble() +
          component.value(QStringLiteral("activePowerKw"), 0.0).toDouble() *
              1e3;
      appendTarget(component.value(QStringLiteral("id")).toString(),
                   QStringLiteral("load"),
                   component.value(QStringLiteral("bus")).toString(),
                   activePowerW);
    }
  }
  for (const QVariant &value :
       m_configuration.value(QStringLiteral("switches")).toList()) {
    const QVariantMap component = value.toMap();
    appendTarget(component.value(QStringLiteral("id")).toString(),
                 QStringLiteral("switch"),
                 component.value(QStringLiteral("from")).toString(), 0.0);
  }
  if (type == QStringLiteral("setpoint") && m_mode == QStringLiteral("EMT")) {
    for (const QVariant &value :
         m_configuration.value(QStringLiteral("generators")).toList()) {
      const QVariantMap component = value.toMap();
      if (component.value(QStringLiteral("modelKind")).toString() !=
          QStringLiteral("ssn-gfm"))
        continue;
      const double activePowerW =
          component
              .value(QStringLiteral("activePowerW"),
                     component.value(QStringLiteral("activePowerKw"), 0.0)
                             .toDouble() *
                         1000.0)
              .toDouble();
      const double ratedPowerVA =
          component
              .value(QStringLiteral("ratedPowerVA"),
                     component.value(QStringLiteral("ratedPowerKVA"), 0.0)
                             .toDouble() *
                         1000.0)
              .toDouble();
      appendTarget(component.value(QStringLiteral("id")).toString(),
                   QStringLiteral("ssn-gfm"),
                   component.value(QStringLiteral("bus")).toString(),
                   activePowerW, ratedPowerVA);
    }
  }
  for (const QVariant &value :
       m_configuration.value(QStringLiteral("emt3Components")).toList()) {
    const QVariantMap component = value.toMap();
    const QVariantMap parameters =
        component.value(QStringLiteral("parameters")).toMap();
    QString bus = component
                      .value(QStringLiteral("bus"),
                             component.value(QStringLiteral("busId")))
                      .toString();
    if (bus.isEmpty())
      bus = component.value(QStringLiteral("connections"))
                .toList()
                .value(0)
                .toString();
    appendTarget(
        component.value(QStringLiteral("id")).toString(),
        component.value(QStringLiteral("kind")).toString(), bus,
        parameters.value(QStringLiteral("activePowerW"), 0.0).toDouble(),
        parameters.value(QStringLiteral("ratedApparentPowerVA"), 0.0)
            .toDouble());
  }
  if (targets.isEmpty()) {
    appendLog(
        switchEvent
            ? QStringLiteral(
                  "Add a switch with two bus connections before scheduling a "
                  "switch event.")
            : (type == QStringLiteral("setpoint")
                   ? QStringLiteral(
                         "Connect a load or supported inverter; EMT canvas "
                         "also supports mechanical-power steps on dynamic "
                         "synchronous generators.")
                   : QStringLiteral("Add a load with an existing bus "
                                    "connection before scheduling a load "
                                    "step.")));
    return -1;
  }
  const QVariantMap defaultTarget = targets.first().toMap();
  double defaultSetpoint =
      defaultTarget.value(QStringLiteral("activePowerW")).toDouble() * 1.1;
  if (defaultTarget.value(QStringLiteral("kind")).toString() ==
      QStringLiteral("generator")) {
    const double ratedPower =
        defaultTarget.value(QStringLiteral("ratedPowerVA")).toDouble();
    if (ratedPower > 0.0)
      defaultSetpoint = std::min(defaultSetpoint, ratedPower);
  }
  const double duration =
      m_configuration.value(QStringLiteral("simulationTimeSeconds"), 0.1)
          .toDouble();
  QVariantMap event{
      {QStringLiteral("timeSeconds"), std::min(0.05, duration * 0.5)},
      {QStringLiteral("type"), type},
      {QStringLiteral("target"), defaultTarget.value(QStringLiteral("id"))},
      {QStringLiteral("parameter"), QStringLiteral("activePowerW")},
      {QStringLiteral("value"), defaultSetpoint}};
  if (switchEvent) {
    event.insert(QStringLiteral("parameter"), QStringLiteral("closed"));
    event.insert(QStringLiteral("value"), false);
  }
  QVariantList events =
      m_configuration.value(QStringLiteral("events")).toList();
  events.push_back(event);
  m_configuration.insert(QStringLiteral("events"), events);
  invalidateResults();
  emit configurationChanged();
  appendLog(QStringLiteral("Added a scheduled %1 event at %2 s for %3.")
                .arg(type)
                .arg(event.value(QStringLiteral("timeSeconds")).toDouble())
                .arg(event.value(QStringLiteral("target")).toString()));
  return events.size() - 1;
}

void GuiController::updateCanvasEvent(int index, const QString &key,
                                      const QVariant &value) {
  QVariantList events =
      m_configuration.value(QStringLiteral("events")).toList();
  if (index < 0 || index >= events.size() ||
      !QSet<QString>{QStringLiteral("timeSeconds"), QStringLiteral("target"),
                     QStringLiteral("parameter"), QStringLiteral("value")}
           .contains(key))
    return;
  QVariantMap event = events[index].toMap();
  const QVariant previousValue = event.value(key);
  if (key == QStringLiteral("timeSeconds")) {
    const double time = value.toDouble();
    if (!std::isfinite(time) || time < 0.0)
      return;
    event.insert(key, time);
  } else if (key == QStringLiteral("value") &&
             event.value(QStringLiteral("type")).toString() !=
                 QStringLiteral("switch")) {
    const double numeric = value.toDouble();
    const bool activePower =
        event.value(QStringLiteral("parameter")).toString() ==
        QStringLiteral("activePowerW");
    if (!std::isfinite(numeric) || (activePower && numeric < 0.0))
      return;
    event.insert(key, numeric);
  } else {
    event.insert(key, value);
  }
  if (previousValue == event.value(key))
    return;
  events[index] = event;
  m_configuration.insert(QStringLiteral("events"), events);
  invalidateResults();
  emit configurationChanged();
}

void GuiController::removeCanvasEvent(int index) {
  QVariantList events =
      m_configuration.value(QStringLiteral("events")).toList();
  if (index < 0 || index >= events.size())
    return;
  events.removeAt(index);
  m_configuration.insert(QStringLiteral("events"), events);
  invalidateResults();
  emit configurationChanged();
}

void GuiController::setComponentValue(const QString &kind,
                                      const QString &componentId,
                                      const QString &key, double value) {
  if (!std::isfinite(value))
    return;
  const QVariantList canvasComponents =
      m_configuration.value(QStringLiteral("emt3Components")).toList();
  const bool isCanvasComponent =
      m_templateId == QStringLiteral("emt3-canvas") ||
      std::any_of(canvasComponents.cbegin(), canvasComponents.cend(),
                  [&componentId](const QVariant &entry) {
                    return entry.toMap().value(QStringLiteral("id")) ==
                           componentId;
                  });
  if (isCanvasComponent) {
    const QSet<QString> supportedKeys =
        kind == QStringLiteral("pi-line") ||
                kind == QStringLiteral("ssn-pi-line") ||
                kind == QStringLiteral("ssn-rlc") ||
                kind == QStringLiteral("half-decoupling-line")
            ? QSet<QString>{QStringLiteral("resistanceOhm"),
                            QStringLiteral("inductanceH"),
                            QStringLiteral("capacitanceF")}
        : kind == QStringLiteral("rx-line")
            ? QSet<QString>{QStringLiteral("resistanceOhm"),
                            QStringLiteral("inductanceH")}
        : kind == QStringLiteral("resistor")
            ? QSet<QString>{QStringLiteral("resistanceOhm")}
        : kind == QStringLiteral("series-resistor")
            ? QSet<QString>{QStringLiteral("resistanceOhm")}
        : kind == QStringLiteral("transformer") ||
                kind == QStringLiteral("ssn-transformer")
            ? (kind == QStringLiteral("ssn-transformer")
                   ? QSet<QString>{QStringLiteral("nominalVoltagePrimaryV"),
                                   QStringLiteral("nominalVoltageSecondaryV"),
                                   QStringLiteral("ratedPowerVA"),
                                   QStringLiteral("ratioAbs"),
                                   QStringLiteral("phaseShiftRad"),
                                   QStringLiteral("resistanceOhm"),
                                   QStringLiteral("inductanceH"),
                                   QStringLiteral("noLoadCurrentPu"),
                                   QStringLiteral("noLoadLossPu")}
                   : QSet<QString>{QStringLiteral("nominalVoltagePrimaryV"),
                                   QStringLiteral("nominalVoltageSecondaryV"),
                                   QStringLiteral("ratedPowerVA"),
                                   QStringLiteral("ratioAbs"),
                                   QStringLiteral("phaseShiftRad"),
                                   QStringLiteral("resistanceOhm"),
                                   QStringLiteral("inductanceH")})
        : kind == QStringLiteral("inductor")
            ? QSet<QString>{QStringLiteral("inductanceH")}
        : kind == QStringLiteral("piecewise-linear-inductor")
            ? QSet<QString>{QStringLiteral("inductanceH"),
                            QStringLiteral("kneeCurrentA"),
                            QStringLiteral("saturationCurrentA"),
                            QStringLiteral("saturationInductanceH")}
        : kind == QStringLiteral("ssn-inductor")
            ? QSet<QString>{QStringLiteral("inductanceH")}
        : kind == QStringLiteral("ssn-capacitor")
            ? QSet<QString>{QStringLiteral("capacitanceF")}
        : kind == QStringLiteral("capacitor")
            ? QSet<QString>{QStringLiteral("capacitanceF")}
        : kind == QStringLiteral("shunt")
            ? QSet<QString>{QStringLiteral("conductanceS"),
                            QStringLiteral("susceptanceS")}
        : kind == QStringLiteral("series-switch") ||
                kind == QStringLiteral("switch")
            ? QSet<QString>{QStringLiteral("openResistanceOhm"),
                            QStringLiteral("closedResistanceOhm"),
                            QStringLiteral("closed")}
        : kind == QStringLiteral("synchronous-generator-ideal")
            ? QSet<QString>{QStringLiteral("ratedApparentPowerVA"),
                            QStringLiteral("activePowerW"),
                            QStringLiteral("voltageV")}
        : kind == QStringLiteral("synchronous-generator-transient-stability")
            ? QSet<QString>{QStringLiteral("ratedApparentPowerVA"),
                            QStringLiteral("activePowerW"),
                            QStringLiteral("voltageV"),
                            QStringLiteral("inertiaSeconds"),
                            QStringLiteral("resistancePu"),
                            QStringLiteral("transientReactancePu"),
                            QStringLiteral("dampingPu")}
        : kind.startsWith(QStringLiteral("synchronous-generator-")) &&
                (kind.endsWith(QStringLiteral("vbr")) ||
                 kind == QStringLiteral("synchronous-generator-4pcm") ||
                 kind ==
                     QStringLiteral("synchronous-generator-dq-trapezoidal") ||
                 kind == QStringLiteral("synchronous-generator-dq-ode"))
            ? ((kind ==
                    QStringLiteral("synchronous-generator-dq-trapezoidal") ||
                kind == QStringLiteral("synchronous-generator-dq-ode") ||
                kind == QStringLiteral("synchronous-generator-vbr"))
                   ? QSet<QString>{QStringLiteral("ratedApparentPowerVA"),
                                   QStringLiteral("activePowerW"),
                                   QStringLiteral("voltageV"),
                                   QStringLiteral("inertiaSeconds"),
                                   QStringLiteral("xdPu"),
                                   QStringLiteral("xqPu"),
                                   QStringLiteral("xdTransientPu"),
                                   QStringLiteral("xqTransientPu"),
                                   QStringLiteral("td0TransientSeconds"),
                                   QStringLiteral("tq0TransientSeconds"),
                                   QStringLiteral("xdSubtransientPu"),
                                   QStringLiteral("xqSubtransientPu"),
                                   QStringLiteral("td0SubtransientSeconds"),
                                   QStringLiteral("tq0SubtransientSeconds"),
                                   QStringLiteral("poleNumber"),
                                   QStringLiteral("nominalFieldCurrentA"),
                                   QStringLiteral("statorResistancePu"),
                                   QStringLiteral("leakageInductancePu")}
                   : QSet<QString>{QStringLiteral("ratedApparentPowerVA"),
                                   QStringLiteral("activePowerW"),
                                   QStringLiteral("voltageV"),
                                   QStringLiteral("inertiaSeconds"),
                                   QStringLiteral("xdPu"),
                                   QStringLiteral("xqPu"),
                                   QStringLiteral("x0Pu"),
                                   QStringLiteral("xdTransientPu"),
                                   QStringLiteral("xqTransientPu"),
                                   QStringLiteral("td0TransientSeconds"),
                                   QStringLiteral("tq0TransientSeconds"),
                                   QStringLiteral("xdSubtransientPu"),
                                   QStringLiteral("xqSubtransientPu"),
                                   QStringLiteral("td0SubtransientSeconds"),
                                   QStringLiteral("tq0SubtransientSeconds"),
                                   QStringLiteral("dampingPu")})
        : kind == QStringLiteral("ssn-gfm")
            ? QSet<QString>{QStringLiteral("ratedApparentPowerVA"),
                            QStringLiteral("activePowerW"),
                            QStringLiteral("voltageV"),
                            QStringLiteral("virtualInertia"),
                            QStringLiteral("dampingCoefficient"),
                            QStringLiteral("voltageDroopGain"),
                            QStringLiteral("reactiveIntegralGain"),
                            QStringLiteral("reactivePowerDroopGain"),
                            QStringLiteral("reactiveDroopCutoffHz")}
        : kind == QStringLiteral("vsi-state-space")
            ? QSet<QString>{QStringLiteral("activePowerW"),
                            QStringLiteral("reactivePowerVar"),
                            QStringLiteral("filterInductanceH"),
                            QStringLiteral("filterCapacitanceF"),
                            QStringLiteral("filterResistanceOhm"),
                            QStringLiteral("couplingResistanceOhm")}
        : kind == QStringLiteral("ssn-induction-motor")
            ? QSet<QString>{QStringLiteral("activePowerW"),
                            QStringLiteral("reactivePowerVar"),
                            QStringLiteral("polePairs"),
                            QStringLiteral("statorResistanceOhm"),
                            QStringLiteral("rotorResistanceOhm"),
                            QStringLiteral("statorInductanceH"),
                            QStringLiteral("rotorInductanceH"),
                            QStringLiteral("mutualInductanceH"),
                            QStringLiteral("rotorInertiaKgM2"),
                            QStringLiteral("mechanicalDampingNmS")}
        : kind == QStringLiteral("vsi-voltage-control-vco")
            ? QSet<QString>{QStringLiteral("ratedApparentPowerVA"),
                            QStringLiteral("activePowerW"),
                            QStringLiteral("voltageV"),
                            QStringLiteral("filterInductanceH"),
                            QStringLiteral("filterCapacitanceF"),
                            QStringLiteral("filterResistanceOhm"),
                            QStringLiteral("couplingResistanceOhm")}
        : kind == QStringLiteral("ssn-synchronous-generator")
            ? QSet<QString>{QStringLiteral("ratedApparentPowerVA"),
                            QStringLiteral("activePowerW"),
                            QStringLiteral("voltageV"),
                            QStringLiteral("inertiaSeconds"),
                            QStringLiteral("resistancePu"),
                            QStringLiteral("xdTransientPu"),
                            QStringLiteral("xqTransientPu"),
                            QStringLiteral("xdPu"),
                            QStringLiteral("xqPu"),
                            QStringLiteral("td0TransientSeconds"),
                            QStringLiteral("tq0TransientSeconds"),
                            QStringLiteral("dampingPu")}
        : kind == QStringLiteral("pq-load") ||
                kind == QStringLiteral("rx-load") ||
                kind == QStringLiteral("gfl") ||
                kind == QStringLiteral("ssn-gfl") ||
                kind == QStringLiteral("ssn-gfl-split") ||
                kind == QStringLiteral("vsi-average-dq") ||
                kind == QStringLiteral("current-source") ||
                kind == QStringLiteral("controlled-current-source") ||
                kind == QStringLiteral("ssn-impedance-load")
            ? QSet<QString>{QStringLiteral("activePowerW"),
                            QStringLiteral("reactivePowerVar")}
        : kind == QStringLiteral("network-injection") ||
                kind == QStringLiteral("voltage-source") ||
                kind == QStringLiteral("controlled-voltage-source") ||
                kind == QStringLiteral("voltage-source-norton")
            ? (kind == QStringLiteral("voltage-source-norton")
                   ? QSet<QString>{QStringLiteral("voltageV"),
                                   QStringLiteral("resistanceOhm")}
                   : QSet<QString>{QStringLiteral("voltageV")})
            : QSet<QString>{};
    bool hasEditableNativeParameter = false;
    for (const QVariant &entry : canvasComponents) {
      const QVariantMap component = entry.toMap();
      if (component.value(QStringLiteral("id")).toString() != componentId)
        continue;
      const QVariant parameter =
          component.value(QStringLiteral("parameters")).toMap().value(key);
      hasEditableNativeParameter =
          parameter.isValid() && parameter.metaType().id() != QMetaType::Bool &&
          parameter.canConvert<double>();
      break;
    }
    if ((!supportedKeys.contains(key) && !hasEditableNativeParameter) ||
        value > 1e12 ||
        (key != QStringLiteral("susceptanceS") && value < 0.0) || value < -1e12)
      return;
    QVariantList components =
        m_configuration.value(QStringLiteral("emt3Components")).toList();
    for (QVariant &entry : components) {
      QVariantMap component = entry.toMap();
      if (component.value(QStringLiteral("id")).toString() != componentId)
        continue;
      QVariantMap parameters =
          component.value(QStringLiteral("parameters")).toMap();
      const QVariant currentValue = parameters.value(key);
      if ((key == QStringLiteral("closed") &&
           currentValue.toBool() == (value != 0.0)) ||
          (key != QStringLiteral("closed") && currentValue.isValid() &&
           currentValue.toDouble() == value))
        return;
      if (key == QStringLiteral("closed"))
        parameters.insert(key, value != 0.0);
      else {
        parameters.insert(key, value);
        if ((kind == QStringLiteral("transformer") ||
             kind == QStringLiteral("ssn-transformer")) &&
            (key == QStringLiteral("nominalVoltagePrimaryV") ||
             key == QStringLiteral("nominalVoltageSecondaryV"))) {
          const double primary =
              parameters.value(QStringLiteral("nominalVoltagePrimaryV"), 0.0)
                  .toDouble();
          const double secondary =
              parameters.value(QStringLiteral("nominalVoltageSecondaryV"), 0.0)
                  .toDouble();
          if (primary > 0.0 && secondary > 0.0)
            parameters.insert(QStringLiteral("ratioAbs"), primary / secondary);
        }
      }
      component.insert(QStringLiteral("parameters"), parameters);
      entry = component;
      m_configuration.insert(QStringLiteral("emt3Components"), components);
      emit configurationChanged();
      appendLog(QStringLiteral("Updated %1 on %2.").arg(key, componentId));
      return;
    }
    return;
  }
  if (kind == QStringLiteral("source") &&
      m_templateId != QStringLiteral("ieee9-pf")) {
    const QSet<QString> supportedKeys = {QStringLiteral("activePowerKw"),
                                         QStringLiteral("voltageV"),
                                         QStringLiteral("ratedPowerKVA")};
    if (!supportedKeys.contains(key) || value < 0.0 || value > 1e12 ||
        (key != QStringLiteral("activePowerKw") && value <= 0.0))
      return;
    QVariantList generators =
        m_configuration.value(QStringLiteral("generators")).toList();
    for (QVariant &entry : generators) {
      QVariantMap generator = entry.toMap();
      if (generator.value(QStringLiteral("id")).toString() != componentId)
        continue;
      if (generator.contains(key) && generator.value(key).toDouble() == value)
        return;
      generator.insert(key, value);
      entry = generator;
      m_configuration.insert(QStringLiteral("generators"), generators);
      emit configurationChanged();
      appendLog(
          QStringLiteral(
              "Updated %1 on generator %2; run the case to refresh results.")
              .arg(key, componentId));
      return;
    }
    return;
  }
  if (m_templateId == QStringLiteral("ieee9-pf")) {
    QVariantList baseComponents =
        m_configuration.value(QStringLiteral("baseComponents")).toList();
    for (QVariant &entry : baseComponents) {
      QVariantMap component = entry.toMap();
      if (component.value(QStringLiteral("id")).toString() != componentId)
        continue;
      const QString componentKind =
          component.value(QStringLiteral("kind")).toString();
      const QSet<QString> supported =
          componentKind == QStringLiteral("load")
              ? QSet<QString>{QStringLiteral("activePowerMw"),
                              QStringLiteral("reactivePowerMvar")}
          : componentKind == QStringLiteral("line")
              ? QSet<QString>{QStringLiteral("resistanceOhm"),
                              QStringLiteral("inductanceH"),
                              QStringLiteral("capacitanceF"),
                              QStringLiteral("conductanceS")}
          : componentKind == QStringLiteral("transformer")
              ? QSet<QString>{QStringLiteral("nominalVoltagePrimaryV"),
                              QStringLiteral("nominalVoltageSecondaryV"),
                              QStringLiteral("ratioAbs"),
                              QStringLiteral("resistanceOhm"),
                              QStringLiteral("inductanceH")}
          : componentKind == QStringLiteral("source")
              ? QSet<QString>{QStringLiteral("activePowerKw"),
                              QStringLiteral("voltageV"),
                              QStringLiteral("ratedPowerKVA")}
              : QSet<QString>{};
      if (componentKind == QStringLiteral("source") &&
          key == QStringLiteral("activePowerKw") &&
          component.value(QStringLiteral("busType")).toString() ==
              QStringLiteral("Slack"))
        return;
      if (!supported.contains(key) || value < 0.0 || value > 1e12 ||
          ((key.contains(QStringLiteral("Voltage")) ||
            key == QStringLiteral("voltageV") ||
            key == QStringLiteral("inductanceH") ||
            key == QStringLiteral("resistanceOhm") ||
            key == QStringLiteral("ratioAbs")) &&
           value <= 0.0))
        return;
      if (component.contains(key) && component.value(key).toDouble() == value)
        return;
      component.insert(key, value);
      if (componentKind == QStringLiteral("transformer") &&
          (key == QStringLiteral("nominalVoltagePrimaryV") ||
           key == QStringLiteral("nominalVoltageSecondaryV"))) {
        const double primary =
            component.value(QStringLiteral("nominalVoltagePrimaryV"))
                .toDouble();
        const double secondary =
            component.value(QStringLiteral("nominalVoltageSecondaryV"))
                .toDouble();
        if (primary > 0.0 && secondary > 0.0)
          component.insert(QStringLiteral("ratioAbs"), primary / secondary);
      }
      entry = component;
      m_configuration.insert(QStringLiteral("baseComponents"), baseComponents);
      emit configurationChanged();
      appendLog(
          QStringLiteral("Updated %1 on %2; run the case to refresh results.")
              .arg(key, componentId));
      return;
    }
  }
  const bool ieee9 = m_templateId == QStringLiteral("ieee9-pf");
  const bool isLoad = kind == QStringLiteral("load");
  const bool isLine = kind == QStringLiteral("line");
  const bool isTransformer = kind == QStringLiteral("transformer");
  if ((isLoad && key != QStringLiteral("activePowerMw") &&
       key != QStringLiteral("reactivePowerMvar") &&
       key != QStringLiteral("activePowerKw") &&
       key != QStringLiteral("reactivePowerKvar")) ||
      (isLine && key != QStringLiteral("resistanceOhm") &&
       key != QStringLiteral("inductanceH") &&
       key != QStringLiteral("capacitanceF")) ||
      (isTransformer && (!ieee9 || (key != QStringLiteral("resistanceOhm") &&
                                    key != QStringLiteral("inductanceH")))) ||
      (!isLoad && !isLine && !isTransformer))
    return;
  if (isLoad) {
    const bool active = key == QStringLiteral("activePowerMw") ||
                        key == QStringLiteral("activePowerKw");
    if (value < 0.0 || value > (active ? (ieee9 ? 100000.0 : 100000000.0)
                                       : (ieee9 ? 100000.0 : 100000000.0)))
      return;
  } else if ((isLine && key != QStringLiteral("capacitanceF") &&
              value <= 0.0) ||
             (isLine && key == QStringLiteral("capacitanceF") && value < 0.0) ||
             (isTransformer && value < 0.0) || value > 1000.0) {
    return;
  }
  const QString listKey =
      isLoad ? (ieee9 ? QStringLiteral("extraLoads") : QStringLiteral("loads"))
             : (isTransformer ? QStringLiteral("extraTransformers")
                              : (ieee9 ? QStringLiteral("extraLines")
                                       : QStringLiteral("lines")));
  QVariantList items = m_configuration.value(listKey).toList();
  for (QVariant &entry : items) {
    QVariantMap item = entry.toMap();
    if (item.value(QStringLiteral("id")).toString() != componentId)
      continue;
    if (item.contains(key) && item.value(key).toDouble() == value)
      return;
    item.insert(key, value);
    entry = item;
    m_configuration.insert(listKey, items);
    emit configurationChanged();
    appendLog(QStringLiteral("Updated %1 on %2.").arg(key, componentId));
    return;
  }
}

void GuiController::setConfigurationString(const QString &key,
                                           const QString &value) {
  if (m_configuration.value(key).toString() == value)
    return;
  m_configuration.insert(key, value);
  emit configurationChanged();
}

void GuiController::addBus() {
  QVariantList buses = m_configuration.value(QStringLiteral("buses")).toList();
  if (buses.size() >= 20)
    return;
  const int index = buses.size() + 1;
  const QString id = nextId(buses, QStringLiteral("bus"));
  const double angle =
      2.0 * 3.14159265358979323846 * (index - 1) / std::max(3, index);
  const double x = 0.5 + 0.34 * std::cos(angle),
               y = 0.5 + 0.34 * std::sin(angle);
  buses.push_back(QVariantMap{{"id", id},
                              {"name", QStringLiteral("Bus %1").arg(index)},
                              {"x", x},
                              {"y", y}});
  m_configuration.insert(QStringLiteral("buses"), buses);
  const QString previousBus =
      buses[index - 2].toMap().value(QStringLiteral("id")).toString();
  addLine(previousBus, id);
  emit configurationChanged();
  appendLog(QStringLiteral("Added %1 and connected it with a PiLine.")
                .arg(QStringLiteral("Bus %1").arg(index)));
}

void GuiController::removeBus(const QString &busId) {
  if (m_templateId == QStringLiteral("emt3-canvas")) {
    QVariantList buses =
        m_configuration.value(QStringLiteral("buses")).toList();
    for (qsizetype i = 0; i < buses.size(); ++i)
      if (buses[i].toMap().value(QStringLiteral("id")).toString() == busId) {
        buses.removeAt(i);
        m_configuration.insert(QStringLiteral("buses"), buses);
        QVariantList components =
            m_configuration.value(QStringLiteral("emt3Components")).toList();
        for (QVariant &value : components) {
          QVariantMap component = value.toMap();
          QVariantList connections =
              component.value(QStringLiteral("connections")).toList();
          for (QVariant &connection : connections)
            if (connection.toString() == busId)
              connection = QString{};
          component.insert(QStringLiteral("connections"), connections);
          value = component;
        }
        m_configuration.insert(QStringLiteral("emt3Components"), components);
        emit configurationChanged();
        appendLog(QStringLiteral("Removed bus %1 and cleared its connections.")
                      .arg(busId));
        return;
      }
    return;
  }
  if (m_templateId == QStringLiteral("ieee9-pf")) {
    QVariantList extraBuses =
        m_configuration.value(QStringLiteral("extraBuses")).toList();
    QVariantList remaining;
    for (const QVariant &value : extraBuses)
      if (value.toMap().value(QStringLiteral("id")).toString() != busId)
        remaining.push_back(value);
    if (remaining.size() == extraBuses.size())
      return;
    if (busId !=
        extraBuses.last().toMap().value(QStringLiteral("id")).toString()) {
      appendLog(QStringLiteral(
          "Remove added buses from the highest bus number down."));
      return;
    }
    QVariantList layout =
        m_configuration.value(QStringLiteral("layoutBuses")).toList();
    QVariantList remainingLayout;
    for (const QVariant &value : layout)
      if (value.toMap().value(QStringLiteral("id")).toString() != busId)
        remainingLayout.push_back(value);
    m_configuration.insert(QStringLiteral("extraBuses"), remaining);
    m_configuration.insert(QStringLiteral("layoutBuses"), remainingLayout);
    for (const QString &key :
         {QStringLiteral("extraLines"), QStringLiteral("extraTransformers")}) {
      QVariantList kept;
      for (const QVariant &value : m_configuration.value(key).toList()) {
        const QVariantMap item = value.toMap();
        if (item.value(QStringLiteral("from")).toString() != busId &&
            item.value(QStringLiteral("to")).toString() != busId)
          kept.push_back(value);
      }
      m_configuration.insert(key, kept);
    }
    QVariantList loads;
    for (const QVariant &value :
         m_configuration.value(QStringLiteral("extraLoads")).toList())
      if (value.toMap().value(QStringLiteral("bus")).toString() != busId)
        loads.push_back(value);
    m_configuration.insert(QStringLiteral("extraLoads"), loads);
    if (m_configuration.value(QStringLiteral("plotBus")).toString() == busId)
      m_configuration.insert(QStringLiteral("plotBus"), QStringLiteral("BUS5"));
    emit configurationChanged();
    appendLog(QStringLiteral("Removed the added bus and its attached blocks."));
    return;
  }
  if (busId == m_configuration.value(QStringLiteral("sourceBus")).toString())
    return;
  QVariantList buses = m_configuration.value(QStringLiteral("buses")).toList();
  if (buses.size() <= 2)
    return;
  QVariantList remainingBuses;
  for (const auto &value : buses)
    if (value.toMap().value(QStringLiteral("id")).toString() != busId)
      remainingBuses.push_back(value);
  if (remainingBuses.size() == buses.size())
    return;
  m_configuration.insert(QStringLiteral("buses"), remainingBuses);
  QVariantList lines;
  for (const auto &value :
       m_configuration.value(QStringLiteral("lines")).toList()) {
    const auto line = value.toMap();
    if (line.value(QStringLiteral("from")).toString() != busId &&
        line.value(QStringLiteral("to")).toString() != busId)
      lines.push_back(value);
  }
  m_configuration.insert(QStringLiteral("lines"), lines);
  QVariantList loads;
  for (const auto &value :
       m_configuration.value(QStringLiteral("loads")).toList())
    if (value.toMap().value(QStringLiteral("bus")).toString() != busId)
      loads.push_back(value);
  m_configuration.insert(QStringLiteral("loads"), loads);
  const auto activeBus =
      m_configuration.value(QStringLiteral("plotBus")).toString();
  if (activeBus == busId)
    m_configuration.insert(
        QStringLiteral("plotBus"),
        remainingBuses.last().toMap().value(QStringLiteral("id")));
  emit configurationChanged();
  appendLog(QStringLiteral("Removed bus and its attached lines and loads."));
}

void GuiController::moveBus(const QString &busId, double x, double y) {
  if (!std::isfinite(x) || !std::isfinite(y))
    return;
  if (m_templateId.startsWith(QStringLiteral("cpp-"))) {
    QVariantMap topology =
        m_configuration.value(QStringLiteral("genericTopology")).toMap();
    QVariantList buses = topology.value(QStringLiteral("buses")).toList();
    for (QVariant &value : buses) {
      QVariantMap bus = value.toMap();
      if (bus.value(QStringLiteral("id")).toString() != busId)
        continue;
      bus.insert(QStringLiteral("x"), std::clamp(x, 0.06, 0.94));
      bus.insert(QStringLiteral("y"), std::clamp(y, 0.08, 0.92));
      value = bus;
      topology.insert(QStringLiteral("buses"), buses);
      topology.insert(QStringLiteral("routes"), QVariantMap{});
      m_configuration.insert(QStringLiteral("genericTopology"), topology);
      emit configurationChanged();
      return;
    }
    return;
  }
  if (m_templateId == QStringLiteral("emt3-canvas")) {
    QVariantList buses =
        m_configuration.value(QStringLiteral("buses")).toList();
    const double newX = std::clamp(x, 0.06, 0.94);
    const double newY = std::clamp(y, 0.08, 0.92);
    for (QVariant &value : buses) {
      QVariantMap bus = value.toMap();
      if (bus.value(QStringLiteral("id")).toString() != busId)
        continue;
      bus.insert(QStringLiteral("x"), newX);
      bus.insert(QStringLiteral("y"), newY);
      value = bus;
      m_configuration.insert(QStringLiteral("buses"), buses);
      emit configurationChanged();
      return;
    }
    return;
  }
  const QString key = m_templateId == QStringLiteral("ieee9-pf")
                          ? QStringLiteral("layoutBuses")
                          : QStringLiteral("buses");
  QVariantList buses = m_configuration.value(key).toList();
  QPointF delta;
  QPointF oldBusPosition;
  for (QVariant &value : buses) {
    QVariantMap bus = value.toMap();
    if (bus.value(QStringLiteral("id")).toString() != busId)
      continue;
    const double oldX = bus.value(QStringLiteral("x")).toDouble();
    const double oldY = bus.value(QStringLiteral("y")).toDouble();
    oldBusPosition = QPointF(oldX, oldY);
    const double newX = std::clamp(x, 0.06, 0.94);
    const double newY = std::clamp(y, 0.08, 0.92);
    delta = QPointF(newX - oldX, newY - oldY);
    bus.insert(QStringLiteral("x"), newX);
    bus.insert(QStringLiteral("y"), newY);
    value = bus;
    break;
  }

  if (delta.isNull())
    return;

  m_configuration.insert(key, buses);
  QVariantMap positions =
      m_configuration.value(QStringLiteral("diagramPositions")).toMap();
  const bool ieee9 = m_templateId == QStringLiteral("ieee9-pf");

  auto configuredBusPosition = [&](const QString &id) {
    for (const QVariant &value : buses) {
      const QVariantMap bus = value.toMap();
      if (bus.value(QStringLiteral("id")).toString() == id)
        return QPointF(bus.value(QStringLiteral("x")).toDouble(),
                       bus.value(QStringLiteral("y")).toDouble());
    }
    return QPointF(0.5, 0.5);
  };

  auto blockPosition = [&](const QVariantMap &block, const QString &id,
                           const QString &from, const QString &to) {
    if (block.contains(QStringLiteral("x")) &&
        block.contains(QStringLiteral("y")))
      return QPointF(block.value(QStringLiteral("x")).toDouble(),
                     block.value(QStringLiteral("y")).toDouble());
    if (positions.contains(id)) {
      const QVariantMap saved = positions.value(id).toMap();
      return QPointF(saved.value(QStringLiteral("x")).toDouble(),
                     saved.value(QStringLiteral("y")).toDouble());
    }
    const QPointF fromPoint =
        from == busId ? oldBusPosition : configuredBusPosition(from);
    const QPointF toPoint =
        to == busId ? oldBusPosition : configuredBusPosition(to);
    return (fromPoint + toPoint) / 2.0;
  };

  // Keep built-in two-terminal blocks near the center of their connected
  // buses. Moving both ends over time moves the block by the midpoint delta.
  if (ieee9) {
    const QMap<QString, QPair<QString, QString>> baseEdges{
        {"baseLine54", {"BUS5", "BUS4"}},
        {"baseLine64", {"BUS6", "BUS4"}},
        {"baseLine75", {"BUS7", "BUS5"}},
        {"baseLine96", {"BUS9", "BUS6"}},
        {"baseLine78", {"BUS7", "BUS8"}},
        {"baseLine89", {"BUS8", "BUS9"}},
        {"baseTransformer14", {"BUS1", "BUS4"}},
        {"baseTransformer27", {"BUS2", "BUS7"}},
        {"baseTransformer39", {"BUS3", "BUS9"}}};
    const QMap<QString, QPointF> defaultPositions{
        {"baseLine54", {0.34, 0.50}},
        {"baseLine64", {0.53, 0.39}},
        {"baseLine75", {0.34, 0.67}},
        {"baseLine96", {0.83, 0.67}},
        {"baseLine78", {0.34, 0.82}},
        {"baseLine89", {0.67, 0.82}},
        {"baseTransformer14", {0.17, 0.34}},
        {"baseTransformer27", {0.39, 0.37}},
        {"baseTransformer39", {0.83, 0.34}}};
    for (auto it = baseEdges.cbegin(); it != baseEdges.cend(); ++it) {
      if (it.value().first != busId && it.value().second != busId)
        continue;
      QPointF current = defaultPositions.value(it.key());
      if (positions.contains(it.key())) {
        const QVariantMap saved = positions.value(it.key()).toMap();
        current = {saved.value(QStringLiteral("x")).toDouble(),
                   saved.value(QStringLiteral("y")).toDouble()};
      }
      current += delta / 2.0;
      positions.insert(
          it.key(),
          QVariantMap{
              {QStringLiteral("x"), std::clamp(current.x(), 0.05, 0.95)},
              {QStringLiteral("y"), std::clamp(current.y(), 0.08, 0.92)}});
    }
  }

  // Move user-created lines and transformers by half the bus displacement.
  // That keeps a branch block between its endpoints while leaving its other
  // endpoint connected to the stationary bus.
  for (const QString &itemsKey :
       ieee9 ? QStringList{QStringLiteral("extraLines"),
                           QStringLiteral("extraTransformers")}
             : QStringList{QStringLiteral("lines"),
                           QStringLiteral("transformers")}) {
    QVariantList items = m_configuration.value(itemsKey).toList();
    bool changed = false;
    for (QVariant &value : items) {
      QVariantMap item = value.toMap();
      const QString from = item.value(QStringLiteral("from")).toString();
      const QString to = item.value(QStringLiteral("to")).toString();
      if (from != busId && to != busId)
        continue;
      const QString id = item.value(QStringLiteral("id")).toString();
      QPointF current = blockPosition(item, id, from, to) + delta / 2.0;
      item.insert(QStringLiteral("x"), std::clamp(current.x(), 0.05, 0.95));
      item.insert(QStringLiteral("y"), std::clamp(current.y(), 0.08, 0.92));
      value = item;
      changed = true;
    }
    if (changed)
      m_configuration.insert(itemsKey, items);
  }

  // Single-terminal loads and sources stay beside their attached bus. They
  // remain independently draggable after the bus has been moved.
  for (const QString &itemsKey : ieee9
                                     ? QStringList{QStringLiteral("extraLoads")}
                                     : QStringList{QStringLiteral("loads")}) {
    QVariantList items = m_configuration.value(itemsKey).toList();
    bool changed = false;
    for (QVariant &value : items) {
      QVariantMap item = value.toMap();
      if (item.value(QStringLiteral("bus")).toString() != busId)
        continue;
      QPointF current;
      if (item.contains(QStringLiteral("x")) &&
          item.contains(QStringLiteral("y"))) {
        current = {item.value(QStringLiteral("x")).toDouble(),
                   item.value(QStringLiteral("y")).toDouble()};
      } else {
        const QPointF oldDefault = oldBusPosition;
        current = {
            std::clamp(oldDefault.x() + (oldDefault.x() > 0.5 ? 0.11 : -0.11),
                       0.07, 0.93),
            oldDefault.y()};
      }
      current += delta;
      item.insert(QStringLiteral("x"), std::clamp(current.x(), 0.05, 0.95));
      item.insert(QStringLiteral("y"), std::clamp(current.y(), 0.08, 0.92));
      value = item;
      changed = true;
    }
    if (changed)
      m_configuration.insert(itemsKey, items);
  }

  const QString sourceId =
      ieee9 ? (busId == QStringLiteral("BUS1")
                   ? QStringLiteral("baseGenerator1")
                   : (busId == QStringLiteral("BUS2")
                          ? QStringLiteral("baseGenerator2")
                          : (busId == QStringLiteral("BUS3")
                                 ? QStringLiteral("baseGenerator3")
                                 : QString())))
            : (busId == m_configuration.value(QStringLiteral("sourceBus"))
                            .toString()
                   ? QStringLiteral("source")
                   : QString());
  if (!sourceId.isEmpty()) {
    QPointF sourcePosition;
    if (positions.contains(sourceId)) {
      const QVariantMap saved = positions.value(sourceId).toMap();
      sourcePosition = {saved.value(QStringLiteral("x")).toDouble(),
                        saved.value(QStringLiteral("y")).toDouble()};
    } else {
      sourcePosition =
          ieee9 ? QPointF(oldBusPosition.x(), oldBusPosition.y() - 0.14)
                : QPointF(std::max(0.06, oldBusPosition.x() - 0.17),
                          oldBusPosition.y() - 0.08);
    }
    positions.insert(
        sourceId,
        QVariantMap{{QStringLiteral("x"),
                     std::clamp(sourcePosition.x() + delta.x(), 0.05, 0.95)},
                    {QStringLiteral("y"),
                     std::clamp(sourcePosition.y() + delta.y(), 0.08, 0.92)}});
    m_configuration.insert(QStringLiteral("diagramPositions"), positions);
  }

  if (ieee9) {
    const QMap<QString, QPair<QString, QPointF>> baseLoads{
        {"baseLoad5", {"BUS5", {0.63, 0.50}}},
        {"baseLoad6", {"BUS6", {0.96, 0.50}}},
        {"baseLoad8", {"BUS8", {0.50, 0.94}}}};
    for (auto it = baseLoads.cbegin(); it != baseLoads.cend(); ++it) {
      if (it.value().first != busId)
        continue;
      QPointF current = it.value().second;
      if (positions.contains(it.key())) {
        const QVariantMap saved = positions.value(it.key()).toMap();
        current = {saved.value(QStringLiteral("x")).toDouble(),
                   saved.value(QStringLiteral("y")).toDouble()};
      }
      current += delta;
      positions.insert(
          it.key(),
          QVariantMap{
              {QStringLiteral("x"), std::clamp(current.x(), 0.05, 0.95)},
              {QStringLiteral("y"), std::clamp(current.y(), 0.08, 0.92)}});
    }
    m_configuration.insert(QStringLiteral("diagramPositions"), positions);
  }
  m_configuration.insert(QStringLiteral("diagramRoutes"), QVariantMap{});
  emit configurationChanged();
}

void GuiController::addLine(const QString &fromBus, const QString &toBus) {
  if (fromBus.isEmpty() || toBus.isEmpty() || fromBus == toBus)
    return;
  if (m_templateId == QStringLiteral("ieee9-pf")) {
    auto busNumber = [](const QString &id) {
      if (!id.startsWith(QStringLiteral("BUS"), Qt::CaseInsensitive))
        return 0;
      bool ok = false;
      const int n = id.mid(3).toInt(&ok);
      return ok ? n : 0;
    };
    const int from = busNumber(fromBus), to = busNumber(toBus);
    const int maxBus =
        9 + m_configuration.value(QStringLiteral("extraBuses")).toList().size();
    if (from < 4 || from > maxBus || to < 4 || to > maxBus)
      return;
    QVariantList lines =
        m_configuration.value(QStringLiteral("extraLines")).toList();
    if (lines.size() >= 32)
      return;
    const QString id = nextId(lines, QStringLiteral("extraLine"));
    lines.push_back(QVariantMap{{"id", id},
                                {"from", fromBus},
                                {"to", toBus},
                                {"resistanceOhm", 0.05},
                                {"inductanceH", 0.1},
                                {"capacitanceF", 0.1e-6}});
    m_configuration.insert(QStringLiteral("extraLines"), lines);
    emit configurationChanged();
    appendLog(QStringLiteral("Added IEEE 9-bus PiLine %1 between %2 and %3.")
                  .arg(id, fromBus, toBus));
    return;
  }
  const auto buses = m_configuration.value(QStringLiteral("buses")).toList();
  bool hasFrom = false, hasTo = false;
  for (const auto &bus : buses) {
    const QString id = bus.toMap().value(QStringLiteral("id")).toString();
    hasFrom = hasFrom || id == fromBus;
    hasTo = hasTo || id == toBus;
  }
  if (!hasFrom || !hasTo)
    return;
  QVariantList lines = m_configuration.value(QStringLiteral("lines")).toList();
  if (lines.size() >= 32)
    return;
  const QString id = nextId(lines, QStringLiteral("line"));
  lines.push_back(
      QVariantMap{{"id", id},
                  {"from", fromBus},
                  {"to", toBus},
                  {"resistanceOhm",
                   m_configuration.value(QStringLiteral("lineResistance"), 0.05)
                       .toDouble()}});
  m_configuration.insert(QStringLiteral("lines"), lines);
  emit configurationChanged();
  appendLog(
      QStringLiteral("Added PiLine %1 from %2 to %3.").arg(id, fromBus, toBus));
}

void GuiController::removeLine(const QString &lineId) {
  if (m_templateId == QStringLiteral("ieee9-pf")) {
    QVariantList lines,
        oldLines = m_configuration.value(QStringLiteral("extraLines")).toList();
    for (const auto &line : oldLines)
      if (line.toMap().value(QStringLiteral("id")).toString() != lineId)
        lines.push_back(line);
    if (lines.size() == oldLines.size())
      return;
    m_configuration.insert(QStringLiteral("extraLines"), lines);
    emit configurationChanged();
    appendLog(QStringLiteral("Removed IEEE 9-bus PiLine %1.").arg(lineId));
    return;
  }
  QVariantList lines,
      oldLines = m_configuration.value(QStringLiteral("lines")).toList();
  for (const auto &line : oldLines)
    if (line.toMap().value(QStringLiteral("id")).toString() != lineId)
      lines.push_back(line);
  if (lines.size() == oldLines.size())
    return;
  m_configuration.insert(QStringLiteral("lines"), lines);
  emit configurationChanged();
  appendLog(QStringLiteral("Removed PiLine %1.").arg(lineId));
}

void GuiController::addTransformer(const QString &fromBus,
                                   const QString &toBus) {
  if (m_templateId == QStringLiteral("ieee9-pf")) {
    if (fromBus == toBus)
      return;
    const int maxBus =
        9 + m_configuration.value(QStringLiteral("extraBuses")).toList().size();
    auto validBus = [maxBus](const QString &id) {
      if (!id.startsWith(QStringLiteral("BUS"), Qt::CaseInsensitive))
        return false;
      bool ok = false;
      const int n = id.mid(3).toInt(&ok);
      return ok && n >= 1 && n <= maxBus;
    };
    if (!validBus(fromBus) || !validBus(toBus))
      return;
    QVariantList transformers =
        m_configuration.value(QStringLiteral("extraTransformers")).toList();
    if (transformers.size() >= 16)
      return;
    const QString id = nextId(transformers, QStringLiteral("extraTransformer"));
    transformers.push_back(QVariantMap{{"id", id},
                                       {"from", fromBus},
                                       {"to", toBus},
                                       {"resistanceOhm", 0.0},
                                       {"inductanceH", 0.0808}});
    m_configuration.insert(QStringLiteral("extraTransformers"), transformers);
    emit configurationChanged();
    appendLog(
        QStringLiteral("Added IEEE 9-bus transformer %1 between %2 and %3.")
            .arg(id, fromBus, toBus));
  }
}

void GuiController::removeTransformer(const QString &transformerId) {
  if (m_templateId != QStringLiteral("ieee9-pf"))
    return;
  QVariantList transformers,
      old = m_configuration.value(QStringLiteral("extraTransformers")).toList();
  for (const auto &transformer : old)
    if (transformer.toMap().value(QStringLiteral("id")).toString() !=
        transformerId)
      transformers.push_back(transformer);
  if (transformers.size() == old.size())
    return;
  m_configuration.insert(QStringLiteral("extraTransformers"), transformers);
  emit configurationChanged();
  appendLog(
      QStringLiteral("Removed IEEE 9-bus transformer %1.").arg(transformerId));
}

void GuiController::addLoad(const QString &busId) {
  if (m_templateId == QStringLiteral("ieee9-pf")) {
    bool found = false;
    for (const QVariant &value :
         m_configuration.value(QStringLiteral("layoutBuses")).toList())
      found = found ||
              value.toMap().value(QStringLiteral("id")).toString() == busId;
    if (!found)
      return;
    QVariantList loads =
        m_configuration.value(QStringLiteral("extraLoads")).toList();
    if (loads.size() >= 32)
      return;
    const QString id = nextId(loads, QStringLiteral("extraLoad"));
    loads.push_back(QVariantMap{{"id", id},
                                {"bus", busId},
                                {"activePowerMw", 10.0},
                                {"reactivePowerMvar", 5.0}});
    m_configuration.insert(QStringLiteral("extraLoads"), loads);
    emit configurationChanged();
    appendLog(QStringLiteral("Added PQ load %1 at %2 to the IEEE 9-bus case.")
                  .arg(id, busId));
    return;
  }
  bool found = false;
  for (const auto &bus :
       m_configuration.value(QStringLiteral("buses")).toList())
    found =
        found || bus.toMap().value(QStringLiteral("id")).toString() == busId;
  if (!found)
    return;
  QVariantList loads = m_configuration.value(QStringLiteral("loads")).toList();
  if (loads.size() >= 32)
    return;
  const QString id = nextId(loads, QStringLiteral("load"));
  loads.push_back(QVariantMap{
      {"id", id},
      {"bus", busId},
      {"activePowerKw",
       m_configuration.value(QStringLiteral("loadActiveKw"), 100.0).toDouble()},
      {"reactivePowerKvar",
       m_configuration.value(QStringLiteral("loadReactiveKvar"), 50.0)
           .toDouble()}});
  m_configuration.insert(QStringLiteral("loads"), loads);
  emit configurationChanged();
  appendLog(QStringLiteral("Added PQ load %1 at %2.").arg(id, busId));
}

void GuiController::removeLoad(const QString &loadId) {
  if (m_templateId == QStringLiteral("ieee9-pf")) {
    QVariantList loads,
        oldLoads = m_configuration.value(QStringLiteral("extraLoads")).toList();
    for (const auto &load : oldLoads)
      if (load.toMap().value(QStringLiteral("id")).toString() != loadId)
        loads.push_back(load);
    if (loads.size() == oldLoads.size())
      return;
    m_configuration.insert(QStringLiteral("extraLoads"), loads);
    emit configurationChanged();
    appendLog(QStringLiteral("Removed IEEE 9-bus PQ load %1.").arg(loadId));
    return;
  }
  QVariantList loads,
      oldLoads = m_configuration.value(QStringLiteral("loads")).toList();
  for (const auto &load : oldLoads)
    if (load.toMap().value(QStringLiteral("id")).toString() != loadId)
      loads.push_back(load);
  if (loads.size() == oldLoads.size())
    return;
  m_configuration.insert(QStringLiteral("loads"), loads);
  emit configurationChanged();
  appendLog(QStringLiteral("Removed PQ load %1.").arg(loadId));
}

QString GuiController::createComponent(const QString &kind, double x,
                                       double y) {
  if (!std::isfinite(x) || !std::isfinite(y))
    return {};
  const bool ieee9 = m_templateId == QStringLiteral("ieee9-pf");
  if (kind == QStringLiteral("bus")) {
    const QString busKey =
        ieee9 ? QStringLiteral("layoutBuses") : QStringLiteral("buses");
    QVariantList buses = m_configuration.value(busKey).toList();
    const int busLimit = (m_templateId == QStringLiteral("ieee39") ||
                          m_templateId == QStringLiteral("ieee118") ||
                          m_templateId == QStringLiteral("cim-import"))
                             ? 200
                             : 20;
    if (buses.size() >= busLimit) {
      appendLog(
          QStringLiteral("This case supports up to %1 buses.").arg(busLimit));
      return {};
    }
    const QString id = ieee9 ? QStringLiteral("BUS%1").arg(buses.size() + 1)
                             : nextId(buses, QStringLiteral("bus"));
    const int number = buses.size() + 1;
    QVariantMap bus{{"id", id},
                    {"name", QStringLiteral("Bus %1").arg(number)},
                    {"x", std::clamp(x, 0.05, 0.95)},
                    {"y", std::clamp(y, 0.08, 0.92)}};
    if (!ieee9) {
      double nominalVoltageV =
          m_configuration.contains(QStringLiteral("nominalVoltageV"))
              ? m_configuration.value(QStringLiteral("nominalVoltageV"))
                    .toDouble()
              : m_configuration.value(QStringLiteral("sourceVoltageKv"), 230.0)
                        .toDouble() *
                    1000.0;
      double nearestDistance = std::numeric_limits<double>::infinity();
      for (const QVariant &existingValue : std::as_const(buses)) {
        const QVariantMap existing = existingValue.toMap();
        const double dx = existing.value(QStringLiteral("x")).toDouble() - x;
        const double dy = existing.value(QStringLiteral("y")).toDouble() - y;
        const double distance = dx * dx + dy * dy;
        if (distance < nearestDistance) {
          nearestDistance = distance;
          nominalVoltageV =
              existing.value(QStringLiteral("nominalVoltageV"), nominalVoltageV)
                  .toDouble();
        }
      }
      bus.insert(QStringLiteral("nominalVoltageV"), nominalVoltageV);
    }
    buses.push_back(bus);
    m_configuration.insert(busKey, buses);
    if (ieee9) {
      QVariantList electricalBuses =
          m_configuration.value(QStringLiteral("extraBuses")).toList();
      electricalBuses.push_back(
          QVariantMap{{"id", id}, {"baseVoltageKv", 230.0}});
      m_configuration.insert(QStringLiteral("extraBuses"), electricalBuses);
    }
    emit configurationChanged();
    appendLog(QStringLiteral("Dropped a bus block onto the diagram."));
    return id;
  }
  const bool benchmarkTemplate = m_templateId == QStringLiteral("ieee9-pf") ||
                                 m_templateId == QStringLiteral("ieee39") ||
                                 m_templateId == QStringLiteral("ieee118") ||
                                 m_templateId == QStringLiteral("cim-import");
  if (m_templateId == QStringLiteral("emt3-canvas") || benchmarkTemplate) {
    double defaultNominalVoltageV =
        m_configuration
            .value(QStringLiteral("nominalVoltageV"),
                   m_configuration.value(QStringLiteral("sourceVoltageKv"), 0.4)
                           .toDouble() *
                       1000.0)
            .toDouble();
    if (ieee9) {
      for (const QVariant &value :
           m_configuration.value(QStringLiteral("baseComponents")).toList()) {
        const QVariantMap component = value.toMap();
        if (component.value(QStringLiteral("kind")).toString() ==
            QStringLiteral("source")) {
          defaultNominalVoltageV =
              component
                  .value(QStringLiteral("voltageV"), defaultNominalVoltageV)
                  .toDouble();
          break;
        }
      }
    }
    QVariantMap descriptor;
    for (const QVariant &value : emt3ComponentCatalog()) {
      const QVariantMap candidate = value.toMap();
      if (candidate.value(QStringLiteral("kind")).toString() == kind) {
        descriptor = candidate;
        break;
      }
    }
    if (descriptor.isEmpty()) {
      appendLog(
          QStringLiteral("That component is not in the component library."));
      return {};
    }
    QVariantList components =
        m_configuration.value(QStringLiteral("emt3Components")).toList();
    if (components.size() >= 128) {
      appendLog(QStringLiteral("A canvas case supports up to 128 components."));
      return {};
    }
    const QString id = nextId(components, kind + QLatin1Char('_'));
    QVariantList connections;
    const int terminalCount =
        descriptor.value(QStringLiteral("terminalCount")).toInt();
    for (int port = 0; port < terminalCount; ++port)
      connections.push_back(QString{});
    QVariantMap parameters;
    if (kind == QStringLiteral("network-injection") ||
        kind == QStringLiteral("voltage-source") ||
        kind == QStringLiteral("controlled-voltage-source") ||
        kind == QStringLiteral("voltage-source-norton")) {
      parameters = {{"voltageV", defaultNominalVoltageV}};
      if (kind == QStringLiteral("voltage-source-norton"))
        parameters.insert(QStringLiteral("resistanceOhm"), 0.1);
    } else if (kind == QStringLiteral("pi-line") ||
               kind == QStringLiteral("ssn-pi-line"))
      parameters = {{"resistanceOhm", 0.01},
                    {"inductanceH", 0.1e-3},
                    {"capacitanceF", 1e-6}};
    else if (kind == QStringLiteral("half-decoupling-line"))
      parameters = {{"resistanceOhm", 0.5},
                    {"inductanceH", 0.01},
                    {"capacitanceF", 1e-4}};
    else if (kind == QStringLiteral("transformer") ||
             kind == QStringLiteral("ssn-transformer"))
      parameters = {{"nominalVoltagePrimaryV", defaultNominalVoltageV},
                    {"nominalVoltageSecondaryV", defaultNominalVoltageV},
                    {"ratedPowerVA", 100000.0},
                    {"ratioAbs", 1.0},
                    {"phaseShiftRad", 0.0},
                    {"resistanceOhm", 0.01},
                    {"inductanceH", 0.1e-3}};
    if (kind == QStringLiteral("ssn-transformer")) {
      parameters.insert(QStringLiteral("noLoadCurrentPu"), 0.01);
      parameters.insert(QStringLiteral("noLoadLossPu"), 0.001);
    } else if (kind == QStringLiteral("rx-line"))
      parameters = {{"resistanceOhm", 0.01}, {"inductanceH", 0.1e-3}};
    else if (kind == QStringLiteral("resistor"))
      parameters = {{"resistanceOhm", 10.0}};
    else if (kind == QStringLiteral("series-resistor"))
      parameters = {{"resistanceOhm", 10.0}};
    else if (kind == QStringLiteral("inductor"))
      parameters = {{"inductanceH", 0.01}};
    else if (kind == QStringLiteral("piecewise-linear-inductor"))
      parameters = {{"inductanceH", 0.01},
                    {"kneeCurrentA", 100.0},
                    {"saturationCurrentA", 200.0},
                    {"saturationInductanceH", 0.001}};
    else if (kind == QStringLiteral("ssn-inductor"))
      parameters = {{"inductanceH", 0.5}};
    else if (kind == QStringLiteral("ssn-capacitor"))
      parameters = {{"capacitanceF", 10e-6}};
    else if (kind == QStringLiteral("ssn-rlc"))
      parameters = {{"resistanceOhm", 0.01},
                    {"inductanceH", 0.01},
                    {"capacitanceF", 10e-6}};
    else if (kind == QStringLiteral("capacitor"))
      parameters = {{"capacitanceF", 1e-6}};
    else if (kind == QStringLiteral("shunt"))
      parameters = {{"conductanceS", 1e-6}, {"susceptanceS", 0.0}};
    else if (kind == QStringLiteral("series-switch") ||
             kind == QStringLiteral("switch"))
      parameters = {{"openResistanceOhm", 1e6},
                    {"closedResistanceOhm", 1e-3},
                    {"closed", true}};
    else if (kind == QStringLiteral("synchronous-generator-ideal"))
      parameters = {{"ratedApparentPowerVA", 100000.0},
                    {"activePowerW", 30000.0},
                    {"voltageV", defaultNominalVoltageV}};
    else if (kind ==
             QStringLiteral("synchronous-generator-transient-stability"))
      parameters = {{"ratedApparentPowerVA", 100000.0},
                    {"activePowerW", 30000.0},
                    {"voltageV", defaultNominalVoltageV},
                    {"inertiaSeconds", 3.5},
                    {"resistancePu", 0.003},
                    {"transientReactancePu", 0.3},
                    {"dampingPu", 1.0}};
    else if (kind == QStringLiteral("ssn-induction-motor"))
      parameters = {{"activePowerW", 2818.25588286459},
                    {"reactivePowerVar", 3282.7396512536484},
                    {"polePairs", 2},
                    {"statorResistanceOhm", 2.0},
                    {"rotorResistanceOhm", 1.5},
                    {"statorInductanceH", 0.16},
                    {"rotorInductanceH", 0.16},
                    {"mutualInductanceH", 0.15},
                    {"rotorInertiaKgM2", 0.05},
                    {"mechanicalDampingNmS", 0.003183098861837907}};
    else if (kind == QStringLiteral("ssn-gfm"))
      parameters = {{"ratedApparentPowerVA", 100000.0},
                    {"activePowerW", 30000.0},
                    {"voltageV", defaultNominalVoltageV},
                    {"virtualInertia", 0.2},
                    {"dampingCoefficient", 25.0},
                    {"voltageDroopGain", 1.0 / 15.0},
                    {"reactiveIntegralGain", 0.3},
                    {"reactivePowerDroopGain", 1.0 / 15.0},
                    {"reactiveDroopCutoffHz", 10.0}};
    else if (kind == QStringLiteral("synchronous-generator-dq-trapezoidal") ||
             kind == QStringLiteral("synchronous-generator-dq-ode") ||
             kind == QStringLiteral("synchronous-generator-vbr"))
      parameters = {{"ratedApparentPowerVA", 100000.0},
                    {"activePowerW", 30000.0},
                    {"voltageV", defaultNominalVoltageV},
                    {"inertiaSeconds", 3.7},
                    {"xdPu", 1.8099},
                    {"xqPu", 1.7600},
                    {"xdTransientPu", 0.2999},
                    {"xqTransientPu", 0.6500},
                    {"xdSubtransientPu", 0.2299},
                    {"xqSubtransientPu", 0.2500},
                    {"td0TransientSeconds", 8.0669},
                    {"tq0TransientSeconds", 0.9991},
                    {"td0SubtransientSeconds", 0.0300},
                    {"tq0SubtransientSeconds", 0.0700},
                    {"poleNumber", 2},
                    {"nominalFieldCurrentA", 1300.0},
                    {"statorResistancePu", 0.003},
                    {"leakageInductancePu", 0.15}};
    else if (kind.startsWith(QStringLiteral("synchronous-generator-")) ||
             kind == QStringLiteral("ssn-synchronous-generator"))
      parameters = {{"ratedApparentPowerVA", 100000.0},
                    {"activePowerW", 30000.0},
                    {"voltageV", defaultNominalVoltageV},
                    {"inertiaSeconds", 3.5},
                    {"xdPu", 1.8},
                    {"xqPu", 1.7},
                    {"x0Pu", 0.1},
                    {"xdTransientPu", 0.3},
                    {"xqTransientPu", 0.55},
                    {"td0TransientSeconds", 8.0},
                    {"tq0TransientSeconds", 0.4},
                    {"xdSubtransientPu", 0.2},
                    {"xqSubtransientPu", 0.2},
                    {"td0SubtransientSeconds", 0.03},
                    {"tq0SubtransientSeconds", 0.05},
                    {"dampingPu", 0.0}};
    else if (kind == QStringLiteral("vsi-average-dq") ||
             kind == QStringLiteral("gfl") ||
             kind == QStringLiteral("ssn-gfl") ||
             kind == QStringLiteral("ssn-gfl-split"))
      parameters = {{"activePowerW", 10000.0}, {"reactivePowerVar", 5000.0}};
    else if (kind == QStringLiteral("vsi-state-space"))
      parameters = {
          {"activePowerW", 10000.0},    {"reactivePowerVar", 5000.0},
          {"filterInductanceH", 2e-3},  {"filterCapacitanceF", 10e-6},
          {"filterResistanceOhm", 0.2}, {"couplingResistanceOhm", 0.2}};
    else if (kind == QStringLiteral("vsi-voltage-control-vco"))
      parameters = {{"ratedApparentPowerVA", 100000.0},
                    {"activePowerW", 10000.0},
                    {"voltageV", defaultNominalVoltageV},
                    {"filterInductanceH", 100e-6},
                    {"filterCapacitanceF", 2.5e-3},
                    {"filterResistanceOhm", 2.07e-3},
                    {"couplingResistanceOhm", 10e-6}};
    else if (kind == QStringLiteral("pq-load") ||
             kind == QStringLiteral("rx-load") ||
             kind == QStringLiteral("current-source") ||
             kind == QStringLiteral("controlled-current-source") ||
             kind == QStringLiteral("ssn-impedance-load") ||
             kind == QStringLiteral("vsi-average-dq"))
      parameters = {{"activePowerW", 30000.0}, {"reactivePowerVar", 15000.0}};
    QVariantMap component{{"id", id},
                          {"kind", kind},
                          {"title", descriptor.value(QStringLiteral("title"))},
                          {"terminalCount", terminalCount},
                          {"connections", connections},
                          {"parameters", parameters},
                          {"x", std::clamp(x, 0.05, 0.95)},
                          {"y", std::clamp(y, 0.08, 0.92)}};
    components.push_back(component);
    m_configuration.insert(QStringLiteral("emt3Components"), components);
    emit configurationChanged();
    appendLog(QStringLiteral("Dropped %1 onto the canvas.")
                  .arg(descriptor.value(QStringLiteral("title")).toString()));
    return id;
  }
  QString key, prefix;
  QVariantMap item;
  if (kind == QStringLiteral("load")) {
    key = ieee9 ? QStringLiteral("extraLoads") : QStringLiteral("loads");
    prefix = ieee9 ? QStringLiteral("extraLoad") : QStringLiteral("load");
    item = {{"bus", ""}};
    if (ieee9) {
      item.insert(QStringLiteral("activePowerMw"), 10.0);
      item.insert(QStringLiteral("reactivePowerMvar"), 5.0);
    } else {
      item.insert(QStringLiteral("activePowerKw"),
                  m_configuration.value(QStringLiteral("loadActiveKw"), 100.0)
                      .toDouble());
      item.insert(
          QStringLiteral("reactivePowerKvar"),
          m_configuration.value(QStringLiteral("loadReactiveKvar"), 50.0)
              .toDouble());
    }
  } else if (kind == QStringLiteral("line")) {
    key = ieee9 ? QStringLiteral("extraLines") : QStringLiteral("lines");
    prefix = ieee9 ? QStringLiteral("extraLine") : QStringLiteral("line");
    item = {{"from", ""},
            {"to", ""},
            {"resistanceOhm",
             ieee9
                 ? 0.05
                 : m_configuration.value(QStringLiteral("lineResistance"), 0.05)
                       .toDouble()},
            {"inductanceH", 0.1},
            {"capacitanceF", 0.1e-6}};
  } else if (kind == QStringLiteral("transformer") && ieee9) {
    key = QStringLiteral("extraTransformers");
    prefix = QStringLiteral("extraTransformer");
    item = {{"from", ""},
            {"to", ""},
            {"resistanceOhm", 0.0},
            {"inductanceH", 0.0808}};
  } else {
    appendLog(QStringLiteral("That component is not available in this case."));
    return {};
  }

  QVariantList items = m_configuration.value(key).toList();
  const int limit = kind == QStringLiteral("transformer") ? 16 : 32;
  if (items.size() >= limit) {
    appendLog(QStringLiteral("The case has reached its component limit."));
    return {};
  }
  const QString id = nextId(items, prefix);
  item.insert(QStringLiteral("id"), id);
  item.insert(QStringLiteral("x"), std::clamp(x, 0.05, 0.95));
  item.insert(QStringLiteral("y"), std::clamp(y, 0.08, 0.92));
  items.push_back(item);
  m_configuration.insert(key, items);
  m_configuration.insert(QStringLiteral("diagramRoutes"), QVariantMap{});
  emit configurationChanged();
  appendLog(QStringLiteral("Dropped a %1 block onto the diagram.").arg(kind));
  return id;
}

void GuiController::connectComponent(const QString &kind,
                                     const QString &componentId,
                                     const QString &busId, int port,
                                     int busPort) {
  const bool ieee9 = m_templateId == QStringLiteral("ieee9-pf");
  const QVariantList buses =
      ieee9 ? m_configuration.value(QStringLiteral("layoutBuses")).toList()
            : m_configuration.value(QStringLiteral("buses")).toList();
  bool busExists = false;
  for (const QVariant &value : buses)
    busExists = busExists ||
                value.toMap().value(QStringLiteral("id")).toString() == busId;
  if (!busExists) {
    appendLog(QStringLiteral("Connect to a bus on the diagram."));
    return;
  }

  const QVariantList canvasComponents =
      m_configuration.value(QStringLiteral("emt3Components")).toList();
  const bool isCanvasComponent =
      m_templateId == QStringLiteral("emt3-canvas") ||
      std::any_of(canvasComponents.cbegin(), canvasComponents.cend(),
                  [&componentId](const QVariant &value) {
                    return value.toMap().value(QStringLiteral("id")) ==
                           componentId;
                  });
  if (isCanvasComponent) {
    QVariantList components =
        m_configuration.value(QStringLiteral("emt3Components")).toList();
    for (QVariant &value : components) {
      QVariantMap component = value.toMap();
      if (component.value(QStringLiteral("id")).toString() != componentId ||
          component.value(QStringLiteral("kind")).toString() != kind)
        continue;
      QVariantList connections =
          component.value(QStringLiteral("connections")).toList();
      if (port < 0 || port >= connections.size()) {
        appendLog(QStringLiteral("That component port is not available."));
        return;
      }
      for (int other = 0; other < connections.size(); ++other) {
        if (other != port && connections[other].toString() == busId) {
          appendLog(QStringLiteral(
              "A component cannot connect both ends to the same bus."));
          return;
        }
      }
      connections[port] = busId;
      if (m_templateId != QStringLiteral("emt3-canvas")) {
        double connectedVoltage = 0.0;
        for (const QVariant &busValue : buses) {
          const QVariantMap bus = busValue.toMap();
          if (bus.value(QStringLiteral("id")).toString() == busId) {
            connectedVoltage =
                bus.value(QStringLiteral("nominalVoltageV")).toDouble();
            break;
          }
        }
        if (connectedVoltage <= 0.0 && ieee9) {
          for (const QVariant &baseValue :
               m_configuration.value(QStringLiteral("baseComponents"))
                   .toList()) {
            const QVariantMap base = baseValue.toMap();
            if (base.value(QStringLiteral("kind")).toString() ==
                QStringLiteral("source")) {
              if (base.value(QStringLiteral("bus")).toString() == busId)
                connectedVoltage =
                    base.value(QStringLiteral("voltageV")).toDouble();
            } else if (base.value(QStringLiteral("kind")).toString() ==
                       QStringLiteral("transformer")) {
              if (base.value(QStringLiteral("from")).toString() == busId)
                connectedVoltage =
                    base.value(QStringLiteral("nominalVoltagePrimaryV"))
                        .toDouble();
              else if (base.value(QStringLiteral("to")).toString() == busId)
                connectedVoltage =
                    base.value(QStringLiteral("nominalVoltageSecondaryV"))
                        .toDouble();
            }
          }
          for (const QVariant &extraValue :
               m_configuration.value(QStringLiteral("extraBuses")).toList()) {
            const QVariantMap extra = extraValue.toMap();
            if (extra.value(QStringLiteral("id")).toString() == busId)
              connectedVoltage =
                  extra.value(QStringLiteral("baseVoltageKv"), 230.0)
                      .toDouble() *
                  1000.0;
          }
          if (connectedVoltage <= 0.0)
            connectedVoltage = 230000.0;
        }
        QVariantMap parameters =
            component.value(QStringLiteral("parameters")).toMap();
        if (connectedVoltage > 0.0) {
          const bool generator =
              kind.startsWith(QStringLiteral("synchronous-generator-")) ||
              kind == QStringLiteral("ssn-synchronous-generator") ||
              kind == QStringLiteral("ssn-gfm") ||
              kind == QStringLiteral("vsi-voltage-control-vco") ||
              kind == QStringLiteral("network-injection") ||
              kind == QStringLiteral("voltage-source") ||
              kind == QStringLiteral("controlled-voltage-source") ||
              kind == QStringLiteral("voltage-source-norton");
          if (generator)
            parameters.insert(QStringLiteral("voltageV"), connectedVoltage);
          if ((kind == QStringLiteral("transformer") ||
               kind == QStringLiteral("ssn-transformer")) &&
              port < 2) {
            parameters.insert(port == 0
                                  ? QStringLiteral("nominalVoltagePrimaryV")
                                  : QStringLiteral("nominalVoltageSecondaryV"),
                              connectedVoltage);
            const double primary =
                parameters.value(QStringLiteral("nominalVoltagePrimaryV"))
                    .toDouble();
            const double secondary =
                parameters.value(QStringLiteral("nominalVoltageSecondaryV"))
                    .toDouble();
            if (primary > 0.0 && secondary > 0.0)
              parameters.insert(QStringLiteral("ratioAbs"),
                                primary / secondary);
          }
          component.insert(QStringLiteral("parameters"), parameters);
        }
      }
      component.insert(QStringLiteral("connections"), connections);
      value = component;
      m_configuration.insert(QStringLiteral("emt3Components"), components);
      emit configurationChanged();
      appendLog(QStringLiteral("Connected %1 port %2 to %3.")
                    .arg(componentId)
                    .arg(port + 1)
                    .arg(busId));
      return;
    }
    return;
  }

  const QString key =
      kind == QStringLiteral("load")
          ? (ieee9 ? QStringLiteral("extraLoads") : QStringLiteral("loads"))
          : (kind == QStringLiteral("line")
                 ? (ieee9 ? QStringLiteral("extraLines")
                          : QStringLiteral("lines"))
                 : QStringLiteral("extraTransformers"));
  QVariantList items = m_configuration.value(key).toList();
  bool found = false;
  for (QVariant &value : items) {
    QVariantMap item = value.toMap();
    if (item.value(QStringLiteral("id")).toString() != componentId)
      continue;
    if (kind == QStringLiteral("line") && ieee9) {
      auto busNumber = [](const QString &id) {
        if (!id.startsWith(QStringLiteral("BUS"), Qt::CaseInsensitive))
          return 0;
        bool ok = false;
        const int number = id.mid(3).toInt(&ok);
        return ok ? number : 0;
      };
      const int maxBus =
          9 +
          m_configuration.value(QStringLiteral("extraBuses")).toList().size();
      if (busNumber(busId) < 4 || busNumber(busId) > maxBus) {
        appendLog(
            QStringLiteral("IEEE9 PiLines connect existing 230 kV buses."));
        return;
      }
    }
    const QString field =
        kind == QStringLiteral("load")
            ? QStringLiteral("bus")
            : (port == 0 ? QStringLiteral("from") : QStringLiteral("to"));
    const QString other =
        item.value(field == QStringLiteral("from") ? QStringLiteral("to")
                                                   : QStringLiteral("from"))
            .toString();
    if (kind != QStringLiteral("load") && !other.isEmpty() && other == busId) {
      appendLog(QStringLiteral("A component needs two different bus ends."));
      return;
    }
    item.insert(field, busId);
    item.insert(kind == QStringLiteral("load")
                    ? QStringLiteral("busPort")
                    : (port == 0 ? QStringLiteral("fromBusPort")
                                 : QStringLiteral("toBusPort")),
                busPort >= 0 && busPort <= 3 ? busPort : -1);
    value = item;
    found = true;
    break;
  }
  if (!found)
    return;
  m_configuration.insert(key, items);
  m_configuration.insert(QStringLiteral("diagramRoutes"), QVariantMap{});
  emit configurationChanged();
  appendLog(QStringLiteral("Connected %1 to %2.").arg(componentId, busId));
}

void GuiController::moveComponent(const QString &kind,
                                  const QString &componentId, double x,
                                  double y) {
  if (!std::isfinite(x) || !std::isfinite(y))
    return;
  if (m_templateId.startsWith(QStringLiteral("cpp-"))) {
    QVariantMap topology =
        m_configuration.value(QStringLiteral("genericTopology")).toMap();
    QVariantList components =
        topology.value(QStringLiteral("components")).toList();
    for (QVariant &value : components) {
      QVariantMap component = value.toMap();
      if (component.value(QStringLiteral("id")).toString() != componentId)
        continue;
      component.insert(QStringLiteral("x"), std::clamp(x, 0.05, 0.95));
      component.insert(QStringLiteral("y"), std::clamp(y, 0.08, 0.92));
      value = component;
      topology.insert(QStringLiteral("components"), components);
      topology.insert(QStringLiteral("routes"), QVariantMap{});
      m_configuration.insert(QStringLiteral("genericTopology"), topology);
      emit configurationChanged();
      return;
    }
    return;
  }
  const QVariantList canvasComponents =
      m_configuration.value(QStringLiteral("emt3Components")).toList();
  const bool isCanvasComponent =
      m_templateId == QStringLiteral("emt3-canvas") ||
      std::any_of(canvasComponents.cbegin(), canvasComponents.cend(),
                  [&componentId](const QVariant &value) {
                    return value.toMap().value(QStringLiteral("id")) ==
                           componentId;
                  });
  if (isCanvasComponent) {
    QVariantList components =
        m_configuration.value(QStringLiteral("emt3Components")).toList();
    for (QVariant &value : components) {
      QVariantMap component = value.toMap();
      if (component.value(QStringLiteral("id")).toString() != componentId)
        continue;
      component.insert(QStringLiteral("x"), std::clamp(x, 0.05, 0.95));
      component.insert(QStringLiteral("y"), std::clamp(y, 0.08, 0.92));
      value = component;
      m_configuration.insert(QStringLiteral("emt3Components"), components);
      emit configurationChanged();
      return;
    }
    return;
  }
  const bool ieee9 = m_templateId == QStringLiteral("ieee9-pf");
  const QString key =
      kind == QStringLiteral("load")
          ? (ieee9 ? QStringLiteral("extraLoads") : QStringLiteral("loads"))
          : (kind == QStringLiteral("line")
                 ? (ieee9 ? QStringLiteral("extraLines")
                          : QStringLiteral("lines"))
                 : (kind == QStringLiteral("transformer")
                        ? (ieee9 ? QStringLiteral("extraTransformers")
                                 : QStringLiteral("transformers"))
                        : QString()));
  QVariantList items = m_configuration.value(key).toList();
  const double px = std::clamp(x, 0.05, 0.95);
  const double py = std::clamp(y, 0.08, 0.92);
  for (QVariant &value : items) {
    QVariantMap item = value.toMap();
    if (item.value(QStringLiteral("id")).toString() != componentId)
      continue;
    item.insert(QStringLiteral("x"), px);
    item.insert(QStringLiteral("y"), py);
    value = item;
    m_configuration.insert(key, items);
    m_configuration.insert(QStringLiteral("diagramRoutes"), QVariantMap{});
    emit configurationChanged();
    return;
  }

  // Built-in IEEE9 components (and the fixed slack source in editable cases)
  // are part of the template, so keep their diagram positions separately.
  QVariantMap positions =
      m_configuration.value(QStringLiteral("diagramPositions")).toMap();
  positions.insert(componentId, QVariantMap{{QStringLiteral("x"), px},
                                            {QStringLiteral("y"), py}});
  m_configuration.insert(QStringLiteral("diagramPositions"), positions);
  m_configuration.insert(QStringLiteral("diagramRoutes"), QVariantMap{});
  emit configurationChanged();
}

void GuiController::autoLayout(const QString &layoutName, double canvasWidth,
                               double canvasHeight) {
  const QString selectedLayout =
      layoutName.isEmpty() ? QStringLiteral("Quadratic") : layoutName;
  const bool layoutChanged = m_topologyLayoutName != selectedLayout;
  m_topologyLayoutName = selectedLayout;
  if (m_templateId.startsWith(QStringLiteral("cpp-"))) {
    if (layoutChanged)
      ++m_caseRevision;
    return;
  }
  const bool skipRenderer = m_skipRendererForNextLayout;
  m_skipRendererForNextLayout = false;
  if (!skipRenderer) {
    try {
      const QVariantMap rendered = m_topologyLayout.renderLayout(
          m_templateId, m_configuration, selectedLayout, canvasWidth,
          canvasHeight);
      QVariantMap renderedPositions =
          rendered.value(QStringLiteral("positions")).toMap();
      if (!renderedPositions.isEmpty()) {
        const QString busesKey = m_templateId == QStringLiteral("ieee9-pf")
                                     ? QStringLiteral("layoutBuses")
                                     : QStringLiteral("buses");
        QVariantList renderedBuses = m_configuration.value(busesKey).toList();
        for (QVariant &value : renderedBuses) {
          QVariantMap bus = value.toMap();
          const QString positionKey =
              QStringLiteral("bus:") +
              bus.value(QStringLiteral("id")).toString();
          if (renderedPositions.contains(positionKey)) {
            const QVariantMap point =
                renderedPositions.take(positionKey).toMap();
            bus.insert(QStringLiteral("x"), point.value(QStringLiteral("x")));
            bus.insert(QStringLiteral("y"), point.value(QStringLiteral("y")));
            value = bus;
          }
        }
        QVariantMap positions =
            m_configuration.value(QStringLiteral("diagramPositions")).toMap();
        for (auto it = renderedPositions.cbegin();
             it != renderedPositions.cend(); ++it) {
          if (!it.key().startsWith(QStringLiteral("component:")))
            continue;
          const QVariantMap point = it.value().toMap();
          positions.insert(it.key().mid(10), point);
        }
        m_configuration.insert(busesKey, renderedBuses);
        m_configuration.insert(QStringLiteral("diagramPositions"), positions);
        m_configuration.insert(QStringLiteral("diagramRoutes"),
                               rendered.value(QStringLiteral("routes")));
        m_configuration.insert(
            QStringLiteral("diagramCanvasWidth"),
            rendered.value(QStringLiteral("canvasWidth"), canvasWidth));
        m_configuration.insert(
            QStringLiteral("diagramCanvasHeight"),
            rendered.value(QStringLiteral("canvasHeight"), canvasHeight));
        emit configurationChanged();
        if (!m_initializing)
          appendLog(
              QStringLiteral("Arranged blocks using the %1 topology layout.")
                  .arg(selectedLayout));
        return;
      }
    } catch (const std::exception &error) {
      appendLog(QStringLiteral("Topology renderer unavailable: %1")
                    .arg(QString::fromUtf8(error.what())));
    }
  }

  QVariantList buses = m_configuration
                           .value(m_templateId == QStringLiteral("ieee9-pf")
                                      ? QStringLiteral("layoutBuses")
                                      : QStringLiteral("buses"))
                           .toList();
  QVariantMap positions =
      m_configuration.value(QStringLiteral("diagramPositions")).toMap();
  auto setPosition = [&](const QString &id, double x, double y) {
    positions.insert(
        id, QVariantMap{{QStringLiteral("x"), x}, {QStringLiteral("y"), y}});
  };

  if (m_templateId == QStringLiteral("ieee9-pf")) {
    const QMap<QString, QPointF> busPoints{
        {"BUS1", {0.17, 0.18}}, {"BUS2", {0.50, 0.18}}, {"BUS3", {0.83, 0.18}},
        {"BUS4", {0.17, 0.50}}, {"BUS5", {0.50, 0.50}}, {"BUS6", {0.83, 0.50}},
        {"BUS7", {0.17, 0.82}}, {"BUS8", {0.50, 0.82}}, {"BUS9", {0.83, 0.82}}};
    for (QVariant &value : buses) {
      QVariantMap bus = value.toMap();
      const QString id = bus.value(QStringLiteral("id")).toString();
      if (busPoints.contains(id)) {
        bus.insert(QStringLiteral("x"), busPoints.value(id).x());
        bus.insert(QStringLiteral("y"), busPoints.value(id).y());
      } else {
        bool ok = false;
        const int n = id.mid(3).toInt(&ok);
        if (ok) {
          bus.insert(QStringLiteral("x"), 0.93);
          bus.insert(QStringLiteral("y"), 0.20 + 0.11 * ((n - 10) % 6));
        }
      }
      value = bus;
    }
    const QMap<QString, QPointF> componentPoints{
        {"baseGenerator1", {0.17, 0.075}},
        {"baseGenerator2", {0.50, 0.075}},
        {"baseGenerator3", {0.83, 0.075}},
        {"baseTransformer14", {0.17, 0.34}},
        {"baseTransformer27", {0.39, 0.37}},
        {"baseTransformer39", {0.83, 0.34}},
        {"baseLine54", {0.34, 0.50}},
        {"baseLine64", {0.53, 0.39}},
        {"baseLine75", {0.34, 0.67}},
        {"baseLine96", {0.83, 0.67}},
        {"baseLine78", {0.34, 0.82}},
        {"baseLine89", {0.67, 0.82}},
        {"baseLoad5", {0.63, 0.50}},
        {"baseLoad6", {0.96, 0.50}},
        {"baseLoad8", {0.50, 0.94}}};
    for (auto it = componentPoints.cbegin(); it != componentPoints.cend(); ++it)
      setPosition(it.key(), it.value().x(), it.value().y());
    auto busPoint = [&](const QString &id) {
      for (const QVariant &value : buses) {
        const QVariantMap bus = value.toMap();
        if (bus.value(QStringLiteral("id")).toString() == id)
          return QPointF(bus.value(QStringLiteral("x")).toDouble(),
                         bus.value(QStringLiteral("y")).toDouble());
      }
      return QPointF(0.5, 0.5);
    };
    auto arrangeExtra = [&](const QString &key, bool isLoad) {
      const QVariantList items = m_configuration.value(key).toList();
      for (int i = 0; i < items.size(); ++i) {
        const QVariantMap item = items[i].toMap();
        const QPointF a = busPoint(
            item.value(isLoad ? QStringLiteral("bus") : QStringLiteral("from"))
                .toString());
        if (isLoad) {
          setPosition(
              item.value(QStringLiteral("id")).toString(),
              std::clamp(a.x() + (a.x() > 0.75 ? -0.12 : 0.12), 0.07, 0.93),
              a.y());
        } else {
          const QPointF b =
              busPoint(item.value(QStringLiteral("to")).toString());
          setPosition(item.value(QStringLiteral("id")).toString(),
                      (a.x() + b.x()) / 2,
                      std::clamp((a.y() + b.y()) / 2 + (i % 2 ? 0.09 : -0.09),
                                 0.10, 0.90));
        }
      }
    };
    arrangeExtra(QStringLiteral("extraLines"), false);
    arrangeExtra(QStringLiteral("extraTransformers"), false);
    arrangeExtra(QStringLiteral("extraLoads"), true);
  } else {
    const int count = buses.size();
    const int columns = count <= 4
                            ? std::max(1, count)
                            : static_cast<int>(std::ceil(std::sqrt(count)));
    const int rowCount = std::max(1, (count + columns - 1) / columns);
    for (int i = 0; i < count; ++i) {
      QVariantMap bus = buses[i].toMap();
      const int row = i / columns;
      const int col = i % columns;
      const int rowLength = std::min(columns, count - row * columns);
      double x = 0.5;
      if (count == 2 && rowLength == 2)
        x = col == 0 ? 0.39 : 0.61;
      else if (count == 3 && rowLength == 3)
        x = 0.25 + 0.25 * col;
      else if (count == 4 && rowLength == 4)
        x = 0.20 + 0.20 * col;
      else if (rowLength == 2)
        x = col == 0 ? 0.34 : 0.66;
      else if (rowLength > 2)
        x = 0.16 + 0.68 * col / (rowLength - 1);
      bus.insert(QStringLiteral("x"), x);
      bus.insert(QStringLiteral("y"),
                 rowCount == 1 ? 0.5 : 0.18 + 0.64 * row / (rowCount - 1));
      buses[i] = bus;
    }
    auto arrange = [&](const QString &key, const QString &kind) {
      const QVariantList items = m_configuration.value(key).toList();
      for (int i = 0; i < items.size(); ++i) {
        const QVariantMap item = items[i].toMap();
        const QString id = item.value(QStringLiteral("id")).toString();
        const QString from =
            item.value(kind == QStringLiteral("load") ||
                               kind == QStringLiteral("generator")
                           ? QStringLiteral("bus")
                           : QStringLiteral("from"))
                .toString();
        QPointF a(0.5, 0.5), b(0.5, 0.5);
        for (const QVariant &busValue : buses) {
          const QVariantMap bus = busValue.toMap();
          if (bus.value(QStringLiteral("id")).toString() == from)
            a = {bus.value(QStringLiteral("x")).toDouble(),
                 bus.value(QStringLiteral("y")).toDouble()};
          if (bus.value(QStringLiteral("id")).toString() ==
              item.value(QStringLiteral("to")).toString())
            b = {bus.value(QStringLiteral("x")).toDouble(),
                 bus.value(QStringLiteral("y")).toDouble()};
        }
        if (kind == QStringLiteral("load") ||
            kind == QStringLiteral("generator")) {
          const double side = a.x() > 0.5 ? 1.0 : -1.0;
          const double verticalOffset =
              kind == QStringLiteral("generator") ? -0.075 : 0.075;
          setPosition(id, std::clamp(a.x() + side * 0.11, 0.07, 0.93),
                      std::clamp(a.y() + verticalOffset, 0.08, 0.92));
        } else {
          const double parallelOffset =
              items.size() < 2 ? 0.0 : (i - (items.size() - 1) / 2.0) * 0.035;
          setPosition(
              id, (a.x() + b.x()) / 2,
              std::clamp((a.y() + b.y()) / 2 + parallelOffset, 0.10, 0.90));
        }
      }
    };
    arrange(QStringLiteral("lines"), QStringLiteral("line"));
    arrange(QStringLiteral("transformers"), QStringLiteral("transformer"));
    arrange(QStringLiteral("generators"), QStringLiteral("generator"));
    arrange(QStringLiteral("loads"), QStringLiteral("load"));
    QPointF sourcePosition(0.5, 0.5);
    for (const QVariant &busValue : buses) {
      const QVariantMap bus = busValue.toMap();
      if (bus.value(QStringLiteral("id")).toString() ==
          m_configuration.value(QStringLiteral("sourceBus")).toString()) {
        sourcePosition = {bus.value(QStringLiteral("x")).toDouble(),
                          bus.value(QStringLiteral("y")).toDouble()};
        break;
      }
    }
    double otherBusX = 0.0;
    int otherBusCount = 0;
    for (const QVariant &busValue : buses) {
      const QVariantMap bus = busValue.toMap();
      if (bus.value(QStringLiteral("id")).toString() ==
          m_configuration.value(QStringLiteral("sourceBus")).toString())
        continue;
      otherBusX += bus.value(QStringLiteral("x")).toDouble();
      ++otherBusCount;
    }
    if (otherBusCount > 0)
      otherBusX /= otherBusCount;
    const double sourceSide = sourcePosition.x() < otherBusX ? -1.0 : 1.0;
    setPosition(QStringLiteral("source"),
                std::clamp(sourcePosition.x() + sourceSide * 0.11, 0.06, 0.93),
                sourcePosition.y());
  }
  m_configuration.insert(m_templateId == QStringLiteral("ieee9-pf")
                             ? QStringLiteral("layoutBuses")
                             : QStringLiteral("buses"),
                         buses);
  m_configuration.insert(QStringLiteral("diagramPositions"), positions);
  emit configurationChanged();
  if (!m_initializing)
    appendLog(QStringLiteral("Arranged network blocks automatically."));
}

void GuiController::autoLayoutAsync(const QString &layoutName,
                                    double canvasWidth, double canvasHeight) {
  const QString selectedLayout =
      layoutName.isEmpty() ? QStringLiteral("Quadratic") : layoutName;
  m_topologyLayoutName = selectedLayout;
  if (m_templateId.startsWith(QStringLiteral("cpp-"))) {
    ++m_caseRevision;
    return;
  }
  const bool benchmarkOverview = m_templateId == QStringLiteral("ieee39") ||
                                 m_templateId == QStringLiteral("ieee118");
  if (m_configuration.value(QStringLiteral("buses")).toList().size() > 40 &&
      !benchmarkOverview) {
    ++m_layoutRequestId;
    if (m_layouting) {
      m_layouting = false;
      emit layoutingChanged();
    }
    m_skipRendererForNextLayout = true;
    autoLayout(selectedLayout, canvasWidth, canvasHeight);
    appendLog(QStringLiteral(
        "Used the fast grid layout for this large network; the supplied bus "
        "topology remains available on the canvas."));
    return;
  }
  if (m_layouting && m_pendingLayoutName == selectedLayout &&
      m_pendingLayoutTemplateId == m_templateId &&
      m_pendingLayoutConfiguration == m_configuration)
    return;

  const QString templateId = m_templateId;
  const QVariantMap configuration = m_configuration;
  const quint64 requestId = ++m_layoutRequestId;
  m_pendingLayoutName = selectedLayout;
  m_pendingLayoutTemplateId = templateId;
  m_pendingLayoutConfiguration = configuration;
  if (!m_layouting) {
    m_layouting = true;
    emit layoutingChanged();
  }

  const DpsimTopologyLayout layout = m_topologyLayout;
  auto *watcher = new QFutureWatcher<QVariantMap>(this);
  connect(
      watcher, &QFutureWatcher<QVariantMap>::finished, this,
      [this, watcher, templateId, selectedLayout, configuration, requestId,
       canvasWidth, canvasHeight]() {
        if (requestId != m_layoutRequestId) {
          watcher->deleteLater();
          return;
        }

        m_layouting = false;
        emit layoutingChanged();
        if (templateId != m_templateId ||
            selectedLayout != m_topologyLayoutName ||
            configuration != m_configuration) {
          appendLog(QStringLiteral(
              "Skipped a stale auto layout because the case changed."));
          watcher->deleteLater();
          return;
        }

        try {
          const QVariantMap rendered = watcher->result();
          QVariantMap renderedPositions =
              rendered.value(QStringLiteral("positions")).toMap();
          if (!renderedPositions.isEmpty()) {
            const QString busesKey = templateId == QStringLiteral("ieee9-pf")
                                         ? QStringLiteral("layoutBuses")
                                         : QStringLiteral("buses");
            QVariantList buses = m_configuration.value(busesKey).toList();
            for (QVariant &value : buses) {
              QVariantMap bus = value.toMap();
              const QString positionKey =
                  QStringLiteral("bus:") +
                  bus.value(QStringLiteral("id")).toString();
              if (!renderedPositions.contains(positionKey))
                continue;
              const QVariantMap point =
                  renderedPositions.take(positionKey).toMap();
              bus.insert(QStringLiteral("x"), point.value(QStringLiteral("x")));
              bus.insert(QStringLiteral("y"), point.value(QStringLiteral("y")));
              value = bus;
            }
            QVariantMap positions =
                m_configuration.value(QStringLiteral("diagramPositions"))
                    .toMap();
            for (auto it = renderedPositions.cbegin();
                 it != renderedPositions.cend(); ++it) {
              if (!it.key().startsWith(QStringLiteral("component:")))
                continue;
              positions.insert(it.key().mid(10), it.value());
            }
            m_configuration.insert(busesKey, buses);
            m_configuration.insert(QStringLiteral("diagramPositions"),
                                   positions);
            m_configuration.insert(QStringLiteral("diagramRoutes"),
                                   rendered.value(QStringLiteral("routes")));
            m_configuration.insert(
                QStringLiteral("diagramCanvasWidth"),
                rendered.value(QStringLiteral("canvasWidth"), canvasWidth));
            m_configuration.insert(
                QStringLiteral("diagramCanvasHeight"),
                rendered.value(QStringLiteral("canvasHeight"), canvasHeight));
            emit configurationChanged();
            if (!m_initializing)
              appendLog(QStringLiteral(
                            "Arranged blocks using the %1 topology layout.")
                            .arg(selectedLayout));
          } else {
            // Retain the compact built-in arrangement when Graphviz is unavailable.
            m_skipRendererForNextLayout = true;
            autoLayout(selectedLayout, canvasWidth, canvasHeight);
          }
        } catch (const std::exception &error) {
          reportError(QStringLiteral("Topology layout failed"),
                      QString::fromUtf8(error.what()),
                      QStringLiteral("Check that the selected example exposes "
                                     "a valid connected topology."));
          m_skipRendererForNextLayout = true;
          autoLayout(selectedLayout, canvasWidth, canvasHeight);
        }
        watcher->deleteLater();
      });
  watcher->setFuture(
      QtConcurrent::run([layout, templateId, configuration, selectedLayout,
                         canvasWidth, canvasHeight]() {
        return layout.renderLayout(templateId, configuration, selectedLayout,
                                   canvasWidth, canvasHeight);
      }));
}

void GuiController::deleteComponent(const QString &kind,
                                    const QString &componentId) {
  QVariantList components =
      m_configuration.value(QStringLiteral("emt3Components")).toList();
  const bool isCanvasComponent =
      m_templateId == QStringLiteral("emt3-canvas") ||
      std::any_of(components.cbegin(), components.cend(),
                  [&componentId](const QVariant &entry) {
                    return entry.toMap().value(QStringLiteral("id")) ==
                           componentId;
                  });
  if (isCanvasComponent && kind != QStringLiteral("bus")) {
    for (qsizetype i = 0; i < components.size(); ++i) {
      if (components[i].toMap().value(QStringLiteral("id")).toString() ==
          componentId) {
        components.removeAt(i);
        m_configuration.insert(QStringLiteral("emt3Components"), components);
        emit configurationChanged();
        appendLog(QStringLiteral("Removed EMT component %1.").arg(componentId));
        return;
      }
    }
    return;
  }
  if (kind == QStringLiteral("load")) {
    removeLoad(componentId);
  } else if (kind == QStringLiteral("line")) {
    removeLine(componentId);
  } else if (kind == QStringLiteral("transformer")) {
    removeTransformer(componentId);
  } else if (kind == QStringLiteral("bus")) {
    removeBus(componentId);
  }
}

QString GuiController::duplicateComponent(const QString &componentId, double x,
                                          double y) {
  if (componentId.isEmpty() || !std::isfinite(x) || !std::isfinite(y))
    return {};
  QVariantList components =
      m_configuration.value(QStringLiteral("emt3Components")).toList();
  for (const QVariant &value : std::as_const(components)) {
    QVariantMap component = value.toMap();
    if (component.value(QStringLiteral("id")).toString() != componentId)
      continue;
    const QString kind = component.value(QStringLiteral("kind")).toString();
    const QString id = nextId(components, kind + QLatin1Char('_'));
    component.insert(QStringLiteral("id"), id);
    component.insert(QStringLiteral("title"),
                     component.value(QStringLiteral("title"), kind).toString() +
                         QStringLiteral(" copy"));
    component.insert(QStringLiteral("x"), std::clamp(x, 0.04, 0.96));
    component.insert(QStringLiteral("y"), std::clamp(y, 0.06, 0.94));
    components.push_back(component);
    m_configuration.insert(QStringLiteral("emt3Components"), components);
    emit configurationChanged();
    appendLog(QStringLiteral("Duplicated %1 as %2.").arg(componentId, id));
    return id;
  }
  appendLog(QStringLiteral("This component cannot be duplicated in the "
                           "current model."));
  return {};
}

void GuiController::rotateComponent(const QString &componentId) {
  QVariantList components =
      m_configuration.value(QStringLiteral("emt3Components")).toList();
  for (QVariant &value : components) {
    QVariantMap component = value.toMap();
    if (component.value(QStringLiteral("id")).toString() != componentId)
      continue;
    const int rotation =
        (component.value(QStringLiteral("rotationDeg")).toInt() + 90) % 360;
    component.insert(QStringLiteral("rotationDeg"), rotation);
    value = component;
    m_configuration.insert(QStringLiteral("emt3Components"), components);
    emit configurationChanged();
    appendLog(QStringLiteral("Rotated %1 to %2 degrees.")
                  .arg(componentId)
                  .arg(rotation));
    return;
  }
}

bool GuiController::saveCase(const QUrl &fileUrl) {
  const QString path = fileUrl.toLocalFile();
  if (path.isEmpty()) {
    appendLog(QStringLiteral("Save cancelled: choose a local case file."));
    return false;
  }
  QJsonObject document;
  document.insert(QStringLiteral("schemaVersion"), CurrentProjectSchemaVersion);
  document.insert(QStringLiteral("templateId"), m_templateId);
  document.insert(QStringLiteral("mode"), m_mode);
  document.insert(QStringLiteral("configuration"),
                  QJsonObject::fromVariantMap(m_configuration));
  document.insert(QStringLiteral("workspace"),
                  QJsonObject::fromVariantMap(m_workspaceState));
  document.insert(
      QStringLiteral("appearance"),
      QJsonObject{{QStringLiteral("canvasSymbolStyle"), m_symbolStyle}});
  QSaveFile output(path);
  const QByteArray bytes =
      QJsonDocument(document).toJson(QJsonDocument::Indented);
  if (!output.open(QIODevice::WriteOnly) ||
      output.write(bytes) != bytes.size() || !output.commit()) {
    reportError(QStringLiteral("Could not save model"), output.errorString(),
                QStringLiteral("Choose a writable local folder and check that "
                               "the file is not locked."));
    return false;
  }
  setProjectSaved(path);
  appendLog(QStringLiteral("Saved case to %1").arg(path));
  return true;
}

bool GuiController::saveCurrentProject() {
  if (m_projectPath.isEmpty())
    return false;
  return saveCase(QUrl::fromLocalFile(m_projectPath));
}

void GuiController::setWorkspaceState(const QVariantMap &state) {
  if (m_workspaceState == state)
    return;
  m_workspaceState = state;
  emit workspaceStateChanged();
  updateProjectModified();
}

QString GuiController::archivePlotRunSnapshot(const QString &runId,
                                              const QVariantMap &result) {
  if (runId.trimmed().isEmpty() || result.isEmpty())
    return {};
  QString dataDirectory =
      QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
  if (dataDirectory.isEmpty())
    dataDirectory =
        QDir::homePath() + QStringLiteral("/.local/share/dpsim-gui");
  const QString archiveDirectory =
      QDir(dataDirectory).filePath(QStringLiteral("plot-results"));
  if (!QDir().mkpath(archiveDirectory)) {
    appendLog(
        QStringLiteral("Could not create the plot result archive folder."));
    return {};
  }
  QString safeRunId = runId;
  safeRunId.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_-]")),
                    QStringLiteral("-"));
  const QString path =
      QDir(archiveDirectory).filePath(safeRunId + QStringLiteral(".json"));
  const QByteArray bytes = QJsonDocument(QJsonObject::fromVariantMap(result))
                               .toJson(QJsonDocument::Compact);
  QSaveFile output(path);
  if (!output.open(QIODevice::WriteOnly) ||
      output.write(bytes) != bytes.size() || !output.commit()) {
    appendLog(QStringLiteral("Could not archive plot data for run %1: %2")
                  .arg(runId, output.errorString()));
    return {};
  }
  return path;
}

QVariantMap GuiController::loadPlotRunSnapshot(const QString &filePath) {
  QFile input(filePath);
  if (!input.open(QIODevice::ReadOnly)) {
    appendLog(
        QStringLiteral("Saved plot data is unavailable at %1.").arg(filePath));
    return {};
  }
  QJsonParseError parseError{};
  const QJsonDocument document =
      QJsonDocument::fromJson(input.readAll(), &parseError);
  if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
    appendLog(QStringLiteral("Saved plot data at %1 is invalid: %2")
                  .arg(filePath, parseError.errorString()));
    return {};
  }
  const QVariantMap snapshot = document.object().toVariantMap();
  for (const QVariant &sourceValue :
       snapshot.value(QStringLiteral("rawDataSources")).toList()) {
    const QString sourcePath =
        sourceValue.toMap().value(QStringLiteral("path")).toString();
    if (!sourcePath.isEmpty() && !QFileInfo::exists(sourcePath)) {
      appendLog(QStringLiteral("Full-resolution CSV data is unavailable at %1; "
                               "the archived plot samples are still available.")
                    .arg(sourcePath));
      break;
    }
  }
  return snapshot;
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
    QFile input(filePath);
    if (!input.open(QIODevice::ReadOnly))
      return QVariantMap{
          {QStringLiteral("error"),
           QStringLiteral("Saved plot data is unavailable at %1.")
               .arg(filePath)}};
    QJsonParseError parseError{};
    const QJsonDocument document =
        QJsonDocument::fromJson(input.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject())
      return QVariantMap{{QStringLiteral("error"),
                          QStringLiteral("Saved plot data at %1 is invalid: %2")
                              .arg(filePath, parseError.errorString())}};
    const QVariantMap snapshot = document.object().toVariantMap();
    for (const QVariant &sourceValue :
         snapshot.value(QStringLiteral("rawDataSources")).toList()) {
      const QString sourcePath =
          sourceValue.toMap().value(QStringLiteral("path")).toString();
      if (!sourcePath.isEmpty() && !QFileInfo::exists(sourcePath)) {
        return QVariantMap{
            {QStringLiteral("result"), snapshot},
            {QStringLiteral("error"),
             QStringLiteral("Full-resolution CSV data is unavailable at %1; "
                            "the archived plot samples are still available.")
                 .arg(sourcePath)}};
      }
    }
    return QVariantMap{{QStringLiteral("result"), snapshot}};
  }));
}

QString GuiController::saveResultsCsv() {
  if (m_running || m_results.isEmpty()) {
    appendLog(
        QStringLiteral("There is no completed simulation run to export."));
    return {};
  }

  QString downloads =
      QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
  if (downloads.isEmpty())
    downloads =
        QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
  if (downloads.isEmpty())
    downloads = QDir::homePath();
  if (!QDir().mkpath(downloads)) {
    appendLog(
        QStringLiteral("Could not create the Downloads folder for the CSV."));
    return {};
  }

  QString caseName = m_templateId;
  caseName.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_-]")),
                   QStringLiteral("-"));
  const QString fileName =
      QStringLiteral("dpsim-%1-%2.csv")
          .arg(caseName, QDateTime::currentDateTime().toString(
                             QStringLiteral("yyyyMMdd-HHmmss")));
  const QString path = QDir(downloads).filePath(fileName);
  QSaveFile output(path);
  if (!output.open(QIODevice::WriteOnly | QIODevice::Text)) {
    appendLog(QStringLiteral("Could not save results CSV: %1")
                  .arg(output.errorString()));
    return {};
  }

  // Network-run plot samples are display-decimated. Export the original
  // solver CSV when available so this action always preserves full resolution.
  if (m_mode != QStringLiteral("PF")) {
    const QVariantList sources =
        m_results.value(QStringLiteral("rawDataSources")).toList();
    if (!sources.isEmpty()) {
      const QString sourcePath =
          sources.first().toMap().value(QStringLiteral("path")).toString();
      QFile source(sourcePath);
      if (!sourcePath.isEmpty() && source.open(QIODevice::ReadOnly)) {
        while (!source.atEnd()) {
          const QByteArray chunk = source.read(1024 * 1024);
          if (chunk.isEmpty() && source.error() != QFileDevice::NoError) {
            output.cancelWriting();
            appendLog(QStringLiteral("Could not read the full-resolution run "
                                     "CSV: %1")
                          .arg(source.errorString()));
            return {};
          }
          if (output.write(chunk) != chunk.size()) {
            output.cancelWriting();
            appendLog(QStringLiteral("Could not write the full-resolution run "
                                     "CSV: %1")
                          .arg(output.errorString()));
            return {};
          }
        }
        if (!output.commit()) {
          appendLog(QStringLiteral("Could not finish results CSV: %1")
                        .arg(output.errorString()));
          return {};
        }
        m_status = QStringLiteral("Full-resolution run CSV saved to Downloads");
        appendLog(
            QStringLiteral("Saved full-resolution run CSV to %1").arg(path));
        emit statusChanged();
        return path;
      }
    }
  }

  QTextStream stream(&output);
  const auto csvField = [](QString value) {
    value.replace(QLatin1Char('"'), QStringLiteral("\"\""));
    if (value.contains(QLatin1Char(',')) || value.contains(QLatin1Char('"')) ||
        value.contains(QLatin1Char('\n')) || value.contains(QLatin1Char('\r')))
      value = QLatin1Char('"') + value + QLatin1Char('"');
    return value;
  };
  const auto csvNumber = [](const QVariant &value) {
    bool ok = false;
    const double number = value.toDouble(&ok);
    return ok && std::isfinite(number) ? QString::number(number, 'g', 16)
                                       : QString{};
  };

  const QVariantList labels =
      m_results.value(QStringLiteral("labels")).toList();
  if (m_mode == QStringLiteral("PF")) {
    const QVariantList voltage =
        m_results.value(QStringLiteral("voltagePu")).toList();
    const QVariantList active =
        m_results.value(QStringLiteral("activePowerMw")).toList();
    const QVariantList reactive =
        m_results.value(QStringLiteral("reactivePowerMvar")).toList();
    stream << "Bus,Voltage (pu),Active power (MW),Reactive power (Mvar)\n";
    for (qsizetype row = 0; row < voltage.size(); ++row) {
      const QString bus = row < labels.size()
                              ? labels[row].toString()
                              : QStringLiteral("Bus %1").arg(row + 1);
      stream << csvField(bus) << ',' << csvNumber(voltage[row]) << ','
             << (row < active.size() ? csvNumber(active[row]) : QString{})
             << ','
             << (row < reactive.size() ? csvNumber(reactive[row]) : QString{})
             << '\n';
    }
    if (voltage.isEmpty()) {
      appendLog(
          QStringLiteral("The latest PF run has no bus results to export."));
      return {};
    }
  } else {
    QVariantList times = m_results.value(QStringLiteral("time")).toList();
    QVariantList plotSeries =
        m_results.value(QStringLiteral("plotSeries")).toList();
    if (plotSeries.isEmpty()) {
      for (const QString &key :
           {QStringLiteral("voltage"), QStringLiteral("current"),
            QStringLiteral("activePower"), QStringLiteral("reactivePower"),
            QStringLiteral("frequency")}) {
        const QVariantList values = m_results.value(key).toList();
        if (values.isEmpty())
          continue;
        QString unit = QStringLiteral("value");
        if (key == QStringLiteral("voltage"))
          unit = m_mode == QStringLiteral("EMT") ? QStringLiteral("V")
                                                 : QStringLiteral("V rms");
        else if (key == QStringLiteral("current"))
          unit = m_mode == QStringLiteral("EMT") ? QStringLiteral("A")
                                                 : QStringLiteral("A rms");
        else if (key == QStringLiteral("activePower"))
          unit = QStringLiteral("MW");
        else if (key == QStringLiteral("reactivePower"))
          unit = QStringLiteral("Mvar");
        else if (key == QStringLiteral("frequency"))
          unit = QStringLiteral("Hz");
        plotSeries.push_back(QVariantMap{{QStringLiteral("name"), key},
                                         {QStringLiteral("unit"), unit},
                                         {QStringLiteral("values"), values}});
      }
    }
    if (plotSeries.isEmpty()) {
      appendLog(
          QStringLiteral("The latest run has no plotted signals to export."));
      return {};
    }
    if (times.isEmpty())
      times =
          plotSeries.first().toMap().value(QStringLiteral("times")).toList();
    stream << "Time (s)";
    QList<QVariantList> valuesBySeries;
    qsizetype rowCount = times.size();
    for (const QVariant &entry : plotSeries) {
      const QVariantMap series = entry.toMap();
      QString heading = series.value(QStringLiteral("name")).toString();
      const QString unit = series.value(QStringLiteral("unit")).toString();
      if (!unit.isEmpty())
        heading += QStringLiteral(" (%1)").arg(unit);
      stream << ',' << csvField(heading);
      const QVariantList values =
          series.value(QStringLiteral("values")).toList();
      valuesBySeries.push_back(values);
      rowCount = qMax(rowCount, values.size());
    }
    stream << '\n';
    for (qsizetype row = 0; row < rowCount; ++row) {
      stream << (row < times.size() ? csvNumber(times[row])
                                    : QString::number(row));
      for (const QVariantList &values : valuesBySeries)
        stream << ','
               << (row < values.size() ? csvNumber(values[row]) : QString{});
      stream << '\n';
    }
  }

  stream.flush();
  if (stream.status() != QTextStream::Ok || !output.commit()) {
    appendLog(QStringLiteral("Could not finish results CSV: %1")
                  .arg(output.errorString()));
    return {};
  }
  m_status = QStringLiteral("Results CSV saved to Downloads");
  appendLog(QStringLiteral("Saved current run results to %1").arg(path));
  emit statusChanged();
  return path;
}

bool GuiController::exportPlotWorkspaceCsv(const QString &path,
                                           const QVariantList &columns) {
  if (path.isEmpty() || columns.isEmpty()) {
    appendLog(QStringLiteral(
        "Choose a local CSV file and select at least one plotted signal."));
    return false;
  }
  QSaveFile output(path);
  if (!output.open(QIODevice::WriteOnly | QIODevice::Text)) {
    appendLog(QStringLiteral("Could not export Plot Workspace CSV: %1")
                  .arg(output.errorString()));
    return false;
  }
  QTextStream stream(&output);
  const auto csvField = [](QString value) {
    value.replace(QLatin1Char('"'), QStringLiteral("\"\""));
    if (value.contains(QLatin1Char(',')) || value.contains(QLatin1Char('"')) ||
        value.contains(QLatin1Char('\n')) || value.contains(QLatin1Char('\r')))
      value = QLatin1Char('"') + value + QLatin1Char('"');
    return value;
  };
  const auto csvNumber = [](const QVariant &value) {
    bool ok = false;
    const double number = value.toDouble(&ok);
    return ok && std::isfinite(number) ? QString::number(number, 'g', 16)
                                       : QString{};
  };
  stream << "Run,Plot,Time (s),Category,Value,Unit\n";
  for (const QVariant &columnValue : columns) {
    const QVariantMap column = columnValue.toMap();
    const QString run =
        csvField(column.value(QStringLiteral("run")).toString());
    const QString plot =
        csvField(column.value(QStringLiteral("plot")).toString());
    const QString unit =
        csvField(column.value(QStringLiteral("unit")).toString());
    const QVariantList values = column.value(QStringLiteral("values")).toList();
    const QVariantList times = column.value(QStringLiteral("times")).toList();
    const QVariantList labels = column.value(QStringLiteral("labels")).toList();
    for (qsizetype row = 0; row < values.size(); ++row) {
      const QString time =
          row < times.size() ? csvNumber(times[row]) : QString{};
      const QString category =
          row < labels.size() ? csvField(labels[row].toString()) : QString{};
      stream << run << ',' << plot << ',' << time << ',' << category << ','
             << csvNumber(values[row]) << ',' << unit << '\n';
    }
  }
  stream.flush();
  if (stream.status() != QTextStream::Ok || !output.commit()) {
    appendLog(QStringLiteral("Could not finish Plot Workspace CSV: %1")
                  .arg(output.errorString()));
    return false;
  }
  m_status = QStringLiteral("Plot Workspace CSV exported");
  appendLog(
      QStringLiteral("Exported selected Plot Workspace data to %1").arg(path));
  emit statusChanged();
  return true;
}

bool GuiController::exportPlotWorkspaceImage(const QString &pngPath,
                                             const QString &path) {
  const QString format = QFileInfo(path).suffix().toLower();
  if (path.isEmpty() || !QFileInfo::exists(pngPath) ||
      (format != QStringLiteral("png") && format != QStringLiteral("pdf") &&
       format != QStringLiteral("svg"))) {
    appendLog(QStringLiteral(
        "Choose a PNG, PDF, or SVG file and wait for the plot image."));
    return false;
  }
  const QImage image(pngPath);
  QFile::remove(pngPath);
  if (image.isNull()) {
    appendLog(QStringLiteral("Could not read the Plot Workspace snapshot."));
    return false;
  }
  QSaveFile output(path);
  if (!output.open(QIODevice::WriteOnly)) {
    appendLog(QStringLiteral("Could not export Plot Workspace image: %1")
                  .arg(output.errorString()));
    return false;
  }
  bool saved = false;
  if (format == QStringLiteral("png")) {
    saved = image.save(&output, "PNG");
  } else if (format == QStringLiteral("pdf")) {
    QPdfWriter writer(&output);
    writer.setResolution(144);
    writer.setPageSize(
        QPageSize(QSizeF(image.width(), image.height()), QPageSize::Point));
    writer.setPageMargins(QMarginsF(0, 0, 0, 0));
    QPainter painter(&writer);
    if (painter.isActive()) {
      painter.drawImage(
          writer.pageLayout().paintRectPixels(writer.resolution()), image);
      painter.end();
      saved = true;
    }
  } else {
    QByteArray pngBytes;
    QBuffer buffer(&pngBytes);
    if (buffer.open(QIODevice::WriteOnly) && image.save(&buffer, "PNG")) {
      QXmlStreamWriter xml(&output);
      xml.writeStartDocument();
      xml.writeStartElement(QStringLiteral("svg"));
      xml.writeDefaultNamespace(QStringLiteral("http://www.w3.org/2000/svg"));
      xml.writeAttribute(QStringLiteral("width"),
                         QString::number(image.width()));
      xml.writeAttribute(QStringLiteral("height"),
                         QString::number(image.height()));
      xml.writeAttribute(
          QStringLiteral("viewBox"),
          QStringLiteral("0 0 %1 %2").arg(image.width()).arg(image.height()));
      xml.writeStartElement(QStringLiteral("image"));
      xml.writeAttribute(QStringLiteral("width"),
                         QString::number(image.width()));
      xml.writeAttribute(QStringLiteral("height"),
                         QString::number(image.height()));
      xml.writeAttribute(QStringLiteral("href"),
                         QStringLiteral("data:image/png;base64,%1")
                             .arg(QString::fromLatin1(pngBytes.toBase64())));
      xml.writeEndElement();
      xml.writeEndElement();
      xml.writeEndDocument();
      saved = !xml.hasError();
    }
  }
  if (!saved || !output.commit()) {
    output.cancelWriting();
    appendLog(QStringLiteral("Could not finish Plot Workspace export: %1")
                  .arg(output.errorString()));
    return false;
  }
  appendLog(QStringLiteral("Exported Plot Workspace snapshot to %1").arg(path));
  return true;
}

QString GuiController::temporaryPlotWorkspaceImagePath() const {
  return QDir(QDir::tempPath())
      .filePath(QStringLiteral("dpsim-plot-%1.png")
                    .arg(QUuid::createUuid().toString(QUuid::WithoutBraces)));
}

void GuiController::removeTemporaryPlotWorkspaceImage(const QString &path) {
  const QFileInfo image(path);
  static const QRegularExpression temporaryImageName(
      QStringLiteral("^dpsim-plot-[0-9a-fA-F-]{36}\\.png$"));
  if (QDir::cleanPath(image.absolutePath()) !=
          QDir::cleanPath(QDir::tempPath()) ||
      !temporaryImageName.match(image.fileName()).hasMatch())
    return;
  QFile::remove(image.absoluteFilePath());
}

QStringList GuiController::plotWorkspaceLayoutNames() const {
  QSettings settings;
  settings.beginGroup(QStringLiteral("PlotWorkspace"));
  const QStringList names =
      settings.value(QStringLiteral("layoutNames")).toStringList();
  settings.endGroup();
  return names;
}

QVariantMap GuiController::plotWorkspaceLayout(const QString &name) const {
  if (name.trimmed().isEmpty())
    return {};
  QSettings settings;
  settings.beginGroup(QStringLiteral("PlotWorkspace"));
  settings.beginGroup(QStringLiteral("layouts"));
  const QVariantMap layout = settings.value(name.trimmed()).toMap();
  settings.endGroup();
  settings.endGroup();
  return layout;
}

void GuiController::savePlotWorkspaceLayout(const QString &name,
                                            const QVariantMap &layout) {
  const QString cleanName = name.trimmed();
  if (cleanName.isEmpty() || layout.isEmpty())
    return;
  QSettings settings;
  settings.beginGroup(QStringLiteral("PlotWorkspace"));
  settings.beginGroup(QStringLiteral("layouts"));
  settings.setValue(cleanName, layout);
  settings.endGroup();
  QStringList names =
      settings.value(QStringLiteral("layoutNames")).toStringList();
  if (!names.contains(cleanName))
    names.push_back(cleanName);
  names.sort(Qt::CaseInsensitive);
  settings.setValue(QStringLiteral("layoutNames"), names);
  settings.endGroup();
}

void GuiController::removePlotWorkspaceLayout(const QString &name) {
  const QString cleanName = name.trimmed();
  if (cleanName.isEmpty())
    return;
  QSettings settings;
  settings.beginGroup(QStringLiteral("PlotWorkspace"));
  settings.beginGroup(QStringLiteral("layouts"));
  settings.remove(cleanName);
  settings.endGroup();
  QStringList names =
      settings.value(QStringLiteral("layoutNames")).toStringList();
  names.removeAll(cleanName);
  settings.setValue(QStringLiteral("layoutNames"), names);
  settings.endGroup();
}

bool GuiController::loadCase(const QUrl &fileUrl) {
  const QString path = fileUrl.toLocalFile();
  if (path.isEmpty()) {
    appendLog(QStringLiteral("Open cancelled: choose a local case file."));
    return false;
  }
  QFile input(path);
  if (!input.open(QIODevice::ReadOnly)) {
    reportError(QStringLiteral("Could not open model"), input.errorString(),
                QStringLiteral("Choose a readable DPsim .dpsim.json file."));
    return false;
  }
  QJsonParseError parseError{};
  const QJsonDocument document =
      QJsonDocument::fromJson(input.readAll(), &parseError);
  if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
    reportError(QStringLiteral("Invalid model file"), parseError.errorString(),
                QStringLiteral("Check that the file is valid JSON and was "
                               "saved by a compatible DPsim GUI version."));
    return false;
  }
  QJsonObject root = document.object();
  const int storedSchemaVersion =
      root.value(QStringLiteral("schemaVersion")).toInt(-1);
  if (storedSchemaVersion == FirstProjectSchemaVersion) {
    // Version 1 predates per-project canvas appearance. Keep the current
    // preference and normalize the in-memory document to the current schema.
    root.insert(QStringLiteral("schemaVersion"), CurrentProjectSchemaVersion);
    if (!root.contains(QStringLiteral("appearance")))
      root.insert(QStringLiteral("appearance"), QJsonObject{});
    appendLog(QStringLiteral("Upgraded version 1 project data in memory."));
  }
  const QString templateId =
      root.value(QStringLiteral("templateId")).toString();
  const QString mode = root.value(QStringLiteral("mode")).toString();
  const QJsonObject configObject =
      root.value(QStringLiteral("configuration")).toObject();
  const QJsonObject appearance =
      root.value(QStringLiteral("appearance")).toObject();
  const QVariantMap workspace =
      root.value(QStringLiteral("workspace")).toObject().toVariantMap();
  if (root.value(QStringLiteral("schemaVersion")).toInt() !=
          CurrentProjectSchemaVersion ||
      configObject.isEmpty() ||
      (root.contains(QStringLiteral("workspace")) &&
       !root.value(QStringLiteral("workspace")).isObject()) ||
      (root.contains(QStringLiteral("appearance")) &&
       !root.value(QStringLiteral("appearance")).isObject()) ||
      (mode != QStringLiteral("PF") && mode != QStringLiteral("DP") &&
       mode != QStringLiteral("EMT"))) {
    reportError(
        QStringLiteral("Unsupported model file"),
        QStringLiteral("The file is missing required model data or uses an "
                       "unsupported schema or simulation mode."),
        QStringLiteral("Open a version 1 or 2 DPsim .dpsim.json model using "
                       "PF, DP, or EMT mode."));
    return false;
  }
  bool knownTemplate = false;
  for (const auto &value : m_adapter.templates())
    knownTemplate =
        knownTemplate ||
        value.toMap().value(QStringLiteral("id")).toString() == templateId;
  if (!knownTemplate) {
    reportError(QStringLiteral("Unsupported model template"),
                QStringLiteral("This model refers to a template that is not "
                               "available in this build."),
                QStringLiteral("Select a supported template or rebuild with "
                               "the required DPsim example."));
    return false;
  }
  const QString structureError = validateProjectCollections(
      configObject, root.value(QStringLiteral("workspace")).toObject(),
      appearance);
  if (!structureError.isEmpty()) {
    reportError(QStringLiteral("Invalid model contents"), structureError,
                QStringLiteral("Correct the named field or reopen a valid "
                               "DPsim project file. The current model was "
                               "left unchanged."));
    return false;
  }
  const bool previewWillComplete = m_previewing || m_templateId != templateId;
  setTemplateId(templateId);
  setMode(mode);
  m_configuration = configObject.toVariantMap();
  m_workspaceState = workspace;
  const QString savedSymbolStyle =
      appearance.value(QStringLiteral("canvasSymbolStyle")).toString();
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
  m_undoStack.clear();
  m_lastUndoSnapshot = editorSnapshot();
  appendLog(QStringLiteral("Loaded case from %1").arg(path));
  return true;
}

void GuiController::loadCimDemo(const QString &demoId) {
  static const QMap<QString, QPair<QString, QString>> demos{
      {QStringLiteral("ieee9"),
       {QStringLiteral("IEEE 9-bus CIM demo"),
        QStringLiteral("demo-ieee9.xml")}},
      {QStringLiteral("ieee39"),
       {QStringLiteral("IEEE 39-bus CIM demo"),
        QStringLiteral("demo-ieee39.xml")}},
      {QStringLiteral("ieee118"),
       {QStringLiteral("IEEE 118-bus CIM demo"),
        QStringLiteral("demo-ieee118.xml")}}};
  const auto demo = demos.constFind(demoId);
  if (demo == demos.cend()) {
    reportError(QStringLiteral("Unknown CIM demo"),
                QStringLiteral("No built-in CIM demo is named %1.").arg(demoId),
                QStringLiteral("Choose IEEE 9, IEEE 39, or IEEE 118."));
    return;
  }
  importCim(QUrl::fromLocalFile(GuiPaths::dataFile(demo->second)));
  if (!errorTitle().isEmpty())
    return;
  m_configuration.insert(QStringLiteral("demoName"), demo->first);
  emit configurationChanged();
  setMode(QStringLiteral("EMT"));
  setProjectSaved(QString{});
  appendLog(
      QStringLiteral(
          "Loaded %1. Changes are temporary until saved as a separate model.")
          .arg(demo->first));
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

  QVariantMap network = m_configuration;
  QVariantList buses, lines, transformers, loads, generators;
  QString sourceBus = network.value(QStringLiteral("sourceBus")).toString();
  double sourceVoltageV =
      network.value(QStringLiteral("sourceVoltageKv"), 20.0).toDouble() *
      1000.0;
  if (m_templateId == QStringLiteral("ieee9-pf")) {
    network.insert(QStringLiteral("frequencyHz"), 60.0);
    buses = network.value(QStringLiteral("layoutBuses")).toList();
    QVariantMap nominalVoltageByBus;
    for (const QVariant &entry :
         network.value(QStringLiteral("baseComponents")).toList()) {
      const QVariantMap component = entry.toMap();
      const QString kind = component.value(QStringLiteral("kind")).toString();
      if (kind == QStringLiteral("source")) {
        const QString bus = component.value(QStringLiteral("bus")).toString();
        if (component.value(QStringLiteral("busType")).toString() ==
            QStringLiteral("Slack")) {
          sourceBus = bus;
          sourceVoltageV =
              component.value(QStringLiteral("voltageV")).toDouble();
        }
        nominalVoltageByBus.insert(bus,
                                   component.value(QStringLiteral("voltageV")));
        generators.push_back(QVariantMap{
            {QStringLiteral("id"), component.value(QStringLiteral("id"))},
            {QStringLiteral("name"), component.value(QStringLiteral("id"))},
            {QStringLiteral("bus"), bus},
            {QStringLiteral("activePowerKw"),
             component.value(QStringLiteral("activePowerKw"))},
            {QStringLiteral("reactivePowerKvar"),
             component.value(QStringLiteral("reactivePowerKvar"))},
            {QStringLiteral("ratedPowerKVA"),
             component.value(QStringLiteral("ratedPowerKVA"))},
            {QStringLiteral("voltageV"),
             component.value(QStringLiteral("voltageV"))}});
      } else if (kind == QStringLiteral("load")) {
        loads.push_back(QVariantMap{
            {QStringLiteral("id"), component.value(QStringLiteral("id"))},
            {QStringLiteral("bus"), component.value(QStringLiteral("bus"))},
            {QStringLiteral("activePowerKw"),
             component.value(QStringLiteral("activePowerMw")).toDouble() *
                 1000.0},
            {QStringLiteral("reactivePowerKvar"),
             component.value(QStringLiteral("reactivePowerMvar")).toDouble() *
                 1000.0}});
      } else if (kind == QStringLiteral("line")) {
        lines.push_back(component);
      } else if (kind == QStringLiteral("transformer")) {
        transformers.push_back(component);
        nominalVoltageByBus.insert(
            component.value(QStringLiteral("from")).toString(),
            component.value(QStringLiteral("nominalVoltagePrimaryV")));
        nominalVoltageByBus.insert(
            component.value(QStringLiteral("to")).toString(),
            component.value(QStringLiteral("nominalVoltageSecondaryV")));
      }
    }
    for (QVariant &entry : buses) {
      QVariantMap bus = entry.toMap();
      bus.insert(QStringLiteral("nominalVoltageV"),
                 nominalVoltageByBus.value(
                     bus.value(QStringLiteral("id")).toString(), 230000.0));
      entry = bus;
    }
    lines.append(network.value(QStringLiteral("extraLines")).toList());
    transformers.append(
        network.value(QStringLiteral("extraTransformers")).toList());
    for (const QVariant &entry :
         network.value(QStringLiteral("extraLoads")).toList()) {
      QVariantMap load = entry.toMap();
      load.insert(QStringLiteral("activePowerKw"),
                  load.value(QStringLiteral("activePowerMw"), 10.0).toDouble() *
                      1000.0);
      load.insert(
          QStringLiteral("reactivePowerKvar"),
          load.value(QStringLiteral("reactivePowerMvar"), 5.0).toDouble() *
              1000.0);
      loads.push_back(load);
    }
  } else {
    buses = network.value(QStringLiteral("buses")).toList();
    lines = network.value(QStringLiteral("lines")).toList();
    transformers = network.value(QStringLiteral("transformers")).toList();
    loads = network.value(QStringLiteral("loads")).toList();
    generators = network.value(QStringLiteral("generators")).toList();
    if (buses.isEmpty() &&
        !network.value(QStringLiteral("emt3Components")).toList().isEmpty()) {
      const QVariantMap translated =
          DpsimEmt3CaseGenerator::toNetworkConfiguration(network);
      const QStringList errors =
          translated.value(QStringLiteral("errors")).toStringList();
      if (!errors.isEmpty()) {
        reportError(
            QStringLiteral("Could not export CIM network"),
            errors.join(QLatin1Char('\n')),
            QStringLiteral(
                "Fix the highlighted component connections and try again."));
        return;
      }
      network = translated.value(QStringLiteral("configuration")).toMap();
      buses = network.value(QStringLiteral("buses")).toList();
      lines = network.value(QStringLiteral("lines")).toList();
      transformers = network.value(QStringLiteral("transformers")).toList();
      loads = network.value(QStringLiteral("loads")).toList();
      generators = network.value(QStringLiteral("generators")).toList();
    }
  }
  if (buses.size() < 2) {
    reportError(
        QStringLiteral("Could not export CIM network"),
        QStringLiteral("The current case has fewer than two buses."),
        QStringLiteral("Add or import a connected network before exporting."));
    return;
  }
  if (sourceBus.isEmpty() && !generators.isEmpty())
    sourceBus =
        generators.first().toMap().value(QStringLiteral("bus")).toString();
  if (sourceVoltageV <= 0.0) {
    for (const QVariant &entry : generators) {
      const QVariantMap generator = entry.toMap();
      if (generator.value(QStringLiteral("bus")).toString() == sourceBus) {
        sourceVoltageV = generator.value(QStringLiteral("voltageV")).toDouble();
        break;
      }
    }
  }
  if (sourceVoltageV <= 0.0)
    sourceVoltageV = buses.first()
                         .toMap()
                         .value(QStringLiteral("nominalVoltageV"), 20000.0)
                         .toDouble();
  const double frequency =
      network.value(QStringLiteral("frequencyHz"), 50.0).toDouble();

  auto cimId = [](QString id) {
    id.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_]")),
               QStringLiteral("_"));
    if (id.isEmpty() || id.front().isDigit())
      id.prepend(QStringLiteral("id_"));
    return id;
  };
  QSaveFile output(path);
  if (!output.open(QIODevice::WriteOnly | QIODevice::Text)) {
    reportError(QStringLiteral("Could not export CIM network"),
                output.errorString(),
                QStringLiteral("Choose a writable destination and try again."));
    return;
  }
  QXmlStreamWriter xml(&output);
  xml.setAutoFormatting(true);
  xml.writeStartDocument();
  xml.writeStartElement(QStringLiteral("rdf:RDF"));
  xml.writeNamespace(
      QStringLiteral("http://www.w3.org/1999/02/22-rdf-syntax-ns#"),
      QStringLiteral("rdf"));
  xml.writeNamespace(
      QStringLiteral("http://iec.ch/TC57/2012/CIM-schema-cim16#"),
      QStringLiteral("cim"));
  xml.writeNamespace(
      QStringLiteral("http://iec.ch/TC57/61970-552/ModelDescription/1#"),
      QStringLiteral("md"));
  auto beginObject = [&xml, &cimId](const QString &type, const QString &id) {
    xml.writeStartElement(QStringLiteral("cim:") + type);
    xml.writeAttribute(QStringLiteral("rdf:ID"), cimId(id));
  };
  auto value = [&xml](const QString &property, const QVariant &v) {
    xml.writeTextElement(QStringLiteral("cim:") + property, v.toString());
  };
  auto reference = [&xml](const QString &property, const QString &id) {
    xml.writeStartElement(QStringLiteral("cim:") + property);
    xml.writeAttribute(QStringLiteral("rdf:resource"),
                       QStringLiteral("#") + id);
    xml.writeEndElement();
  };
  auto terminal = [&](const QString &equipment, const QString &bus, int index) {
    const QString terminalId =
        cimId(equipment) + QStringLiteral("_terminal%1").arg(index);
    beginObject(QStringLiteral("Terminal"), terminalId);
    value(QStringLiteral("IdentifiedObject.name"), terminalId);
    reference(QStringLiteral("Terminal.ConductingEquipment"), cimId(equipment));
    reference(QStringLiteral("Terminal.TopologicalNode"), cimId(bus));
    value(QStringLiteral("ACDCTerminal.connected"), QStringLiteral("true"));
    value(QStringLiteral("ACDCTerminal.sequenceNumber"), index);
    xml.writeEndElement();
    return terminalId;
  };

  QMap<qint64, QString> baseVoltages;
  for (const QVariant &entry : buses) {
    const QVariantMap bus = entry.toMap();
    const qint64 voltage = qRound64(
        bus.value(QStringLiteral("nominalVoltageV"), 20000.0).toDouble());
    baseVoltages.insert(voltage, QStringLiteral("baseVoltage_%1").arg(voltage));
  }
  for (auto it = baseVoltages.cbegin(); it != baseVoltages.cend(); ++it) {
    beginObject(QStringLiteral("BaseVoltage"), it.value());
    value(QStringLiteral("IdentifiedObject.name"),
          QStringLiteral("%1 kV").arg(it.key() / 1000.0));
    value(QStringLiteral("BaseVoltage.nominalVoltage"), it.key() / 1000.0);
    xml.writeEndElement();
  }
  for (const QVariant &entry : buses) {
    const QVariantMap bus = entry.toMap();
    const QString id = bus.value(QStringLiteral("id")).toString();
    const qint64 voltage = qRound64(
        bus.value(QStringLiteral("nominalVoltageV"), 20000.0).toDouble());
    beginObject(QStringLiteral("TopologicalNode"), id);
    value(QStringLiteral("IdentifiedObject.name"),
          bus.value(QStringLiteral("name"), id));
    reference(QStringLiteral("TopologicalNode.BaseVoltage"),
              baseVoltages.value(voltage));
    xml.writeEndElement();
  }
  auto writeBranch = [&](const QVariant &entry, bool transformer) {
    const QVariantMap branch = entry.toMap();
    const QString id = branch.value(QStringLiteral("id")).toString();
    const QString from = branch.value(QStringLiteral("from")).toString();
    const QString to = branch.value(QStringLiteral("to")).toString();
    if (id.isEmpty() || from.isEmpty() || to.isEmpty())
      return false;
    beginObject(transformer ? QStringLiteral("PowerTransformer")
                            : QStringLiteral("ACLineSegment"),
                id);
    value(QStringLiteral("IdentifiedObject.name"),
          branch.value(QStringLiteral("name"), id));
    xml.writeEndElement();
    const QString terminal1 = terminal(id, from, 1);
    const QString terminal2 = terminal(id, to, 2);
    if (transformer) {
      const double rated =
          branch.value(QStringLiteral("ratedPowerVA"), 100e6).toDouble() / 1e6;
      const double r =
          branch.value(QStringLiteral("resistanceOhm"), 0.01).toDouble() / 2.0;
      const double x =
          2.0 * 3.14159265358979323846 * frequency *
          branch.value(QStringLiteral("inductanceH"), 1e-3).toDouble() / 2.0;
      const double fromV =
          branch.value(QStringLiteral("nominalVoltagePrimaryV"), 20000.0)
              .toDouble();
      const double toV =
          branch.value(QStringLiteral("nominalVoltageSecondaryV"), 20000.0)
              .toDouble();
      for (int i = 1; i <= 2; ++i) {
        const QString endId = cimId(id) + QStringLiteral("_end%1").arg(i);
        beginObject(QStringLiteral("PowerTransformerEnd"), endId);
        reference(QStringLiteral("PowerTransformerEnd.PowerTransformer"),
                  cimId(id));
        reference(QStringLiteral("PowerTransformerEnd.Terminal"),
                  i == 1 ? terminal1 : terminal2);
        value(QStringLiteral("PowerTransformerEnd.endNumber"), i);
        const double tapRatio =
            branch.value(QStringLiteral("ratioAbs"), 1.0).toDouble();
        value(QStringLiteral("PowerTransformerEnd.ratedU"),
              (i == 1 ? fromV * tapRatio : toV) / 1000.0);
        value(QStringLiteral("PowerTransformerEnd.ratedS"), rated);
        value(QStringLiteral("PowerTransformerEnd.r"), r);
        value(QStringLiteral("PowerTransformerEnd.x"), x);
        xml.writeEndElement();
      }
    } else {
      value(QStringLiteral("Conductor.length"), 1.0);
      value(QStringLiteral("ACLineSegment.r"),
            std::max(1e-6, branch.value(QStringLiteral("resistanceOhm"), 0.01)
                               .toDouble()));
      value(QStringLiteral("ACLineSegment.x"),
            2.0 * 3.14159265358979323846 * frequency *
                branch.value(QStringLiteral("inductanceH"), 1e-3).toDouble());
      value(QStringLiteral("ACLineSegment.bch"),
            2.0 * 3.14159265358979323846 * frequency *
                branch.value(QStringLiteral("capacitanceF"), 0.0).toDouble());
    }
    return true;
  };
  for (const QVariant &entry : lines)
    writeBranch(entry, false);
  for (const QVariant &entry : transformers)
    writeBranch(entry, true);

  for (const QVariant &entry : loads) {
    const QVariantMap load = entry.toMap();
    const QString id = load.value(QStringLiteral("id")).toString();
    const QString bus = load.value(QStringLiteral("bus")).toString();
    if (id.isEmpty() || bus.isEmpty())
      continue;
    beginObject(QStringLiteral("EnergyConsumer"), id);
    value(QStringLiteral("IdentifiedObject.name"),
          load.value(QStringLiteral("name"), id));
    const double pMW =
        load.contains(QStringLiteral("activePowerW"))
            ? load.value(QStringLiteral("activePowerW")).toDouble() / 1e6
            : load.value(QStringLiteral("activePowerKw"), 0.0).toDouble() /
                  1000.0;
    const double qMvar =
        load.contains(QStringLiteral("reactivePowerVar"))
            ? load.value(QStringLiteral("reactivePowerVar")).toDouble() / 1e6
            : load.value(QStringLiteral("reactivePowerKvar"), 0.0).toDouble() /
                  1000.0;
    value(QStringLiteral("EnergyConsumer.pfixed"), pMW);
    value(QStringLiteral("EnergyConsumer.qfixed"), qMvar);
    xml.writeEndElement();
    terminal(id, bus, 1);
  }
  for (const QVariant &entry : generators) {
    const QVariantMap generator = entry.toMap();
    const QString id = generator.value(QStringLiteral("id")).toString();
    const QString bus = generator.value(QStringLiteral("bus")).toString();
    if (id.isEmpty() || bus.isEmpty())
      continue;
    beginObject(QStringLiteral("SynchronousMachine"), id);
    value(QStringLiteral("IdentifiedObject.name"),
          generator.value(QStringLiteral("name"), id));
    const double pMW =
        generator.contains(QStringLiteral("activePowerW"))
            ? generator.value(QStringLiteral("activePowerW")).toDouble() / 1e6
            : generator.value(QStringLiteral("activePowerKw"), 0.0).toDouble() /
                  1000.0;
    const double qMvar =
        generator.contains(QStringLiteral("reactivePowerVar"))
            ? generator.value(QStringLiteral("reactivePowerVar")).toDouble() /
                  1e6
            : generator.value(QStringLiteral("reactivePowerKvar"), 0.0)
                      .toDouble() /
                  1000.0;
    const double ratedMVA =
        generator.contains(QStringLiteral("ratedPowerVA"))
            ? generator.value(QStringLiteral("ratedPowerVA")).toDouble() / 1e6
            : generator.value(QStringLiteral("ratedPowerKVA"), 100000.0)
                      .toDouble() /
                  1000.0;
    value(QStringLiteral("SynchronousMachine.p"), -pMW);
    value(QStringLiteral("SynchronousMachine.q"), -qMvar);
    value(QStringLiteral("RotatingMachine.ratedS"), ratedMVA);
    value(QStringLiteral("RotatingMachine.ratedU"),
          generator.value(QStringLiteral("voltageV"), 20000.0).toDouble() /
              1000.0);
    xml.writeEndElement();
    terminal(id, bus, 1);
  }
  if (!sourceBus.isEmpty()) {
    const QString id = QStringLiteral("DPsimReferenceGrid");
    beginObject(QStringLiteral("ExternalNetworkInjection"), id);
    value(QStringLiteral("IdentifiedObject.name"),
          QStringLiteral("Reference grid"));
    value(QStringLiteral("ExternalNetworkInjection.p"), 0.0);
    value(QStringLiteral("ExternalNetworkInjection.q"), 0.0);
    value(QStringLiteral("RotatingMachine.ratedS"), 1000.0);
    value(QStringLiteral("RotatingMachine.ratedU"), sourceVoltageV / 1000.0);
    xml.writeEndElement();
    terminal(id, sourceBus, 1);
  }
  xml.writeEndElement();
  xml.writeEndDocument();
  if (!output.commit()) {
    reportError(QStringLiteral("Could not export CIM network"),
                output.errorString(),
                QStringLiteral(
                    "Check the destination folder and available disk space."));
    return;
  }
  appendLog(QStringLiteral("Exported CIM RDF/XML network to %1").arg(path));
  m_status = QStringLiteral("CIM network exported");
  emit statusChanged();
}

void GuiController::importCim(const QUrl &fileUrl) {
  importCimFiles(QVariantList{QVariant::fromValue(fileUrl)});
}

void GuiController::importCimFiles(const QVariantList &fileUrls) {
  if (fileUrls.isEmpty()) {
    appendLog(QStringLiteral("CIM import cancelled."));
    return;
  }
  // Demo networks are distributed as a single ZIP so users can keep each
  // example together. Expand profiles into a temporary directory and feed
  // them through the exact same importer used for individual XML files.
  QVariantList expandedUrls;
  std::vector<std::unique_ptr<QTemporaryDir>> extractedArchives;
  bool hasArchive = false;
  for (const QVariant &fileValue : fileUrls) {
    const QUrl fileUrl = fileValue.toUrl();
    QString path = fileUrl.toLocalFile();
    if (path.isEmpty())
      path = fileValue.toString();
    if (QFileInfo(path).suffix().compare(QStringLiteral("zip"),
                                         Qt::CaseInsensitive) != 0) {
      expandedUrls.push_back(fileValue);
      continue;
    }
    hasArchive = true;
    auto extracted = std::make_unique<QTemporaryDir>();
    if (!extracted->isValid()) {
      reportError(QStringLiteral("Could not open CIM demo archive"),
                  QStringLiteral("A temporary folder could not be created."),
                  QStringLiteral("Check available disk space and try again."));
      return;
    }
    QProcess unzip;
    unzip.start(QStringLiteral("unzip"),
                {QStringLiteral("-qq"), QStringLiteral("-o"), path,
                 QStringLiteral("-d"), extracted->path()});
    if (!unzip.waitForStarted() || !unzip.waitForFinished(30000) ||
        unzip.exitStatus() != QProcess::NormalExit || unzip.exitCode() != 0) {
      reportError(QStringLiteral("Could not open CIM demo archive"),
                  QStringLiteral("%1").arg(unzip.errorString()),
                  QStringLiteral("Choose a valid CIM ZIP package."));
      return;
    }
    const qsizetype profileCountBefore = expandedUrls.size();
    QDirIterator iterator(extracted->path(),
                          {QStringLiteral("*.xml"), QStringLiteral("*.rdf")},
                          QDir::Files, QDirIterator::Subdirectories);
    while (iterator.hasNext())
      expandedUrls.push_back(
          QVariant::fromValue(QUrl::fromLocalFile(iterator.next())));
    if (expandedUrls.size() == profileCountBefore) {
      reportError(QStringLiteral("CIM demo archive is empty"),
                  QStringLiteral("No .xml or .rdf profile was found in %1.")
                      .arg(QFileInfo(path).fileName()),
                  QStringLiteral(
                      "Choose a CIM ZIP package containing RDF/XML profiles."));
      return;
    }
    extractedArchives.push_back(std::move(extracted));
  }
  if (hasArchive) {
    importCimFiles(expandedUrls);
    setMode(QStringLiteral("EMT"));
    return;
  }
  struct CimObject {
    QString type;
    QVariantMap fields;
  };
  QMap<QString, CimObject> objects;
  QStringList paths;
  auto localAttribute = [](const QXmlStreamAttributes &attributes,
                           const QString &name) {
    for (const auto &attribute : attributes)
      if (attribute.name().toString() == name ||
          attribute.qualifiedName().toString().endsWith(QLatin1Char(':') +
                                                        name))
        return attribute.value().toString();
    return QString{};
  };
  auto cleanReference = [](QString value) {
    value = value.trimmed();
    if (value.startsWith(QLatin1Char('#')))
      value.remove(0, 1);
    return value;
  };
  for (const QVariant &fileValue : fileUrls) {
    QUrl fileUrl = fileValue.toUrl();
    QString path = fileUrl.toLocalFile();
    if (path.isEmpty())
      path = fileValue.toString();
    if (path.isEmpty()) {
      reportError(QStringLiteral("Invalid CIM file selection"),
                  QStringLiteral("The selected item is not a local file."),
                  QStringLiteral(
                      "Choose one or more local CIM RDF/XML profile files."));
      return;
    }
    QFile input(path);
    if (!input.open(QIODevice::ReadOnly)) {
      reportError(
          QStringLiteral("Could not read CIM file"),
          QStringLiteral("%1: %2").arg(path, input.errorString()),
          QStringLiteral(
              "Choose readable CIM RDF/XML or CGMES XML profile files."));
      return;
    }
    paths.push_back(path);
    QXmlStreamReader xml(&input);
    QString objectId, objectType;
    QVariantMap fields;
    int objectDepth = -1;
    int depth = 0;
    while (!xml.atEnd()) {
      xml.readNext();
      if (xml.isStartElement()) {
        ++depth;
        const QString id =
            localAttribute(xml.attributes(), QStringLiteral("ID"));
        const QString about =
            localAttribute(xml.attributes(), QStringLiteral("about"));
        if (objectDepth < 0 && (!id.isEmpty() || !about.isEmpty())) {
          objectId = cleanReference(id.isEmpty() ? about : id);
          objectType = xml.name().toString();
          fields.clear();
          objectDepth = depth;
        } else if (objectDepth >= 0 && depth == objectDepth + 1) {
          QString key = xml.name().toString();
          const qsizetype dot = key.lastIndexOf(QLatin1Char('.'));
          if (dot >= 0)
            key = key.mid(dot + 1);
          QString value =
              localAttribute(xml.attributes(), QStringLiteral("resource"));
          if (value.isEmpty())
            value =
                localAttribute(xml.attributes(), QStringLiteral("resourceURI"));
          if (value.isEmpty())
            value = localAttribute(xml.attributes(), QStringLiteral("value"));
          if (value.isEmpty()) {
            value = xml.readElementText(QXmlStreamReader::IncludeChildElements);
            --depth;
          }
          value = cleanReference(value);
          if (!fields.contains(key)) {
            fields.insert(key, value);
          } else {
            QVariantList values = fields.value(key).toList();
            if (values.isEmpty())
              values.push_back(fields.value(key));
            values.push_back(value);
            fields.insert(key, values);
          }
        }
      } else if (xml.isEndElement()) {
        if (objectDepth == depth) {
          if (!objectId.isEmpty()) {
            CimObject &object = objects[objectId];
            const auto isGenericEquipmentType = [](const QString &type) {
              return type == QStringLiteral("Equipment") ||
                     type == QStringLiteral("ConductingEquipment") ||
                     type == QStringLiteral("PowerSystemResource") ||
                     type == QStringLiteral("IdentifiedObject");
            };
            if (object.type.isEmpty() || (isGenericEquipmentType(object.type) &&
                                          !isGenericEquipmentType(objectType)))
              object.type = objectType;
            for (auto field = fields.cbegin(); field != fields.cend(); ++field)
              object.fields.insert(field.key(), field.value());
          }
          objectId.clear();
          objectType.clear();
          fields.clear();
          objectDepth = -1;
        }
        --depth;
      }
    }
    if (xml.hasError()) {
      reportError(QStringLiteral("Invalid CIM XML"),
                  QStringLiteral("%1: %2").arg(path, xml.errorString()),
                  QStringLiteral("Check that all selected CIM profile files "
                                 "are well-formed RDF/XML."));
      return;
    }
  }
  auto numeric = [](const QVariantMap &map, const QStringList &keys,
                    double fallback = 0.0) {
    for (const QString &key : keys) {
      bool ok = false;
      const double value = map.value(key).toString().toDouble(&ok);
      if (ok && std::isfinite(value))
        return value;
    }
    return fallback;
  };
  QVariantList buses, lines, transformers, loads, generators;
  QMap<QString, QString> names;
  QMap<QString, QVariantMap> objectFields;
  for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
    names.insert(it.key(), it->fields.value(QStringLiteral("name")).toString());
    objectFields.insert(it.key(), it->fields);
  }
  auto nominalVoltageForNode = [&](const QString &nodeId) {
    const QVariantMap node = objectFields.value(nodeId);
    double voltage = numeric(
        node, {QStringLiteral("nominalVoltage"), QStringLiteral("voltage")});
    QString container =
        node.value(QStringLiteral("ConnectivityNodeContainer")).toString();
    if (container.isEmpty())
      container =
          node.value(QStringLiteral("ConnectivityNodeContainerId")).toString();
    QString baseVoltageId =
        node.value(QStringLiteral("BaseVoltage")).toString();
    QSet<QString> visitedContainers;
    for (int depth = 0; baseVoltageId.isEmpty() && !container.isEmpty() &&
                        depth < 5 && !visitedContainers.contains(container);
         ++depth) {
      visitedContainers.insert(container);
      const QVariantMap containerFields = objectFields.value(container);
      baseVoltageId =
          containerFields.value(QStringLiteral("BaseVoltage")).toString();
      QString parent =
          containerFields.value(QStringLiteral("ConnectivityNodeContainer"))
              .toString();
      if (parent.isEmpty())
        parent =
            containerFields.value(QStringLiteral("VoltageLevel")).toString();
      container = parent;
    }
    if (voltage <= 0)
      voltage = numeric(objectFields.value(baseVoltageId),
                        {QStringLiteral("nominalVoltage")});
    if (voltage > 0 && voltage <= 1000.0)
      voltage *= 1000.0; // CGMES BaseVoltage.nominalVoltage is in kV.
    return voltage > 0 ? voltage : 20e3;
  };
  bool hasTopologicalNodes = false;
  for (auto it = objects.cbegin(); it != objects.cend(); ++it)
    hasTopologicalNodes =
        hasTopologicalNodes || it->type == QStringLiteral("TopologicalNode");
  QMap<QString, QString> connectivityToTopology;
  for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
    if (it->type != QStringLiteral("ConnectivityNode"))
      continue;
    const QString topologicalNode =
        it->fields.value(QStringLiteral("TopologicalNode")).toString();
    if (!topologicalNode.isEmpty())
      connectivityToTopology.insert(it.key(), topologicalNode);
  }
  QStringList nodeIds;
  for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
    const bool isSelectedNode =
        hasTopologicalNodes
            ? (it->type == QStringLiteral("TopologicalNode") ||
               (it->type == QStringLiteral("ConnectivityNode") &&
                !connectivityToTopology.contains(it.key())))
            : it->type == QStringLiteral("ConnectivityNode");
    if (!isSelectedNode)
      continue;
    nodeIds.push_back(it.key());
    const double nominalV = nominalVoltageForNode(it.key());
    buses.push_back(
        QVariantMap{{QStringLiteral("id"), it.key()},
                    {QStringLiteral("name"), names.value(it.key(), it.key())},
                    {QStringLiteral("nominalVoltageV"), nominalV}});
  }
  const double busCount = std::max<qsizetype>(1, nodeIds.size());
  for (qsizetype i = 0; i < buses.size(); ++i) {
    QVariantMap bus = buses[i].toMap();
    const double angle = 2.0 * 3.14159265358979323846 * i / busCount;
    bus.insert(QStringLiteral("x"), 0.5 + 0.39 * std::cos(angle));
    bus.insert(QStringLiteral("y"), 0.5 + 0.39 * std::sin(angle));
    buses[i] = bus;
  }
  QMap<QString, QStringList> equipmentBuses;
  QMap<QString, QString> terminalBuses;
  QMap<QString, QVariantList> transformerEnds;
  // CIM commonly writes the terminal-to-node relation only from the
  // TopologicalNode side (TopologicalNode.Terminal). Preserve and resolve
  // those repeated inverse links as well as the direct Terminal.TopologicalNode
  // property emitted by some CGMES exporters.
  auto referenceList = [](const QVariant &value) {
    const QVariantList values = value.toList();
    return values.isEmpty() && value.isValid() ? QVariantList{value} : values;
  };
  for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
    if (it->type != QStringLiteral("TopologicalNode") &&
        it->type != QStringLiteral("ConnectivityNode"))
      continue;
    for (const QVariant &terminal :
         referenceList(it->fields.value(QStringLiteral("Terminal"))))
      terminalBuses.insert(terminal.toString(), it.key());
  }
  for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
    if (it->type == QStringLiteral("PowerTransformerEnd")) {
      const QString transformer =
          it->fields.value(QStringLiteral("PowerTransformer")).toString();
      if (!transformer.isEmpty())
        transformerEnds[transformer].push_back(it->fields);
      continue;
    }
    if (it->type != QStringLiteral("Terminal"))
      continue;
    const QString equipment =
        it->fields.value(QStringLiteral("ConductingEquipment")).toString();
    const QString connected =
        it->fields.value(QStringLiteral("connected")).toString();
    if (connected.compare(QStringLiteral("false"), Qt::CaseInsensitive) == 0)
      continue;
    QString node =
        it->fields.value(QStringLiteral("TopologicalNode")).toString();
    if (node.isEmpty())
      node = it->fields.value(QStringLiteral("ConnectivityNode")).toString();
    if (node.isEmpty())
      node = terminalBuses.value(it.key());
    if (connectivityToTopology.contains(node))
      node = connectivityToTopology.value(node);
    if (!nodeIds.contains(node))
      continue; // Profile sets can reference terminals absent from their TP.
    if (!equipment.isEmpty() && !node.isEmpty()) {
      equipmentBuses[equipment].push_back(node);
      terminalBuses.insert(it.key(), node);
    }
  }
  auto valueOf = [&](const QString &id, const QStringList &keys,
                     double fallback = 0.0) {
    return numeric(objectFields.value(id), keys, fallback);
  };
  auto cimVoltageV = [](double value) {
    return value > 0 && value <= 1000.0 ? value * 1000.0 : value;
  };
  auto cimPowerW = [](double value) {
    return value * 1e6; // CIM ActivePower/ReactivePower values are MW/Mvar.
  };
  auto cimApparentPowerVA = [](double value) {
    return value > 0 && value <= 1e6 ? value * 1e6 : value;
  };
  struct CimMachine {
    QString id, name, bus;
    double rated = 0.0, active = 0.0, reactive = 0.0, voltage = 0.0,
           referencePriority = 0.0;
    bool externalInjection = false;
  };
  std::vector<CimMachine> machines;
  QString sourceBus;
  QString sourceMachineId;
  double sourceVoltageKv = 20.0;
  int loadIndex = 0, generatorIndex = 0;
  for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
    const QStringList connected = equipmentBuses.value(it.key());
    const QString type = it->type;
    const QVariantMap f = it->fields;
    if (f.value(QStringLiteral("inService"))
            .toString()
            .compare(QStringLiteral("false"), Qt::CaseInsensitive) == 0)
      continue;
    if (type == QStringLiteral("ACLineSegment") && connected.size() >= 2) {
      const double x = valueOf(it.key(), {QStringLiteral("x")}, 0.01);
      const double b =
          valueOf(it.key(), {QStringLiteral("bch"), QStringLiteral("bch1")});
      const double frequency = numeric(f, {QStringLiteral("frequency")}, 50.0);
      lines.push_back(QVariantMap{
          {QStringLiteral("id"), it.key()},
          {QStringLiteral("name"), names.value(it.key(), it.key())},
          {QStringLiteral("from"), connected[0]},
          {QStringLiteral("to"), connected[1]},
          {QStringLiteral("resistanceOhm"),
           std::max(1e-6, valueOf(it.key(), {QStringLiteral("r")}, 0.01))},
          {QStringLiteral("inductanceH"),
           x / (2.0 * 3.14159265358979323846 * frequency)},
          {QStringLiteral("capacitanceF"),
           b / (2.0 * 3.14159265358979323846 * frequency)}});
    } else if ((type == QStringLiteral("EnergyConsumer") ||
                type == QStringLiteral("ConformLoad") ||
                type == QStringLiteral("NonConformLoad")) &&
               !connected.isEmpty()) {
      loads.push_back(QVariantMap{
          {QStringLiteral("id"), it.key()},
          {QStringLiteral("name"), names.value(it.key(), it.key())},
          {QStringLiteral("bus"), connected.first()},
          {QStringLiteral("activePowerKw"),
           valueOf(it.key(), {QStringLiteral("pfixed"), QStringLiteral("p")}) *
               1000.0},
          {QStringLiteral("reactivePowerKvar"),
           valueOf(it.key(), {QStringLiteral("qfixed"), QStringLiteral("q")}) *
               1000.0}});
      ++loadIndex;
    } else if ((type == QStringLiteral("SynchronousMachine") ||
                type == QStringLiteral("EquivalentInjection") ||
                type == QStringLiteral("ExternalNetworkInjection")) &&
               !connected.isEmpty()) {
      const double rated = cimApparentPowerVA(
          valueOf(it.key(), {QStringLiteral("ratedS")}, 100.0));
      const double active = cimPowerW(
          valueOf(it.key(), {QStringLiteral("p"), QStringLiteral("targetP")}));
      const double reactive = cimPowerW(
          valueOf(it.key(), {QStringLiteral("q"), QStringLiteral("targetQ")}));
      const double voltage =
          cimVoltageV(valueOf(it.key(), {QStringLiteral("ratedU")},
                              nominalVoltageForNode(connected.first())));
      const double activeSetpoint = std::max(0.0, -active);
      const double apparentSetpoint = std::hypot(activeSetpoint, reactive);
      machines.push_back(
          {it.key(), names.value(it.key(), it.key()), connected.first(),
           std::max(rated, apparentSetpoint), activeSetpoint, -reactive,
           voltage, valueOf(it.key(), {QStringLiteral("referencePriority")}),
           type == QStringLiteral("ExternalNetworkInjection")});
    } else if (type == QStringLiteral("PowerTransformer") &&
               connected.size() >= 2) {
      double primary = nominalVoltageForNode(connected[0]);
      double secondary = nominalVoltageForNode(connected[1]);
      QString fromBus = connected[0], toBus = connected[1];
      double resistance = 0.01, reactance = 1e-3, ratedPower = 100e6;
      double transformerRatioAbs = 1.0;
      QVariantList ends = transformerEnds.value(it.key());
      std::sort(
          ends.begin(), ends.end(),
          [](const QVariant &left, const QVariant &right) {
            return left.toMap().value(QStringLiteral("endNumber")).toInt() <
                   right.toMap().value(QStringLiteral("endNumber")).toInt();
          });
      if (ends.size() >= 2) {
        const QVariantMap first = ends[0].toMap();
        const QVariantMap second = ends[1].toMap();
        const QString firstNode = terminalBuses.value(
            first.value(QStringLiteral("Terminal")).toString());
        const QString secondNode = terminalBuses.value(
            second.value(QStringLiteral("Terminal")).toString());
        if (!firstNode.isEmpty() && !secondNode.isEmpty()) {
          fromBus = firstNode;
          toBus = secondNode;
          primary = nominalVoltageForNode(firstNode);
          secondary = nominalVoltageForNode(secondNode);
        }
        primary = cimVoltageV(
            numeric(first, {QStringLiteral("ratedU")}, primary / 1000.0));
        secondary = cimVoltageV(
            numeric(second, {QStringLiteral("ratedU")}, secondary / 1000.0));
        resistance = numeric(first, {QStringLiteral("r")}, resistance) +
                     numeric(second, {QStringLiteral("r")});
        reactance = numeric(first, {QStringLiteral("x")}, reactance) +
                    numeric(second, {QStringLiteral("x")});
        const double primaryBase = nominalVoltageForNode(fromBus);
        const double secondaryBase = nominalVoltageForNode(toBus);
        const double primaryTap =
            primaryBase > 0.0 ? primary / primaryBase : 1.0;
        const double secondaryTap =
            secondaryBase > 0.0 ? secondary / secondaryBase : 1.0;
        transformerRatioAbs = primaryTap / secondaryTap;
        ratedPower = cimApparentPowerVA(
            std::max(numeric(first, {QStringLiteral("ratedS")}),
                     numeric(second, {QStringLiteral("ratedS")})));
        if (ratedPower <= 0)
          ratedPower = 100e6;
      }
      transformers.push_back(
          QVariantMap{{QStringLiteral("id"), it.key()},
                      {QStringLiteral("name"), names.value(it.key(), it.key())},
                      {QStringLiteral("from"), fromBus},
                      {QStringLiteral("to"), toBus},
                      {QStringLiteral("nominalVoltagePrimaryV"), primary},
                      {QStringLiteral("nominalVoltageSecondaryV"), secondary},
                      {QStringLiteral("ratioAbs"), transformerRatioAbs},
                      {QStringLiteral("ratedPowerVA"), ratedPower},
                      {QStringLiteral("resistanceOhm"), resistance},
                      {QStringLiteral("inductanceH"),
                       reactance / (2.0 * 3.14159265358979323846 * 50.0)}});
    }
  }
  if (!machines.empty()) {
    const bool hasReferencePriority = std::any_of(
        machines.cbegin(), machines.cend(), [](const CimMachine &machine) {
          return machine.referencePriority > 0;
        });
    const auto slack = std::max_element(
        machines.cbegin(), machines.cend(),
        [hasReferencePriority](const CimMachine &left,
                               const CimMachine &right) {
          if (hasReferencePriority &&
              left.referencePriority != right.referencePriority)
            return left.referencePriority < right.referencePriority;
          if (!hasReferencePriority &&
              left.externalInjection != right.externalInjection)
            return !left.externalInjection;
          return left.rated < right.rated;
        });
    sourceBus = slack->bus;
    sourceMachineId = slack->id;
    sourceVoltageKv = slack->voltage / 1000.0;
    for (auto it = machines.cbegin(); it != machines.cend(); ++it) {
      if (it == slack || it->bus == slack->bus)
        continue;
      generators.push_back(
          QVariantMap{{QStringLiteral("id"), it->id},
                      {QStringLiteral("name"), it->name},
                      {QStringLiteral("bus"), it->bus},
                      {QStringLiteral("ratedPowerVA"), it->rated},
                      {QStringLiteral("activePowerW"), it->active},
                      {QStringLiteral("reactivePowerVar"), it->reactive},
                      {QStringLiteral("voltageV"), it->voltage}});
      ++generatorIndex;
    }
  }
  QMap<QString, QStringList> networkAdjacency;
  auto addNetworkEdge = [&](const QVariantMap &branch) {
    const QString from = branch.value(QStringLiteral("from")).toString();
    const QString to = branch.value(QStringLiteral("to")).toString();
    networkAdjacency[from].push_back(to);
    networkAdjacency[to].push_back(from);
  };
  for (const QVariant &branch : lines)
    addNetworkEdge(branch.toMap());
  for (const QVariant &branch : transformers)
    addNetworkEdge(branch.toMap());
  QSet<QString> energizedBuses;
  if (!sourceBus.isEmpty()) {
    QStringList pending{sourceBus};
    while (!pending.isEmpty()) {
      const QString bus = pending.takeLast();
      if (energizedBuses.contains(bus))
        continue;
      energizedBuses.insert(bus);
      for (const QString &neighbor : networkAdjacency.value(bus))
        if (!energizedBuses.contains(neighbor))
          pending.push_back(neighbor);
    }
  }
  if (!energizedBuses.isEmpty()) {
    const qsizetype originalBusCount = buses.size();
    auto filterBranches = [&](QVariantList &branches) {
      QVariantList connected;
      for (const QVariant &value : branches) {
        const QVariantMap branch = value.toMap();
        if (energizedBuses.contains(
                branch.value(QStringLiteral("from")).toString()) &&
            energizedBuses.contains(
                branch.value(QStringLiteral("to")).toString()))
          connected.push_back(value);
      }
      branches = connected;
    };
    filterBranches(lines);
    filterBranches(transformers);
    auto filterDevices = [&](QVariantList &devices, const QString &busKey) {
      QVariantList connected;
      for (const QVariant &value : devices)
        if (energizedBuses.contains(value.toMap().value(busKey).toString()))
          connected.push_back(value);
      devices = connected;
    };
    filterDevices(loads, QStringLiteral("bus"));
    filterDevices(generators, QStringLiteral("bus"));
    QVariantList connectedBuses;
    for (const QVariant &value : buses)
      if (energizedBuses.contains(
              value.toMap().value(QStringLiteral("id")).toString()))
        connectedBuses.push_back(value);
    buses = connectedBuses;
    const qsizetype removedBuses = originalBusCount - buses.size();
    if (removedBuses > 0)
      appendLog(
          QStringLiteral("CIM import skipped %1 bus(es) outside the selected "
                         "reference-connected island.")
              .arg(removedBuses));
  }
  if (buses.size() < 2 || (lines.isEmpty() && transformers.isEmpty()) ||
      sourceBus.isEmpty()) {
    qsizetype topologicalNodeCount = 0;
    qsizetype terminalCount = 0;
    QStringList equipmentConnections;
    for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
      if (it->type == QStringLiteral("TopologicalNode"))
        ++topologicalNodeCount;
      if (it->type == QStringLiteral("Terminal"))
        ++terminalCount;
    }
    for (auto it = equipmentBuses.cbegin(); it != equipmentBuses.cend(); ++it)
      equipmentConnections.push_back(QStringLiteral("%1:%2")
                                         .arg(objects.value(it.key()).type)
                                         .arg(it.value().size()));
    reportError(
        QStringLiteral("CIM network is incomplete"),
        QStringLiteral(
            "Found %1 buses, %2 lines, %3 transformers, %4 loads, and %5 "
            "generators from %6 parsed objects (%7 topological nodes, %8 "
            "terminals, %9 linked equipment across %10 terminal-to-node "
            "links [%11]). A reference machine, two "
            "connected buses, and at least one line or transformer are "
            "required.")
            .arg(buses.size())
            .arg(lines.size())
            .arg(transformers.size())
            .arg(loadIndex)
            .arg(generatorIndex)
            .arg(objects.size())
            .arg(topologicalNodeCount)
            .arg(terminalCount)
            .arg(equipmentBuses.size())
            .arg(terminalBuses.size())
            .arg(equipmentConnections.join(QStringLiteral(", "))),
        QStringLiteral(
            "Check terminal to connectivity-node links, branch equipment, and "
            "the synchronous machine reference/slack designation."));
    return;
  }
  QVariantMap config{{QStringLiteral("buses"), buses},
                     {QStringLiteral("lines"), lines},
                     {QStringLiteral("transformers"), transformers},
                     {QStringLiteral("loads"), loads},
                     {QStringLiteral("generators"), generators},
                     {QStringLiteral("sourceBus"), sourceBus},
                     {QStringLiteral("slackMachineId"), sourceMachineId},
                     {QStringLiteral("sourceVoltageKv"), sourceVoltageKv},
                     {QStringLiteral("frequencyHz"), 50.0},
                     {QStringLiteral("simulationTimeSeconds"), 0.02},
                     {QStringLiteral("timeStepSeconds"), 50e-6},
                     {QStringLiteral("plotBus"), sourceBus},
                     {QStringLiteral("plotLine"),
                      lines.isEmpty()
                          ? QString{}
                          : lines.first().toMap().value(QStringLiteral("id"))}};
  m_configuration = config;
  setMode(QStringLiteral("PF"));
  setTemplateId(QStringLiteral("cim-import"));
  emit configurationChanged();
  appendLog(QStringLiteral("Imported %1 CIM profile file(s): %2 buses, %3 "
                           "lines, %4 transformers, %5 loads, %6 generator "
                           "units.")
                .arg(paths.size())
                .arg(buses.size())
                .arg(lines.size())
                .arg(transformers.size())
                .arg(loads.size())
                .arg(generators.size()));
}

void GuiController::setTheme(const QString &theme) {
  if (m_theme == theme)
    return;
  m_theme = theme;
  emit themeChanged();
}

void GuiController::runSimulation() {
  if (m_running || m_previewing)
    return;
  // Remove the previous run from the result dock immediately. The new results
  // are published together when the current run completes, so old curves are
  // never mistaken for this run while it is computing.
  invalidateResults();
  QVariantMap configuration = m_configuration;
  const QVariantMap validation =
      NetworkValidator::validate(m_mode, m_templateId, configuration);
  const QStringList validationErrors =
      validation.value(QStringLiteral("errors")).toStringList();
  const QStringList validationWarnings =
      validation.value(QStringLiteral("warnings")).toStringList();
  for (const QString &warning : validationWarnings)
    appendLog(QStringLiteral("Warning: %1").arg(warning));
  const QStringList errorComponentIds =
      validation.value(QStringLiteral("errorComponentIds")).toStringList();
  if (m_validationComponentIds != errorComponentIds) {
    m_validationComponentIds = errorComponentIds;
    emit validationChanged();
  }
  const auto highlightComponentsForErrors =
      [this, &configuration](const QStringList &issues) {
        QSet<QString> componentIds(m_validationComponentIds.cbegin(),
                                   m_validationComponentIds.cend());
        const QStringList modelIds = modelIdentifiers(configuration);
        for (const QString &id : modelIds)
          for (const QString &issue : issues)
            if (issue.contains(id, Qt::CaseInsensitive)) {
              componentIds.insert(id);
              break;
            }
        QStringList updatedIds = componentIds.values();
        updatedIds.sort(Qt::CaseInsensitive);
        if (m_validationComponentIds != updatedIds) {
          m_validationComponentIds = updatedIds;
          emit validationChanged();
        }
      };
  if (!validationErrors.isEmpty()) {
    m_status = QStringLiteral("Model needs correction before simulation");
    emit statusChanged();
    const double timeStep =
        configuration.value(QStringLiteral("timeStepSeconds"), 0.0).toDouble();
    const double duration =
        configuration.value(QStringLiteral("simulationTimeSeconds"), 0.0)
            .toDouble();
    reportError(
        QStringLiteral("Check the model before running"),
        QStringLiteral("Pre-run checks found %1 issue(s).\n\n%2\n\nModel: "
                       "%3\nMode: %4\nTimestep: %5 s\nRuntime: %6 s")
            .arg(validationErrors.size())
            .arg(validationErrors.join(QLatin1Char('\n')))
            .arg(m_templateId, m_mode)
            .arg(timeStep)
            .arg(duration),
        QStringLiteral("Correct the listed issue and run the simulation "
                       "again. Component IDs are included when an issue can "
                       "be tied to a component."));
    return;
  }
  if (m_templateId == QStringLiteral("emt3-canvas")) {
    if (m_mode == QStringLiteral("EMT")) {
      const QVariantMap generated =
          DpsimEmt3CaseGenerator::generate(configuration);
      for (const QString &warning :
           generated.value(QStringLiteral("warnings")).toStringList())
        appendLog(QStringLiteral("Warning: %1").arg(warning));
      const QStringList errors =
          generated.value(QStringLiteral("errors")).toStringList();
      if (!errors.isEmpty()) {
        highlightComponentsForErrors(errors);
        m_status = QStringLiteral("Canvas case needs correction");
        emit statusChanged();
        reportError(
            QStringLiteral("The model needs a correction"),
            errors.join(QLatin1Char('\n')),
            QStringLiteral("Check the highlighted component connections and "
                           "parameters, then run again."));
        return;
      }
      configuration.insert(QStringLiteral("_generatedCppSource"),
                           generated.value(QStringLiteral("source")));
    } else {
      const QVariantMap translated =
          DpsimEmt3CaseGenerator::toNetworkConfiguration(configuration);
      const QStringList errors =
          translated.value(QStringLiteral("errors")).toStringList();
      if (!errors.isEmpty()) {
        highlightComponentsForErrors(errors);
        reportError(
            QStringLiteral("This model needs PF/DP compatible blocks"),
            errors.join(QLatin1Char('\n')),
            QStringLiteral(
                "Use one slack source, supported PiLine/RX/half-decoupling "
                "branches and transformers, PV ideal synchronous generators, "
                "R/L passives, grounded capacitors and shunts, switches, P/Q "
                "loads, current sources, or supported P/Q inverter blocks. "
                "Bus-to-bus resistors are supported."));
        return;
      }
      configuration.insert(QStringLiteral("_canvasNetworkConfiguration"),
                           translated.value(QStringLiteral("configuration")));
    }
  }
  const bool benchmarkNetwork = m_templateId == QStringLiteral("ieee9-pf") ||
                                m_templateId == QStringLiteral("ieee39") ||
                                m_templateId == QStringLiteral("ieee118") ||
                                m_templateId == QStringLiteral("cim-import");
  const bool hasAddedComponents =
      !configuration.value(QStringLiteral("emt3Components")).toList().isEmpty();
  const bool hasScheduledEvents =
      !configuration.value(QStringLiteral("events")).toList().isEmpty();
  const bool useNetworkBackendForIeee9Dynamic =
      m_templateId == QStringLiteral("ieee9-pf") &&
      m_mode != QStringLiteral("PF");
  if (benchmarkNetwork && (hasAddedComponents || hasScheduledEvents ||
                           useNetworkBackendForIeee9Dynamic)) {
    QVariantMap networkInput = configuration;
    if (m_templateId == QStringLiteral("ieee9-pf")) {
      QVariantList buses =
          configuration.value(QStringLiteral("layoutBuses")).toList();
      const QVariantList base =
          configuration.value(QStringLiteral("baseComponents")).toList();
      QVariantMap nominalVoltages;
      QVariantList lines, transformers, loads, generators;
      QString sourceBus;
      double sourceVoltage = 0.0;
      for (const QVariant &value : base) {
        const QVariantMap component = value.toMap();
        const QString kind = component.value(QStringLiteral("kind")).toString();
        const QString id = component.value(QStringLiteral("id")).toString();
        if (kind == QStringLiteral("source")) {
          const QString bus = component.value(QStringLiteral("bus")).toString();
          const double voltage =
              component.value(QStringLiteral("voltageV")).toDouble();
          nominalVoltages.insert(bus, voltage);
          if (component.value(QStringLiteral("busType")).toString() ==
              QStringLiteral("Slack")) {
            sourceBus = bus;
            sourceVoltage = voltage;
          } else {
            const double activePowerW =
                component.value(QStringLiteral("activePowerKw")).toDouble() *
                1000.0;
            const double reactivePowerVar =
                component.value(QStringLiteral("reactivePowerKvar"))
                    .toDouble() *
                1000.0;
            const double ratedPowerVA = std::max(
                component.value(QStringLiteral("ratedPowerKVA")).toDouble() *
                    1000.0,
                std::hypot(activePowerW, reactivePowerVar) * 1.01);
            generators.push_back(QVariantMap{
                {QStringLiteral("id"), id},
                {QStringLiteral("bus"), bus},
                {QStringLiteral("ratedPowerVA"), ratedPowerVA},
                {QStringLiteral("activePowerW"), activePowerW},
                {QStringLiteral("reactivePowerVar"), reactivePowerVar},
                {QStringLiteral("voltageV"), voltage}});
          }
        } else if (kind == QStringLiteral("load")) {
          loads.push_back(QVariantMap{
              {QStringLiteral("id"), id},
              {QStringLiteral("bus"), component.value(QStringLiteral("bus"))},
              {QStringLiteral("activePowerKw"),
               component.value(QStringLiteral("activePowerMw")).toDouble() *
                   1000.0},
              {QStringLiteral("reactivePowerKvar"),
               component.value(QStringLiteral("reactivePowerMvar")).toDouble() *
                   1000.0}});
        } else if (kind == QStringLiteral("line")) {
          lines.push_back(QVariantMap{
              {QStringLiteral("id"), id},
              {QStringLiteral("from"), component.value(QStringLiteral("from"))},
              {QStringLiteral("to"), component.value(QStringLiteral("to"))},
              {QStringLiteral("resistanceOhm"),
               component.value(QStringLiteral("resistanceOhm"))},
              {QStringLiteral("inductanceH"),
               component.value(QStringLiteral("inductanceH"))},
              {QStringLiteral("capacitanceF"),
               component.value(QStringLiteral("capacitanceF"))}});
        } else if (kind == QStringLiteral("transformer")) {
          transformers.push_back(QVariantMap{
              {QStringLiteral("id"), id},
              {QStringLiteral("from"), component.value(QStringLiteral("from"))},
              {QStringLiteral("to"), component.value(QStringLiteral("to"))},
              {QStringLiteral("nominalVoltagePrimaryV"),
               component.value(QStringLiteral("nominalVoltagePrimaryV"))},
              {QStringLiteral("nominalVoltageSecondaryV"),
               component.value(QStringLiteral("nominalVoltageSecondaryV"))},
              {QStringLiteral("ratedPowerVA"), 100e6},
              {QStringLiteral("ratioAbs"),
               component.value(QStringLiteral("ratioAbs"))},
              {QStringLiteral("resistanceOhm"),
               component.value(QStringLiteral("resistanceOhm"))},
              {QStringLiteral("inductanceH"),
               component.value(QStringLiteral("inductanceH"))}});
          nominalVoltages.insert(
              component.value(QStringLiteral("from")).toString(),
              component.value(QStringLiteral("nominalVoltagePrimaryV")));
          nominalVoltages.insert(
              component.value(QStringLiteral("to")).toString(),
              component.value(QStringLiteral("nominalVoltageSecondaryV")));
        }
      }
      for (QVariant &value : buses) {
        QVariantMap bus = value.toMap();
        bus.insert(QStringLiteral("nominalVoltageV"),
                   nominalVoltages.value(
                       bus.value(QStringLiteral("id")).toString(), 230000.0));
        value = bus;
      }
      const QVariantList extraBuses =
          configuration.value(QStringLiteral("extraBuses")).toList();
      for (const QVariant &value : extraBuses) {
        QVariantMap bus = value.toMap();
        const QString id = bus.value(QStringLiteral("id")).toString();
        buses.push_back(QVariantMap{
            {QStringLiteral("id"), id},
            {QStringLiteral("name"), QStringLiteral("Bus %1").arg(id.mid(3))},
            {QStringLiteral("nominalVoltageV"),
             bus.value(QStringLiteral("baseVoltageKv"), 230.0).toDouble() *
                 1000.0},
            {QStringLiteral("x"), 0.5},
            {QStringLiteral("y"), 0.5}});
      }
      for (const QVariant &value :
           configuration.value(QStringLiteral("extraLines")).toList()) {
        QVariantMap line = value.toMap();
        line.insert(QStringLiteral("capacitanceF"),
                    line.value(QStringLiteral("capacitanceF"), 1e-6));
        lines.push_back(line);
      }
      for (const QVariant &value :
           configuration.value(QStringLiteral("extraTransformers")).toList())
        transformers.push_back(value);
      for (const QVariant &value :
           configuration.value(QStringLiteral("extraLoads")).toList()) {
        QVariantMap load = value.toMap();
        load.insert(
            QStringLiteral("activePowerKw"),
            load.value(QStringLiteral("activePowerMw"), 10.0).toDouble() *
                1000.0);
        load.insert(
            QStringLiteral("reactivePowerKvar"),
            load.value(QStringLiteral("reactivePowerMvar"), 5.0).toDouble() *
                1000.0);
        loads.push_back(load);
      }
      networkInput.insert(QStringLiteral("buses"), buses);
      networkInput.insert(QStringLiteral("lines"), lines);
      networkInput.insert(QStringLiteral("transformers"), transformers);
      networkInput.insert(QStringLiteral("loads"), loads);
      networkInput.insert(QStringLiteral("generators"), generators);
      networkInput.insert(QStringLiteral("sourceBus"), sourceBus);
      networkInput.insert(QStringLiteral("sourceVoltageKv"),
                          sourceVoltage / 1000.0);
      networkInput.insert(QStringLiteral("plotLine"),
                          QStringLiteral("baseLine54"));
      networkInput.insert(QStringLiteral("frequencyHz"), 60.0);
    }
    networkInput.insert(QStringLiteral("_mergeExistingNetwork"), true);
    const QVariantMap translated =
        DpsimEmt3CaseGenerator::toNetworkConfiguration(networkInput);
    const QStringList errors =
        translated.value(QStringLiteral("errors")).toStringList();
    if (!errors.isEmpty()) {
      highlightComponentsForErrors(errors);
      reportError(
          QStringLiteral("Benchmark components need correction"),
          errors.join(QLatin1Char('\n')),
          QStringLiteral("Connect each added component to compatible "
                         "buses and check its parameters, then run again."));
      return;
    }
    configuration.insert(QStringLiteral("_canvasNetworkConfiguration"),
                         translated.value(QStringLiteral("configuration")));
    appendLog(QStringLiteral(
                  "Included %1 added library component(s) in the benchmark run "
                  "using supported network equivalents.")
                  .arg(configuration.value(QStringLiteral("emt3Components"))
                           .toList()
                           .size()));
  }
  m_running = true;
  m_activeRunId = QUuid::createUuid().toString(QUuid::WithoutBraces);
  const QString runId = m_activeRunId;
  const quint64 runSequence = ++m_runSequence;
  m_progress = 0.0;
  m_progressIndeterminate =
      m_mode == QStringLiteral("PF") || m_templateId.startsWith("cpp-");
  m_status = QStringLiteral("Running %1 simulation…").arg(m_mode);
  emit runningChanged();
  emit progressChanged();
  emit statusChanged();
  appendLog(QStringLiteral("Starting run %1 (%2) with template %3.")
                .arg(runSequence)
                .arg(m_mode, m_templateId));
  const QString mode = m_mode;
  const QString templateId = m_templateId;
  const quint64 caseRevision = m_caseRevision;
  configuration.insert(QStringLiteral("_guiTopologyLayout"),
                       m_topologyLayoutName);
  m_stopRequested = std::make_shared<std::atomic_bool>(false);
  const auto stopRequested = m_stopRequested;
  const QPointer<GuiController> guardedController(this);
  auto *watcher = new QFutureWatcher<QVariantMap>(this);
  connect(
      watcher, &QFutureWatcher<QVariantMap>::finished, this,
      [this, watcher, mode, templateId, caseRevision, runId, runSequence,
       configuration]() {
        try {
          const QVariantMap completedResults = watcher->result();
          if (completedResults.contains(QStringLiteral("_adapterException")))
            throw std::runtime_error(
                completedResults.value(QStringLiteral("_adapterException"))
                    .toString()
                    .toStdString());
          if (caseRevision != m_caseRevision || runId != m_activeRunId ||
              mode != m_mode || templateId != m_templateId) {
            m_status = QStringLiteral("Case changed · run to refresh results");
            appendLog(QStringLiteral(
                "Discarded results for an earlier case configuration."));
            m_running = false;
            emit runningChanged();
            emit statusChanged();
            watcher->deleteLater();
            return;
          }
          m_results = completedResults;
          m_results.insert(QStringLiteral("runId"), runId);
          m_results.insert(QStringLiteral("runSequence"), runSequence);
          const QVariantMap renderedTopology =
              m_results.value(QStringLiteral("topology")).toMap();
          if (!renderedTopology.value(QStringLiteral("buses"))
                   .toList()
                   .isEmpty() &&
              m_configuration.value(QStringLiteral("genericTopology"))
                  .toMap()
                  .value(QStringLiteral("buses"))
                  .toList()
                  .isEmpty())
            m_configuration.insert(QStringLiteral("genericTopology"),
                                   renderedTopology);
          const int samples =
              m_results.value(QStringLiteral("sampleCount")).toInt();
          const bool stopped =
              m_results.value(QStringLiteral("cancelled")).toBool();
          if (!stopped && !m_progressIndeterminate)
            setProgress(1.0);
          if (m_results.value(QStringLiteral("executionKind")).toString() ==
              QStringLiteral("generated-emt3")) {
            const QString output =
                m_results.value(QStringLiteral("externalLog")).toString();
            const QStringList lines =
                output.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
            const qsizetype firstLine = qMax<qsizetype>(0, lines.size() - 30);
            for (qsizetype i = firstLine; i < lines.size(); ++i) {
              const QString line = lines[i].trimmed();
              if (!line.startsWith(QStringLiteral("DPsimGUI_PROGRESS=")))
                appendLog(line);
            }
            m_status =
                stopped
                    ? QStringLiteral(
                          "Generated EMT case stopped · %1 samples retained")
                          .arg(samples)
                    : QStringLiteral(
                          "Generated EMT case completed · %1 plotted samples")
                          .arg(samples);
            appendLog(QStringLiteral("Built and ran the generated three-phase "
                                     "EMT C++ case; parsed %1 signals.")
                          .arg(m_results.value(QStringLiteral("plotSeries"))
                                   .toList()
                                   .size()));
            m_running = false;
            emit runningChanged();
            emit resultsChanged();
            emit statusChanged();
            watcher->deleteLater();
            return;
          }
          if (m_results.value(QStringLiteral("executionKind")).toString() ==
              QStringLiteral("standalone-cxx")) {
            const QString output =
                m_results.value(QStringLiteral("externalLog")).toString();
            const QStringList lines =
                output.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
            const qsizetype firstLine = qMax<qsizetype>(0, lines.size() - 40);
            for (qsizetype i = firstLine; i < lines.size(); ++i)
              appendLog(lines[i].trimmed());
            const int genericSamples =
                m_results.value(QStringLiteral("sampleCount")).toInt();
            m_status =
                stopped
                    ? QStringLiteral(
                          "C++ example stopped · %1 samples retained")
                          .arg(genericSamples)
                    : (genericSamples > 0
                           ? QStringLiteral(
                                 "C++ example completed · %1 plotted samples")
                                 .arg(genericSamples)
                           : QStringLiteral("C++ example completed as authored "
                                            "· no time-series CSV found"));
            if (output.isEmpty())
              appendLog(QStringLiteral(
                  "The C++ example produced no console output."));
            appendLog(
                stopped ? QStringLiteral("Stopped the standalone C++ example.")
                        : QStringLiteral("Parsed %1 plotted signals from the "
                                         "example's time-series CSV files.")
                              .arg(m_results.value(QStringLiteral("plotSeries"))
                                       .toList()
                                       .size()));
            m_running = false;
            emit runningChanged();
            emit resultsChanged();
            emit statusChanged();
            watcher->deleteLater();
            return;
          }
          const bool powerFlowConverged =
              !m_results.contains(QStringLiteral("converged")) ||
              m_results.value(QStringLiteral("converged")).toBool();
          m_status =
              stopped
                  ? QStringLiteral("Simulation stopped · %1 samples retained")
                        .arg(samples)
                  : (mode == QStringLiteral("PF")
                         ? (powerFlowConverged
                                ? QStringLiteral(
                                      "Power flow converged · results plotted")
                                : QStringLiteral(
                                      "Power flow did not converge · "
                                      "last iterate plotted"))
                         : QStringLiteral(
                               "%1 run complete · %2 plotted samples")
                               .arg(mode)
                               .arg(samples));
          if (mode == QStringLiteral("PF") && !powerFlowConverged)
            appendLog(QStringLiteral(
                "Warning: the power-flow solver did not converge; plots show "
                "its last iterate. Check reference selection, voltage bases, "
                "transformer data, and load/generator setpoints."));
          appendLog(
              stopped
                  ? QStringLiteral(
                        "Run stopped; %1 partial result samples are ready.")
                        .arg(samples)
                  : QStringLiteral(
                        "%1 run complete; %2 result samples are ready.")
                        .arg(mode)
                        .arg(mode == QStringLiteral("PF")
                                 ? m_results.value(QStringLiteral("voltagePu"))
                                       .toList()
                                       .size()
                                 : samples));
          emit resultsChanged();
        } catch (const std::exception &error) {
          m_status = QStringLiteral("Simulation failed");
          const QString cause = SimulationErrorDetails::format(error);
          appendLog(
              QStringLiteral("Run %1 failed: %2").arg(runSequence).arg(cause));
          const QStringList identifiers = modelIdentifiers(configuration);
          QString failedIdentifier;
          for (const QString &identifier : identifiers) {
            if (cause.contains(identifier, Qt::CaseInsensitive)) {
              failedIdentifier = identifier;
              break;
            }
          }
          const QString summary =
              failedIdentifier.isEmpty()
                  ? QStringLiteral("%1 simulation failed for %2.")
                        .arg(mode, templateId)
                  : QStringLiteral("%1 simulation failed near component %2.")
                        .arg(mode, failedIdentifier);
          const QString backend =
              templateId == QStringLiteral("emt3-canvas") &&
                      mode == QStringLiteral("EMT")
                  ? QStringLiteral("Generated three-phase EMT C++ backend with "
                                   "power-flow initialization")
                  : QStringLiteral("DPsim %1 backend").arg(mode);
          const QString timestep = QString::number(
              configuration
                  .value(QStringLiteral("timeStepSeconds"),
                         mode == QStringLiteral("DP") ? 0.001 : 0.00005)
                  .toDouble(),
              'g', 12);
          const QString duration = QString::number(
              configuration.value(QStringLiteral("simulationTimeSeconds"), 0.1)
                  .toDouble(),
              'g', 12);
          const QString details =
              QStringLiteral(
                  "Summary: %1\n\nCause:\n%2\n\nTechnical "
                  "context:\nModel/template: %3\nSimulation mode: %4\nTime "
                  "step: %5 s\nDuration: %6 s\nBackend/initialization: "
                  "%7\nComponent and bus identifiers: %8")
                  .arg(summary, cause, templateId, mode, timestep, duration,
                       backend,
                       identifiers.isEmpty()
                           ? QStringLiteral("none reported")
                           : identifiers.join(QStringLiteral(", ")));
          const bool cimTransformerVoltageMismatch =
              templateId == QStringLiteral("cim-import") &&
              cause.contains(QStringLiteral("transformer"),
                             Qt::CaseInsensitive) &&
              cause.contains(QStringLiteral("configured for"),
                             Qt::CaseInsensitive);
          const QString guidance =
              cimTransformerVoltageMismatch
                  ? QStringLiteral(
                        "Import all related CGMES files together, including "
                        "the EQ, SSH, TP, SV and available "
                        "boundary/common-data "
                        "profiles. Then check the transformer-end → terminal → "
                        "connectivity-node mapping and confirm both bus "
                        "voltage "
                        "bases match the winding nameplates.")
              : failedIdentifier.isEmpty()
                  ? QStringLiteral(
                        "Check the component connections and required values "
                        "named in the details. Confirm the selected simulation "
                        "mode, time step and duration, and verify that "
                        "power-flow initialization can establish a valid "
                        "operating point.")
                  : QStringLiteral("Inspect component %1 on the canvas. Check "
                                   "its connections and required values, then "
                                   "verify that power-flow initialization can "
                                   "establish a valid operating point.")
                        .arg(failedIdentifier);
          reportError(summary, details, guidance);
        } catch (...) {
          m_status = QStringLiteral("Simulation failed");
          const QString details =
              QStringLiteral(
                  "Summary: %1 simulation failed for %2.\n\nCause: a "
                  "non-standard exception was raised.\n\nTechnical "
                  "context:\nModel/template: %2\nSimulation mode: %1\nTime "
                  "step: %3 s\nDuration: %4 s\nBackend/initialization: "
                  "%5\nComponent and bus identifiers: %6")
                  .arg(
                      mode, templateId,
                      QString::number(
                          configuration
                              .value(QStringLiteral("timeStepSeconds"), 0.00005)
                              .toDouble(),
                          'g', 12),
                      QString::number(
                          configuration
                              .value(QStringLiteral("simulationTimeSeconds"),
                                     0.1)
                              .toDouble(),
                          'g', 12),
                      templateId == QStringLiteral("emt3-canvas")
                          ? QStringLiteral("Generated EMT backend with "
                                           "power-flow initialization")
                          : QStringLiteral("DPsim backend"),
                      modelIdentifiers(configuration)
                          .join(QStringLiteral(", ")));
          reportError(
              QStringLiteral("%1 simulation failed for %2.")
                  .arg(mode, templateId),
              details,
              QStringLiteral(
                  "Check component connections and initial values, then verify "
                  "the selected domain and simulation settings."));
        }
        m_running = false;
        emit runningChanged();
        emit statusChanged();
        watcher->deleteLater();
      });
  watcher->setFuture(
      QtConcurrent::run([this, mode, templateId, configuration, stopRequested,
                         guardedController, runId]() {
        try {
          const SimulationAdapter::ProgressCallback progress =
              [guardedController, runId](double value) {
                if (!guardedController)
                  return;
                QMetaObject::invokeMethod(
                    guardedController.data(),
                    [guardedController, runId, value]() {
                      if (!guardedController ||
                          guardedController->m_activeRunId != runId)
                        return;
                      guardedController->setProgress(value);
                    },
                    Qt::QueuedConnection);
              };
          return m_adapter.run(mode, templateId, configuration, stopRequested,
                               progress);
        } catch (const std::exception &error) {
          return QVariantMap{{QStringLiteral("_adapterException"),
                              SimulationErrorDetails::format(error)}};
        } catch (...) {
          return QVariantMap{
              {QStringLiteral("_adapterException"),
               QStringLiteral("The backend raised a non-standard exception.")}};
        }
      }));
}

void GuiController::stopPreview() {
  if (!m_running)
    return;
  if (m_stopRequested)
    m_stopRequested->store(true);
  m_status = QStringLiteral("Stopping simulation at the next time step…");
  emit statusChanged();
  appendLog(QStringLiteral("Stop requested; DPsim will retain samples through "
                           "the current time step."));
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
  m_errorTitle = title;
  m_errorDetails = details;
  m_errorGuidance = guidance;
  appendActivityLog(QStringLiteral("%1: %2").arg(title, details),
                    QStringLiteral("error"));
  emit errorRaised();
}
