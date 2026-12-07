// SPDX-License-Identifier: MPL-2.0

#include "GuiController.h"

#include "GuiProjectDocument.h"

#include <QElapsedTimer>
#include <QJsonObject>
#include <QPointer>
#include <QSet>
#include <QUndoCommand>

#include <algorithm>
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

QByteArray GuiController::projectFingerprint() const {
  return GuiProjectDocument::fingerprint(
      m_model.templateId, m_model.mode,
      QJsonObject::fromVariantMap(m_model.configuration),
      QJsonObject::fromVariantMap(m_plotWorkspace.value),
      m_uiPreferences.symbolStyle);
}

void GuiController::updateProjectModified() {
  if (m_editHistory.initializing)
    return;
  const bool modified =
      projectFingerprint() != m_documentSession.savedFingerprint;
  if (modified == m_documentSession.modified)
    return;
  m_documentSession.modified = modified;
  emit modifiedChanged();
}

void GuiController::setProjectSaved(const QString &path) {
  setProjectSaved(path, projectFingerprint());
}

void GuiController::setProjectSaved(const QString &path,
                                    const QByteArray &savedFingerprint) {
  const bool pathChanged = m_documentSession.path != path;
  m_documentSession.path = path;
  m_documentSession.savedFingerprint = savedFingerprint;
  updateProjectModified();
  if (pathChanged)
    emit projectPathChanged();
}

QVariantMap GuiController::editorSnapshot() const {
  return {{QStringLiteral("templateId"), m_model.templateId},
          {QStringLiteral("mode"), m_model.mode},
          {QStringLiteral("configuration"), m_model.configuration}};
}

void GuiController::recordUndoSnapshot() {
  if (m_editHistory.initializing || m_editHistory.restoring ||
      m_editHistory.batching)
    return;
  const QVariantMap current = editorSnapshot();
  if (current == m_editHistory.lastSnapshot)
    return;
  const QVariantMap previous = m_editHistory.lastSnapshot;
  m_editHistory.lastSnapshot = current;
  m_editHistory.stack.push(new SnapshotUndoCommand(
      this, previous, current, undoMergeKey(previous, current),
      m_editHistory.epoch));
}

void GuiController::restoreUndoSnapshot(const QVariantMap &snapshot) {
  if (snapshot == editorSnapshot())
    return;
  const QString previousMode = m_model.mode;
  const QString previousTemplate = m_model.templateId;
  m_editHistory.restoring = true;
  m_model.mode = snapshot.value(QStringLiteral("mode")).toString();
  m_model.templateId = snapshot.value(QStringLiteral("templateId")).toString();
  m_model.configuration =
      snapshot.value(QStringLiteral("configuration")).toMap();
  m_editHistory.lastSnapshot = snapshot;
  if (previousMode != m_model.mode)
    emit modeChanged();
  if (previousTemplate != m_model.templateId)
    emit templateChanged();
  emit configurationChanged();
  appendLog(QStringLiteral("Restored an earlier network edit."));
  m_editHistory.restoring = false;
}

void GuiController::undo() {
  ++m_editHistory.epoch;
  m_editHistory.stack.undo();
}

void GuiController::redo() {
  ++m_editHistory.epoch;
  m_editHistory.stack.redo();
}

void GuiController::markCaseChanged() {
  ++m_documentSession.revision;
  if (!m_simulationResult.validationComponentIds.isEmpty()) {
    m_simulationResult.validationComponentIds.clear();
    emit validationChanged();
  }
  m_feedback.status =
      m_simulationRun.running
          ? QStringLiteral("Case changed · current run will be discarded")
          : QStringLiteral("Case changed · run to refresh results");
  emit statusChanged();
}

void GuiController::invalidateResults() {
  markCaseChanged();
  if (!m_simulationResult.values.isEmpty()) {
    m_simulationResult.values.clear();
    emit resultsChanged();
  }
}
