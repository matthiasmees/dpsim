// SPDX-License-Identifier: MPL-2.0

#include "GuiController.h"

#include "GuiCimDemoCatalog.h"
#include "GuiLayoutConfiguration.h"
#include "GuiPaths.h"

#include <QUrl>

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
