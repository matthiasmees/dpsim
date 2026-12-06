// SPDX-License-Identifier: MPL-2.0

#include "GuiController.h"

#include "ComponentGeometry.h"
#include "GuiLayoutConfiguration.h"

#include <algorithm>
#include <cmath>

void GuiController::moveComponent(const QString &kind,
                                  const QString &componentId, double x,
                                  double y) {
  if (!std::isfinite(x) || !std::isfinite(y))
    return;
  if (m_model.templateId.startsWith(QStringLiteral("cpp-"))) {
    QVariantMap topology =
        m_model.configuration.value(QStringLiteral("genericTopology")).toMap();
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
      storeEditedCppTopology(topology);
      emit configurationChanged();
      return;
    }
    return;
  }
  const QVariantList canvasComponents =
      m_model.configuration.value(QStringLiteral("emt3Components")).toList();
  const bool isCanvasComponent =
      m_model.templateId == QStringLiteral("emt3-canvas") ||
      std::any_of(canvasComponents.cbegin(), canvasComponents.cend(),
                  [&componentId](const QVariant &value) {
                    return value.toMap().value(QStringLiteral("id")) ==
                           componentId;
                  });
  if (isCanvasComponent) {
    QVariantList components =
        m_model.configuration.value(QStringLiteral("emt3Components")).toList();
    for (QVariant &value : components) {
      QVariantMap component = value.toMap();
      if (component.value(QStringLiteral("id")).toString() != componentId)
        continue;
      component.insert(QStringLiteral("x"), std::clamp(x, 0.05, 0.95));
      component.insert(QStringLiteral("y"), std::clamp(y, 0.08, 0.92));
      value = component;
      m_model.configuration.insert(QStringLiteral("emt3Components"),
                                   components);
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
      m_model.configuration.value(QStringLiteral("diagramPositions")).toMap();
  positions.insert(componentId, QVariantMap{{QStringLiteral("x"), px},
                                            {QStringLiteral("y"), py}});
  m_model.configuration.insert(QStringLiteral("diagramPositions"), positions);
  m_model.configuration.insert(QStringLiteral("diagramRoutes"), QVariantMap{});
  emit configurationChanged();
}
