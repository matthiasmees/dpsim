// SPDX-License-Identifier: MPL-2.0

#include "GuiController.h"

#include "GuiLayoutConfiguration.h"

#include <QFutureWatcher>
#include <QMap>
#include <QPointF>
#include <QVariantList>
#include <QtConcurrent/QtConcurrentRun>

#include <algorithm>
#include <cmath>
#include <exception>

namespace {
QString layoutBusListKey(const QVariantMap &configuration,
                         const QString &templateId) {
  if (templateId == QStringLiteral("ieee9-pf") &&
      !configuration.value(QStringLiteral("layoutBuses")).toList().isEmpty())
    return QStringLiteral("layoutBuses");
  return configuration.value(QStringLiteral("buses")).toList().isEmpty() &&
                 !configuration.value(QStringLiteral("layoutBuses"))
                      .toList()
                      .isEmpty()
             ? QStringLiteral("layoutBuses")
             : QStringLiteral("buses");
}

void annotateRenderedOrientations(QVariantMap &positions,
                                  const QVariantMap &configuration,
                                  double canvasWidth, double canvasHeight) {
  QMap<QString, QVariantMap> components;
  const auto collect = [&components](const QVariantList &items,
                                     const QString &kind = QString()) {
    for (const QVariant &value : items) {
      QVariantMap item = value.toMap();
      if (!item.contains(QStringLiteral("kind")) && !kind.isEmpty())
        item.insert(QStringLiteral("kind"), kind);
      const QVariantList connections =
          item.value(QStringLiteral("connections")).toList();
      if (item.value(QStringLiteral("from")).toString().isEmpty() &&
          connections.size() > 1)
        item.insert(QStringLiteral("from"), connections[0].toString());
      if (item.value(QStringLiteral("to")).toString().isEmpty() &&
          connections.size() > 1)
        item.insert(QStringLiteral("to"), connections[1].toString());
      if (item.value(QStringLiteral("bus")).toString().isEmpty() &&
          connections.size() == 1)
        item.insert(QStringLiteral("bus"), connections.front().toString());
      const QString id = item.value(QStringLiteral("id")).toString();
      if (!id.isEmpty())
        components.insert(id, item);
    }
  };
  collect(configuration.value(QStringLiteral("baseComponents")).toList());
  collect(configuration.value(QStringLiteral("emt3Components")).toList(),
          QStringLiteral("component"));
  collect(configuration.value(QStringLiteral("lines")).toList(),
          QStringLiteral("line"));
  collect(configuration.value(QStringLiteral("transformers")).toList(),
          QStringLiteral("transformer"));
  collect(configuration.value(QStringLiteral("generators")).toList(),
          QStringLiteral("generator"));
  collect(configuration.value(QStringLiteral("loads")).toList(),
          QStringLiteral("load"));
  collect(configuration.value(QStringLiteral("extraLines")).toList(),
          QStringLiteral("line"));
  collect(configuration.value(QStringLiteral("extraTransformers")).toList(),
          QStringLiteral("transformer"));
  collect(configuration.value(QStringLiteral("extraLoads")).toList(),
          QStringLiteral("load"));

  QMap<QString, QPointF> busCenters;
  for (auto it = positions.cbegin(); it != positions.cend(); ++it) {
    if (!it.key().startsWith(QStringLiteral("bus:")))
      continue;
    const QVariantMap point = it.value().toMap();
    busCenters.insert(it.key().mid(4),
                      QPointF(point.value(QStringLiteral("x")).toDouble(),
                              point.value(QStringLiteral("y")).toDouble()));
  }
  struct BusAxisEvidence {
    double xx = 0.0;
    double xy = 0.0;
    double yy = 0.0;
  };
  QMap<QString, BusAxisEvidence> busAxes;
  const auto busPoint = [&busCenters](const QString &id) {
    const auto found = busCenters.constFind(id);
    return found == busCenters.cend() ? QPointF(0.5, 0.5) : found.value();
  };
  for (auto it = components.cbegin(); it != components.cend(); ++it) {
    const QVariantMap component = it.value();
    const QString fromId = component.value(QStringLiteral("from")).toString();
    const QString toId = component.value(QStringLiteral("to")).toString();
    const QString busId = component.value(QStringLiteral("bus")).toString();
    const QString kind = component.value(QStringLiteral("kind")).toString();
    const bool oneTerminal =
        !busId.isEmpty() || kind == QStringLiteral("load") ||
        kind == QStringLiteral("generator") || kind == QStringLiteral("source");
    if (!oneTerminal && !fromId.isEmpty() && !toId.isEmpty()) {
      const QPointF from = busPoint(fromId);
      const QPointF to = busPoint(toId);
      const double dx = (to.x() - from.x()) * canvasWidth;
      const double dy = (to.y() - from.y()) * canvasHeight;
      busAxes[fromId].xx += dx * dx;
      busAxes[fromId].xy += dx * dy;
      busAxes[fromId].yy += dy * dy;
      busAxes[toId].xx += dx * dx;
      busAxes[toId].xy += dx * dy;
      busAxes[toId].yy += dy * dy;
    }

    QVariantMap point =
        positions.value(QStringLiteral("component:") + it.key()).toMap();
    if (point.isEmpty())
      continue;
    bool verticalBranch = false;
    if (oneTerminal) {
      QString attachedBus = busId;
      if (attachedBus.isEmpty())
        attachedBus =
            configuration.value(QStringLiteral("sourceBus")).toString();
      const QPointF center(point.value(QStringLiteral("x")).toDouble(),
                           point.value(QStringLiteral("y")).toDouble());
      const QPointF bus = busPoint(attachedBus);
      verticalBranch = std::abs((bus.y() - center.y()) * canvasHeight) >
                       std::abs((bus.x() - center.x()) * canvasWidth);
    } else {
      const QPointF from = busPoint(fromId);
      const QPointF to = busPoint(toId);
      verticalBranch = std::abs((to.y() - from.y()) * canvasHeight) >
                       std::abs((to.x() - from.x()) * canvasWidth);
    }
    const bool symbolVertical =
        kind == QStringLiteral("source") || kind == QStringLiteral("generator");
    point.insert(QStringLiteral("rotationDeg"),
                 verticalBranch == symbolVertical ? 0 : 90);
    positions.insert(QStringLiteral("component:") + it.key(), point);
  }

  for (auto it = busAxes.cbegin(); it != busAxes.cend(); ++it) {
    const double angle = 0.5 * std::atan2(2.0 * it->xy, it->xx - it->yy);
    const bool branchHorizontal =
        std::abs(std::cos(angle)) >= std::abs(std::sin(angle));
    QVariantMap point =
        positions.value(QStringLiteral("bus:") + it.key()).toMap();
    if (!point.isEmpty()) {
      // Orient the busbar across the dominant branch flow so the wires
      // pass through the bar and attach at the midpoint of its long edges.
      point.insert(QStringLiteral("rotationDeg"), branchHorizontal ? 90 : 0);
      positions.insert(QStringLiteral("bus:") + it.key(), point);
    }
  }
}

QVariantMap graphvizInputForTemplate(const QString &templateId,
                                     const QVariantMap &configuration) {
  if (!templateId.startsWith(QStringLiteral("cpp-")))
    return configuration;
  QVariantMap input = configuration;
  const QVariantMap topology =
      configuration.value(QStringLiteral("genericTopology")).toMap();
  input.insert(QStringLiteral("buses"),
               topology.value(QStringLiteral("buses")));
  input.insert(QStringLiteral("baseComponents"),
               topology.value(QStringLiteral("components")));
  return input;
}

void applyRenderedCppLayout(QVariantMap &configuration,
                            const QVariantMap &rendered) {
  QVariantMap topology =
      configuration.value(QStringLiteral("genericTopology")).toMap();
  QVariantMap positions = rendered.value(QStringLiteral("positions")).toMap();
  QVariantList buses = topology.value(QStringLiteral("buses")).toList();
  for (QVariant &value : buses) {
    QVariantMap bus = value.toMap();
    const QString key =
        QStringLiteral("bus:") + bus.value(QStringLiteral("id")).toString();
    if (!positions.contains(key))
      continue;
    const QVariantMap point = positions.take(key).toMap();
    for (const QString &field :
         {QStringLiteral("x"), QStringLiteral("y"),
          QStringLiteral("rotationDeg"), QStringLiteral("busbarLength")})
      if (point.contains(field))
        bus.insert(field, point.value(field));
    value = bus;
  }
  QVariantList components =
      topology.value(QStringLiteral("components")).toList();
  const QVariantMap connectionPorts =
      rendered.value(QStringLiteral("connectionPorts")).toMap();
  for (QVariant &value : components) {
    QVariantMap component = value.toMap();
    const QString key = QStringLiteral("component:") +
                        component.value(QStringLiteral("id")).toString();
    if (!positions.contains(key))
      continue;
    const QVariantMap point = positions.value(key).toMap();
    for (const QString &field : {QStringLiteral("x"), QStringLiteral("y"),
                                 QStringLiteral("rotationDeg")})
      if (point.contains(field))
        component.insert(field, point.value(field));
    const QString id = component.value(QStringLiteral("id")).toString();
    const QString from = component.value(QStringLiteral("from")).toString();
    const QString to = component.value(QStringLiteral("to")).toString();
    const QString bus = component.value(QStringLiteral("bus")).toString();
    const auto applyPort = [&](const QString &busId,
                               const QString &busPortField,
                               const QString &componentPortField) {
      const QVariantMap ports =
          connectionPorts.value(id + QLatin1Char('|') + busId).toMap();
      if (ports.isEmpty())
        return;
      component.insert(busPortField, ports.value(QStringLiteral("busPort")));
      component.insert(componentPortField,
                       ports.value(QStringLiteral("componentPort")));
    };
    if (!from.isEmpty() && !to.isEmpty()) {
      applyPort(from, QStringLiteral("fromBusPort"),
                QStringLiteral("fromComponentPortSide"));
      applyPort(to, QStringLiteral("toBusPort"),
                QStringLiteral("toComponentPortSide"));
    } else if (!bus.isEmpty()) {
      applyPort(bus, QStringLiteral("busPort"),
                QStringLiteral("componentPortSide"));
    }
    value = component;
  }
  topology.insert(QStringLiteral("buses"), buses);
  topology.insert(QStringLiteral("components"), components);
  // Store the shortest chosen terminal/side assignments, then let the canvas
  // draw those ports live. Reusing the precomputed polylines here makes the
  // first post-layout frame disagree with the correct live redraw after drag.
  topology.insert(QStringLiteral("routes"),
                  rendered.value(QStringLiteral("routes")));
  topology.insert(QStringLiteral("connectionPorts"), connectionPorts);
  topology.insert(QStringLiteral("routesUseIecPorts"), false);
  topology.insert(QStringLiteral("canvasWidth"),
                  rendered.value(QStringLiteral("canvasWidth")));
  topology.insert(QStringLiteral("canvasHeight"),
                  rendered.value(QStringLiteral("canvasHeight")));
  configuration.insert(QStringLiteral("genericTopology"), topology);
}

} // namespace

