// SPDX-License-Identifier: MPL-2.0

#include "GuiController.h"

#include "GuiLayoutConfiguration.h"

#include <QFutureWatcher>
#include <QTimer>
#include <QtConcurrent/QtConcurrentRun>

#include <exception>

void GuiController::previewTopology() {
  if (m_simulationRun.running || m_longOperations.topologyPreviewing ||
      !m_model.templateId.startsWith(QStringLiteral("cpp-")))
    return;
  m_longOperations.topologyPreviewing = true;
  emit previewingChanged();
  const QString templateId = m_model.templateId;
  QVariantMap configuration = m_model.configuration;
  configuration.insert(QStringLiteral("_guiTopologyLayout"),
                       m_topologyLayout.layoutName);
  configuration.insert(QStringLiteral("_previewOnly"), true);
  appendLog(QStringLiteral("Preparing the native topology preview for %1.")
                .arg(templateId.mid(4)));
  auto *watcher = new QFutureWatcher<QVariantMap>(this);
  connect(
      watcher, &QFutureWatcher<QVariantMap>::finished, this,
      [this, watcher, templateId]() {
        try {
          const QVariantMap preview = watcher->result();
          if (templateId == m_model.templateId) {
            const QVariantMap topologyLayouts =
                preview.value(QStringLiteral("topologyLayouts")).toMap();
            if (!topologyLayouts.isEmpty())
              m_topologyLayout.genericLayouts.insert(templateId,
                                                     topologyLayouts);
            QVariantMap topology;
            if (m_topologyLayout.topologyToRestoreTemplateId == templateId) {
              topology = m_topologyLayout.topologyToRestore;
              m_topologyLayout.topologyToRestoreTemplateId.clear();
              m_topologyLayout.topologyToRestore.clear();
            }
            if (topology.isEmpty()) {
              topology =
                  topologyLayouts.value(m_topologyLayout.layoutName).toMap();
              if (topology.isEmpty())
                topology = preview.value(QStringLiteral("topology")).toMap();
            }
            if (!topology.value(QStringLiteral("buses")).toList().isEmpty()) {
              m_topologyLayout.genericLayouts.insert(
                  templateId,
                  QVariantMap{{QStringLiteral("Quadratic"), topology}});
              m_model.configuration.insert(QStringLiteral("genericTopology"),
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
          if (templateId == m_model.templateId)
            reportError(
                QStringLiteral("Topology preview failed"),
                QString::fromUtf8(error.what()),
                QStringLiteral(
                    "The selected example could not provide a renderable "
                    "topology. You can still try running it as authored."));
        } catch (...) {
          if (templateId == m_model.templateId)
            reportError(
                QStringLiteral("Topology preview failed"),
                QStringLiteral("The background preview worker failed with an "
                               "unknown error."),
                QStringLiteral(
                    "The selected example could not provide a renderable "
                    "topology. You can still try running it as authored."));
        }
        m_longOperations.topologyPreviewing = false;
        emit previewingChanged();
        watcher->deleteLater();
        if (templateId != m_model.templateId &&
            m_model.templateId.startsWith(QStringLiteral("cpp-")) &&
            !m_topologyLayout.genericLayouts.contains(m_model.templateId))
          QTimer::singleShot(0, this, &GuiController::previewTopology);
      });
  m_longOperations.stopTopologyPreviewRequested =
      std::make_shared<std::atomic_bool>(false);
  watcher->setFuture(QtConcurrent::run(
      [adapter = m_sourceCatalog.adapter, templateId, configuration,
       stopRequested =
           m_longOperations.stopTopologyPreviewRequested]() mutable {
        return adapter.run(QStringLiteral("Preview"), templateId, configuration,
                           stopRequested);
      }));
}

void GuiController::setGenericTopologyLayout() {
  m_topologyLayout.layoutName = QStringLiteral("Quadratic");
  if (!m_model.templateId.startsWith(QStringLiteral("cpp-")))
    return;
  const QVariantMap layouts =
      m_topologyLayout.genericLayouts.value(m_model.templateId);
  const QVariantMap topology =
      layouts.value(m_topologyLayout.layoutName).toMap();
  if (!topology.value(QStringLiteral("buses")).toList().isEmpty()) {
    m_model.configuration.insert(QStringLiteral("genericTopology"), topology);
    GuiLayoutConfiguration::markCppTopologyLayoutEdited(m_model.configuration);
    emit configurationChanged();
    appendLog(QStringLiteral("Applied the cached auto layout."));
    return;
  }
  if (!m_longOperations.topologyPreviewing && !m_simulationRun.running)
    previewTopology();
}
