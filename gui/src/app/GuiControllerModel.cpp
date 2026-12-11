// SPDX-License-Identifier: MPL-2.0

#include "GuiController.h"

#include "DpsimNetworkRunPolicy.h"
#include "GuiDefaultNetworkConfiguration.h"
#include "GuiLayoutConfiguration.h"

#include <QTimer>

bool GuiController::canRunNetworkCase(bool genericCxxExample) const {
  return GuiNetworkRunPolicy::isRunnableTopology(
      m_model.templateId, m_model.configuration, genericCxxExample);
}

void GuiController::setMode(const QString &mode) {
  if (m_model.mode == mode)
    return;
  m_model.mode = mode;
  emit modeChanged();
  appendLog(QStringLiteral("Mode selected: %1").arg(mode));
}

void GuiController::setTemplateId(const QString &templateId) {
  if (m_model.templateId == templateId)
    return;
  m_topologyLayout.freshCimImportNeedsFirstLayout = false;
  if (!m_topologyLayout.topologyToRestoreTemplateId.isEmpty() &&
      m_topologyLayout.topologyToRestoreTemplateId != templateId) {
    m_topologyLayout.topologyToRestoreTemplateId.clear();
    m_topologyLayout.topologyToRestore.clear();
  }
  m_model.templateId = templateId;
  if (templateId == QStringLiteral("ieee9-pf"))
    setMode(QStringLiteral("PF"));
  if (templateId == QStringLiteral("emt3-canvas")) {
    m_model.configuration.clear();
    m_model.configuration.insert(QStringLiteral("buses"), QVariantList{});
    m_model.configuration.insert(QStringLiteral("emt3Components"),
                                 QVariantList{});
    m_model.configuration.insert(QStringLiteral("events"), QVariantList{});
    m_model.configuration.insert(QStringLiteral("frequencyHz"), 50.0);
    m_model.configuration.insert(QStringLiteral("timeStepSeconds"), 50e-6);
    m_model.configuration.insert(QStringLiteral("simulationTimeSeconds"), 1.0);
    m_model.configuration.insert(QStringLiteral("nominalVoltageV"), 400.0);
    rememberAuthoredLayout();
    m_topologyLayout.freshCimImportNeedsFirstLayout = false;
    setMode(QStringLiteral("EMT"));
    emit configurationChanged();
    emit templateChanged();
    appendLog(QStringLiteral("Started a blank three-phase EMT case."));
    return;
  }
  if (templateId == QStringLiteral("cpp-readonly")) {
    m_model.configuration.clear();
    m_model.configuration.insert(QStringLiteral("readOnlyCpp"), true);
    setMode(QStringLiteral("EMT"));
    emit configurationChanged();
    emit templateChanged();
    appendLog(QStringLiteral("Opened a read-only DPsim C++ source project."));
    return;
  }
  for (const QVariant &value : m_sourceCatalog.adapter.templates()) {
    const QVariantMap entry = value.toMap();
    if (entry.value(QStringLiteral("id")).toString() != templateId)
      continue;
    const QVariantMap initial =
        entry.value(QStringLiteral("initialConfiguration")).toMap();
    if (!initial.isEmpty()) {
      m_model.configuration = initial;
      m_model.configuration.insert(QStringLiteral("simulationTimeSeconds"),
                                   1.0);
      if (!m_model.configuration.contains(QStringLiteral("diagramPositions")))
        m_model.configuration.insert(QStringLiteral("diagramPositions"),
                                     QVariantMap{});
      const QVariantList buses =
          m_model.configuration.value(QStringLiteral("buses")).toList();
      if (!buses.isEmpty()) {
        const QString firstBus =
            buses.first().toMap().value(QStringLiteral("id")).toString();
        m_model.configuration.insert(QStringLiteral("plotBus"), firstBus);
      }
      const QVariantList lines =
          m_model.configuration.value(QStringLiteral("lines")).toList();
      if (!lines.isEmpty())
        m_model.configuration.insert(
            QStringLiteral("plotLine"),
            lines.first().toMap().value(QStringLiteral("id")));
      rememberAuthoredLayout();
      m_topologyLayout.freshCimImportNeedsFirstLayout = false;
      emit configurationChanged();
      emit templateChanged();
      appendLog(QStringLiteral("Loaded benchmark network: %1")
                    .arg(entry.value(QStringLiteral("name")).toString()));
      return;
    }
  }
  if (templateId.startsWith(QStringLiteral("cpp-"))) {
    m_model.configuration.remove(QStringLiteral("genericTopology"));
    GuiLayoutConfiguration::clearCppTopologyLayoutEdited(m_model.configuration);
    // Clear the old example's canvas immediately while the new native
    // topology preview is being prepared asynchronously.
    emit configurationChanged();
    const QVariantMap cachedLayouts =
        m_topologyLayout.genericLayouts.value(templateId);
    if (cachedLayouts.contains(m_topologyLayout.layoutName))
      m_model.configuration.insert(
          QStringLiteral("genericTopology"),
          cachedLayouts.value(m_topologyLayout.layoutName));
    emit templateChanged();
    appendLog(QStringLiteral("C++ executable example selected: %1")
                  .arg(templateId.mid(4)));
    if (cachedLayouts.contains(m_topologyLayout.layoutName)) {
      emit configurationChanged();
    } else {
      QTimer::singleShot(0, this, &GuiController::previewTopology);
    }
    return;
  }
  if (templateId == QStringLiteral("slack-piline-load")) {
    m_model.configuration =
        GuiDefaultNetworkConfiguration::editableTwoBusNetwork();
  }
  if (templateId == QStringLiteral("ieee9-pf")) {
    m_model.configuration = GuiDefaultNetworkConfiguration::ieee9Network();
    m_model.configuration.insert(QStringLiteral("plotBus"),
                                 QStringLiteral("BUS5"));
    m_model.configuration.insert(QStringLiteral("plotLine"),
                                 QStringLiteral("baseLine54"));
    QVariantList layout =
        m_model.configuration.value(QStringLiteral("layoutBuses")).toList();
    while (layout.size() > 9)
      layout.removeLast();
    m_model.configuration.insert(QStringLiteral("layoutBuses"), layout);
  } else if (!m_model.configuration.value(QStringLiteral("plotBus"))
                  .toString()
                  .startsWith(QStringLiteral("bus")))
    m_model.configuration.insert(QStringLiteral("plotBus"),
                                 QStringLiteral("bus2"));
  if (templateId != QStringLiteral("ieee9-pf"))
    m_model.configuration.insert(QStringLiteral("plotLine"),
                                 QStringLiteral("line1"));
  m_model.configuration.insert(QStringLiteral("extraLoads"), QVariantList{});
  m_model.configuration.insert(QStringLiteral("extraLines"), QVariantList{});
  m_model.configuration.insert(QStringLiteral("extraTransformers"),
                               QVariantList{});
  m_model.configuration.insert(QStringLiteral("extraBuses"), QVariantList{});
  rememberAuthoredLayout();
  m_topologyLayout.freshCimImportNeedsFirstLayout = false;
  emit configurationChanged();
  emit templateChanged();
  appendLog(QStringLiteral("C++ case template selected: %1").arg(templateId));
}

