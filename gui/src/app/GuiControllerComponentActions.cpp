// SPDX-License-Identifier: MPL-2.0

#include "GuiController.h"

#include "GuiModelIdentifiers.h"

#include <QSet>

#include <algorithm>
#include <cmath>
#include <utility>

void GuiController::deleteComponent(const QString &kind,
                                    const QString &componentId) {
  QVariantList components =
      m_model.configuration.value(QStringLiteral("emt3Components")).toList();
  const bool isCanvasComponent =
      m_model.templateId == QStringLiteral("emt3-canvas") ||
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
        m_model.configuration.insert(QStringLiteral("emt3Components"),
                                     components);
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
  } else if (kind == QStringLiteral("shunt")) {
    QVariantList shunts =
        m_model.configuration.value(QStringLiteral("shunts")).toList();
    const auto oldSize = shunts.size();
    shunts.erase(
        std::remove_if(
            shunts.begin(), shunts.end(),
            [&componentId](const QVariant &entry) {
              return entry.toMap().value(QStringLiteral("id")).toString() ==
                     componentId;
            }),
        shunts.end());
    if (shunts.size() == oldSize)
      return;
    m_model.configuration.insert(QStringLiteral("shunts"), shunts);
    QVariantMap positions =
        m_model.configuration.value(QStringLiteral("diagramPositions")).toMap();
    positions.remove(componentId);
    m_model.configuration.insert(QStringLiteral("diagramPositions"), positions);
    m_model.configuration.insert(QStringLiteral("diagramRoutes"),
                                 QVariantMap{});
    emit configurationChanged();
    appendLog(QStringLiteral("Removed shunt %1.").arg(componentId));
  } else if (kind == QStringLiteral("bus")) {
    removeBus(componentId);
  }
}

QString GuiController::duplicateComponent(const QString &componentId, double x,
                                          double y) {
  if (componentId.isEmpty() || !std::isfinite(x) || !std::isfinite(y))
    return {};
  QVariantList components =
      m_model.configuration.value(QStringLiteral("emt3Components")).toList();
  for (const QVariant &value : std::as_const(components)) {
    QVariantMap component = value.toMap();
    if (component.value(QStringLiteral("id")).toString() != componentId)
      continue;
    const QString kind = component.value(QStringLiteral("kind")).toString();
    const QString id = GuiModelIdentifiers::nextSequentialId(
        components, kind + QLatin1Char('_'));
    component.insert(QStringLiteral("id"), id);
    component.insert(QStringLiteral("title"),
                     component.value(QStringLiteral("title"), kind).toString() +
                         QStringLiteral(" copy"));
    component.insert(QStringLiteral("x"), std::clamp(x, 0.04, 0.96));
    component.insert(QStringLiteral("y"), std::clamp(y, 0.06, 0.94));
    components.push_back(component);
    m_model.configuration.insert(QStringLiteral("emt3Components"), components);
    emit configurationChanged();
    appendLog(QStringLiteral("Duplicated %1 as %2.").arg(componentId, id));
    return id;
  }
  appendLog(QStringLiteral("This component cannot be duplicated in the "
                           "current model."));
  return {};
}

void GuiController::setComponentPowerFlowRole(const QString &componentId,
                                              const QString &role) {
  static const QSet<QString> roles{QStringLiteral("PQ"), QStringLiteral("PV"),
                                   QStringLiteral("VD")};
  if (!roles.contains(role))
    return;
  QVariantList components =
      m_model.configuration.value(QStringLiteral("emt3Components")).toList();
  for (QVariant &value : components) {
    QVariantMap component = value.toMap();
    if (component.value(QStringLiteral("id")).toString() != componentId)
      continue;
    const QString kind = component.value(QStringLiteral("kind")).toString();
    if (!kind.startsWith(QStringLiteral("synchronous-generator")) &&
        kind != QStringLiteral("ssn-synchronous-generator") &&
        kind != QStringLiteral("ssn-synchronous-generator-full-order") &&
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
    m_model.configuration.insert(QStringLiteral("emt3Components"), components);
    emit configurationChanged();
    appendLog(QStringLiteral("Assigned %1 as the %2 power-flow node.")
                  .arg(componentId, role));
    return;
  }
}
