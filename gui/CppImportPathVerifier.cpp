// SPDX-License-Identifier: MPL-2.0

#include "CppImportPathVerifier.h"

#include "GuiController.h"
#include "GuiQmlTestSupport.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QTextStream>
#include <QTimer>
#include <QUrl>

#include <chrono>
#include <thread>

int verifyCppImportPath(GuiController &controller,
                        QQmlApplicationEngine &engine) {
  const QString sourcePath = qEnvironmentVariable("DPSIM_GUI_TEST_CPP_PATH");
  auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
  QObject *selectionState =
      window ? window->property("canvasSelectionState").value<QObject *>()
             : nullptr;
  QObject *editingState =
      window ? window->property("canvasEditingState").value<QObject *>()
             : nullptr;
  QObject *viewportState =
      window ? window->property("canvasViewportState").value<QObject *>()
             : nullptr;
  QEventLoop importLoop;
  QObject::connect(&controller, &GuiController::cppImportingChanged,
                   &importLoop, [&controller, &importLoop]() {
                     if (!controller.cppImporting())
                       importLoop.quit();
                   });
  QTimer::singleShot(60000, &importLoop, &QEventLoop::quit);
  const bool importStarted =
      controller.importDpsimCppAsync(QUrl::fromLocalFile(sourcePath));
  if (controller.cppImporting())
    importLoop.exec();
  const bool importFinished = !controller.cppImporting();
  QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
  const auto previewDeadline =
      std::chrono::steady_clock::now() + std::chrono::seconds(60);
  while (controller.previewing() &&
         std::chrono::steady_clock::now() < previewDeadline) {
    QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  QVariantMap topology = controller.configuration()
                             .value(QStringLiteral("genericTopology"))
                             .toMap();
  const int buses = topology.value(QStringLiteral("buses")).toList().size();
  QVariantList importedComponents =
      topology.value(QStringLiteral("components")).toList();
  const int components = importedComponents.size();
  if (window)
    window->setProperty("parameterTableExpanded", true);
  QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
  QObject *readOnlyParameterNotice =
      window ? window->findChild<QObject *>(
                   QStringLiteral("cxxParameterReadOnlyNotice"))
             : nullptr;
  const bool cxxParametersExplainReadOnlyState =
      readOnlyParameterNotice &&
      readOnlyParameterNotice->property("visible").toBool() &&
      readOnlyParameterNotice->property("text").toString().contains(
          QStringLiteral("read-only"));
  QObject *parameterTableReadOnlyNotice =
      window ? window->findChild<QObject *>(
                   QStringLiteral("parameterTableCxxReadOnlyNotice"))
             : nullptr;
  const bool parameterTableExplainsReadOnlyState =
      parameterTableReadOnlyNotice &&
      parameterTableReadOnlyNotice->property("visible").toBool() &&
      parameterTableReadOnlyNotice->property("text").toString().contains(
          QStringLiteral("read-only"));
  QTemporaryDir cppRotationProjectDirectory;
  bool importedAutoLayoutApplied = false;
  if (window && buses > 0 && components > 0) {
    const QVariantMap layoutComponent = importedComponents.first().toMap();
    const QString layoutComponentId =
        layoutComponent.value(QStringLiteral("id")).toString();
    const double originalX =
        layoutComponent.value(QStringLiteral("x"), 0.5).toDouble();
    const double originalY =
        layoutComponent.value(QStringLiteral("y"), 0.5).toDouble();
    const double displacedX =
        originalX < 0.72 ? originalX + 0.18 : originalX - 0.18;
    controller.moveComponent(QStringLiteral("component"), layoutComponentId,
                             displacedX, originalY);
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    const bool autoLayoutTriggered =
        QMetaObject::invokeMethod(editingState, "performAutoLayout");
    QEventLoop layoutLoop;
    QObject::connect(&controller, &GuiController::layoutingChanged, &layoutLoop,
                     [&controller, &layoutLoop]() {
                       if (!controller.layouting())
                         layoutLoop.quit();
                     });
    QTimer::singleShot(30000, &layoutLoop, &QEventLoop::quit);
    if (autoLayoutTriggered && controller.layouting())
      layoutLoop.exec();
    topology = controller.configuration()
                   .value(QStringLiteral("genericTopology"))
                   .toMap();
    importedComponents = topology.value(QStringLiteral("components")).toList();
    const QVariantList laidOutBuses =
        topology.value(QStringLiteral("buses")).toList();
    const QVariantList laidOutComponents =
        topology.value(QStringLiteral("components")).toList();
    importedAutoLayoutApplied =
        autoLayoutTriggered && !controller.layouting() &&
        controller.errorTitle().isEmpty() && laidOutBuses.size() == buses &&
        laidOutComponents.size() == components &&
        !topology.value(QStringLiteral("routes")).toMap().isEmpty() &&
        topology.value(QStringLiteral("canvasWidth")).toDouble() > 0.0 &&
        topology.value(QStringLiteral("canvasHeight")).toDouble() > 0.0;
  }
  const QUrl layoutBaselineProject =
      QUrl::fromLocalFile(cppRotationProjectDirectory.filePath(
          QStringLiteral("layout-baseline.sim")));
  const bool layoutBaselineSaved = cppRotationProjectDirectory.isValid() &&
                                   importedAutoLayoutApplied &&
                                   controller.saveCase(layoutBaselineProject);
  const bool savedLayoutStartsClean =
      layoutBaselineSaved && !controller.modified();
  const QString rotationComponentId = importedComponents.isEmpty()
                                          ? QString{}
                                          : importedComponents.first()
                                                .toMap()
                                                .value(QStringLiteral("id"))
                                                .toString();
  const int originalRotation = importedComponents.isEmpty()
                                   ? 0
                                   : importedComponents.first()
                                         .toMap()
                                         .value(QStringLiteral("rotationDeg"))
                                         .toInt();
  QVariantList projectedBlocksValue;
  const bool projectedBlocksRead =
      GuiQmlTestSupport::readNetworkDocumentSnapshot(
          window, "componentBlocksSnapshot", &projectedBlocksValue);
  QVariantMap projectedRotationBlock;
  for (const QVariant &blockValue : projectedBlocksValue) {
    const QVariantMap block = blockValue.toMap();
    if (block.value(QStringLiteral("id")).toString() != rotationComponentId)
      continue;
    projectedRotationBlock = block;
    break;
  }
  const bool rotationSelectionInvoked =
      projectedBlocksRead && !projectedRotationBlock.isEmpty() &&
      QMetaObject::invokeMethod(
          selectionState, "selectComponent",
          Q_ARG(QVariant, QVariant::fromValue(projectedRotationBlock)));
  QVariant rotationAvailableValue;
  const bool rotationAvailable =
      rotationSelectionInvoked &&
      QMetaObject::invokeMethod(
          selectionState, "canRotateSelectedComponent",
          Q_RETURN_ARG(QVariant, rotationAvailableValue)) &&
      rotationAvailableValue.toBool();
  QVariant rotationTriggeredValue;
  const bool rotationTriggerInvoked =
      rotationAvailable &&
      QMetaObject::invokeMethod(
          selectionState, "rotateSelectedComponent",
          Q_RETURN_ARG(QVariant, rotationTriggeredValue)) &&
      rotationTriggeredValue.toBool();
  topology = controller.configuration()
                 .value(QStringLiteral("genericTopology"))
                 .toMap();
  const QVariantList rotatedComponents =
      topology.value(QStringLiteral("components")).toList();
  const bool importedComponentRotates =
      rotationTriggerInvoked && !rotatedComponents.isEmpty() &&
      rotatedComponents.first()
              .toMap()
              .value(QStringLiteral("rotationDeg"))
              .toInt() == ((originalRotation % 360 + 360) % 360 + 90) % 360;
  const bool rotationMarksProjectModified =
      importedComponentRotates && controller.modified();
  QQuickItem *networkCanvas =
      window ? GuiQmlTestSupport::findVisualItem(
                   window->contentItem(), QStringLiteral("networkCanvas"))
             : nullptr;
  const bool tiledCanvas =
      networkCanvas && networkCanvas->property("viewportTiled").toBool() &&
      networkCanvas->width() <
          networkCanvas->property("sceneWidth").toDouble() &&
      networkCanvas->height() <
          networkCanvas->property("sceneHeight").toDouble();
  const bool canvasReady =
      buses >= 39 ? tiledCanvas : networkCanvas && buses > 0 && components > 0;
  const double zoomBefore =
      networkCanvas ? networkCanvas->property("scaleFactor").toDouble() : 0.0;
  QElapsedTimer zoomTimer;
  zoomTimer.start();
  const bool invokedZoom =
      viewportState && QMetaObject::invokeMethod(
                           viewportState, "zoomCanvas", Qt::DirectConnection,
                           Q_ARG(QVariant, QVariant(1.2)));
  QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
  if (window)
    window->grabWindow();
  const qint64 zoomLatencyMs = zoomTimer.elapsed();
  const double zoomAfter =
      networkCanvas ? networkCanvas->property("scaleFactor").toDouble() : 0.0;
  const bool zoomResponsive = invokedZoom && zoomAfter > zoomBefore;
  const bool cppMiddleButtonPanWorked =
      GuiQmlTestSupport::dragViewportByMiddleButton(
          window,
          window ? GuiQmlTestSupport::findVisualItem(
                       window->contentItem(), QStringLiteral("canvasViewport"))
                 : nullptr);
  bool cppRotationRoundTrip = false;
  bool rotationSaveClearsModified = false;
  if (cppRotationProjectDirectory.isValid() && importedComponentRotates) {
    const QUrl rotationProject =
        QUrl::fromLocalFile(cppRotationProjectDirectory.filePath(
            QStringLiteral("rotated-cpp.sim")));
    if (controller.saveCase(rotationProject)) {
      rotationSaveClearsModified = !controller.modified();
      GuiController restoredCppProject;
      cppRotationRoundTrip =
          restoredCppProject.loadCase(rotationProject) &&
          restoredCppProject.templateId() == controller.templateId() &&
          restoredCppProject.configuration()
                  .value(QStringLiteral("genericTopology"))
                  .toMap() == topology;
    }
  }
  const bool passed =
      importStarted && importFinished && !sourcePath.isEmpty() &&
      controller.errorTitle().isEmpty() && buses > 0 && components > 0 &&
      canvasReady && importedAutoLayoutApplied && layoutBaselineSaved &&
      savedLayoutStartsClean && importedComponentRotates &&
      rotationMarksProjectModified && rotationSaveClearsModified &&
      cppRotationRoundTrip && cxxParametersExplainReadOnlyState &&
      parameterTableExplainsReadOnlyState && zoomResponsive &&
      cppMiddleButtonPanWorked && zoomLatencyMs < 1200;
  QTextStream(stdout)
      << "DPsim C++ import " << (passed ? "passed" : "failed")
      << " (source=" << sourcePath << ", template=" << controller.templateId()
      << ", buses/components=" << buses << "/" << components
      << ", canvas ready=" << canvasReady << ", tiled=" << tiledCanvas
      << ", auto layout applied=" << importedAutoLayoutApplied
      << ", baseline saved/clean=" << layoutBaselineSaved << "/"
      << savedLayoutStartsClean
      << ", C++ GUI rotate enabled/triggered=" << rotationAvailable << "/"
      << rotationTriggerInvoked
      << ", C++ component rotates=" << importedComponentRotates
      << ", rotation dirty/save clean=" << rotationMarksProjectModified << "/"
      << rotationSaveClearsModified
      << ", C++ rotation save/load=" << cppRotationRoundTrip
      << ", C++ parameter policy explained="
      << cxxParametersExplainReadOnlyState
      << ", overview policy explained=" << parameterTableExplainsReadOnlyState
      << ", middle-button pan=" << cppMiddleButtonPanWorked
      << ", zoom changed=" << zoomResponsive
      << ", zoom render ms=" << zoomLatencyMs
      << ", error=" << controller.errorTitle() << ": "
      << controller.errorDetails()
      << ", activity=" << controller.logs().join(QStringLiteral(" | "))
      << ")\n";
  return passed ? EXIT_SUCCESS : EXIT_FAILURE;
}
