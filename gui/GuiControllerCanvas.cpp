// SPDX-License-Identifier: MPL-2.0

#include "GuiController.h"

#include "CanvasEventEditor.h"
#include "ComponentGeometry.h"
#include "ComponentModelRegistry.h"
#include "ComponentParameterEditor.h"
#include "Emt3ComponentCatalog.h"
#include "GuiCppExamplePreviewWorkspace.h"
#include "GuiLayoutConfiguration.h"
#include "SimulationEventSupport.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QSaveFile>
#include <QSet>
#include <QTimer>
#include <QUuid>
#include <QtConcurrent/QtConcurrentRun>

#include <algorithm>
#include <cmath>
#include <exception>
#include <utility>

namespace {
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

} // namespace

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
  for (const QString &listKey :
       {QStringLiteral("buses"), QStringLiteral("extraBuses"),
        QStringLiteral("layoutBuses"), QStringLiteral("baseComponents"),
        QStringLiteral("lines"), QStringLiteral("extraLines"),
        QStringLiteral("loads"), QStringLiteral("extraLoads"),
        QStringLiteral("generators"), QStringLiteral("transformers"),
        QStringLiteral("extraTransformers"), QStringLiteral("switches")}) {
    QVariantList items = m_configuration.value(listKey).toList();
    for (QVariant &value : items) {
      QVariantMap item = value.toMap();
      if (item.value(QStringLiteral("id")).toString() != componentId)
        continue;
      const QString nameKey = item.contains(QStringLiteral("title"))
                                  ? QStringLiteral("title")
                                  : QStringLiteral("name");
      if (item.value(nameKey).toString() == cleanName)
        return;
      item.insert(nameKey, cleanName);
      value = item;
      m_configuration.insert(listKey, items);
      emit configurationChanged();
      appendLog(
          QStringLiteral("Renamed %1 to %2.").arg(componentId, cleanName));
      return;
    }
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
              m_genericTopologyLayouts.insert(
                  templateId,
                  QVariantMap{{QStringLiteral("Quadratic"), topology}});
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
  m_stopPreviewRequested = std::make_shared<std::atomic_bool>(false);
  watcher->setFuture(
      QtConcurrent::run([adapter = m_adapter, templateId, configuration,
                         stopRequested = m_stopPreviewRequested]() mutable {
        return adapter.run(QStringLiteral("Preview"), templateId, configuration,
                           stopRequested);
      }));
}

