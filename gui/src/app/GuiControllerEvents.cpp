// SPDX-License-Identifier: MPL-2.0

#include "GuiController.h"

#include "CanvasEventEditor.h"

int GuiController::addCanvasEvent(const QString &type) {
  const CanvasEventCreation result = CanvasEventEditor::createDefault(
      m_model.templateId, m_model.mode, m_model.configuration, type);
  if (!result.created) {
    if (!result.message.isEmpty())
      appendLog(result.message);
    return -1;
  }
  QVariantList events =
      m_model.configuration.value(QStringLiteral("events")).toList();
  events.push_back(result.event);
  m_model.configuration.insert(QStringLiteral("events"), events);
  emit configurationChanged();
  appendLog(result.message);
  return events.size() - 1;
}

bool GuiController::canvasEventsSupported() const {
  return CanvasEventEditor::supportsTemplate(m_model.templateId);
}

QVariantList GuiController::canvasEventTargets(const QString &type) const {
  return CanvasEventEditor::targets(m_model.templateId, m_model.mode,
                                    m_model.configuration, type);
}

bool GuiController::updateCanvasEvent(int index, const QString &key,
                                      const QVariant &value) {
  if (!CanvasEventEditor::update(m_model.configuration, index, key, value,
                                 m_model.templateId, m_model.mode))
    return false;
  if (key == QStringLiteral("timeSeconds")) {
    // Keep the event delegate alive while its time editor commits. The
    // after-setpoint handler can then update the same event before the view is
    // notified and rebuilds from the model.
    m_canvasEventTimeRefreshPending = true;
    markCaseChanged();
    updateProjectModified();
    recordUndoSnapshot();
    return true;
  }
  m_canvasEventTimeRefreshPending = false;
  emit configurationChanged();
  return true;
}

void GuiController::flushCanvasEventEdits() {
  if (!m_canvasEventTimeRefreshPending)
    return;
  m_canvasEventTimeRefreshPending = false;
  emit configurationChanged();
}

void GuiController::removeCanvasEvent(int index) {
  if (!CanvasEventEditor::remove(m_model.configuration, index))
    return;
  m_canvasEventTimeRefreshPending = false;
  emit configurationChanged();
}
