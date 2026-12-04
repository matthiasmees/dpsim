// SPDX-License-Identifier: MPL-2.0

#include "GuiController.h"

#include "CanvasEventEditor.h"
#include "SimulationEventSupport.h"

int GuiController::addCanvasEvent(const QString &type) {
  const CanvasEventCreation result = CanvasEventEditor::createDefault(
      m_templateId, m_mode, m_configuration, type);
  if (!result.created) {
    if (!result.message.isEmpty())
      appendLog(result.message);
    return -1;
  }
  QVariantList events =
      m_configuration.value(QStringLiteral("events")).toList();
  events.push_back(result.event);
  m_configuration.insert(QStringLiteral("events"), events);
  invalidateResults();
  emit configurationChanged();
  appendLog(result.message);
  return events.size() - 1;
}

bool GuiController::supportsMechanicalPowerEvent(const QString &kind) const {
  return SimulationEventSupport::supportsMechanicalPowerSetpoint(kind, m_mode);
}

void GuiController::updateCanvasEvent(int index, const QString &key,
                                      const QVariant &value) {
  if (!CanvasEventEditor::update(m_configuration, index, key, value))
    return;
  invalidateResults();
  emit configurationChanged();
}

void GuiController::removeCanvasEvent(int index) {
  if (!CanvasEventEditor::remove(m_configuration, index))
    return;
  invalidateResults();
  emit configurationChanged();
}
