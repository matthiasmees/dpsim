// SPDX-License-Identifier: MPL-2.0

#include "GuiController.h"

#include "ComponentGeometry.h"
#include "GuiLayoutConfiguration.h"

#include <QStringList>

void GuiController::rotateComponent(const QString &componentId) {
  if (componentId.isEmpty())
    return;

  // Blank Canvas components store their electrical orientation directly on
  // the editable model record, so project persistence and solver translation
  // continue to see the same component state.
  QVariantList components =
      m_model.configuration.value(QStringLiteral("emt3Components")).toList();
  for (QVariant &value : components) {
    QVariantMap component = value.toMap();
    if (component.value(QStringLiteral("id")).toString() != componentId)
      continue;
    const int rotation = ComponentGeometry::nextQuarterTurn(
        component.value(QStringLiteral("rotationDeg")).toDouble());
    component.insert(QStringLiteral("rotationDeg"), rotation);
    value = component;
    m_model.configuration.insert(QStringLiteral("emt3Components"), components);
    emit configurationChanged();
    appendLog(QStringLiteral("Rotated %1 to %2 degrees.")
                  .arg(componentId)
                  .arg(rotation));
    return;
  }

  // Imported C++ topology is structurally read-only, but rotating its visual
  // projection does not rewrite or recompile the source program.
  if (m_model.templateId.startsWith(QStringLiteral("cpp-"))) {
    QVariantMap topology =
        m_model.configuration.value(QStringLiteral("genericTopology")).toMap();
    QVariantList genericComponents =
        topology.value(QStringLiteral("components")).toList();
    for (QVariant &value : genericComponents) {
      QVariantMap component = value.toMap();
      if (component.value(QStringLiteral("id")).toString() != componentId)
        continue;
      const int rotation = ComponentGeometry::nextQuarterTurn(
          component.value(QStringLiteral("rotationDeg")).toDouble());
      component.insert(QStringLiteral("rotationDeg"), rotation);
      value = component;
      topology.insert(QStringLiteral("components"), genericComponents);
      topology.insert(QStringLiteral("routes"), QVariantMap{});
      GuiLayoutConfiguration::clearCppLayoutConnectionPorts(topology);
      storeEditedCppTopology(topology);
      emit configurationChanged();
      appendLog(QStringLiteral("Rotated %1 to %2 degrees.")
                    .arg(componentId)
                    .arg(rotation));
      return;
    }
    return;
  }

  // Built-in and imported CIM networks keep their electrical component data
  // unchanged. Store the graphical rotation with the existing diagram layout
  // overrides so that editing orientation cannot alter simulation results.
  const QStringList componentKeys{
      QStringLiteral("extraLines"), QStringLiteral("extraTransformers"),
      QStringLiteral("extraLoads"), QStringLiteral("baseComponents"),
      QStringLiteral("lines"),      QStringLiteral("transformers"),
      QStringLiteral("loads"),      QStringLiteral("generators"),
      QStringLiteral("shunts"),     QStringLiteral("resistors"),
      QStringLiteral("passives"),   QStringLiteral("currentSources"),
      QStringLiteral("switches"),   QStringLiteral("hvdcConverters"),
      QStringLiteral("dcLines")};
  bool found = false;
  int modelRotation = 0;
  for (const QString &key : componentKeys) {
    const QVariantList entries = m_model.configuration.value(key).toList();
    for (const QVariant &entry : entries) {
      const QVariantMap component = entry.toMap();
      if (component.value(QStringLiteral("id")).toString() != componentId)
        continue;
      modelRotation = component.value(QStringLiteral("rotationDeg")).toInt();
      found = true;
      break;
    }
    if (found)
      break;
  }
  if (!found && componentId == QStringLiteral("source") &&
      !m_model.configuration.value(QStringLiteral("sourceBus"))
           .toString()
           .isEmpty())
    found = true;
  if (!found)
    return;

  QVariantMap positions =
      m_model.configuration.value(QStringLiteral("diagramPositions")).toMap();
  QVariantMap position = positions.value(componentId).toMap();
  const int current =
      position.value(QStringLiteral("rotationDeg"), modelRotation).toInt();
  const int rotation = ComponentGeometry::nextQuarterTurn(current);
  position.insert(QStringLiteral("rotationDeg"), rotation);
  positions.insert(componentId, position);
  m_model.configuration.insert(QStringLiteral("diagramPositions"), positions);
  m_model.configuration.insert(QStringLiteral("diagramRoutes"), QVariantMap{});
  emit configurationChanged();
  appendLog(QStringLiteral("Rotated %1 to %2 degrees.")
                .arg(componentId)
                .arg(rotation));
}

