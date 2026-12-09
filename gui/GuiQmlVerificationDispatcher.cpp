// SPDX-License-Identifier: MPL-2.0

#include "GuiQmlVerificationDispatcher.h"

#include "BenchmarkSwitchingVerifier.h"
#include "CimCanvasVerifier.h"
#include "CimSimulationVerifier.h"
#include "ComponentDropVerifier.h"
#include "ComponentPortConnectionVerifier.h"
#include "CppImportExportVerifier.h"
#include "CppImportPathVerifier.h"
#include "DpsimNetworkDcDpRunnerVerifier.h"
#include "DpsimNetworkDcEmtRunnerVerifier.h"
#include "DpsimNetworkSpRunnerVerifier.h"
#include "Emt3CanvasUiVerifier.h"
#include "EmtSimulationMatrixVerifier.h"
#include "EngineeringUnitsVerifier.h"
#include "GuiController.h"
#include "GuiSimRerunVerifier.h"
#include "GuiSymbolAssetsVerifier.h"
#include "Ieee118OpenVerifier.h"
#include "InProcessEmtCanvasVerifier.h"
#include "InverterSetpointEventsVerifier.h"
#include "LargeNetworkInteractionsVerifier.h"
#include "LayoutZoomStressVerifier.h"
#include "LoggingBehaviorVerifier.h"
#include "LoggingSettingsVerifier.h"
#include "PlotRenderCacheVerifier.h"
#include "PlotWorkspaceVerifier.h"
#include "PowerFlowRolesVerifier.h"
#include "ThemeConsistencyVerifier.h"

#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QMetaObject>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QTextStream>
#include <QUrl>

#include <chrono>
#include <exception>
#include <iostream>
#include <optional>
#include <string>
#include <thread>

