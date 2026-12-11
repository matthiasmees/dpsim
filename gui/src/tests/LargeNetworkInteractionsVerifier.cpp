// SPDX-License-Identifier: MPL-2.0

#include "LargeNetworkInteractionsVerifier.h"

#include "GuiController.h"
#include "GuiQmlTestSupport.h"

#include <QCoreApplication>
#include <QEventLoop>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QMetaObject>
#include <QMouseEvent>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTextStream>
#include <QtTest/QTest>

#include <chrono>
#include <cmath>
#include <cstdlib>
#include <thread>

namespace {
QQuickItem *findVisualItem(QQuickItem *parent, const QString &objectName) {
  if (!parent)
    return nullptr;
  if (parent->objectName() == objectName)
    return parent;
  for (QQuickItem *child : parent->childItems())
    if (QQuickItem *match = findVisualItem(child, objectName))
      return match;
  return nullptr;
}

} // namespace

int verifyLargeNetworkInteractions(GuiController &controller,
                                   QQuickWindow *window) {
  controller.setTemplateId(QStringLiteral("ieee39"));
  const auto layoutDeadline =
      std::chrono::steady_clock::now() + std::chrono::seconds(20);
  while (controller.layouting() &&
         std::chrono::steady_clock::now() < layoutDeadline) {
    QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
  QQuickItem *canvas = window ? findVisualItem(window->contentItem(),
                                               QStringLiteral("networkCanvas"))
                              : nullptr;
  QQuickItem *viewport = window
                             ? findVisualItem(window->contentItem(),
                                              QStringLiteral("canvasViewport"))
                             : nullptr;
  QQuickItem *hitArea =
      window ? findVisualItem(window->contentItem(),
                              QStringLiteral("largeNetworkHitArea"))
             : nullptr;
  if (!window || !canvas || !viewport || !hitArea) {
    QTextStream(stderr)
        << "Large network interaction verification: canvas items missing\n";
    return EXIT_FAILURE;
  }
  QObject *viewportState =
      window->property("canvasViewportState").value<QObject *>();
  if (!viewportState) {
    QTextStream(stderr)
        << "Large network interaction verification: viewport state missing\n";
    return EXIT_FAILURE;
  }
  QObject *selectionState =
      window->property("canvasSelectionState").value<QObject *>();
  QObject *contextMenus =
      window->property("canvasContextMenuState").value<QObject *>();
  if (!selectionState || !contextMenus) {
    QTextStream(stderr) << "Large network interaction verification: canvas "
                           "selection state missing\n";
    return EXIT_FAILURE;
  }
  window->requestActivate();
  QCoreApplication::processEvents();
  const qsizetype before = controller.configuration()
                               .value(QStringLiteral("emt3Components"))
                               .toList()
                               .size();
  // Palette drag is covered by --verify-component-drop. Keep this verifier
  // focused on large-network context-menu behavior so it does not depend on
  // offscreen synthetic mouse delivery across the palette and canvas.
  const QString addedId = controller.createComponent(
      QStringLiteral("network-injection"), 0.62, 0.58);
  QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
  QVariantList blocks;
  const bool blocksRead = GuiQmlTestSupport::readNetworkDocumentSnapshot(
      window, "componentBlocksSnapshot", &blocks);
  QVariantMap addedBlock;
  for (const QVariant &value : blocks) {
    const QVariantMap block = value.toMap();
    if (block.value(QStringLiteral("kind")).toString() ==
            QStringLiteral("network-injection") &&
        block.value(QStringLiteral("emt3")).toBool()) {
      const QString id = block.value(QStringLiteral("id")).toString();
      for (const QVariant &componentValue :
           controller.configuration()
               .value(QStringLiteral("emt3Components"))
               .toList()) {
        const QVariantMap component = componentValue.toMap();
        if (component.value(QStringLiteral("id")).toString() == id)
          addedBlock = block;
      }
    }
  }
  const bool componentCreated =
      !addedId.isEmpty() && blocksRead &&
      before + 1 == controller.configuration()
                        .value(QStringLiteral("emt3Components"))
                        .toList()
                        .size() &&
      addedBlock.value(QStringLiteral("id")).toString() == addedId;
  bool largeComponentDragWorked = false;
  if (componentCreated) {
    auto *sceneItem =
        findVisualItem(window->contentItem(), QStringLiteral("canvasScene"));
    const double sceneWidth = canvas->property("sceneWidth").toDouble();
    const double sceneHeight = canvas->property("sceneHeight").toDouble();
    const QPointF logicalStart(
        addedBlock.value(QStringLiteral("x")).toDouble() * sceneWidth,
        addedBlock.value(QStringLiteral("y")).toDouble() * sceneHeight);
    const QPointF hitLocal =
        sceneItem ? hitArea->mapFromItem(sceneItem, logicalStart) : QPointF{};
    const QPointF globalStart = hitArea->mapToGlobal(hitLocal);
    const QPoint globalTarget = globalStart.toPoint() + QPoint(28, 18);
    QMouseEvent pressEvent(QEvent::MouseButtonPress, hitLocal, globalStart,
                           Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(hitArea, &pressEvent);
    QTest::qWait(50);
    for (int step = 1; step <= 4; ++step) {
      const QPoint target = globalStart.toPoint() +
                            (globalTarget - globalStart.toPoint()) * step / 4;
      const QPointF areaPoint = hitArea->mapFromGlobal(target);
      QMouseEvent moveEvent(QEvent::MouseMove, areaPoint,
                            hitArea->mapToGlobal(areaPoint), Qt::NoButton,
                            Qt::LeftButton, Qt::NoModifier);
      QCoreApplication::sendEvent(hitArea, &moveEvent);
      QTest::qWait(20);
    }
    const QPointF areaTarget = hitArea->mapFromGlobal(globalTarget);
    QMouseEvent releaseEvent(QEvent::MouseButtonRelease, areaTarget,
                             hitArea->mapToGlobal(areaTarget), Qt::LeftButton,
                             Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(hitArea, &releaseEvent);
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    for (const QVariant &componentValue :
         controller.configuration()
             .value(QStringLiteral("emt3Components"))
             .toList()) {
      const QVariantMap component = componentValue.toMap();
      if (component.value(QStringLiteral("id")).toString() == addedId)
        largeComponentDragWorked =
            std::abs(component.value(QStringLiteral("x")).toDouble() -
                     addedBlock.value(QStringLiteral("x")).toDouble()) > 1e-5 ||
            std::abs(component.value(QStringLiteral("y")).toDouble() -
                     addedBlock.value(QStringLiteral("y")).toDouble()) > 1e-5;
    }
  }
  const bool builtinMiddleButtonPanWorked =
      GuiQmlTestSupport::dragViewportByMiddleButton(
          window, findVisualItem(window->contentItem(),
                                 QStringLiteral("canvasViewport")));
  QObject *contextMenu =
      window->findChild<QObject *>(QStringLiteral("componentContextMenu"));
  QObject *removeAction = window->findChild<QObject *>(
      QStringLiteral("contextDeleteComponentAction"));
  bool contextMenuOpened = false;
  bool contextMenuVisible = false;
  QString selectedId;
  if (!addedBlock.isEmpty() && contextMenu) {
    const QVariant mouseArea =
        QVariant::fromValue(static_cast<QObject *>(hitArea));
    QMetaObject::invokeMethod(
        contextMenus, "openComponentContextMenu",
        Q_ARG(QVariant, QVariant(addedBlock)), Q_ARG(QVariant, mouseArea),
        Q_ARG(QVariant,
              QVariant(addedBlock.value(QStringLiteral("x")).toDouble() *
                           canvas->property("sceneWidth").toDouble() -
                       canvas->property("viewOriginX").toDouble())),
        Q_ARG(QVariant,
              QVariant(addedBlock.value(QStringLiteral("y")).toDouble() *
                           canvas->property("sceneHeight").toDouble() -
                       canvas->property("viewOriginY").toDouble())));
    QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
    selectedId = window->property("selectedComponentId").toString();
    contextMenuVisible = contextMenu->property("visible").toBool();
    contextMenuOpened =
        contextMenuVisible &&
        selectedId == addedBlock.value(QStringLiteral("id")).toString();
  }
  const bool removeActionAvailable =
      removeAction && removeAction->property("enabled").toBool() &&
      removeAction->property("text").toString() ==
          QStringLiteral("Remove component");
  const QString duplicateId = controller.duplicateComponent(
      addedBlock.value(QStringLiteral("id")).toString(), 0.67, 0.62);
  const QString deleteKeyId = controller.duplicateComponent(
      addedBlock.value(QStringLiteral("id")).toString(), 0.72, 0.67);
  bool menuRemovalWorked = false;
  if (removeActionAvailable && !duplicateId.isEmpty()) {
    QVariant removalResult;
    QMetaObject::invokeMethod(selectionState, "removeContextComponent",
                              Q_RETURN_ARG(QVariant, removalResult));
    QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
    const QVariantList afterMenuRemoval =
        controller.configuration()
            .value(QStringLiteral("emt3Components"))
            .toList();
    menuRemovalWorked =
        removalResult.toBool() &&
        std::none_of(
            afterMenuRemoval.cbegin(), afterMenuRemoval.cend(),
            [&addedBlock](const QVariant &value) {
              return value.toMap().value(QStringLiteral("id")).toString() ==
                     addedBlock.value(QStringLiteral("id")).toString();
            });
  } else if (contextMenu) {
    QMetaObject::invokeMethod(contextMenu, "close");
  }
  QVariantList updatedBlocksValue;
  GuiQmlTestSupport::readNetworkDocumentSnapshot(
      window, "componentBlocksSnapshot", &updatedBlocksValue);
  QVariantMap duplicateBlock;
  for (const QVariant &value : updatedBlocksValue)
    if (value.toMap().value(QStringLiteral("id")).toString() == duplicateId)
      duplicateBlock = value.toMap();
  QQuickItem *componentSearchField = findVisualItem(
      window->contentItem(), QStringLiteral("componentSearchField"));
  bool selectionMovesKeyboardFocus = false;
  bool rotateShortcutIgnoredWhileEditing = false;
  bool rotateShortcutWorksOnCanvas = false;
  if (!duplicateBlock.isEmpty() && componentSearchField) {
    componentSearchField->forceActiveFocus();
    QCoreApplication::processEvents(QEventLoop::AllEvents, 25);
  }
  bool keyboardWindowFocused = true;
  const auto activateWindowForKeyboard = [&]() {
    window->requestActivate();
    if (QGuiApplication::platformName() == QStringLiteral("offscreen"))
      return true;
    const bool active = QTest::qWaitForWindowActive(window, 1000);
    keyboardWindowFocused = keyboardWindowFocused && active;
    return active;
  };
  if (!duplicateBlock.isEmpty()) {
    QMetaObject::invokeMethod(selectionState, "selectComponent",
                              Q_ARG(QVariant, QVariant(duplicateBlock)));
    QCoreApplication::processEvents(QEventLoop::AllEvents, 25);
    QVariant textEditorFocused;
    const bool textEditorFocusRead =
        QMetaObject::invokeMethod(selectionState, "textEditorHasFocus",
                                  Q_RETURN_ARG(QVariant, textEditorFocused));
    selectionMovesKeyboardFocus = componentSearchField && textEditorFocusRead &&
                                  !textEditorFocused.toBool();
    if (activateWindowForKeyboard()) {
      QQuickItem *componentNameInput = findVisualItem(
          window->contentItem(), QStringLiteral("componentDisplayNameInput"));
      const auto componentRotation = [&controller, &duplicateId]() {
        const QVariantList components =
            controller.configuration()
                .value(QStringLiteral("emt3Components"))
                .toList();
        for (const QVariant &value : components) {
          const QVariantMap component = value.toMap();
          if (component.value(QStringLiteral("id")).toString() == duplicateId)
            return component.value(QStringLiteral("rotationDeg")).toInt();
        }
        return -1;
      };
      if (componentNameInput) {
        componentNameInput->forceActiveFocus();
        QCoreApplication::processEvents(QEventLoop::AllEvents, 25);
        const int beforeEditingRotation = componentRotation();
        QTest::keyClick(window, Qt::Key_R);
        QCoreApplication::processEvents(QEventLoop::AllEvents, 25);
        rotateShortcutIgnoredWhileEditing =
            beforeEditingRotation >= 0 &&
            componentRotation() == beforeEditingRotation;
        componentNameInput->setFocus(false);
        QMetaObject::invokeMethod(selectionState, "selectComponent",
                                  Q_ARG(QVariant, QVariant(duplicateBlock)));
        QCoreApplication::processEvents(QEventLoop::AllEvents, 25);
        const int beforeCanvasRotation = componentRotation();
        if (beforeCanvasRotation >= 0 && activateWindowForKeyboard()) {
          QTest::keyClick(window, Qt::Key_R);
          QCoreApplication::processEvents(QEventLoop::AllEvents, 25);
          rotateShortcutWorksOnCanvas =
              componentRotation() == (beforeCanvasRotation + 90) % 360;
        }
      }
    }
    if (activateWindowForKeyboard()) {
      QTest::keyClick(window, Qt::Key_Backspace);
      QCoreApplication::processEvents();
    }
  }
  QVariantList latestBlocksValue;
  GuiQmlTestSupport::readNetworkDocumentSnapshot(
      window, "componentBlocksSnapshot", &latestBlocksValue);
  QVariantMap deleteKeyBlock;
  for (const QVariant &value : latestBlocksValue)
    if (value.toMap().value(QStringLiteral("id")).toString() == deleteKeyId)
      deleteKeyBlock = value.toMap();
  if (!deleteKeyBlock.isEmpty()) {
    QMetaObject::invokeMethod(selectionState, "selectComponent",
                              Q_ARG(QVariant, QVariant(deleteKeyBlock)));
    if (activateWindowForKeyboard()) {
      QTest::keyClick(window, Qt::Key_Delete);
      QCoreApplication::processEvents();
    }
  }
  const QVariantList remainingComponents =
      controller.configuration()
          .value(QStringLiteral("emt3Components"))
          .toList();
  const bool keyboardRemovalWorked =
      keyboardWindowFocused && selectionMovesKeyboardFocus &&
      !duplicateId.isEmpty() && !deleteKeyId.isEmpty() &&
      std::none_of(remainingComponents.cbegin(), remainingComponents.cend(),
                   [&duplicateId, &deleteKeyId](const QVariant &value) {
                     const QString id =
                         value.toMap().value(QStringLiteral("id")).toString();
                     return id == duplicateId || id == deleteKeyId;
                   });
  QObject *canvasMenu =
      window->findChild<QObject *>(QStringLiteral("canvasContextMenu"));
  QObject *canvasAddAction =
      window->findChild<QObject *>(QStringLiteral("canvasAddComponentAction"));
  bool canvasMenuRemainsDistinct = false;
  if (canvasMenu && canvasAddAction) {
    QMetaObject::invokeMethod(
        contextMenus, "openCanvasContextMenu",
        Q_ARG(QVariant, QVariant::fromValue(static_cast<QObject *>(hitArea))),
        Q_ARG(QVariant, QVariant(8.0)), Q_ARG(QVariant, QVariant(8.0)));
    QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
    canvasMenuRemainsDistinct =
        canvasMenu->property("visible").toBool() &&
        (!contextMenu || !contextMenu->property("visible").toBool()) &&
        canvasAddAction->property("visible").toBool() &&
        canvasAddAction->property("text").toString() ==
            QStringLiteral("Add component at this position…") &&
        removeAction &&
        removeAction->property("text").toString() ==
            QStringLiteral("Remove component");
    QMetaObject::invokeMethod(canvasMenu, "close");
  }
  controller.loadCimDemo(QStringLiteral("ieee118"));
  QCoreApplication::processEvents(QEventLoop::AllEvents, 150);
  int activeIeee118BusSymbols = 0;
  int activeIeee118ComponentSymbols = 0;
  const QVariantList ieee118Buses =
      controller.configuration().value(QStringLiteral("buses")).toList();
  if (!ieee118Buses.isEmpty()) {
    const QString busId =
        ieee118Buses.first().toMap().value(QStringLiteral("id")).toString();
    QQuickItem *busSymbol = findVisualItem(
        window->contentItem(), QStringLiteral("overviewBus-") + busId);
    activeIeee118BusSymbols =
        busSymbol && busSymbol->property("active").toBool() ? 1 : 0;
  }
  QVariantList ieee118BlocksValue;
  if (GuiQmlTestSupport::readNetworkDocumentSnapshot(
          window, "componentBlocksSnapshot", &ieee118BlocksValue) &&
      !ieee118BlocksValue.isEmpty()) {
    const QString componentId = ieee118BlocksValue.first()
                                    .toMap()
                                    .value(QStringLiteral("id"))
                                    .toString();
    QQuickItem *componentSymbol =
        findVisualItem(window->contentItem(),
                       QStringLiteral("overviewComponent-") + componentId);
    activeIeee118ComponentSymbols =
        componentSymbol && componentSymbol->property("active").toBool() ? 1 : 0;
  }
  const bool cim118SymbolsVisible =
      activeIeee118BusSymbols > 0 && activeIeee118ComponentSymbols > 0;
  QObject *parameterTableState =
      window->property("parameterTableState").value<QObject *>();
  if (!parameterTableState) {
    QTextStream(stderr) << "Large network interaction verification: parameter "
                           "table state missing\n";
    return EXIT_FAILURE;
  }
  parameterTableState->setProperty("windowVisible", true);
  QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
  const QStringList parameterCategories = {
      QStringLiteral("Buses"), QStringLiteral("Transformers"),
      QStringLiteral("Lines"), QStringLiteral("Loads"),
      QStringLiteral("Generators")};
  QStringList parameterCategoryResults;
  bool largeParameterTabsWorked = true;
  for (int categoryIndex = 0; categoryIndex < parameterCategories.size();
       ++categoryIndex) {
    parameterTableState->setProperty("tabIndex", categoryIndex);
    QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
    QVariant rowsValue;
    const bool rowsInvoked =
        QMetaObject::invokeMethod(parameterTableState, "parameterTableRows",
                                  Q_RETURN_ARG(QVariant, rowsValue));
    const qsizetype rowCount = rowsValue.toList().size();
    largeParameterTabsWorked =
        largeParameterTabsWorked && rowsInvoked && rowCount > 0;
    parameterCategoryResults.push_back(
        QStringLiteral("%1=%2")
            .arg(parameterCategories.at(categoryIndex))
            .arg(rowCount));
  }
  parameterTableState->setProperty("tabIndex", 0);
  parameterTableState->setProperty("windowVisible", false);
  QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
  QVariantList cimBlocksValue;
  const bool cimBlocksRead = GuiQmlTestSupport::readNetworkDocumentSnapshot(
      window, "componentBlocksSnapshot", &cimBlocksValue);
  QVariantMap cimLoad;
  for (const QVariant &value : cimBlocksValue) {
    const QVariantMap block = value.toMap();
    if (block.value(QStringLiteral("kind")).toString() ==
        QStringLiteral("load")) {
      cimLoad = block;
      break;
    }
  }
  auto *sceneItem =
      findVisualItem(window->contentItem(), QStringLiteral("canvasScene"));
  const double cimSceneWidth = canvas->property("sceneWidth").toDouble();
  const double cimSceneHeight = canvas->property("sceneHeight").toDouble();
  const QPointF cimLogicalStart(
      cimLoad.value(QStringLiteral("x")).toDouble() * cimSceneWidth,
      cimLoad.value(QStringLiteral("y")).toDouble() * cimSceneHeight);
  const QPointF cimHitLocal =
      sceneItem && !cimLoad.isEmpty()
          ? hitArea->mapFromItem(sceneItem, cimLogicalStart)
          : QPointF{};
  const QPointF cimGlobalStart = hitArea->mapToGlobal(cimHitLocal);
  const QPoint cimGlobalTarget = cimGlobalStart.toPoint() + QPoint(28, 18);
  if (cimBlocksRead && !cimLoad.isEmpty() && sceneItem &&
      hitArea->isVisible()) {
    QMouseEvent pressEvent(QEvent::MouseButtonPress, cimHitLocal,
                           cimGlobalStart, Qt::LeftButton, Qt::LeftButton,
                           Qt::NoModifier);
    QCoreApplication::sendEvent(hitArea, &pressEvent);
    QTest::qWait(50);
    for (int step = 1; step <= 4; ++step) {
      const QPoint target =
          cimGlobalStart.toPoint() +
          (cimGlobalTarget - cimGlobalStart.toPoint()) * step / 4;
      const QPointF areaPoint = hitArea->mapFromGlobal(target);
      QMouseEvent moveEvent(QEvent::MouseMove, areaPoint,
                            hitArea->mapToGlobal(areaPoint), Qt::NoButton,
                            Qt::LeftButton, Qt::NoModifier);
      QCoreApplication::sendEvent(hitArea, &moveEvent);
      QTest::qWait(20);
    }
    const QPointF areaTarget = hitArea->mapFromGlobal(cimGlobalTarget);
    QMouseEvent releaseEvent(QEvent::MouseButtonRelease, areaTarget,
                             hitArea->mapToGlobal(areaTarget), Qt::LeftButton,
                             Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(hitArea, &releaseEvent);
    QCoreApplication::processEvents(QEventLoop::AllEvents, 150);
  }
  const QVariantMap cimAfterDrag =
      controller.configuration()
          .value(QStringLiteral("diagramPositions"))
          .toMap()
          .value(cimLoad.value(QStringLiteral("id")).toString())
          .toMap();
  const bool cim118DragWorked =
      cimBlocksRead && !cimLoad.isEmpty() &&
      (!qFuzzyCompare(cimAfterDrag.value(QStringLiteral("x")).toDouble(),
                      cimLoad.value(QStringLiteral("x")).toDouble()) ||
       !qFuzzyCompare(cimAfterDrag.value(QStringLiteral("y")).toDouble(),
                      cimLoad.value(QStringLiteral("y")).toDouble())) &&
      controller.configuration()
          .value(QStringLiteral("diagramRoutes"))
          .toMap()
          .isEmpty();
  const bool cim118ZoomedForPan = QMetaObject::invokeMethod(
      viewportState, "zoomCanvas", Q_ARG(QVariant, 1.2));
  QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
  const bool cim118MiddleButtonPanWorked =
      cim118ZoomedForPan &&
      GuiQmlTestSupport::dragViewportByMiddleButton(
          window, findVisualItem(window->contentItem(),
                                 QStringLiteral("canvasViewport")));
  QQuickItem *searchField = findVisualItem(
      window->contentItem(), QStringLiteral("componentSearchField"));
#if defined(Q_OS_MACOS)
  constexpr auto zoomShortcutModifier = Qt::MetaModifier;
#else
  constexpr auto zoomShortcutModifier = Qt::ControlModifier;
#endif
  bool zoomShortcutIgnoredWhileEditing = false;
  if (searchField) {
    searchField->forceActiveFocus();
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    QVariant textEditorFocused;
    const bool focusCheckAvailable = QMetaObject::invokeMethod(
        selectionState, "textEditorHasFocus", Qt::DirectConnection,
        Q_RETURN_ARG(QVariant, textEditorFocused));
    const double zoomBeforeEditingShortcut =
        canvas->property("scaleFactor").toDouble();
    QKeyEvent editingZoomKey(QEvent::KeyPress, Qt::Key_Plus,
                             zoomShortcutModifier);
    QCoreApplication::sendEvent(window, &editingZoomKey);
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    const double zoomAfterEditingShortcut =
        canvas->property("scaleFactor").toDouble();
    zoomShortcutIgnoredWhileEditing =
        focusCheckAvailable && textEditorFocused.toBool() &&
        qFuzzyCompare(zoomBeforeEditingShortcut + 1.0,
                      zoomAfterEditingShortcut + 1.0);
    searchField->setFocus(false);
    window->requestActivate();
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
  }
  const double zoomBefore = canvas->property("scaleFactor").toDouble();
  const auto zoomKeyMatchesStep =
      [window, canvas](int key, Qt::KeyboardModifiers modifiers,
                       double scaleFactor) {
        const double before = canvas->property("scaleFactor").toDouble();
        QKeyEvent keyPress(QEvent::KeyPress, key, modifiers);
        QCoreApplication::sendEvent(window, &keyPress);
        QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
        const double after = canvas->property("scaleFactor").toDouble();
        return std::abs(after - before * scaleFactor) < 1e-6;
      };
  window->requestActivate();
  const bool plusKeyWorked =
      zoomKeyMatchesStep(Qt::Key_Plus, zoomShortcutModifier, 1.2);
  const bool equalKeyWorked = zoomKeyMatchesStep(
      Qt::Key_Equal, zoomShortcutModifier | Qt::ShiftModifier, 1.2);
  const bool keypadAddWorked = zoomKeyMatchesStep(
      Qt::Key_Plus, zoomShortcutModifier | Qt::KeypadModifier, 1.2);
  const double zoomAfterIn = canvas->property("scaleFactor").toDouble();
  const bool minusKeyWorked =
      zoomKeyMatchesStep(Qt::Key_Minus, zoomShortcutModifier, 1.0 / 1.2);
  const bool underscoreKeyWorked = zoomKeyMatchesStep(
      Qt::Key_Underscore, zoomShortcutModifier | Qt::ShiftModifier, 1.0 / 1.2);
  const bool keypadSubtractWorked = zoomKeyMatchesStep(
      Qt::Key_Minus, zoomShortcutModifier | Qt::KeypadModifier, 1.0 / 1.2);
  const double zoomAfterOut = canvas->property("scaleFactor").toDouble();
  QObject *zoomInShortcut =
      window->findChild<QObject *>(QStringLiteral("canvasZoomInShortcut"));
  QObject *zoomOutShortcut =
      window->findChild<QObject *>(QStringLiteral("canvasZoomOutShortcut"));
  const bool canvasZoomActionWorked =
      zoomInShortcut && zoomOutShortcut && zoomAfterIn > zoomBefore + 1e-5 &&
      zoomAfterOut < zoomAfterIn - 1e-5 && plusKeyWorked && equalKeyWorked &&
      keypadAddWorked && minusKeyWorked && underscoreKeyWorked &&
      keypadSubtractWorked && zoomShortcutIgnoredWhileEditing;
  const bool passed =
      componentCreated && contextMenuOpened &&
      selectedId == addedBlock.value(QStringLiteral("id")).toString() &&
      removeActionAvailable && menuRemovalWorked && keyboardRemovalWorked &&
      canvasMenuRemainsDistinct && largeComponentDragWorked &&
      builtinMiddleButtonPanWorked && cim118DragWorked &&
      cim118MiddleButtonPanWorked && cim118SymbolsVisible &&
      largeParameterTabsWorked && canvasZoomActionWorked &&
      rotateShortcutIgnoredWhileEditing && rotateShortcutWorksOnCanvas;
  QTextStream(stdout)
      << "IEEE 39 large-grid movement and canvas zoom: "
      << (passed ? "passed" : "failed") << " (component setup "
      << (componentCreated ? "passed" : "failed") << ", context menu "
      << (contextMenuOpened ? "passed" : "failed") << ", remove menu "
      << (menuRemovalWorked ? "passed" : "failed") << ", Backspace "
      << (keyboardRemovalWorked ? "passed" : "failed")
      << " (selection moved focus=" << selectionMovesKeyboardFocus << ", "
      << "native window focus=" << keyboardWindowFocused
      << "), empty-canvas menu "
      << (canvasMenuRemainsDistinct ? "passed" : "failed")
      << ", component drag " << (largeComponentDragWorked ? "passed" : "failed")
      << ", IEEE39 middle-button pan "
      << (builtinMiddleButtonPanWorked ? "passed" : "failed")
      << ", IEEE118 component drag " << (cim118DragWorked ? "passed" : "failed")
      << ", IEEE118 middle-button pan "
      << (cim118MiddleButtonPanWorked ? "passed" : "failed")
      << ", IEEE118 IEC symbols "
      << (cim118SymbolsVisible ? "passed" : "failed")
      << " (active buses=" << activeIeee118BusSymbols
      << ", components=" << activeIeee118ComponentSymbols << ")"
      << ", IEEE118 parameter tabs "
      << (largeParameterTabsWorked ? "passed" : "failed") << " ["
      << parameterCategoryResults.join(", ") << "]"
      << ", zoom action and shortcuts registered "
      << (canvasZoomActionWorked ? "passed" : "failed")
      << " (plus/equal/keypad add and minus/underscore/keypad subtract="
      << plusKeyWorked << "/" << equalKeyWorked << "/" << keypadAddWorked << "/"
      << minusKeyWorked << "/" << underscoreKeyWorked << "/"
      << keypadSubtractWorked << ")"
      << ", zoom preserved editor typing focus "
      << (zoomShortcutIgnoredWhileEditing ? "passed" : "failed")
      << ", rotate while typing/canvas "
      << (rotateShortcutIgnoredWhileEditing ? "ignored" : "failed") << "/"
      << (rotateShortcutWorksOnCanvas ? "passed" : "failed") << ", selected "
      << selectedId << ", menu visible " << contextMenuVisible << ")\n";
  return passed ? EXIT_SUCCESS : EXIT_FAILURE;
}