void GuiController::flipComponent(const QString &componentId) {
  if (componentId.isEmpty())
    return;

  QVariantList canvasComponents =
      m_model.configuration.value(QStringLiteral("emt3Components")).toList();
  for (QVariant &value : canvasComponents) {
    QVariantMap component = value.toMap();
    if (component.value(QStringLiteral("id")).toString() != componentId)
      continue;
    component.insert(
        QStringLiteral("flipHorizontal"),
        !component.value(QStringLiteral("flipHorizontal")).toBool());
    const bool flipped =
        component.value(QStringLiteral("flipHorizontal")).toBool();
    value = component;
    m_model.configuration.insert(QStringLiteral("emt3Components"),
                                 canvasComponents);
    emit configurationChanged();
    appendLog(QStringLiteral("Flipped %1 %2.")
                  .arg(componentId, flipped
                                        ? QStringLiteral("left/right")
                                        : QStringLiteral("back to normal")));
    return;
  }

  if (m_model.templateId.startsWith(QStringLiteral("cpp-"))) {
    QVariantMap topology =
        m_model.configuration.value(QStringLiteral("genericTopology")).toMap();
    QVariantList components =
        topology.value(QStringLiteral("components")).toList();
    for (QVariant &value : components) {
      QVariantMap component = value.toMap();
      if (component.value(QStringLiteral("id")).toString() != componentId)
        continue;
      const bool flipped =
          !component.value(QStringLiteral("flipHorizontal")).toBool();
      component.insert(QStringLiteral("flipHorizontal"), flipped);
      value = component;
      topology.insert(QStringLiteral("components"), components);
      topology.insert(QStringLiteral("routes"), QVariantMap{});
      GuiLayoutConfiguration::clearCppLayoutConnectionPorts(topology);
      storeEditedCppTopology(topology);
      emit configurationChanged();
      appendLog(QStringLiteral("Flipped %1 %2.")
                    .arg(componentId, flipped
                                          ? QStringLiteral("left/right")
                                          : QStringLiteral("back to normal")));
      return;
    }
    return;
  }

  const QStringList componentKeys{
      QStringLiteral("extraLines"), QStringLiteral("extraTransformers"),
      QStringLiteral("extraLoads"), QStringLiteral("baseComponents"),
      QStringLiteral("lines"),      QStringLiteral("transformers"),
      QStringLiteral("loads"),      QStringLiteral("generators"),
      QStringLiteral("shunts"),     QStringLiteral("resistors"),
      QStringLiteral("passives"),   QStringLiteral("currentSources"),
      QStringLiteral("switches"),   QStringLiteral("hvdcConverters"),
      QStringLiteral("dcLines")};
  bool found = componentId == QStringLiteral("source") &&
               !m_model.configuration.value(QStringLiteral("sourceBus"))
                    .toString()
                    .isEmpty();
  bool modelFlip = false;
  for (const QString &key : componentKeys) {
    for (const QVariant &entry : m_model.configuration.value(key).toList()) {
      const QVariantMap component = entry.toMap();
      if (component.value(QStringLiteral("id")).toString() != componentId)
        continue;
      modelFlip = component.value(QStringLiteral("flipHorizontal")).toBool();
      found = true;
      break;
    }
    if (found)
      break;
  }
  if (!found)
    return;

  QVariantMap positions =
      m_model.configuration.value(QStringLiteral("diagramPositions")).toMap();
  QVariantMap position = positions.value(componentId).toMap();
  const bool flipped =
      !position.value(QStringLiteral("flipHorizontal"), modelFlip).toBool();
  position.insert(QStringLiteral("flipHorizontal"), flipped);
  positions.insert(componentId, position);
  m_model.configuration.insert(QStringLiteral("diagramPositions"), positions);
  m_model.configuration.insert(QStringLiteral("diagramRoutes"), QVariantMap{});
  emit configurationChanged();
  appendLog(QStringLiteral("Flipped %1 %2.")
                .arg(componentId, flipped ? QStringLiteral("left/right")
                                          : QStringLiteral("back to normal")));
}