void GuiController::createNewModel() {
  setProjectSaved(QString{});
  if (m_model.templateId != QStringLiteral("emt3-canvas")) {
    setTemplateId(QStringLiteral("emt3-canvas"));
    m_editHistory.stack.clear();
    m_editHistory.lastSnapshot = editorSnapshot();
    return;
  }
  m_model.configuration.clear();
  m_model.configuration.insert(QStringLiteral("buses"), QVariantList{});
  m_model.configuration.insert(QStringLiteral("emt3Components"),
                               QVariantList{});
  m_model.configuration.insert(QStringLiteral("events"), QVariantList{});
  m_model.configuration.insert(QStringLiteral("frequencyHz"), 50.0);
  m_model.configuration.insert(QStringLiteral("timeStepSeconds"), 50e-6);
  m_model.configuration.insert(QStringLiteral("simulationTimeSeconds"), 1.0);
  m_model.configuration.insert(QStringLiteral("nominalVoltageV"), 400.0);
  emit configurationChanged();
  m_editHistory.stack.clear();
  m_editHistory.lastSnapshot = editorSnapshot();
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
          {QStringLiteral("title"), QStringLiteral("Network injection")},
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
  m_model.configuration.insert(QStringLiteral("buses"), buses);
  m_model.configuration.insert(QStringLiteral("emt3Components"), components);
  m_model.configuration.insert(QStringLiteral("events"), QVariantList{});
  m_model.configuration.insert(QStringLiteral("timeStepSeconds"), 50e-6);
  m_model.configuration.insert(QStringLiteral("simulationTimeSeconds"), 1.0);
  m_model.configuration.insert(QStringLiteral("frequencyHz"), 50.0);
  m_model.configuration.insert(QStringLiteral("nominalVoltageV"), 400.0);
  m_model.configuration.insert(QStringLiteral("plotBus"),
                               QStringLiteral("bus2"));
  rememberAuthoredLayout();
  emit configurationChanged();
  m_editHistory.stack.clear();
  m_editHistory.lastSnapshot = editorSnapshot();
  appendLog(QStringLiteral("Created a guided EMT starter case: voltage source, "
                           "PiLine, and PQ load with power-flow setpoints."));
}
