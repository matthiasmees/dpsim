// SPDX-License-Identifier: MPL-2.0

#include "GuiController.h"

#include "ComponentParameterEditor.h"

#include <cmath>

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

bool GuiController::setComponentValue(const QString &kind,
                                      const QString &componentId,
                                      const QString &key, double value) {
  if (!std::isfinite(value)) {
    appendLog(QStringLiteral("Could not update %1 on %2: value must be finite.")
                  .arg(key, componentId));
    return false;
  }
  const ComponentParameterEditResult result = ComponentParameterEditor::apply(
      m_configuration, m_templateId, kind, componentId, key, value);
  if (!result.accepted) {
    appendLog(QStringLiteral("Could not update %1 on %2: parameter is not "
                             "editable or value is invalid.")
                  .arg(key, componentId));
    return false;
  }
  if (!result.changed)
    return true;
  emit configurationChanged();
  appendLog(result.logMessage);
  return true;
}

bool GuiController::isComponentParameterEditable(const QString &componentId,
                                                 const QString &key) const {
  return ComponentParameterEditor::isEditable(m_configuration, m_templateId,
                                              componentId, key);
}

bool GuiController::isComponentParameterDisplayable(
    const QString &componentId, const QString &key, const QString &kind,
    const QString &listKey) const {
  return ComponentParameterEditor::isDisplayable(m_configuration, componentId,
                                                 key, kind, listKey);
}

bool GuiController::setComponentValues(const QVariantList &edits) {
  if (edits.isEmpty() || m_running || m_previewing)
    return false;

  QVariantMap updatedConfiguration = m_configuration;
  QStringList editMessages;
  if (!ComponentParameterEditor::applyBatch(updatedConfiguration, m_templateId,
                                            edits, &editMessages))
    return false;
  if (updatedConfiguration == m_configuration)
    return true;

  m_batchEditing = true;
  m_configuration = updatedConfiguration;
  emit configurationChanged();
  m_batchEditing = false;

  for (const QString &message : editMessages)
    appendLog(message);
  recordUndoSnapshot();
  return true;
}

void GuiController::setConfigurationString(const QString &key,
                                           const QString &value) {
  if (m_configuration.value(key).toString() == value)
    return;
  m_configuration.insert(key, value);
  emit configurationChanged();
}
