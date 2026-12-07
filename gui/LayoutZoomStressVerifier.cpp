#include "LayoutZoomStressVerifier.h"

#include "GuiPlatformMetrics.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QGuiApplication>
#include <QQuickItem>
#include <QTemporaryDir>
#include <QTextStream>
#include <QTimer>
#include <QUrl>
#include <QtTest/QSignalSpy>
#include <QtTest/QTest>

#include <algorithm>
#include <chrono>
#include <cmath>

namespace {
bool hasUsableProcessMetrics(
    const GuiPlatformMetrics::ProcessSnapshot &snapshot) {
  return snapshot.residentMemoryKiB > 0 && snapshot.peakResidentMemoryKiB > 0 &&
         snapshot.userCpuMs >= 0 && snapshot.systemCpuMs >= 0;
}

QString resourceSummary(const GuiPlatformMetrics::ProcessSnapshot &before,
                        const GuiPlatformMetrics::ProcessSnapshot &after) {
  if (before.residentMemoryKiB < 0 || after.residentMemoryKiB < 0 ||
      before.userCpuMs < 0 || after.userCpuMs < 0 || before.systemCpuMs < 0 ||
      after.systemCpuMs < 0)
    return QStringLiteral("CPU/RSS unavailable on this platform");
  return QStringLiteral("RSS %1 -> %2 KiB (%3 KiB delta), peak RSS %4 KiB, CPU "
                        "user/system "
                        "+%5/%6 ms")
      .arg(before.residentMemoryKiB)
      .arg(after.residentMemoryKiB)
      .arg(after.residentMemoryKiB - before.residentMemoryKiB)
      .arg(after.peakResidentMemoryKiB)
      .arg(after.userCpuMs - before.userCpuMs)
      .arg(after.systemCpuMs - before.systemCpuMs);
}

QQuickItem *findStressVisualItem(QQuickItem *parent, const QString &name) {
  if (!parent)
    return nullptr;
  if (parent->objectName() == name)
    return parent;
  for (QQuickItem *child : parent->childItems())
    if (QQuickItem *match = findStressVisualItem(child, name))
      return match;
  return nullptr;
}
} // namespace

