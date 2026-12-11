// SPDX-License-Identifier: MPL-2.0

#include "GuiController.h"

#include "GuiLayoutConfiguration.h"
#include "GuiModelIdentifiers.h"

#include <algorithm>
#include <cmath>
#include <exception>
#include <utility>

void GuiController::setComponentName(const QString &componentId,
                                     const QString &name) {
  const QString cleanName = name.trimmed();
  if (componentId.isEmpty() || cleanName.isEmpty())
    return;
  QVariantList components =
      m_model.configuration.value(QStringLiteral("emt3Components")).toList();
  for (QVariant &value : components) {
    QVariantMap component = value.toMap();
    if (component.value(QStringLiteral("id")).toString() != componentId)
      continue;
    if (component.value(QStringLiteral("title")).toString() == cleanName)
      return;
    component.insert(QStringLiteral("title"), cleanName);
    value = component;
    m_model.configuration.insert(QStringLiteral("emt3Components"), components);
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
    QVariantList items = m_model.configuration.value(listKey).toList();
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
      m_model.configuration.insert(listKey, items);
      emit configurationChanged();
      appendLog(
          QStringLiteral("Renamed %1 to %2.").arg(componentId, cleanName));
      return;
    }
  }
}

void GuiController::addBus() {
  QVariantList buses =
      m_model.configuration.value(QStringLiteral("buses")).toList();
  if (buses.size() >= 20)
    return;
  const int index = buses.size() + 1;
  const QString id =
      GuiModelIdentifiers::nextSequentialId(buses, QStringLiteral("bus"));
  const double angle =
      2.0 * 3.14159265358979323846 * (index - 1) / std::max(3, index);
  const double x = 0.5 + 0.34 * std::cos(angle),
               y = 0.5 + 0.34 * std::sin(angle);
  buses.push_back(QVariantMap{{"id", id},
                              {"name", QStringLiteral("Bus %1").arg(index)},
                              {"x", x},
                              {"y", y}});
  m_model.configuration.insert(QStringLiteral("buses"), buses);
  const QString previousBus =
      buses[index - 2].toMap().value(QStringLiteral("id")).toString();
  addLine(previousBus, id);
  emit configurationChanged();
  appendLog(QStringLiteral("Added %1 and connected it with a PiLine.")
                .arg(QStringLiteral("Bus %1").arg(index)));
}

