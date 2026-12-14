// SPDX-License-Identifier: MPL-2.0

#include "PlotWorkspaceVerifier.h"

#include "GuiController.h"
#include "GuiQmlTestSupport.h"

#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QMetaObject>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QTextStream>
#include <QTimer>
#include <QXmlStreamReader>
#include <QtTest/QTest>

#include <algorithm>
#include <cmath>
#include <stdexcept>

int verifyPlotWorkspace(GuiController &controller,
                        QQmlApplicationEngine &engine) {
  try {
    controller.setTemplateId(QStringLiteral("ieee39"));
    controller.setMode(QStringLiteral("EMT"));
    controller.setLoggingOption(QStringLiteral("voltageRms"), true);
    controller.setLoggingOption(QStringLiteral("currentRms"), true);
    controller.setConfigurationValue(QStringLiteral("timeStepSeconds"), 5e-5);
    controller.setConfigurationValue(QStringLiteral("simulationTimeSeconds"),
                                     0.005);
    const auto runAndWait = [&controller]() {
      // The QML canvas schedules its initial auto-layout after a template
      // change. Let that configuration update finish before starting a run
      // so the layout cannot invalidate the simulation result mid-flight.
      QCoreApplication::processEvents();
      if (controller.layouting()) {
        QEventLoop layoutLoop;
        QObject::connect(&controller, &GuiController::layoutingChanged,
                         &layoutLoop, [&controller, &layoutLoop]() {
                           if (!controller.layouting())
                             layoutLoop.quit();
                         });
        QTimer::singleShot(120000, &layoutLoop, &QEventLoop::quit);
        layoutLoop.exec();
        if (controller.layouting())
          throw std::runtime_error(
              "Timed out waiting for the plot-workspace canvas layout.");
      }
      QEventLoop loop;
      QObject::connect(&controller, &GuiController::runningChanged, &loop,
                       [&controller, &loop]() {
                         if (!controller.running())
                           loop.quit();
                       });
      QTimer::singleShot(120000, &loop, &QEventLoop::quit);
      controller.runSimulation();
      if (controller.running())
        loop.exec();
      if (controller.running() || !controller.errorTitle().isEmpty())
        throw std::runtime_error(
            controller.errorDetails().isEmpty()
                ? "Timed out waiting for the plot-workspace simulation."
                : controller.errorDetails().toStdString());
      QCoreApplication::processEvents();
      return controller.results();
    };
    const QVariantMap first = runAndWait();
    const QVariantList loads =
        controller.configuration().value(QStringLiteral("loads")).toList();
    if (loads.isEmpty())
      throw std::runtime_error("The plot-workspace fixture has no loads.");
    const QVariantMap firstLoad = loads.first().toMap();
    const QString loadId = firstLoad.value(QStringLiteral("id")).toString();
    controller.setComponentValue(
        QStringLiteral("load"), loadId, QStringLiteral("activePowerKw"),
        firstLoad.value(QStringLiteral("activePowerKw")).toDouble() * 1.35);
    const QVariantMap second = runAndWait();
    QObject *root = engine.rootObjects().first();
    QObject *plotWorkspaceState =
        root->property("plotWorkspaceState").value<QObject *>();
    if (!plotWorkspaceState)
      throw std::runtime_error("The plot workspace state is unavailable.");
    const QVariantList pickerSignals{
        QVariantMap{{QStringLiteral("name"),
                     QStringLiteral("Voltage RMS · pu · Node 10")},
                    {QStringLiteral("unit"), QStringLiteral("pu")}},
        QVariantMap{{QStringLiteral("name"),
                     QStringLiteral("Voltage RMS · pu · Node 2")},
                    {QStringLiteral("unit"), QStringLiteral("pu")}},
        QVariantMap{{QStringLiteral("name"),
                     QStringLiteral("Voltage at Load 1 at Bus 1")},
                    {QStringLiteral("unit"), QStringLiteral("V")}},
        QVariantMap{{QStringLiteral("name"),
                     QStringLiteral("Current RMS · A · line10 · Bus 10")},
                    {QStringLiteral("unit"), QStringLiteral("A")}},
        QVariantMap{{QStringLiteral("name"),
                     QStringLiteral("Current in Transformer Bus 1–Bus 4 · phase A")},
                    {QStringLiteral("unit"), QStringLiteral("A")}},
        QVariantMap{{QStringLiteral("name"),
                     QStringLiteral("Active power · generator2")},
                    {QStringLiteral("unit"), QStringLiteral("MW")}},
        QVariantMap{{QStringLiteral("name"),
                     QStringLiteral("Controller integrator state")},
                    {QStringLiteral("unit"), QStringLiteral("pu")}},
        QVariantMap{
            {QStringLiteral("name"), QStringLiteral("Frequency · generator1")},
            {QStringLiteral("unit"), QStringLiteral("Hz")}}};
    const QVariantList pickerSignalIndices{0, 1, 2, 3, 4, 5, 6, 7};
    const auto pickerModel = [&]() {
      QVariant result;
      const bool invoked = QMetaObject::invokeMethod(
          plotWorkspaceState, "signalPickerModel",
          Q_RETURN_ARG(QVariant, result),
          Q_ARG(QVariant, QVariant::fromValue(pickerSignals)),
          Q_ARG(QVariant, QVariant::fromValue(pickerSignalIndices)),
          Q_ARG(QVariant, QStringLiteral("plot-workspace-verifier")),
          Q_ARG(QVariant, QStringLiteral("EMT")));
      if (!invoked)
        throw std::runtime_error("Could not build the plot signal picker.");
      return result.toList();
    };
    const QVariantList collapsedPickerModel = pickerModel();
    bool signalCategoriesGrouped = collapsedPickerModel.size() == 5;
    bool voltageCategoryCollapsed = false;
    for (const QVariant &entry : collapsedPickerModel) {
      const QVariantMap row = entry.toMap();
      signalCategoriesGrouped = signalCategoriesGrouped &&
                                row.value(QStringLiteral("kind")).toString() ==
                                    QStringLiteral("category");
      if (row.value(QStringLiteral("label")).toString() ==
          QStringLiteral("Voltages")) {
        voltageCategoryCollapsed =
            !row.value(QStringLiteral("expanded")).toBool() &&
            row.value(QStringLiteral("count")).toInt() == 3;
      }
    }
    if (!signalCategoriesGrouped || !voltageCategoryCollapsed)
      throw std::runtime_error(
          "Plot signals were not grouped into initially folded categories.");
    if (!QMetaObject::invokeMethod(
            plotWorkspaceState, "toggleSignalCategory",
            Q_ARG(QVariant, QStringLiteral("plot-workspace-verifier")),
            Q_ARG(QVariant, QStringLiteral("Voltages"))))
      throw std::runtime_error("Could not expand the plot voltage category.");
    const QVariantList expandedVoltageModel = pickerModel();
    const QVariantList expectedVoltageIndices{2, 1, 0};
    QVariantList actualVoltageIndices;
    QStringList voltagePickerLabels;
    bool readingVoltageEntries = false;
    for (const QVariant &entry : expandedVoltageModel) {
      const QVariantMap row = entry.toMap();
      if (row.value(QStringLiteral("kind")).toString() ==
          QStringLiteral("category")) {
        readingVoltageEntries = row.value(QStringLiteral("label")).toString() ==
                                QStringLiteral("Voltages");
        continue;
      }
      if (readingVoltageEntries) {
        actualVoltageIndices.push_back(
            row.value(QStringLiteral("signalIndex")));
        voltagePickerLabels.push_back(
            row.value(QStringLiteral("label")).toString());
      }
    }
    if (actualVoltageIndices != expectedVoltageIndices ||
        voltagePickerLabels !=
            QStringList{QStringLiteral("Voltage at Load 1 at Bus 1"),
                        QStringLiteral("Bus 2"), QStringLiteral("Bus 10")})
      throw std::runtime_error(
          "Expanded voltage signals were not listed by numeric bus number.");
    if (!QMetaObject::invokeMethod(
            plotWorkspaceState, "toggleSignalCategory",
            Q_ARG(QVariant, QStringLiteral("plot-workspace-verifier")),
            Q_ARG(QVariant, QStringLiteral("Currents"))))
      throw std::runtime_error("Could not expand the plot current category.");
    const QVariantList expandedCurrentModel = pickerModel();
    bool transformerPhaseKeepsFullTerminals = false;
    for (const QVariant &entry : expandedCurrentModel) {
      const QVariantMap row = entry.toMap();
      transformerPhaseKeepsFullTerminals =
          transformerPhaseKeepsFullTerminals ||
          (row.value(QStringLiteral("kind")).toString() ==
               QStringLiteral("signal") &&
           row.value(QStringLiteral("label")).toString() ==
               QStringLiteral(
                   "Current in Transformer Bus 1–Bus 4 · phase A"));
    }
    if (!transformerPhaseKeepsFullTerminals)
      throw std::runtime_error(
          "Transformer phase-current labels did not retain both bus ends.");
    QCoreApplication::processEvents();
    const QVariantList recordedRuns = root->property("plotRuns").toList();
    if (first.value(QStringLiteral("plotSeries")).toList().isEmpty() ||
        second.value(QStringLiteral("plotSeries")).toList().isEmpty() ||
        recordedRuns.size() < 2) {
      QStringList recordedRunIds;
      for (const QVariant &run : recordedRuns)
        recordedRunIds.push_back(
            run.toMap().value(QStringLiteral("runId")).toString());
      throw std::runtime_error(
          QStringLiteral("The workspace did not retain results from both "
                         "simulation runs (first series=%1, second "
                         "series=%2, first ID=%3, second ID=%4, retained "
                         "runs=%5 [%6]).")
              .arg(first.value(QStringLiteral("plotSeries")).toList().size())
              .arg(second.value(QStringLiteral("plotSeries")).toList().size())
              .arg(first.value(QStringLiteral("runId")).toString(),
                   second.value(QStringLiteral("runId")).toString())
              .arg(recordedRuns.size())
              .arg(recordedRunIds.join(QStringLiteral(", ")))
              .toStdString());
    }
    const QVariantList secondSeries =
        second.value(QStringLiteral("plotSeries")).toList();
    const int secondSeriesCount = static_cast<int>(secondSeries.size());
    const auto firstSeriesForUnit = [&secondSeries](const QString &unit) {
      for (qsizetype i = 0; i < secondSeries.size(); ++i)
        if (secondSeries[i].toMap().value(QStringLiteral("unit")) == unit)
          return static_cast<int>(i);
      return -1;
    };
    const auto firstSeriesForPrefix = [&secondSeries](const QString &prefix) {
      for (qsizetype i = 0; i < secondSeries.size(); ++i)
        if (secondSeries[i]
                .toMap()
                .value(QStringLiteral("name"))
                .toString()
                .startsWith(prefix))
          return static_cast<int>(i);
      return -1;
    };
    const int expectedPrimary =
        firstSeriesForPrefix(QStringLiteral("Voltage RMS ·")) >= 0
            ? firstSeriesForPrefix(QStringLiteral("Voltage RMS ·"))
            : (firstSeriesForUnit(QStringLiteral("V")) >= 0
                   ? firstSeriesForUnit(QStringLiteral("V"))
                   : 0);
    const int expectedSecondary =
        firstSeriesForPrefix(QStringLiteral("Current RMS ·")) >= 0
            ? firstSeriesForPrefix(QStringLiteral("Current RMS ·"))
            : (firstSeriesForUnit(QStringLiteral("A")) >= 0
                   ? firstSeriesForUnit(QStringLiteral("A"))
                   : std::min(1, std::max(0, secondSeriesCount - 1)));
    if (root->property("genericPrimaryIndex").toInt() != expectedPrimary ||
        root->property("genericSecondaryIndex").toInt() != expectedSecondary)
      throw std::runtime_error(
          "Logged-signal defaults were not selected by PlotResultState.");

    QObject *plotResultState =
        root->property("plotResultState").value<QObject *>();
    if (!plotResultState)
      throw std::runtime_error("The plot result state is not exposed.");
    const int selectedSeriesIndex =
        secondSeries.size() > 1 ? 1 : (secondSeries.isEmpty() ? -1 : 0);
    if (selectedSeriesIndex >= 0) {
      const QString selectedSignalName = secondSeries[selectedSeriesIndex]
                                             .toMap()
                                             .value(QStringLiteral("name"))
                                             .toString();
      QVariant selectedSignal;
      if (selectedSignalName.isEmpty() ||
          !QMetaObject::invokeMethod(plotResultState,
                                     "selectGenericSeriesForComponent",
                                     Q_RETURN_ARG(QVariant, selectedSignal),
                                     Q_ARG(QVariant, selectedSignalName)) ||
          !selectedSignal.toBool() ||
          root->property("genericPrimaryIndex").toInt() != selectedSeriesIndex)
        throw std::runtime_error(
            "Component result selection did not update PlotResultState.");
    }
    const bool assignedFirstRun = QMetaObject::invokeMethod(
        plotWorkspaceState, "setTileConfiguration", Q_ARG(QVariant, 0),
        Q_ARG(QVariant, QStringLiteral("run")), Q_ARG(QVariant, 3));
    const bool assignedSecondRunComparison = QMetaObject::invokeMethod(
        plotWorkspaceState, "setTileConfiguration", Q_ARG(QVariant, 0),
        Q_ARG(QVariant, QStringLiteral("compareRun")), Q_ARG(QVariant, 1));
    if (!assignedFirstRun || !assignedSecondRunComparison)
      throw std::runtime_error(
          "Could not configure stable run assignments for a subplot.");
    const QVariantList configuredTilesBeforeThirdRun =
        root->property("plotTileConfigurations").toList();
    const QVariantMap tileBeforeThirdRun =
        configuredTilesBeforeThirdRun.isEmpty()
            ? QVariantMap{}
            : configuredTilesBeforeThirdRun.first().toMap();
    controller.setComponentValue(
        QStringLiteral("load"), loadId, QStringLiteral("activePowerKw"),
        firstLoad.value(QStringLiteral("activePowerKw")).toDouble() * 1.6);
    const QVariantMap third = runAndWait();
    QCoreApplication::processEvents();
    const QVariantList threeRecordedRuns = root->property("plotRuns").toList();
    const QVariantList tileConfigurations =
        root->property("plotTileConfigurations").toList();
    const QVariantMap firstTileConfiguration =
        tileConfigurations.isEmpty() ? QVariantMap{}
                                     : tileConfigurations.first().toMap();
    if (third.value(QStringLiteral("plotSeries")).toList().isEmpty() ||
        threeRecordedRuns.size() != 3 || tileConfigurations.isEmpty() ||
        firstTileConfiguration.value(QStringLiteral("run")).toInt() != 5 ||
        firstTileConfiguration.value(QStringLiteral("compareRun")).toInt() !=
            3 ||
        threeRecordedRuns[1].toMap().value(QStringLiteral("loaded")).toBool() ||
        !threeRecordedRuns[1]
             .toMap()
             .value(QStringLiteral("result"))
             .toMap()
             .isEmpty() ||
        threeRecordedRuns[2].toMap().value(QStringLiteral("runId")) !=
            first.value(QStringLiteral("runId")) ||
        threeRecordedRuns[1].toMap().value(QStringLiteral("runId")) !=
            second.value(QStringLiteral("runId"))) {
      QStringList retainedRunIds;
      for (const QVariant &run : threeRecordedRuns)
        retainedRunIds.push_back(
            run.toMap().value(QStringLiteral("runId")).toString());
      throw std::runtime_error(
          QStringLiteral("The third run did not preserve subplot run "
                         "assignments (series=%1, retained=%2 [%3], "
                         "tile before=%4/%5, after=%6/%7, "
                         "expected run IDs=%8/%9).")
              .arg(third.value(QStringLiteral("plotSeries")).toList().size())
              .arg(threeRecordedRuns.size())
              .arg(retainedRunIds.join(QStringLiteral(", ")))
              .arg(tileBeforeThirdRun.value(QStringLiteral("run")).toInt())
              .arg(tileBeforeThirdRun.value(QStringLiteral("compareRun"))
                       .toInt())
              .arg(firstTileConfiguration.value(QStringLiteral("run")).toInt())
              .arg(firstTileConfiguration.value(QStringLiteral("compareRun"))
                       .toInt())
              .arg(first.value(QStringLiteral("runId")).toString(),
                   second.value(QStringLiteral("runId")).toString())
              .toStdString());
    }
    if (!QMetaObject::invokeMethod(root, "openPlotWorkspace"))
      throw std::runtime_error("Could not open the plot workspace.");
    QCoreApplication::processEvents();
    QEventLoop archivedRunLoadLoop;
    QTimer archivedRunLoadPoll, archivedRunLoadTimeout;
    archivedRunLoadPoll.setInterval(20);
    archivedRunLoadTimeout.setSingleShot(true);
    const auto selectedTileRunsLoaded = [&root, &plotWorkspaceState]() {
      const QVariantList runs = root->property("plotRuns").toList();
      const QVariantList configurations =
          root->property("plotTileConfigurations").toList();
      QVariant assetsValue;
      if (runs.size() < 3 || configurations.isEmpty() ||
          !QMetaObject::invokeMethod(plotWorkspaceState, "workspaceRunAssets",
                                     Q_RETURN_ARG(QVariant, assetsValue)))
        return false;
      const QVariantList assets = assetsValue.toList();
      const QVariantMap configuration = configurations.first().toMap();
      const int runIndex = configuration.value(QStringLiteral("run")).toInt();
      const int compareRunIndex =
          configuration.value(QStringLiteral("compareRun")).toInt();
      const auto assetRunLoaded = [&runs, &assets](int assetIndex) {
        if (assetIndex < 0 || assetIndex >= assets.size())
          return false;
        const int runIndex = assets[assetIndex]
                                 .toMap()
                                 .value(QStringLiteral("runIndex"))
                                 .toInt();
        if (runIndex < 0 || runIndex >= runs.size())
          return false;
        const QVariantMap run = runs[runIndex].toMap();
        return run.value(QStringLiteral("loaded")).toBool() &&
               run.value(QStringLiteral("result"))
                       .toMap()
                       .value(QStringLiteral("runId")) ==
                   run.value(QStringLiteral("runId"));
      };
      return assetRunLoaded(runIndex) && assetRunLoaded(compareRunIndex);
    };
    QObject::connect(&archivedRunLoadPoll, &QTimer::timeout,
                     &archivedRunLoadLoop, [&]() {
                       if (selectedTileRunsLoaded())
                         archivedRunLoadLoop.quit();
                     });
    QObject::connect(&archivedRunLoadTimeout, &QTimer::timeout,
                     &archivedRunLoadLoop, &QEventLoop::quit);
    if (!selectedTileRunsLoaded()) {
      archivedRunLoadPoll.start();
      archivedRunLoadTimeout.start(10000);
      archivedRunLoadLoop.exec();
      archivedRunLoadPoll.stop();
    }
    if (!selectedTileRunsLoaded())
      throw std::runtime_error(
          "The Plot Workspace did not asynchronously load all selected "
          "archived runs.");
    QObject *workspace =
        root->findChild<QObject *>(QStringLiteral("plotWorkspaceWindow"));
    if (!workspace) {
      for (QObject *candidate : engine.rootObjects())
        if (candidate->objectName() == QStringLiteral("plotWorkspaceWindow"))
          workspace = candidate;
    }
    auto *workspaceWindow = qobject_cast<QQuickWindow *>(workspace);
    QQuickItem *tile = workspaceWindow
                           ? GuiQmlTestSupport::findVisualItem(
                                 workspaceWindow->contentItem(),
                                 QStringLiteral("plotWorkspaceTile_0"))
                           : nullptr;
    QQuickItem *chart = workspaceWindow
                            ? GuiQmlTestSupport::findVisualItem(
                                  workspaceWindow->contentItem(),
                                  QStringLiteral("plotWorkspaceResult_0"))
                            : nullptr;
    QQuickItem *secondChart = workspaceWindow
                                  ? GuiQmlTestSupport::findVisualItem(
                                        workspaceWindow->contentItem(),
                                        QStringLiteral("plotWorkspaceResult_1"))
                                  : nullptr;
    QQuickItem *timeStartField =
        workspaceWindow ? GuiQmlTestSupport::findVisualItem(
                              workspaceWindow->contentItem(),
                              QStringLiteral("plotWorkspaceTimeStart_0"))
                        : nullptr;
    QQuickItem *timeEndField =
        workspaceWindow ? GuiQmlTestSupport::findVisualItem(
                              workspaceWindow->contentItem(),
                              QStringLiteral("plotWorkspaceTimeEnd_0"))
                        : nullptr;
    QQuickItem *applyTimeRangeButton =
        workspaceWindow ? GuiQmlTestSupport::findVisualItem(
                              workspaceWindow->contentItem(),
                              QStringLiteral("plotWorkspaceApplyTimeRange_0"))
                        : nullptr;
    if (!workspace || !workspace->property("visible").toBool() || !tile)
      throw std::runtime_error(
          QStringLiteral("The separate plot window did not create its "
                         "subplot grid (window=%1, visible=%2, tile=%3).")
              .arg(workspace != nullptr)
              .arg(workspace && workspace->property("visible").toBool())
              .arg(tile != nullptr)
              .toStdString());
    if (!timeStartField || !timeEndField || !applyTimeRangeButton)
      throw std::runtime_error("The Plot Workspace did not create the "
                               "transient time-range controls.");
    QTemporaryDir exportFolder;
    const int temporaryImagesBefore =
        QDir::temp()
            .entryList({QStringLiteral("dpsim-plot-*.png")}, QDir::Files)
            .size();
    const QString pngPath =
        exportFolder.filePath(QStringLiteral("workspace.png"));
    QVariant exportStarted;
    if (!QMetaObject::invokeMethod(plotWorkspaceState, "exportWorkspace",
                                   Q_RETURN_ARG(QVariant, exportStarted),
                                   Q_ARG(QVariant, pngPath)) ||
        !exportStarted.toBool())
      throw std::runtime_error(
          "The plot workspace PNG export could not start.");
    QEventLoop exportLoop;
    QTimer exportPoll, exportTimeout;
    exportPoll.setInterval(40);
    exportTimeout.setSingleShot(true);
    QObject::connect(&exportPoll, &QTimer::timeout, &exportLoop,
                     [&exportLoop, &pngPath]() {
                       QFile image(pngPath);
                       if (image.exists() && image.size() > 16)
                         exportLoop.quit();
                     });
    QObject::connect(&exportTimeout, &QTimer::timeout, &exportLoop,
                     &QEventLoop::quit);
    exportPoll.start();
    exportTimeout.start(20000);
    exportLoop.exec();
    exportPoll.stop();
    exportTimeout.stop();
    QFile exportedImage(pngPath);
    if (!exportedImage.open(QIODevice::ReadOnly))
      throw std::runtime_error(
          "The plot workspace did not produce a PNG snapshot.");
    const QByteArray pngBytes = exportedImage.readAll();
    if (!pngBytes.startsWith(QByteArray::fromHex("89504e470d0a1a0a")))
      throw std::runtime_error(
          "The plot workspace did not produce a valid PNG.");
    const int temporaryImagesAfter =
        QDir::temp()
            .entryList({QStringLiteral("dpsim-plot-*.png")}, QDir::Files)
            .size();
    if (temporaryImagesAfter != temporaryImagesBefore)
      throw std::runtime_error(
          "Plot Workspace export left its temporary PNG in the system "
          "temporary folder.");
    const auto writePngFixture = [&pngBytes](const QString &path) {
      QFile fixture(path);
      if (!fixture.open(QIODevice::WriteOnly) ||
          fixture.write(pngBytes) != pngBytes.size())
        throw std::runtime_error("Could not create an image export fixture.");
    };
    const QString pdfInput =
        exportFolder.filePath(QStringLiteral("pdf-input.png"));
    const QString pdfPath =
        exportFolder.filePath(QStringLiteral("workspace.pdf"));
    writePngFixture(pdfInput);
    if (!controller.exportPlotWorkspaceImage(pdfInput, pdfPath))
      throw std::runtime_error("The plot workspace PDF export failed.");
    QFile exportedPdf(pdfPath);
    if (!exportedPdf.open(QIODevice::ReadOnly) ||
        !exportedPdf.read(5).startsWith(QByteArray("%PDF-")))
      throw std::runtime_error("The plot workspace PDF is invalid.");
    const QString svgInput =
        exportFolder.filePath(QStringLiteral("svg-input.png"));
    const QString svgPath =
        exportFolder.filePath(QStringLiteral("workspace.svg"));
    writePngFixture(svgInput);
    if (!controller.exportPlotWorkspaceImage(svgInput, svgPath))
      throw std::runtime_error("The plot workspace SVG export failed.");
    QFile exportedSvg(svgPath);
    if (!exportedSvg.open(QIODevice::ReadOnly))
      throw std::runtime_error("The plot workspace SVG was not written.");
    QXmlStreamReader svgReader(exportedSvg.readAll());
    bool foundSvgRoot = false;
    while (!svgReader.atEnd()) {
      svgReader.readNext();
      if (svgReader.isStartElement() &&
          svgReader.name() == QStringLiteral("svg"))
        foundSvgRoot = true;
    }
    if (svgReader.hasError() || !foundSvgRoot)
      throw std::runtime_error("The plot workspace SVG is invalid.");
    if (!chart ||
        !QMetaObject::invokeMethod(chart, "zoomX", Q_ARG(QVariant, 2.0)) ||
        !QMetaObject::invokeMethod(chart, "zoomY", Q_ARG(QVariant, 2.0)))
      throw std::runtime_error(
          "The workspace plot zoom controls are unavailable.");
    const double zoomedXSpan = chart->property("xViewEnd").toDouble() -
                               chart->property("xViewStart").toDouble();
    const double zoomedYSpan = chart->property("yViewEnd").toDouble() -
                               chart->property("yViewStart").toDouble();
    if (zoomedXSpan >= 1.0 || zoomedYSpan >= 1.0 ||
        !QMetaObject::invokeMethod(chart, "resetView"))
      throw std::runtime_error("Independent X/Y zoom or reset failed.");
    root->setProperty("plotWorkspaceSyncX", true);
    QMetaObject::invokeMethod(chart, "zoomX", Q_ARG(QVariant, 2.0));
    const bool synchronizedAxes =
        secondChart &&
        std::abs(secondChart->property("xViewStart").toDouble() -
                 chart->property("xViewStart").toDouble()) < 1e-9 &&
        std::abs(secondChart->property("xViewEnd").toDouble() -
                 chart->property("xViewEnd").toDouble()) < 1e-9;
    QMetaObject::invokeMethod(chart, "zoomY", Q_ARG(QVariant, 2.0));
    const bool yAxesRemainIndependent =
        secondChart &&
        std::abs(secondChart->property("yViewEnd").toDouble() -
                 secondChart->property("yViewStart").toDouble() - 1.0) < 1e-9;
    root->setProperty("plotWorkspaceSyncX", false);
    QMetaObject::invokeMethod(chart, "resetView");
    if (!synchronizedAxes || !yAxesRemainIndependent)
      throw std::runtime_error("Synchronized X axes or independent Y axes "
                               "did not behave correctly.");
    const bool rectangleZoomInvoked = QMetaObject::invokeMethod(
        chart, "zoomToRectangle",
        Q_ARG(QVariant, QVariant::fromValue(QPointF(85.0, 45.0))),
        Q_ARG(QVariant, QVariant::fromValue(QPointF(240.0, 130.0))));
    const bool rectangleZoomWorked =
        rectangleZoomInvoked &&
        chart->property("xViewEnd").toDouble() -
                chart->property("xViewStart").toDouble() <
            1.0 &&
        chart->property("yViewEnd").toDouble() -
                chart->property("yViewStart").toDouble() <
            1.0;
    QMetaObject::invokeMethod(chart, "resetView");
    if (!rectangleZoomWorked)
      throw std::runtime_error(
          "Rectangle zoom did not restrict the plot ranges.");
    QMetaObject::invokeMethod(
        plotWorkspaceState, "setTileConfiguration", Q_ARG(QVariant, 0),
        Q_ARG(QVariant, QStringLiteral("compareRun")), Q_ARG(QVariant, 1));
    QVariant signalListValue;
    QVariant overlayListValue;
    const bool signalsInvoked = QMetaObject::invokeMethod(
        plotWorkspaceState, "workspaceSignals",
        Q_RETURN_ARG(QVariant, signalListValue), Q_ARG(QVariant, 0));
    const bool overlaysInvoked = QMetaObject::invokeMethod(
        plotWorkspaceState, "tileOverlays",
        Q_RETURN_ARG(QVariant, overlayListValue), Q_ARG(QVariant, 0));
    if (!signalsInvoked || !overlaysInvoked ||
        signalListValue.toList().isEmpty() ||
        overlayListValue.toList().isEmpty())
      throw std::runtime_error(
          QStringLiteral("The workspace could not assign and compare plotted "
                         "signals (invoked=%1/%2, signals=%3, overlays=%4, "
                         "run=%5, compare=%6, loaded=%7/%8).")
              .arg(signalsInvoked)
              .arg(overlaysInvoked)
              .arg(signalListValue.toList().size())
              .arg(overlayListValue.toList().size())
              .arg(root->property("plotTileConfigurations")
                       .toList()
                       .first()
                       .toMap()
                       .value(QStringLiteral("run"))
                       .toInt())
              .arg(root->property("plotTileConfigurations")
                       .toList()
                       .first()
                       .toMap()
                       .value(QStringLiteral("compareRun"))
                       .toInt())
              .arg(root->property("plotRuns")
                       .toList()
                       .at(1)
                       .toMap()
                       .value(QStringLiteral("loaded"))
                       .toBool())
              .arg(root->property("plotRuns")
                       .toList()
                       .at(2)
                       .toMap()
                       .value(QStringLiteral("loaded"))
                       .toBool())
              .toStdString());
    QVariant primarySignalValue;
    if (!QMetaObject::invokeMethod(plotWorkspaceState, "tileSignal",
                                   Q_RETURN_ARG(QVariant, primarySignalValue),
                                   Q_ARG(QVariant, 0)))
      throw std::runtime_error(
          "The workspace could not read its selected transient signal.");
    const QVariantMap primarySignal = primarySignalValue.toMap();
    const QVariantList primaryTimes =
        primarySignal.value(QStringLiteral("times")).toList();
    if (primaryTimes.size() < 2)
      throw std::runtime_error(
          "The selected transient signal has no usable time range.");
    const double firstTime =
        primarySignal.value(QStringLiteral("timeStart"), primaryTimes.first())
            .toDouble();
    const double lastTime =
        primarySignal.value(QStringLiteral("timeEnd"), primaryTimes.last())
            .toDouble();
    const double requestedStart = firstTime + (lastTime - firstTime) * 0.2;
    const double requestedEnd = firstTime + (lastTime - firstTime) * 0.8;
    QVariant normalizedRangeValue;
    if (!QMetaObject::invokeMethod(plotWorkspaceState, "normalizedTimeRange",
                                   Q_RETURN_ARG(QVariant, normalizedRangeValue),
                                   Q_ARG(QVariant, primarySignalValue),
                                   Q_ARG(QVariant, requestedStart),
                                   Q_ARG(QVariant, requestedEnd)))
      throw std::runtime_error("The workspace could not normalize a selected "
                               "transient time range.");
    const QVariantMap normalizedRange = normalizedRangeValue.toMap();
    if (!normalizedRange.value(QStringLiteral("valid")).toBool() ||
        std::abs(normalizedRange.value(QStringLiteral("start")).toDouble() -
                 0.2) > 1e-6 ||
        std::abs(normalizedRange.value(QStringLiteral("end")).toDouble() -
                 0.8) > 1e-6)
      throw std::runtime_error(
          "The workspace transient time range did not map to its plot axes.");
    QVariant appliedTimeRangeValue;
    if (!QMetaObject::invokeMethod(
            plotWorkspaceState, "applyTileTimeRange",
            Q_RETURN_ARG(QVariant, appliedTimeRangeValue), Q_ARG(QVariant, 0),
            Q_ARG(QVariant, QVariant::fromValue(static_cast<QObject *>(chart))),
            Q_ARG(QVariant, requestedStart), Q_ARG(QVariant, requestedEnd)) ||
        !appliedTimeRangeValue.toBool() ||
        std::abs(chart->property("xViewStart").toDouble() - 0.2) > 1e-6 ||
        std::abs(chart->property("xViewEnd").toDouble() - 0.8) > 1e-6)
      throw std::runtime_error("Applying a transient time-range selection "
                               "did not update the subplot.");
    QVariant overlayOptionsValue;
    if (!QMetaObject::invokeMethod(plotWorkspaceState, "tileOverlayOptions",
                                   Q_RETURN_ARG(QVariant, overlayOptionsValue),
                                   Q_ARG(QVariant, 0)))
      throw std::runtime_error(
          "The workspace could not enumerate compatible overlays.");
    const QVariantList overlayOptions = overlayOptionsValue.toList();
    if (overlayOptions.size() < 2)
      throw std::runtime_error(
          "The transient fixture does not provide two compatible signals "
          "for a multi-signal subplot.");
    for (int optionIndex = 0; optionIndex < 2; ++optionIndex) {
      QVariant addedOverlay;
      if (!QMetaObject::invokeMethod(
              plotWorkspaceState, "addTileOverlay",
              Q_RETURN_ARG(QVariant, addedOverlay), Q_ARG(QVariant, 0),
              Q_ARG(QVariant, overlayOptions.at(optionIndex)
                                  .toMap()
                                  .value(QStringLiteral("index")))) ||
          !addedOverlay.toBool())
        throw std::runtime_error(
            "The workspace could not add a second signal to one subplot.");
    }
    QVariant selectedOverlayIndicesValue;
    QVariant multiOverlayListValue;
    if (!QMetaObject::invokeMethod(
            plotWorkspaceState, "tileOverlaySignalIndices",
            Q_RETURN_ARG(QVariant, selectedOverlayIndicesValue),
            Q_ARG(QVariant, 0)) ||
        selectedOverlayIndicesValue.toList().size() != 2 ||
        !QMetaObject::invokeMethod(
            plotWorkspaceState, "tileOverlays",
            Q_RETURN_ARG(QVariant, multiOverlayListValue),
            Q_ARG(QVariant, 0)) ||
        multiOverlayListValue.toList().size() < 3)
      throw std::runtime_error(
          "A subplot did not retain and render multiple signal overlays "
          "alongside its run comparison.");
    root->setProperty("plotWorkspaceRows", 1);
    root->setProperty("plotWorkspaceColumns", 2);
    const bool secondTileRunAssigned = QMetaObject::invokeMethod(
        plotWorkspaceState, "setTileConfiguration", Q_ARG(QVariant, 1),
        Q_ARG(QVariant, QStringLiteral("run")),
        Q_ARG(QVariant, firstTileConfiguration.value(QStringLiteral("run"))));
    QCoreApplication::processEvents();
    QVariant secondTileOverlayOptionsValue;
    if (!secondTileRunAssigned ||
        !QMetaObject::invokeMethod(
            plotWorkspaceState, "tileOverlayOptions",
            Q_RETURN_ARG(QVariant, secondTileOverlayOptionsValue),
            Q_ARG(QVariant, 1)) ||
        secondTileOverlayOptionsValue.toList().isEmpty())
      throw std::runtime_error(
          "The second subplot has no compatible overlay signal.");
    const int secondTileSignalIndex = secondTileOverlayOptionsValue.toList()
                                          .first()
                                          .toMap()
                                          .value(QStringLiteral("index"))
                                          .toInt();
    QVariant secondTileOverlayAdded;
    if (!QMetaObject::invokeMethod(
            plotWorkspaceState, "addTileOverlay",
            Q_RETURN_ARG(QVariant, secondTileOverlayAdded), Q_ARG(QVariant, 1),
            Q_ARG(QVariant, secondTileSignalIndex)) ||
        !secondTileOverlayAdded.toBool())
      throw std::runtime_error(
          "Could not add an overlay to the second subplot.");
    QCoreApplication::processEvents();
    QQuickItem *secondTileOverlayColor = GuiQmlTestSupport::findVisualItem(
        workspaceWindow->contentItem(),
        QStringLiteral("workspaceOverlayColor_1_0"));
    QQuickItem *secondTileOverlayRemove = GuiQmlTestSupport::findVisualItem(
        workspaceWindow->contentItem(),
        QStringLiteral("workspaceRemoveOverlay_1_0"));
    if (secondTileOverlayColor)
      secondTileOverlayColor->setProperty("currentIndex", 2);
    if (!secondTileOverlayColor || !secondTileOverlayRemove ||
        !QMetaObject::invokeMethod(secondTileOverlayColor, "activated",
                                   Qt::DirectConnection, Q_ARG(int, 2)))
      throw std::runtime_error(
          "The second subplot overlay controls were not available.");
    QVariant secondTileConfiguration;
    if (!QMetaObject::invokeMethod(
            plotWorkspaceState, "tileConfiguration",
            Q_RETURN_ARG(QVariant, secondTileConfiguration),
            Q_ARG(QVariant, 1)) ||
        secondTileConfiguration.toMap()
                .value(QStringLiteral("overlayColors"))
                .toMap()
                .value(QString::number(secondTileSignalIndex))
                .toString() != QStringLiteral("Blue"))
      throw std::runtime_error(
          "The second subplot overlay color was not applied to that tile.");
    if (!QMetaObject::invokeMethod(secondTileOverlayRemove, "clicked",
                                   Qt::DirectConnection))
      throw std::runtime_error(
          "The second subplot overlay remove action could not be invoked.");
    QVariant secondTileOverlayIndicesAfterRemove;
    if (!QMetaObject::invokeMethod(
            plotWorkspaceState, "tileOverlaySignalIndices",
            Q_RETURN_ARG(QVariant, secondTileOverlayIndicesAfterRemove),
            Q_ARG(QVariant, 1)) ||
        !secondTileOverlayIndicesAfterRemove.toList().isEmpty())
      throw std::runtime_error(
          "Removing a second-subplot overlay changed the wrong tile.");
    QVariant workspaceColumnsValue;
    const bool workspaceColumnsInvoked = QMetaObject::invokeMethod(
        plotWorkspaceState, "csvColumns",
        Q_RETURN_ARG(QVariant, workspaceColumnsValue));
    const QString csvPath =
        exportFolder.filePath(QStringLiteral("workspace.csv"));
    QVariant csvExportValue;
    const bool csvExportInvoked = QMetaObject::invokeMethod(
        plotWorkspaceState, "exportWorkspace",
        Q_RETURN_ARG(QVariant, csvExportValue), Q_ARG(QVariant, csvPath));
    if (!workspaceColumnsInvoked || workspaceColumnsValue.toList().isEmpty() ||
        !csvExportInvoked || !csvExportValue.toBool())
      throw std::runtime_error(
          "The selected Plot Workspace data could not be exported as CSV.");
    if (controller.plotWorkspaceCsvExporting()) {
      QEventLoop exportLoop;
      QTimer exportTimeout;
      exportTimeout.setSingleShot(true);
      QObject::connect(&controller,
                       &GuiController::plotWorkspaceCsvExportingChanged,
                       &exportLoop, [&controller, &exportLoop]() {
                         if (!controller.plotWorkspaceCsvExporting())
                           exportLoop.quit();
                       });
      QObject::connect(&exportTimeout, &QTimer::timeout, &exportLoop,
                       &QEventLoop::quit);
      exportTimeout.start(30000);
      exportLoop.exec();
      if (controller.plotWorkspaceCsvExporting())
        throw std::runtime_error(
            "The Plot Workspace CSV export did not finish in time.");
    }
    QFile exportedCsv(csvPath);
    if (!exportedCsv.open(QIODevice::ReadOnly | QIODevice::Text))
      throw std::runtime_error("The Plot Workspace CSV file was not written.");
    const QByteArray csvContents = exportedCsv.readAll();
    if (!csvContents.startsWith("Run,Plot,Time (s),Category,Value,Unit\n") ||
        csvContents.count('\n') < 2)
      throw std::runtime_error(
          "The Plot Workspace CSV did not contain its selected signal data.");
    const QString layoutName =
        QStringLiteral("workspace-test-%1").arg(QUuid::createUuid().toString());
    QMetaObject::invokeMethod(plotWorkspaceState, "setTileConfiguration",
                              Q_ARG(QVariant, 0),
                              Q_ARG(QVariant, QStringLiteral("plotColor")),
                              Q_ARG(QVariant, QStringLiteral("Purple")));
    QVariant plotColorValue;
    const bool colorSelectionWorked =
        QMetaObject::invokeMethod(plotWorkspaceState, "plotColorValue",
                                  Q_RETURN_ARG(QVariant, plotColorValue),
                                  Q_ARG(QVariant, QStringLiteral("Purple")));
    if (!colorSelectionWorked ||
        plotColorValue.value<QColor>() != QColor(QStringLiteral("#a65ad1")))
      throw std::runtime_error(
          "The workspace plot color choice was not applied.");
    root->setProperty("plotWorkspaceLayoutName", layoutName);
    root->setProperty("plotWorkspaceRows", 2);
    root->setProperty("plotWorkspaceColumns", 2);
    const bool layoutSaved = QMetaObject::invokeMethod(
        plotWorkspaceState, "saveCurrentPlotWorkspaceLayout");
    root->setProperty("selectedPlotWorkspaceLayout", layoutName);
    root->setProperty("plotWorkspaceRows", 1);
    const bool layoutLoaded = QMetaObject::invokeMethod(
        plotWorkspaceState, "loadSelectedPlotWorkspaceLayout");
    const QVariantMap savedLayout = controller.plotWorkspaceLayout(layoutName);
    const bool layoutRoundTrip =
        layoutSaved && layoutLoaded &&
        root->property("plotWorkspaceRows").toInt() == 2 &&
        controller.plotWorkspaceLayoutNames().contains(layoutName) &&
        savedLayout.value(QStringLiteral("rows")).toInt() == 2 &&
        savedLayout.value(QStringLiteral("tiles")).toList().size() == 4 &&
        savedLayout.value(QStringLiteral("tiles"))
                .toList()
                .first()
                .toMap()
                .value(QStringLiteral("plotColor"))
                .toString() == QStringLiteral("Purple");
    const bool layoutRemoved = QMetaObject::invokeMethod(
        plotWorkspaceState, "removeSelectedPlotWorkspaceLayout");
    if (!layoutRemoved)
      controller.removePlotWorkspaceLayout(layoutName);
    if (!layoutRoundTrip ||
        controller.plotWorkspaceLayoutNames().contains(layoutName))
      throw std::runtime_error(
          "Saved plot workspace layouts did not persist correctly.");
    QVariant workspaceStateValue;
    QObject *projectWorkspaceState =
        root->property("projectWorkspaceState").value<QObject *>();
    if (!projectWorkspaceState ||
        !QMetaObject::invokeMethod(projectWorkspaceState, "currentState",
                                   Q_RETURN_ARG(QVariant, workspaceStateValue)))
      throw std::runtime_error(
          "Could not capture the current plot run references.");
    controller.setWorkspaceState(workspaceStateValue.toMap());
    root->setProperty("plotRuns", QVariantList{});
    if (!QMetaObject::invokeMethod(projectWorkspaceState, "restore"))
      throw std::runtime_error(
          "Could not reload archived plot result references.");
    QCoreApplication::processEvents();
    const QVariantList restoredRunMetadata =
        root->property("plotRuns").toList();
    const int restoredRunIndex =
        qBound(0, firstTileConfiguration.value(QStringLiteral("run")).toInt(),
               restoredRunMetadata.size() - 1);
    const auto restoredSelectedRunLoaded = [&root, restoredRunIndex]() {
      const QVariantList runs = root->property("plotRuns").toList();
      return restoredRunIndex >= 0 && restoredRunIndex < runs.size() &&
             runs[restoredRunIndex]
                 .toMap()
                 .value(QStringLiteral("loaded"))
                 .toBool() &&
             !runs[restoredRunIndex]
                  .toMap()
                  .value(QStringLiteral("result"))
                  .toMap()
                  .value(QStringLiteral("plotSeries"))
                  .toList()
                  .isEmpty();
    };
    QEventLoop restoredRunLoadLoop;
    QTimer restoredRunLoadPoll, restoredRunLoadTimeout;
    restoredRunLoadPoll.setInterval(20);
    restoredRunLoadTimeout.setSingleShot(true);
    QObject::connect(
        &restoredRunLoadPoll, &QTimer::timeout, &restoredRunLoadLoop, [&]() {
          QVariant ignored;
          QMetaObject::invokeMethod(plotWorkspaceState, "workspaceRunResult",
                                    Q_RETURN_ARG(QVariant, ignored),
                                    Q_ARG(QVariant, restoredRunIndex));
          if (restoredSelectedRunLoaded())
            restoredRunLoadLoop.quit();
        });
    QObject::connect(&restoredRunLoadTimeout, &QTimer::timeout,
                     &restoredRunLoadLoop, &QEventLoop::quit);
    if (!restoredSelectedRunLoaded()) {
      restoredRunLoadPoll.start();
      restoredRunLoadTimeout.start(10000);
      restoredRunLoadLoop.exec();
      restoredRunLoadPoll.stop();
    }
    const QVariantList restoredRuns = root->property("plotRuns").toList();
    if (!restoredSelectedRunLoaded())
      throw std::runtime_error("The plot workspace did not asynchronously "
                               "restore the selected archived run data.");
    QVariantMap missingResultState = workspaceStateValue.toMap();
    QVariantList missingResultRuns =
        missingResultState.value(QStringLiteral("plotRuns")).toList();
    const int missingRunIndex =
        qBound(0, firstTileConfiguration.value(QStringLiteral("run")).toInt(),
               missingResultRuns.size() - 1);
    QVariantMap missingResultRun = missingResultRuns[missingRunIndex].toMap();
    missingResultRun.insert(QStringLiteral("resultReference"),
                            QStringLiteral("/missing/dpsim-result.json"));
    missingResultRuns[missingRunIndex] = missingResultRun;
    missingResultState.insert(QStringLiteral("plotRuns"), missingResultRuns);
    controller.setWorkspaceState(missingResultState);
    QCoreApplication::processEvents();
    const auto missingRunResolved = [&root, missingRunIndex]() {
      const QVariantList runs = root->property("plotRuns").toList();
      return missingRunIndex >= 0 && missingRunIndex < runs.size() &&
             runs[missingRunIndex]
                 .toMap()
                 .value(QStringLiteral("loaded"))
                 .toBool() &&
             !runs[missingRunIndex]
                  .toMap()
                  .value(QStringLiteral("available"))
                  .toBool();
    };
    QEventLoop missingRunLoop;
    QTimer missingRunPoll, missingRunTimeout;
    missingRunPoll.setInterval(20);
    missingRunTimeout.setSingleShot(true);
    QObject::connect(&missingRunPoll, &QTimer::timeout, &missingRunLoop, [&]() {
      if (missingRunResolved())
        missingRunLoop.quit();
    });
    QObject::connect(&missingRunTimeout, &QTimer::timeout, &missingRunLoop,
                     &QEventLoop::quit);
    if (!missingRunResolved()) {
      missingRunPoll.start();
      missingRunTimeout.start(10000);
      missingRunLoop.exec();
      missingRunPoll.stop();
    }
    QVariant emptyMessageValue;
    const bool emptyMessageRead = QMetaObject::invokeMethod(
        plotWorkspaceState, "tileEmptyMessage",
        Q_RETURN_ARG(QVariant, emptyMessageValue), Q_ARG(QVariant, 0));
    const QVariantList missingRestoredRuns =
        root->property("plotRuns").toList();
    if (!emptyMessageRead || missingRunIndex >= missingRestoredRuns.size() ||
        missingRestoredRuns[missingRunIndex]
            .toMap()
            .value(QStringLiteral("available"))
            .toBool() ||
        !emptyMessageValue.toString().contains(QStringLiteral("unavailable"),
                                               Qt::CaseInsensitive))
      throw std::runtime_error(
          "Missing archived plot data was not explained in the workspace.");
    const QVariantMap projectWorkspace{
        {QStringLiteral("rows"), 3},
        {QStringLiteral("columns"), 1},
        {QStringLiteral("syncX"), true},
        {QStringLiteral("leftPanelExpanded"), false},
        {QStringLiteral("resultsExpanded"), false},
        {QStringLiteral("canvasScale"), 1.25}};
    controller.setWorkspaceState(projectWorkspace);
    QTest::qWait(30);
    auto *mainWindow = qobject_cast<QQuickWindow *>(root);
    QQuickItem *mainCanvas =
        mainWindow
            ? GuiQmlTestSupport::findVisualItem(mainWindow->contentItem(),
                                                QStringLiteral("networkCanvas"))
            : nullptr;
    const bool projectStateApplied =
        root->property("plotWorkspaceRows").toInt() == 3 &&
        root->property("plotWorkspaceColumns").toInt() == 1 &&
        root->property("plotWorkspaceSyncX").toBool() &&
        !root->property("leftPanelExpanded").toBool() &&
        !root->property("resultsExpanded").toBool() && mainCanvas &&
        std::abs(mainCanvas->property("scaleFactor").toDouble() - 1.25) < 1e-9;
    if (!projectStateApplied)
      throw std::runtime_error("Loading project workspace state did not "
                               "restore its panels, plots, and canvas zoom.");
    QTextStream(stdout)
        << "Plot workspace retains three sequential runs with stable subplot "
           "comparisons, opens independent plots, "
           "overlays matching signals, exports selected CSV and PNG/PDF/SVG "
           "snapshots, saves layouts, restores project state, and supports "
           "axis zoom/reset: passed\n";
    return EXIT_SUCCESS;
  } catch (const std::exception &error) {
    QTextStream(stderr) << "Plot workspace verification failed: "
                        << error.what() << '\n';
    return EXIT_FAILURE;
  }
}
