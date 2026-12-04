// SPDX-License-Identifier: MPL-2.0

#include "LargeNetworkInteractionsVerifier.h"

#include "GuiController.h"

#include <QCoreApplication>
#include <QEventLoop>
#include <QKeyEvent>
#include <QMetaObject>
#include <QMouseEvent>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTextStream>
#include <QtTest/QTest>

#include <chrono>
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
  QVariant blocksValue;
  const bool blocksRead = QMetaObject::invokeMethod(
      window, "componentBlocks", Q_RETURN_ARG(QVariant, blocksValue));
  const QVariantList blocks = blocksValue.toList();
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
        window, "openComponentContextMenu",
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
    QMetaObject::invokeMethod(window, "removeContextComponent",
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
  QVariant updatedBlocksValue;
  QMetaObject::invokeMethod(window, "componentBlocks",
                            Q_RETURN_ARG(QVariant, updatedBlocksValue));
  QVariantMap duplicateBlock;
  for (const QVariant &value : updatedBlocksValue.toList())
    if (value.toMap().value(QStringLiteral("id")).toString() == duplicateId)
      duplicateBlock = value.toMap();
  if (!duplicateBlock.isEmpty()) {
    QMetaObject::invokeMethod(window, "selectComponent",
                              Q_ARG(QVariant, QVariant(duplicateBlock)));
    window->requestActivate();
    QTest::keyClick(window, Qt::Key_Backspace);
    QCoreApplication::processEvents();
  }
  QVariant latestBlocksValue;
  QMetaObject::invokeMethod(window, "componentBlocks",
                            Q_RETURN_ARG(QVariant, latestBlocksValue));
  QVariantMap deleteKeyBlock;
  for (const QVariant &value : latestBlocksValue.toList())
    if (value.toMap().value(QStringLiteral("id")).toString() == deleteKeyId)
      deleteKeyBlock = value.toMap();
  if (!deleteKeyBlock.isEmpty()) {
    QMetaObject::invokeMethod(window, "selectComponent",
                              Q_ARG(QVariant, QVariant(deleteKeyBlock)));
    window->requestActivate();
    QTest::keyClick(window, Qt::Key_Delete);
    QCoreApplication::processEvents();
  }
  const QVariantList remainingComponents =
      controller.configuration()
          .value(QStringLiteral("emt3Components"))
          .toList();
  const bool keyboardRemovalWorked =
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
        window, "openCanvasContextMenu",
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
  window->setProperty("parameterTableExpanded", true);
  QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
  const QStringList parameterCategories = {
      QStringLiteral("Buses"), QStringLiteral("Transformers"),
      QStringLiteral("Lines"), QStringLiteral("Loads"),
      QStringLiteral("Generators")};
  QStringList parameterCategoryResults;
  bool largeParameterTabsWorked = true;
  for (int categoryIndex = 0; categoryIndex < parameterCategories.size();
       ++categoryIndex) {
    window->setProperty("parameterTableTabIndex", categoryIndex);
    QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
    QVariant rowsValue;
    const bool rowsInvoked = QMetaObject::invokeMethod(
        window, "parameterTableRows", Q_RETURN_ARG(QVariant, rowsValue));
    const qsizetype rowCount = rowsValue.toList().size();
    largeParameterTabsWorked =
        largeParameterTabsWorked && rowsInvoked && rowCount > 0;
    parameterCategoryResults.push_back(
        QStringLiteral("%1=%2")
            .arg(parameterCategories.at(categoryIndex))
            .arg(rowCount));
  }
  window->setProperty("parameterTableTabIndex", 0);
  window->setProperty("parameterTableExpanded", false);
  QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
  QVariant cimBlocksValue;
  const bool cimBlocksRead = QMetaObject::invokeMethod(
      window, "componentBlocks", Q_RETURN_ARG(QVariant, cimBlocksValue));
  QVariantMap cimLoad;
  for (const QVariant &value : cimBlocksValue.toList()) {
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
        window, "textEditorHasFocus", Qt::DirectConnection,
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
  window->requestActivate();
  QKeyEvent zoomInKey(QEvent::KeyPress, Qt::Key_Plus, zoomShortcutModifier);
  QCoreApplication::sendEvent(window, &zoomInKey);
  QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
  const double zoomAfterIn = canvas->property("scaleFactor").toDouble();
  QKeyEvent zoomOutKey(QEvent::KeyPress, Qt::Key_Minus, zoomShortcutModifier);
  QCoreApplication::sendEvent(window, &zoomOutKey);
  QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
  const double zoomAfterOut = canvas->property("scaleFactor").toDouble();
  QObject *zoomInShortcut =
      window->findChild<QObject *>(QStringLiteral("canvasZoomInShortcut"));
  QObject *zoomOutShortcut =
      window->findChild<QObject *>(QStringLiteral("canvasZoomOutShortcut"));
  const bool canvasZoomActionWorked =
      zoomInShortcut && zoomOutShortcut && zoomAfterIn > zoomBefore + 1e-5 &&
      zoomAfterOut < zoomAfterIn - 1e-5 && zoomShortcutIgnoredWhileEditing;
  const bool passed =
      componentCreated && contextMenuOpened &&
      selectedId == addedBlock.value(QStringLiteral("id")).toString() &&
      removeActionAvailable && menuRemovalWorked && keyboardRemovalWorked &&
      canvasMenuRemainsDistinct && largeComponentDragWorked &&
      cim118DragWorked && largeParameterTabsWorked && canvasZoomActionWorked;
  QTextStream(stdout)
      << "IEEE 39 large-grid movement and canvas zoom: "
      << (passed ? "passed" : "failed") << " (component setup "
      << (componentCreated ? "passed" : "failed") << ", context menu "
      << (contextMenuOpened ? "passed" : "failed") << ", remove menu "
      << (menuRemovalWorked ? "passed" : "failed") << ", Backspace "
      << (keyboardRemovalWorked ? "passed" : "failed") << ", empty-canvas menu "
      << (canvasMenuRemainsDistinct ? "passed" : "failed")
      << ", component drag " << (largeComponentDragWorked ? "passed" : "failed")
      << ", IEEE118 component drag " << (cim118DragWorked ? "passed" : "failed")
      << ", IEEE118 parameter tabs "
      << (largeParameterTabsWorked ? "passed" : "failed") << " ["
      << parameterCategoryResults.join(", ") << "]"
      << ", zoom action and shortcuts registered "
      << (canvasZoomActionWorked ? "passed" : "failed")
      << ", zoom preserved editor typing focus "
      << (zoomShortcutIgnoredWhileEditing ? "passed" : "failed") << ", item "
      << addedBlock.value(QStringLiteral("id")).toString() << ", selected "
      << selectedId << ", menu visible " << contextMenuVisible << ")\n";
  return passed ? EXIT_SUCCESS : EXIT_FAILURE;
}