void GuiController::rotateBus(const QString &busId) {
  if (busId.isEmpty())
    return;
  if (m_model.templateId.startsWith(QStringLiteral("cpp-"))) {
    QVariantMap topology =
        m_model.configuration.value(QStringLiteral("genericTopology")).toMap();
    QVariantList buses = topology.value(QStringLiteral("buses")).toList();
    for (QVariant &value : buses) {
      QVariantMap bus = value.toMap();
      if (bus.value(QStringLiteral("id")).toString() != busId)
        continue;
      const int rotation = ComponentGeometry::nextQuarterTurn(
          bus.value(QStringLiteral("rotationDeg")).toDouble());
      bus.insert(QStringLiteral("rotationDeg"), rotation);
      value = bus;
      topology.insert(QStringLiteral("buses"), buses);
      topology.insert(QStringLiteral("routes"), QVariantMap{});
      GuiLayoutConfiguration::clearCppLayoutConnectionPorts(topology);
      storeEditedCppTopology(topology);
      emit configurationChanged();
      appendLog(QStringLiteral("Rotated bus %1 to %2 degrees.")
                    .arg(busId)
                    .arg(rotation));
      return;
    }
    return;
  }

  QVariantMap positions =
      m_model.configuration.value(QStringLiteral("diagramPositions")).toMap();
  QVariantMap position = positions.value(busId).toMap();
  double currentRotation =
      position.value(QStringLiteral("rotationDeg")).toDouble();
  bool found = false;
  for (const QString &key :
       {QStringLiteral("buses"), QStringLiteral("layoutBuses"),
        QStringLiteral("extraBuses"), QStringLiteral("dcBuses")}) {
    for (const QVariant &entry : m_model.configuration.value(key).toList()) {
      const QVariantMap bus = entry.toMap();
      if (bus.value(QStringLiteral("id")).toString() != busId)
        continue;
      if (!position.contains(QStringLiteral("rotationDeg")))
        currentRotation = bus.value(QStringLiteral("rotationDeg")).toDouble();
      found = true;
      break;
    }
    if (found)
      break;
  }
  if (!found)
    return;
  const int rotation = ComponentGeometry::nextQuarterTurn(currentRotation);
  position.insert(QStringLiteral("rotationDeg"), rotation);
  positions.insert(busId, position);
  m_model.configuration.insert(QStringLiteral("diagramPositions"), positions);
  m_model.configuration.insert(QStringLiteral("diagramRoutes"), QVariantMap{});
  emit configurationChanged();
  appendLog(
      QStringLiteral("Rotated bus %1 to %2 degrees.").arg(busId).arg(rotation));
}

void GuiController::flipBus(const QString &busId) {
  if (busId.isEmpty())
    return;
  if (m_model.templateId.startsWith(QStringLiteral("cpp-"))) {
    QVariantMap topology =
        m_model.configuration.value(QStringLiteral("genericTopology")).toMap();
    QVariantList buses = topology.value(QStringLiteral("buses")).toList();
    for (QVariant &value : buses) {
      QVariantMap bus = value.toMap();
      if (bus.value(QStringLiteral("id")).toString() != busId)
        continue;
      const bool flipped =
          !bus.value(QStringLiteral("flipHorizontal")).toBool();
      bus.insert(QStringLiteral("flipHorizontal"), flipped);
      value = bus;
      topology.insert(QStringLiteral("buses"), buses);
      topology.insert(QStringLiteral("routes"), QVariantMap{});
      GuiLayoutConfiguration::clearCppLayoutConnectionPorts(topology);
      storeEditedCppTopology(topology);
      emit configurationChanged();
      appendLog(QStringLiteral("Flipped bus %1 %2.")
                    .arg(busId, flipped ? QStringLiteral("left/right")
                                        : QStringLiteral("back to normal")));
      return;
    }
    return;
  }

  QVariantMap positions =
      m_model.configuration.value(QStringLiteral("diagramPositions")).toMap();
  QVariantMap position = positions.value(busId).toMap();
  bool modelFlip = false;
  bool found = false;
  for (const QString &key :
       {QStringLiteral("buses"), QStringLiteral("layoutBuses"),
        QStringLiteral("extraBuses"), QStringLiteral("dcBuses")}) {
    for (const QVariant &entry : m_model.configuration.value(key).toList()) {
      const QVariantMap bus = entry.toMap();
      if (bus.value(QStringLiteral("id")).toString() != busId)
        continue;
      modelFlip = bus.value(QStringLiteral("flipHorizontal")).toBool();
      found = true;
      break;
    }
    if (found)
      break;
  }
  if (!found)
    return;
  const bool flipped =
      !position.value(QStringLiteral("flipHorizontal"), modelFlip).toBool();
  position.insert(QStringLiteral("flipHorizontal"), flipped);
  positions.insert(busId, position);
  m_model.configuration.insert(QStringLiteral("diagramPositions"), positions);
  m_model.configuration.insert(QStringLiteral("diagramRoutes"), QVariantMap{});
  emit configurationChanged();
  appendLog(QStringLiteral("Flipped bus %1 %2.")
                .arg(busId, flipped ? QStringLiteral("left/right")
                                    : QStringLiteral("back to normal")));
}