void GuiController::setGenericTopologyLayout() {
  m_topologyLayoutName = QStringLiteral("Quadratic");
  if (!m_templateId.startsWith(QStringLiteral("cpp-")))
    return;
  const QVariantMap layouts = m_genericTopologyLayouts.value(m_templateId);
  const QVariantMap topology = layouts.value(m_topologyLayoutName).toMap();
  if (!topology.value(QStringLiteral("buses")).toList().isEmpty()) {
    m_configuration.insert(QStringLiteral("genericTopology"), topology);
    emit configurationChanged();
    appendLog(QStringLiteral("Applied the cached auto layout."));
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

void GuiController::setComponentValue(const QString &kind,
                                      const QString &componentId,
                                      const QString &key, double value) {
  if (!std::isfinite(value))
    return;
  const ComponentParameterEditResult result = ComponentParameterEditor::apply(
      m_configuration, m_templateId, kind, componentId, key, value);
  if (!result.changed)
    return;
  emit configurationChanged();
  appendLog(result.logMessage);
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
  const double newX = std::clamp(x, 0.06, 0.94);
  const double newY = std::clamp(y, 0.08, 0.92);
  if (m_templateId.startsWith(QStringLiteral("cpp-"))) {
    QVariantMap topology =
        m_configuration.value(QStringLiteral("genericTopology")).toMap();
    QVariantList buses = topology.value(QStringLiteral("buses")).toList();
    bool found = false;
    for (QVariant &value : buses) {
      QVariantMap bus = value.toMap();
      if (bus.value(QStringLiteral("id")).toString() != busId)
        continue;
      bus.insert(QStringLiteral("x"), newX);
      bus.insert(QStringLiteral("y"), newY);
      value = bus;
      found = true;
      break;
    }
    if (!found)
      return;
    topology.insert(QStringLiteral("buses"), buses);
    topology.insert(QStringLiteral("routes"), QVariantMap{});
    GuiLayoutConfiguration::clearCppLayoutConnectionPorts(topology);
    m_configuration.insert(QStringLiteral("genericTopology"), topology);
    m_genericTopologyLayouts.insert(
        m_templateId, QVariantMap{{QStringLiteral("Quadratic"), topology}});
  } else {
    const QString key = m_templateId == QStringLiteral("ieee9-pf")
                            ? QStringLiteral("layoutBuses")
                            : QStringLiteral("buses");
    QVariantList buses = m_configuration.value(key).toList();
    bool found = false;
    for (QVariant &value : buses) {
      QVariantMap bus = value.toMap();
      if (bus.value(QStringLiteral("id")).toString() != busId)
        continue;
      bus.insert(QStringLiteral("x"), newX);
      bus.insert(QStringLiteral("y"), newY);
      value = bus;
      found = true;
      break;
    }
    if (!found)
      return;
    m_configuration.insert(key, buses);
  }
  // A bus drag changes only that bus. Connected components keep their own
  // positions; their wires are repainted from the new bus position.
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
    const QVariantMap descriptor = emt3ComponentDescriptor(kind);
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
             kind == QStringLiteral("gfl"))
      parameters = {{"activePowerW", 10000.0}, {"reactivePowerVar", 5000.0}};
    else if (kind == QStringLiteral("ssn-gfl") ||
             kind == QStringLiteral("ssn-gfl-split"))
      parameters = {{"activePowerW", 10000.0},
                    {"reactivePowerVar", 5000.0},
                    {"filterInductanceH", 2e-3},
                    {"filterCapacitanceF", 10e-6},
                    {"filterResistanceOhm", 0.2},
                    {"couplingResistanceOhm", 0.2},
                    {"pllKp", 0.1},
                    {"pllKi", 10.0},
                    {"powerFilterCutoffHz", 20.0},
                    {"powerKp", 1e-3},
                    {"powerKi", 0.1},
                    {"currentKp", 0.2},
                    {"currentKi", 100.0}};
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
      GuiLayoutConfiguration::clearCppLayoutConnectionPorts(topology);
      m_configuration.insert(QStringLiteral("genericTopology"), topology);
      m_genericTopologyLayouts.insert(
          m_templateId, QVariantMap{{QStringLiteral("Quadratic"), topology}});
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
  const double px = std::clamp(x, 0.05, 0.95);
  const double py = std::clamp(y, 0.08, 0.92);
  // Keep all diagram movement overrides in one place. Writing x/y into an
  // equipment record is ineffective when diagramPositions also contains the
  // auto-layout location, and leaves the rendered object at its old position.
  Q_UNUSED(kind);
  QVariantMap positions =
      m_configuration.value(QStringLiteral("diagramPositions")).toMap();
  positions.insert(componentId, QVariantMap{{QStringLiteral("x"), px},
                                            {QStringLiteral("y"), py}});
  m_configuration.insert(QStringLiteral("diagramPositions"), positions);
  m_configuration.insert(QStringLiteral("diagramRoutes"), QVariantMap{});
  emit configurationChanged();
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

void GuiController::setComponentPowerFlowRole(const QString &componentId,
                                              const QString &role) {
  static const QSet<QString> roles{QStringLiteral("PQ"), QStringLiteral("PV"),
                                   QStringLiteral("VD")};
  if (!roles.contains(role))
    return;
  QVariantList components =
      m_configuration.value(QStringLiteral("emt3Components")).toList();
  for (QVariant &value : components) {
    QVariantMap component = value.toMap();
    if (component.value(QStringLiteral("id")).toString() != componentId)
      continue;
    const QString kind = component.value(QStringLiteral("kind")).toString();
    if (!kind.startsWith(QStringLiteral("synchronous-generator")) &&
        kind != QStringLiteral("ssn-synchronous-generator") &&
        kind != QStringLiteral("ssn-gfm"))
      return;
    QVariantMap parameters =
        component.value(QStringLiteral("parameters")).toMap();
    if (parameters.value(QStringLiteral("powerFlowRole"), QStringLiteral("PV"))
            .toString() == role)
      return;
    parameters.insert(QStringLiteral("powerFlowRole"), role);
    component.insert(QStringLiteral("parameters"), parameters);
    value = component;
    m_configuration.insert(QStringLiteral("emt3Components"), components);
    invalidateResults();
    emit configurationChanged();
    appendLog(QStringLiteral("Assigned %1 as the %2 power-flow node.")
                  .arg(componentId, role));
    return;
  }
}
