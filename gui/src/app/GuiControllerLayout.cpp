// SPDX-License-Identifier: MPL-2.0

#include "GuiController.h"

#include "DpsimTopologyLayout.h"
#include "GuiLayoutConfiguration.h"
#include "GuiLayoutOrientation.h"
#include "GuiLayoutResultApplier.h"

#include <QFutureWatcher>
#include <QVariantList>
#include <QtConcurrent/QtConcurrentRun>

#include <exception>

namespace {

const QStringList kAuthoredLayoutFields{QStringLiteral("diagramPositions"),
                                        QStringLiteral("diagramRoutes"),
                                        QStringLiteral("diagramCanvasWidth"),
                                        QStringLiteral("diagramCanvasHeight")};
const QStringList kAuthoredPositionLists{
    QStringLiteral("buses"), QStringLiteral("dcBuses"),
    QStringLiteral("layoutBuses"), QStringLiteral("emt3Components")};

QVariantMap positionFields(const QVariantMap &item) {
  QVariantMap result;
  for (const QString &field :
       {QStringLiteral("x"), QStringLiteral("y"), QStringLiteral("rotationDeg"),
        QStringLiteral("flipHorizontal"), QStringLiteral("busbarLength")}) {
    if (item.contains(field))
      result.insert(field, item.value(field));
  }
  return result;
}

} // namespace

namespace {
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

} // namespace