int verifyLayoutZoomStress(GuiController &controller, QQuickWindow *window) {
  if (!window) {
    QTextStream(stderr) << "Layout/zoom stress test has no GUI window.\n";
    return EXIT_FAILURE;
  }
  QObject *viewportState =
      window->property("canvasViewportState").value<QObject *>();
  if (!viewportState) {
    QTextStream(stderr)
        << "Layout/zoom stress test has no canvas viewport state.\n";
    return EXIT_FAILURE;
  }
  if (!hasUsableProcessMetrics(GuiPlatformMetrics::currentProcess())) {
    QTextStream(stderr) << "Layout/zoom stress test could not collect process "
                           "CPU/RSS metrics.\n";
    return EXIT_FAILURE;
  }
  auto *networkCanvas = findStressVisualItem(window->contentItem(),
                                             QStringLiteral("networkCanvas"));
  auto *canvasGrid =
      findStressVisualItem(window->contentItem(), QStringLiteral("canvasGrid"));
  auto *canvasViewport = findStressVisualItem(window->contentItem(),
                                              QStringLiteral("canvasViewport"));
  auto *canvasScene = findStressVisualItem(window->contentItem(),
                                           QStringLiteral("canvasScene"));
  if (!networkCanvas || !canvasGrid || !canvasViewport || !canvasScene) {
    QTextStream(stderr) << "Layout/zoom stress test has no canvas item.\n";
    return EXIT_FAILURE;
  }
  auto *autoLayoutButton = findStressVisualItem(
      window->contentItem(), QStringLiteral("canvasAutoLayoutButton"));
  auto *zoomInButton = findStressVisualItem(
      window->contentItem(), QStringLiteral("canvasZoomInButton"));
  auto *zoomOutButton = findStressVisualItem(
      window->contentItem(), QStringLiteral("canvasZoomOutButton"));
  QSignalSpy autoLayoutButtonClicks(autoLayoutButton, SIGNAL(clicked()));
  QSignalSpy zoomInButtonClicks(zoomInButton, SIGNAL(clicked()));
  QSignalSpy zoomOutButtonClicks(zoomOutButton, SIGNAL(clicked()));
  networkCanvas->setProperty("profileStressPaint", true);
  canvasGrid->setProperty("profileStressPaint", true);
  window->setVisibility(QWindow::Windowed);
  window->resize(1440, 900);
  window->show();
  window->requestActivate();
  const bool windowActive = QTest::qWaitForWindowActive(window, 1000);
  QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
  const QList<QPair<QString, qsizetype>> fixtures{
      {QStringLiteral("ieee9-pf"), 9},
      {QStringLiteral("ieee39"), 39},
      {QStringLiteral("ieee118"), 118}};
  QStringList reports;
  bool passed = true;
  for (const auto &fixture : fixtures) {
    const GuiPlatformMetrics::ProcessSnapshot resourceBefore =
        GuiPlatformMetrics::currentProcess();
    if (!hasUsableProcessMetrics(resourceBefore)) {
      QTextStream(stderr)
          << "Layout/zoom stress test lost process CPU/RSS metrics before "
             "fixture "
          << fixture.first << ".\n";
      return EXIT_FAILURE;
    }
    qint64 layoutTransitions = 0;
    const QMetaObject::Connection transitionConnection = QObject::connect(
        &controller, &GuiController::layoutingChanged, &controller,
        [&layoutTransitions]() { ++layoutTransitions; });
    QElapsedTimer heartbeatClock;
    heartbeatClock.start();
    qint64 previousHeartbeatMs = 0;
    qint64 maximumHeartbeatGapMs = 0;
    QTimer heartbeat;
    heartbeat.setInterval(10);
    QObject::connect(
        &heartbeat, &QTimer::timeout, &controller,
        [&heartbeatClock, &previousHeartbeatMs, &maximumHeartbeatGapMs]() {
          const qint64 now = heartbeatClock.elapsed();
          maximumHeartbeatGapMs =
              std::max(maximumHeartbeatGapMs, now - previousHeartbeatMs);
          previousHeartbeatMs = now;
        });
    heartbeat.start();
    QElapsedTimer layoutTimer;
    layoutTimer.start();
    controller.setTemplateId(fixture.first);
    QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
    QElapsedTimer requestBatchTimer;
    requestBatchTimer.start();
    bool interactionsInvoked = true;
    qint64 maximumInteractionMs = 0;
    qint64 maximumLayoutRequestMs = 0;
    qint64 maximumZoomInvocationMs = 0;
    qint64 maximumPanInvocationMs = 0;
    qint64 maximumUiButtonClickMs = 0;
    qint64 uiBurstTransitionStart = 0;
    int uiAutoLayoutClicks = 0;
    int uiAutoLayoutAttempts = 0;
    bool uiLayoutBurstStayedSerial = true;
    QString uiButtonFailure;
    bool uiButtonInteractionsWorked =
        autoLayoutButton && zoomInButton && zoomOutButton &&
        autoLayoutButton->isVisible() && zoomInButton->isVisible() &&
        zoomOutButton->isVisible() && autoLayoutButtonClicks.isValid() &&
        zoomInButtonClicks.isValid() && zoomOutButtonClicks.isValid() &&
        (QGuiApplication::platformName() == QStringLiteral("offscreen") ||
         windowActive);
    if (!uiButtonInteractionsWorked)
      uiButtonFailure = QStringLiteral("canvas buttons were not visible");
    qint64 maximumEventPumpMs = 0;
    qint64 maximumCanvasPaintMs = 0;
    qint64 maximumGridPaintMs = 0;
    qint64 maximumGridDotCount = 0;
    QVariantMap maximumCanvasPhaseMs{
        {QStringLiteral("prepareMs"), 0},
        {QStringLiteral("connectionsMs"), 0},
        {QStringLiteral("componentsMs"), 0},
        {QStringLiteral("busesMs"), 0},
        {QStringLiteral("connectionCount"), 0},
        {QStringLiteral("routedConnectionCount"), 0},
        {QStringLiteral("routePointCount"), 0}};
    for (int request = 0; request < 20; ++request) {
      QElapsedTimer interactionTimer;
      interactionTimer.start();
      QElapsedTimer layoutRequestTimer;
      layoutRequestTimer.start();
      controller.autoLayoutAsync(QString(), 1600.0, 900.0);
      maximumLayoutRequestMs =
          std::max(maximumLayoutRequestMs, layoutRequestTimer.elapsed());
      const double zoom = request % 2 == 0 ? 1.2 : 1.0 / 1.2;
      const double centerX = 0.25 + (request % 5) * 0.125;
      const double centerY = 0.25 + ((request * 3) % 5) * 0.125;
      QElapsedTimer zoomTimer;
      zoomTimer.start();
      const bool zoomInvoked = QMetaObject::invokeMethod(
          viewportState, "zoomCanvas", Q_ARG(QVariant, QVariant(zoom)));
      maximumZoomInvocationMs =
          std::max(maximumZoomInvocationMs, zoomTimer.elapsed());
      QElapsedTimer panTimer;
      panTimer.start();
      const bool panInvoked =
          QMetaObject::invokeMethod(viewportState, "centerCanvasPoint",
                                    Q_ARG(QVariant, QVariant(centerX)),
                                    Q_ARG(QVariant, QVariant(centerY)));
      maximumPanInvocationMs =
          std::max(maximumPanInvocationMs, panTimer.elapsed());
      interactionsInvoked = interactionsInvoked && zoomInvoked && panInvoked;
      QElapsedTimer eventPumpTimer;
      eventPumpTimer.start();
      QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
      maximumEventPumpMs =
          std::max(maximumEventPumpMs, eventPumpTimer.elapsed());
      maximumCanvasPaintMs = std::max(
          maximumCanvasPaintMs,
          qRound64(
              networkCanvas->property("stressPaintDurationMs").toDouble()));
      maximumGridPaintMs = std::max(
          maximumGridPaintMs,
          qRound64(canvasGrid->property("stressPaintDurationMs").toDouble()));
      maximumGridDotCount =
          std::max(maximumGridDotCount,
                   canvasGrid->property("stressDotCount").toLongLong());
      const QVariantMap canvasPhases =
          networkCanvas->property("stressPaintMetrics").toMap();
      for (auto phase = maximumCanvasPhaseMs.begin();
           phase != maximumCanvasPhaseMs.end(); ++phase)
        phase.value() =
            std::max(phase.value().toLongLong(),
                     canvasPhases.value(phase.key(), 0).toLongLong());
      maximumInteractionMs =
          std::max(maximumInteractionMs, interactionTimer.elapsed());
    }
    const qint64 requestBatchMs = requestBatchTimer.elapsed();
    const auto layoutDeadline =
        std::chrono::steady_clock::now() + std::chrono::seconds(90);
    while (controller.layouting() &&
           std::chrono::steady_clock::now() < layoutDeadline) {
      QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
      QTest::qWait(1);
    }
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    QTest::qWait(40);
    const bool fitInvoked =
        QMetaObject::invokeMethod(viewportState, "fitCanvasView");
    QTest::qWait(140);
    QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    const double fittedSceneScale = canvasScene->scale();
    const bool completeSceneFits =
        fitInvoked && fittedSceneScale > 0.0 &&
        canvasScene->width() * fittedSceneScale <=
            canvasViewport->width() + 2.0 &&
        canvasScene->height() * fittedSceneScale <=
            canvasViewport->height() + 2.0 &&
        std::abs(fittedSceneScale -
                 networkCanvas->property("scaleFactor").toDouble()) < 1e-6;
    uiButtonInteractionsWorked =
        uiButtonInteractionsWorked && completeSceneFits;
    if (!completeSceneFits && uiButtonFailure.isEmpty())
      uiButtonFailure =
          QStringLiteral("auto-fit did not show the complete canvas scene "
                         "(scene %1x%2 at %3; viewport %4x%5; renderer %6)")
              .arg(canvasScene->width(), 0, 'f', 1)
              .arg(canvasScene->height(), 0, 'f', 1)
              .arg(fittedSceneScale, 0, 'f', 3)
              .arg(canvasViewport->width(), 0, 'f', 1)
              .arg(canvasViewport->height(), 0, 'f', 1)
              .arg(networkCanvas->property("scaleFactor").toDouble(), 0, 'f',
                   3);
    for (int cycle = 0; cycle < 2 && uiButtonInteractionsWorked; ++cycle) {
      if (controller.layouting() || !autoLayoutButton->isEnabled()) {
        uiButtonInteractionsWorked = false;
        uiButtonFailure = QStringLiteral("auto-layout button was disabled");
        break;
      }
      const double simulationTimeSeconds =
          controller.configuration()
              .value(QStringLiteral("simulationTimeSeconds"))
              .toDouble();
      controller.setConfigurationValue(QStringLiteral("simulationTimeSeconds"),
                                       simulationTimeSeconds + 1e-6);
      const bool layoutInputChanged =
          std::abs(controller.configuration()
                       .value(QStringLiteral("simulationTimeSeconds"))
                       .toDouble() -
                   simulationTimeSeconds) > 0.0;
      QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
      if (!layoutInputChanged) {
        uiButtonInteractionsWorked = false;
        uiButtonFailure = QStringLiteral(
            "could not change layout input before button stress");
        break;
      }
      if (cycle == 0)
        uiBurstTransitionStart = layoutTransitions;
      QElapsedTimer layoutButtonTimer;
      layoutButtonTimer.start();
      const qsizetype layoutClicksBefore = autoLayoutButtonClicks.size();
      const QPointF layoutButtonPosition = autoLayoutButton->mapToScene(QPointF(
          autoLayoutButton->width() / 2.0, autoLayoutButton->height() / 2.0));
      QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                        layoutButtonPosition.toPoint(), 20);
      const bool autoLayoutClicked =
          autoLayoutButtonClicks.size() == layoutClicksBefore + 1;
      maximumUiButtonClickMs =
          std::max(maximumUiButtonClickMs, layoutButtonTimer.elapsed());
      ++uiAutoLayoutAttempts;
      ++uiAutoLayoutClicks;
      QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
      uiButtonInteractionsWorked = autoLayoutClicked;
      if (!uiButtonInteractionsWorked)
        uiButtonFailure = QStringLiteral(
            "auto-layout button activation could not be invoked");
      if (cycle == 0 && uiButtonInteractionsWorked) {
        for (int attempt = 1; attempt < 20; ++attempt) {
          QElapsedTimer repeatedLayoutClickTimer;
          repeatedLayoutClickTimer.start();
          const qsizetype clicksBefore = autoLayoutButtonClicks.size();
          const QPointF repeatedLayoutButtonPosition =
              autoLayoutButton->mapToScene(
                  QPointF(autoLayoutButton->width() / 2.0,
                          autoLayoutButton->height() / 2.0));
          QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                            repeatedLayoutButtonPosition.toPoint(), 1);
          maximumUiButtonClickMs = std::max(maximumUiButtonClickMs,
                                            repeatedLayoutClickTimer.elapsed());
          ++uiAutoLayoutAttempts;
          const bool repeatedLayoutClickAccepted =
              autoLayoutButtonClicks.size() == clicksBefore + 1;
          if (repeatedLayoutClickAccepted)
            ++uiAutoLayoutClicks;

          const double scaleBeforeRepeatedZoom =
              networkCanvas->property("scaleFactor").toDouble();
          const qsizetype zoomOutClicksBeforeRepeated =
              zoomOutButtonClicks.size();
          QElapsedTimer repeatedZoomOutTimer;
          repeatedZoomOutTimer.start();
          const QPointF repeatedZoomOutPosition =
              zoomOutButton->mapToScene(QPointF(zoomOutButton->width() / 2.0,
                                                zoomOutButton->height() / 2.0));
          QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                            repeatedZoomOutPosition.toPoint(), 1);
          QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
          maximumUiButtonClickMs =
              std::max(maximumUiButtonClickMs, repeatedZoomOutTimer.elapsed());
          const double scaleAfterRepeatedZoomOut =
              networkCanvas->property("scaleFactor").toDouble();
          const qsizetype zoomInClicksBeforeRepeated =
              zoomInButtonClicks.size();
          QElapsedTimer repeatedZoomInTimer;
          repeatedZoomInTimer.start();
          const QPointF repeatedZoomInPosition =
              zoomInButton->mapToScene(QPointF(zoomInButton->width() / 2.0,
                                               zoomInButton->height() / 2.0));
          QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                            repeatedZoomInPosition.toPoint(), 1);
          QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
          maximumUiButtonClickMs =
              std::max(maximumUiButtonClickMs, repeatedZoomInTimer.elapsed());
          const double scaleAfterRepeatedZoomIn =
              networkCanvas->property("scaleFactor").toDouble();
          uiButtonInteractionsWorked =
              uiButtonInteractionsWorked &&
              zoomOutButtonClicks.size() == zoomOutClicksBeforeRepeated + 1 &&
              zoomInButtonClicks.size() == zoomInClicksBeforeRepeated + 1 &&
              scaleAfterRepeatedZoomOut <= scaleBeforeRepeatedZoom + 1e-6 &&
              scaleAfterRepeatedZoomIn >= scaleAfterRepeatedZoomOut - 1e-6;
          if (!uiButtonInteractionsWorked) {
            uiButtonFailure =
                QStringLiteral("interleaved auto-layout and zoom input failed");
            break;
          }
        }
      }

      const double scaleBeforeZoomButtons =
          networkCanvas->property("scaleFactor").toDouble();
      const double sceneScaleBeforeZoomButtons = canvasScene->scale();
      const auto viewportTouchesBounds = [canvasViewport]() {
        const double maxX =
            std::max(0.0, canvasViewport->property("contentWidth").toDouble() -
                              canvasViewport->width());
        const double maxY =
            std::max(0.0, canvasViewport->property("contentHeight").toDouble() -
                              canvasViewport->height());
        return canvasViewport->property("contentX").toDouble() < 2.0 ||
               canvasViewport->property("contentX").toDouble() > maxX - 2.0 ||
               canvasViewport->property("contentY").toDouble() < 2.0 ||
               canvasViewport->property("contentY").toDouble() > maxY - 2.0;
      };
      const bool viewportAtBoundaryBeforeZoom = viewportTouchesBounds();
      const QPointF viewportCenter(canvasViewport->width() / 2.0,
                                   canvasViewport->height() / 2.0);
      const QPointF scenePointBeforeZoom =
          canvasViewport->mapToItem(canvasScene, viewportCenter);
      QElapsedTimer zoomOutTimer;
      zoomOutTimer.start();
      const qsizetype zoomOutClicksBefore = zoomOutButtonClicks.size();
      const QPointF zoomOutPosition = zoomOutButton->mapToScene(
          QPointF(zoomOutButton->width() / 2.0, zoomOutButton->height() / 2.0));
      QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                        zoomOutPosition.toPoint(), 20);
      QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
      const bool zoomOutClicked =
          zoomOutButtonClicks.size() == zoomOutClicksBefore + 1;
      const double scaleAfterZoomOut =
          networkCanvas->property("scaleFactor").toDouble();
      const double sceneScaleAfterZoomOut = canvasScene->scale();
      maximumUiButtonClickMs =
          std::max(maximumUiButtonClickMs, zoomOutTimer.elapsed());
      QElapsedTimer zoomInTimer;
      zoomInTimer.start();
      const qsizetype zoomInClicksBefore = zoomInButtonClicks.size();
      const QPointF zoomInPosition = zoomInButton->mapToScene(
          QPointF(zoomInButton->width() / 2.0, zoomInButton->height() / 2.0));
      QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                        zoomInPosition.toPoint(), 20);
      QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
      const bool zoomInClicked =
          zoomInButtonClicks.size() == zoomInClicksBefore + 1;
      const double scaleAfterZoomIn =
          networkCanvas->property("scaleFactor").toDouble();
      const double sceneScaleAfterZoomIn = canvasScene->scale();
      maximumUiButtonClickMs =
          std::max(maximumUiButtonClickMs, zoomInTimer.elapsed());
      uiButtonInteractionsWorked =
          uiButtonInteractionsWorked && zoomOutClicked && zoomInClicked;
      QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
      uiButtonInteractionsWorked =
          uiButtonInteractionsWorked &&
          scaleAfterZoomOut <= scaleBeforeZoomButtons + 1e-6 &&
          scaleAfterZoomIn >= scaleAfterZoomOut - 1e-6 &&
          sceneScaleAfterZoomOut < sceneScaleBeforeZoomButtons - 1e-6 &&
          sceneScaleAfterZoomIn > sceneScaleAfterZoomOut + 1e-6 &&
          std::abs(sceneScaleAfterZoomIn - scaleAfterZoomIn) < 1e-6 &&
          (scaleAfterZoomOut < scaleBeforeZoomButtons - 1e-6 ||
           scaleAfterZoomIn > scaleAfterZoomOut + 1e-6);
      const QPointF scenePointAfterZoom =
          canvasViewport->mapToItem(canvasScene, viewportCenter);
      const double zoomAnchorDriftPixels =
          std::hypot(scenePointAfterZoom.x() - scenePointBeforeZoom.x(),
                     scenePointAfterZoom.y() - scenePointBeforeZoom.y()) *
          canvasScene->scale();
      const bool viewportAtBoundaryAfterZoom = viewportTouchesBounds();
      const bool zoomAnchorPreserved =
          !window->property("fitCanvasViewActive").toBool() &&
          (zoomAnchorDriftPixels <= 2.0 || viewportAtBoundaryBeforeZoom ||
           viewportAtBoundaryAfterZoom);
      uiButtonInteractionsWorked =
          uiButtonInteractionsWorked && zoomAnchorPreserved;
      if (!uiButtonInteractionsWorked && uiButtonFailure.isEmpty())
        uiButtonFailure =
            QStringLiteral("zoom anchoring failed (drift %1 px, auto-fit "
                           "active %2, clicked %3/%4)")
                .arg(zoomAnchorDriftPixels, 0, 'f', 2)
                .arg(window->property("fitCanvasViewActive").toBool())
                .arg(zoomOutClicked)
                .arg(zoomInClicked);
      QElapsedTimer uiLayoutWait;
      uiLayoutWait.start();
      while (controller.layouting() && uiLayoutWait.elapsed() < 90000) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        QTest::qWait(1);
      }
      uiButtonInteractionsWorked = uiButtonInteractionsWorked &&
                                   !controller.layouting() &&
                                   controller.errorTitle().isEmpty();
      if (cycle == 0) {
        uiLayoutBurstStayedSerial =
            layoutTransitions - uiBurstTransitionStart == 2 &&
            controller.maxConcurrentLayoutWorkersForTesting() == 1;
        uiButtonInteractionsWorked =
            uiButtonInteractionsWorked && uiLayoutBurstStayedSerial;
        if (!uiLayoutBurstStayedSerial && uiButtonFailure.isEmpty())
          uiButtonFailure = QStringLiteral(
              "button burst did not stay within one layout worker");
      }
      if (uiButtonInteractionsWorked && cycle == 0)
        QCoreApplication::processEvents(QEventLoop::AllEvents, 40);
      else if (!uiButtonInteractionsWorked && uiButtonFailure.isEmpty())
        uiButtonFailure =
            QStringLiteral("layout did not settle after button interaction");
    }
    heartbeat.stop();
    QObject::disconnect(transitionConnection);
    const QVariantMap configuration = controller.configuration();
    QVariantList buses =
        fixture.first == QStringLiteral("ieee9-pf")
            ? configuration.value(QStringLiteral("layoutBuses")).toList()
            : configuration.value(QStringLiteral("buses")).toList();
    if (buses.isEmpty())
      buses = configuration.value(QStringLiteral("layoutBuses")).toList();
    const bool validLayout =
        buses.size() == fixture.second &&
        !configuration.value(QStringLiteral("diagramPositions"))
             .toMap()
             .isEmpty() &&
        controller.errorTitle().isEmpty();
    const bool responsive =
        maximumHeartbeatGapMs < 1000 && maximumInteractionMs < 1000 &&
        maximumUiButtonClickMs < 1000 && layoutTransitions <= 6;
    const bool fixturePassed = interactionsInvoked && validLayout &&
                               uiButtonInteractionsWorked && responsive &&
                               !controller.layouting();
    passed = passed && fixturePassed;
    const QString fixtureReport =
        QStringLiteral("%1: %2 buses, layout %3 ms, request/zoom/pan batch "
                       "%4 ms, max layout request %5 ms, max zoom call %6 "
                       "ms, max pan call %7 ms, max event pump %8 ms, max "
                       "canvas JS paint %9 ms, max combined iteration "
                       "%10 ms, max GUI heartbeat gap %11 ms, layout state "
                       "transitions %12, UI layout clicks/attempts %13/%14, "
                       "max UI button click %15 ms, UI status %16 (%17)")
            .arg(fixture.first)
            .arg(buses.size())
            .arg(layoutTimer.elapsed())
            .arg(requestBatchMs)
            .arg(maximumLayoutRequestMs)
            .arg(maximumZoomInvocationMs)
            .arg(maximumPanInvocationMs)
            .arg(maximumEventPumpMs)
            .arg(maximumCanvasPaintMs)
            .arg(maximumInteractionMs)
            .arg(maximumHeartbeatGapMs)
            .arg(layoutTransitions)
            .arg(uiAutoLayoutClicks)
            .arg(uiAutoLayoutAttempts)
            .arg(maximumUiButtonClickMs)
            .arg(uiButtonInteractionsWorked ? QStringLiteral("passed")
                                            : uiButtonFailure)
            .arg(fixturePassed ? QStringLiteral("passed")
                               : QStringLiteral("failed"));
    const QString paintPhaseReport =
        QStringLiteral(", max canvas phases prepare/connections/components/"
                       "buses %1/%2/%3/%4 ms, connections/routed/route-points "
                       "%5/%6/%7")
            .arg(maximumCanvasPhaseMs.value(QStringLiteral("prepareMs"))
                     .toLongLong())
            .arg(maximumCanvasPhaseMs.value(QStringLiteral("connectionsMs"))
                     .toLongLong())
            .arg(maximumCanvasPhaseMs.value(QStringLiteral("componentsMs"))
                     .toLongLong())
            .arg(maximumCanvasPhaseMs.value(QStringLiteral("busesMs"))
                     .toLongLong())
            .arg(maximumCanvasPhaseMs.value(QStringLiteral("connectionCount"))
                     .toLongLong())
            .arg(maximumCanvasPhaseMs
                     .value(QStringLiteral("routedConnectionCount"))
                     .toLongLong())
            .arg(maximumCanvasPhaseMs.value(QStringLiteral("routePointCount"))
                     .toLongLong());
    const QString gridPaintReport =
        QStringLiteral(", max grid paint %1 ms (%2 dots)")
            .arg(maximumGridPaintMs)
            .arg(maximumGridDotCount);
    const GuiPlatformMetrics::ProcessSnapshot resourceAfter =
        GuiPlatformMetrics::currentProcess();
    if (!hasUsableProcessMetrics(resourceAfter)) {
      QTextStream(stderr)
          << "Layout/zoom stress test lost process CPU/RSS metrics after "
             "fixture "
          << fixture.first << ".\n";
      return EXIT_FAILURE;
    }
    reports.push_back(fixtureReport + paintPhaseReport + gridPaintReport +
                      QStringLiteral(", %1").arg(
                          resourceSummary(resourceBefore, resourceAfter)));
    if (!fixturePassed)
      break;
  }
  bool layoutCoalescingPassed = false;
  if (passed) {
    GuiController coalescingController;
    coalescingController.setTemplateId(QStringLiteral("ieee118"));
    coalescingController.autoLayoutAsync(QString{}, 1600.0, 900.0);
    for (int request = 1; request <= 16; ++request) {
      coalescingController.setConfigurationValue(
          QStringLiteral("simulationTimeSeconds"), request * 0.001);
      coalescingController.autoLayoutAsync(QString{}, 1600.0, 900.0);
    }
    QElapsedTimer coalescingTimer;
    coalescingTimer.start();
    while (coalescingController.layouting() &&
           coalescingTimer.elapsed() < 90000) {
      QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
      QTest::qWait(1);
    }
    const QVariantMap coalescedConfiguration =
        coalescingController.configuration();
    const QVariantMap coalescedPositions =
        coalescedConfiguration.value(QStringLiteral("diagramPositions"))
            .toMap();
    layoutCoalescingPassed =
        !coalescingController.layouting() &&
        coalescingController.maxConcurrentLayoutWorkersForTesting() == 1 &&
        coalescedConfiguration.value(QStringLiteral("buses")).toList().size() ==
            118 &&
        !coalescedPositions.isEmpty() &&
        coalescingController.errorTitle().isEmpty();
    reports.push_back(
        QStringLiteral("changed-input auto-layout burst: 16 updates, %1 ms, "
                       "peak concurrent layout workers %2 (%3)")
            .arg(coalescingTimer.elapsed())
            .arg(coalescingController.maxConcurrentLayoutWorkersForTesting())
            .arg(layoutCoalescingPassed ? QStringLiteral("passed")
                                        : QStringLiteral("failed")));
    passed = passed && layoutCoalescingPassed;
  }
  bool workflowPassed = false;
  if (passed) {
    QTemporaryDir workflowDirectory;
    GuiController workflowController;
    workflowController.setTemplateId(QStringLiteral("ieee39"));
    const QVariantList loads = workflowController.configuration()
                                   .value(QStringLiteral("loads"))
                                   .toList();
    const QString loadId =
        loads.isEmpty()
            ? QString{}
            : loads.first().toMap().value(QStringLiteral("id")).toString();
    const double originalLoadPower =
        loads.isEmpty() ? 0.0
                        : loads.first()
                              .toMap()
                              .value(QStringLiteral("activePowerKw"))
                              .toDouble();
    bool modeSequence = true;
    for (const QString &mode :
         {QStringLiteral("PF"), QStringLiteral("DP"), QStringLiteral("EMT")}) {
      workflowController.setMode(mode);
      modeSequence = modeSequence && workflowController.mode() == mode;
    }
    workflowController.setConfigurationValue(QStringLiteral("timeStepSeconds"),
                                             5e-5);
    workflowController.setConfigurationValue(
        QStringLiteral("simulationTimeSeconds"), 0.01);
    const auto runAndWait = [&workflowController]() {
      QEventLoop loop;
      QTimer timeout;
      timeout.setSingleShot(true);
      QObject::connect(&workflowController, &GuiController::runningChanged,
                       &loop, [&workflowController, &loop]() {
                         if (!workflowController.running())
                           loop.quit();
                       });
      QObject::connect(&timeout, &QTimer::timeout, &loop, &QEventLoop::quit);
      workflowController.runSimulation();
      if (!workflowController.running()) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
        if (!workflowController.errorTitle().isEmpty())
          return QVariantMap{};
        return workflowController.results();
      }
      timeout.start(120000);
      loop.exec();
      if (workflowController.running() ||
          !workflowController.errorTitle().isEmpty())
        return QVariantMap{};
      QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
      return workflowController.results();
    };
    const QVariantMap firstRun = runAndWait();
    const QString firstRunStatus = workflowController.status();
    const QString firstRunError = workflowController.errorTitle();
    const bool firstRunHasPlot =
        !firstRun.value(QStringLiteral("plotSeries")).toList().isEmpty();
    const bool hasEditableLoad = !loadId.isEmpty() && originalLoadPower > 0.0;
    if (hasEditableLoad && !firstRun.isEmpty())
      workflowController.setComponentValue(QStringLiteral("load"), loadId,
                                           QStringLiteral("activePowerKw"),
                                           originalLoadPower * 1.05);
    double editedLoadPower = 0.0;
    for (const QVariant &entry : workflowController.configuration()
                                     .value(QStringLiteral("loads"))
                                     .toList())
      if (entry.toMap().value(QStringLiteral("id")).toString() == loadId)
        editedLoadPower =
            entry.toMap().value(QStringLiteral("activePowerKw")).toDouble();
    const bool loadEditApplied =
        hasEditableLoad &&
        std::abs(editedLoadPower - originalLoadPower * 1.05) < 1e-6;
    const bool editedLoad =
        loadEditApplied && !firstRun.isEmpty() && firstRunHasPlot;
    const QVariantMap secondRun = editedLoad ? runAndWait() : QVariantMap{};
    const bool repeatedRunHasPlot =
        !secondRun.value(QStringLiteral("plotSeries")).toList().isEmpty();
    const QString firstRunId =
        firstRun.value(QStringLiteral("runId")).toString();
    const QString secondRunId =
        secondRun.value(QStringLiteral("runId")).toString();
    const QString firstReference =
        firstRunId.isEmpty()
            ? QString{}
            : workflowController.archivePlotRunSnapshot(firstRunId, firstRun);
    const QString secondReference =
        secondRunId.isEmpty()
            ? QString{}
            : workflowController.archivePlotRunSnapshot(secondRunId, secondRun);
    const QVariantList plotRuns{
        QVariantMap{{QStringLiteral("runId"), firstRunId},
                    {QStringLiteral("sequence"), 1},
                    {QStringLiteral("mode"), QStringLiteral("EMT")},
                    {QStringLiteral("templateId"), QStringLiteral("ieee39")},
                    {QStringLiteral("resultReference"), firstReference},
                    {QStringLiteral("available"), true}},
        QVariantMap{{QStringLiteral("runId"), secondRunId},
                    {QStringLiteral("sequence"), 2},
                    {QStringLiteral("mode"), QStringLiteral("EMT")},
                    {QStringLiteral("templateId"), QStringLiteral("ieee39")},
                    {QStringLiteral("resultReference"), secondReference},
                    {QStringLiteral("available"), true}}};
    workflowController.setWorkspaceState(
        QVariantMap{{QStringLiteral("rows"), 2},
                    {QStringLiteral("columns"), 2},
                    {QStringLiteral("tiles"), QVariantList{}},
                    {QStringLiteral("plotRuns"), plotRuns},
                    {QStringLiteral("plotAssetLayoutVersion"), 2}});
    const QVariantMap expectedConfiguration =
        workflowController.configuration();
    const QVariantMap expectedWorkspace = workflowController.workspaceState();
    const QString projectPath =
        workflowDirectory.filePath(QStringLiteral("layout-zoom-stress.sim"));
    const bool saved =
        workflowDirectory.isValid() && modeSequence && editedLoad &&
        !secondRun.isEmpty() && repeatedRunHasPlot &&
        firstRun.value(QStringLiteral("runId")) !=
            secondRun.value(QStringLiteral("runId")) &&
        !firstReference.isEmpty() && !secondReference.isEmpty() &&
        expectedWorkspace.value(QStringLiteral("plotRuns")).toList().size() >=
            2 &&
        workflowController.saveCase(QUrl::fromLocalFile(projectPath));
    workflowController.setMode(QStringLiteral("PF"));
    const bool reopened =
        saved && workflowController.loadCase(QUrl::fromLocalFile(projectPath));
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    const QVariantMap restoredWorkspace = workflowController.workspaceState();
    workflowPassed =
        reopened &&
        workflowController.templateId() == QStringLiteral("ieee39") &&
        workflowController.mode() == QStringLiteral("EMT") &&
        workflowController.configuration() == expectedConfiguration &&
        restoredWorkspace.value(QStringLiteral("plotRuns")).toList().size() >=
            2 &&
        workflowController.errorTitle().isEmpty();
    passed = passed && workflowPassed;
    QStringList failedWorkflowChecks;
    if (!modeSequence)
      failedWorkflowChecks << QStringLiteral("mode changes");
    if (firstRun.isEmpty())
      failedWorkflowChecks << QStringLiteral("first EMT run");
    if (!firstRun.isEmpty() && !firstRunHasPlot)
      failedWorkflowChecks << QStringLiteral("first-run plot data");
    if (!loadEditApplied)
      failedWorkflowChecks << QStringLiteral("load edit");
    if (secondRun.isEmpty() || !repeatedRunHasPlot)
      failedWorkflowChecks << QStringLiteral("second EMT run or plot data");
    if (!saved)
      failedWorkflowChecks << QStringLiteral("project save or plot workspace");
    if (!workflowPassed)
      failedWorkflowChecks << QStringLiteral("project reopen state");
    reports.push_back(
        QStringLiteral("ieee39 combined workflow: mode changes PF/DP/EMT, "
                       "load edit, repeated EMT runs and plots, save/reopen "
                       "%1%2 [load=%3, first plot=%4, status=%5, "
                       "error=%6]")
            .arg(workflowPassed ? QStringLiteral("passed")
                                : QStringLiteral("failed"))
            .arg(
                failedWorkflowChecks.isEmpty()
                    ? QString{}
                    : QStringLiteral(" (failed: %1)")
                          .arg(failedWorkflowChecks.join(QStringLiteral(", "))))
            .arg(loadId)
            .arg(firstRunHasPlot)
            .arg(firstRunStatus)
            .arg(firstRunError));
  }
  QTextStream(stdout) << "Repeated layout/zoom/pan stress "
                      << (passed ? "passed" : "failed") << '\n'
                      << reports.join(QLatin1Char('\n')) << '\n';
  return passed ? EXIT_SUCCESS : EXIT_FAILURE;
}
