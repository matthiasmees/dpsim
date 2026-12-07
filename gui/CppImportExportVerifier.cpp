// SPDX-License-Identifier: MPL-2.0

#include "CppImportExportVerifier.h"

#include "GuiController.h"

#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QMetaObject>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QTextStream>
#include <QTimer>
#include <QUrl>
#include <QVariantMap>

#include <chrono>
#include <thread>

int verifyCppImportExport(GuiController &controller,
                          QQmlApplicationEngine &engine) {
  auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
  QObject *parameterTableState =
      window ? window->property("parameterTableState").value<QObject *>()
             : nullptr;
  if (!parameterTableState) {
    QTextStream(stderr)
        << "C++ import/export verification: parameter table state missing\n";
    return EXIT_FAILURE;
  }
  const bool importMenuPresent =
      window &&
      window->findChild<QObject *>(QStringLiteral("importDpsimCppMenuItem"));
  const bool exportMenuPresent =
      window &&
      window->findChild<QObject *>(QStringLiteral("exportCppMenuItem"));
  const QDir sourceRoot(QDir(QStringLiteral(DPSIM_GUI_DATA_DIR))
                            .absoluteFilePath(QStringLiteral("../..")));
  int importableExampleCount = 0;
  int importedExampleCount = 0;
  QStringList failedExamples;
  for (const QVariant &value : controller.templates()) {
    const QVariantMap entry = value.toMap();
    const QString templateId = entry.value(QStringLiteral("id")).toString();
    if (!templateId.startsWith(QStringLiteral("cpp-")) ||
        !entry.value(QStringLiteral("hasSystemTopology")).toBool())
      continue;
    ++importableExampleCount;
    const QString sourcePath =
        QFileInfo(sourceRoot.absoluteFilePath(
                      entry.value(QStringLiteral("source")).toString()))
            .canonicalFilePath();
    if (sourcePath.isEmpty()) {
      failedExamples << templateId + QStringLiteral(" (source missing)");
      continue;
    }
    controller.importDpsimCpp(QUrl::fromLocalFile(sourcePath));
    bool previewStarted = controller.previewing();
    const auto previewDeadline =
        std::chrono::steady_clock::now() + std::chrono::seconds(30);
    QVariantMap importedTopology;
    while (std::chrono::steady_clock::now() < previewDeadline) {
      QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
      previewStarted = previewStarted || controller.previewing();
      importedTopology = controller.configuration()
                             .value(QStringLiteral("genericTopology"))
                             .toMap();
      const bool topologyReady =
          !importedTopology.value(QStringLiteral("buses")).toList().isEmpty() &&
          !importedTopology.value(QStringLiteral("components"))
               .toList()
               .isEmpty();
      if ((topologyReady || previewStarted) && !controller.previewing())
        break;
      if (!previewStarted && controller.templateId() != templateId &&
          previewDeadline - std::chrono::steady_clock::now() <
              std::chrono::seconds(29))
        break;
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
    importedTopology = controller.configuration()
                           .value(QStringLiteral("genericTopology"))
                           .toMap();
    const bool imported =
        controller.templateId() == templateId &&
        !importedTopology.value(QStringLiteral("buses")).toList().isEmpty() &&
        !importedTopology.value(QStringLiteral("components"))
             .toList()
             .isEmpty() &&
        !controller.previewing();
    if (imported)
      ++importedExampleCount;
    else
      failedExamples
          << QStringLiteral(
                 "%1 (buses=%2, components=%3, previewing=%4, active=%5)")
                 .arg(templateId)
                 .arg(importedTopology.value(QStringLiteral("buses"))
                          .toList()
                          .size())
                 .arg(importedTopology.value(QStringLiteral("components"))
                          .toList()
                          .size())
                 .arg(controller.previewing())
                 .arg(controller.templateId());
  }
  const bool allExamplesImported =
      importableExampleCount > 0 &&
      importedExampleCount == importableExampleCount;
  controller.setTemplateId(QStringLiteral("cpp-DP_EMT_RL_SourceStep"));
  bool cppPreviewStarted = false;
  QVariantMap beforeCppLayout;
  const auto cppPreviewDeadline =
      std::chrono::steady_clock::now() + std::chrono::seconds(30);
  while (std::chrono::steady_clock::now() < cppPreviewDeadline) {
    QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
    cppPreviewStarted = cppPreviewStarted || controller.previewing();
    beforeCppLayout = controller.configuration()
                          .value(QStringLiteral("genericTopology"))
                          .toMap();
    if ((!beforeCppLayout.value(QStringLiteral("buses")).toList().isEmpty() &&
         !beforeCppLayout.value(QStringLiteral("components"))
              .toList()
              .isEmpty()) ||
        (cppPreviewStarted && !controller.previewing()))
      break;
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  beforeCppLayout = controller.configuration()
                        .value(QStringLiteral("genericTopology"))
                        .toMap();
  const QVariantList beforeCppBuses =
      beforeCppLayout.value(QStringLiteral("buses")).toList();
  controller.autoLayoutAsync(QString{}, 1600.0, 900.0);
  const auto cppLayoutDeadline =
      std::chrono::steady_clock::now() + std::chrono::seconds(60);
  while (controller.layouting() &&
         std::chrono::steady_clock::now() < cppLayoutDeadline) {
    QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
  const QVariantMap afterCppLayout =
      controller.configuration()
          .value(QStringLiteral("genericTopology"))
          .toMap();
  QVariant parameterRowsValue;
  const bool parameterRowsRead =
      QMetaObject::invokeMethod(parameterTableState, "allParameterTableRows",
                                Q_RETURN_ARG(QVariant, parameterRowsValue));
  const QVariantList parameterRows = parameterRowsValue.toList();
  bool hasImportedParameters = false;
  int parameterCategory = -1;
  for (const QVariant &rowValue : parameterRows) {
    const QVariantMap row = rowValue.toMap();
    if (!row.value(QStringLiteral("editable")).toList().isEmpty()) {
      hasImportedParameters = true;
      parameterCategory = row.value(QStringLiteral("category")).toInt();
      break;
    }
  }
  if (parameterCategory >= 0) {
    // Opening the overview on a C++ import should skip its empty bus tab
    // and land on the first class category with exposed parameter values.
    parameterTableState->setProperty("tabIndex", 0);
    parameterTableState->setProperty("windowVisible", true);
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
  }
  const int cxxOverviewTab = parameterTableState->property("tabIndex").toInt();
  QVariant parameterColumnsValue;
  const bool parameterColumnsRead =
      QMetaObject::invokeMethod(parameterTableState, "parameterTableColumns",
                                Q_RETURN_ARG(QVariant, parameterColumnsValue));
  const bool cxxLayoutApplied =
      !controller.layouting() &&
      afterCppLayout.value(QStringLiteral("buses")).toList().size() ==
          beforeCppBuses.size() &&
      !afterCppLayout.value(QStringLiteral("routes")).toMap().isEmpty() &&
      afterCppLayout.contains(QStringLiteral("canvasWidth"));
  const bool cxxParametersVisible =
      parameterRowsRead && hasImportedParameters && parameterColumnsRead &&
      !parameterColumnsValue.toList().isEmpty() &&
      cxxOverviewTab == parameterCategory &&
      window->findChild<QObject *>(QStringLiteral("parameterTableDock"));
  QTemporaryDir exportDirectory;
  controller.createStarterModel();
  const QString exportPath =
      exportDirectory.filePath(QStringLiteral("round-trip.cpp"));
  QEventLoop exportLoop;
  QObject::connect(&controller, &GuiController::cppExportingChanged,
                   &exportLoop, [&controller, &exportLoop]() {
                     if (!controller.cppExporting())
                       exportLoop.quit();
                   });
  QTimer::singleShot(60000, &exportLoop, &QEventLoop::quit);
  const bool exportStarted =
      exportDirectory.isValid() &&
      controller.exportCppAsync(QUrl::fromLocalFile(exportPath));
  if (controller.cppExporting())
    exportLoop.exec();
  const bool exported = exportStarted && !controller.cppExporting();
  QFile exportedFile(exportPath);
  const bool sourceLooksRunnable =
      exportedFile.open(QIODevice::ReadOnly | QIODevice::Text) &&
      exportedFile.readAll().contains("sim.setSystem(systemEMT)");
  const bool passed = allExamplesImported && cxxLayoutApplied &&
                      cxxParametersVisible && exported && sourceLooksRunnable &&
                      importMenuPresent && exportMenuPresent;
  QTextStream(stdout)
      << "DPsim C++ topology import and editable-canvas export: "
      << (passed ? "passed" : "failed") << " (imported " << importedExampleCount
      << "/" << importableExampleCount
      << ", C++ auto layout=" << cxxLayoutApplied
      << ", parameter overview=" << cxxParametersVisible
      << " (active tab=" << cxxOverviewTab << ")"
      << ", exported=" << exported
      << ", runnable source=" << sourceLooksRunnable
      << ", menu entries=" << importMenuPresent << "/" << exportMenuPresent
      << ", failures=" << failedExamples.join(QStringLiteral(", ")) << ")\n";
  return passed ? EXIT_SUCCESS : EXIT_FAILURE;
}
