// SPDX-License-Identifier: MPL-2.0

#include "Emt3CanvasUiVerifier.h"

#ifdef DPSIM_GUI_ENABLE_QML_TESTS
#include "CanvasComponentParameterEditor.h"
#include "ComponentModelRegistry.h"
#include "DpsimEmt3CaseGenerator.h"
#include "GuiController.h"
#include "GuiQmlTestSupport.h"

#include <dpsim-models/DP/DP_Ph3_SSN_Capacitor.h>
#include <dpsim-models/DP/DP_Ph3_SSN_Inductor.h>

#include <QCoreApplication>
#include <QEventLoop>
#include <QFile>
#include <QMetaObject>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTextStream>
#include <QTimer>
#include <QVariantMap>
#include <QtTest/QTest>

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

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

int verifyEmt3CanvasUi(GuiController &controller,
                       QQmlApplicationEngine &engine) {
  const QString originalCanvasTestSymbolStyle = controller.symbolStyle();
  auto dpSsnCapacitor = CPS::DP::Ph3::SSN::Capacitor::make(
      "gui-dp-ssn-capacitor-check", CPS::Logger::Level::off);
  auto dpSsnInductor = CPS::DP::Ph3::SSN::Inductor::make(
      "gui-dp-ssn-inductor-check", CPS::Logger::Level::off);
  dpSsnCapacitor->setParameters(CPS::Matrix::Identity(3, 3) * 10e-6);
  dpSsnInductor->setParameters(CPS::Matrix::Identity(3, 3) * 1e-3);
  if (!dpSsnCapacitor->clone("gui-dp-ssn-capacitor-clone") ||
      !dpSsnInductor->clone("gui-dp-ssn-inductor-clone"))
    throw std::runtime_error(
        "DP SSN capacitor or inductor construction/parameter smoke failed.");
  QTest::qWait(100);
  QObject *root = engine.rootObjects().first();
  auto *window = qobject_cast<QQuickWindow *>(root);
  QObject *contextMenus =
      root->property("canvasContextMenuState").value<QObject *>();
  QObject *selectionState =
      root->property("canvasSelectionState").value<QObject *>();
  QObject *scheduledEventsState =
      root->property("scheduledEventsState").value<QObject *>();
  QObject *palettePanel =
      root->property("componentPalettePanel").value<QObject *>();
  QObject *startupErrorDialog =
      engine.rootObjects().first()->findChild<QObject *>(
          QStringLiteral("simulationErrorDialog"));
  const bool freshStartupIdle =
      controller.templateId() == QStringLiteral("emt3-canvas") &&
      controller.mode() == QStringLiteral("EMT") && !controller.running() &&
      std::abs(controller.configuration()
                   .value(QStringLiteral("simulationTimeSeconds"))
                   .toDouble() -
               1.0) < 1e-12 &&
      controller.configuration()
          .value(QStringLiteral("buses"))
          .toList()
          .isEmpty() &&
      controller.errorTitle().isEmpty() && startupErrorDialog &&
      !startupErrorDialog->property("visible").toBool();
  const QString busForDeletion =
      controller.createComponent(QStringLiteral("bus"), 0.3, 0.5);
  controller.createComponent(QStringLiteral("bus"), 0.7, 0.5);
  selectionState->setProperty("selectedBusId", busForDeletion);
  QVariant busDeletionEnabled;
  const bool busDeletionEnabledRead =
      QMetaObject::invokeMethod(selectionState, "canDeleteSelectedBus",
                                Q_RETURN_ARG(QVariant, busDeletionEnabled));
  QVariant busDeletionResult;
  const bool busDeletionInvoked =
      QMetaObject::invokeMethod(selectionState, "deleteSelectedBus",
                                Q_RETURN_ARG(QVariant, busDeletionResult));
  QCoreApplication::processEvents();
  const bool busDeleteReady =
      !busForDeletion.isEmpty() && busDeletionEnabledRead &&
      busDeletionEnabled.toBool() && busDeletionInvoked &&
      busDeletionResult.toBool() &&
      controller.configuration()
              .value(QStringLiteral("buses"))
              .toList()
              .size() == 1 &&
      selectionState->property("selectedBusId").toString().isEmpty();
  controller.createNewModel();
  QObject *recoveryDialog = engine.rootObjects().first()->findChild<QObject *>(
      QStringLiteral("recoveryDialog"));
  const bool recoveryDialogReady = recoveryDialog != nullptr;
  QQuickItem *eventsButton =
      window ? findVisualItem(window->contentItem(),
                              QStringLiteral("eventsPanelButton"))
             : nullptr;
  QQuickItem *settingsButton =
      window ? findVisualItem(window->contentItem(),
                              QStringLiteral("settingsPanelButton"))
             : nullptr;
  QQuickItem *fileMenuButton =
      window ? findVisualItem(window->contentItem(),
                              QStringLiteral("fileMenuButton"))
             : nullptr;
  QQuickItem *canvas = window ? findVisualItem(window->contentItem(),
                                               QStringLiteral("networkCanvas"))
                              : nullptr;
  QQuickItem *resultsDock =
      window
          ? findVisualItem(window->contentItem(), QStringLiteral("resultsDock"))
          : nullptr;
  bool eventsPopoverReady = false;
  bool settingsPopoverReady = false;
  bool fileMenuReady = false;
  if (fileMenuButton)
    QMetaObject::invokeMethod(fileMenuButton, "click");
  QCoreApplication::processEvents();
  QObject *fileMenu =
      window ? window->findChild<QObject *>(QStringLiteral("fileMenu"))
             : nullptr;
  QObject *importGridMenuItem =
      fileMenu
          ? fileMenu->findChild<QObject *>(QStringLiteral("importGridMenuItem"))
          : nullptr;
  QObject *importCppMenuItem =
      fileMenu ? fileMenu->findChild<QObject *>(
                     QStringLiteral("importDpsimCppMenuItem"))
               : nullptr;
  QObject *exportCimMenuItem =
      fileMenu
          ? fileMenu->findChild<QObject *>(QStringLiteral("exportCimMenuItem"))
          : nullptr;
  const bool simulationMenuRemoved =
      !window ||
      (!findVisualItem(window->contentItem(),
                       QStringLiteral("simulationMenuButton")) &&
       !window->findChild<QObject *>(QStringLiteral("simulationMenu")));
  fileMenuReady = fileMenu && fileMenu->property("visible").toBool() &&
                  importGridMenuItem && importCppMenuItem &&
                  exportCimMenuItem && simulationMenuRemoved && canvas &&
                  canvas->isVisible();
  if (eventsButton)
    QMetaObject::invokeMethod(eventsButton, "click");
  QCoreApplication::processEvents();
  QObject *eventsPopup =
      window ? window->findChild<QObject *>(QStringLiteral("eventsPopup"))
             : nullptr;
  eventsPopoverReady =
      eventsPopup && eventsPopup->property("visible").toBool() && canvas &&
      canvas->isVisible() && resultsDock && resultsDock->isVisible();
  if (settingsButton)
    QMetaObject::invokeMethod(settingsButton, "click");
  QCoreApplication::processEvents();
  QObject *settingsPopup =
      window ? window->findChild<QObject *>(QStringLiteral("settingsPopup"))
             : nullptr;
  settingsPopoverReady =
      settingsPopup && settingsPopup->property("visible").toBool() && canvas &&
      canvas->isVisible() && resultsDock && resultsDock->isVisible();
  auto timingControlsVisible = [window]() {
    QQuickItem *timeStep =
        window ? findVisualItem(window->contentItem(),
                                QStringLiteral("simulationTimeStepInput"))
               : nullptr;
    QQuickItem *duration =
        window ? findVisualItem(window->contentItem(),
                                QStringLiteral("simulationDurationInput"))
               : nullptr;
    return timeStep && duration && timeStep->isVisible() &&
           duration->isVisible();
  };
  const bool ieee9TimingControlsReady = timingControlsVisible();
  QQuickItem *timeStepEditor =
      window ? findVisualItem(window->contentItem(),
                              QStringLiteral("simulationTimeStepInput"))
             : nullptr;
  if (timeStepEditor && controller.configuration()
                                .value(QStringLiteral("timeStepSeconds"))
                                .toDouble() <= 0.0)
    controller.setConfigurationValue(QStringLiteral("timeStepSeconds"),
                                     0.00005);
  QCoreApplication::processEvents();
  const double originalTimeStep =
      timeStepEditor ? timeStepEditor->property("text").toString().toDouble()
                     : 0.0;
  const double configuredTimeStepSeconds =
      controller.configuration()
          .value(QStringLiteral("timeStepSeconds"))
          .toDouble();
  const bool timeStepUsesMicroseconds =
      timeStepEditor &&
      std::abs(originalTimeStep - configuredTimeStepSeconds * 1e6) < 1e-9 &&
      std::abs(originalTimeStep - 50.0) < 1e-9;
  bool mainWindowActivated = false;
  bool configurationTextChangedBeforeCancel = false;
  if (timeStepEditor) {
    if (window) {
      window->requestActivate();
      mainWindowActivated = QTest::qWaitForWindowActive(window, 1000);
    }
    timeStepEditor->forceActiveFocus();
    QCoreApplication::processEvents();
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_0);
    QTest::keyClick(window, Qt::Key_Period);
    QTest::keyClick(window, Qt::Key_1);
    QCoreApplication::processEvents();
    configurationTextChangedBeforeCancel =
        std::abs(timeStepEditor->property("text").toString().toDouble() -
                 originalTimeStep) > 1e-12;
    QTest::keyClick(window, Qt::Key_Escape);
    QCoreApplication::processEvents();
  }
  const bool configurationEscapeCancels =
      timeStepEditor && mainWindowActivated && timeStepUsesMicroseconds &&
      configurationTextChangedBeforeCancel &&
      std::abs(controller.configuration()
                   .value(QStringLiteral("timeStepSeconds"))
                   .toDouble() -
               configuredTimeStepSeconds) < 1e-15 &&
      std::abs(timeStepEditor->property("text").toString().toDouble() -
               originalTimeStep) < 1e-15;
  const QString configurationEscapeReport =
      configurationEscapeCancels
          ? QStringLiteral("passed")
          : QStringLiteral("failed(active=%1,focus=%2,changed=%3,usesUs=%4,"
                           "text=%5→%6,config=%7→%8)")
                .arg(mainWindowActivated)
                .arg(QGuiApplication::focusObject()
                         ? QGuiApplication::focusObject()
                               ->metaObject()
                               ->className()
                         : "none")
                .arg(configurationTextChangedBeforeCancel)
                .arg(timeStepUsesMicroseconds)
                .arg(originalTimeStep, 0, 'g', 12)
                .arg(timeStepEditor
                         ? timeStepEditor->property("text").toString()
                         : QStringLiteral("<no-editor>"))
                .arg(configuredTimeStepSeconds, 0, 'g', 12)
                .arg(controller.configuration()
                         .value(QStringLiteral("timeStepSeconds"))
                         .toDouble(),
                     0, 'g', 12);
  controller.setSymbolStyle(QStringLiteral("Rectangle"));
  controller.setTemplateId(QStringLiteral("ieee9-pf"));
  QCoreApplication::processEvents();
  QQuickItem *busBlock = window
                             ? findVisualItem(window->contentItem(),
                                              QStringLiteral("networkBus-BUS1"))
                             : nullptr;
  QQuickItem *busLabel =
      window ? findVisualItem(window->contentItem(),
                              QStringLiteral("networkBusLabel-BUS1"))
             : nullptr;
  const double originalFontScale = controller.canvasFontScale();
  const double originalBlockScale = controller.blockSizeScale();
  const double testFontScale = originalFontScale < 1.25 ? 1.4 : 0.8;
  const double testBlockScale = originalBlockScale < 1.25 ? 1.4 : 0.8;
  const double originalBusWidth = busBlock ? busBlock->width() : 0.0;
  const int originalBusFontPixels =
      busLabel ? busLabel->property("font").value<QFont>().pixelSize() : 0;
  controller.setCanvasFontScale(testFontScale);
  controller.setBlockSizeScale(testBlockScale);
  QCoreApplication::processEvents();
  const int updatedBusFontPixels =
      busLabel ? busLabel->property("font").value<QFont>().pixelSize() : 0;
  const bool canvasAppearanceApplied =
      busBlock && busLabel &&
      std::abs(busBlock->width() - 76.0 * testBlockScale) < 0.1 &&
      std::abs(originalBusWidth - busBlock->width()) > 0.1 &&
      updatedBusFontPixels > 0 && updatedBusFontPixels != originalBusFontPixels;
  controller.setCanvasFontScale(originalFontScale);
  controller.setBlockSizeScale(originalBlockScale);
  controller.setSymbolStyle(originalCanvasTestSymbolStyle);
  controller.setTemplateId(QStringLiteral("slack-piline-load"));
  QCoreApplication::processEvents();
  const bool editableNetworkTimingControlsReady = timingControlsVisible();
  QQuickItem *editableSourceBus =
      window ? findVisualItem(window->contentItem(),
                              QStringLiteral("editableCaseSourceBus"))
             : nullptr;
  QQuickItem *editableSourceVoltage =
      window ? findVisualItem(window->contentItem(),
                              QStringLiteral("editableCaseSourceVoltage"))
             : nullptr;
  const bool editableNetworkCaseControlsReady =
      editableSourceBus && editableSourceBus->isVisible() &&
      editableSourceVoltage && editableSourceVoltage->isVisible();
  const QVariant originalSelectionId =
      window ? window->property("selectedComponentId") : QVariant{};
  const QVariant originalSelectionKind =
      window ? window->property("selectedComponentKind") : QVariant{};
  const auto componentValue = [](const QVariantMap &configuration,
                                 const QString &listKey, const QString &id,
                                 const QString &key) {
    for (const QVariant &entry : configuration.value(listKey).toList()) {
      const QVariantMap component = entry.toMap();
      if (component.value(QStringLiteral("id")).toString() == id)
        return component.value(key).toDouble();
    }
    return std::numeric_limits<double>::quiet_NaN();
  };
  const QVariantMap editableNetworkBefore = controller.configuration();
  const QVariantList editableLoads =
      editableNetworkBefore.value(QStringLiteral("loads")).toList();
  const QVariantList editableLines =
      editableNetworkBefore.value(QStringLiteral("lines")).toList();
  const QVariantMap editableLoad =
      editableLoads.isEmpty() ? QVariantMap{} : editableLoads.first().toMap();
  const QVariantMap editableLine =
      editableLines.isEmpty() ? QVariantMap{} : editableLines.first().toMap();
  bool editableComponentParameterWriteback = false;
  if (window && !editableLoad.isEmpty() && !editableLine.isEmpty()) {
    const QString loadId = editableLoad.value(QStringLiteral("id")).toString();
    const QString lineId = editableLine.value(QStringLiteral("id")).toString();
    const double originalLoadPower =
        editableNetworkBefore.value(QStringLiteral("loadActiveKw")).toDouble();
    const double originalLineResistance =
        editableNetworkBefore.value(QStringLiteral("lineResistance"))
            .toDouble();

    window->setProperty("selectedComponentId", loadId);
    window->setProperty("selectedComponentKind", QStringLiteral("load"));
    QCoreApplication::processEvents();
    QQuickItem *loadPowerEditor =
        findVisualItem(window->contentItem(),
                       QStringLiteral("editableParameter_activePowerKw"));
    bool loadWriteback = false;
    if (loadPowerEditor) {
      loadPowerEditor->setProperty("text", QStringLiteral("125"));
      QMetaObject::invokeMethod(loadPowerEditor, "editingFinished");
      QCoreApplication::processEvents();
      loadWriteback = std::abs(componentValue(controller.configuration(),
                                              QStringLiteral("loads"), loadId,
                                              QStringLiteral("activePowerKw")) -
                               125.0) < 1e-12;
      controller.setComponentValue(QStringLiteral("load"), loadId,
                                   QStringLiteral("activePowerKw"),
                                   originalLoadPower);
    }

    window->setProperty("selectedComponentId", lineId);
    window->setProperty("selectedComponentKind", QStringLiteral("line"));
    QCoreApplication::processEvents();
    QQuickItem *lineResistanceEditor =
        findVisualItem(window->contentItem(),
                       QStringLiteral("editableParameter_resistanceOhm"));
    bool lineWriteback = false;
    if (lineResistanceEditor) {
      lineResistanceEditor->setProperty("text", QStringLiteral("0.08"));
      QMetaObject::invokeMethod(lineResistanceEditor, "editingFinished");
      QCoreApplication::processEvents();
      lineWriteback = std::abs(componentValue(controller.configuration(),
                                              QStringLiteral("lines"), lineId,
                                              QStringLiteral("resistanceOhm")) -
                               0.08) < 1e-12;
      controller.setComponentValue(QStringLiteral("line"), lineId,
                                   QStringLiteral("resistanceOhm"),
                                   originalLineResistance);
    }
    editableComponentParameterWriteback = loadWriteback && lineWriteback;
  }
  if (window) {
    window->setProperty("selectedComponentId", originalSelectionId);
    window->setProperty("selectedComponentKind", originalSelectionKind);
  }
  controller.setTemplateId(QStringLiteral("emt3-canvas"));
  QTest::qWait(180);
  controller.setTemplateId(QStringLiteral("hvdc-transmission"));
  QCoreApplication::processEvents();
  QObject *networkDocumentState =
      root->property("networkDocumentStateOwner").value<QObject *>();
  const QVariantList projectedHvdcBuses =
      networkDocumentState
          ? networkDocumentState->property("diagramBusesSnapshot").toList()
          : QVariantList{};
  const QVariantList projectedHvdcComponents =
      networkDocumentState
          ? networkDocumentState->property("componentBlocksSnapshot").toList()
          : QVariantList{};
  int projectedDcBuses = 0, projectedConverters = 0, projectedDcLines = 0;
  for (const QVariant &value : projectedHvdcBuses)
    projectedDcBuses +=
        value.toMap().value(QStringLiteral("domain")) == QStringLiteral("DC");
  for (const QVariant &value : projectedHvdcComponents) {
    const QVariantMap component = value.toMap();
    if (component.value(QStringLiteral("kind")) ==
            QStringLiteral("converter") &&
        component.value(QStringLiteral("terminalCount")).toInt() == 3 &&
        component.value(QStringLiteral("connections")).toList().size() == 3)
      ++projectedConverters;
    if (component.value(QStringLiteral("domain")) == QStringLiteral("DC") &&
        component.value(QStringLiteral("kind")) == QStringLiteral("dc-line"))
      ++projectedDcLines;
  }
  const bool hvdcCanvasProjectionReady =
      projectedHvdcBuses.size() == 9 && projectedDcBuses == 4 &&
      projectedConverters == 2 && projectedDcLines == 2;
  controller.setTemplateId(QStringLiteral("emt3-canvas"));
  QCoreApplication::processEvents();
  const bool blankEmtTimingControlsReady = timingControlsVisible();
  bool starterSimulationReady = false;
  QString starterFailure;
  controller.createStarterModel();
  QVariantMap starterConfiguration = controller.configuration();
  QVariantList configuredStarterComponents =
      starterConfiguration.value(QStringLiteral("emt3Components")).toList();
  if (!configuredStarterComponents.isEmpty()) {
    QVariantMap source = configuredStarterComponents.first().toMap();
    source.insert(QStringLiteral("kind"), QStringLiteral("voltage-source"));
    source.insert(QStringLiteral("title"), QStringLiteral("Voltage source"));
    configuredStarterComponents[0] = source;
    starterConfiguration.insert(QStringLiteral("emt3Components"),
                                configuredStarterComponents);
  }
  const QVariantMap starterGenerated =
      DpsimEmt3CaseGenerator::generate(starterConfiguration);
  if (starterGenerated.value(QStringLiteral("errors"))
          .toStringList()
          .isEmpty()) {
    QVariantMap runnableStarter = starterConfiguration;
    runnableStarter.insert(QStringLiteral("_generatedCppSource"),
                           starterGenerated.value(QStringLiteral("source")));
    try {
      const QVariantMap starterResult = DpsimSimulationAdapter{}.run(
          QStringLiteral("EMT"), QStringLiteral("emt3-canvas"), runnableStarter,
          std::make_shared<std::atomic_bool>(false));
      const QVariantList starterRawSources =
          starterResult.value(QStringLiteral("rawDataSources")).toList();
      const bool retainedStarterCsv =
          !starterRawSources.isEmpty() &&
          std::all_of(
              starterRawSources.cbegin(), starterRawSources.cend(),
              [](const QVariant &source) {
                const QVariantMap dataSource = source.toMap();
                return QFileInfo::exists(
                           dataSource.value(QStringLiteral("path"))
                               .toString()) &&
                       dataSource.value(QStringLiteral("sampleCount")).toInt() >
                           1;
              }) &&
          starterResult.value(QStringLiteral("rawSampleCount")).toInt() >=
              starterResult.value(QStringLiteral("sampleCount")).toInt();
      starterSimulationReady =
          starterResult.value(QStringLiteral("sampleCount")).toInt() > 1 &&
          !starterResult.value(QStringLiteral("plotSeries"))
               .toList()
               .isEmpty() &&
          retainedStarterCsv;
    } catch (const std::exception &error) {
      starterFailure = QString::fromUtf8(error.what());
    }
  } else {
    starterFailure = starterGenerated.value(QStringLiteral("errors"))
                         .toStringList()
                         .join(QLatin1Char('\n'));
  }
  const QVariantList starterComponents =
      starterConfiguration.value(QStringLiteral("emt3Components")).toList();
  const bool starterModelReady =
      starterConfiguration.value(QStringLiteral("buses")).toList().size() ==
          2 &&
      starterComponents.size() == 3 &&
      starterComponents[0].toMap().value(QStringLiteral("title")).toString() ==
          QStringLiteral("Voltage source");
  const auto editTextAndEscape = [](QQuickWindow *targetWindow,
                                    QQuickItem *editor,
                                    const QString &replacement) {
    if (!editor || !targetWindow)
      return false;
    editor->forceActiveFocus();
    QCoreApplication::processEvents();
    QTest::keyClick(targetWindow, Qt::Key_A, Qt::ControlModifier);
    for (const QChar character : replacement) {
      if (character.isDigit()) {
        QTest::keyClick(targetWindow, static_cast<Qt::Key>(
                                          Qt::Key_0 + character.digitValue()));
      } else if (character.isLetter()) {
        const int offset = character.toLower().unicode() - 'a';
        QTest::keyClick(targetWindow, static_cast<Qt::Key>(Qt::Key_A + offset),
                        character.isUpper() ? Qt::ShiftModifier
                                            : Qt::NoModifier);
      } else if (character == QLatin1Char(' ')) {
        QTest::keyClick(targetWindow, Qt::Key_Space);
      } else if (character == QLatin1Char('.')) {
        QTest::keyClick(targetWindow, Qt::Key_Period);
      } else if (character == QLatin1Char(',')) {
        QTest::keyClick(targetWindow, Qt::Key_Comma);
      }
    }
    QCoreApplication::processEvents();
    const bool edited = editor->property("text").toString() == replacement;
    QTest::keyClick(targetWindow, Qt::Key_Escape);
    QCoreApplication::processEvents();
    return edited;
  };
  const auto editTextAndEnter = [](QQuickWindow *targetWindow,
                                   QQuickItem *editor,
                                   const QString &replacement) {
    if (!editor || !targetWindow)
      return false;
    editor->forceActiveFocus();
    QCoreApplication::processEvents();
    QTest::keyClick(targetWindow, Qt::Key_A, Qt::ControlModifier);
    for (const QChar character : replacement) {
      if (character.isDigit())
        QTest::keyClick(targetWindow, static_cast<Qt::Key>(
                                          Qt::Key_0 + character.digitValue()));
      else if (character == QLatin1Char('.'))
        QTest::keyClick(targetWindow, Qt::Key_Period);
      else if (character == QLatin1Char(','))
        QTest::keyClick(targetWindow, Qt::Key_Comma);
    }
    QCoreApplication::processEvents();
    const bool edited = editor->property("text").toString() == replacement;
    QTest::keyClick(targetWindow, Qt::Key_Return);
    QCoreApplication::processEvents();
    return edited;
  };
  const auto editTextWithoutFinishing = [](QQuickWindow *targetWindow,
                                           QQuickItem *editor,
                                           const QString &replacement) {
    if (!editor || !targetWindow)
      return false;
    editor->forceActiveFocus();
    QCoreApplication::processEvents();
    QTest::keyClick(targetWindow, Qt::Key_A, Qt::ControlModifier);
    for (const QChar character : replacement) {
      if (character.isDigit())
        QTest::keyClick(targetWindow, static_cast<Qt::Key>(
                                          Qt::Key_0 + character.digitValue()));
      else if (character == QLatin1Char('.'))
        QTest::keyClick(targetWindow, Qt::Key_Period);
      else if (character == QLatin1Char(','))
        QTest::keyClick(targetWindow, Qt::Key_Comma);
    }
    QCoreApplication::processEvents();
    return editor->property("text").toString() == replacement;
  };
  QQuickItem *frequencyEditor =
      window ? findVisualItem(window->contentItem(),
                              QStringLiteral("canvasFrequencyInput"))
             : nullptr;
  const double initialFrequency = controller.configuration()
                                      .value(QStringLiteral("frequencyHz"))
                                      .toDouble();
  const bool propertyFieldWasEdited =
      editTextAndEscape(window, frequencyEditor, QStringLiteral("60"));
  const bool propertyEscapeCancels =
      frequencyEditor && propertyFieldWasEdited &&
      std::abs(controller.configuration()
                   .value(QStringLiteral("frequencyHz"))
                   .toDouble() -
               initialFrequency) < 1e-12 &&
      std::abs(frequencyEditor->property("text").toString().toDouble() -
               initialFrequency) < 1e-12;

  // Exercise an event in the same 1 s window the toolbar presents on normal
  // editable canvas runs, including the reported midpoint of 0.5 s.
  controller.setConfigurationValue(QStringLiteral("simulationTimeSeconds"),
                                   1.0);
  const int loadStepEventIndex =
      controller.addCanvasEvent(QStringLiteral("load-step"));
  QObject *starterEventsPopup =
      window ? window->findChild<QObject *>(QStringLiteral("eventsPopup"))
             : nullptr;
  if (eventsButton && starterEventsPopup &&
      !starterEventsPopup->property("visible").toBool())
    QMetaObject::invokeMethod(eventsButton, "click");
  QCoreApplication::processEvents();
  QQuickItem *eventTimeEditor =
      window ? findVisualItem(window->contentItem(),
                              QStringLiteral("canvasEventTime_0"))
             : nullptr;
  QQuickItem *eventValueEditor =
      window ? findVisualItem(window->contentItem(),
                              QStringLiteral("canvasEventValue_0"))
             : nullptr;
  const QVariantList starterEvents =
      controller.configuration().value(QStringLiteral("events")).toList();
  const QVariantMap initialLoadStep =
      starterEvents.isEmpty() ? QVariantMap{} : starterEvents.first().toMap();
  const double initialEventTime =
      initialLoadStep.value(QStringLiteral("timeSeconds")).toDouble();
  const double initialEventValue =
      initialLoadStep.value(QStringLiteral("value")).toDouble();
  const QString initialEventValueText =
      eventValueEditor ? eventValueEditor->property("text").toString()
                       : QString{};
  const double eventDuration =
      controller.configuration()
          .value(QStringLiteral("simulationTimeSeconds"))
          .toDouble();
  const bool zeroEventTimeWasEntered =
      loadStepEventIndex == 0 &&
      editTextAndEnter(window, eventTimeEditor, QStringLiteral("0"));
  eventTimeEditor = window ? findVisualItem(window->contentItem(),
                                            QStringLiteral("canvasEventTime_0"))
                           : nullptr;
  const bool endEventTimeWasEntered =
      loadStepEventIndex == 0 &&
      editTextAndEnter(window, eventTimeEditor,
                       QString::number(eventDuration, 'g', 9));
  eventTimeEditor = window ? findVisualItem(window->contentItem(),
                                            QStringLiteral("canvasEventTime_0"))
                           : nullptr;
  const QVariantList eventsAfterInvalidTimes =
      controller.configuration().value(QStringLiteral("events")).toList();
  const QVariantMap loadStepAfterInvalidTimes =
      eventsAfterInvalidTimes.isEmpty()
          ? QVariantMap{}
          : eventsAfterInvalidTimes.first().toMap();
  const bool invalidEventTimesRejected =
      zeroEventTimeWasEntered && endEventTimeWasEntered && eventTimeEditor &&
      std::abs(loadStepAfterInvalidTimes.value(QStringLiteral("timeSeconds"))
                   .toDouble() -
               initialEventTime) < 1e-15 &&
      std::abs(eventTimeEditor->property("text").toString().toDouble() -
               initialEventTime) < 1e-15;
  const bool midRunEventTimeWasEntered =
      loadStepEventIndex == 0 &&
      editTextAndEnter(window, eventTimeEditor, QStringLiteral("0.5"));
  const QString midRunEventTimeFieldText =
      eventTimeEditor ? eventTimeEditor->property("text").toString()
                      : QStringLiteral("<missing>");
  eventTimeEditor = window ? findVisualItem(window->contentItem(),
                                            QStringLiteral("canvasEventTime_0"))
                           : nullptr;
  const QVariantList eventsAfterMidRunTime =
      controller.configuration().value(QStringLiteral("events")).toList();
  const QVariantMap midRunEvent = eventsAfterMidRunTime.isEmpty()
                                      ? QVariantMap{}
                                      : eventsAfterMidRunTime.first().toMap();
  const bool midRunEventTimeAccepted =
      midRunEventTimeWasEntered &&
      std::abs(midRunEvent.value(QStringLiteral("timeSeconds")).toDouble() -
               0.5) < 1e-12 &&
      eventTimeEditor &&
      std::abs(eventTimeEditor->property("text").toString().toDouble() - 0.5) <
          1e-12;
  const bool commaEventTimeWasEntered =
      loadStepEventIndex == 0 &&
      editTextAndEnter(window, eventTimeEditor, QStringLiteral("0,5"));
  const QVariantList eventsAfterCommaTime =
      controller.configuration().value(QStringLiteral("events")).toList();
  const QVariantMap commaTimeEvent = eventsAfterCommaTime.isEmpty()
                                         ? QVariantMap{}
                                         : eventsAfterCommaTime.first().toMap();
  const bool commaEventTimeAccepted =
      commaEventTimeWasEntered &&
      std::abs(commaTimeEvent.value(QStringLiteral("timeSeconds")).toDouble() -
               0.5) < 1e-12;
  eventTimeEditor = window ? findVisualItem(window->contentItem(),
                                            QStringLiteral("canvasEventTime_0"))
                           : nullptr;
  const bool pendingTimeWasEntered =
      editTextWithoutFinishing(window, eventTimeEditor, QStringLiteral("0.6"));
  const QVariantMap pendingTimeDrafts =
      scheduledEventsState
          ? scheduledEventsState->property("pendingEventTimes").toMap()
          : QVariantMap{};
  const bool pendingTimeDraftWasStored =
      pendingTimeDrafts.value(QStringLiteral("0")).toString() ==
      QStringLiteral("0.6");
  const bool dotSetpointWasEntered =
      loadStepEventIndex == 0 &&
      editTextAndEnter(window, eventValueEditor, QStringLiteral("1234.5"));
  const QVariantList eventsAfterDotSetpoint =
      controller.configuration().value(QStringLiteral("events")).toList();
  const QVariantMap dotSetpointEvent = eventsAfterDotSetpoint.isEmpty()
                                           ? QVariantMap{}
                                           : eventsAfterDotSetpoint.first().toMap();
  controller.updateCanvasEvent(loadStepEventIndex, QStringLiteral("value"),
                                initialEventValue);
  QCoreApplication::processEvents();
  eventValueEditor = window ? findVisualItem(window->contentItem(),
                                             QStringLiteral("canvasEventValue_0"))
                            : nullptr;
  const bool commaSetpointWasEntered =
      loadStepEventIndex == 0 &&
      editTextAndEnter(window, eventValueEditor, QStringLiteral("1234,5"));
  const QVariantList eventsAfterSetpointEdit =
      controller.configuration().value(QStringLiteral("events")).toList();
  const QVariantMap loadStepAfterSetpointEdit =
      eventsAfterSetpointEdit.isEmpty()
          ? QVariantMap{}
          : eventsAfterSetpointEdit.first().toMap();
  const bool eventTimeSurvivesSetpointEdit =
      pendingTimeWasEntered && dotSetpointWasEntered &&
      pendingTimeDraftWasStored && commaSetpointWasEntered &&
      std::abs(dotSetpointEvent.value(QStringLiteral("timeSeconds")).toDouble() -
               0.6) < 1e-12 &&
      std::abs(loadStepAfterSetpointEdit
                   .value(QStringLiteral("timeSeconds"))
                   .toDouble() -
               0.6) < 1e-12 &&
      std::abs(dotSetpointEvent.value(QStringLiteral("value")).toDouble() -
               loadStepAfterSetpointEdit.value(QStringLiteral("value"))
                   .toDouble()) < 1e-9 &&
      std::abs(loadStepAfterSetpointEdit.value(QStringLiteral("value"))
                   .toDouble() -
               initialEventValue) > 1e-9;
  controller.updateCanvasEvent(loadStepEventIndex, QStringLiteral("timeSeconds"),
                                0.5);
  controller.updateCanvasEvent(loadStepEventIndex, QStringLiteral("value"),
                                initialEventValue);
  controller.flushCanvasEventEdits();
  QCoreApplication::processEvents();
  eventTimeEditor = window ? findVisualItem(window->contentItem(),
                                            QStringLiteral("canvasEventTime_0"))
                           : nullptr;
  eventValueEditor = window ? findVisualItem(window->contentItem(),
                                             QStringLiteral("canvasEventValue_0"))
                            : nullptr;
  const bool eventTimeWasEdited =
      loadStepEventIndex == 0 &&
      editTextAndEscape(window, eventTimeEditor, QStringLiteral("0.012"));
  const QVariantMap pendingTimeAfterEscape =
      scheduledEventsState
          ? scheduledEventsState->property("pendingEventTimes").toMap()
          : QVariantMap{};
  const bool eventTimePendingWasCleared =
      !pendingTimeAfterEscape.contains(QStringLiteral("0"));
  const bool eventValueWasEdited =
      loadStepEventIndex == 0 &&
      editTextAndEscape(window, eventValueEditor, QStringLiteral("1234"));
  const QVariantList eventsAfterCancel =
      controller.configuration().value(QStringLiteral("events")).toList();
  const QVariantMap restoredLoadStep = eventsAfterCancel.isEmpty()
                                           ? QVariantMap{}
                                           : eventsAfterCancel.first().toMap();
  const bool eventTimeEscapeCancels =
      eventTimeEditor && eventTimeWasEdited && eventTimePendingWasCleared &&
      std::abs(
          restoredLoadStep.value(QStringLiteral("timeSeconds")).toDouble() -
          0.5) < 1e-15 &&
      std::abs(eventTimeEditor->property("text").toString().toDouble() - 0.5) <
          1e-15;
  const QString eventTimeFieldAfterEscape =
      eventTimeEditor ? eventTimeEditor->property("text").toString()
                      : QStringLiteral("<missing>");
  const bool eventValueEscapeCancels =
      eventValueEditor && eventValueWasEdited &&
      std::abs(restoredLoadStep.value(QStringLiteral("value")).toDouble() -
               initialEventValue) < 1e-9 &&
      eventValueEditor->property("text").toString() == initialEventValueText;
  if (window) {
    window->setProperty("parameterTableExpanded", true);
    window->setProperty("parameterTableTabIndex", 0);
    QCoreApplication::processEvents();
  }
  const auto findActiveParameterWindow = [window]() -> QQuickWindow * {
    if (!window)
      return nullptr;
    for (QQuickWindow *candidate : window->findChildren<QQuickWindow *>(
             QStringLiteral("parameterTableDock"), Qt::FindChildrenRecursively))
      if (candidate->isVisible())
        return candidate;
    return nullptr;
  };
  QPointer<QQuickWindow> parameterWindow = findActiveParameterWindow();
  QObject *parameterRows =
      parameterWindow ? parameterWindow->findChild<QObject *>(
                            QStringLiteral("parameterTableRowsRepeater"))
                      : nullptr;
  const bool parameterTableBusTabReady =
      parameterWindow && parameterWindow->isVisible() &&
      parameterWindow->width() >= 600 && parameterWindow->height() >= 500 &&
      parameterRows && parameterRows->property("count").toInt() == 2;
  if (window)
    window->setProperty("parameterTableTabIndex", 2);
  QCoreApplication::processEvents();
  const bool parameterTableLineTabReady =
      parameterRows && parameterRows->property("count").toInt() == 1;
  QVariantList libraryEntries = controller.networkLibraryEntries();
  bool libraryHasIeee39 = false;
  bool libraryHasIeee118 = false;
  bool libraryHasHvdcMmc = false;
  bool libraryHasHvdcBuiltin = false;
  bool templatesHaveHvdcMmc = false;
  bool templatesHaveHvdcBuiltin = false;
  for (const QVariant &value : controller.templates()) {
    templatesHaveHvdcMmc =
        templatesHaveHvdcMmc ||
        value.toMap().value(QStringLiteral("id")) ==
            QStringLiteral("cpp-EMT_SSN_MMC_Matlab_P2P_HotStart");
    templatesHaveHvdcBuiltin =
        templatesHaveHvdcBuiltin || value.toMap().value(QStringLiteral("id")) ==
                                        QStringLiteral("hvdc-transmission");
  }
  for (const QVariant &value : std::as_const(libraryEntries)) {
    const QVariantMap entry = value.toMap();
    const QStringList ieee39Modes =
        entry.value(QStringLiteral("availableModes")).toStringList();
    libraryHasIeee39 = libraryHasIeee39 ||
                       (entry.value(QStringLiteral("templateId")).toString() ==
                            QStringLiteral("ieee39") &&
                        ieee39Modes.contains(QStringLiteral("PF")) &&
                        ieee39Modes.contains(QStringLiteral("DP")) &&
                        ieee39Modes.contains(QStringLiteral("EMT")));
    libraryHasIeee118 =
        libraryHasIeee118 ||
        (entry.value(QStringLiteral("templateId")).toString() ==
             QStringLiteral("ieee118") &&
         entry.value(QStringLiteral("busCount")).toInt() == 118);
    if (entry.value(QStringLiteral("templateId")).toString() ==
        QStringLiteral("cpp-EMT_SSN_MMC_Matlab_P2P_HotStart")) {
      const QStringList modes =
          entry.value(QStringLiteral("availableModes")).toStringList();
      libraryHasHvdcMmc =
          entry.value(QStringLiteral("name")).toString() ==
              QStringLiteral("HVDC transmission line · C++ reference") &&
          entry.value(QStringLiteral("busCount")).toInt() == 16 &&
          entry.value(QStringLiteral("componentCount")).toInt() == 22 &&
          modes == QStringList{QStringLiteral("EMT")} &&
          !entry.value(QStringLiteral("previewBuses")).toList().isEmpty() &&
          !entry.value(QStringLiteral("previewLines")).toList().isEmpty();
    }
    if (entry.value(QStringLiteral("templateId")).toString() ==
        QStringLiteral("hvdc-transmission")) {
      const QStringList modes =
          entry.value(QStringLiteral("availableModes")).toStringList();
      libraryHasHvdcBuiltin =
          entry.value(QStringLiteral("name")).toString() ==
              QStringLiteral("HVDC transmission line") &&
          modes == QStringList{QStringLiteral("PF"), QStringLiteral("SP"),
                               QStringLiteral("DP"), QStringLiteral("EMT")} &&
          entry.value(QStringLiteral("busCount")).toInt() == 9 &&
          entry.value(QStringLiteral("previewBuses")).toList().size() == 9 &&
          entry.value(QStringLiteral("previewLines")).toList().size() == 3 &&
          entry.value(QStringLiteral("previewTransformers")).toList().size() ==
              2;
    }
  }
  QObject *networkLibrary =
      window
          ? window->findChild<QObject *>(QStringLiteral("networkLibraryWindow"))
          : nullptr;
  if (networkLibrary)
    QMetaObject::invokeMethod(networkLibrary, "refreshNetworkLibrary");
  QCoreApplication::processEvents();
  bool networkLibrarySearchWorks = false;
  bool networkLibraryModeFilterWorks = false;
  QStringList dynamicExampleIds;
  if (networkLibrary) {
    networkLibrary->setProperty("networkLibraryCategory",
                                QStringLiteral("Examples"));
    networkLibrary->setProperty("networkLibraryModeFilter",
                                QStringLiteral("Any mode"));
    networkLibrary->setProperty("networkLibrarySearch",
                                QStringLiteral("IEEE 118"));
    QVariant searchMatches;
    const bool searchInvoked = QMetaObject::invokeMethod(
        networkLibrary, "filteredNetworkLibraryEntries",
        Q_RETURN_ARG(QVariant, searchMatches));
    const QVariantList searchedEntries = searchMatches.toList();
    networkLibrarySearchWorks =
        searchInvoked && searchedEntries.size() == 1 &&
        searchedEntries.first()
                .toMap()
                .value(QStringLiteral("templateId"))
                .toString() == QStringLiteral("ieee118");
    networkLibrary->setProperty("networkLibrarySearch", QString{});
    networkLibrary->setProperty("networkLibraryModeFilter",
                                QStringLiteral("DP"));
    QVariant modeMatches;
    const bool modeFilterInvoked = QMetaObject::invokeMethod(
        networkLibrary, "filteredNetworkLibraryEntries",
        Q_RETURN_ARG(QVariant, modeMatches));
    const QVariantList dynamicExamples = modeMatches.toList();
    for (const QVariant &value : dynamicExamples)
      dynamicExampleIds.push_back(
          value.toMap().value(QStringLiteral("templateId")).toString());
    networkLibraryModeFilterWorks =
        modeFilterInvoked && !dynamicExamples.isEmpty() &&
        std::all_of(dynamicExamples.cbegin(), dynamicExamples.cend(),
                    [](const QVariant &value) {
                      const QVariantMap entry = value.toMap();
                      return entry.value(QStringLiteral("availableModes"))
                          .toStringList()
                          .contains(QStringLiteral("DP"));
                    });
    networkLibrary->setProperty("networkLibraryModeFilter",
                                QStringLiteral("Any mode"));
  }
  QObject *networkLibraryList = networkLibrary
                                    ? networkLibrary->findChild<QObject *>(
                                          QStringLiteral("networkLibraryList"))
                                    : nullptr;
  const bool networkLibraryDataReady =
      networkLibrary && networkLibraryList &&
      networkLibraryList->property("count").toInt() >= 4 && libraryHasIeee39 &&
      libraryHasIeee118 && networkLibrarySearchWorks &&
      networkLibraryModeFilterWorks && hvdcCanvasProjectionReady &&
      (!templatesHaveHvdcMmc || libraryHasHvdcMmc) &&
      (!templatesHaveHvdcBuiltin || libraryHasHvdcBuiltin);
  QTemporaryDir libraryProjectsDirectory;
  bool myNetworkIndexed = false;
  bool importedNetworkIndexed = false;
  QString networkLibraryPersistenceDetails;
  if (libraryProjectsDirectory.isValid()) {
    GuiController savedLibraryController;
    savedLibraryController.createStarterModel();
    const QString savedLibraryPath =
        libraryProjectsDirectory.filePath(QStringLiteral("starter.sim"));
    const bool starterSaved =
        savedLibraryController.saveCase(QUrl::fromLocalFile(savedLibraryPath));
    for (const QVariant &value :
         savedLibraryController.networkLibraryEntries()) {
      const QVariantMap entry = value.toMap();
      myNetworkIndexed =
          myNetworkIndexed ||
          (entry.value(QStringLiteral("path")).toString() == savedLibraryPath &&
           entry.value(QStringLiteral("category")).toString() ==
               QStringLiteral("My Networks") &&
           entry.value(QStringLiteral("busCount")).toInt() == 2 &&
           entry.value(QStringLiteral("availableModes"))
               .toStringList()
               .contains(QStringLiteral("DP-DC")) &&
           entry.value(QStringLiteral("availableModes"))
               .toStringList()
               .contains(QStringLiteral("EMT-DC")));
    }
    myNetworkIndexed = starterSaved && myNetworkIndexed;
    GuiController importedLibraryController;
    importedLibraryController.loadCimDemo(QStringLiteral("ieee9"));
    const QString importedLibraryPath =
        libraryProjectsDirectory.filePath(QStringLiteral("imported.sim"));
    const bool importedSaved = importedLibraryController.templateId() ==
                                   QStringLiteral("cim-import") &&
                               importedLibraryController.saveCase(
                                   QUrl::fromLocalFile(importedLibraryPath));
    GuiController restoredImportedController;
    const bool importedRestored =
        importedSaved && restoredImportedController.loadCase(
                             QUrl::fromLocalFile(importedLibraryPath));
    for (const QVariant &value :
         restoredImportedController.networkLibraryEntries()) {
      const QVariantMap entry = value.toMap();
      importedNetworkIndexed =
          importedNetworkIndexed ||
          (entry.value(QStringLiteral("path")).toString() ==
               importedLibraryPath &&
           entry.value(QStringLiteral("category")).toString() ==
               QStringLiteral("Imported Networks") &&
           entry.value(QStringLiteral("busCount")).toInt() == 9 &&
           entry.value(QStringLiteral("availableModes"))
               .toStringList()
               .contains(QStringLiteral("DP")) &&
           entry.value(QStringLiteral("availableModes"))
               .toStringList()
               .contains(QStringLiteral("EMT")));
    }
    importedNetworkIndexed = importedRestored && importedNetworkIndexed;
    networkLibraryPersistenceDetails =
        QStringLiteral("starterSaved=%1/myIndexed=%2, importedTemplate=%3/"
                       "saved=%4/restored=%5/indexed=%6")
            .arg(starterSaved)
            .arg(myNetworkIndexed)
            .arg(importedLibraryController.templateId())
            .arg(importedSaved)
            .arg(importedRestored)
            .arg(importedNetworkIndexed);
  }
  const bool networkLibraryPersistenceReady =
      myNetworkIndexed && importedNetworkIndexed;
  controller.createNewModel();
  controller.runSimulation();
  const bool invalidPreflightCompleted =
      GuiQmlTestSupport::waitForSimulationPreflight(&controller);
  const bool invalidEmtCaseRejected =
      invalidPreflightCompleted &&
      controller.errorTitle().contains(QStringLiteral("correction"),
                                       Qt::CaseInsensitive) &&
      !controller.errorDetails().trimmed().isEmpty() &&
      controller.errorDetails().trimmed() != QStringLiteral("std::exception");
  if (QObject *validationDialog =
          engine.rootObjects().first()->findChild<QObject *>(
              QStringLiteral("simulationErrorDialog")))
    QMetaObject::invokeMethod(validationDialog, "close");
  QObject *palette = window ? window->findChild<QObject *>(
                                  QStringLiteral("componentPaletteRepeater"))
                            : nullptr;
  const QVariantList componentCatalog = controller.emt3Components();
  const int catalogCount = componentCatalog.size();
  QSet<QString> primaryPhysicalTypes;
  int primaryCount = 0;
  int primaryDynamicCount = 0;
  int supportedDynamicPaletteCount = 0;
  bool uniquePrimaryPhysicalTypes = true;
  bool registryCoverageReady = true;
  const bool spSsnRegistryReady =
      componentModelForDomain(QStringLiteral("network-injection"),
                              QStringLiteral("SP")) ==
          QStringLiteral("SP::Ph1::SSN::TheveninSource") &&
      componentModelForDomain(QStringLiteral("network-injection"),
                              QStringLiteral("DP")) ==
          QStringLiteral("DP::Ph3::SSN::TheveninSource") &&
      componentModelForDomain(QStringLiteral("network-injection"),
                              QStringLiteral("EMT")) ==
          QStringLiteral("EMT::Ph3::SSN::TheveninSource") &&
      componentModelForDomain(QStringLiteral("voltage-source"),
                              QStringLiteral("SP")) ==
          QStringLiteral("SP::Ph1::SSN::TheveninSource") &&
      componentModelForDomain(QStringLiteral("voltage-source"),
                              QStringLiteral("DP")) ==
          QStringLiteral("DP::Ph3::SSN::TheveninSource") &&
      componentModelForDomain(QStringLiteral("voltage-source"),
                              QStringLiteral("EMT")) ==
          QStringLiteral("EMT::Ph3::SSN::TheveninSource") &&
      componentModelForDomain(QStringLiteral("voltage-source"),
                              QStringLiteral("EMT-DC")) ==
          QStringLiteral("EMT::DC::SSN::TheveninSource") &&
      componentModelForDomain(QStringLiteral("voltage-source"),
                              QStringLiteral("DP-DC")) ==
          QStringLiteral("DP::DC::SSN::TheveninSource") &&
      componentModelForDomain(QStringLiteral("ssn-synchronous-generator"),
                              QStringLiteral("SP")) ==
          QStringLiteral("SP::Ph1::SSN::SynchronGenerator") &&
      componentModelForDomain(QStringLiteral("ssn-synchronous-generator"),
                              QStringLiteral("DP")) ==
          QStringLiteral("DP::Ph3::SSN::SynchronGenerator4Order") &&
      componentModelForDomain(QStringLiteral("ssn-synchronous-generator"),
                              QStringLiteral("EMT")) ==
          QStringLiteral("EMT::Ph3::SSN::SynchronGenerator4Order") &&
      componentModelForDomain(QStringLiteral("ssn-synchronous-generator"),
                              QStringLiteral("EMT-DC"))
          .isEmpty() &&
      componentModelForDomain(QStringLiteral("ssn-synchronous-generator"),
                              QStringLiteral("DP-DC"))
          .isEmpty() &&
      componentModelForDomain(QStringLiteral("ssn-pi-line"),
                              QStringLiteral("SP")) ==
          QStringLiteral("SP::Ph1::SSN::PiLine") &&
      componentModelForDomain(QStringLiteral("capacitor"),
                              QStringLiteral("SP")) ==
          QStringLiteral("SP::Ph1::SSN::Capacitor") &&
      componentModelForDomain(QStringLiteral("inductor"),
                              QStringLiteral("SP")) ==
          QStringLiteral("SP::Ph1::SSN::Inductor") &&
      componentModelForDomain(QStringLiteral("resistor"),
                              QStringLiteral("SP")) ==
          QStringLiteral("SP::Ph1::SSN::Resistor") &&
      componentModelForDomain(QStringLiteral("ssn-impedance-load"),
                              QStringLiteral("SP")) ==
          QStringLiteral("SP::Ph1::SSN::ImpedanceLoad") &&
      componentModelForDomain(QStringLiteral("pq-load"),
                              QStringLiteral("DP")) ==
          QStringLiteral("DP::Ph3::SSN::ImpedanceLoad") &&
      componentModelForDomain(QStringLiteral("rx-load"),
                              QStringLiteral("EMT")) ==
          QStringLiteral("EMT::Ph3::SSN::ImpedanceLoad") &&
      componentModelForDomain(QStringLiteral("ssn-gfl"),
                              QStringLiteral("SP")) ==
          QStringLiteral("SP::Ph1::SSN::PQInjection") &&
      componentModelForDomain(QStringLiteral("ssn-gfm"),
                              QStringLiteral("SP")) ==
          QStringLiteral("SP::Ph1::SSN::PQInjection");
  for (const QVariant &entry : componentCatalog) {
    const QVariantMap descriptor = entry.toMap();
    const QString dpSsnModel =
        descriptor.value(QStringLiteral("dpSsnModel")).toString();
    const QString emtSsnModel =
        descriptor.value(QStringLiteral("emtSsnModel")).toString();
    const QString kind = descriptor.value(QStringLiteral("kind")).toString();
    const bool primaryPalette =
        descriptor.value(QStringLiteral("primaryPalette")).toBool();
    const bool physicalPaletteEntry = primaryPalette ||
                                      kind == QStringLiteral("pq-load") ||
                                      kind == QStringLiteral("rx-load");
    const bool dynamicPaletteEntry =
        !dpSsnModel.isEmpty() && !emtSsnModel.isEmpty() &&
        descriptor.value(QStringLiteral("initiallyRunnable")).toBool();
    if (dynamicPaletteEntry && physicalPaletteEntry)
      ++supportedDynamicPaletteCount;
    registryCoverageReady =
        registryCoverageReady &&
        (dpSsnModel.isEmpty() ||
         dpSsnModel.startsWith(QStringLiteral("DP::Ph3::SSN::")) ||
         (descriptor.value(QStringLiteral("kind")).toString() ==
              QStringLiteral("vsi-state-space") &&
          dpSsnModel ==
              QStringLiteral("DP::Ph3::AvVoltSourceInverterStateSpace")));
    if (!primaryPalette)
      continue;
    ++primaryCount;
    if (dynamicPaletteEntry) {
      ++primaryDynamicCount;
      const QString physicalType =
          descriptor.value(QStringLiteral("physicalType")).toString();
      if (physicalType.isEmpty() || primaryPhysicalTypes.contains(physicalType))
        uniquePrimaryPhysicalTypes = false;
      primaryPhysicalTypes.insert(physicalType);
    }
    registryCoverageReady =
        registryCoverageReady &&
        !descriptor.value(QStringLiteral("paletteGroup")).toString().isEmpty();
  }
  const QVariantList defaultPaletteComponents =
      palettePanel->property("visiblePaletteComponents").toList();
  const int defaultPaletteCount =
      palette ? palette->property("count").toInt() : 0;
  const int dcPaletteCount = static_cast<int>(std::count_if(
      defaultPaletteComponents.cbegin(), defaultPaletteComponents.cend(),
      [](const QVariant &entry) {
        return entry.toMap().value(QStringLiteral("dcPaletteEntry")).toBool();
      }));
  QVariant passivesGroupCollapsed;
  const bool passivesGroupStateInvoked = QMetaObject::invokeMethod(
      palettePanel, "paletteGroupCollapsed",
      Q_RETURN_ARG(QVariant, passivesGroupCollapsed),
      Q_ARG(QVariant, QVariant(QStringLiteral("Passives"))));
  QSet<QString> defaultPaletteGroups;
  for (const QVariant &entry : defaultPaletteComponents) {
    const QString group =
        entry.toMap().value(QStringLiteral("group")).toString();
    if (!group.isEmpty())
      defaultPaletteGroups.insert(group);
  }
  const bool physicalPaletteReady =
      palette && canvas && primaryDynamicCount > 0 &&
      uniquePrimaryPhysicalTypes && registryCoverageReady &&
      spSsnRegistryReady &&
      defaultPaletteCount ==
          supportedDynamicPaletteCount + dcPaletteCount + 1 &&
      passivesGroupStateInvoked && !passivesGroupCollapsed.toBool() &&
      !defaultPaletteGroups.contains(QStringLiteral("SSN")) &&
      defaultPaletteGroups.contains(QStringLiteral("Passives")) &&
      defaultPaletteGroups.contains(QStringLiteral("Generators")) &&
      defaultPaletteGroups.contains(QStringLiteral("Network")) &&
      defaultPaletteGroups.contains(QStringLiteral("DC")) &&
      !defaultPaletteGroups.contains(QStringLiteral("Transformers")) &&
      findVisualItem(window->contentItem(),
                     QStringLiteral("componentPaletteFolder-Sources")) &&
      findVisualItem(window->contentItem(),
                     QStringLiteral("componentPaletteBlock-bus")) &&
      !window->findChild<QObject *>(
          QStringLiteral("advancedModelVariantsSwitch"));
  const bool paletteReady = physicalPaletteReady;
  QObject *paletteModeHint =
      window->findChild<QObject *>(QStringLiteral("componentPaletteModeHint"));
  QObject *paletteModel =
      window->findChild<QObject *>(QStringLiteral("componentPaletteRepeater"));
  const auto paletteCoversDomain =
      [&controller, palettePanel](const QString &modelKey, bool primaryOnly) {
        QStringList expectedKinds;
        for (const QVariant &entry : controller.emt3Components()) {
          const QVariantMap component = entry.toMap();
          if (component.value(modelKey).toString().isEmpty())
            continue;
          const QString kind =
              component.value(QStringLiteral("kind")).toString();
          const bool physicalPaletteEntry =
              component.value(QStringLiteral("primaryPalette")).toBool() ||
              kind == QStringLiteral("pq-load") ||
              kind == QStringLiteral("rx-load");
          if (primaryOnly && !physicalPaletteEntry)
            continue;
          expectedKinds.push_back(
              component.value(QStringLiteral("kind")).toString());
        }
        QStringList actualKinds;
        for (const QVariant &entry :
             palettePanel->property("visiblePaletteComponents").toList()) {
          const QString kind =
              entry.toMap().value(QStringLiteral("kind")).toString();
          const bool dcEntry =
              entry.toMap().value(QStringLiteral("dcPaletteEntry")).toBool();
          const bool dcDomain = modelKey == QStringLiteral("dcSsnModel") ||
                                modelKey == QStringLiteral("dpDcSsnModel");
          if (kind != QStringLiteral("bus") && (!dcEntry || dcDomain))
            actualKinds.push_back(kind);
        }
        expectedKinds.sort(Qt::CaseInsensitive);
        actualKinds.sort(Qt::CaseInsensitive);
        return expectedKinds == actualKinds;
      };
  QStringList paletteModeDiagnostics;
  bool modeSpecificPaletteReady =
      paletteModeHint &&
      paletteModeHint->property("text").toString() ==
          QStringLiteral("Three-phase components for DP and EMT") &&
      std::any_of(
          defaultPaletteComponents.cbegin(), defaultPaletteComponents.cend(),
          [](const QVariant &component) {
            return component.toMap().value(QStringLiteral("kind")).toString() ==
                   QStringLiteral("ssn-gfm");
          }) &&
      std::any_of(
          defaultPaletteComponents.cbegin(), defaultPaletteComponents.cend(),
          [](const QVariant &component) {
            return component.toMap().value(QStringLiteral("kind")).toString() ==
                   QStringLiteral("ssn-synchronous-generator");
          }) &&
      std::any_of(
          defaultPaletteComponents.cbegin(), defaultPaletteComponents.cend(),
          [](const QVariant &component) {
            return component.toMap().value(QStringLiteral("kind")).toString() ==
                   QStringLiteral("voltage-source");
          }) &&
      std::none_of(
          defaultPaletteComponents.cbegin(), defaultPaletteComponents.cend(),
          [](const QVariant &component) {
            const QString kind =
                component.toMap().value(QStringLiteral("kind")).toString();
            return kind == QStringLiteral("ssn-gfl-split") ||
                   kind == QStringLiteral("vsi-state-space") ||
                   kind == QStringLiteral("ssn-impedance-load");
          });
  for (const QString &dcMode :
       {QStringLiteral("DP-DC"), QStringLiteral("EMT-DC")}) {
    controller.setMode(dcMode);
    QCoreApplication::processEvents();
    QVariant sourceGroupCollapsed;
    const bool sourceGroupStateInvoked = QMetaObject::invokeMethod(
        palettePanel, "paletteGroupCollapsed",
        Q_RETURN_ARG(QVariant, sourceGroupCollapsed),
        Q_ARG(QVariant, QVariant(QStringLiteral("Sources"))));
    const QString expectedHint =
        QStringLiteral("DC components · purple badges");
    const QVariantList visibleComponents =
        palettePanel->property("visiblePaletteComponents").toList();
    const QString modelKey = dcMode == QStringLiteral("DP-DC")
                                 ? QStringLiteral("dpDcSsnModel")
                                 : QStringLiteral("dcSsnModel");
    const bool fullDomainCoverage = paletteCoversDomain(modelKey, true);
    const bool sourceInPaletteModel = std::any_of(
        visibleComponents.cbegin(), visibleComponents.cend(),
        [](const QVariant &component) {
          return component.toMap().value(QStringLiteral("kind")).toString() ==
                 QStringLiteral("network-injection");
        });
    const bool voltageSourceInPaletteModel = std::any_of(
        visibleComponents.cbegin(), visibleComponents.cend(),
        [](const QVariant &component) {
          return component.toMap().value(QStringLiteral("kind")).toString() ==
                 QStringLiteral("voltage-source");
        });
    modeSpecificPaletteReady =
        modeSpecificPaletteReady && paletteModeHint &&
        paletteModeHint->property("text").toString() == expectedHint &&
        sourceInPaletteModel && voltageSourceInPaletteModel &&
        fullDomainCoverage && paletteModel &&
        paletteModel->property("count").toInt() == visibleComponents.size() &&
        findVisualItem(
            window->contentItem(),
            QStringLiteral("componentPaletteBlock-network-injection")) &&
        findVisualItem(
            window->contentItem(),
            QStringLiteral("componentPaletteBlock-voltage-source")) &&
        !findVisualItem(window->contentItem(),
                        QStringLiteral("componentPaletteBlock-ssn-gfm"));
    paletteModeDiagnostics
        << QStringLiteral("%1 mode=%2 collapsed=%3/%4 rows=%5 hint=%6 "
                          "source-model=%7 voltage-model=%8 coverage=%9 "
                          "source-visible=%10 gfm=%11")
               .arg(dcMode)
               .arg(controller.mode())
               .arg(sourceGroupStateInvoked)
               .arg(sourceGroupCollapsed.toString())
               .arg(palette ? palette->property("count").toInt() : -1)
               .arg(paletteModeHint
                        ? paletteModeHint->property("text").toString()
                        : QStringLiteral("<missing>"))
               .arg(sourceInPaletteModel)
               .arg(voltageSourceInPaletteModel)
               .arg(fullDomainCoverage)
               .arg(findVisualItem(
                        window->contentItem(),
                        QStringLiteral(
                            "componentPaletteBlock-network-injection")) !=
                    nullptr)
               .arg(findVisualItem(
                        window->contentItem(),
                        QStringLiteral("componentPaletteBlock-ssn-gfm")) !=
                    nullptr);
  }
  controller.setMode(QStringLiteral("SP"));
  QCoreApplication::processEvents();
  const QVariantList spVisibleComponents =
      palettePanel->property("visiblePaletteComponents").toList();
  const bool spFullDomainCoverage =
      paletteCoversDomain(QStringLiteral("spSsnModel"), true);
  const bool spSourceInPaletteModel = std::any_of(
      spVisibleComponents.cbegin(), spVisibleComponents.cend(),
      [](const QVariant &component) {
        return component.toMap().value(QStringLiteral("kind")).toString() ==
               QStringLiteral("network-injection");
      });
  const bool spVoltageSourceInPaletteModel = std::any_of(
      spVisibleComponents.cbegin(), spVisibleComponents.cend(),
      [](const QVariant &component) {
        return component.toMap().value(QStringLiteral("kind")).toString() ==
               QStringLiteral("voltage-source");
      });
  const bool spConventionalGeneratorInPaletteModel = std::any_of(
      spVisibleComponents.cbegin(), spVisibleComponents.cend(),
      [](const QVariant &component) {
        return component.toMap().value(QStringLiteral("kind")).toString() ==
               QStringLiteral("ssn-synchronous-generator");
      });
  modeSpecificPaletteReady =
      modeSpecificPaletteReady && paletteModeHint &&
      paletteModeHint->property("text").toString() ==
          QStringLiteral("Single-phase components") &&
      spSourceInPaletteModel && spVoltageSourceInPaletteModel &&
      spConventionalGeneratorInPaletteModel && spFullDomainCoverage &&
      paletteModel &&
      paletteModel->property("count").toInt() == spVisibleComponents.size() &&
      findVisualItem(
          window->contentItem(),
          QStringLiteral("componentPaletteBlock-network-injection")) &&
      findVisualItem(window->contentItem(),
                     QStringLiteral("componentPaletteBlock-voltage-source"));
  paletteModeDiagnostics
      << QStringLiteral(
             "SP hint=%1 source-model=%2 voltage-model=%3 generator-model=%4 "
             "coverage=%5 source-visible=%6")
             .arg(paletteModeHint ? paletteModeHint->property("text").toString()
                                  : QStringLiteral("<missing>"))
             .arg(spSourceInPaletteModel)
             .arg(spVoltageSourceInPaletteModel)
             .arg(spConventionalGeneratorInPaletteModel)
             .arg(spFullDomainCoverage)
             .arg(findVisualItem(
                      window->contentItem(),
                      QStringLiteral(
                          "componentPaletteBlock-network-injection")) !=
                  nullptr);
  controller.setMode(QStringLiteral("DP"));
  QCoreApplication::processEvents();
  const QVariantList dpVisibleComponents =
      palettePanel->property("visiblePaletteComponents").toList();
  const bool dpFullDomainCoverage =
      paletteCoversDomain(QStringLiteral("dpSsnModel"), true);
  const auto containsPaletteKind = [](const QVariantList &components,
                                      const QString &kind) {
    return std::any_of(
        components.cbegin(), components.cend(),
        [&kind](const QVariant &component) {
          return component.toMap().value(QStringLiteral("kind")).toString() ==
                 kind;
        });
  };
  const bool dpSourceAndGeneratorVisible =
      containsPaletteKind(dpVisibleComponents,
                          QStringLiteral("voltage-source")) &&
      containsPaletteKind(dpVisibleComponents,
                          QStringLiteral("ssn-synchronous-generator"));
  modeSpecificPaletteReady =
      modeSpecificPaletteReady && dpFullDomainCoverage &&
      dpSourceAndGeneratorVisible && paletteModel &&
      paletteModel->property("count").toInt() == dpVisibleComponents.size();
  paletteModeDiagnostics << QStringLiteral(
                                "DP coverage=%1 source-generator-visible=%2")
                                .arg(dpFullDomainCoverage)
                                .arg(dpSourceAndGeneratorVisible);
  controller.setMode(QStringLiteral("EMT"));
  QCoreApplication::processEvents();
  const QString bus1 =
      controller.createComponent(QStringLiteral("bus"), 0.35, 0.5);
  const QString bus2 =
      controller.createComponent(QStringLiteral("bus"), 0.65, 0.5);
  const QString source =
      controller.createComponent(QStringLiteral("network-injection"), 0.2, 0.5);
  const QString line =
      controller.createComponent(QStringLiteral("pi-line"), 0.5, 0.5);
  const QString load =
      controller.createComponent(QStringLiteral("pq-load"), 0.8, 0.5);
  const QString testSwitch =
      controller.createComponent(QStringLiteral("switch"), 0.45, 0.3);
  const QString ssnInductor =
      controller.createComponent(QStringLiteral("ssn-inductor"), 0.7, 0.35);
  const QString ssnCapacitor =
      controller.createComponent(QStringLiteral("ssn-capacitor"), 0.7, 0.65);
  const QString ssnImpedanceLoad = controller.createComponent(
      QStringLiteral("ssn-impedance-load"), 0.8, 0.75);
  const QString ssnPiLine =
      controller.createComponent(QStringLiteral("ssn-pi-line"), 0.5, 0.7);
  const QString ssnRlc =
      controller.createComponent(QStringLiteral("ssn-rlc"), 0.5, 0.8);
  const QString ssnGfm =
      controller.createComponent(QStringLiteral("ssn-gfm"), 0.8, 0.5);
  const QString gfl =
      controller.createComponent(QStringLiteral("gfl"), 0.75, 0.4);
  const QString ssnGfl =
      controller.createComponent(QStringLiteral("ssn-gfl"), 0.75, 0.6);
  const QString ssnGflSplit =
      controller.createComponent(QStringLiteral("ssn-gfl-split"), 0.8, 0.7);
  const QString averageDqVsi =
      controller.createComponent(QStringLiteral("vsi-average-dq"), 0.8, 0.8);
  const QString stateSpaceVsi =
      controller.createComponent(QStringLiteral("vsi-state-space"), 0.7, 0.8);
  const QString transientStabilityGenerator = controller.createComponent(
      QStringLiteral("synchronous-generator-transient-stability"), 0.8, 0.9);
  const QString reducedOrderVbrGenerator = controller.createComponent(
      QStringLiteral("synchronous-generator-4vbr"), 0.52, 0.9);
  const QString voltageControlVco = controller.createComponent(
      QStringLiteral("vsi-voltage-control-vco"), 0.65, 0.85);
  controller.connectComponent(QStringLiteral("network-injection"), source, bus1,
                              0);
  controller.connectComponent(QStringLiteral("pi-line"), line, bus1, 0);
  controller.connectComponent(QStringLiteral("pi-line"), line, bus2, 1);
  controller.connectComponent(QStringLiteral("pq-load"), load, bus2, 0);
  controller.connectComponent(QStringLiteral("switch"), testSwitch, bus1, 0);
  controller.connectComponent(QStringLiteral("switch"), testSwitch, bus2, 1);
  controller.connectComponent(QStringLiteral("ssn-gfm"), ssnGfm, bus2, 0);
  controller.connectComponent(QStringLiteral("gfl"), gfl, bus2, 0);
  controller.connectComponent(QStringLiteral("ssn-gfl"), ssnGfl, bus2, 0);
  controller.connectComponent(QStringLiteral("ssn-gfl-split"), ssnGflSplit,
                              bus2, 0);
  controller.connectComponent(QStringLiteral("vsi-average-dq"), averageDqVsi,
                              bus2, 0);
  controller.connectComponent(QStringLiteral("vsi-state-space"), stateSpaceVsi,
                              bus2, 0);
  controller.connectComponent(
      QStringLiteral("synchronous-generator-transient-stability"),
      transientStabilityGenerator, bus2, 0);
  controller.connectComponent(QStringLiteral("synchronous-generator-4vbr"),
                              reducedOrderVbrGenerator, bus2, 0);
  controller.connectComponent(QStringLiteral("vsi-voltage-control-vco"),
                              voltageControlVco, bus2, 0);
  controller.connectComponent(QStringLiteral("ssn-inductor"), ssnInductor, bus2,
                              0);
  controller.connectComponent(QStringLiteral("ssn-capacitor"), ssnCapacitor,
                              bus2, 0);
  controller.connectComponent(QStringLiteral("ssn-impedance-load"),
                              ssnImpedanceLoad, bus2, 0);
  controller.connectComponent(QStringLiteral("ssn-pi-line"), ssnPiLine, bus1,
                              0);
  controller.connectComponent(QStringLiteral("ssn-pi-line"), ssnPiLine, bus2,
                              1);
  controller.connectComponent(QStringLiteral("ssn-rlc"), ssnRlc, bus1, 0);
  controller.connectComponent(QStringLiteral("ssn-rlc"), ssnRlc, bus2, 1);
  auto contextCanReceive = [contextMenus, selectionState](
                               const QString &id, const QString &kind,
                               const QString &eventType) {
    selectionState->setProperty(
        "contextComponent", QVariantMap{{QStringLiteral("id"), id},
                                        {QStringLiteral("kind"), kind},
                                        {QStringLiteral("emt3"), true},
                                        {QStringLiteral("removable"), true}});
    QVariant supported;
    return QMetaObject::invokeMethod(contextMenus,
                                     "contextComponentSupportsEvent",
                                     Q_RETURN_ARG(QVariant, supported),
                                     Q_ARG(QVariant, QVariant(eventType))) &&
           supported.toBool();
  };
  const bool contextLoadEventsReady =
      contextCanReceive(load, QStringLiteral("pq-load"),
                        QStringLiteral("load-step")) &&
      contextCanReceive(load, QStringLiteral("pq-load"),
                        QStringLiteral("setpoint"));
  const bool contextGeneratorEventsReady =
      contextCanReceive(
          transientStabilityGenerator,
          QStringLiteral("synchronous-generator-transient-stability"),
          QStringLiteral("setpoint")) &&
      !contextCanReceive(
          transientStabilityGenerator,
          QStringLiteral("synchronous-generator-transient-stability"),
          QStringLiteral("load-step"));
  const bool contextInverterEventsReady =
      contextCanReceive(averageDqVsi, QStringLiteral("vsi-average-dq"),
                        QStringLiteral("setpoint")) &&
      !contextCanReceive(averageDqVsi, QStringLiteral("vsi-average-dq"),
                         QStringLiteral("load-step"));
  const bool contextSwitchEventsReady =
      contextCanReceive(testSwitch, QStringLiteral("switch"),
                        QStringLiteral("switch")) &&
      !contextCanReceive(testSwitch, QStringLiteral("switch"),
                         QStringLiteral("setpoint"));
  const auto gfmTargetOfferedIn = [scheduledEventsState, &controller,
                                   &ssnGfm](const QString &mode) {
    if (!scheduledEventsState || ssnGfm.isEmpty())
      return false;
    controller.setMode(mode);
    QCoreApplication::processEvents();
    QVariant targetsValue;
    if (!QMetaObject::invokeMethod(
            scheduledEventsState, "eventTargets",
            Q_RETURN_ARG(QVariant, targetsValue),
            Q_ARG(QVariant, QVariant(QStringLiteral("setpoint")))))
      return false;
    const QVariantList targets = targetsValue.toList();
    return std::any_of(
        targets.cbegin(), targets.cend(), [&ssnGfm](const QVariant &entry) {
          const QVariantMap target = entry.toMap();
          return target.value(QStringLiteral("id")).toString() == ssnGfm &&
                 target.value(QStringLiteral("kind")).toString() ==
                     QStringLiteral("inverter");
        });
  };
  const bool gfmEventTargetParity = gfmTargetOfferedIn(QStringLiteral("DP")) &&
                                    gfmTargetOfferedIn(QStringLiteral("EMT"));
  controller.setMode(QStringLiteral("EMT"));
  const int uiLoadStepIndex =
      controller.addCanvasEvent(QStringLiteral("load-step"));
  const int uiSetpointIndex =
      controller.addCanvasEvent(QStringLiteral("setpoint"));
  const int uiSwitchIndex = controller.addCanvasEvent(QStringLiteral("switch"));
  const int initialUiEventCount = controller.configuration()
                                      .value(QStringLiteral("events"))
                                      .toList()
                                      .size() -
                                  3;
  if (eventsPopup && !eventsPopup->property("visible").toBool() && eventsButton)
    QMetaObject::invokeMethod(eventsButton, "click");
  QCoreApplication::processEvents();
  QQuickItem *uiLoadValueEditor =
      window ? findVisualItem(
                   window->contentItem(),
                   QStringLiteral("canvasEventValue_%1").arg(uiLoadStepIndex))
             : nullptr;
  const QVariantList initialUiEvents =
      controller.configuration().value(QStringLiteral("events")).toList();
  const double initialUiLoadValue =
      initialUiEvents.size() > 0
          ? initialUiEvents[0].toMap().value(QStringLiteral("value")).toDouble()
          : 0.0;
  const bool uiLoadValueEntered =
      uiLoadValueEditor &&
      uiLoadValueEditor->setProperty("text", QStringLiteral("1")) &&
      QMetaObject::invokeMethod(uiLoadValueEditor, "editingFinished");
  QCoreApplication::processEvents();
  const QVariantList afterUiLoadValueEvents =
      controller.configuration().value(QStringLiteral("events")).toList();
  const bool uiLoadStepCommitted =
      uiLoadStepIndex == 0 && uiLoadValueEntered &&
      afterUiLoadValueEvents.size() == initialUiEventCount + 3 &&
      std::abs(afterUiLoadValueEvents[uiLoadStepIndex]
                   .toMap()
                   .value(QStringLiteral("value"))
                   .toDouble() -
               initialUiLoadValue) > 1e-9;
  QQuickItem *uiSetpointParameter =
      window
          ? findVisualItem(
                window->contentItem(),
                QStringLiteral("canvasEventParameter_%1").arg(uiSetpointIndex))
          : nullptr;
  const bool reactiveParameterActivated =
      uiSetpointParameter &&
      uiSetpointParameter->setProperty("currentIndex", 1) &&
      QMetaObject::invokeMethod(uiSetpointParameter, "activated",
                                Q_ARG(int, 1));
  QCoreApplication::processEvents();
  QQuickItem *uiSetpointValueEditor =
      window ? findVisualItem(
                   window->contentItem(),
                   QStringLiteral("canvasEventValue_%1").arg(uiSetpointIndex))
             : nullptr;
  const QVariantList afterReactiveParameterEvents =
      controller.configuration().value(QStringLiteral("events")).toList();
  const double initialUiSetpointValue =
      afterReactiveParameterEvents.size() > 1
          ? afterReactiveParameterEvents[1]
                .toMap()
                .value(QStringLiteral("value"))
                .toDouble()
          : 0.0;
  const bool uiSetpointValueEntered =
      uiSetpointValueEditor &&
      uiSetpointValueEditor->setProperty("text", QStringLiteral("2")) &&
      QMetaObject::invokeMethod(uiSetpointValueEditor, "editingFinished");
  QCoreApplication::processEvents();
  const QVariantList afterUiSetpointEvents =
      controller.configuration().value(QStringLiteral("events")).toList();
  const bool uiSetpointCommitted =
      uiSetpointIndex == 1 && reactiveParameterActivated &&
      uiSetpointValueEntered &&
      afterUiSetpointEvents.size() == initialUiEventCount + 3 &&
      afterUiSetpointEvents[uiSetpointIndex]
              .toMap()
              .value(QStringLiteral("parameter"))
              .toString() == QStringLiteral("reactivePowerVar") &&
      std::abs(afterUiSetpointEvents[uiSetpointIndex]
                   .toMap()
                   .value(QStringLiteral("value"))
                   .toDouble() -
               initialUiSetpointValue) > 1e-9;
  QQuickItem *uiSwitchToggle =
      window ? findVisualItem(
                   window->contentItem(),
                   QStringLiteral("canvasEventSwitch_%1").arg(uiSwitchIndex))
             : nullptr;
  if (uiSwitchToggle) {
    const QPointF switchCenter = uiSwitchToggle->mapToScene(
        QPointF(uiSwitchToggle->width() / 2.0, uiSwitchToggle->height() / 2.0));
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      switchCenter.toPoint());
    QCoreApplication::processEvents();
  }
  const QVariantList afterUiSwitchEvents =
      controller.configuration().value(QStringLiteral("events")).toList();
  const bool uiSwitchCommitted =
      uiSwitchIndex == 2 && uiSwitchToggle &&
      afterUiSwitchEvents.size() == initialUiEventCount + 3 &&
      afterUiSwitchEvents[uiSwitchIndex]
          .toMap()
          .value(QStringLiteral("value"))
          .toBool();
  if (eventsPopup)
    eventsPopup->setProperty("visible", false);
  if (uiSwitchIndex >= 0)
    controller.removeCanvasEvent(uiSwitchIndex);
  if (uiSetpointIndex >= 0)
    controller.removeCanvasEvent(uiSetpointIndex);
  if (uiLoadStepIndex >= 0)
    controller.removeCanvasEvent(uiLoadStepIndex);
  const bool eventUiWorkflowsReady =
      uiLoadStepCommitted && uiSetpointCommitted && uiSwitchCommitted;
  controller.setComponentValue(QStringLiteral("ssn-inductor"), ssnInductor,
                               QStringLiteral("inductanceH"), 0.5);
  controller.setComponentValue(QStringLiteral("ssn-capacitor"), ssnCapacitor,
                               QStringLiteral("capacitanceF"), 10e-6);
  controller.setComponentValue(QStringLiteral("ssn-impedance-load"),
                               ssnImpedanceLoad, QStringLiteral("activePowerW"),
                               1000.0);
  controller.setComponentValue(QStringLiteral("ssn-pi-line"), ssnPiLine,
                               QStringLiteral("inductanceH"), 0.0001);
  controller.setComponentValue(QStringLiteral("ssn-rlc"), ssnRlc,
                               QStringLiteral("resistanceOhm"), 10.0);
  controller.setComponentValue(QStringLiteral("ssn-rlc"), ssnRlc,
                               QStringLiteral("inductanceH"), 0.05);
  controller.setComponentValue(QStringLiteral("ssn-rlc"), ssnRlc,
                               QStringLiteral("capacitanceF"), 15e-6);
  const bool gfmFeedforwardEditable = controller.setComponentValue(
      QStringLiteral("ssn-gfm"), ssnGfm,
      QStringLiteral("gridCurrentFeedforward"), 0.125);
  const bool gfmVirtualResistanceEditable =
      controller.setComponentValue(QStringLiteral("ssn-gfm"), ssnGfm,
                                   QStringLiteral("virtualResistanceOhm"), 3.0);
  const bool gfmVirtualReactanceEditable =
      controller.setComponentValue(QStringLiteral("ssn-gfm"), ssnGfm,
                                   QStringLiteral("virtualReactanceOhm"), -4.0);
  const bool gfmActiveDampingEditable =
      controller.setComponentValue(QStringLiteral("ssn-gfm"), ssnGfm,
                                   QStringLiteral("activeDampingGain"), 0.75);
  const bool gfmPowerFilterCutoffEditable =
      controller.setComponentValue(QStringLiteral("ssn-gfm"), ssnGfm,
                                   QStringLiteral("powerFilterCutoffHz"), 80.0);
  const bool invalidGfmPowerFilterRejectedByEditor =
      !controller.setComponentValue(QStringLiteral("ssn-gfm"), ssnGfm,
                                    QStringLiteral("powerFilterCutoffHz"), 0.0);
  const auto governorEditorWorks = [](const QString &kind) {
    const QString id = QStringLiteral("governor-editor-check");
    QVariantMap configuration{
        {QStringLiteral("emt3Components"),
         QVariantList{QVariantMap{
             {QStringLiteral("id"), id},
             {QStringLiteral("kind"), kind},
             {QStringLiteral("parameters"),
              QVariantMap{
                  {QStringLiteral("governorEnabled"), false},
                  {QStringLiteral("governorDroop"), 0.05},
                  {QStringLiteral("governorTimeConstantSeconds"), 0.2},
                  {QStringLiteral("turbineTimeConstantSeconds"), 0.5}}}}}}};
    const auto set = [&configuration, &kind, &id](const QString &key,
                                                  double value) {
      return CanvasComponentParameterEditor::apply(configuration, kind, id, key,
                                                   value);
    };
    const auto enable = set(QStringLiteral("governorEnabled"), 1.0);
    const auto droop = set(QStringLiteral("governorDroop"), 0.06);
    const auto governorTime =
        set(QStringLiteral("governorTimeConstantSeconds"), 0.25);
    const auto turbineTime =
        set(QStringLiteral("turbineTimeConstantSeconds"), 0.6);
    const auto disable = set(QStringLiteral("governorEnabled"), 0.0);
    const auto invalidDroop = set(QStringLiteral("governorDroop"), 0.0);
    const QVariantMap component =
        configuration.value(QStringLiteral("emt3Components"))
            .toList()
            .first()
            .toMap();
    const QVariantMap parameters =
        component.value(QStringLiteral("parameters")).toMap();
    return enable.accepted && droop.accepted && governorTime.accepted &&
           turbineTime.accepted && disable.accepted && !invalidDroop.accepted &&
           !parameters.value(QStringLiteral("governorEnabled")).toBool() &&
           std::abs(
               parameters.value(QStringLiteral("governorDroop")).toDouble() -
               0.06) < 1e-12 &&
           std::abs(
               parameters.value(QStringLiteral("governorTimeConstantSeconds"))
                   .toDouble() -
               0.25) < 1e-12 &&
           std::abs(
               parameters.value(QStringLiteral("turbineTimeConstantSeconds"))
                   .toDouble() -
               0.6) < 1e-12;
  };
  const bool ssnGovernorEditorWorks =
      governorEditorWorks(QStringLiteral("ssn-synchronous-generator"));
  const bool fullOrderGovernorEditorWorks = governorEditorWorks(
      QStringLiteral("ssn-synchronous-generator-full-order"));
  controller.setComponentValue(QStringLiteral("vsi-average-dq"), averageDqVsi,
                               QStringLiteral("activePowerW"), 1000.0);
  controller.setComponentValue(QStringLiteral("vsi-state-space"), stateSpaceVsi,
                               QStringLiteral("filterInductanceH"), 1.5e-3);
  controller.setComponentValue(
      QStringLiteral("synchronous-generator-transient-stability"),
      transientStabilityGenerator, QStringLiteral("transientReactancePu"), 0.3);
  controller.setComponentValue(QStringLiteral("vsi-voltage-control-vco"),
                               voltageControlVco,
                               QStringLiteral("filterCapacitanceF"), 2.5e-3);
  controller.setComponentValue(QStringLiteral("pi-line"), line,
                               QStringLiteral("resistanceOhm"), 0.0);
  const QVariantMap generated =
      DpsimEmt3CaseGenerator::generate(controller.configuration());
  const QStringList warnings =
      generated.value(QStringLiteral("warnings")).toStringList();
  const bool topologyReady =
      generated.value(QStringLiteral("runnable")).toBool() &&
      warnings.join(QLatin1Char(' '))
          .contains(QStringLiteral("zero"), Qt::CaseInsensitive);
  const QString generatedSource =
      generated.value(QStringLiteral("source")).toString();
  QVariantMap invalidGfmConfiguration = controller.configuration();
  QVariantList invalidGfmComponents =
      invalidGfmConfiguration.value(QStringLiteral("emt3Components")).toList();
  for (QVariant &entry : invalidGfmComponents) {
    QVariantMap component = entry.toMap();
    if (component.value(QStringLiteral("id")).toString() != ssnGfm)
      continue;
    QVariantMap parameters =
        component.value(QStringLiteral("parameters")).toMap();
    parameters.insert(QStringLiteral("virtualResistanceOhm"), -1.0);
    component.insert(QStringLiteral("parameters"), parameters);
    entry = component;
    break;
  }
  invalidGfmConfiguration.insert(QStringLiteral("emt3Components"),
                                 invalidGfmComponents);
  const QVariantMap invalidGfmGeneration =
      DpsimEmt3CaseGenerator::generate(invalidGfmConfiguration);
  const bool invalidGfmResistanceRejected =
      invalidGfmGeneration.value(QStringLiteral("errors"))
          .toStringList()
          .join(QLatin1Char(' '))
          .contains(QStringLiteral("virtual impedance"));
  QVariantMap invalidGfmFilterConfiguration = controller.configuration();
  QVariantList invalidGfmFilterComponents =
      invalidGfmFilterConfiguration.value(QStringLiteral("emt3Components"))
          .toList();
  for (QVariant &entry : invalidGfmFilterComponents) {
    QVariantMap component = entry.toMap();
    if (component.value(QStringLiteral("id")).toString() != ssnGfm)
      continue;
    QVariantMap parameters =
        component.value(QStringLiteral("parameters")).toMap();
    parameters.insert(QStringLiteral("powerFilterCutoffHz"), 0.0);
    component.insert(QStringLiteral("parameters"), parameters);
    entry = component;
    break;
  }
  invalidGfmFilterConfiguration.insert(QStringLiteral("emt3Components"),
                                       invalidGfmFilterComponents);
  const QVariantMap invalidGfmFilterGeneration =
      DpsimEmt3CaseGenerator::generate(invalidGfmFilterConfiguration);
  const bool invalidGfmFilterRejected =
      invalidGfmFilterGeneration.value(QStringLiteral("errors"))
          .toStringList()
          .join(QLatin1Char(' '))
          .contains(QStringLiteral("power-filter cutoff"));
  const QString editableTransformer =
      controller.createComponent(QStringLiteral("transformer"), 0.55, 0.5);
  controller.setComponentValue(QStringLiteral("transformer"),
                               editableTransformer,
                               QStringLiteral("nominalVoltagePrimaryV"), 400.0);
  controller.setComponentValue(
      QStringLiteral("transformer"), editableTransformer,
      QStringLiteral("nominalVoltageSecondaryV"), 230.0);
  bool ratioFollowsWindingVoltages = false;
  for (const QVariant &entry : controller.configuration()
                                   .value(QStringLiteral("emt3Components"))
                                   .toList()) {
    const QVariantMap component = entry.toMap();
    if (component.value(QStringLiteral("id")).toString() ==
        editableTransformer) {
      const double ratio = component.value(QStringLiteral("parameters"))
                               .toMap()
                               .value(QStringLiteral("ratioAbs"))
                               .toDouble();
      ratioFollowsWindingVoltages = std::abs(ratio - 400.0 / 230.0) < 1e-9;
      break;
    }
  }
  QVariantMap inconsistentRatioConfiguration = controller.configuration();
  QVariantList inconsistentComponents =
      inconsistentRatioConfiguration.value(QStringLiteral("emt3Components"))
          .toList();
  for (QVariant &entry : inconsistentComponents) {
    QVariantMap component = entry.toMap();
    if (component.value(QStringLiteral("id")).toString() != editableTransformer)
      continue;
    component.insert(QStringLiteral("connections"), QStringList{bus1, bus2});
    QVariantMap parameters =
        component.value(QStringLiteral("parameters")).toMap();
    parameters.insert(QStringLiteral("ratioAbs"), 1.0);
    component.insert(QStringLiteral("parameters"), parameters);
    entry = component;
    break;
  }
  inconsistentRatioConfiguration.insert(QStringLiteral("emt3Components"),
                                        inconsistentComponents);
  const QString inconsistentRatioErrors =
      DpsimEmt3CaseGenerator::generate(inconsistentRatioConfiguration)
          .value(QStringLiteral("errors"))
          .toStringList()
          .join(QLatin1Char(' '));
  const bool inconsistentRatioRejected = inconsistentRatioErrors.contains(
      QStringLiteral("turns ratio"), Qt::CaseInsensitive);
  QTemporaryDir caseRoundTripDirectory;
  bool caseRoundTripPassed = false;
  if (caseRoundTripDirectory.isValid()) {
    const QUrl caseUrl = QUrl::fromLocalFile(
        caseRoundTripDirectory.filePath(QStringLiteral("blank.dpsim.json")));
    controller.saveCase(caseUrl);
    controller.setConfigurationValue(QStringLiteral("frequencyHz"), 60.0);
    controller.loadCase(caseUrl);
    const QVariantMap restored = controller.configuration();
    caseRoundTripPassed =
        controller.templateId() == QStringLiteral("emt3-canvas") &&
        controller.mode() == QStringLiteral("EMT") &&
        restored.value(QStringLiteral("frequencyHz")).toDouble() == 50.0 &&
        restored.value(QStringLiteral("buses")).toList().size() == 2 &&
        restored.value(QStringLiteral("emt3Components")).toList().size() >= 1;
  }
  const QString bulkInductor =
      controller.duplicateComponent(ssnInductor, 0.73, 0.42);
  const QVariantList bulkInductorEdits{
      QVariantMap{{QStringLiteral("kind"), QStringLiteral("ssn-inductor")},
                  {QStringLiteral("id"), ssnInductor},
                  {QStringLiteral("key"), QStringLiteral("inductanceH")},
                  {QStringLiteral("value"), 0.002}},
      QVariantMap{{QStringLiteral("kind"), QStringLiteral("ssn-inductor")},
                  {QStringLiteral("id"), bulkInductor},
                  {QStringLiteral("key"), QStringLiteral("inductanceH")},
                  {QStringLiteral("value"), 0.003}}};
  const auto inductorValue = [&controller](const QString &id) {
    for (const QVariant &value : controller.configuration()
                                     .value(QStringLiteral("emt3Components"))
                                     .toList()) {
      const QVariantMap component = value.toMap();
      if (component.value(QStringLiteral("id")).toString() == id)
        return component.value(QStringLiteral("parameters"))
            .toMap()
            .value(QStringLiteral("inductanceH"))
            .toDouble();
    }
    return -1.0;
  };
  const bool bulkEditApplied =
      !bulkInductor.isEmpty() &&
      controller.setComponentValues(bulkInductorEdits) &&
      std::abs(inductorValue(ssnInductor) - 0.002) < 1e-12 &&
      std::abs(inductorValue(bulkInductor) - 0.003) < 1e-12;
  controller.undo();
  const bool bulkEditUndoReady =
      std::abs(inductorValue(ssnInductor) - 0.5) < 1e-12 &&
      std::abs(inductorValue(bulkInductor) - 0.5) < 1e-12;
  controller.redo();
  const bool bulkEditRedoReady =
      std::abs(inductorValue(ssnInductor) - 0.002) < 1e-12 &&
      std::abs(inductorValue(bulkInductor) - 0.003) < 1e-12;
  const QVariantList invalidBulkInductorEdits{
      QVariantMap{{QStringLiteral("kind"), QStringLiteral("ssn-inductor")},
                  {QStringLiteral("id"), ssnInductor},
                  {QStringLiteral("key"), QStringLiteral("inductanceH")},
                  {QStringLiteral("value"), 0.004}},
      QVariantMap{{QStringLiteral("kind"), QStringLiteral("ssn-inductor")},
                  {QStringLiteral("id"), bulkInductor},
                  {QStringLiteral("key"), QStringLiteral("inductanceH")},
                  {QStringLiteral("value"), 1e15}}};
  const bool invalidBulkEditRejected =
      !controller.setComponentValues(invalidBulkInductorEdits) &&
      std::abs(inductorValue(ssnInductor) - 0.002) < 1e-12 &&
      std::abs(inductorValue(bulkInductor) - 0.003) < 1e-12;
  if (window) {
    // Loading the project above intentionally closes auxiliary windows.
    // Reopen the parameter overview and reacquire its window before testing
    // editor interactions against the new project state.
    window->setProperty("parameterTableExpanded", true);
    QCoreApplication::processEvents();
    parameterWindow = findActiveParameterWindow();
    window->setProperty("parameterTableTabIndex", 2);
    window->setProperty("parameterTableSearch", ssnInductor);
    QCoreApplication::processEvents();
  }
  if (QObject *popup =
          window ? window->findChild<QObject *>(QStringLiteral("eventsPopup"))
                 : nullptr)
    QMetaObject::invokeMethod(popup, "close");
  if (QObject *popup =
          window ? window->findChild<QObject *>(QStringLiteral("settingsPopup"))
                 : nullptr)
    QMetaObject::invokeMethod(popup, "close");
  const auto typeNumericText = [parameterWindow](const QString &text) {
    for (const QChar character : text) {
      if (character.isDigit())
        QTest::keyClick(
            parameterWindow,
            static_cast<Qt::Key>(Qt::Key_0 + character.digitValue()));
      else if (character == QLatin1Char('.'))
        QTest::keyClick(parameterWindow, Qt::Key_Period);
    }
  };
  const QString parameterValueObjectName =
      QStringLiteral("parameterTableValue_%1_inductanceH").arg(ssnInductor);
  const auto findParameterValue = [&]() -> QQuickItem * {
    return parameterWindow ? findVisualItem(parameterWindow->contentItem(),
                                            parameterValueObjectName)
                           : nullptr;
  };
  const auto findParameterCell = [&]() -> QQuickItem * {
    return parameterWindow
               ? findVisualItem(
                     parameterWindow->contentItem(),
                     QStringLiteral("parameterTableCell_%1_inductanceH")
                         .arg(ssnInductor))
               : nullptr;
  };
  QQuickItem *parameterValue = findParameterValue();
  const bool parameterInputFound = parameterValue != nullptr;
  const bool parameterInitialEngineeringValueReady =
      parameterValue &&
      parameterValue->property("text").toString() == QStringLiteral("2");
  const QQuickItem *initialInductorParameterLabel =
      parameterWindow
          ? findVisualItem(
                parameterWindow->contentItem(),
                QStringLiteral("parameterTableColumnLabel_inductanceH"))
          : nullptr;
  const bool parameterInductorEngineeringLabelReady =
      initialInductorParameterLabel &&
      initialInductorParameterLabel->property("text").toString() ==
          QStringLiteral("Inductance · mH");
  if (parameterValue) {
    if (QQuickItem *parameterCell = findParameterCell())
      parameterCell->setProperty("editing", true);
    QCoreApplication::processEvents();
    parameterValue = findParameterValue();
    if (parameterValue) {
      parameterValue->forceActiveFocus();
      QCoreApplication::processEvents();
      QTest::keyClick(parameterWindow, Qt::Key_A, Qt::ControlModifier);
      typeNumericText(QStringLiteral("0"));
      QTest::keyClick(parameterWindow, Qt::Key_Return);
      QCoreApplication::processEvents();
      parameterValue = findParameterValue();
    }
  }
  const bool parameterInvalidSingleEditRejected =
      parameterValue && std::abs(inductorValue(ssnInductor) - 0.002) < 1e-12 &&
      parameterValue->property("text").toString() == QStringLiteral("2");
  const QString invalidParameterEditorText =
      parameterValue ? parameterValue->property("text").toString()
                     : QStringLiteral("<missing>");
  const double storedValueAfterInvalidParameterEdit =
      inductorValue(ssnInductor);
  if (QQuickItem *parameterCell = findParameterCell())
    parameterCell->setProperty("editing", true);
  QCoreApplication::processEvents();
  parameterValue = findParameterValue();
  if (parameterValue) {
    parameterValue->forceActiveFocus();
    QCoreApplication::processEvents();
    QTest::keyClick(parameterWindow, Qt::Key_A, Qt::ControlModifier);
    typeNumericText(QStringLiteral("6"));
    QTest::qWait(500);
  }
  const bool parameterTypingDoesNotCommit =
      parameterValue && std::abs(inductorValue(ssnInductor) - 0.002) < 1e-12;
  const QString typedParameterEditorText =
      parameterValue ? parameterValue->property("text").toString()
                     : QStringLiteral("<missing>");
  if (parameterValue)
    QTest::keyClick(parameterWindow, Qt::Key_Tab);
  QCoreApplication::processEvents();
  const bool parameterTabCommits =
      std::abs(inductorValue(ssnInductor) - 0.006) < 1e-12;
  parameterValue = findParameterValue();
  if (parameterValue) {
    parameterValue->forceActiveFocus();
    QCoreApplication::processEvents();
    QTest::keyClick(parameterWindow, Qt::Key_A, Qt::ControlModifier);
    typeNumericText(QStringLiteral("7"));
    QTest::keyClick(parameterWindow, Qt::Key_Return);
  }
  QCoreApplication::processEvents();
  const bool parameterEnterCommits =
      std::abs(inductorValue(ssnInductor) - 0.007) < 1e-12;
  parameterValue = findParameterValue();
  if (parameterValue) {
    parameterValue->forceActiveFocus();
    QCoreApplication::processEvents();
    QTest::keyClick(parameterWindow, Qt::Key_A, Qt::ControlModifier);
    typeNumericText(QStringLiteral("8"));
    QTest::keyClick(parameterWindow, Qt::Key_Escape);
  }
  QCoreApplication::processEvents();
  const bool parameterEscapeCancels =
      parameterValue && std::abs(inductorValue(ssnInductor) - 0.007) < 1e-12;
  const double preciseInductorValue = 0.007123456789;
  controller.setComponentValue(QStringLiteral("ssn-inductor"), ssnInductor,
                               QStringLiteral("inductanceH"),
                               preciseInductorValue);
  QCoreApplication::processEvents();
  QQuickItem *unitScaledNoopEditor =
      parameterWindow
          ? findVisualItem(parameterWindow->contentItem(),
                           QStringLiteral("parameterTableValue_%1_inductanceH")
                               .arg(ssnInductor))
          : nullptr;
  if (unitScaledNoopEditor) {
    unitScaledNoopEditor->forceActiveFocus();
    QCoreApplication::processEvents();
    QTest::keyClick(parameterWindow, Qt::Key_Tab);
    QCoreApplication::processEvents();
  }
  const bool parameterNoopCommitPreservesPrecisionReady =
      unitScaledNoopEditor &&
      std::abs(inductorValue(ssnInductor) - preciseInductorValue) < 1e-15;
  if (window) {
    window->setProperty("parameterTableTabIndex", 5);
    window->setProperty("parameterTableSearch", QString{});
    QCoreApplication::processEvents();
  }
  QObject *parameterScroll =
      parameterWindow ? parameterWindow->findChild<QObject *>(
                            QStringLiteral("parameterTableScrollView"))
                      : nullptr;
  const bool parameterTableFitsWindow =
      parameterScroll &&
      parameterScroll->property("contentWidth").toReal() <=
          parameterScroll->property("availableWidth").toReal() + 1.0;
  const auto parameterLabelText = [parameterWindow](const QString &key) {
    const QQuickItem *label =
        parameterWindow
            ? findVisualItem(
                  parameterWindow->contentItem(),
                  QStringLiteral("parameterTableColumnLabel_%1").arg(key))
            : nullptr;
    return label ? label->property("text").toString() : QString{};
  };
  const bool parameterEngineeringLabelsReady =
      parameterLabelText(QStringLiteral("virtualInertia")) ==
          QStringLiteral("Virtual inertia · s") &&
      parameterLabelText(QStringLiteral("dampingCoefficient")) ==
          QStringLiteral("Damping coefficient") &&
      parameterLabelText(QStringLiteral("reactiveDroopCutoffHz")) ==
          QStringLiteral("Reactive droop cutoff · Hz") &&
      parameterLabelText(QStringLiteral("pllKp")) ==
          QStringLiteral("PLL proportional gain");
  // The GFM is in the Converters tab. The preceding parameter editor check
  // leaves the table on Lines, where this row is filtered out.
  if (window) {
    window->setProperty("parameterTableTabIndex", 5);
    window->setProperty("parameterTableSearch", ssnGfm);
    QCoreApplication::processEvents();
  }
  QQuickItem *gfmInertiaCell =
      parameterWindow
          ? findVisualItem(
                parameterWindow->contentItem(),
                QStringLiteral("parameterTableCell_%1_virtualInertia")
                    .arg(ssnGfm))
          : nullptr;
  if (gfmInertiaCell) {
    gfmInertiaCell->setProperty("editing", true);
    QCoreApplication::processEvents();
  }
  QQuickItem *gfmInertiaInput =
      parameterWindow
          ? findVisualItem(
                parameterWindow->contentItem(),
                QStringLiteral("parameterTableValue_%1_virtualInertia")
                    .arg(ssnGfm))
          : nullptr;
  if (gfmInertiaInput) {
    gfmInertiaInput->forceActiveFocus();
    QCoreApplication::processEvents();
    gfmInertiaInput->setProperty("text", QStringLiteral("0.25"));
    QMetaObject::invokeMethod(gfmInertiaInput, "editingFinished");
    QCoreApplication::processEvents();
  }
  double gfmVirtualInertia = std::numeric_limits<double>::quiet_NaN();
  for (const QVariant &componentValue :
       controller.configuration()
           .value(QStringLiteral("emt3Components"))
           .toList()) {
    const QVariantMap component = componentValue.toMap();
    if (component.value(QStringLiteral("id")).toString() == ssnGfm)
      gfmVirtualInertia = component.value(QStringLiteral("parameters"))
                              .toMap()
                              .value(QStringLiteral("virtualInertia"))
                              .toDouble();
  }
  const bool parameterGfmEditCommits =
      gfmInertiaInput && std::abs(gfmVirtualInertia - 0.25) < 1e-12;
  if (window) {
    window->setProperty("parameterTableTabIndex", 2);
    window->setProperty("parameterTableSearch", QString{});
    window->setProperty("parameterTableSelection",
                        QVariantMap{{ssnInductor, true}, {bulkInductor, true}});
    QCoreApplication::processEvents();
  }
  QQuickItem *bulkEditButton =
      parameterWindow
          ? findVisualItem(parameterWindow->contentItem(),
                           QStringLiteral("bulkParameterEditButton"))
          : nullptr;
  if (bulkEditButton)
    QMetaObject::invokeMethod(bulkEditButton, "click");
  QCoreApplication::processEvents();
  QObject *bulkEditDialog = engine.rootObjects().first()->findChild<QObject *>(
      QStringLiteral("parameterBulkEditDialog"));
  QObject *bulkPreview = engine.rootObjects().first()->findChild<QObject *>(
      QStringLiteral("bulkParameterPreview"));
  QObject *bulkKeyBox = engine.rootObjects().first()->findChild<QObject *>(
      QStringLiteral("bulkParameterKey"));
  QObject *bulkAmount = engine.rootObjects().first()->findChild<QObject *>(
      QStringLiteral("bulkParameterAmount"));
  QObject *bulkApply = engine.rootObjects().first()->findChild<QObject *>(
      QStringLiteral("applyBulkParameterEdit"));
  const bool bulkEditPreviewReady =
      bulkEditButton && bulkEditButton->property("enabled").toBool() &&
      bulkEditDialog && bulkEditDialog->property("visible").toBool() &&
      bulkPreview &&
      bulkPreview->property("text").toString().contains(QChar(0x2192));
  bool bulkEditEngineeringUnitsReady = false;
  bool bulkEditAppliedThroughUi = false;
  bool bulkEditUiUndoReady = false;
  if (bulkKeyBox && bulkAmount && bulkApply && bulkPreview) {
    const QStringList bulkKeys = bulkKeyBox->property("model").toStringList();
    const int inductanceIndex = bulkKeys.indexOf(QStringLiteral("inductanceH"));
    if (inductanceIndex >= 0) {
      bulkKeyBox->setProperty("currentIndex", inductanceIndex);
      bulkAmount->setProperty("text", QStringLiteral("4"));
      QCoreApplication::processEvents();
      const QString preview = bulkPreview->property("text").toString();
      bulkEditEngineeringUnitsReady =
          preview.contains(QStringLiteral("mH")) &&
          preview.contains(QStringLiteral("→ 4 mH"));
      const double previousSsnInductance = inductorValue(ssnInductor);
      const double previousBulkInductance = inductorValue(bulkInductor);
      QMetaObject::invokeMethod(bulkApply, "click");
      QCoreApplication::processEvents();
      bulkEditAppliedThroughUi =
          std::abs(inductorValue(ssnInductor) - 0.004) < 1e-12 &&
          std::abs(inductorValue(bulkInductor) - 0.004) < 1e-12;
      if (bulkEditAppliedThroughUi) {
        controller.undo();
        QCoreApplication::processEvents();
        bulkEditUiUndoReady =
            std::abs(inductorValue(ssnInductor) - previousSsnInductance) <
                1e-12 &&
            std::abs(inductorValue(bulkInductor) - previousBulkInductance) <
                1e-12;
      }
    }
  }
  if (bulkEditDialog)
    QMetaObject::invokeMethod(bulkEditDialog, "close");
  const bool gfmSettingsGenerated =
      generatedSource.contains(
          QStringLiteral("setGridCurrentFeedforward(0.125)")) &&
      generatedSource.contains(QStringLiteral("setVirtualImpedance(3, -4)")) &&
      generatedSource.contains(
          QStringLiteral("      0.75, 502.6548245743669,"));
  const int feedforwardCall =
      generatedSource.indexOf(QStringLiteral("setGridCurrentFeedforward"));
  const QString gfmSettingsSnippet =
      feedforwardCall >= 0
          ? generatedSource.mid(
                feedforwardCall,
                generatedSource.indexOf(QLatin1Char('\n'), feedforwardCall) -
                    feedforwardCall + 1)
          : QStringLiteral("<missing>");
  const bool ssnBlocksReady =
      !ssnInductor.isEmpty() && !ssnCapacitor.isEmpty() &&
      generatedSource.contains(QStringLiteral("EMT::Ph3::SSN::Inductor")) &&
      generatedSource.contains(QStringLiteral("EMT::Ph3::SSN::Capacitor")) &&
      generatedSource.contains(
          QStringLiteral("EMT::Ph3::SSN::ImpedanceLoad")) &&
      generatedSource.contains(QStringLiteral("EMT::Ph3::SSN::PiLine")) &&
      generatedSource.contains(
          QStringLiteral("EMT::Ph3::SSN::Full_Serial_RLC")) &&
      generatedSource.contains(QStringLiteral("EMT::Ph3::SSN_GFM")) &&
      gfmFeedforwardEditable && gfmVirtualResistanceEditable &&
      gfmVirtualReactanceEditable && gfmActiveDampingEditable &&
      gfmPowerFilterCutoffEditable && gfmSettingsGenerated &&
      invalidGfmResistanceRejected && invalidGfmFilterRejected &&
      invalidGfmPowerFilterRejectedByEditor && ssnGovernorEditorWorks &&
      fullOrderGovernorEditorWorks &&
      generatedSource.contains(QStringLiteral("EMT::Ph3::SSN_GFL")) &&
      generatedSource.contains(QStringLiteral("EMT::Ph3::SSN_GFL_Split")) &&
      generatedSource.contains(
          QStringLiteral("EMT::Ph3::AvVoltSourceInverterStateSpace")) &&
      generatedSource.contains(QStringLiteral("0.0015")) &&
      generatedSource.contains(
          QStringLiteral("EMT::Ph3::SSN::SynchronGenerator4Order")) &&
      generatedSource.contains(
          QStringLiteral("setParametersOperationalPerUnit")) &&
      !generatedSource.contains(QStringLiteral("EMT::Ph3::GFL::")) &&
      !generatedSource.contains(
          QStringLiteral("EMT::Ph3::AvVoltageSourceInverterDQ")) &&
      !generatedSource.contains(
          QStringLiteral("EMT::Ph3::SynchronGeneratorTrStab")) &&
      !generatedSource.contains(
          QStringLiteral("EMT::Ph3::SynchronGenerator4OrderPCM")) &&
      !generatedSource.contains(
          QStringLiteral("EMT::Ph3::SynchronGeneratorIdeal")) &&
      !generatedSource.contains(
          QStringLiteral("EMT::Ph3::VSIVoltageControlVCO")) &&
      generatedSource.contains(
          QStringLiteral("Matrix::Identity(3, 3) * 0.5")) &&
      generatedSource.contains(
          QStringLiteral("Matrix::Identity(3, 3) * 1.0000000000000001e-05"));
  const bool passed =
      freshStartupIdle && busDeleteReady && fileMenuReady &&
      starterModelReady && starterSimulationReady && ieee9TimingControlsReady &&
      configurationEscapeCancels && propertyEscapeCancels &&
      eventTimeEscapeCancels && eventValueEscapeCancels &&
      invalidEventTimesRejected && midRunEventTimeAccepted &&
      commaEventTimeAccepted && eventTimeSurvivesSetpointEdit &&
      editableNetworkTimingControlsReady &&
      editableComponentParameterWriteback && editableNetworkCaseControlsReady &&
      blankEmtTimingControlsReady && eventsPopoverReady &&
      settingsPopoverReady && invalidEmtCaseRejected &&
      canvasAppearanceApplied && paletteReady && modeSpecificPaletteReady &&
      topologyReady && ssnBlocksReady && ratioFollowsWindingVoltages &&
      inconsistentRatioRejected && caseRoundTripPassed &&
      parameterTableBusTabReady && parameterTableLineTabReady &&
      networkLibraryDataReady && networkLibraryPersistenceReady &&
      parameterTableFitsWindow && bulkEditApplied &&
      parameterEngineeringLabelsReady &&
      parameterInductorEngineeringLabelReady &&
      parameterInitialEngineeringValueReady && parameterGfmEditCommits &&
      parameterInvalidSingleEditRejected && bulkEditUndoReady &&
      bulkEditRedoReady && invalidBulkEditRejected && bulkEditPreviewReady &&
      bulkEditEngineeringUnitsReady && bulkEditAppliedThroughUi &&
      bulkEditUiUndoReady && parameterTypingDoesNotCommit &&
      parameterTabCommits && parameterEnterCommits && parameterEscapeCancels &&
      parameterNoopCommitPreservesPrecisionReady && recoveryDialogReady &&
      !ssnImpedanceLoad.isEmpty() && !ssnPiLine.isEmpty() &&
      !ssnRlc.isEmpty() && !ssnGfm.isEmpty() && !gfl.isEmpty() &&
      !ssnGfl.isEmpty() && !ssnGflSplit.isEmpty() && !averageDqVsi.isEmpty() &&
      !transientStabilityGenerator.isEmpty() && !stateSpaceVsi.isEmpty() &&
      !reducedOrderVbrGenerator.isEmpty() && !voltageControlVco.isEmpty() &&
      contextLoadEventsReady && contextGeneratorEventsReady &&
      contextInverterEventsReady && contextSwitchEventsReady &&
      gfmEventTargetParity && eventUiWorkflowsReady;
  const QString testError =
      QStringLiteral("std::runtime_error: diagnostics remain complete across "
                     "wrapped detail text: ") +
      QString(900, QLatin1Char('x'));
  controller.reportError(QStringLiteral("Verification error dialog"), testError,
                         QStringLiteral("Correct the test model."));
  QCoreApplication::processEvents();
  QObject *errorDialog = engine.rootObjects().first()->findChild<QObject *>(
      QStringLiteral("simulationErrorDialog"));
  QObject *errorDetails = engine.rootObjects().first()->findChild<QObject *>(
      QStringLiteral("simulationErrorDetails"));
  QObject *errorDetailsToggle =
      engine.rootObjects().first()->findChild<QObject *>(
          QStringLiteral("errorDetailsToggle"));
  if (errorDetailsToggle)
    QMetaObject::invokeMethod(errorDetailsToggle, "click");
  QCoreApplication::processEvents();
  const QStringList logs = controller.logs();
  const bool errorDialogReady =
      errorDialog && errorDetails &&
      errorDialog->property("visible").toBool() &&
      errorDetails->property("visible").toBool() &&
      errorDetails->property("text").toString() == testError &&
      errorDetailsToggle && !logs.isEmpty() && logs.front().contains(testError);
  if (errorDialog)
    QMetaObject::invokeMethod(errorDialog, "close");
  QObject *cppExportOptions =
      engine.rootObjects().first()->findChild<QObject *>(
          QStringLiteral("exportCppOptionsDialog"));
  QObject *integrateCppExportCheckBox =
      engine.rootObjects().first()->findChild<QObject *>(
          QStringLiteral("integrateCppExportCheckBox"));
  if (cppExportOptions)
    QMetaObject::invokeMethod(cppExportOptions, "open");
  QCoreApplication::processEvents();
  const bool standaloneCppExportDialogReady =
      cppExportOptions && cppExportOptions->property("visible").toBool() &&
      integrateCppExportCheckBox &&
      !integrateCppExportCheckBox->property("checked").toBool();
  if (integrateCppExportCheckBox)
    integrateCppExportCheckBox->setProperty("checked", true);
  QCoreApplication::processEvents();
  QObject *dpsimSourceRootField =
      engine.rootObjects().first()->findChild<QObject *>(
          QStringLiteral("dpsimSourceRootField"));
  QObject *chooseDpsimSourceRootButton =
      engine.rootObjects().first()->findChild<QObject *>(
          QStringLiteral("chooseDpsimSourceRootButton"));
  const bool integratedCppExportDialogReady =
      standaloneCppExportDialogReady && dpsimSourceRootField &&
      dpsimSourceRootField->property("visible").toBool() &&
      chooseDpsimSourceRootButton &&
      chooseDpsimSourceRootButton->property("visible").toBool();
  if (integrateCppExportCheckBox)
    integrateCppExportCheckBox->setProperty("checked", false);
  if (cppExportOptions)
    QMetaObject::invokeMethod(cppExportOptions, "close");
  if (networkLibrary)
    networkLibrary->setProperty("visible", true);
  QCoreApplication::processEvents();
  const bool networkLibraryVisible =
      networkLibraryDataReady && networkLibrary &&
      networkLibrary->property("visible").toBool() && networkLibraryList &&
      networkLibraryList->property("count").toInt() >= 4;
  if (networkLibrary)
    networkLibrary->setProperty("visible", false);
  const bool networkLibraryReady =
      networkLibraryDataReady && networkLibraryVisible;
  const bool cppExportOptionsReady =
      standaloneCppExportDialogReady && integratedCppExportDialogReady;
  const bool completePassed = passed && errorDialogReady &&
                              networkLibraryReady && cppExportOptionsReady;
  QTextStream(stdout)
      << "Blank EMT canvas UI: " << (completePassed ? "passed" : "failed")
      << " (palette " << (paletteReady ? "passed" : "failed") << " "
      << (modeSpecificPaletteReady ? "mode filters passed"
                                   : "mode filters failed")
      << "; " << defaultPaletteCount << "/"
      << (supportedDynamicPaletteCount + dcPaletteCount + 1)
      << " supported components by default; " << catalogCount
      << " EMT components, " << primaryCount
      << " registry-defined physical palette types; DP SSN mappings use Ph3 "
         "only; "
      << "physical groups expanded=" << passivesGroupStateInvoked << "/"
      << (!passivesGroupCollapsed.toBool()) << "/"
      << defaultPaletteGroups.size() << " groups"
      << "; aggregate checks core=" << passed
      << " error-dialog=" << errorDialogReady
      << " network-library=" << networkLibraryReady
      << " C++-export=" << cppExportOptionsReady
      << "; core detail ssn-blocks=" << ssnBlocksReady
      << " topology=" << topologyReady
      << " ratios=" << ratioFollowsWindingVoltages << "/"
      << inconsistentRatioRejected << " case-roundtrip=" << caseRoundTripPassed
      << " events=" << eventUiWorkflowsReady
      << " recovery=" << recoveryDialogReady
      << "; core prerequisites startup/menu/model/sim=" << freshStartupIdle
      << "/bus-delete=" << busDeleteReady << "/" << fileMenuReady << "/"
      << starterModelReady << "/" << starterSimulationReady
      << " timing=" << ieee9TimingControlsReady << "/"
      << editableNetworkTimingControlsReady << "/"
      << editableNetworkCaseControlsReady << "/" << blankEmtTimingControlsReady
      << " cancel=" << configurationEscapeCancels << "/"
      << propertyEscapeCancels << "/" << eventTimeEscapeCancels << "/"
      << eventValueEscapeCancels
      << " popovers/events/validation/appearance=" << eventsPopoverReady << "/"
      << settingsPopoverReady << "/" << invalidEventTimesRejected << "/"
      << midRunEventTimeAccepted << "/" << eventTimeSurvivesSetpointEdit
      << "/pending-time=" << pendingTimeDraftWasStored
      << "/escape-cleared=" << eventTimePendingWasCleared
      << "/comma-time=" << commaEventTimeAccepted
      << "/" << invalidEmtCaseRejected << "/" << canvasAppearanceApplied
      << "; core edits/persistence/network="
      << editableComponentParameterWriteback << "/" << caseRoundTripPassed
      << "/" << networkLibraryDataReady << "/" << networkLibraryPersistenceReady
      << "; starter model detail buses="
      << starterConfiguration.value(QStringLiteral("buses")).toList().size()
      << " components=" << starterComponents.size() << " first-title="
      << (starterComponents.isEmpty() ? QStringLiteral("<none>")
                                      : starterComponents.first()
                                            .toMap()
                                            .value(QStringLiteral("title"))
                                            .toString())
      << " starter-failure=" << starterFailure << "; "
      << paletteModeDiagnostics.join(QStringLiteral("; ")) << "; "
      << controller.configuration()
             .value(QStringLiteral("buses"))
             .toList()
             .size()
      << " connected buses; shared load/line parameter edits "
      << (editableComponentParameterWriteback ? "passed" : "failed")
      << "; top timing controls IEEE9/editable/EMT "
      << (ieee9TimingControlsReady && editableNetworkTimingControlsReady &&
                  blankEmtTimingControlsReady
              ? "passed"
              : "failed")
      << "; Settings Escape restores the uncommitted timestep "
      << configurationEscapeReport
      << "; Properties and Events Escape cancel edits "
      << (propertyEscapeCancels && eventTimeEscapeCancels &&
                  eventValueEscapeCancels
              ? "passed"
              : QStringLiteral("failed(property=%1,time=%2,value=%3)")
                    .arg(propertyEscapeCancels)
                    .arg(eventTimeEscapeCancels)
                    .arg(eventValueEscapeCancels))
      << " (time edit=" << eventTimeWasEdited << ", saved="
      << restoredLoadStep.value(QStringLiteral("timeSeconds")).toDouble()
      << ", field=" << eventTimeFieldAfterEscape
      << ", mid-run=" << midRunEventTimeAccepted
      << " (entered=" << midRunEventTimeWasEntered << ", saved="
      << midRunEvent.value(QStringLiteral("timeSeconds")).toDouble()
      << ", field=" << midRunEventTimeFieldText << "))"
      << "; event times at zero/end are rejected and reset "
      << (invalidEventTimesRejected ? "passed" : "failed")
      << "; Events and Settings popovers "
      << (eventsPopoverReady && settingsPopoverReady ? "passed" : "failed")
      << "; File menu " << (fileMenuReady ? "passed" : "failed")
      << "; guided EMT/PF initialization and plots "
      << (starterSimulationReady ? "passed" : "failed")
      << "; fresh GUI startup stays idle with no error dialog "
      << (freshStartupIdle ? "passed" : "failed")
      << (starterFailure.isEmpty() ? QString()
                                   : QStringLiteral(": ") + starterFailure)
      << "; invalid EMT case validation "
      << (invalidEmtCaseRejected ? "passed" : "failed")
      << "; live canvas settings "
      << (canvasAppearanceApplied ? "passed" : "failed")
      << "; zero-value warning " << (topologyReady ? "present" : "missing")
      << "; transformer ratio updates "
      << (ratioFollowsWindingVoltages ? "passed" : "failed")
      << "; inconsistent turns ratio rejected "
      << (inconsistentRatioRejected ? "passed" : "failed")
      << "; save/load round trip "
      << (caseRoundTripPassed ? "passed" : "failed")
      << "; parameter table dock and category tabs "
      << (parameterTableBusTabReady && parameterTableLineTabReady ? "passed"
                                                                  : "failed")
      << "; Network Library window and IEEE39/IEEE118 entries "
      << (networkLibraryReady ? "passed" : "failed")
      << QStringLiteral(" (rows=%1, ieee39=%2, ieee118=%3, hvdc=%4/%5, "
                        "canvas=%6, search=%7, mode=%8)")
             .arg(networkLibraryList
                      ? networkLibraryList->property("count").toInt()
                      : -1)
             .arg(libraryHasIeee39)
             .arg(libraryHasIeee118)
             .arg(libraryHasHvdcMmc)
             .arg(libraryHasHvdcBuiltin)
             .arg(hvdcCanvasProjectionReady)
             .arg(networkLibrarySearchWorks)
             .arg(networkLibraryModeFilterWorks)
      << QStringLiteral("[%1]").arg(dynamicExampleIds.join(QLatin1Char(',')))
      << "; startup recovery choice "
      << (recoveryDialogReady ? "present" : "missing")
      << "; saved project library indexing "
      << (networkLibraryPersistenceReady ? "passed" : "failed") << " ("
      << networkLibraryPersistenceDetails << ")"
      << "; C++ export options and integration controls "
      << (cppExportOptionsReady ? "passed" : "failed")
      << "; parameter table fits without horizontal scrolling "
      << (parameterTableFitsWindow ? "passed" : "failed")
      << "; Parameter Overview engineering labels "
      << (parameterEngineeringLabelsReady &&
                  parameterInductorEngineeringLabelReady &&
                  parameterInitialEngineeringValueReady
              ? "passed"
              : "failed")
      << "; SSN GFM parameter edit "
      << (parameterGfmEditCommits
              ? QStringLiteral("passed")
              : QStringLiteral(
                    "failed(tab=%1,search=%2,cell=%3,input=%4,value=%5)")
                    .arg(
                        window
                            ? window->property("parameterTableTabIndex").toInt()
                            : -1)
                    .arg(window ? window->property("parameterTableSearch")
                                      .toString()
                                : QStringLiteral("<no-window>"))
                    .arg(gfmInertiaCell != nullptr)
                    .arg(gfmInertiaInput != nullptr)
                    .arg(gfmVirtualInertia, 0, 'g', 17))
      << "; invalid single-field inductance edit "
      << (parameterInvalidSingleEditRejected
              ? "rejected and reset"
              : QStringLiteral("failed(input=%1,cell=%2,text=%3,stored=%4)")
                    .arg(parameterInputFound)
                    .arg(findParameterCell() != nullptr)
                    .arg(invalidParameterEditorText)
                    .arg(storedValueAfterInvalidParameterEdit, 0, 'g', 17))
      << "; bulk parameter edit, undo/redo and preview "
      << (bulkEditApplied && bulkEditUndoReady && bulkEditRedoReady &&
                  invalidBulkEditRejected && bulkEditPreviewReady &&
                  bulkEditEngineeringUnitsReady && bulkEditAppliedThroughUi &&
                  bulkEditUiUndoReady
              ? "passed"
              : "failed")
      << "; edit typing/Tab/Escape behavior "
      << (parameterTypingDoesNotCommit && parameterTabCommits &&
                  parameterEnterCommits && parameterEscapeCancels
              ? "passed"
              : QStringLiteral(
                    "failed(no-refresh=%1,tab=%2,enter=%3,escape=%4)")
                        .arg(parameterTypingDoesNotCommit)
                        .arg(parameterTabCommits)
                        .arg(parameterEnterCommits)
                        .arg(parameterEscapeCancels) +
                    QStringLiteral(",field=%1,text=%2)")
                        .arg(parameterInputFound)
                        .arg(typedParameterEditorText))
      << "; unit-scaled no-op preserves stored precision "
      << (parameterNoopCommitPreservesPrecisionReady ? "passed" : "failed")
      << "; SSN passive blocks "
      << (ssnBlocksReady ? "wired and generated" : "missing")
      << " (GFM edit/export " << gfmFeedforwardEditable << "/"
      << gfmVirtualResistanceEditable << "/" << gfmVirtualReactanceEditable
      << ", GFM settings generated: " << gfmSettingsGenerated
      << ", invalid R/filter rejected: " << invalidGfmResistanceRejected << "/"
      << invalidGfmFilterRejected << ", source: " << gfmSettingsSnippet << ")"
      << "; SSN impedance load "
      << (!ssnImpedanceLoad.isEmpty() ? "generated" : "missing")
      << "; SSN PiLine " << (!ssnPiLine.isEmpty() ? "generated" : "missing")
      << "; SSN series RLC " << (!ssnRlc.isEmpty() ? "generated" : "missing")
      << "; SSN GFM " << (!ssnGfm.isEmpty() ? "generated" : "missing")
      << "; GFL family "
      << (!gfl.isEmpty() && !ssnGfl.isEmpty() && !ssnGflSplit.isEmpty()
              ? "generated"
              : "missing")
      << "; legacy average-value VSI mapped to SSN GFL "
      << (!averageDqVsi.isEmpty() ? "passed" : "missing")
      << "; state-space VSI "
      << (!stateSpaceVsi.isEmpty() ? "generated" : "missing")
      << "; legacy synchronous-generator aliases mapped to SSN 4th-order "
      << (!transientStabilityGenerator.isEmpty() &&
                  !reducedOrderVbrGenerator.isEmpty()
              ? "passed"
              : "missing")
      << "; voltage-control VCO mapped to SSN GFM "
      << (!voltageControlVco.isEmpty() ? "passed" : "missing")
      << "; component context events for loads/generators/inverters/switches "
      << (contextLoadEventsReady && contextGeneratorEventsReady &&
                  contextInverterEventsReady && contextSwitchEventsReady &&
                  gfmEventTargetParity && eventUiWorkflowsReady
              ? "passed"
              : "failed")
      << " (load-step/setpoint/switch edits "
      << (eventUiWorkflowsReady ? "passed" : "failed") << ")"
      << "; GFM target parity in DP/EMT "
      << (gfmEventTargetParity ? "passed" : "failed")
      << "; full error popup/log " << (errorDialogReady ? "passed" : "failed")
      << ")\n";
  return completePassed ? EXIT_SUCCESS : EXIT_FAILURE;
}
#endif
