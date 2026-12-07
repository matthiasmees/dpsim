// SPDX-License-Identifier: MPL-2.0

#include "PowerFlowRolesVerifier.h"

#include "DpsimEmt3CaseGenerator.h"
#include "GuiController.h"
#include "GuiQmlTestSupport.h"

#include <QCoreApplication>
#include <QEventLoop>
#include <QMetaObject>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTextStream>
#include <QVariant>

#include <cstdlib>

int verifyPowerFlowRoles(GuiController &controller,
                         QQmlApplicationEngine &engine) {
  controller.createNewModel();
  const QString originalSymbolStyle = controller.symbolStyle();
  controller.setSymbolStyle(QStringLiteral("IEC"));
  const QString generatorId = controller.createComponent(
      QStringLiteral("synchronous-generator-ideal"), 0.5, 0.5);
  const QString transformerId =
      controller.createComponent(QStringLiteral("transformer"), 0.35, 0.5);
  auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
  QObject *geometryState =
      window ? window->property("canvasGeometryState").value<QObject *>()
             : nullptr;
  QObject *contextMenus =
      window ? window->property("canvasContextMenuState").value<QObject *>()
             : nullptr;
  QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
  QVariantList blocksValue;
  const bool blocksRead = GuiQmlTestSupport::readNetworkDocumentSnapshot(
      window, "componentBlocksSnapshot", &blocksValue);
  QVariantMap generatorBlock;
  for (const QVariant &entry : blocksValue) {
    const QVariantMap block = entry.toMap();
    if (block.value(QStringLiteral("id")).toString() == generatorId)
      generatorBlock = block;
  }
  QObject *roleAction = window ? window->findChild<QObject *>(
                                     QStringLiteral("contextPowerFlowVDAction"))
                               : nullptr;
  QObject *contextMenu =
      window
          ? window->findChild<QObject *>(QStringLiteral("componentContextMenu"))
          : nullptr;
  QObject *rotateAction = window ? window->findChild<QObject *>(QStringLiteral(
                                       "contextRotateComponentAction"))
                                 : nullptr;
  QQuickItem *canvas =
      window ? GuiQmlTestSupport::findVisualItem(
                   window->contentItem(), QStringLiteral("networkCanvas"))
             : nullptr;
  bool menuOpened = false;
  if (blocksRead && !generatorBlock.isEmpty() && roleAction && canvas) {
    const QVariant canvasObject =
        QVariant::fromValue(static_cast<QObject *>(canvas));
    QMetaObject::invokeMethod(contextMenus, "openComponentContextMenu",
                              Q_ARG(QVariant, QVariant(generatorBlock)),
                              Q_ARG(QVariant, canvasObject),
                              Q_ARG(QVariant, QVariant(0.0)),
                              Q_ARG(QVariant, QVariant(0.0)));
    QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
    menuOpened = contextMenu && contextMenu->property("visible").toBool() &&
                 roleAction->property("visible").toBool();
  }
  bool allRolesAssigned = !generatorId.isEmpty() && menuOpened;
  const QStringList roles{QStringLiteral("PQ"), QStringLiteral("PV"),
                          QStringLiteral("VD")};
  const QStringList actionNames{QStringLiteral("contextPowerFlowPQAction"),
                                QStringLiteral("contextPowerFlowPVAction"),
                                QStringLiteral("contextPowerFlowVDAction")};
  for (qsizetype i = 0; i < roles.size(); ++i) {
    const QString &role = roles[i];
    QObject *action = window->findChild<QObject *>(actionNames[i]);
    const QVariant canvasObject =
        QVariant::fromValue(static_cast<QObject *>(canvas));
    const bool menuReopened = QMetaObject::invokeMethod(
        contextMenus, "openComponentContextMenu",
        Q_ARG(QVariant, QVariant(generatorBlock)),
        Q_ARG(QVariant, canvasObject), Q_ARG(QVariant, QVariant(0.0)),
        Q_ARG(QVariant, QVariant(0.0)));
    QCoreApplication::processEvents(QEventLoop::AllEvents, 25);
    const bool triggered = menuReopened && action &&
                           action->property("visible").toBool() &&
                           QMetaObject::invokeMethod(action, "triggered");
    QCoreApplication::processEvents(QEventLoop::AllEvents, 25);
    bool assigned = false;
    for (const QVariant &entry : controller.configuration()
                                     .value(QStringLiteral("emt3Components"))
                                     .toList()) {
      const QVariantMap component = entry.toMap();
      if (component.value(QStringLiteral("id")).toString() == generatorId)
        assigned = component.value(QStringLiteral("parameters"))
                       .toMap()
                       .value(QStringLiteral("powerFlowRole"))
                       .toString() == role;
    }
    allRolesAssigned = allRolesAssigned && triggered && assigned;
  }
  const bool passed = menuOpened && allRolesAssigned && rotateAction;
  QVariantMap transformerBefore;
  for (const QVariant &entry : controller.configuration()
                                   .value(QStringLiteral("emt3Components"))
                                   .toList()) {
    const QVariantMap component = entry.toMap();
    if (component.value(QStringLiteral("id")).toString() == transformerId)
      transformerBefore = component;
  }
  QVariant beforeSide;
  QVariantMap transformerAfter;
  const bool queriedBefore =
      window && QMetaObject::invokeMethod(
                    geometryState, "componentPortSide",
                    Q_RETURN_ARG(QVariant, beforeSide),
                    Q_ARG(QVariant, QVariant::fromValue(transformerBefore)),
                    Q_ARG(QVariant, 0));
  controller.rotateComponent(transformerId);
  for (const QVariant &entry : controller.configuration()
                                   .value(QStringLiteral("emt3Components"))
                                   .toList()) {
    const QVariantMap component = entry.toMap();
    if (component.value(QStringLiteral("id")).toString() == transformerId)
      transformerAfter = component;
  }
  QVariant afterSide;
  const bool queriedAfter =
      window &&
      QMetaObject::invokeMethod(
          geometryState, "componentPortSide", Q_RETURN_ARG(QVariant, afterSide),
          Q_ARG(QVariant, QVariant::fromValue(transformerAfter)),
          Q_ARG(QVariant, 0));
  const int sideMap[] = {2, 3, 1, 0};
  const int originalSide = beforeSide.toInt();
  const auto symbolUrl = [window, geometryState](const QVariantMap &component) {
    QVariant result;
    const bool queried =
        window &&
        QMetaObject::invokeMethod(
            geometryState, "componentSymbolUrl", Q_RETURN_ARG(QVariant, result),
            Q_ARG(QVariant, component.value(QStringLiteral("kind"))),
            Q_ARG(QVariant, component.value(QStringLiteral("title"))),
            Q_ARG(QVariant, component.value(QStringLiteral("symbolKind"))),
            Q_ARG(QVariant, component.value(QStringLiteral("rotationDeg"))),
            Q_ARG(QVariant, QVariant::fromValue(component)));
    return queried ? result.toString() : QString{};
  };
  const QString symbolBefore = symbolUrl(transformerBefore);
  const QString symbolAfter = symbolUrl(transformerAfter);
  const bool rotatedSymbolAligned =
      symbolBefore.endsWith(QStringLiteral("_horizontal")) &&
      symbolAfter.endsWith(QStringLiteral("_vertical"));
  const bool rotationAlignedPorts =
      queriedBefore && queriedAfter && originalSide >= 0 && originalSide < 4 &&
      transformerAfter.value(QStringLiteral("rotationDeg")).toInt() == 90 &&
      afterSide.toInt() == sideMap[originalSide] && rotatedSymbolAligned;
  const QVariantMap generatorConfiguration{
      {QStringLiteral("frequencyHz"), 50.0},
      {QStringLiteral("timeStepSeconds"), 5e-5},
      {QStringLiteral("simulationTimeSeconds"), 1e-3},
      {QStringLiteral("buses"),
       QVariantList{QVariantMap{{QStringLiteral("id"), QStringLiteral("bus1")},
                                {QStringLiteral("nominalVoltageV"), 400.0}}}},
      {QStringLiteral("emt3Components"),
       QVariantList{QVariantMap{
           {QStringLiteral("id"), QStringLiteral("generator1")},
           {QStringLiteral("kind"),
            QStringLiteral("synchronous-generator-ideal")},
           {QStringLiteral("terminalCount"), 1},
           {QStringLiteral("connections"),
            QVariantList{QStringLiteral("bus1")}},
           {QStringLiteral("parameters"),
            QVariantMap{
                {QStringLiteral("ratedApparentPowerVA"), 100000.0},
                {QStringLiteral("activePowerW"), 30000.0},
                {QStringLiteral("voltageV"), 400.0},
                {QStringLiteral("powerFlowRole"), QStringLiteral("VD")}}}}}}};
  const QVariantMap generatorInitialization =
      DpsimEmt3CaseGenerator::generate(generatorConfiguration);
  const QString generatedGeneratorCode =
      generatorInitialization.value(QStringLiteral("source")).toString();
  const bool generatorCanAnchorWithoutInjection =
      generatorInitialization.value(QStringLiteral("errors"))
          .toStringList()
          .isEmpty() &&
      generatedGeneratorCode.contains(QStringLiteral("PowerflowBusType::VD")) &&
      !generatedGeneratorCode.contains(
          QStringLiteral("NetworkInjection::make"));
  controller.setSymbolStyle(originalSymbolStyle);
  const bool complete =
      passed && rotationAlignedPorts && generatorCanAnchorWithoutInjection;
  QTextStream(stdout)
      << "Generator context menu exposes power-flow roles and rotation "
      << (complete ? "passed" : "failed") << " (menu=" << menuOpened
      << ", PQ/PV/VD=" << allRolesAssigned
      << ", generator VD without injection="
      << generatorCanAnchorWithoutInjection
      << ", rotated ports aligned=" << rotationAlignedPorts << ")\n";
  return complete ? EXIT_SUCCESS : EXIT_FAILURE;
}