void GuiController::autoLayout(const QString &layoutName, double canvasWidth,
                               double canvasHeight) {
  Q_UNUSED(layoutName);
  const QString selectedLayout = QStringLiteral("Grid-aware Graphviz");
  m_topologyLayout.layoutName = selectedLayout;
  if (m_topologyLayout.lastAutoTemplateId == m_model.templateId &&
      m_topologyLayout.lastAutoConfiguration ==
          GuiLayoutConfiguration::autoLayoutInputSignature(
              m_model.configuration))
    return;
  const QVariantMap layoutConfiguration =
      graphvizInputForTemplate(m_model.templateId, m_model.configuration);
  const DpsimTopologyLayout topologyLayout;
  if (m_model.templateId.startsWith(QStringLiteral("cpp-"))) {
    if (layoutConfiguration.value(QStringLiteral("buses")).toList().isEmpty())
      return;
    try {
      const QVariantMap rendered = topologyLayout.renderLayout(
          m_model.templateId, layoutConfiguration, selectedLayout, canvasWidth,
          canvasHeight);
      QVariantMap positions =
          rendered.value(QStringLiteral("positions")).toMap();
      GuiLayoutOrientation::annotateRenderedOrientations(
          positions, layoutConfiguration,
          rendered.value(QStringLiteral("canvasWidth"), canvasWidth).toDouble(),
          rendered.value(QStringLiteral("canvasHeight"), canvasHeight)
              .toDouble());
      QVariantMap adjusted = rendered;
      adjusted.insert(QStringLiteral("positions"), positions);
      GuiLayoutResultApplier::applyCppTopology(m_model.configuration, adjusted);
      storeEditedCppTopology(
          m_model.configuration.value(QStringLiteral("genericTopology"))
              .toMap());
      m_topologyLayout.lastAutoTemplateId = m_model.templateId;
      m_topologyLayout.lastAutoConfiguration =
          GuiLayoutConfiguration::autoLayoutInputSignature(
              m_model.configuration);
      ++m_documentSession.revision;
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
  const QString busesKey = GuiLayoutOrientation::layoutBusListKey(
      layoutConfiguration, m_model.templateId);
  if (layoutConfiguration.value(busesKey).toList().isEmpty()) {
    m_topologyLayout.lastAutoTemplateId = m_model.templateId;
    m_topologyLayout.lastAutoConfiguration =
        GuiLayoutConfiguration::autoLayoutInputSignature(m_model.configuration);
    return;
  }

  try {
    const QVariantMap rendered =
        topologyLayout.renderLayout(m_model.templateId, layoutConfiguration,
                                    selectedLayout, canvasWidth, canvasHeight);
    QVariantMap renderedPositions =
        rendered.value(QStringLiteral("positions")).toMap();
    if (renderedPositions.isEmpty())
      throw std::runtime_error("Graphviz returned no layout coordinates.");
    const double resultWidth =
        rendered.value(QStringLiteral("canvasWidth"), canvasWidth).toDouble();
    const double resultHeight =
        rendered.value(QStringLiteral("canvasHeight"), canvasHeight).toDouble();
    GuiLayoutOrientation::annotateRenderedOrientations(
        renderedPositions, m_model.configuration, resultWidth, resultHeight);
    QVariantMap adjusted = rendered;
    adjusted.insert(QStringLiteral("positions"), renderedPositions);
    GuiLayoutResultApplier::applyDiagram(m_model.configuration,
                                         m_model.templateId, adjusted,
                                         resultWidth, resultHeight);
    if (m_topologyLayout.freshCimImportNeedsFirstLayout) {
      m_topologyLayout.freshCimImportNeedsFirstLayout = false;
      rememberAuthoredLayout();
    }
    m_topologyLayout.lastAutoTemplateId = m_model.templateId;
    m_topologyLayout.lastAutoConfiguration =
        GuiLayoutConfiguration::autoLayoutInputSignature(m_model.configuration);
    emit configurationChanged();
    if (!m_editHistory.initializing)
      appendLog(QStringLiteral("Arranged blocks using the %1 topology layout.")
                    .arg(selectedLayout));
  } catch (const std::exception &error) {
    reportError(QStringLiteral("Topology layout failed"),
                QString::fromUtf8(error.what()),
                QStringLiteral("Check that the selected network has valid bus "
                               "and component connections."));
  } catch (...) {
    reportError(
        QStringLiteral("Topology layout failed"),
        QStringLiteral("The layout engine failed with an unknown error."),
        QStringLiteral("Check that the selected network has valid bus "
                       "and component connections."));
  }
}

void GuiController::autoLayoutAsync(const QString &layoutName,
                                    double canvasWidth, double canvasHeight) {
  Q_UNUSED(layoutName);
  const QString selectedLayout = QStringLiteral("Grid-aware Graphviz");
  m_topologyLayout.layoutName = selectedLayout;
  if (m_topologyLayout.lastAutoTemplateId == m_model.templateId &&
      m_topologyLayout.lastAutoConfiguration ==
          GuiLayoutConfiguration::autoLayoutInputSignature(
              m_model.configuration))
    return;
  const QVariantMap layoutConfiguration =
      graphvizInputForTemplate(m_model.templateId, m_model.configuration);
  const QString busesKey = GuiLayoutOrientation::layoutBusListKey(
      layoutConfiguration, m_model.templateId);
  if (layoutConfiguration.value(busesKey).toList().isEmpty()) {
    m_topologyLayout.lastAutoTemplateId = m_model.templateId;
    m_topologyLayout.lastAutoConfiguration =
        GuiLayoutConfiguration::autoLayoutInputSignature(m_model.configuration);
    return;
  }
  if (m_topologyLayout.layouting && m_topologyLayout.workerActive) {
    const bool sameActiveRequest =
        m_topologyLayout.pendingLayoutName == selectedLayout &&
        m_topologyLayout.pendingTemplateId == m_model.templateId &&
        m_topologyLayout.pendingConfiguration == m_model.configuration;
    const bool sameDeferredRequest =
        m_topologyLayout.hasDeferredRequest &&
        m_topologyLayout.deferredTemplateId == m_model.templateId &&
        m_topologyLayout.deferredConfiguration == m_model.configuration;
    if (sameDeferredRequest) {
      m_topologyLayout.deferredCanvasWidth = canvasWidth;
      m_topologyLayout.deferredCanvasHeight = canvasHeight;
      return;
    }
    if (sameActiveRequest && !m_topologyLayout.hasDeferredRequest)
      return;

    // Keep only the newest changed input while Graphviz finishes the active
    // request. The active result becomes stale, and the newest layout starts
    // after that worker exits instead of queuing parallel layout jobs.
    m_topologyLayout.hasDeferredRequest = true;
    m_topologyLayout.deferredTemplateId = m_model.templateId;
    m_topologyLayout.deferredConfiguration = m_model.configuration;
    m_topologyLayout.deferredCanvasWidth = canvasWidth;
    m_topologyLayout.deferredCanvasHeight = canvasHeight;
    ++m_topologyLayout.requestId;
    return;
  }

  const QString templateId = m_model.templateId;
  const QVariantMap configuration = m_model.configuration;
  const QVariantMap inputConfiguration = layoutConfiguration;
  const quint64 requestId = ++m_topologyLayout.requestId;
  m_topologyLayout.pendingLayoutName = selectedLayout;
  m_topologyLayout.pendingTemplateId = templateId;
  m_topologyLayout.pendingConfiguration = configuration;
  m_topologyLayout.workerActive = true;
  if (!m_topologyLayout.layouting) {
    m_topologyLayout.layouting = true;
    m_topologyLayout.maxConcurrentWorkers->store(0);
    emit layoutingChanged();
  }

  const DpsimTopologyLayout layout;
  const auto activeLayoutWorkers = m_topologyLayout.activeWorkers;
  const auto maxConcurrentLayoutWorkers = m_topologyLayout.maxConcurrentWorkers;
  auto *watcher = new QFutureWatcher<QVariantMap>(this);
  connect(
      watcher, &QFutureWatcher<QVariantMap>::finished, this,
      [this, watcher, templateId, selectedLayout, configuration,
       inputConfiguration, requestId, canvasWidth, canvasHeight]() {
        m_topologyLayout.workerActive = false;
        if (requestId != m_topologyLayout.requestId) {
          watcher->deleteLater();
          if (m_topologyLayout.hasDeferredRequest) {
            const QString deferredTemplateId =
                m_topologyLayout.deferredTemplateId;
            const QVariantMap deferredConfiguration =
                m_topologyLayout.deferredConfiguration;
            const double deferredCanvasWidth =
                m_topologyLayout.deferredCanvasWidth;
            const double deferredCanvasHeight =
                m_topologyLayout.deferredCanvasHeight;
            m_topologyLayout.hasDeferredRequest = false;
            m_topologyLayout.deferredTemplateId.clear();
            m_topologyLayout.deferredConfiguration.clear();
            if (deferredTemplateId == m_model.templateId &&
                deferredConfiguration == m_model.configuration) {
              autoLayoutAsync(QString{}, deferredCanvasWidth,
                              deferredCanvasHeight);
              if (!m_topologyLayout.workerActive &&
                  m_topologyLayout.layouting) {
                m_topologyLayout.layouting = false;
                emit layoutingChanged();
              }
            } else {
              m_topologyLayout.layouting = false;
              emit layoutingChanged();
            }
          } else {
            m_topologyLayout.layouting = false;
            emit layoutingChanged();
          }
          return;
        }

        m_topologyLayout.layouting = false;
        emit layoutingChanged();
        if (templateId != m_model.templateId ||
            selectedLayout != m_topologyLayout.layoutName ||
            configuration != m_model.configuration) {
          appendLog(QStringLiteral(
              "Skipped a stale auto layout because the case changed."));
          watcher->deleteLater();
          return;
        }

        try {
          const QVariantMap rendered = watcher->result();
          const QString renderError =
              rendered.value(QStringLiteral("layoutError")).toString();
          if (!renderError.isEmpty()) {
            reportError(
                QStringLiteral("Topology layout failed"), renderError,
                QStringLiteral("Check that the selected example exposes a "
                               "valid connected topology."));
            watcher->deleteLater();
            return;
          }
          QVariantMap renderedPositions =
              rendered.value(QStringLiteral("positions")).toMap();
          GuiLayoutOrientation::annotateRenderedOrientations(
              renderedPositions, inputConfiguration,
              rendered.value(QStringLiteral("canvasWidth"), canvasWidth)
                  .toDouble(),
              rendered.value(QStringLiteral("canvasHeight"), canvasHeight)
                  .toDouble());
          if (!renderedPositions.isEmpty()) {
            if (templateId.startsWith(QStringLiteral("cpp-"))) {
              QVariantMap adjusted = rendered;
              adjusted.insert(QStringLiteral("positions"), renderedPositions);
              GuiLayoutResultApplier::applyCppTopology(m_model.configuration,
                                                       adjusted);
              storeEditedCppTopology(
                  m_model.configuration.value(QStringLiteral("genericTopology"))
                      .toMap());
              m_topologyLayout.lastAutoTemplateId = templateId;
              m_topologyLayout.lastAutoConfiguration =
                  GuiLayoutConfiguration::autoLayoutInputSignature(
                      m_model.configuration);
              emit configurationChanged();
              appendLog(
                  QStringLiteral(
                      "Arranged imported C++ topology using the %1 layout.")
                      .arg(selectedLayout));
              watcher->deleteLater();
              return;
            }
            QVariantMap adjusted = rendered;
            adjusted.insert(QStringLiteral("positions"), renderedPositions);
            GuiLayoutResultApplier::applyDiagram(m_model.configuration,
                                                 templateId, adjusted,
                                                 canvasWidth, canvasHeight);
            if (m_topologyLayout.freshCimImportNeedsFirstLayout) {
              m_topologyLayout.freshCimImportNeedsFirstLayout = false;
              rememberAuthoredLayout();
            }
            m_topologyLayout.lastAutoTemplateId = templateId;
            m_topologyLayout.lastAutoConfiguration =
                GuiLayoutConfiguration::autoLayoutInputSignature(
                    m_model.configuration);
            emit configurationChanged();
            if (!m_editHistory.initializing)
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
        } catch (...) {
          reportError(
              QStringLiteral("Topology layout failed"),
              QStringLiteral("The background layout worker failed with an "
                             "unknown error."),
              QStringLiteral("Check that the selected example exposes a valid "
                             "connected topology."));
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
        } catch (const std::exception &error) {
          activeLayoutWorkers->fetch_sub(1);
          QVariantMap failure;
          failure.insert(QStringLiteral("layoutError"),
                         QString::fromUtf8(error.what()));
          return failure;
        } catch (...) {
          activeLayoutWorkers->fetch_sub(1);
          QVariantMap failure;
          failure.insert(QStringLiteral("layoutError"),
                         QStringLiteral("Unknown layout worker error."));
          return failure;
        }
      }));
}

void GuiController::rememberAuthoredLayout() {
  QVariantMap snapshot;
  QStringList presentFields;
  for (const QString &field : kAuthoredLayoutFields) {
    if (m_model.configuration.contains(field)) {
      snapshot.insert(field, m_model.configuration.value(field));
      presentFields.push_back(field);
    }
  }
  for (const QString &listKey : kAuthoredPositionLists) {
    if (!m_model.configuration.contains(listKey))
      continue;
    QVariantMap positions;
    const QVariantList items = m_model.configuration.value(listKey).toList();
    for (const QVariant &value : items) {
      const QVariantMap item = value.toMap();
      const QString id = item.value(QStringLiteral("id")).toString();
      if (!id.isEmpty())
        positions.insert(id, positionFields(item));
    }
    snapshot.insert(listKey, positions);
    presentFields.push_back(listKey);
  }
  snapshot.insert(QStringLiteral("_presentFields"), presentFields);
  m_topologyLayout.authoredLayoutTemplateId = m_model.templateId;
  m_topologyLayout.authoredLayout = snapshot;
}

void GuiController::restoreAuthoredLayout() {
  if (m_topologyLayout.authoredLayoutTemplateId != m_model.templateId) {
    appendLog(
        QStringLiteral("No saved layout is available for this case yet."));
    return;
  }
  const QVariantMap snapshot = m_topologyLayout.authoredLayout;
  const QStringList presentFields =
      snapshot.value(QStringLiteral("_presentFields")).toStringList();
  for (const QString &field : kAuthoredLayoutFields) {
    if (presentFields.contains(field))
      m_model.configuration.insert(field, snapshot.value(field));
    else
      m_model.configuration.remove(field);
  }
  for (const QString &listKey : kAuthoredPositionLists) {
    if (!presentFields.contains(listKey))
      continue;
    const QVariantMap positions = snapshot.value(listKey).toMap();
    QVariantList items = m_model.configuration.value(listKey).toList();
    for (QVariant &value : items) {
      QVariantMap item = value.toMap();
      const QString id = item.value(QStringLiteral("id")).toString();
      if (!positions.contains(id))
        continue;
      const QVariantMap savedPosition = positions.value(id).toMap();
      for (const QString &field :
           {QStringLiteral("x"), QStringLiteral("y"),
            QStringLiteral("rotationDeg"), QStringLiteral("flipHorizontal"),
            QStringLiteral("busbarLength")}) {
        if (savedPosition.contains(field))
          item.insert(field, savedPosition.value(field));
        else
          item.remove(field);
      }
      value = item;
    }
    m_model.configuration.insert(listKey, items);
  }
  emit configurationChanged();
  appendLog(QStringLiteral("Restored the saved layout for this case."));
}