std::optional<int>
dispatchGuiQmlVerifierCommands(GuiController &controller,
                               QQmlApplicationEngine &engine,
                               const QStringList &arguments) {
  if (arguments.contains(QStringLiteral("--verify-logging-checkbox"))) {
    return verifyLoggingCheckbox(controller, engine.rootObjects().first());
  }
  if (arguments.contains(QStringLiteral("--verify-sim-rerun")))
    return verifySimRerun(controller, arguments);
  if (const auto result = verifyCimSimulation(controller, engine, arguments))
    return *result;
  if (arguments.contains(QStringLiteral("--verify-cim-canvas")))
    return GuiCimCanvasVerifier::run(engine.rootObjects().first(), controller,
                                     arguments);
  if (arguments.contains(QStringLiteral("--verify-layout-menus"))) {
    QObject *root = engine.rootObjects().first();
    const QStringList expectedObjects{
        QStringLiteral("viewMenuButton"),
        QStringLiteral("viewMenu"),
        QStringLiteral("viewAutoLayoutAction"),
        QStringLiteral("canvasContextMenu"),
        QStringLiteral("canvasAddComponentAction"),
        QStringLiteral("canvasAutoLayoutAction")};
    for (const QString &objectName : expectedObjects)
      if (!root->findChild<QObject *>(objectName))
        throw std::runtime_error(
            ("Missing layout menu item " + objectName.toStdString()).c_str());
    const QStringList removedOptions{QStringLiteral("viewLayoutQuadratic"),
                                     QStringLiteral("viewLayoutLeftToRight"),
                                     QStringLiteral("viewLayoutTopToBottom"),
                                     QStringLiteral("canvasLayoutQuadratic"),
                                     QStringLiteral("canvasLayoutLeftToRight"),
                                     QStringLiteral("canvasLayoutTopToBottom")};
    for (const QString &objectName : removedOptions)
      if (root->findChild<QObject *>(objectName))
        throw std::runtime_error(
            ("Unexpected layout mode option " + objectName.toStdString())
                .c_str());
    QTextStream(stdout)
        << "View and canvas menus expose one auto layout action: passed\n";
    return EXIT_SUCCESS;
  }
  if (arguments.contains(QStringLiteral("--verify-symbol-assets")))
    return GuiSymbolAssetsVerifier::run(engine, controller, arguments);
  if (arguments.contains(QStringLiteral("--verify-inprocess-emt-canvas")))
    return InProcessEmtCanvasVerifier::run(arguments);
  if (arguments.contains(QStringLiteral("--verify-activity-severity"))) {
    return verifyActivitySeverity(controller);
  }
#ifdef DPSIM_GUI_ENABLE_QML_TESTS
  if (arguments.contains(QStringLiteral("--verify-brand-icon-theme"))) {
    QObject *root = engine.rootObjects().first();
    QObject *icon =
        root->findChild<QObject *>(QStringLiteral("dpsimBrandIcon"));
    const QString originalTheme = controller.theme();
    controller.setTheme(QStringLiteral("Light"));
    QCoreApplication::processEvents();
    const QString lightSource =
        icon ? icon->property("source").toUrl().toString() : QString{};
    controller.setTheme(QStringLiteral("Dark"));
    QCoreApplication::processEvents();
    const QString darkSource =
        icon ? icon->property("source").toUrl().toString() : QString{};
    controller.setTheme(originalTheme);
    const bool passed =
        lightSource.endsWith(QStringLiteral("dpsim_icon_light.png")) &&
        darkSource.endsWith(QStringLiteral("dpsim_icon_dark.png"));
    QTextStream(stdout) << "DPsim brand icon switches with Light/Dark theme: "
                        << (passed ? "passed" : "failed")
                        << " (light=" << lightSource << ", dark=" << darkSource
                        << ")\n";
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
  }
  if (arguments.contains(QStringLiteral("--verify-theme-consistency"))) {
    return verifyThemeConsistency(engine.rootObjects().first(), controller);
  }
  if (arguments.contains(QStringLiteral("--verify-plot-render-cache"))) {
    return verifyPlotRenderCache(
        qobject_cast<QQuickWindow *>(engine.rootObjects().first()));
  }
  if (arguments.contains(QStringLiteral("--verify-plot-workspace")))
    return verifyPlotWorkspace(controller, engine);
  if (arguments.contains(QStringLiteral("--verify-engineering-units")))
    return verifyEngineeringUnits(engine.rootObjects().first(), controller);
  if (arguments.contains(QStringLiteral("--verify-inverter-setpoint-events")))
    return verifyInverterSetpointEvents(
        arguments.contains(QStringLiteral("--skip-gfm")));
  if (arguments.contains(QStringLiteral("--verify-cpp-readonly-import"))) {
    QTemporaryDir directory;
    if (!directory.isValid())
      return EXIT_FAILURE;
    const QString inputPath =
        directory.filePath(QStringLiteral("standalone.cpp"));
    QFile input(inputPath);
    const QByteArray source =
        "#include <dpsim/Simulation.h>\nint main() { return 0; }\n";
    if (!input.open(QIODevice::WriteOnly) ||
        input.write(source) != source.size())
      return EXIT_FAILURE;
    input.close();
    controller.importDpsimCpp(QUrl::fromLocalFile(inputPath));
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    QObject *sourceView = window ? window->findChild<QObject *>(
                                       QStringLiteral("readOnlyCppSourceView"))
                                 : nullptr;
    const QVariantMap configuration = controller.configuration();
    const bool openedReadOnly =
        controller.templateId() == QStringLiteral("cpp-readonly") &&
        configuration.value(QStringLiteral("readOnlyCpp")).toBool() &&
        !configuration.contains(QStringLiteral("cppSourcePath")) &&
        configuration.value(QStringLiteral("cppSourceText")).toString() ==
            QString::fromUtf8(source) &&
        sourceView && sourceView->property("readOnly").toBool() &&
        sourceView->property("visible").toBool() &&
        controller.errorTitle().isEmpty();
    const QString projectPath =
        directory.filePath(QStringLiteral("standalone.sim"));
    const bool saved =
        openedReadOnly && controller.saveCase(QUrl::fromLocalFile(projectPath));
    controller.setTemplateId(QStringLiteral("emt3-canvas"));
    controller.setMode(QStringLiteral("EMT"));
    const bool sourceUnavailable = QFile::remove(inputPath);
    const bool loaded = saved && sourceUnavailable &&
                        controller.loadCase(QUrl::fromLocalFile(projectPath));
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    const QVariantMap restoredConfiguration = controller.configuration();
    const bool restoredReadOnly =
        loaded && controller.templateId() == QStringLiteral("cpp-readonly") &&
        restoredConfiguration.value(QStringLiteral("readOnlyCpp")).toBool() &&
        restoredConfiguration.value(QStringLiteral("cppSourceText"))
                .toString() == QString::fromUtf8(source) &&
        sourceView && sourceView->property("readOnly").toBool() &&
        sourceView->property("visible").toBool();
    const QString exportPath =
        directory.filePath(QStringLiteral("round-trip.cpp"));
    const bool exported = restoredReadOnly &&
                          controller.exportCpp(QUrl::fromLocalFile(exportPath));
    QFile output(exportPath);
    const bool roundTripped = exported && output.open(QIODevice::ReadOnly) &&
                              output.readAll() == source;
    const bool passed = openedReadOnly && saved && sourceUnavailable &&
                        restoredReadOnly && roundTripped;
    QTextStream(stdout) << "DPsim C++ source without SystemTopology "
                        << (passed ? "saved, reloaded without its source file, "
                                     "and round-tripped"
                                   : "failed")
                        << " (read-only editor="
                        << (sourceView &&
                            sourceView->property("readOnly").toBool())
                        << ", project saved/reloaded=" << saved << "/" << loaded
                        << ", source file absent=" << sourceUnavailable
                        << ", exact source round-trip=" << roundTripped
                        << ")\n";
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
  }
  if (arguments.contains(QStringLiteral("--verify-cim-cpp-export"))) {
    QTemporaryDir directory;
    if (!directory.isValid())
      return EXIT_FAILURE;
    controller.loadCimDemo(QStringLiteral("ieee39"));
    const QString outputPath = directory.filePath(QStringLiteral("ieee39.cpp"));
    const bool exported =
        controller.templateId() == QStringLiteral("cim-import") &&
        controller.exportCpp(QUrl::fromLocalFile(outputPath));
    QFile output(outputPath);
    const QByteArray source =
        output.open(QIODevice::ReadOnly) ? output.readAll() : QByteArray{};
    const bool runnableShape = source.contains("#include <DPsim.h>") &&
                               source.contains("SystemTopology") &&
                               source.contains("systemPF") &&
                               source.contains("PowerflowBusType::VD") &&
                               source.contains("systemEMT") &&
                               source.contains("sim.setSystem(systemEMT)");
    const QString generatedSource = QString::fromUtf8(source);
    const bool readableNames =
        generatedSource.contains(QStringLiteral("\"node1\"")) &&
        generatedSource.contains(QStringLiteral("\"node39\"")) &&
        generatedSource.contains(QStringLiteral("generator1")) &&
        generatedSource.contains(QStringLiteral("line1")) &&
        generatedSource.contains(QStringLiteral("transformer1")) &&
        generatedSource.contains(QStringLiteral("load1")) &&
        !QRegularExpression(
             QStringLiteral("[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-"
                            "[0-9a-f]{4}-[0-9a-f]{12}"),
             QRegularExpression::CaseInsensitiveOption)
             .match(generatedSource)
             .hasMatch();
    const bool passed = exported && runnableShape && readableNames &&
                        controller.errorTitle().isEmpty();
    QTextStream(stdout) << "Loaded IEEE 39 CIM network C++ export "
                        << (passed ? "passed" : "failed")
                        << " (exported=" << exported
                        << ", source bytes=" << source.size()
                        << ", runnable generated topology=" << runnableShape
                        << ", readable names=" << readableNames
                        << " [include=" << source.contains("#include <DPsim.h>")
                        << ", topology=" << source.contains("SystemTopology")
                        << ", PF=" << source.contains("systemPF")
                        << ", VD=" << source.contains("PowerflowBusType::VD")
                        << ", EMT=" << source.contains("systemEMT")
                        << ", setSystem="
                        << source.contains("sim.setSystem(systemEMT)") << "]"
                        << ", error=" << controller.errorDetails() << ")\n";
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
  }
  if (arguments.contains(QStringLiteral("--verify-ieee9-cpp-integration"))) {
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    QString sourceRootPath = qEnvironmentVariable("DPSIM_GUI_TEST_SOURCE_ROOT");
    if (sourceRootPath.isEmpty())
      sourceRootPath = QDir(QStringLiteral(DPSIM_GUI_DATA_DIR))
                           .absoluteFilePath(QStringLiteral("../.."));
    controller.setDpsimSourceRoot(sourceRootPath);
    QObject *optionsDialog = window
                                 ? window->findChild<QObject *>(
                                       QStringLiteral("exportCppOptionsDialog"))
                                 : nullptr;
    QObject *integrateCheckBox =
        window ? window->findChild<QObject *>(
                     QStringLiteral("integrateCppExportCheckBox"))
               : nullptr;
    const bool opened =
        optionsDialog && QMetaObject::invokeMethod(optionsDialog, "open");
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    const bool checkboxVisible =
        opened && optionsDialog->property("visible").toBool() &&
        integrateCheckBox && integrateCheckBox->property("visible").toBool();
    const bool toggled = checkboxVisible &&
                         QMetaObject::invokeMethod(integrateCheckBox, "toggle");
    QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
    const bool checked =
        toggled && integrateCheckBox->property("checked").toBool();
    controller.loadCimDemo(QStringLiteral("ieee9"));
    const QString outputPath =
        QDir::temp().filePath(QStringLiteral("ieee9_roundtrip.cpp"));
    const bool exported =
        checked &&
        controller.exportCpp(QUrl::fromLocalFile(outputPath), checked);
    const QDir sourceRoot(controller.dpsimSourceRoot());
    const QString integratedPath = sourceRoot.filePath(
        QStringLiteral("dpsim/examples/cxx/Imported/ieee9_roundtrip.cpp"));
    const QString importedCmakePath = sourceRoot.filePath(
        QStringLiteral("dpsim/examples/cxx/Imported/CMakeLists.txt"));
    QFile exportedFile(outputPath);
    QFile integratedFile(integratedPath);
    QFile importedCmake(importedCmakePath);
    const bool integrated =
        exported && exportedFile.open(QIODevice::ReadOnly) &&
        integratedFile.open(QIODevice::ReadOnly) &&
        exportedFile.readAll() == integratedFile.readAll() &&
        importedCmake.open(QIODevice::ReadOnly) &&
        importedCmake.readAll().contains("Imported_ieee9_roundtrip");
    if (integrated)
      controller.importDpsimCpp(QUrl::fromLocalFile(integratedPath));
    const bool importedInSameSession =
        controller.templateId() ==
            QStringLiteral("cpp-Imported_ieee9_roundtrip") &&
        controller.errorTitle().isEmpty();
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    const auto previewDeadline =
        std::chrono::steady_clock::now() + std::chrono::seconds(60);
    while (controller.previewing() &&
           std::chrono::steady_clock::now() < previewDeadline) {
      QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    const QVariantMap importedTopology =
        controller.configuration()
            .value(QStringLiteral("genericTopology"))
            .toMap();
    const bool topologyRendered =
        !importedTopology.value(QStringLiteral("buses")).toList().isEmpty() &&
        !importedTopology.value(QStringLiteral("components"))
             .toList()
             .isEmpty();
    const bool passed = checkboxVisible && checked && integrated &&
                        importedInSameSession && topologyRendered &&
                        controller.errorTitle().isEmpty();
    QTextStream(stdout)
        << "IEEE9 C++ integration option " << (passed ? "passed" : "failed")
        << " (checkbox visible=" << checkboxVisible << ", checked=" << checked
        << ", source and CMake registered=" << integrated
        << ", immediate import=" << importedInSameSession
        << ", topology buses/components="
        << importedTopology.value(QStringLiteral("buses")).toList().size()
        << "/"
        << importedTopology.value(QStringLiteral("components")).toList().size()
        << ", error=" << controller.errorDetails() << ")\n";
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
  }
  if (arguments.contains(QStringLiteral("--verify-cpp-import-path")))
    return verifyCppImportPath(controller, engine);
  if (arguments.contains(
          QStringLiteral("--verify-error-dismissal-on-cim-import"))) {
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    QObject *errorDialog = window ? window->findChild<QObject *>(
                                        QStringLiteral("simulationErrorDialog"))
                                  : nullptr;
    controller.reportError(
        QStringLiteral("Preview failed"),
        QStringLiteral("Test-only previous operation failure."),
        QStringLiteral("Dismiss this message."));
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    const bool shown = errorDialog && errorDialog->property("visible").toBool();
    const bool closed =
        shown && QMetaObject::invokeMethod(errorDialog, "close");
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    const bool cleared = controller.errorTitle().isEmpty() &&
                         controller.errorDetails().isEmpty();
    controller.loadCimDemo(QStringLiteral("ieee39"));
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    const bool imported =
        controller.templateId() == QStringLiteral("cim-import") &&
        controller.configuration()
                .value(QStringLiteral("buses"))
                .toList()
                .size() == 39 &&
        controller.errorTitle().isEmpty() && errorDialog &&
        !errorDialog->property("visible").toBool();
    const bool passed = shown && closed && cleared && imported;
    QTextStream(stdout)
        << "Error dismissal followed by successful IEEE39 CIM import "
        << (passed ? "passed" : "failed") << " (shown=" << shown
        << ", closed=" << closed << ", cleared=" << cleared
        << ", imported=" << imported << ", template=" << controller.templateId()
        << ", buses="
        << controller.configuration()
               .value(QStringLiteral("buses"))
               .toList()
               .size()
        << ", error=" << controller.errorTitle() << ")\n";
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
  }
  if (arguments.contains(QStringLiteral("--verify-ieee9-cpp-roundtrip"))) {
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    QString sourceRootPath = qEnvironmentVariable("DPSIM_GUI_TEST_SOURCE_ROOT");
    if (sourceRootPath.isEmpty())
      sourceRootPath = controller.dpsimSourceRoot();
    controller.setDpsimSourceRoot(sourceRootPath);
    const QDir sourceRoot(controller.dpsimSourceRoot());
    const QString importedPath = sourceRoot.filePath(
        QStringLiteral("dpsim/examples/cxx/Imported/ieee9_roundtrip.cpp"));
    controller.importDpsimCpp(QUrl::fromLocalFile(importedPath));
    const QString importedTemplate = controller.templateId();
    const bool openedAsRunnableExample =
        importedTemplate == QStringLiteral("cpp-Imported_ieee9_roundtrip") &&
        controller.errorTitle().isEmpty();
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    const auto previewDeadline =
        std::chrono::steady_clock::now() + std::chrono::seconds(40);
    while (controller.previewing() &&
           std::chrono::steady_clock::now() < previewDeadline) {
      QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    controller.setMode(QStringLiteral("EMT"));
    controller.runSimulation();
    const auto runDeadline =
        std::chrono::steady_clock::now() + std::chrono::minutes(3);
    while (controller.running() &&
           std::chrono::steady_clock::now() < runDeadline) {
      QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    const QVariantMap results = controller.results();
    const bool simulated =
        !controller.running() &&
        results.value(QStringLiteral("executionKind")).toString() ==
            QStringLiteral("standalone-cxx") &&
        !results.value(QStringLiteral("cancelled")).toBool() &&
        controller.status().contains(QStringLiteral("completed"),
                                     Qt::CaseInsensitive);
    const QVariantMap topology = controller.configuration()
                                     .value(QStringLiteral("genericTopology"))
                                     .toMap();
    const bool topologyRendered =
        !topology.value(QStringLiteral("buses")).toList().isEmpty() &&
        !topology.value(QStringLiteral("components")).toList().isEmpty();
    const bool passed =
        openedAsRunnableExample && topologyRendered && simulated;
    QTextStream(stdout)
        << "IEEE9 C++ import and GUI simulation "
        << (passed ? "passed" : "failed") << " (registered as "
        << importedTemplate << ", opened=" << openedAsRunnableExample
        << ", topology buses/components="
        << topology.value(QStringLiteral("buses")).toList().size() << "/"
        << topology.value(QStringLiteral("components")).toList().size()
        << ", simulated=" << simulated
        << ", samples=" << results.value(QStringLiteral("sampleCount")).toInt()
        << ", status=" << controller.status()
        << ", error=" << controller.errorDetails() << ", external log="
        << results.value(QStringLiteral("externalLog")).toString()
        << ", activity=" << controller.logs().join(QStringLiteral(" | "))
        << ")\n";
    Q_UNUSED(window);
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
  }
  if (arguments.contains(QStringLiteral("--verify-busbar-bend"))) {
    controller.setSymbolStyle(QStringLiteral("IEC"));
    QObject *root = engine.rootObjects().first();
    QObject *geometryState =
        root->property("canvasGeometryState").value<QObject *>();
    const auto bendFor = [geometryState](int rotation, QPointF busPoint,
                                         QPointF nextPoint) {
      const QVariantMap fixture{
          {QStringLiteral("id"), QStringLiteral("testBus")},
          {QStringLiteral("rotationDeg"), rotation}};
      QVariant result;
      if (!QMetaObject::invokeMethod(
              geometryState, "busConnectionBend",
              Q_RETURN_ARG(QVariant, result),
              Q_ARG(QVariant, QVariant::fromValue(fixture)),
              Q_ARG(QVariant, QVariant::fromValue(busPoint)),
              Q_ARG(QVariant, QVariant::fromValue(nextPoint))))
        return QPointF{};
      return result.toPointF();
    };
    const QPointF horizontalBend =
        bendFor(0, QPointF(100.0, 104.0), QPointF(132.0, 250.0));
    const QPointF verticalBend =
        bendFor(90, QPointF(104.0, 100.0), QPointF(250.0, 132.0));
    const bool passed = horizontalBend == QPointF(100.0, 250.0) &&
                        verticalBend == QPointF(250.0, 100.0);
    QTextStream(stdout)
        << "Busbar connections leave the midpoint perpendicularly: "
        << (passed ? "passed" : "failed")
        << " (horizontal=" << horizontalBend.x() << "," << horizontalBend.y()
        << "; vertical=" << verticalBend.x() << "," << verticalBend.y()
        << ")\n";
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
  }
  if (arguments.contains(QStringLiteral("--verify-power-flow-roles")))
    return verifyPowerFlowRoles(controller, engine);
  if (arguments.contains(QStringLiteral("--verify-built-in-cpp-export"))) {
    QTemporaryDir directory;
    if (!directory.isValid())
      return EXIT_FAILURE;
    int exampleCount = 0;
    int exportedCount = 0;
    QStringList failures;
    const QDir sourceRoot(QDir(QStringLiteral(DPSIM_GUI_DATA_DIR))
                              .absoluteFilePath(QStringLiteral("../..")));
    for (const QVariant &value : controller.templates()) {
      const QVariantMap entry = value.toMap();
      const QString id = entry.value(QStringLiteral("id")).toString();
      if (!id.startsWith(QStringLiteral("cpp-")))
        continue;
      ++exampleCount;
      const QString sourcePath =
          QFileInfo(sourceRoot.absoluteFilePath(
                        entry.value(QStringLiteral("source")).toString()))
              .canonicalFilePath();
      QFile source(sourcePath);
      const QString outputPath =
          directory.filePath(id + QStringLiteral(".cpp"));
      controller.setTemplateId(id);
      const bool exported =
          controller.exportCpp(QUrl::fromLocalFile(outputPath));
      QFile output(outputPath);
      const bool sameSource = !sourcePath.isEmpty() &&
                              source.open(QIODevice::ReadOnly) && exported &&
                              output.open(QIODevice::ReadOnly) &&
                              output.readAll() == source.readAll();
      if (sameSource)
        ++exportedCount;
      else
        failures << id;
    }
    const bool passed = exampleCount > 0 && exportedCount == exampleCount;
    QTextStream(stdout) << "Built-in C++ example export "
                        << (passed ? "passed" : "failed") << " ("
                        << exportedCount << "/" << exampleCount
                        << ", failures=" << failures.join(QStringLiteral(", "))
                        << ")\n";
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
  }
  if (arguments.contains(QStringLiteral("--verify-cpp-import-export")))
    return verifyCppImportExport(controller, engine);
  if (arguments.contains(QStringLiteral("--verify-ieee118-open")))
    return verifyIeee118Open(controller, engine);
  if (arguments.contains(QStringLiteral("--verify-benchmark-switching")))
    return verifyBenchmarkSwitching(controller, engine);
  if (arguments.contains(QStringLiteral("--verify-emt3-canvas-ui")))
    return verifyEmt3CanvasUi(controller, engine);
  if (arguments.contains(QStringLiteral("--verify-sp-ph1-ssn-runner")))
    return verifyDpsimNetworkSpRunner();
  if (arguments.contains(QStringLiteral("--verify-dc-emt-ssn-runner")))
    return verifyDpsimNetworkDcEmtRunner();
  if (arguments.contains(QStringLiteral("--verify-dc-dp-ssn-runner")))
    return verifyDpsimNetworkDcDpRunner();
  if (arguments.contains(
          QStringLiteral("--verify-component-port-connection"))) {
    return verifyComponentPortConnection(controller, engine);
  }
  if (arguments.contains(QStringLiteral("--verify-layout-zoom-stress"))) {
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    return verifyLayoutZoomStress(controller, window);
  }
  if (arguments.contains(
          QStringLiteral("--verify-large-network-interactions"))) {
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    return verifyLargeNetworkInteractions(controller, window);
  }
  if (arguments.contains(QStringLiteral("--verify-component-drop"))) {
    // Keep the benchmark fixture explicit instead of inheriting the last GUI
    // session's selected template.
    controller.setTemplateId(QStringLiteral("ieee9-pf"));
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    return verifyComponentDrop(controller, window);
  }
  if (arguments.contains(QStringLiteral("--verify-emt-simulation-matrix")))
    return verifyEmtSimulationMatrix(controller, engine);
#endif
  return std::nullopt;
}