void GuiController::removeBus(const QString &busId) {
  if (m_model.templateId == QStringLiteral("emt3-canvas")) {
    QVariantList buses =
        m_model.configuration.value(QStringLiteral("buses")).toList();
    for (qsizetype i = 0; i < buses.size(); ++i)
      if (buses[i].toMap().value(QStringLiteral("id")).toString() == busId) {
        buses.removeAt(i);
        m_model.configuration.insert(QStringLiteral("buses"), buses);
        QVariantList components =
            m_model.configuration.value(QStringLiteral("emt3Components"))
                .toList();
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
        m_model.configuration.insert(QStringLiteral("emt3Components"),
                                     components);
        emit configurationChanged();
        appendLog(QStringLiteral("Removed bus %1 and cleared its connections.")
                      .arg(busId));
        return;
      }
    return;
  }
  if (m_model.templateId == QStringLiteral("ieee9-pf")) {
    QVariantList extraBuses =
        m_model.configuration.value(QStringLiteral("extraBuses")).toList();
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
        m_model.configuration.value(QStringLiteral("layoutBuses")).toList();
    QVariantList remainingLayout;
    for (const QVariant &value : layout)
      if (value.toMap().value(QStringLiteral("id")).toString() != busId)
        remainingLayout.push_back(value);
    m_model.configuration.insert(QStringLiteral("extraBuses"), remaining);
    m_model.configuration.insert(QStringLiteral("layoutBuses"),
                                 remainingLayout);
    for (const QString &key :
         {QStringLiteral("extraLines"), QStringLiteral("extraTransformers")}) {
      QVariantList kept;
      for (const QVariant &value : m_model.configuration.value(key).toList()) {
        const QVariantMap item = value.toMap();
        if (item.value(QStringLiteral("from")).toString() != busId &&
            item.value(QStringLiteral("to")).toString() != busId)
          kept.push_back(value);
      }
      m_model.configuration.insert(key, kept);
    }
    QVariantList loads;
    for (const QVariant &value :
         m_model.configuration.value(QStringLiteral("extraLoads")).toList())
      if (value.toMap().value(QStringLiteral("bus")).toString() != busId)
        loads.push_back(value);
    m_model.configuration.insert(QStringLiteral("extraLoads"), loads);
    if (m_model.configuration.value(QStringLiteral("plotBus")).toString() ==
        busId)
      m_model.configuration.insert(QStringLiteral("plotBus"),
                                   QStringLiteral("BUS5"));
    emit configurationChanged();
    appendLog(QStringLiteral("Removed the added bus and its attached blocks."));
    return;
  }
  if (busId ==
      m_model.configuration.value(QStringLiteral("sourceBus")).toString())
    return;
  QVariantList buses =
      m_model.configuration.value(QStringLiteral("buses")).toList();
  if (buses.size() <= 2)
    return;
  QVariantList remainingBuses;
  for (const auto &value : buses)
    if (value.toMap().value(QStringLiteral("id")).toString() != busId)
      remainingBuses.push_back(value);
  if (remainingBuses.size() == buses.size())
    return;
  m_model.configuration.insert(QStringLiteral("buses"), remainingBuses);
  QVariantList lines;
  for (const auto &value :
       m_model.configuration.value(QStringLiteral("lines")).toList()) {
    const auto line = value.toMap();
    if (line.value(QStringLiteral("from")).toString() != busId &&
        line.value(QStringLiteral("to")).toString() != busId)
      lines.push_back(value);
  }
  m_model.configuration.insert(QStringLiteral("lines"), lines);
  QVariantList loads;
  for (const auto &value :
       m_model.configuration.value(QStringLiteral("loads")).toList())
    if (value.toMap().value(QStringLiteral("bus")).toString() != busId)
      loads.push_back(value);
  m_model.configuration.insert(QStringLiteral("loads"), loads);
  const auto activeBus =
      m_model.configuration.value(QStringLiteral("plotBus")).toString();
  if (activeBus == busId)
    m_model.configuration.insert(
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
  if (m_model.templateId.startsWith(QStringLiteral("cpp-"))) {
    QVariantMap topology =
        m_model.configuration.value(QStringLiteral("genericTopology")).toMap();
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
    storeEditedCppTopology(topology);
  } else {
    QString key = m_model.templateId == QStringLiteral("ieee9-pf")
                      ? QStringLiteral("layoutBuses")
                      : QStringLiteral("buses");
    if (m_model.templateId == QStringLiteral("hvdc-transmission")) {
      const QVariantList dcBuses =
          m_model.configuration.value(QStringLiteral("dcBuses")).toList();
      if (std::any_of(dcBuses.cbegin(), dcBuses.cend(),
                      [&busId](const QVariant &entry) {
                        return entry.toMap().value(QStringLiteral("id")) ==
                               busId;
                      }))
        key = QStringLiteral("dcBuses");
    }
    QVariantList buses = m_model.configuration.value(key).toList();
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
    m_model.configuration.insert(key, buses);
  }
  // A bus drag changes only that bus. Connected components keep their own
  // positions; their wires are repainted from the new bus position.
  m_model.configuration.insert(QStringLiteral("diagramRoutes"), QVariantMap{});
  emit configurationChanged();
}

void GuiController::addLine(const QString &fromBus, const QString &toBus) {
  if (fromBus.isEmpty() || toBus.isEmpty() || fromBus == toBus)
    return;
  if (m_model.templateId == QStringLiteral("ieee9-pf")) {
    auto busNumber = [](const QString &id) {
      if (!id.startsWith(QStringLiteral("BUS"), Qt::CaseInsensitive))
        return 0;
      bool ok = false;
      const int n = id.mid(3).toInt(&ok);
      return ok ? n : 0;
    };
    const int from = busNumber(fromBus), to = busNumber(toBus);
    const int maxBus =
        9 + m_model.configuration.value(QStringLiteral("extraBuses"))
                .toList()
                .size();
    if (from < 4 || from > maxBus || to < 4 || to > maxBus)
      return;
    QVariantList lines =
        m_model.configuration.value(QStringLiteral("extraLines")).toList();
    if (lines.size() >= 32)
      return;
    const QString id = GuiModelIdentifiers::nextSequentialId(
        lines, QStringLiteral("extraLine"));
    lines.push_back(QVariantMap{{"id", id},
                                {"from", fromBus},
                                {"to", toBus},
                                {"resistanceOhm", 0.05},
                                {"inductanceH", 0.1},
                                {"capacitanceF", 0.1e-6}});
    m_model.configuration.insert(QStringLiteral("extraLines"), lines);
    emit configurationChanged();
    appendLog(QStringLiteral("Added IEEE 9-bus PiLine %1 between %2 and %3.")
                  .arg(id, fromBus, toBus));
    return;
  }
  const auto buses =
      m_model.configuration.value(QStringLiteral("buses")).toList();
  bool hasFrom = false, hasTo = false;
  for (const auto &bus : buses) {
    const QString id = bus.toMap().value(QStringLiteral("id")).toString();
    hasFrom = hasFrom || id == fromBus;
    hasTo = hasTo || id == toBus;
  }
  if (!hasFrom || !hasTo)
    return;
  QVariantList lines =
      m_model.configuration.value(QStringLiteral("lines")).toList();
  if (lines.size() >= 32)
    return;
  const QString id =
      GuiModelIdentifiers::nextSequentialId(lines, QStringLiteral("line"));
  lines.push_back(QVariantMap{
      {"id", id},
      {"from", fromBus},
      {"to", toBus},
      {"resistanceOhm",
       m_model.configuration.value(QStringLiteral("lineResistance"), 0.05)
           .toDouble()}});
  m_model.configuration.insert(QStringLiteral("lines"), lines);
  emit configurationChanged();
  appendLog(
      QStringLiteral("Added PiLine %1 from %2 to %3.").arg(id, fromBus, toBus));
}

void GuiController::removeLine(const QString &lineId) {
  if (m_model.templateId == QStringLiteral("ieee9-pf")) {
    QVariantList lines,
        oldLines =
            m_model.configuration.value(QStringLiteral("extraLines")).toList();
    for (const auto &line : oldLines)
      if (line.toMap().value(QStringLiteral("id")).toString() != lineId)
        lines.push_back(line);
    if (lines.size() == oldLines.size())
      return;
    m_model.configuration.insert(QStringLiteral("extraLines"), lines);
    emit configurationChanged();
    appendLog(QStringLiteral("Removed IEEE 9-bus PiLine %1.").arg(lineId));
    return;
  }
  QVariantList lines,
      oldLines = m_model.configuration.value(QStringLiteral("lines")).toList();
  for (const auto &line : oldLines)
    if (line.toMap().value(QStringLiteral("id")).toString() != lineId)
      lines.push_back(line);
  if (lines.size() == oldLines.size())
    return;
  m_model.configuration.insert(QStringLiteral("lines"), lines);
  emit configurationChanged();
  appendLog(QStringLiteral("Removed PiLine %1.").arg(lineId));
}

void GuiController::addTransformer(const QString &fromBus,
                                   const QString &toBus) {
  if (m_model.templateId == QStringLiteral("ieee9-pf")) {
    if (fromBus == toBus)
      return;
    const int maxBus =
        9 + m_model.configuration.value(QStringLiteral("extraBuses"))
                .toList()
                .size();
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
        m_model.configuration.value(QStringLiteral("extraTransformers"))
            .toList();
    if (transformers.size() >= 16)
      return;
    const QString id = GuiModelIdentifiers::nextSequentialId(
        transformers, QStringLiteral("extraTransformer"));
    transformers.push_back(QVariantMap{{"id", id},
                                       {"from", fromBus},
                                       {"to", toBus},
                                       {"resistanceOhm", 0.0},
                                       {"inductanceH", 0.0808}});
    m_model.configuration.insert(QStringLiteral("extraTransformers"),
                                 transformers);
    emit configurationChanged();
    appendLog(
        QStringLiteral("Added IEEE 9-bus transformer %1 between %2 and %3.")
            .arg(id, fromBus, toBus));
  }
}

void GuiController::removeTransformer(const QString &transformerId) {
  if (m_model.templateId != QStringLiteral("ieee9-pf"))
    return;
  QVariantList transformers,
      old = m_model.configuration.value(QStringLiteral("extraTransformers"))
                .toList();
  for (const auto &transformer : old)
    if (transformer.toMap().value(QStringLiteral("id")).toString() !=
        transformerId)
      transformers.push_back(transformer);
  if (transformers.size() == old.size())
    return;
  m_model.configuration.insert(QStringLiteral("extraTransformers"),
                               transformers);
  emit configurationChanged();
  appendLog(
      QStringLiteral("Removed IEEE 9-bus transformer %1.").arg(transformerId));
}

void GuiController::addLoad(const QString &busId) {
  if (m_model.templateId == QStringLiteral("ieee9-pf")) {
    bool found = false;
    for (const QVariant &value :
         m_model.configuration.value(QStringLiteral("layoutBuses")).toList())
      found = found ||
              value.toMap().value(QStringLiteral("id")).toString() == busId;
    if (!found)
      return;
    QVariantList loads =
        m_model.configuration.value(QStringLiteral("extraLoads")).toList();
    if (loads.size() >= 32)
      return;
    const QString id = GuiModelIdentifiers::nextSequentialId(
        loads, QStringLiteral("extraLoad"));
    loads.push_back(QVariantMap{{"id", id},
                                {"bus", busId},
                                {"activePowerMw", 10.0},
                                {"reactivePowerMvar", 5.0}});
    m_model.configuration.insert(QStringLiteral("extraLoads"), loads);
    emit configurationChanged();
    appendLog(QStringLiteral("Added PQ load %1 at %2 to the IEEE 9-bus case.")
                  .arg(id, busId));
    return;
  }
  bool found = false;
  for (const auto &bus :
       m_model.configuration.value(QStringLiteral("buses")).toList())
    found =
        found || bus.toMap().value(QStringLiteral("id")).toString() == busId;
  if (!found)
    return;
  QVariantList loads =
      m_model.configuration.value(QStringLiteral("loads")).toList();
  if (loads.size() >= 32)
    return;
  const QString id =
      GuiModelIdentifiers::nextSequentialId(loads, QStringLiteral("load"));
  loads.push_back(QVariantMap{
      {"id", id},
      {"bus", busId},
      {"activePowerKw",
       m_model.configuration.value(QStringLiteral("loadActiveKw"), 100.0)
           .toDouble()},
      {"reactivePowerKvar",
       m_model.configuration.value(QStringLiteral("loadReactiveKvar"), 50.0)
           .toDouble()}});
  m_model.configuration.insert(QStringLiteral("loads"), loads);
  emit configurationChanged();
  appendLog(QStringLiteral("Added PQ load %1 at %2.").arg(id, busId));
}

void GuiController::removeLoad(const QString &loadId) {
  if (m_model.templateId == QStringLiteral("ieee9-pf")) {
    QVariantList loads,
        oldLoads =
            m_model.configuration.value(QStringLiteral("extraLoads")).toList();
    for (const auto &load : oldLoads)
      if (load.toMap().value(QStringLiteral("id")).toString() != loadId)
        loads.push_back(load);
    if (loads.size() == oldLoads.size())
      return;
    m_model.configuration.insert(QStringLiteral("extraLoads"), loads);
    emit configurationChanged();
    appendLog(QStringLiteral("Removed IEEE 9-bus PQ load %1.").arg(loadId));
    return;
  }
  QVariantList loads,
      oldLoads = m_model.configuration.value(QStringLiteral("loads")).toList();
  for (const auto &load : oldLoads)
    if (load.toMap().value(QStringLiteral("id")).toString() != loadId)
      loads.push_back(load);
  if (loads.size() == oldLoads.size())
    return;
  m_model.configuration.insert(QStringLiteral("loads"), loads);
  emit configurationChanged();
  appendLog(QStringLiteral("Removed PQ load %1.").arg(loadId));
}
