#include "ComponentDropVerifier.h"

#include "GuiQmlTestSupport.h"

#include <QCoreApplication>
#include <QKeySequence>
#include <QMouseEvent>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTextStream>
#include <QtTest/QTest>

#include <cmath>

namespace {
QQuickItem *findComponentDropVisualItem(QQuickItem *parent,
                                        const QString &name) {
  if (!parent)
    return nullptr;
  if (parent->objectName() == name)
    return parent;
  for (QQuickItem *child : parent->childItems())
    if (QQuickItem *match = findComponentDropVisualItem(child, name))
      return match;
  return nullptr;
}
} // namespace

int verifyComponentDrop(GuiController &controller, QQuickWindow *window) {
  if (!window) {
    QTextStream(stderr) << "Component drop verification: no Quick window\n";
    return EXIT_FAILURE;
  }
  QObject *selectionState =
      window->property("canvasSelectionState").value<QObject *>();
  QObject *editingState =
      window->property("canvasEditingState").value<QObject *>();
  QObject *palettePanel =
      window->property("componentPalettePanel").value<QObject *>();
  if (!selectionState || !editingState || !palettePanel) {
    QTextStream(stderr)
        << "Component drop verification: canvas interaction state missing\n";
    return EXIT_FAILURE;
  }
  window->requestActivate();
  QTest::qWait(150);
  if (!QMetaObject::invokeMethod(palettePanel, "setAdvancedPaletteVisible",
                                 Q_ARG(QVariant, QVariant(true))))
    return EXIT_FAILURE;
  QCoreApplication::processEvents();
  const bool networkFolderOpened = QMetaObject::invokeMethod(
      palettePanel, "togglePaletteGroup",
      Q_ARG(QVariant, QVariant(QStringLiteral("Network"))));
  QVariant networkCollapsed;
  QMetaObject::invokeMethod(
      palettePanel, "paletteGroupCollapsed",
      Q_RETURN_ARG(QVariant, networkCollapsed),
      Q_ARG(QVariant, QVariant(QStringLiteral("Network"))));
  QCoreApplication::processEvents();
  QTest::qWait(80);
  QQuickItem *source = findComponentDropVisualItem(
      window->contentItem(), QStringLiteral("componentPaletteBlock-bus"));
  QQuickItem *canvas = findComponentDropVisualItem(
      window->contentItem(), QStringLiteral("networkCanvas"));
  QQuickItem *viewport = findComponentDropVisualItem(
      window->contentItem(), QStringLiteral("canvasViewport"));
  if (!source || !canvas || !viewport) {
    QStringList names;
    for (QObject *object : window->findChildren<QObject *>())
      if (!object->objectName().isEmpty())
        names.push_back(object->objectName());
    QTextStream(stderr)
        << "Component drop verification: source or canvas missing ("
        << names.join(QLatin1Char(',')) << ")";
    if (QObject *palette = window->findChild<QObject *>(
            QStringLiteral("componentPaletteRepeater")))
      QTextStream(stderr) << " paletteCount="
                          << palette->property("count").toInt() << " visible="
                          << palette->property("visible").toBool();
    QTextStream(stderr) << " template=" << controller.templateId() << "\n";
    return EXIT_FAILURE;
  }
  QVariant searchBusResult, searchComponentResult;
  const bool searchBusInvoked =
      QMetaObject::invokeMethod(selectionState, "findCanvasComponent",
                                Q_RETURN_ARG(QVariant, searchBusResult),
                                Q_ARG(QVariant, QStringLiteral("BUS5")));
  const bool busSearchSelected =
      searchBusInvoked && searchBusResult.toBool() &&
      selectionState->property("selectedBusId").toString() ==
          QStringLiteral("BUS5");
  const bool searchComponentInvoked =
      QMetaObject::invokeMethod(selectionState, "findCanvasComponent",
                                Q_RETURN_ARG(QVariant, searchComponentResult),
                                Q_ARG(QVariant, QStringLiteral("baseLoad5")));
  const bool componentSearchSelected =
      searchComponentInvoked && searchComponentResult.toBool() &&
      selectionState->property("selectedComponentId").toString() ==
          QStringLiteral("baseLoad5");
  const qsizetype before = controller.configuration()
                               .value(QStringLiteral("layoutBuses"))
                               .toList()
                               .size();
  auto toWindowPoint = [window](QQuickItem *item, const QPointF &local) {
    return window->mapFromGlobal(item->mapToGlobal(local).toPoint());
  };
  const QPoint to = toWindowPoint(
      viewport, QPointF(viewport->width() * 0.55, viewport->height() * 0.55));
  auto dragPaletteItem = [window](QQuickItem *item, QQuickItem *dragArea,
                                  const QPoint &target) {
    const QPointF startLocal(item->width() / 2, item->height() / 2);
    const QPoint start =
        window->mapFromGlobal(item->mapToGlobal(startLocal).toPoint());
    const QPointF areaStart =
        dragArea->mapFromGlobal(window->mapToGlobal(start));
    QMouseEvent pressEvent(QEvent::MouseButtonPress, areaStart,
                           dragArea->mapToGlobal(areaStart).toPoint(),
                           Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(dragArea, &pressEvent);
    QTest::qWait(80);
    for (int step = 1; step <= 6; ++step) {
      const QPoint point = start + (target - start) * step / 6;
      const QPointF areaPoint =
          dragArea->mapFromGlobal(window->mapToGlobal(point));
      QMouseEvent moveEvent(QEvent::MouseMove, areaPoint,
                            dragArea->mapToGlobal(areaPoint).toPoint(),
                            Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
      QCoreApplication::sendEvent(dragArea, &moveEvent);
      QTest::qWait(15);
    }
    QTest::qWait(80);
    const QPointF areaTarget =
        dragArea->mapFromGlobal(window->mapToGlobal(target));
    QMouseEvent releaseEvent(QEvent::MouseButtonRelease, areaTarget,
                             dragArea->mapToGlobal(areaTarget).toPoint(),
                             Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(dragArea, &releaseEvent);
    QTest::qWait(100);
  };
  QQuickItem *busDragArea = findComponentDropVisualItem(
      window->contentItem(), QStringLiteral("componentPaletteDragArea-bus"));
  if (busDragArea)
    dragPaletteItem(source, busDragArea, to);
  const qsizetype after = controller.configuration()
                              .value(QStringLiteral("layoutBuses"))
                              .toList()
                              .size();
  QMetaObject::invokeMethod(
      palettePanel, "togglePaletteGroup",
      Q_ARG(QVariant, QVariant(QStringLiteral("Sources"))));
  QCoreApplication::processEvents();
  QTest::qWait(80);
  QQuickItem *componentSource = findComponentDropVisualItem(
      window->contentItem(),
      QStringLiteral("componentPaletteBlock-network-injection"));
  QQuickItem *componentDragArea = findComponentDropVisualItem(
      window->contentItem(),
      QStringLiteral("componentPaletteDragArea-network-injection"));
  const qsizetype beforeComponents =
      controller.configuration()
          .value(QStringLiteral("emt3Components"))
          .toList()
          .size();
  if (componentSource && componentDragArea) {
    const QPoint loadTarget = toWindowPoint(
        viewport, QPointF(viewport->width() * 0.65, viewport->height() * 0.65));
    dragPaletteItem(componentSource, componentDragArea, loadTarget);
  }
  const qsizetype afterComponents = controller.configuration()
                                        .value(QStringLiteral("emt3Components"))
                                        .toList()
                                        .size();
  QObject *addComponentAction =
      window->findChild<QObject *>(QStringLiteral("canvasAddComponentAction"));
  window->setProperty("contextCanvasPosition",
                      QVariant::fromValue(QPointF(0.72, 0.38)));
  const bool placementStarted =
      QMetaObject::invokeMethod(editingState, "beginPalettePlacementAtContext");
  const bool palettePlacementArmed =
      placementStarted && window->property("awaitingPaletteComponent").toBool();
  QVariant placedComponentId;
  const bool placementFinished = QMetaObject::invokeMethod(
      editingState, "finishPalettePlacementAtContext",
      Q_RETURN_ARG(QVariant, placedComponentId),
      Q_ARG(QVariant, QVariant(QStringLiteral("resistor"))));
  bool componentPlacedAtContext = false;
  for (const QVariant &value : controller.configuration()
                                   .value(QStringLiteral("emt3Components"))
                                   .toList()) {
    const QVariantMap component = value.toMap();
    if (component.value(QStringLiteral("id")).toString() ==
        placedComponentId.toString())
      componentPlacedAtContext =
          component.value(QStringLiteral("kind")).toString() ==
              QStringLiteral("resistor") &&
          std::abs(component.value(QStringLiteral("x")).toDouble() - 0.72) <
              1e-9 &&
          std::abs(component.value(QStringLiteral("y")).toDouble() - 0.38) <
              1e-9;
  }
  const bool palettePlacementFinished =
      placementFinished && !placedComponentId.toString().isEmpty() &&
      !window->property("awaitingPaletteComponent").toBool() &&
      componentPlacedAtContext;
  window->setProperty("copiedComponentId", placedComponentId);
  window->setProperty("contextComponent",
                      QVariant::fromValue(QVariantMap{
                          {QStringLiteral("id"), placedComponentId},
                          {QStringLiteral("kind"), QStringLiteral("resistor")},
                          {QStringLiteral("title"), QStringLiteral("Resistor")},
                          {QStringLiteral("x"), 0.72},
                          {QStringLiteral("y"), 0.38},
                          {QStringLiteral("emt3"), true},
                          {QStringLiteral("removable"), true}}));
  const qsizetype beforePaste = controller.configuration()
                                    .value(QStringLiteral("emt3Components"))
                                    .toList()
                                    .size();
  QObject *componentPasteAction = window->findChild<QObject *>(
      QStringLiteral("contextPasteComponentAction"));
  QObject *canvasPasteAction = window->findChild<QObject *>(
      QStringLiteral("canvasPasteComponentAction"));
  QVariant pastedComponentId;
  const bool pasteInvoked = QMetaObject::invokeMethod(
      selectionState, "pasteCopiedComponentAt",
      Q_RETURN_ARG(QVariant, pastedComponentId),
      Q_ARG(QVariant, QVariant(0.82)), Q_ARG(QVariant, QVariant(0.44)));
  bool pastedComponentCorrectly = false;
  for (const QVariant &value : controller.configuration()
                                   .value(QStringLiteral("emt3Components"))
                                   .toList()) {
    const QVariantMap component = value.toMap();
    if (component.value(QStringLiteral("id")).toString() ==
        pastedComponentId.toString())
      pastedComponentCorrectly =
          component.value(QStringLiteral("kind")).toString() ==
              QStringLiteral("resistor") &&
          std::abs(component.value(QStringLiteral("x")).toDouble() - 0.82) <
              1e-9 &&
          std::abs(component.value(QStringLiteral("y")).toDouble() - 0.44) <
              1e-9;
  }
  const bool pasteActionsAvailable =
      componentPasteAction && canvasPasteAction &&
      componentPasteAction->property("enabled").toBool() &&
      canvasPasteAction->property("enabled").toBool();
  const bool componentPasteWorks =
      pasteInvoked && !pastedComponentId.toString().isEmpty() &&
      pastedComponentCorrectly &&
      controller.configuration()
              .value(QStringLiteral("emt3Components"))
              .toList()
              .size() == beforePaste + 1 &&
      selectionState->property("selectedComponentId").toString() ==
          pastedComponentId.toString();
  auto busX = [&controller]() {
    for (const QVariant &value : controller.configuration()
                                     .value(QStringLiteral("layoutBuses"))
                                     .toList()) {
      const QVariantMap bus = value.toMap();
      if (bus.value(QStringLiteral("id")).toString() == QStringLiteral("BUS10"))
        return bus.value(QStringLiteral("x")).toDouble();
    }
    return -1.0;
  };
  const double busXBeforeDrag = busX();
  QQuickItem *busItem = findComponentDropVisualItem(
      window->contentItem(), QStringLiteral("networkBus-BUS10"));
  bool dragPreviewStayedLocal = false;
  bool dragCommittedOnRelease = false;
  QVariantMap releasedDragPreview;
  QQuickItem *busMouseArea = findComponentDropVisualItem(
      window->contentItem(), QStringLiteral("networkBusDragArea-BUS10"));
  if (busItem && busMouseArea) {
    const QPointF busStartLocal(busMouseArea->width() * 0.25,
                                busMouseArea->height() / 2);
    const QPoint start = window->mapFromGlobal(
        busMouseArea->mapToGlobal(busStartLocal).toPoint());
    const QPoint target = start + QPoint(42, 24);
    QMouseEvent pressEvent(QEvent::MouseButtonPress, busStartLocal,
                           busMouseArea->mapToGlobal(busStartLocal).toPoint(),
                           Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(busMouseArea, &pressEvent);
    QTest::qWait(80);
    for (int step = 1; step <= 6; ++step) {
      const QPoint point = start + (target - start) * step / 6;
      const QPointF areaPoint =
          busMouseArea->mapFromGlobal(window->mapToGlobal(point));
      QMouseEvent moveEvent(QEvent::MouseMove, areaPoint,
                            busMouseArea->mapToGlobal(areaPoint).toPoint(),
                            Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
      QCoreApplication::sendEvent(busMouseArea, &moveEvent);
      QTest::qWait(15);
    }
    QTest::qWait(60);
    const QVariantMap dragState = window->property("dragPreview").toMap();
    dragPreviewStayedLocal =
        !dragState.isEmpty() && std::abs(busX() - busXBeforeDrag) < 1e-9;
    const QPointF areaTarget =
        busMouseArea->mapFromGlobal(window->mapToGlobal(target));
    QMouseEvent releaseEvent(QEvent::MouseButtonRelease, areaTarget,
                             busMouseArea->mapToGlobal(areaTarget).toPoint(),
                             Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(busMouseArea, &releaseEvent);
    QTest::qWait(100);
    releasedDragPreview = window->property("dragPreview").toMap();
    dragCommittedOnRelease = releasedDragPreview.isEmpty() &&
                             std::abs(busX() - busXBeforeDrag) > 1e-4;
  }
  controller.createStarterModel();
  QCoreApplication::processEvents();
  const bool staleSelectionCleared =
      selectionState->property("selectedBusId").toString().isEmpty() &&
      selectionState->property("selectedComponentId").toString().isEmpty() &&
      window->property("selectedName").toString().isEmpty() &&
      window->property("selectedType").toString().isEmpty();
  const QVariantList starterComponents =
      controller.configuration()
          .value(QStringLiteral("emt3Components"))
          .toList();
  const QString starterComponentId = starterComponents.isEmpty()
                                         ? QString{}
                                         : starterComponents.first()
                                               .toMap()
                                               .value(QStringLiteral("id"))
                                               .toString();
  QVariantList projectedBlocksValue;
  const bool projectedBlocksRead =
      GuiQmlTestSupport::readNetworkDocumentSnapshot(
          window, "componentBlocksSnapshot", &projectedBlocksValue);
  QVariantMap starterComponentBlock;
  for (const QVariant &blockValue : projectedBlocksValue) {
    const QVariantMap block = blockValue.toMap();
    if (block.value(QStringLiteral("id")).toString() == starterComponentId) {
      starterComponentBlock = block;
      break;
    }
  }
  const bool starterComponentSelected =
      projectedBlocksRead && !starterComponentBlock.isEmpty() &&
      QMetaObject::invokeMethod(
          selectionState, "selectComponent",
          Q_ARG(QVariant, QVariant::fromValue(starterComponentBlock)));
  QVariant rotationAvailableValue;
  const bool blankCanvasRotationAvailable =
      starterComponentSelected &&
      QMetaObject::invokeMethod(
          selectionState, "canRotateSelectedComponent",
          Q_RETURN_ARG(QVariant, rotationAvailableValue)) &&
      rotationAvailableValue.toBool();
  QVariant rotationTriggeredValue;
  const bool blankCanvasRotationTriggered =
      blankCanvasRotationAvailable &&
      QMetaObject::invokeMethod(
          selectionState, "rotateSelectedComponent",
          Q_RETURN_ARG(QVariant, rotationTriggeredValue)) &&
      rotationTriggeredValue.toBool();
  const QVariantList rotatedStarterComponents =
      controller.configuration()
          .value(QStringLiteral("emt3Components"))
          .toList();
  const bool blankCanvasRotationApplied =
      blankCanvasRotationTriggered && !rotatedStarterComponents.isEmpty() &&
      rotatedStarterComponents.first()
              .toMap()
              .value(QStringLiteral("rotationDeg"))
              .toInt() == 90;
  QObject *deleteComponentAction = window->findChild<QObject *>(
      QStringLiteral("deleteSelectedComponentAction"));
  QObject *deleteShortcutHint = window->findChild<QObject *>(
      QStringLiteral("deleteComponentShortcutHint"));
  const QList<QKeySequence> deleteBindings =
      QKeySequence::keyBindings(QKeySequence::Delete);
  const QString actualDeleteBinding =
      deleteShortcutHint ? deleteShortcutHint->property("nativeText").toString()
                         : QString{};
  const QString expectedDeleteBinding =
      deleteBindings.isEmpty()
          ? QString{}
          : deleteBindings.first().toString(QKeySequence::NativeText);
  const bool platformDeleteShortcutMatches =
      deleteComponentAction && deleteShortcutHint &&
      !expectedDeleteBinding.isEmpty() &&
      actualDeleteBinding == expectedDeleteBinding;
  const bool blankCanvasMiddleButtonPanWorked =
      GuiQmlTestSupport::dragViewportByMiddleButton(window, viewport);
  const bool passed =
      busSearchSelected && componentSearchSelected && after == before + 1 &&
      componentSource && afterComponents == beforeComponents + 1 &&
      addComponentAction && palettePlacementArmed && palettePlacementFinished &&
      pasteActionsAvailable && componentPasteWorks && busItem &&
      dragPreviewStayedLocal && dragCommittedOnRelease &&
      staleSelectionCleared && blankCanvasRotationApplied &&
      platformDeleteShortcutMatches && blankCanvasMiddleButtonPanWorked;
  QTextStream(stdout)
      << "Component palette drops: " << (passed ? "passed" : "failed")
      << " (folder toggle " << networkFolderOpened << ", bus visible "
      << (source && source->isVisible() ? "yes" : "no") << ", bus height "
      << (source ? source->height() : -1) << ", collapsed "
      << networkCollapsed.toBool() << ")"
      << " (search bus/component "
      << (busSearchSelected && componentSearchSelected ? "passed" : "failed")
      << ") (context Add Component "
      << (addComponentAction && palettePlacementArmed &&
                  palettePlacementFinished
              ? "passed"
              : "failed")
      << ") (context/canvas paste "
      << (pasteActionsAvailable && componentPasteWorks ? "passed" : "failed")
      << "; actions=" << pasteActionsAvailable << ", operation=" << pasteInvoked
      << ", copied=" << placedComponentId.toString()
      << ", pasted=" << pastedComponentId.toString()
      << ", model=" << pastedComponentCorrectly << ", selected="
      << (selectionState->property("selectedComponentId").toString() ==
          pastedComponentId.toString())
      << ")"
      << " (buses " << before << " -> " << after << ", components "
      << beforeComponents << " -> " << afterComponents << ")\n"
      << "Live wire drag preview: "
      << (dragPreviewStayedLocal && dragCommittedOnRelease ? "passed"
                                                           : "failed")
      << " (wire preview during drag; model commit on release)\n";
  QTextStream(stdout) << "Selection after replacing the model: "
                      << (staleSelectionCleared ? "cleared"
                                                : "stale selection remains")
                      << '\n';
  QTextStream(stdout)
      << "Blank Canvas rotate action available/triggered/applied: "
      << blankCanvasRotationAvailable << "/" << blankCanvasRotationTriggered
      << "/" << blankCanvasRotationApplied << '\n';
  QTextStream(stdout) << "Platform-standard component delete shortcut: "
                      << (platformDeleteShortcutMatches ? "passed" : "failed")
                      << " (actual=" << actualDeleteBinding
                      << ", expected=" << expectedDeleteBinding << ")\n";
  QTextStream(stdout) << "Blank Canvas middle-button pan: "
                      << (blankCanvasMiddleButtonPanWorked ? "passed"
                                                           : "failed")
                      << '\n';
  return passed ? EXIT_SUCCESS : EXIT_FAILURE;
}
