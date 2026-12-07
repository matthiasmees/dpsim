#include "ComponentPortConnectionVerifier.h"
#include "GuiQmlTestSupport.h"

#include <QCoreApplication>
#include <QEventLoop>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTextStream>
#include <QtTest/QTest>

#include <chrono>
#include <cstdlib>
#include <thread>

namespace {
QQuickItem *findComponentPortConnectionVisualItem(QQuickItem *parent,
                                                  const QString &name) {
  if (!parent)
    return nullptr;
  if (parent->objectName() == name)
    return parent;
  for (QQuickItem *child : parent->childItems())
    if (QQuickItem *match = findComponentPortConnectionVisualItem(child, name))
      return match;
  return nullptr;
}
} // namespace

int verifyComponentPortConnection(GuiController &controller,
                                  QQmlApplicationEngine &engine) {
  controller.setTemplateId(QStringLiteral("emt3-canvas"));
  const QString leftBus =
      controller.createComponent(QStringLiteral("bus"), 0.25, 0.50);
  const QString rightBus =
      controller.createComponent(QStringLiteral("bus"), 0.75, 0.50);
  const QString gfl =
      controller.createComponent(QStringLiteral("gfl"), 0.50, 0.40);
  controller.rotateComponent(gfl);
  auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
  QObject *geometryState =
      window ? window->property("canvasGeometryState").value<QObject *>()
             : nullptr;
  QObject *connectionState =
      window ? window->property("canvasConnectionState").value<QObject *>()
             : nullptr;
  if (window) {
    window->setVisibility(QWindow::Windowed);
    window->resize(1920, 1080);
    window->show();
  }
  QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
  QQuickItem *componentItem =
      window ? findComponentPortConnectionVisualItem(
                   window->contentItem(),
                   QStringLiteral("networkComponent-%1").arg(gfl))
             : nullptr;
  QQuickItem *componentPortItem = nullptr;
  QQuickItem *componentDragArea =
      window ? findComponentPortConnectionVisualItem(
                   window->contentItem(),
                   QStringLiteral("networkComponentDragArea-%1").arg(gfl))
             : nullptr;
  QQuickItem *busItem = window
                            ? findComponentPortConnectionVisualItem(
                                  window->contentItem(),
                                  QStringLiteral("networkBus-%1").arg(leftBus))
                            : nullptr;
  QVariantList blocksValue;
  const bool blocksRead = GuiQmlTestSupport::readNetworkDocumentSnapshot(
      window, "componentBlocksSnapshot", &blocksValue);
  window->requestActivate();
  const bool windowActive = window && QTest::qWaitForWindowActive(window, 1000);
  QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
  QVariantMap componentBeforeDrag;
  for (const QVariant &entry : controller.configuration()
                                   .value(QStringLiteral("emt3Components"))
                                   .toList()) {
    const QVariantMap component = entry.toMap();
    if (component.value(QStringLiteral("id")).toString() == gfl)
      componentBeforeDrag = component;
  }
  bool dragPreviewStayedLocal = false;
  bool dragCommittedOnRelease = false;
  bool movementUndoRedoWorked = false;
  if (window && componentDragArea && !componentBeforeDrag.isEmpty()) {
    const QPointF startLocal(componentDragArea->width() / 2.0,
                             componentDragArea->height() / 2.0);
    const QPoint start = window->mapFromGlobal(
        componentDragArea->mapToGlobal(startLocal).toPoint());
    const QPoint target = start + QPoint(38, 24);
    const QPointF areaStart =
        componentDragArea->mapFromGlobal(window->mapToGlobal(start));
    QMouseEvent pressEvent(QEvent::MouseButtonPress, areaStart,
                           componentDragArea->mapToGlobal(areaStart).toPoint(),
                           Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(componentDragArea, &pressEvent);
    QTest::qWait(80);
    for (int step = 1; step <= 6; ++step) {
      const QPoint point = start + (target - start) * step / 6;
      const QPointF areaPoint =
          componentDragArea->mapFromGlobal(window->mapToGlobal(point));
      QMouseEvent moveEvent(QEvent::MouseMove, areaPoint,
                            componentDragArea->mapToGlobal(areaPoint).toPoint(),
                            Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
      QCoreApplication::sendEvent(componentDragArea, &moveEvent);
      QTest::qWait(15);
    }
    const QVariantMap preview = window->property("dragPreview").toMap();
    QVariantMap componentDuringDrag;
    for (const QVariant &entry : controller.configuration()
                                     .value(QStringLiteral("emt3Components"))
                                     .toList()) {
      const QVariantMap component = entry.toMap();
      if (component.value(QStringLiteral("id")).toString() == gfl)
        componentDuringDrag = component;
    }
    dragPreviewStayedLocal =
        preview.value(QStringLiteral("kind")).toString() ==
            QStringLiteral("component") &&
        preview.value(QStringLiteral("id")).toString() == gfl &&
        std::abs(componentDuringDrag.value(QStringLiteral("x")).toDouble() -
                 componentBeforeDrag.value(QStringLiteral("x")).toDouble()) <
            1e-9 &&
        std::abs(componentDuringDrag.value(QStringLiteral("y")).toDouble() -
                 componentBeforeDrag.value(QStringLiteral("y")).toDouble()) <
            1e-9;
    const QPointF areaTarget =
        componentDragArea->mapFromGlobal(window->mapToGlobal(target));
    QMouseEvent releaseEvent(
        QEvent::MouseButtonRelease, areaTarget,
        componentDragArea->mapToGlobal(areaTarget).toPoint(), Qt::LeftButton,
        Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(componentDragArea, &releaseEvent);
    QTest::qWait(100);
    QVariantMap componentAfterDrag;
    for (const QVariant &entry : controller.configuration()
                                     .value(QStringLiteral("emt3Components"))
                                     .toList()) {
      const QVariantMap component = entry.toMap();
      if (component.value(QStringLiteral("id")).toString() == gfl)
        componentAfterDrag = component;
    }
    dragCommittedOnRelease =
        window->property("dragPreview").toMap().isEmpty() &&
        componentAfterDrag.value(QStringLiteral("rotationDeg")).toInt() == 90 &&
        std::abs(componentAfterDrag.value(QStringLiteral("x")).toDouble() -
                 componentBeforeDrag.value(QStringLiteral("x")).toDouble()) >
            1e-4;
    controller.undo();
    QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
    QVariantMap componentAfterUndo;
    for (const QVariant &entry : controller.configuration()
                                     .value(QStringLiteral("emt3Components"))
                                     .toList()) {
      const QVariantMap component = entry.toMap();
      if (component.value(QStringLiteral("id")).toString() == gfl)
        componentAfterUndo = component;
    }
    const bool undoRestoredPosition =
        std::abs(componentAfterUndo.value(QStringLiteral("x")).toDouble() -
                 componentBeforeDrag.value(QStringLiteral("x")).toDouble()) <
            1e-9 &&
        std::abs(componentAfterUndo.value(QStringLiteral("y")).toDouble() -
                 componentBeforeDrag.value(QStringLiteral("y")).toDouble()) <
            1e-9 &&
        componentAfterUndo.value(QStringLiteral("rotationDeg")).toInt() == 90;
    controller.redo();
    QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
    QVariantMap componentAfterRedo;
    for (const QVariant &entry : controller.configuration()
                                     .value(QStringLiteral("emt3Components"))
                                     .toList()) {
      const QVariantMap component = entry.toMap();
      if (component.value(QStringLiteral("id")).toString() == gfl)
        componentAfterRedo = component;
    }
    movementUndoRedoWorked =
        undoRestoredPosition &&
        std::abs(componentAfterRedo.value(QStringLiteral("x")).toDouble() -
                 componentAfterDrag.value(QStringLiteral("x")).toDouble()) <
            1e-9 &&
        std::abs(componentAfterRedo.value(QStringLiteral("y")).toDouble() -
                 componentAfterDrag.value(QStringLiteral("y")).toDouble()) <
            1e-9 &&
        componentAfterRedo.value(QStringLiteral("rotationDeg")).toInt() == 90;
  }
  componentPortItem =
      window ? findComponentPortConnectionVisualItem(
                   window->contentItem(),
                   QStringLiteral("networkComponentPortHitArea-%1-0").arg(gfl))
             : nullptr;
  const QPointF componentPort =
      componentPortItem ? componentPortItem->mapToScene(
                              QPointF(componentPortItem->width() / 2.0,
                                      componentPortItem->height() / 2.0))
                        : QPointF{};
  if (window && componentPortItem)
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      componentPort.toPoint());
  QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
  QVariant pendingActiveValue, pendingIdValue;
  const bool pendingStateReadable =
      connectionState &&
      QMetaObject::invokeMethod(connectionState, "hasPendingWire",
                                Q_RETURN_ARG(QVariant, pendingActiveValue)) &&
      QMetaObject::invokeMethod(connectionState, "pendingWireComponentId",
                                Q_RETURN_ARG(QVariant, pendingIdValue));
  const bool componentPortStartedWire = pendingStateReadable &&
                                        pendingActiveValue.toBool() &&
                                        pendingIdValue.toString() == gfl;
  QVariantMap busMap;
  for (const QVariant &entry :
       controller.configuration().value(QStringLiteral("buses")).toList())
    if (entry.toMap().value(QStringLiteral("id")).toString() == leftBus)
      busMap = entry.toMap();
  const bool busTargetReady = window && busItem && !busMap.isEmpty();
  const QPointF busPort =
      busTargetReady ? busItem->mapToScene(QPointF(busItem->width() / 2.0,
                                                   busItem->height() / 2.0))
                     : QPointF{};
  if (window && busItem && componentPortStartedWire && busTargetReady)
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      busPort.toPoint());
  QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
  QVariantList components = controller.configuration()
                                .value(QStringLiteral("emt3Components"))
                                .toList();
  QString connectedBus;
  for (const QVariant &entry : components) {
    const QVariantMap component = entry.toMap();
    if (component.value(QStringLiteral("id")).toString() == gfl)
      connectedBus = component.value(QStringLiteral("connections"))
                         .toList()
                         .value(0)
                         .toString();
  }
  pendingActiveValue = false;
  const bool pendingCleared =
      connectionState &&
      QMetaObject::invokeMethod(connectionState, "hasPendingWire",
                                Q_RETURN_ARG(QVariant, pendingActiveValue)) &&
      !pendingActiveValue.toBool();
  const bool connected = connectedBus == leftBus && pendingCleared;
  controller.undo();
  QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
  bool connectionUndoCleared = false;
  for (const QVariant &entry : controller.configuration()
                                   .value(QStringLiteral("emt3Components"))
                                   .toList()) {
    const QVariantMap component = entry.toMap();
    if (component.value(QStringLiteral("id")).toString() == gfl)
      connectionUndoCleared = component.value(QStringLiteral("connections"))
                                  .toList()
                                  .value(0)
                                  .toString()
                                  .isEmpty();
  }
  controller.redo();
  QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
  bool connectionRedoRestored = false;
  for (const QVariant &entry : controller.configuration()
                                   .value(QStringLiteral("emt3Components"))
                                   .toList()) {
    const QVariantMap component = entry.toMap();
    if (component.value(QStringLiteral("id")).toString() == gfl)
      connectionRedoRestored = component.value(QStringLiteral("connections"))
                                   .toList()
                                   .value(0)
                                   .toString() == leftBus;
  }
  bool largeNetworkConnected = false;
  if (connected) {
    controller.setTemplateId(QStringLiteral("ieee39"));
    const auto layoutDeadline =
        std::chrono::steady_clock::now() + std::chrono::seconds(20);
    while (controller.layouting() &&
           std::chrono::steady_clock::now() < layoutDeadline) {
      QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    const QString largeBus =
        controller.createComponent(QStringLiteral("bus"), 0.95, 0.90);
    const QString largeGfl =
        controller.createComponent(QStringLiteral("ssn-gfl"), 0.95, 0.70);
    // Place verifier endpoints in a reserved corner of the IEEE39 canvas so
    // the overview's enlarged hit radius cannot select neighboring ports.
    controller.moveBus(largeBus, 0.95, 0.92);
    controller.moveComponent(QStringLiteral("ssn-gfl"), largeGfl, 0.95, 0.68);
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    QVariantList largeBlocksValue;
    QVariant largeOffsetValue, largePortSideValue;
    const QVariant largeScaleValue = window->property("canvasGlyphScale");
    const bool largeSetup =
        !largeBus.isEmpty() && !largeGfl.isEmpty() &&
        GuiQmlTestSupport::readNetworkDocumentSnapshot(
            window, "componentBlocksSnapshot", &largeBlocksValue);
    QVariantMap largeBlock, largeBusMap;
    for (const QVariant &entry : largeBlocksValue)
      if (entry.toMap().value(QStringLiteral("id")).toString() == largeGfl)
        largeBlock = entry.toMap();
    for (const QVariant &entry :
         controller.configuration().value(QStringLiteral("buses")).toList())
      if (entry.toMap().value(QStringLiteral("id")).toString() == largeBus)
        largeBusMap = entry.toMap();
    const int busPortIndex = 2;
    const bool largePortSideReady =
        largeSetup && !largeBlock.isEmpty() &&
        QMetaObject::invokeMethod(geometryState, "componentPortSide",
                                  Q_RETURN_ARG(QVariant, largePortSideValue),
                                  Q_ARG(QVariant, QVariant(largeBlock)),
                                  Q_ARG(QVariant, QVariant(0)));
    const bool largePortsReady =
        largePortSideReady && !largeBusMap.isEmpty() &&
        QMetaObject::invokeMethod(geometryState, "componentPortOffset",
                                  Q_RETURN_ARG(QVariant, largeOffsetValue),
                                  Q_ARG(QVariant, QVariant(largeBlock)),
                                  Q_ARG(QVariant, QVariant(0)),
                                  Q_ARG(QVariant, largeScaleValue),
                                  Q_ARG(QVariant, largePortSideValue));
    QVariant largeBusOffsetValue;
    const bool largeBusOffsetReady =
        largePortsReady &&
        QMetaObject::invokeMethod(geometryState, "busPortOffset",
                                  Q_RETURN_ARG(QVariant, largeBusOffsetValue),
                                  Q_ARG(QVariant, QVariant(largeBusMap)),
                                  Q_ARG(QVariant, QVariant(busPortIndex)),
                                  Q_ARG(QVariant, largeScaleValue));
    auto *largeCanvas = findComponentPortConnectionVisualItem(
        window->contentItem(), QStringLiteral("networkCanvas"));
    auto invokeLargeClick = [connectionState](double x, double y) {
      QVariant handled;
      return QMetaObject::invokeMethod(
                 connectionState, "handleLargeNetworkClick",
                 Q_RETURN_ARG(QVariant, handled), Q_ARG(QVariant, QVariant(x)),
                 Q_ARG(QVariant, QVariant(y))) &&
             handled.toBool();
    };
    if (largeBusOffsetReady && largeCanvas) {
      const double scale = largeCanvas->property("scaleFactor").toDouble();
      const double originX = largeCanvas->property("viewOriginX").toDouble();
      const double originY = largeCanvas->property("viewOriginY").toDouble();
      const QPointF componentOffset = largeOffsetValue.value<QPointF>();
      const QPointF busOffset = largeBusOffsetValue.value<QPointF>();
      const double componentX =
          (largeBlock.value(QStringLiteral("x")).toDouble() *
               largeCanvas->property("sceneWidth").toDouble() +
           componentOffset.x() - originX) *
          scale;
      const double componentY =
          (largeBlock.value(QStringLiteral("y")).toDouble() *
               largeCanvas->property("sceneHeight").toDouble() +
           componentOffset.y() - originY) *
          scale;
      const double busX = (largeBusMap.value(QStringLiteral("x")).toDouble() *
                               largeCanvas->property("sceneWidth").toDouble() +
                           busOffset.x() - originX) *
                          scale;
      const double busY = (largeBusMap.value(QStringLiteral("y")).toDouble() *
                               largeCanvas->property("sceneHeight").toDouble() +
                           busOffset.y() - originY) *
                          scale;
      const bool largeWireStarted = invokeLargeClick(componentX, componentY);
      const bool largeBusClicked =
          largeWireStarted && invokeLargeClick(busX, busY);
      QVariantList largeComponents =
          controller.configuration()
              .value(QStringLiteral("emt3Components"))
              .toList();
      for (const QVariant &entry : largeComponents) {
        const QVariantMap component = entry.toMap();
        if (component.value(QStringLiteral("id")).toString() != largeGfl)
          continue;
        largeNetworkConnected =
            largeBusClicked && component.value(QStringLiteral("connections"))
                                       .toList()
                                       .value(0)
                                       .toString() == largeBus;
      }
    }
  }
  if (leftBus.isEmpty() || rightBus.isEmpty() || gfl.isEmpty() || !blocksRead ||
      !componentItem || !componentDragArea || !dragPreviewStayedLocal ||
      !dragCommittedOnRelease || !movementUndoRedoWorked ||
      !componentPortItem || !busItem || !componentPortStartedWire ||
      !busTargetReady || !connected || !connectionUndoCleared ||
      !connectionRedoRestored || !largeNetworkConnected) {
    QTextStream(stderr)
        << "Component port connection verification failed: terminal item="
        << (componentPortItem != nullptr)
        << ", pending=" << componentPortStartedWire
        << ", window-active=" << windowActive
        << ", bus target=" << busTargetReady << ", connected=" << connected
        << ", rotated drag preview/commit=" << dragPreviewStayedLocal << "/"
        << dragCommittedOnRelease
        << ", move undo/redo=" << movementUndoRedoWorked
        << ", connection undo/redo=" << connectionUndoCleared << "/"
        << connectionRedoRestored << ", large-network=" << largeNetworkConnected
        << '\n';
    return EXIT_FAILURE;
  }
  QTextStream(stdout)
      << "Rotated GFL drag preview/commit, movement and connection undo/redo, "
         "and busbar midpoint connection passed on blank and large-network "
         "canvases\n";
  return EXIT_SUCCESS;
}