void GuiController::autoLayout(const QString &layoutName, double canvasWidth,
                               double canvasHeight) {
  Q_UNUSED(layoutName);
  const QString selectedLayout = QStringLiteral("Grid-aware Graphviz");
  m_topologyLayoutName = selectedLayout;
  if (m_lastAutoLayoutTemplateId == m_templateId &&
      m_lastAutoLayoutConfiguration ==
          GuiLayoutConfiguration::autoLayoutInputSignature(m_configuration))
    return;
  const QVariantMap layoutConfiguration =
      graphvizInputForTemplate(m_templateId, m_configuration);
  if (m_templateId.startsWith(QStringLiteral("cpp-"))) {
    if (layoutConfiguration.value(QStringLiteral("buses")).toList().isEmpty())
      return;
    try {
      const QVariantMap rendered = m_topologyLayout.renderLayout(
          m_templateId, layoutConfiguration, selectedLayout, canvasWidth,
          canvasHeight);
      QVariantMap positions =
          rendered.value(QStringLiteral("positions")).toMap();
      annotateRenderedOrientations(
          positions, layoutConfiguration,
          rendered.value(QStringLiteral("canvasWidth"), canvasWidth).toDouble(),
          rendered.value(QStringLiteral("canvasHeight"), canvasHeight)
              .toDouble());
      QVariantMap adjusted = rendered;
      adjusted.insert(QStringLiteral("positions"), positions);
      applyRenderedCppLayout(m_configuration, adjusted);
      m_genericTopologyLayouts.insert(
          m_templateId,
          QVariantMap{{QStringLiteral("Quadratic"),
                       m_configuration.value(QStringLiteral("genericTopology"))
                           .toMap()}});
      m_lastAutoLayoutTemplateId = m_templateId;
      m_lastAutoLayoutConfiguration =
          GuiLayoutConfiguration::autoLayoutInputSignature(m_configuration);
      ++m_caseRevision;
      emit configurationChanged();
      appendLog(
          QStringLiteral("Arranged imported C++ topology using the %1 layout.")
              .arg(selectedLayout));
    } catch (const std::exception &error) {
      reportError(QStringLiteral("Topology layout failed"),
                  QString::fromUtf8(error.what()),
                  QStringLiteral("Check that the imported example exposes a "
                                 "valid connected topology."));
    }
    return;
  }
  const QString busesKey = layoutBusListKey(layoutConfiguration, m_templateId);
  if (layoutConfiguration.value(busesKey).toList().isEmpty()) {
    m_lastAutoLayoutTemplateId = m_templateId;
    m_lastAutoLayoutConfiguration =
        GuiLayoutConfiguration::autoLayoutInputSignature(m_configuration);
    return;
  }

  try {
    const QVariantMap rendered = m_topologyLayout.renderLayout(
        m_templateId, layoutConfiguration, selectedLayout, canvasWidth,
        canvasHeight);
    QVariantMap renderedPositions =
        rendered.value(QStringLiteral("positions")).toMap();
    if (renderedPositions.isEmpty())
      throw std::runtime_error("Graphviz returned no layout coordinates.");
    const double resultWidth =
        rendered.value(QStringLiteral("canvasWidth"), canvasWidth).toDouble();
    const double resultHeight =
        rendered.value(QStringLiteral("canvasHeight"), canvasHeight).toDouble();
    annotateRenderedOrientations(renderedPositions, m_configuration,
                                 resultWidth, resultHeight);
    const QString busesKey = layoutBusListKey(m_configuration, m_templateId);
    QVariantList buses = m_configuration.value(busesKey).toList();
    for (QVariant &value : buses) {
      QVariantMap bus = value.toMap();
      const QString key =
          QStringLiteral("bus:") + bus.value(QStringLiteral("id")).toString();
      if (!renderedPositions.contains(key))
        continue;
      const QVariantMap point = renderedPositions.take(key).toMap();
      bus.insert(QStringLiteral("x"), point.value(QStringLiteral("x")));
      bus.insert(QStringLiteral("y"), point.value(QStringLiteral("y")));
      bus.insert(QStringLiteral("rotationDeg"),
                 point.value(QStringLiteral("rotationDeg"), 0));
      bus.insert(QStringLiteral("busbarLength"),
                 point.value(QStringLiteral("busbarLength"), 100.0));
      value = bus;
    }
    QVariantMap positions =
        m_configuration.value(QStringLiteral("diagramPositions")).toMap();
    for (auto it = renderedPositions.cbegin(); it != renderedPositions.cend();
         ++it) {
      if (it.key().startsWith(QStringLiteral("component:")))
        positions.insert(it.key().mid(10), it.value());
    }
    m_configuration.insert(busesKey, buses);
    m_configuration.insert(QStringLiteral("diagramPositions"), positions);
    m_configuration.insert(QStringLiteral("diagramRoutes"),
                           rendered.value(QStringLiteral("routes")));
    m_configuration.insert(QStringLiteral("diagramCanvasWidth"), resultWidth);
    m_configuration.insert(QStringLiteral("diagramCanvasHeight"), resultHeight);
    m_lastAutoLayoutTemplateId = m_templateId;
    m_lastAutoLayoutConfiguration =
        GuiLayoutConfiguration::autoLayoutInputSignature(m_configuration);
    emit configurationChanged();
    if (!m_initializing)
      appendLog(QStringLiteral("Arranged blocks using the %1 topology layout.")
                    .arg(selectedLayout));
  } catch (const std::exception &error) {
    reportError(QStringLiteral("Topology layout failed"),
                QString::fromUtf8(error.what()),
                QStringLiteral("Check that the selected network has valid bus "
                               "and component connections."));
  }
}

void GuiController::autoLayoutAsync(const QString &layoutName,
                                    double canvasWidth, double canvasHeight) {
  Q_UNUSED(layoutName);
  const QString selectedLayout = QStringLiteral("Grid-aware Graphviz");
  m_topologyLayoutName = selectedLayout;
  if (m_lastAutoLayoutTemplateId == m_templateId &&
      m_lastAutoLayoutConfiguration ==
          GuiLayoutConfiguration::autoLayoutInputSignature(m_configuration))
    return;
  const QVariantMap layoutConfiguration =
      graphvizInputForTemplate(m_templateId, m_configuration);
  const QString busesKey = layoutBusListKey(layoutConfiguration, m_templateId);
  if (layoutConfiguration.value(busesKey).toList().isEmpty()) {
    m_lastAutoLayoutTemplateId = m_templateId;
    m_lastAutoLayoutConfiguration =
        GuiLayoutConfiguration::autoLayoutInputSignature(m_configuration);
    return;
  }
  if (m_layouting && m_layoutWorkerActive) {
    const bool sameActiveRequest =
        m_pendingLayoutName == selectedLayout &&
        m_pendingLayoutTemplateId == m_templateId &&
        m_pendingLayoutConfiguration == m_configuration;
    const bool sameDeferredRequest =
        m_hasDeferredLayout && m_deferredLayoutTemplateId == m_templateId &&
        m_deferredLayoutConfiguration == m_configuration;
    if (sameDeferredRequest) {
      m_deferredLayoutCanvasWidth = canvasWidth;
      m_deferredLayoutCanvasHeight = canvasHeight;
      return;
    }
    if (sameActiveRequest && !m_hasDeferredLayout)
      return;

    // Keep only the newest changed input while Graphviz finishes the active
    // request. The active result becomes stale, and the newest layout starts
    // after that worker exits instead of queuing parallel layout jobs.
    m_hasDeferredLayout = true;
    m_deferredLayoutTemplateId = m_templateId;
    m_deferredLayoutConfiguration = m_configuration;
    m_deferredLayoutCanvasWidth = canvasWidth;
    m_deferredLayoutCanvasHeight = canvasHeight;
    ++m_layoutRequestId;
    return;
  }

  const QString templateId = m_templateId;
  const QVariantMap configuration = m_configuration;
  const QVariantMap inputConfiguration = layoutConfiguration;
  const quint64 requestId = ++m_layoutRequestId;
  m_pendingLayoutName = selectedLayout;
  m_pendingLayoutTemplateId = templateId;
  m_pendingLayoutConfiguration = configuration;
  m_layoutWorkerActive = true;
  if (!m_layouting) {
    m_layouting = true;
    m_maxConcurrentLayoutWorkers->store(0);
    emit layoutingChanged();
  }

  const DpsimTopologyLayout layout = m_topologyLayout;
  const auto activeLayoutWorkers = m_activeLayoutWorkers;
  const auto maxConcurrentLayoutWorkers = m_maxConcurrentLayoutWorkers;
  auto *watcher = new QFutureWatcher<QVariantMap>(this);
  connect(
      watcher, &QFutureWatcher<QVariantMap>::finished, this,
      [this, watcher, templateId, selectedLayout, configuration,
       inputConfiguration, requestId, canvasWidth, canvasHeight]() {
        m_layoutWorkerActive = false;
        if (requestId != m_layoutRequestId) {
          watcher->deleteLater();
          if (m_hasDeferredLayout) {
            const QString deferredTemplateId = m_deferredLayoutTemplateId;
            const QVariantMap deferredConfiguration =
                m_deferredLayoutConfiguration;
            const double deferredCanvasWidth = m_deferredLayoutCanvasWidth;
            const double deferredCanvasHeight = m_deferredLayoutCanvasHeight;
            m_hasDeferredLayout = false;
            m_deferredLayoutTemplateId.clear();
            m_deferredLayoutConfiguration.clear();
            if (deferredTemplateId == m_templateId &&
                deferredConfiguration == m_configuration) {
              autoLayoutAsync(QString{}, deferredCanvasWidth,
                              deferredCanvasHeight);
              if (!m_layoutWorkerActive && m_layouting) {
                m_layouting = false;
                emit layoutingChanged();
              }
            } else {
              m_layouting = false;
              emit layoutingChanged();
            }
          } else {
            m_layouting = false;
            emit layoutingChanged();
          }
          return;
        }

        m_layouting = false;
        emit layoutingChanged();
        if (templateId != m_templateId ||
            selectedLayout != m_topologyLayoutName ||
            configuration != m_configuration) {
          appendLog(QStringLiteral(
              "Skipped a stale auto layout because the case changed."));
          watcher->deleteLater();
          return;
        }

        try {
          const QVariantMap rendered = watcher->result();
          QVariantMap renderedPositions =
              rendered.value(QStringLiteral("positions")).toMap();
          annotateRenderedOrientations(
              renderedPositions, inputConfiguration,
              rendered.value(QStringLiteral("canvasWidth"), canvasWidth)
                  .toDouble(),
              rendered.value(QStringLiteral("canvasHeight"), canvasHeight)
                  .toDouble());
          if (!renderedPositions.isEmpty()) {
            if (templateId.startsWith(QStringLiteral("cpp-"))) {
              QVariantMap adjusted = rendered;
              adjusted.insert(QStringLiteral("positions"), renderedPositions);
              applyRenderedCppLayout(m_configuration, adjusted);
              m_genericTopologyLayouts.insert(
                  templateId,
                  QVariantMap{
                      {QStringLiteral("Quadratic"),
                       m_configuration.value(QStringLiteral("genericTopology"))
                           .toMap()}});
              m_lastAutoLayoutTemplateId = templateId;
              m_lastAutoLayoutConfiguration =
                  GuiLayoutConfiguration::autoLayoutInputSignature(
                      m_configuration);
              emit configurationChanged();
              appendLog(
                  QStringLiteral(
                      "Arranged imported C++ topology using the %1 layout.")
                      .arg(selectedLayout));
              watcher->deleteLater();
              return;
            }
            const QString busesKey =
                layoutBusListKey(m_configuration, templateId);
            QVariantList buses = m_configuration.value(busesKey).toList();
            for (QVariant &value : buses) {
              QVariantMap bus = value.toMap();
              const QString positionKey =
                  QStringLiteral("bus:") +
                  bus.value(QStringLiteral("id")).toString();
              if (!renderedPositions.contains(positionKey))
                continue;
              const QVariantMap point =
                  renderedPositions.take(positionKey).toMap();
              bus.insert(QStringLiteral("x"), point.value(QStringLiteral("x")));
              bus.insert(QStringLiteral("y"), point.value(QStringLiteral("y")));
              bus.insert(QStringLiteral("rotationDeg"),
                         point.value(QStringLiteral("rotationDeg"), 0));
              bus.insert(QStringLiteral("busbarLength"),
                         point.value(QStringLiteral("busbarLength"), 100.0));
              value = bus;
            }
            QVariantMap positions =
                m_configuration.value(QStringLiteral("diagramPositions"))
                    .toMap();
            for (auto it = renderedPositions.cbegin();
                 it != renderedPositions.cend(); ++it) {
              if (!it.key().startsWith(QStringLiteral("component:")))
                continue;
              positions.insert(it.key().mid(10), it.value());
            }
            m_configuration.insert(busesKey, buses);
            m_configuration.insert(QStringLiteral("diagramPositions"),
                                   positions);
            m_configuration.insert(QStringLiteral("diagramRoutes"),
                                   rendered.value(QStringLiteral("routes")));
            m_configuration.insert(
                QStringLiteral("diagramCanvasWidth"),
                rendered.value(QStringLiteral("canvasWidth"), canvasWidth));
            m_configuration.insert(
                QStringLiteral("diagramCanvasHeight"),
                rendered.value(QStringLiteral("canvasHeight"), canvasHeight));
            m_lastAutoLayoutTemplateId = templateId;
            m_lastAutoLayoutConfiguration =
                GuiLayoutConfiguration::autoLayoutInputSignature(
                    m_configuration);
            emit configurationChanged();
            if (!m_initializing)
              appendLog(QStringLiteral(
                            "Arranged blocks using the %1 topology layout.")
                            .arg(selectedLayout));
          } else {
            reportError(
                QStringLiteral("Topology layout failed"),
                QStringLiteral("The layout engine returned no positions."),
                QStringLiteral("Check that the imported network contains buses "
                               "and valid connections."));
          }
        } catch (const std::exception &error) {
          reportError(QStringLiteral("Topology layout failed"),
                      QString::fromUtf8(error.what()),
                      QStringLiteral("Check that the selected example exposes "
                                     "a valid connected topology."));
        }
        watcher->deleteLater();
      });
  watcher->setFuture(QtConcurrent::run(
      [layout, templateId, inputConfiguration, selectedLayout, canvasWidth,
       canvasHeight, activeLayoutWorkers, maxConcurrentLayoutWorkers]() {
        const int activeCount = activeLayoutWorkers->fetch_add(1) + 1;
        int maxCount = maxConcurrentLayoutWorkers->load();
        while (activeCount > maxCount &&
               !maxConcurrentLayoutWorkers->compare_exchange_weak(
                   maxCount, activeCount)) {
        }
        try {
          QVariantMap rendered =
              layout.renderLayout(templateId, inputConfiguration,
                                  selectedLayout, canvasWidth, canvasHeight);
          activeLayoutWorkers->fetch_sub(1);
          return rendered;
        } catch (...) {
          activeLayoutWorkers->fetch_sub(1);
          throw;
        }
      }));
}
