#include "DpsimEmt3CaseGenerator.h"
#include "DpsimIeee9Runner.h"
#include "DpsimNetworkRunner.h"
#include "DpsimPowerFlow.h"
#include "GuiController.h"
#include "GuiOutputRetention.h"
#include "GuiPaths.h"
#include "NetworkValidator.h"
#include "SimulationAdapter.h"
#include "SimulationErrorDetails.h"
#include "SingleInstanceGuard.h"
#include "SvgSymbolImageProvider.h"

#include <dpsim-models/Config.h>

#include <QColor>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QGuiApplication>
#include <QImage>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QMouseEvent>
#include <QPointF>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlError>
#include <QQuickWindow>
#include <QRectF>
#include <QSet>
#include <QStandardPaths>
#include <QStyleHints>
#include <QTemporaryDir>
#include <QTextStream>
#include <QTimer>
#include <QUrl>
#include <QUuid>
#include <QXmlStreamReader>
#ifdef DPSIM_GUI_ENABLE_QML_TESTS
#include <QQuickItem>
#include <QtTest/QTest>
#endif

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <exception>
#include <functional>
#include <iostream>
#include <memory>
#include <thread>
#include <tuple>
#include <utility>
#include <vector>

#ifdef DPSIM_GUI_ENABLE_QML_TESTS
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
#endif

int main(int argc, char *argv[]) {
  QGuiApplication app(argc, argv);
  QGuiApplication::setApplicationName(QStringLiteral("DPsim GUI"));
  QGuiApplication::setOrganizationName(QStringLiteral("DPsim"));
  QGuiApplication::setDesktopFileName(QStringLiteral("dpsim-gui"));
  const int singleInstanceClientIndex = app.arguments().indexOf(
      QStringLiteral("--verify-single-instance-client"));
  if (singleInstanceClientIndex >= 0 &&
      app.arguments().size() > singleInstanceClientIndex + 1) {
    SingleInstanceGuard duplicate(
        app.arguments().at(singleInstanceClientIndex + 1));
    return duplicate.acquire() ==
                   SingleInstanceGuard::Outcome::ExistingActivated
               ? EXIT_SUCCESS
               : EXIT_FAILURE;
  }
  if (app.arguments().contains(QStringLiteral("--verify-single-instance"))) {
    const QString instanceId =
        QStringLiteral("single-instance-test-%1")
            .arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
    SingleInstanceGuard primary(instanceId);
    bool activationRequested = false;
    primary.setActivationHandler(
        [&activationRequested]() { activationRequested = true; });
    const auto primaryOutcome = primary.acquire();
    QProcess duplicateProcess;
    duplicateProcess.start(
        QCoreApplication::applicationFilePath(),
        {QStringLiteral("--verify-single-instance-client"), instanceId});
    if (!duplicateProcess.waitForStarted(5000)) {
      QTextStream(stderr) << "Single-instance client process did not start.\n";
      return EXIT_FAILURE;
    }
    QElapsedTimer timeout;
    timeout.start();
    while (duplicateProcess.state() != QProcess::NotRunning &&
           timeout.elapsed() < 5000) {
      QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
      duplicateProcess.waitForFinished(10);
    }
    if (duplicateProcess.state() != QProcess::NotRunning) {
      duplicateProcess.kill();
      duplicateProcess.waitForFinished(1000);
    }
    QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    const bool passed =
        primaryOutcome == SingleInstanceGuard::Outcome::Primary &&
        duplicateProcess.exitStatus() == QProcess::NormalExit &&
        duplicateProcess.exitCode() == EXIT_SUCCESS && activationRequested;
    QTextStream(stdout)
        << "Single-instance guard " << (passed ? "passed" : "failed")
        << " (second process activated the existing instance)\n";
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
  }
  if (app.arguments().contains(QStringLiteral("--verify-output-retention"))) {
    QTemporaryDir temporaryDirectory;
    if (!temporaryDirectory.isValid())
      return EXIT_FAILURE;
    const QDir root(temporaryDirectory.path());
    const QString resultsPath = root.filePath(QStringLiteral("results"));
    const QString emtPath = root.filePath(QStringLiteral("emt3-canvas"));
    const QString cxxPath = root.filePath(QStringLiteral("cxx-runs"));
    const QString archivesPath = root.filePath(QStringLiteral("plot-results"));
    if (!QDir().mkpath(resultsPath) || !QDir().mkpath(emtPath) ||
        !QDir().mkpath(cxxPath) || !QDir().mkpath(archivesPath))
      return EXIT_FAILURE;
    for (int i = 0; i < 12; ++i) {
      QFile file(
          QDir(resultsPath)
              .filePath(QStringLiteral("DPsimGUI_Editable_EMT_%1.csv").arg(i)));
      if (!file.open(QIODevice::WriteOnly) || file.write("data") != 4)
        return EXIT_FAILURE;
      file.close();
      file.setFileTime(QDateTime::fromSecsSinceEpoch(1000 + i),
                       QFileDevice::FileModificationTime);
    }
    for (int i = 0; i < 10; ++i) {
      for (const QString &parent : {emtPath, cxxPath}) {
        const QString path = QDir(parent).filePath(QString::number(i));
        if (!QDir().mkpath(path))
          return EXIT_FAILURE;
        QFile payload(QDir(path).filePath(QStringLiteral("run.csv")));
        if (!payload.open(QIODevice::WriteOnly) || payload.write("data") != 4)
          return EXIT_FAILURE;
      }
    }
    QFile archivedSnapshot(
        QDir(archivesPath).filePath(QStringLiteral("kept.json")));
    if (!archivedSnapshot.open(QIODevice::WriteOnly) ||
        archivedSnapshot.write("snapshot") != 8)
      return EXIT_FAILURE;
    const GuiOutputRetentionResult cleanup =
        GuiOutputRetention::prune(temporaryDirectory.path());
    const bool passed =
        cleanup.removedFiles == 2 && cleanup.removedDirectories == 4 &&
        QDir(resultsPath)
                .entryList({QStringLiteral("DPsimGUI_Editable_*.csv")},
                           QDir::Files)
                .size() == 10 &&
        QDir(emtPath).entryList(QDir::Dirs | QDir::NoDotAndDotDot).size() ==
            8 &&
        QDir(cxxPath).entryList(QDir::Dirs | QDir::NoDotAndDotDot).size() ==
            8 &&
        QFileInfo::exists(archivedSnapshot.fileName());
    QTextStream(stdout)
        << "Output retention " << (passed ? "passed" : "failed")
        << " (old generated files pruned; plot archive preserved)\n";
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
  }
  if (app.arguments().contains(QStringLiteral("--prune-generated-output"))) {
    const GuiOutputRetentionResult result = GuiOutputRetention::prune(
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
    QTextStream(stdout) << "Removed " << result.removedFiles
                        << " old result CSVs and " << result.removedDirectories
                        << " old run folders; freed "
                        << static_cast<double>(result.removedBytes) /
                               (1024.0 * 1024.0)
                        << " MiB. Saved plot snapshots were preserved.\n";
    return EXIT_SUCCESS;
  }
  const QStringList automatedPrefixes{
      QStringLiteral("--verify-"),  QStringLiteral("--run-"),
      QStringLiteral("--solve-"),   QStringLiteral("--list-"),
      QStringLiteral("--preview-"), QStringLiteral("--prune-")};
  const QStringList arguments = app.arguments();
  const bool automatedLaunch = std::any_of(
      arguments.cbegin() + 1, arguments.cend(),
      [&automatedPrefixes](const QString &argument) {
        return std::any_of(automatedPrefixes.cbegin(), automatedPrefixes.cend(),
                           [&argument](const QString &prefix) {
                             return argument.startsWith(prefix);
                           });
      });
  std::unique_ptr<SingleInstanceGuard> singleInstance;
  if (!automatedLaunch) {
    singleInstance =
        std::make_unique<SingleInstanceGuard>(QStringLiteral("dpsim-gui"));
    const SingleInstanceGuard::Outcome instanceOutcome =
        singleInstance->acquire();
    if (instanceOutcome == SingleInstanceGuard::Outcome::ExistingActivated)
      return EXIT_SUCCESS;
    if (instanceOutcome != SingleInstanceGuard::Outcome::Primary) {
      qCritical().noquote()
          << (singleInstance->errorString().isEmpty()
                  ? QStringLiteral("Another DPsim GUI instance is already "
                                   "open, but it could not be activated.")
                  : singleInstance->errorString());
      return EXIT_FAILURE;
    }
  }
  const int cimVerifyIndex =
      app.arguments().indexOf(QStringLiteral("--verify-cim-import"));
  if (cimVerifyIndex >= 0) {
    try {
      GuiController controller;
      QVariantList inputFiles;
      for (int i = cimVerifyIndex + 1; i < app.arguments().size(); ++i) {
        if (app.arguments()[i].startsWith(QLatin1Char('-')))
          break;
        inputFiles.push_back(QUrl::fromLocalFile(app.arguments()[i]));
      }
      const bool realProfiles = !inputFiles.isEmpty();
      if (realProfiles) {
        controller.importCimFiles(inputFiles);
      } else {
        const QString fixture =
            GuiPaths::dataFile(QStringLiteral("test-cim.xml"));
        controller.importCim(QUrl::fromLocalFile(fixture));
      }
      if (!controller.errorTitle().isEmpty())
        throw std::runtime_error((controller.errorTitle() +
                                  QStringLiteral(": ") +
                                  controller.errorDetails())
                                     .toStdString());
      const QVariantMap configuration = controller.configuration();
      const qsizetype busCount =
          configuration.value(QStringLiteral("buses")).toList().size();
      const qsizetype lineCount =
          configuration.value(QStringLiteral("lines")).toList().size();
      const qsizetype loadCount =
          configuration.value(QStringLiteral("loads")).toList().size();
      const QVariantList buses =
          configuration.value(QStringLiteral("buses")).toList();
      const QVariantList lines =
          configuration.value(QStringLiteral("lines")).toList();
      const QVariantList transformers =
          configuration.value(QStringLiteral("transformers")).toList();
      const QVariantList loads =
          configuration.value(QStringLiteral("loads")).toList();
      const QVariantList generators =
          configuration.value(QStringLiteral("generators")).toList();
      QSet<QString> busIds;
      for (const QVariant &busValue : buses) {
        const QVariantMap bus = busValue.toMap();
        const QString id = bus.value(QStringLiteral("id")).toString();
        const double voltage =
            bus.value(QStringLiteral("nominalVoltageV")).toDouble();
        if (id.isEmpty() || busIds.contains(id))
          throw std::runtime_error(
              ("CIM import produced an empty or duplicate bus id: " +
               id.toStdString())
                  .c_str());
        if (!std::isfinite(voltage) || voltage <= 0.0)
          throw std::runtime_error(
              ("CIM import produced an invalid nominal voltage for bus " +
               id.toStdString() + ": " + std::to_string(voltage))
                  .c_str());
        busIds.insert(id);
      }
      const auto verifyBranches = [&busIds](const QVariantList &branches,
                                            const QString &kind) {
        for (const QVariant &branchValue : branches) {
          const QVariantMap branch = branchValue.toMap();
          const QString from = branch.value(QStringLiteral("from")).toString();
          const QString to = branch.value(QStringLiteral("to")).toString();
          if (from.isEmpty() || to.isEmpty() || from == to ||
              !busIds.contains(from) || !busIds.contains(to))
            throw std::runtime_error(
                ("CIM " + kind.toStdString() +
                 " has missing or invalid terminal-to-bus connectivity.")
                    .c_str());
        }
      };
      verifyBranches(lines, QStringLiteral("line"));
      verifyBranches(transformers, QStringLiteral("transformer"));
      const QString sourceBus =
          configuration.value(QStringLiteral("sourceBus")).toString();
      const QString slackMachineId =
          configuration.value(QStringLiteral("slackMachineId")).toString();
      const double sourceVoltageKv =
          configuration.value(QStringLiteral("sourceVoltageKv")).toDouble();
      if (!busIds.contains(sourceBus) || slackMachineId.isEmpty() ||
          !std::isfinite(sourceVoltageKv) || sourceVoltageKv <= 0.0)
        throw std::runtime_error(
            "CIM import did not preserve a connected slack/reference machine.");
      const auto verifyDeviceBuses = [&busIds](const QVariantList &devices,
                                               const QString &kind) {
        for (const QVariant &deviceValue : devices) {
          const QVariantMap device = deviceValue.toMap();
          if (!busIds.contains(device.value(QStringLiteral("bus")).toString()))
            throw std::runtime_error(
                ("CIM " + kind.toStdString() +
                 " is disconnected from the imported bus topology.")
                    .c_str());
        }
      };
      verifyDeviceBuses(loads, QStringLiteral("load"));
      verifyDeviceBuses(generators, QStringLiteral("generator"));
      if (controller.templateId() != QStringLiteral("cim-import") ||
          busCount < 2 || (lineCount == 0 && transformers.isEmpty()) ||
          loadCount == 0)
        throw std::runtime_error(
            QStringLiteral("CIM import produced %1 buses, %2 lines, %3 loads; "
                           "status: %4; error: %5")
                .arg(busCount)
                .arg(lineCount)
                .arg(loadCount)
                .arg(controller.status(), controller.errorDetails())
                .toStdString());
      if (!realProfiles && (busCount != 2 || lineCount != 1 || loadCount != 1))
        throw std::runtime_error(
            "CIM fixture did not produce the expected network.");
      if (!realProfiles &&
          configuration.value(QStringLiteral("slackMachineId")).toString() !=
              QStringLiteral("external_grid"))
        throw std::runtime_error(
            "CIM fallback did not select the external network injection as "
            "the reference source.");
      if (realProfiles) {
        const bool hasValidTransformer = std::any_of(
            transformers.cbegin(), transformers.cend(), [](const QVariant &v) {
              const QVariantMap transformer = v.toMap();
              return transformer.value(QStringLiteral("nominalVoltagePrimaryV"))
                             .toDouble() > 0.0 &&
                     transformer
                             .value(QStringLiteral("nominalVoltageSecondaryV"))
                             .toDouble() > 0.0 &&
                     transformer.value(QStringLiteral("ratedPowerVA"))
                             .toDouble() > 0.0;
            });
        const bool hasEnergizedLoad =
            std::any_of(loads.cbegin(), loads.cend(), [](const QVariant &v) {
              return v.toMap()
                         .value(QStringLiteral("activePowerKw"))
                         .toDouble() > 0.0;
            });
        const bool hasRatedGenerator = std::any_of(
            generators.cbegin(), generators.cend(), [](const QVariant &v) {
              return v.toMap()
                         .value(QStringLiteral("ratedPowerVA"))
                         .toDouble() > 0.0;
            });
        if ((!transformers.isEmpty() && !hasValidTransformer) ||
            generators.isEmpty() || !hasRatedGenerator || !hasEnergizedLoad)
          throw std::runtime_error(
              "Real CGMES profiles did not map transformer nameplates, "
              "generator ratings, and load power into connected equipment.");
      }
      DpsimSimulationAdapter adapter;
      const QStringList modes =
          realProfiles
              ? QStringList{QStringLiteral("PF")}
              : QStringList{QStringLiteral("PF"), QStringLiteral("DP")};
      for (const QString &mode : modes) {
        const QVariantMap result =
            adapter.run(mode, controller.templateId(), configuration);
        const bool hasResults =
            mode == QStringLiteral("PF")
                ? !result.value(QStringLiteral("voltagePu")).toList().isEmpty()
                : !result.value(QStringLiteral("plotSeries"))
                       .toList()
                       .isEmpty();
        if (!hasResults)
          throw std::runtime_error(
              ("CIM import produced no " + mode.toStdString() + " plot data.")
                  .c_str());
        if (realProfiles && mode == QStringLiteral("PF") &&
            !result.value(QStringLiteral("converged")).toBool())
          throw std::runtime_error(
              "The real CGMES CIM power flow did not converge.");
        std::cout << "CIM " << (realProfiles ? "real profiles " : "fixture ")
                  << mode.toStdString() << ": "
                  << result.value(QStringLiteral("sampleCount")).toInt()
                  << " samples, " << busCount << " buses, " << lineCount
                  << " lines, " << loadCount << " loads, " << generators.size()
                  << " generators, " << transformers.size() << " transformers"
                  << (result.contains(QStringLiteral("converged"))
                          ? (result.value(QStringLiteral("converged")).toBool()
                                 ? ", converged\n"
                                 : ", not converged (last iterate plotted)\n")
                          : "\n");
      }
      QTemporaryDir roundTripFolder;
      if (!roundTripFolder.isValid())
        throw std::runtime_error("Could not create a temporary folder for the "
                                 "CIM round-trip check.");
      const QString exportedPath =
          roundTripFolder.filePath(QStringLiteral("round-trip.xml"));
      controller.exportCim(QUrl::fromLocalFile(exportedPath));
      if (!controller.errorTitle().isEmpty() ||
          !QFileInfo::exists(exportedPath))
        throw std::runtime_error(
            ("CIM export failed: " + controller.errorDetails()).toStdString());
      GuiController roundTripController;
      roundTripController.importCim(QUrl::fromLocalFile(exportedPath));
      if (!roundTripController.errorTitle().isEmpty())
        throw std::runtime_error(
            ("CIM re-import failed: " + roundTripController.errorDetails())
                .toStdString());
      const QVariantMap roundTrip = roundTripController.configuration();
      for (const QString &key :
           {QStringLiteral("buses"), QStringLiteral("lines"),
            QStringLiteral("transformers"), QStringLiteral("loads"),
            QStringLiteral("generators")})
        if (roundTrip.value(key).toList().size() !=
            configuration.value(key).toList().size())
          throw std::runtime_error(
              ("CIM round-trip changed the " + key.toStdString() + " count.")
                  .c_str());
      const QVariantMap roundTripPowerFlow = adapter.run(
          QStringLiteral("PF"), QStringLiteral("cim-import"), roundTrip);
      const QVariantList roundTripVoltages =
          roundTripPowerFlow.value(QStringLiteral("voltagePu")).toList();
      const bool hasFiniteRoundTripVoltages =
          std::any_of(roundTripVoltages.cbegin(), roundTripVoltages.cend(),
                      [](const QVariant &voltage) {
                        return std::isfinite(voltage.toDouble());
                      });
      if (roundTripVoltages.size() != buses.size() ||
          !hasFiniteRoundTripVoltages)
        throw std::runtime_error(
            "CIM export/re-import did not produce a voltage result for every "
            "bus.");
      QEventLoop pfRunLoop;
      QObject::connect(&controller, &GuiController::runningChanged, &pfRunLoop,
                       [&controller, &pfRunLoop]() {
                         if (!controller.running())
                           pfRunLoop.quit();
                       });
      QTimer::singleShot(120000, &pfRunLoop, &QEventLoop::quit);
      controller.setMode(QStringLiteral("PF"));
      controller.runSimulation();
      if (controller.running())
        pfRunLoop.exec();
      if (controller.running() || !controller.errorTitle().isEmpty())
        throw std::runtime_error(
            controller.errorDetails().isEmpty()
                ? "The imported CIM power-flow run did not finish."
                : controller.errorDetails().toStdString());
      const bool converged =
          controller.results().value(QStringLiteral("converged")).toBool();
      const QString expectedStatus =
          converged ? QStringLiteral("Power flow converged")
                    : QStringLiteral("Power flow did not converge");
      if (!controller.status().contains(expectedStatus))
        throw std::runtime_error(
            ("The GUI status did not distinguish the CIM power-flow "
             "convergence state. Expected '" +
             expectedStatus + "', got '" + controller.status() + "'.")
                .toStdString());
      return EXIT_SUCCESS;
    } catch (const std::exception &error) {
      std::cerr << "CIM import verification failed: " << error.what() << '\n';
      return EXIT_FAILURE;
    }
  }
  if (app.arguments().contains(QStringLiteral("--verify-network-benchmarks"))) {
    DpsimSimulationAdapter adapter;
    try {
      const auto verifyBoundedPlotSamples = [](const QVariantMap &result,
                                               const QString &templateId,
                                               const QString &mode) {
        if (mode == QStringLiteral("PF"))
          return;
        const qsizetype rawCount =
            result.value(QStringLiteral("rawSampleCount")).toLongLong();
        const QVariantList series =
            result.value(QStringLiteral("plotSeries")).toList();
        if (rawCount < 2 || series.isEmpty())
          throw std::runtime_error(
              (templateId + QLatin1Char(' ') + mode +
               QStringLiteral(" omitted raw sample metadata or plot signals."))
                  .toStdString());
        for (const QVariant &entry : series) {
          const QVariantMap signal = entry.toMap();
          const QVariantList times =
              signal.value(QStringLiteral("times")).toList();
          const QVariantList values =
              signal.value(QStringLiteral("values")).toList();
          const qsizetype signalRawCount =
              signal.value(QStringLiteral("rawSampleCount")).toLongLong();
          if (times.size() != values.size() || values.size() > 2000 ||
              signalRawCount < values.size() || signalRawCount > rawCount ||
              (signalRawCount > 2000 && values.size() < 2))
            throw std::runtime_error(
                (templateId + QLatin1Char(' ') + mode +
                 QStringLiteral(" returned malformed or unbounded display "
                                "samples for signal '%1'.")
                     .arg(signal.value(QStringLiteral("name")).toString()))
                    .toStdString());
        }
      };
      for (const QString &templateId :
           {QStringLiteral("ieee39"), QStringLiteral("ieee118")}) {
        QVariantMap configuration;
        for (const QVariant &value : adapter.templates()) {
          const QVariantMap entry = value.toMap();
          if (entry.value(QStringLiteral("id")).toString() == templateId) {
            configuration =
                entry.value(QStringLiteral("initialConfiguration")).toMap();
            break;
          }
        }
        if (configuration.isEmpty())
          throw std::runtime_error(("Could not load benchmark configuration: " +
                                    templateId.toStdString())
                                       .c_str());
        configuration.insert(QStringLiteral("timeStepSeconds"), 5e-5);
        configuration.insert(QStringLiteral("simulationTimeSeconds"), 0.01);
        if (templateId == QStringLiteral("ieee39")) {
          const QString sourceBus =
              configuration.value(QStringLiteral("sourceBus")).toString();
          QString gfmBus;
          for (const QVariant &busValue :
               configuration.value(QStringLiteral("buses")).toList()) {
            const QString busId =
                busValue.toMap().value(QStringLiteral("id")).toString();
            if (busId != sourceBus) {
              gfmBus = busId;
              break;
            }
          }
          QVariantMap dpGfmEventConfiguration = configuration;
          QVariantList generators =
              dpGfmEventConfiguration.value(QStringLiteral("generators"))
                  .toList();
          generators.push_back(QVariantMap{
              {QStringLiteral("id"), QStringLiteral("verify_gfm")},
              {QStringLiteral("bus"), gfmBus},
              {QStringLiteral("ratedPowerVA"), 1000000.0},
              {QStringLiteral("activePowerW"), 100000.0},
              {QStringLiteral("reactivePowerVar"), 0.0},
              {QStringLiteral("voltageV"), 345000.0},
              {QStringLiteral("modelKind"), QStringLiteral("ssn-gfm")}});
          dpGfmEventConfiguration.insert(QStringLiteral("generators"),
                                         generators);
          dpGfmEventConfiguration.insert(
              QStringLiteral("events"),
              QVariantList{QVariantMap{
                  {QStringLiteral("type"), QStringLiteral("setpoint")},
                  {QStringLiteral("target"), QStringLiteral("verify_gfm")},
                  {QStringLiteral("parameter"), QStringLiteral("activePowerW")},
                  {QStringLiteral("value"), 200000.0},
                  {QStringLiteral("timeSeconds"), 0.005}}});
          bool rejectedGfmEventInDp = false;
          try {
            adapter.run(QStringLiteral("DP"), templateId,
                        dpGfmEventConfiguration);
          } catch (const std::exception &error) {
            rejectedGfmEventInDp =
                QString::fromUtf8(error.what())
                    .contains(QStringLiteral("supported only in EMT mode"));
          }
          if (!rejectedGfmEventInDp)
            throw std::runtime_error(
                "The network backend accepted a GFM setpoint event in DP.");
        }
        QVariantMap powerFlowBaseline;
        for (const QString &mode : {QStringLiteral("PF"), QStringLiteral("DP"),
                                    QStringLiteral("EMT")}) {
          const QVariantMap result =
              adapter.run(mode, templateId, configuration);
          const bool hasResults =
              mode == QStringLiteral("PF")
                  ? !result.value(QStringLiteral("voltagePu"))
                         .toList()
                         .isEmpty()
                  : !result.value(QStringLiteral("plotSeries"))
                         .toList()
                         .isEmpty();
          if (!hasResults)
            throw std::runtime_error((templateId + QLatin1Char(' ') + mode +
                                      QStringLiteral(" returned no plot data."))
                                         .toStdString());
          verifyBoundedPlotSamples(result, templateId, mode);
          if (mode == QStringLiteral("PF"))
            powerFlowBaseline = result;
          std::cout
              << templateId.toStdString() << ' ' << mode.toStdString() << ": "
              << result.value(QStringLiteral("sampleCount")).toInt()
              << " samples, "
              << result.value(QStringLiteral("plotSeries")).toList().size()
              << " time-series signals\n";
        }
        QVariantList loadsForEvents =
            configuration.value(QStringLiteral("loads")).toList();
        if (loadsForEvents.isEmpty())
          throw std::runtime_error(
              (templateId + QStringLiteral(" has no load for the scheduled "
                                           "event test"))
                  .toStdString());
        const QVariantMap eventLoad = loadsForEvents.first().toMap();
        QVariantMap baselineEmtConfiguration = configuration;
        baselineEmtConfiguration.insert(QStringLiteral("simulationTimeSeconds"),
                                        0.1);
        baselineEmtConfiguration.remove(QStringLiteral("events"));
        const QVariantMap baselineEmtResult = adapter.run(
            QStringLiteral("EMT"), templateId, baselineEmtConfiguration);
        QVariantMap eventConfiguration = configuration;
        eventConfiguration.insert(QStringLiteral("simulationTimeSeconds"), 0.1);
        eventConfiguration.insert(
            QStringLiteral("events"),
            QVariantList{QVariantMap{
                {QStringLiteral("type"), QStringLiteral("load-step")},
                {QStringLiteral("target"),
                 eventLoad.value(QStringLiteral("id"))},
                {QStringLiteral("timeSeconds"), 0.05},
                {QStringLiteral("parameter"), QStringLiteral("activePowerW")},
                {QStringLiteral("value"),
                 eventLoad.value(QStringLiteral("activePowerKw")).toDouble() *
                     1500.0}}});
        const QVariantMap eventResult =
            adapter.run(QStringLiteral("EMT"), templateId, eventConfiguration);
        verifyBoundedPlotSamples(eventResult, templateId,
                                 QStringLiteral("EMT"));
        const QVariantList eventTimes =
            eventResult.value(QStringLiteral("time")).toList();
        const QVariantList eventPower =
            eventResult.value(QStringLiteral("activePower")).toList();
        if (eventTimes.size() != eventPower.size() || eventTimes.size() < 1500)
          throw std::runtime_error(
              (templateId +
               QStringLiteral(" scheduled load step returned too few samples"))
                  .toStdString());
        qsizetype beforeEvent = 0;
        qsizetype afterEvent = eventPower.size() - 1;
        for (qsizetype i = 0; i < eventTimes.size(); ++i) {
          if (eventTimes[i].toDouble() < 0.045)
            beforeEvent = i;
          if (eventTimes[i].toDouble() < 0.095)
            afterEvent = i;
        }
        if (std::abs(eventPower[afterEvent].toDouble() -
                     eventPower[beforeEvent].toDouble()) < 0.01)
          throw std::runtime_error(
              (templateId +
               QStringLiteral(" load-step event did not change EMT results"))
                  .toStdString());
        const QVariantList baselinePower =
            baselineEmtResult.value(QStringLiteral("activePower")).toList();
        if (baselinePower.size() != eventPower.size() ||
            std::abs(eventPower[afterEvent].toDouble() -
                     baselinePower[afterEvent].toDouble()) < 0.01)
          throw std::runtime_error(
              (templateId + QStringLiteral(" plotted the same EMT load power "
                                           "with and without a load step"))
                  .toStdString());
        const QVariantList eventSeries =
            eventResult.value(QStringLiteral("plotSeries")).toList();
        const bool hasRmsPu =
            std::any_of(eventSeries.cbegin(), eventSeries.cend(),
                        [](const QVariant &entry) {
                          const QVariantMap map = entry.toMap();
                          return map.value(QStringLiteral("unit")).toString() ==
                                     QStringLiteral("pu") &&
                                 map.value(QStringLiteral("name"))
                                     .toString()
                                     .contains(QStringLiteral("Voltage RMS"));
                        });
        if (!hasRmsPu)
          throw std::runtime_error(
              (templateId +
               QStringLiteral(" EMT plots lack RMS voltage in per unit"))
                  .toStdString());
        std::cout << templateId.toStdString()
                  << " EMT load-step plot differs from the no-event run; RMS "
                     "voltage pu is selectable\n";
        QVariantMap baselineDpConfiguration = baselineEmtConfiguration;
        const QVariantMap baselineDpResult = adapter.run(
            QStringLiteral("DP"), templateId, baselineDpConfiguration);
        const QVariantMap dpEventResult =
            adapter.run(QStringLiteral("DP"), templateId, eventConfiguration);
        const QVariantList dpTimes =
            dpEventResult.value(QStringLiteral("time")).toList();
        const QVariantList dpEventPower =
            dpEventResult.value(QStringLiteral("activePower")).toList();
        const QVariantList baselineDpPower =
            baselineDpResult.value(QStringLiteral("activePower")).toList();
        if (dpTimes.size() != dpEventPower.size() ||
            dpEventPower.size() != baselineDpPower.size() ||
            dpEventPower.size() < 1500)
          throw std::runtime_error(
              (templateId + QStringLiteral(" scheduled DP load step returned "
                                           "too few samples"))
                  .toStdString());
        qsizetype dpBeforeEvent = 0;
        qsizetype dpAfterEvent = dpEventPower.size() - 1;
        for (qsizetype i = 0; i < dpTimes.size(); ++i) {
          if (dpTimes[i].toDouble() < 0.045)
            dpBeforeEvent = i;
          if (dpTimes[i].toDouble() < 0.095)
            dpAfterEvent = i;
        }
        if (std::abs(dpEventPower[dpAfterEvent].toDouble() -
                     baselineDpPower[dpAfterEvent].toDouble()) < 0.01 ||
            std::abs(dpEventPower[dpAfterEvent].toDouble() -
                     dpEventPower[dpBeforeEvent].toDouble()) < 0.01)
          throw std::runtime_error(
              (templateId + QStringLiteral(" DP load-step event did not "
                                           "change plotted load power"))
                  .toStdString());
        std::cout << templateId.toStdString()
                  << " DP load-step plot differs from the no-event run\n";
        QVariantMap referenceConfiguration = eventConfiguration;
        QVariantList referenceEvents =
            referenceConfiguration.value(QStringLiteral("events")).toList();
        QVariantMap referenceEvent = referenceEvents.first().toMap();
        referenceEvent.insert(QStringLiteral("type"),
                              QStringLiteral("setpoint"));
        referenceEvent.insert(
            QStringLiteral("value"),
            eventLoad.value(QStringLiteral("activePowerKw")).toDouble() *
                750.0);
        referenceEvents[0] = referenceEvent;
        referenceConfiguration.insert(QStringLiteral("events"),
                                      referenceEvents);
        const QVariantMap referenceResult = adapter.run(
            QStringLiteral("EMT"), templateId, referenceConfiguration);
        const QVariantList referencePower =
            referenceResult.value(QStringLiteral("activePower")).toList();
        if (referencePower.size() != baselinePower.size() ||
            std::abs(referencePower[afterEvent].toDouble() -
                     baselinePower[afterEvent].toDouble()) < 0.01)
          throw std::runtime_error(
              (templateId + QStringLiteral(" setpoint event did not change "
                                           "the plotted EMT load power"))
                  .toStdString());
        std::cout << templateId.toStdString()
                  << " EMT setpoint event changes the plotted load power\n";
        const QVariantList benchmarkLines =
            configuration.value(QStringLiteral("lines")).toList();
        if (benchmarkLines.isEmpty())
          throw std::runtime_error(
              (templateId + QStringLiteral(" has no line for the switch-event "
                                           "verification"))
                  .toStdString());
        const QVariantMap switchedLine = benchmarkLines.first().toMap();
        QVariantMap switchConfiguration = configuration;
        switchConfiguration.insert(QStringLiteral("simulationTimeSeconds"),
                                   0.1);
        switchConfiguration.insert(
            QStringLiteral("switches"),
            QVariantList{QVariantMap{
                {QStringLiteral("id"), QStringLiteral("verification_switch")},
                {QStringLiteral("from"),
                 switchedLine.value(QStringLiteral("from"))},
                {QStringLiteral("to"),
                 switchedLine.value(QStringLiteral("to"))},
                {QStringLiteral("openResistanceOhm"), 1e6},
                {QStringLiteral("closedResistanceOhm"), 100.0},
                {QStringLiteral("closed"), false}}});
        switchConfiguration.remove(QStringLiteral("events"));
        const QVariantMap baselineSwitchResult =
            adapter.run(QStringLiteral("EMT"), templateId, switchConfiguration);
        QVariantMap switchEventConfiguration = switchConfiguration;
        switchEventConfiguration.insert(
            QStringLiteral("events"),
            QVariantList{QVariantMap{
                {QStringLiteral("type"), QStringLiteral("switch")},
                {QStringLiteral("target"),
                 QStringLiteral("verification_switch")},
                {QStringLiteral("timeSeconds"), 0.05},
                {QStringLiteral("parameter"), QStringLiteral("closed")},
                {QStringLiteral("value"), true}}});
        const QVariantMap switchEventResult = adapter.run(
            QStringLiteral("EMT"), templateId, switchEventConfiguration);
        const auto switchCurrentRange = [](const QVariantMap &result) {
          double before = 0.0, after = 0.0;
          bool found = false;
          for (const QVariant &entry :
               result.value(QStringLiteral("plotSeries")).toList()) {
            const QVariantMap signal = entry.toMap();
            if (!signal.value(QStringLiteral("name"))
                     .toString()
                     .contains(QStringLiteral("verification_switch")))
              continue;
            found = true;
            const QVariantList times =
                signal.value(QStringLiteral("times")).toList();
            const QVariantList values =
                signal.value(QStringLiteral("values")).toList();
            for (qsizetype i = 0; i < qMin(times.size(), values.size()); ++i) {
              const double magnitude = std::abs(values[i].toDouble());
              if (times[i].toDouble() < 0.045)
                before = std::max(before, magnitude);
              if (times[i].toDouble() >= 0.055 && times[i].toDouble() < 0.095)
                after = std::max(after, magnitude);
            }
          }
          return QVariantMap{{QStringLiteral("found"), found},
                             {QStringLiteral("before"), before},
                             {QStringLiteral("after"), after}};
        };
        const QVariantMap baselineSwitchCurrent =
            switchCurrentRange(baselineSwitchResult);
        const QVariantMap switchedCurrent =
            switchCurrentRange(switchEventResult);
        if (!baselineSwitchCurrent.value(QStringLiteral("found")).toBool() ||
            !switchedCurrent.value(QStringLiteral("found")).toBool() ||
            switchedCurrent.value(QStringLiteral("after")).toDouble() < 0.01 ||
            baselineSwitchCurrent.value(QStringLiteral("after")).toDouble() >=
                switchedCurrent.value(QStringLiteral("after")).toDouble())
          throw std::runtime_error(
              (templateId + QStringLiteral(" switch event did not change the "
                                           "plotted switch current"))
                  .toStdString());
        std::cout << templateId.toStdString()
                  << " EMT switch close event changed plotted branch current\n";
        const QVariantList baselineVoltages =
            powerFlowBaseline.value(QStringLiteral("voltagePu")).toList();
        const auto assertEditedCaseChangesResults =
            [&adapter, &templateId, &configuration, &baselineVoltages](
                const QString &listKey, const QString &componentKind,
                const QString &componentId, const QString &field,
                double editedValue) {
              QVariantMap edited = configuration;
              QVariantList components = edited.value(listKey).toList();
              for (QVariant &entry : components) {
                QVariantMap component = entry.toMap();
                if (component.value(QStringLiteral("id")).toString() !=
                    componentId)
                  continue;
                component.insert(field, editedValue);
                entry = component;
                edited.insert(listKey, components);
                const QVariantMap editedResult =
                    adapter.run(QStringLiteral("PF"), templateId, edited);
                const QVariantList editedVoltages =
                    editedResult.value(QStringLiteral("voltagePu")).toList();
                bool changed = editedVoltages.size() != baselineVoltages.size();
                for (qsizetype i = 0; !changed && i < editedVoltages.size();
                     ++i) {
                  changed = std::abs(editedVoltages[i].toDouble() -
                                     baselineVoltages[i].toDouble()) > 1e-9;
                }
                if (!changed)
                  throw std::runtime_error(
                      (templateId + QStringLiteral(" ignored edited ") +
                       componentKind + QLatin1Char(' ') + componentId +
                       QStringLiteral(" field ") + field)
                          .toStdString());
                return;
              }
              throw std::runtime_error(
                  (templateId + QStringLiteral(" has no ") + componentKind +
                   QStringLiteral(" ") + componentId)
                      .toStdString());
            };
        QVariantList benchmarkLoads =
            configuration.value(QStringLiteral("loads")).toList();
        if (!benchmarkLoads.isEmpty()) {
          const QVariantMap load = benchmarkLoads.first().toMap();
          assertEditedCaseChangesResults(
              QStringLiteral("loads"), QStringLiteral("load"),
              load.value(QStringLiteral("id")).toString(),
              QStringLiteral("activePowerKw"),
              load.value(QStringLiteral("activePowerKw")).toDouble() * 1.5);
        }
        QVariantList benchmarkGenerators =
            configuration.value(QStringLiteral("generators")).toList();
        if (!benchmarkGenerators.isEmpty()) {
          const QVariantMap generator = benchmarkGenerators.first().toMap();
          assertEditedCaseChangesResults(
              QStringLiteral("generators"), QStringLiteral("generator"),
              generator.value(QStringLiteral("id")).toString(),
              QStringLiteral("activePowerKw"),
              generator.value(QStringLiteral("activePowerKw")).toDouble() +
                  1000.0);
        }
        QString addedGeneratorBus;
        for (const QVariant &busValue :
             configuration.value(QStringLiteral("buses")).toList()) {
          const QString candidate =
              busValue.toMap().value(QStringLiteral("id")).toString();
          if (candidate ==
              configuration.value(QStringLiteral("sourceBus")).toString())
            continue;
          const bool alreadyHasGenerator = std::any_of(
              benchmarkGenerators.cbegin(), benchmarkGenerators.cend(),
              [&candidate](const QVariant &value) {
                return value.toMap().value(QStringLiteral("bus")).toString() ==
                       candidate;
              });
          if (!alreadyHasGenerator) {
            addedGeneratorBus = candidate;
            break;
          }
        }
        if (addedGeneratorBus.isEmpty())
          throw std::runtime_error(
              (templateId + QStringLiteral(" has no free bus for an added "
                                           "generator test"))
                  .toStdString());
        double addedGeneratorVoltage = 0.0;
        for (const QVariant &busValue :
             configuration.value(QStringLiteral("buses")).toList()) {
          const QVariantMap bus = busValue.toMap();
          if (bus.value(QStringLiteral("id")).toString() == addedGeneratorBus) {
            addedGeneratorVoltage =
                bus.value(QStringLiteral("nominalVoltageV")).toDouble();
            break;
          }
        }
        QVariantMap addedConfiguration = configuration;
        addedConfiguration.insert(QStringLiteral("_mergeExistingNetwork"),
                                  true);
        addedConfiguration.insert(
            QStringLiteral("emt3Components"),
            QVariantList{QVariantMap{
                {QStringLiteral("id"), QStringLiteral("test_added_gfm")},
                {QStringLiteral("kind"), QStringLiteral("ssn-gfm")},
                {QStringLiteral("terminalCount"), 1},
                {QStringLiteral("connections"),
                 QVariantList{addedGeneratorBus}},
                {QStringLiteral("parameters"),
                 QVariantMap{
                     {QStringLiteral("ratedApparentPowerVA"), 500e6},
                     {QStringLiteral("activePowerW"), 25e6},
                     {QStringLiteral("voltageV"), addedGeneratorVoltage},
                     {QStringLiteral("virtualResistanceOhm"), 5.0},
                     {QStringLiteral("virtualReactanceOhm"), 25.0}}}}});
        const QVariantMap translated =
            DpsimEmt3CaseGenerator::toNetworkConfiguration(addedConfiguration);
        const QStringList translationErrors =
            translated.value(QStringLiteral("errors")).toStringList();
        if (!translationErrors.isEmpty())
          throw std::runtime_error(
              translationErrors.join(QLatin1Char('\n')).toStdString());
        addedConfiguration.insert(
            QStringLiteral("_canvasNetworkConfiguration"),
            translated.value(QStringLiteral("configuration")));
        const QVariantList translatedGenerators =
            translated.value(QStringLiteral("configuration"))
                .toMap()
                .value(QStringLiteral("generators"))
                .toList();
        const auto translatedGfm = std::find_if(
            translatedGenerators.cbegin(), translatedGenerators.cend(),
            [](const QVariant &entry) {
              return entry.toMap().value(QStringLiteral("id")).toString() ==
                     QStringLiteral("test_added_gfm");
            });
        if (translatedGfm == translatedGenerators.cend() ||
            translatedGfm->toMap()
                    .value(QStringLiteral("modelKind"))
                    .toString() != QStringLiteral("ssn-gfm") ||
            translatedGfm->toMap()
                    .value(QStringLiteral("modelParameters"))
                    .toMap()
                    .value(QStringLiteral("activePowerW"))
                    .toDouble() != 25e6)
          throw std::runtime_error(
              "Benchmark translation discarded the added GFM model or its "
              "setpoints.");
        const QVariantMap addedResult =
            adapter.run(QStringLiteral("PF"), templateId, addedConfiguration);
        const QVariantList addedVoltages =
            addedResult.value(QStringLiteral("voltagePu")).toList();
        bool addedComponentChangedResults =
            addedVoltages.size() != baselineVoltages.size();
        for (qsizetype i = 0;
             !addedComponentChangedResults && i < addedVoltages.size(); ++i)
          addedComponentChangedResults =
              std::abs(addedVoltages[i].toDouble() -
                       baselineVoltages[i].toDouble()) > 1e-9;
        if (!addedComponentChangedResults)
          throw std::runtime_error(
              (templateId + QStringLiteral(" did not include added GFM in "
                                           "the next PF run"))
                  .toStdString());
        QVariantMap addedDynamicConfiguration = addedConfiguration;
        addedDynamicConfiguration.insert(
            QStringLiteral("simulationTimeSeconds"), 0.1);
        for (const QString &mode :
             {QStringLiteral("DP"), QStringLiteral("EMT")}) {
          QVariantMap modeConfiguration = addedDynamicConfiguration;
          if (mode == QStringLiteral("EMT")) {
            // The GFM delay bandwidth is too high for the benchmark's usual
            // 50 us timestep. Verify the native converter at a timestep that
            // resolves its controller dynamics.
            modeConfiguration.insert(QStringLiteral("timeStepSeconds"), 5e-6);
            modeConfiguration.insert(QStringLiteral("simulationTimeSeconds"),
                                     0.01);
            const QVariantMap dynamicTranslation =
                DpsimEmt3CaseGenerator::toNetworkConfiguration(
                    modeConfiguration);
            const QStringList dynamicErrors =
                dynamicTranslation.value(QStringLiteral("errors"))
                    .toStringList();
            if (!dynamicErrors.isEmpty())
              throw std::runtime_error(
                  dynamicErrors.join(QLatin1Char('\n')).toStdString());
            modeConfiguration.insert(
                QStringLiteral("_canvasNetworkConfiguration"),
                dynamicTranslation.value(QStringLiteral("configuration")));
          }
          const QVariantMap dynamicResult =
              adapter.run(mode, templateId, modeConfiguration);
          const QVariantList dynamicSeries =
              dynamicResult.value(QStringLiteral("plotSeries")).toList();
          if (mode == QStringLiteral("DP")) {
            const QVariantList baselineSeries =
                baselineDpResult.value(QStringLiteral("plotSeries")).toList();
            double maximumVoltageDifference = 0.0;
            for (const QVariant &entry : dynamicSeries) {
              const QVariantMap series = entry.toMap();
              const QString signalName =
                  series.value(QStringLiteral("name")).toString();
              if (!signalName.startsWith(QStringLiteral("v_")))
                continue;
              const auto baselineSignal =
                  std::find_if(baselineSeries.cbegin(), baselineSeries.cend(),
                               [&signalName](const QVariant &baselineEntry) {
                                 return baselineEntry.toMap()
                                            .value(QStringLiteral("name"))
                                            .toString() == signalName;
                               });
              if (baselineSignal == baselineSeries.cend())
                continue;
              const QVariantList values =
                  series.value(QStringLiteral("values")).toList();
              const QVariantList baselineValues =
                  baselineSignal->toMap()
                      .value(QStringLiteral("values"))
                      .toList();
              for (qsizetype i = 0;
                   i < qMin(values.size(), baselineValues.size()); ++i)
                maximumVoltageDifference =
                    std::max(maximumVoltageDifference,
                             std::abs(values[i].toDouble() -
                                      baselineValues[i].toDouble()));
            }
            if (maximumVoltageDifference < 1e-9)
              throw std::runtime_error(
                  (templateId + QStringLiteral(" DP did not apply the added "
                                               "GFM power-flow initialization"))
                      .toStdString());
            std::cout << templateId.toStdString()
                      << " DP added GFM changed bus-voltage results by up to "
                      << maximumVoltageDifference << " V\n";
          } else {
            qsizetype currentSampleCount = 0;
            double maximumGfmCurrent = 0.0;
            for (const QVariant &entry : dynamicSeries) {
              const QVariantMap signal = entry.toMap();
              const QString signalName =
                  signal.value(QStringLiteral("name")).toString();
              if (signalName != QStringLiteral("i_test_added_gfm_grid_d") &&
                  signalName != QStringLiteral("i_test_added_gfm_grid_q"))
                continue;
              const QVariantList values =
                  signal.value(QStringLiteral("values")).toList();
              currentSampleCount = qMax(currentSampleCount, values.size());
              for (const QVariant &sample : values)
                maximumGfmCurrent =
                    std::max(maximumGfmCurrent, std::abs(sample.toDouble()));
            }
            if (currentSampleCount < 2 || !std::isfinite(maximumGfmCurrent) ||
                maximumGfmCurrent < 0.01)
              throw std::runtime_error(
                  (templateId + QLatin1Char(' ') + mode +
                   QStringLiteral(" did not produce finite, non-zero current "
                                  "for the added GFM"))
                      .toStdString());
            QVariantMap changedGfmConfiguration = modeConfiguration;
            QVariantList changedGfmComponents =
                changedGfmConfiguration.value(QStringLiteral("emt3Components"))
                    .toList();
            QVariantMap changedGfm = changedGfmComponents.first().toMap();
            QVariantMap changedGfmParameters =
                changedGfm.value(QStringLiteral("parameters")).toMap();
            changedGfmParameters.insert(QStringLiteral("activePowerW"), 15e6);
            changedGfm.insert(QStringLiteral("parameters"),
                              changedGfmParameters);
            changedGfmComponents[0] = changedGfm;
            changedGfmConfiguration.insert(QStringLiteral("emt3Components"),
                                           changedGfmComponents);
            const QVariantMap changedGfmTranslation =
                DpsimEmt3CaseGenerator::toNetworkConfiguration(
                    changedGfmConfiguration);
            const QStringList changedGfmErrors =
                changedGfmTranslation.value(QStringLiteral("errors"))
                    .toStringList();
            if (!changedGfmErrors.isEmpty())
              throw std::runtime_error(
                  changedGfmErrors.join(QLatin1Char('\n')).toStdString());
            changedGfmConfiguration.insert(
                QStringLiteral("_canvasNetworkConfiguration"),
                changedGfmTranslation.value(QStringLiteral("configuration")));
            const QVariantMap changedGfmResult =
                adapter.run(mode, templateId, changedGfmConfiguration);
            const QVariantList changedGfmSeries =
                changedGfmResult.value(QStringLiteral("plotSeries")).toList();
            const auto measuredActivePower =
                [](const QVariantList &series) -> QVariantList {
              const auto found = std::find_if(
                  series.cbegin(), series.cend(), [](const QVariant &entry) {
                    return entry.toMap()
                               .value(QStringLiteral("name"))
                               .toString() ==
                           QStringLiteral("p_test_added_gfm_inst");
                  });
              return found == series.cend()
                         ? QVariantList{}
                         : found->toMap()
                               .value(QStringLiteral("values"))
                               .toList();
            };
            const QVariantList originalGfmPower =
                measuredActivePower(dynamicSeries);
            const QVariantList changedGfmPower =
                measuredActivePower(changedGfmSeries);
            const auto lateWindowMean = [](const QVariantList &values) {
              const qsizetype windowSize =
                  std::min<qsizetype>(10, values.size());
              double sum = 0.0;
              for (qsizetype i = values.size() - windowSize; i < values.size();
                   ++i)
                sum += values[i].toDouble();
              return windowSize > 0 ? sum / windowSize : 0.0;
            };
            const double originalGfmPowerMean =
                lateWindowMean(originalGfmPower);
            const double changedGfmPowerMean = lateWindowMean(changedGfmPower);
            const double measuredPowerDifference =
                std::abs(originalGfmPowerMean - changedGfmPowerMean);
            if (originalGfmPower.size() < 2 ||
                originalGfmPower.size() != changedGfmPower.size() ||
                std::abs(originalGfmPowerMean - 25e6) > 5e6 ||
                std::abs(changedGfmPowerMean - 15e6) > 5e6 ||
                measuredPowerDifference < 5e6)
              throw std::runtime_error(
                  QStringLiteral("%1 EMT did not apply the edited GFM "
                                 "active-power setpoint (25 MW mean %2 MW, "
                                 "edited 15 MW mean %3 MW)")
                      .arg(templateId)
                      .arg(originalGfmPowerMean / 1e6, 0, 'f', 3)
                      .arg(changedGfmPowerMean / 1e6, 0, 'f', 3)
                      .toStdString());
            std::cout << templateId.toStdString() << ' ' << mode.toStdString()
                      << " added GFM model produced " << currentSampleCount
                      << " current samples (peak " << maximumGfmCurrent
                      << " A); changing its active-power setpoint changed "
                      << "late-window mean output by "
                      << measuredPowerDifference << " W\n";
          }
        }
        std::cout << templateId.toStdString()
                  << " benchmark edit propagation: loads, generator "
                     "setpoints, and added GFM changed PF results\n";
      }
      return EXIT_SUCCESS;
    } catch (const std::exception &error) {
      std::cerr << "Network benchmark verification failed: " << error.what()
                << '\n';
      return EXIT_FAILURE;
    }
  }
  if (app.arguments().contains(
          QStringLiteral("--verify-csv-result-sampling"))) {
    QVector<double> times;
    QVector<double> values;
    constexpr qsizetype sampleCount = 100000;
    times.reserve(sampleCount);
    values.reserve(sampleCount);
    for (qsizetype i = 0; i < sampleCount; ++i) {
      times.push_back(static_cast<double>(i) * 1e-5);
      values.push_back(std::sin(static_cast<double>(i) * 0.01));
    }
    values[54321] = 125.0;
    values[77777] = -240.0;
    const QVariantMap sampled =
        DpsimSimulationAdapter::decimateSeriesForDisplay(times, values, 1000);
    const QVariantList sampledTimes =
        sampled.value(QStringLiteral("times")).toList();
    const QVariantList sampledValues =
        sampled.value(QStringLiteral("values")).toList();
    bool preservedPeak = false;
    bool preservedTrough = false;
    for (const QVariant &value : sampledValues) {
      preservedPeak |= value.toDouble() == 125.0;
      preservedTrough |= value.toDouble() == -240.0;
    }
    const bool passed =
        sampled.value(QStringLiteral("rawSampleCount")).toLongLong() ==
            sampleCount &&
        sampledTimes.size() <= 1000 &&
        sampledTimes.size() == sampledValues.size() &&
        !sampledTimes.isEmpty() &&
        sampledTimes.first().toDouble() == times.first() &&
        sampledTimes.last().toDouble() == times.last() && preservedPeak &&
        preservedTrough;
    if (!passed) {
      QTextStream(stderr)
          << "CSV display sampling failed to cap points, keep endpoints, or "
             "preserve narrow peaks.\n";
      return EXIT_FAILURE;
    }
    QTextStream(stdout)
        << "CSV display decimation kept both narrow extrema and endpoints from "
        << sampleCount << " raw samples in " << sampledTimes.size()
        << " plotted points\n";
    return EXIT_SUCCESS;
  }
  if (app.arguments().contains(QStringLiteral("--verify-sequential-runs"))) {
    try {
      GuiController controller;
      controller.setTemplateId(QStringLiteral("ieee39"));
      controller.setMode(QStringLiteral("EMT"));
      controller.setConfigurationValue(QStringLiteral("timeStepSeconds"), 5e-5);
      controller.setConfigurationValue(QStringLiteral("simulationTimeSeconds"),
                                       0.01);
      std::vector<double> progressUpdates;
      QObject::connect(&controller, &GuiController::progressChanged,
                       [&controller, &progressUpdates]() {
                         if (controller.running() &&
                             !controller.progressIndeterminate())
                           progressUpdates.push_back(controller.progress());
                       });
      const auto runAndWait = [&controller]() {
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
        if (controller.running())
          throw std::runtime_error("Timed out waiting for the GUI simulation.");
        if (!controller.errorTitle().isEmpty())
          throw std::runtime_error(controller.errorDetails().toStdString());
        return controller.results();
      };
      const QVariantMap firstRun = runAndWait();
      const QString firstRunId =
          firstRun.value(QStringLiteral("runId")).toString();
      const QVariantList firstRawSources =
          firstRun.value(QStringLiteral("rawDataSources")).toList();
      const QString firstRawPath = firstRawSources.isEmpty()
                                       ? QString{}
                                       : firstRawSources.first()
                                             .toMap()
                                             .value(QStringLiteral("path"))
                                             .toString();
      const QVariantList loads =
          controller.configuration().value(QStringLiteral("loads")).toList();
      if (firstRunId.isEmpty() ||
          firstRun.value(QStringLiteral("sampleCount")).toInt() < 2 ||
          loads.isEmpty() || firstRawPath.isEmpty() ||
          !QFileInfo::exists(firstRawPath) ||
          firstRun.value(QStringLiteral("rawSampleCount")).toInt() <
              firstRun.value(QStringLiteral("sampleCount")).toInt())
        throw std::runtime_error(
            "The first sequential EMT run did not retain and reference its "
            "full-resolution CSV data.");
      const QVariantMap load = loads.first().toMap();
      const QString loadId = load.value(QStringLiteral("id")).toString();
      const double initialPower =
          load.value(QStringLiteral("activePowerKw")).toDouble();
      controller.setComponentValue(QStringLiteral("load"), loadId,
                                   QStringLiteral("activePowerKw"),
                                   initialPower * 1.5);
      const QVariantMap secondRun = runAndWait();
      const QString secondRunId =
          secondRun.value(QStringLiteral("runId")).toString();
      const QVariantList secondRawSources =
          secondRun.value(QStringLiteral("rawDataSources")).toList();
      const QString secondRawPath = secondRawSources.isEmpty()
                                        ? QString{}
                                        : secondRawSources.first()
                                              .toMap()
                                              .value(QStringLiteral("path"))
                                              .toString();
      const QVariantList firstPower =
          firstRun.value(QStringLiteral("activePower")).toList();
      const QVariantList secondPower =
          secondRun.value(QStringLiteral("activePower")).toList();
      if (secondRunId.isEmpty() || secondRunId == firstRunId ||
          secondRun.value(QStringLiteral("sampleCount")).toInt() < 2 ||
          secondRawPath.isEmpty() || !QFileInfo::exists(secondRawPath) ||
          secondRawPath == firstRawPath ||
          secondRun.value(QStringLiteral("rawSampleCount")).toInt() <
              secondRun.value(QStringLiteral("sampleCount")).toInt() ||
          firstPower.isEmpty() || secondPower.isEmpty() ||
          std::abs(firstPower.last().toDouble() -
                   secondPower.last().toDouble()) < 1e-5 ||
          progressUpdates.size() < 2 || controller.progress() < 0.999 ||
          controller.results().value(QStringLiteral("runId")).toString() !=
              secondRunId)
        throw std::runtime_error(
            "The second EMT run reused stale result identity or plot data.");
      GuiController canvasController;
      canvasController.createStarterModel();
      canvasController.setConfigurationValue(
          QStringLiteral("simulationTimeSeconds"), 0.01);
      std::vector<double> canvasProgressUpdates;
      QObject::connect(&canvasController, &GuiController::progressChanged,
                       [&canvasController, &canvasProgressUpdates]() {
                         if (canvasController.running() &&
                             !canvasController.progressIndeterminate())
                           canvasProgressUpdates.push_back(
                               canvasController.progress());
                       });
      QEventLoop canvasLoop;
      QObject::connect(&canvasController, &GuiController::runningChanged,
                       &canvasLoop, [&canvasController, &canvasLoop]() {
                         if (!canvasController.running())
                           canvasLoop.quit();
                       });
      QTimer::singleShot(120000, &canvasLoop, &QEventLoop::quit);
      canvasController.runSimulation();
      if (canvasController.running())
        canvasLoop.exec();
      if (canvasController.running() ||
          canvasController.progressIndeterminate() ||
          canvasProgressUpdates.size() < 2 ||
          canvasController.progress() < 0.999 ||
          !canvasController.errorTitle().isEmpty())
        throw std::runtime_error(
            "The in-process EMT canvas run did not publish percentage "
            "progress through completion.");
      for (const QString &mode :
           {QStringLiteral("DP"), QStringLiteral("EMT")}) {
        GuiController ieee9Controller;
        ieee9Controller.setMode(mode);
        ieee9Controller.setConfigurationValue(QStringLiteral("timeStepSeconds"),
                                              5e-5);
        ieee9Controller.setConfigurationValue(
            QStringLiteral("simulationTimeSeconds"), 0.01);
        std::vector<double> ieee9ProgressUpdates;
        QObject::connect(&ieee9Controller, &GuiController::progressChanged,
                         [&ieee9Controller, &ieee9ProgressUpdates]() {
                           if (ieee9Controller.running() &&
                               !ieee9Controller.progressIndeterminate())
                             ieee9ProgressUpdates.push_back(
                                 ieee9Controller.progress());
                         });
        QEventLoop ieee9Loop;
        QObject::connect(&ieee9Controller, &GuiController::runningChanged,
                         &ieee9Loop, [&ieee9Controller, &ieee9Loop]() {
                           if (!ieee9Controller.running())
                             ieee9Loop.quit();
                         });
        QTimer::singleShot(120000, &ieee9Loop, &QEventLoop::quit);
        ieee9Controller.runSimulation();
        if (ieee9Controller.running())
          ieee9Loop.exec();
        if (ieee9Controller.running() ||
            ieee9Controller.progressIndeterminate() ||
            ieee9ProgressUpdates.size() < 2 ||
            ieee9Controller.progress() < 0.999 ||
            !ieee9Controller.errorTitle().isEmpty())
          throw std::runtime_error(
              QStringLiteral("The IEEE 9-bus %1 runner did not publish "
                             "percentage progress through completion.")
                  .arg(mode)
                  .toStdString());
      }
      std::cout << "Sequential EMT GUI runs published distinct run IDs, "
                   "retained separate full-resolution CSV sources, refreshed "
                   "the second run's load-power plot, and reported progress "
                   "through completion for editable canvas and IEEE 9-bus DP "
                   "and EMT runs\n";
      return EXIT_SUCCESS;
    } catch (const std::exception &error) {
      std::cerr << "Sequential run verification failed: " << error.what()
                << '\n';
      return EXIT_FAILURE;
    }
  }
  if (app.arguments().contains(
          QStringLiteral("--verify-ieee9-emt-controller"))) {
    try {
      GuiController controller;
      const QVariantMap pristineDemo = controller.configuration();
      const double originalRuntime =
          pristineDemo.value(QStringLiteral("simulationTimeSeconds"), 0.1)
              .toDouble();
      if (controller.templateId() != QStringLiteral("ieee9-pf") ||
          controller.mode() != QStringLiteral("EMT") || controller.modified() ||
          pristineDemo.value(QStringLiteral("layoutBuses")).toList().size() !=
              9 ||
          pristineDemo.value(QStringLiteral("baseComponents"))
              .toList()
              .isEmpty())
        throw std::runtime_error(
            "A fresh GUI did not start with the clean IEEE 9 EMT demo.");
      controller.setConfigurationValue(QStringLiteral("simulationTimeSeconds"),
                                       0.234);
      GuiController nextSession;
      if (std::abs(nextSession.configuration()
                       .value(QStringLiteral("simulationTimeSeconds"), 0.1)
                       .toDouble() -
                   originalRuntime) > 1e-12 ||
          nextSession.modified())
        throw std::runtime_error(
            "An in-session demo edit leaked into the next fresh session.");
      controller.setConfigurationValue(QStringLiteral("simulationTimeSeconds"),
                                       originalRuntime);
      controller.setTemplateId(QStringLiteral("ieee9-pf"));
      controller.setMode(QStringLiteral("EMT"));
      controller.setConfigurationValue(QStringLiteral("timeStepSeconds"), 5e-5);
      controller.setConfigurationValue(QStringLiteral("simulationTimeSeconds"),
                                       0.1);
      QEventLoop loop;
      QObject::connect(&controller, &GuiController::runningChanged, &loop,
                       [&controller, &loop]() {
                         if (!controller.running())
                           loop.quit();
                       });
      QTimer::singleShot(60000, &loop, &QEventLoop::quit);
      controller.runSimulation();
      if (controller.running())
        loop.exec();
      if (controller.running())
        throw std::runtime_error("Timed out waiting for IEEE 9 EMT.");
      if (!controller.errorTitle().isEmpty())
        throw std::runtime_error(controller.errorDetails().toStdString());
      const int samples =
          controller.results().value(QStringLiteral("sampleCount")).toInt();
      if (samples < 2)
        throw std::runtime_error(
            "IEEE 9 EMT completed without publishing finite samples.");
      QTextStream(stdout) << "IEEE 9 GUI-controller EMT produced " << samples
                          << " result samples\n";
      return EXIT_SUCCESS;
    } catch (const std::exception &error) {
      QTextStream(stderr) << "IEEE 9 GUI-controller EMT failed: "
                          << error.what() << '\n';
      return EXIT_FAILURE;
    }
  }
  if (app.arguments().contains(
          QStringLiteral("--verify-simulation-error-details"))) {
    QString nestedDetails;
    try {
      try {
        throw std::runtime_error("inner solver failure at component bus42");
      } catch (...) {
        std::throw_with_nested(
            std::runtime_error("simulation worker execution failed"));
      }
    } catch (const std::exception &error) {
      nestedDetails = SimulationErrorDetails::format(error);
    }
    class EmptyDiagnosticException final : public std::exception {
    public:
      const char *what() const noexcept override { return ""; }
    };
    const QString emptyDetails =
        SimulationErrorDetails::format(EmptyDiagnosticException{});
    QString nonStandardNestedDetails;
    try {
      try {
        throw 17;
      } catch (...) {
        std::throw_with_nested(std::runtime_error("outer backend failure"));
      }
    } catch (const std::exception &error) {
      nonStandardNestedDetails = SimulationErrorDetails::format(error);
    }
    if (!nestedDetails.contains(QStringLiteral("simulation worker")) ||
        !nestedDetails.contains(QStringLiteral("inner solver failure")) ||
        !nestedDetails.contains(QStringLiteral("bus42")) ||
        emptyDetails.isEmpty() ||
        emptyDetails == QStringLiteral("std::exception") ||
        !nonStandardNestedDetails.contains(
            QStringLiteral("outer backend failure")) ||
        !nonStandardNestedDetails.contains(
            QStringLiteral("non-standard nested exception"))) {
      QTextStream(stderr)
          << "Simulation exception formatting dropped a cause or emitted an "
             "empty diagnostic. Standard chain: "
          << nestedDetails << "; empty: " << emptyDetails
          << "; non-standard chain: " << nonStandardNestedDetails << '\n';
      return EXIT_FAILURE;
    }
    QTextStream(stdout)
        << "Nested standard and non-standard backend exceptions retain their "
           "diagnostics, with a useful empty-message fallback\n";
    return EXIT_SUCCESS;
  }
  if (app.arguments().contains(
          QStringLiteral("--verify-project-persistence"))) {
    try {
      QTemporaryDir temporary;
      if (!temporary.isValid())
        throw std::runtime_error("Could not create a project test folder.");
      GuiController controller;
      controller.setTemplateId(QStringLiteral("slack-piline-load"));
      controller.setMode(QStringLiteral("EMT"));
      controller.setComponentValue(QStringLiteral("load"),
                                   QStringLiteral("load1"),
                                   QStringLiteral("activePowerKw"), 432.1);
      const int eventIndex =
          controller.addCanvasEvent(QStringLiteral("load-step"));
      if (eventIndex < 0)
        throw std::runtime_error("Could not create the project event fixture.");
      controller.updateCanvasEvent(eventIndex, QStringLiteral("timeSeconds"),
                                   0.025);
      controller.moveBus(QStringLiteral("bus1"), 0.31, 0.42);
      const QString archivedRunId =
          QStringLiteral("project-fixture-%1")
              .arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
      const QVariantMap expectedRunResult{
          {QStringLiteral("runId"), archivedRunId},
          {QStringLiteral("runSequence"), 7},
          {QStringLiteral("sampleCount"), 2},
          {QStringLiteral("plotSeries"),
           QVariantList{QVariantMap{
               {QStringLiteral("name"), QStringLiteral("Bus voltage")},
               {QStringLiteral("unit"), QStringLiteral("pu")},
               {QStringLiteral("times"), QVariantList{0.0, 0.1}},
               {QStringLiteral("values"), QVariantList{1.0, 0.99}}}}},
          {QStringLiteral("rawDataSources"),
           QVariantList{QVariantMap{
               {QStringLiteral("path"),
                temporary.filePath(QStringLiteral("missing-full-run.csv"))},
               {QStringLiteral("sampleCount"), 2}}}}};
      const QString resultReference =
          controller.archivePlotRunSnapshot(archivedRunId, expectedRunResult);
      if (resultReference.isEmpty())
        throw std::runtime_error("Could not archive the plot result fixture.");
      const QVariantMap expectedWorkspace{
          {QStringLiteral("rows"), 3},
          {QStringLiteral("columns"), 2},
          {QStringLiteral("syncX"), true},
          {QStringLiteral("plotRuns"),
           QVariantList{QVariantMap{
               {QStringLiteral("runId"), archivedRunId},
               {QStringLiteral("sequence"), 7},
               {QStringLiteral("mode"), QStringLiteral("EMT")},
               {QStringLiteral("templateId"),
                QStringLiteral("slack-piline-load")},
               {QStringLiteral("resultReference"), resultReference}}}},
          {QStringLiteral("tiles"),
           QVariantList{QVariantMap{
               {QStringLiteral("signal"), 2},
               {QStringLiteral("plotColor"), QStringLiteral("Purple")}}}}};
      controller.setWorkspaceState(expectedWorkspace);
      controller.setSymbolStyle(QStringLiteral("IEEE"));
      const QVariantMap expectedConfiguration = controller.configuration();
      const QUrl projectUrl = QUrl::fromLocalFile(
          temporary.filePath(QStringLiteral("roundtrip.dpsim.json")));
      if (!controller.saveCase(projectUrl) || controller.modified())
        throw std::runtime_error(
            "Saving did not write the project or clear its dirty state.");
      controller.setComponentValue(QStringLiteral("load"),
                                   QStringLiteral("load1"),
                                   QStringLiteral("activePowerKw"), 100.0);
      controller.setSymbolStyle(QStringLiteral("Rectangle"));
      if (!controller.modified() || !controller.loadCase(projectUrl) ||
          controller.modified())
        throw std::runtime_error(
            "Editing or loading did not update the project dirty state.");
      const QVariantMap restoredConfiguration = controller.configuration();
      const QVariantMap restoredWorkspace = controller.workspaceState();
      const QVariantList events =
          restoredConfiguration.value(QStringLiteral("events")).toList();
      QVariantMap asynchronouslyLoadedSnapshot;
      QString asynchronousSnapshotNotice;
      bool asynchronousSnapshotReceived = false;
      QEventLoop snapshotLoadLoop;
      QTimer snapshotLoadTimeout;
      snapshotLoadTimeout.setSingleShot(true);
      QObject::connect(
          &controller, &GuiController::plotRunSnapshotLoaded, &snapshotLoadLoop,
          [&snapshotLoadLoop, &archivedRunId, &asynchronouslyLoadedSnapshot,
           &asynchronousSnapshotNotice, &asynchronousSnapshotReceived](
              const QString &runId, const QVariantMap &result,
              const QString &notice) {
            if (runId != archivedRunId)
              return;
            asynchronouslyLoadedSnapshot = result;
            asynchronousSnapshotNotice = notice;
            asynchronousSnapshotReceived = true;
            snapshotLoadLoop.quit();
          });
      QObject::connect(&snapshotLoadTimeout, &QTimer::timeout,
                       &snapshotLoadLoop, &QEventLoop::quit);
      controller.loadPlotRunSnapshotAsync(archivedRunId, resultReference);
      snapshotLoadTimeout.start(5000);
      snapshotLoadLoop.exec();
      if (!asynchronousSnapshotReceived ||
          asynchronouslyLoadedSnapshot != expectedRunResult ||
          !asynchronousSnapshotNotice.contains(
              QStringLiteral("archived plot samples are still available")))
        throw std::runtime_error(
            "Archived plot data did not load asynchronously with its missing-"
            "raw-data notice.");
      if (controller.projectPath() != projectUrl.toLocalFile() ||
          controller.templateId() != QStringLiteral("slack-piline-load") ||
          controller.mode() != QStringLiteral("EMT") ||
          controller.symbolStyle() != QStringLiteral("IEC") ||
          restoredConfiguration != expectedConfiguration ||
          restoredWorkspace != expectedWorkspace || events.size() != 1 ||
          controller.loadPlotRunSnapshot(resultReference) !=
              expectedRunResult ||
          events.first()
                  .toMap()
                  .value(QStringLiteral("timeSeconds"))
                  .toDouble() != 0.025)
        throw std::runtime_error(
            "Project round-trip changed the network, layout, parameters, or "
            "scheduled event.");
      const QStringList activityLogs = controller.logs();
      if (std::none_of(activityLogs.cbegin(), activityLogs.cend(),
                       [](const QString &message) {
                         return message.contains(
                             QStringLiteral("Full-resolution CSV data is "
                                            "unavailable"));
                       }))
        throw std::runtime_error(
            "Loading archived plots did not report their missing "
            "full-resolution CSV source.");
      QFile savedProject(projectUrl.toLocalFile());
      if (!savedProject.open(QIODevice::ReadOnly))
        throw std::runtime_error("Could not inspect the saved project schema.");
      QJsonParseError savedProjectError{};
      const QJsonDocument savedProjectDocument =
          QJsonDocument::fromJson(savedProject.readAll(), &savedProjectError);
      if (savedProjectError.error != QJsonParseError::NoError ||
          savedProjectDocument.object()
                  .value(QStringLiteral("schemaVersion"))
                  .toInt() != 2 ||
          savedProjectDocument.object()
                  .value(QStringLiteral("appearance"))
                  .toObject()
                  .value(QStringLiteral("canvasSymbolStyle"))
                  .toString() != QStringLiteral("IEC"))
        throw std::runtime_error(
            "Saving did not write the version 2 project schema.");
      QJsonObject legacyProject = savedProjectDocument.object();
      legacyProject.insert(QStringLiteral("schemaVersion"), 1);
      legacyProject.remove(QStringLiteral("appearance"));
      const QUrl legacyUrl = QUrl::fromLocalFile(
          temporary.filePath(QStringLiteral("legacy-v1.dpsim.json")));
      QFile legacyFile(legacyUrl.toLocalFile());
      const QByteArray legacyBytes = QJsonDocument(legacyProject).toJson();
      if (!legacyFile.open(QIODevice::WriteOnly) ||
          legacyFile.write(legacyBytes) != legacyBytes.size() ||
          !legacyFile.flush())
        throw std::runtime_error("Could not create a version 1 project file.");
      legacyFile.close();
      controller.setSymbolStyle(QStringLiteral("Rectangle"));
      if (!controller.loadCase(legacyUrl) ||
          controller.symbolStyle() != QStringLiteral("Rectangle") ||
          controller.configuration() != expectedConfiguration ||
          controller.modified())
        throw std::runtime_error(
            "Version 1 project migration did not preserve the model or the "
            "current appearance preference.");
      QJsonObject malformedConfiguration =
          savedProjectDocument.object()
              .value(QStringLiteral("configuration"))
              .toObject();
      malformedConfiguration.insert(QStringLiteral("emt3Components"),
                                    QStringLiteral("not-an-array"));
      QJsonObject malformedProject = savedProjectDocument.object();
      malformedProject.insert(QStringLiteral("configuration"),
                              malformedConfiguration);
      const QUrl malformedUrl = QUrl::fromLocalFile(
          temporary.filePath(QStringLiteral("malformed.dpsim.json")));
      QFile malformedFile(malformedUrl.toLocalFile());
      const QByteArray malformedBytes =
          QJsonDocument(malformedProject).toJson();
      if (!malformedFile.open(QIODevice::WriteOnly) ||
          malformedFile.write(malformedBytes) != malformedBytes.size() ||
          !malformedFile.flush())
        throw std::runtime_error("Could not create a malformed project file.");
      malformedFile.close();
      const QVariantMap beforeInvalidLoad = controller.configuration();
      const QString pathBeforeInvalidLoad = controller.projectPath();
      if (controller.loadCase(malformedUrl) ||
          controller.configuration() != beforeInvalidLoad ||
          controller.projectPath() != pathBeforeInvalidLoad ||
          !controller.errorDetails().contains(
              QStringLiteral("configuration.emt3Components")))
        throw std::runtime_error(
            "A project with malformed component data was accepted or "
            "partially replaced the open project.");
      QJsonObject duplicateConfiguration =
          savedProjectDocument.object()
              .value(QStringLiteral("configuration"))
              .toObject();
      QJsonArray duplicateBuses =
          duplicateConfiguration.value(QStringLiteral("buses")).toArray();
      if (duplicateBuses.size() < 2)
        throw std::runtime_error(
            "The project fixture needs two buses for duplicate-ID validation.");
      QJsonObject duplicateSecondBus = duplicateBuses.at(1).toObject();
      duplicateSecondBus.insert(
          QStringLiteral("id"),
          duplicateBuses.first().toObject().value(QStringLiteral("id")));
      duplicateBuses.replace(1, duplicateSecondBus);
      duplicateConfiguration.insert(QStringLiteral("buses"), duplicateBuses);
      QJsonObject duplicateProject = savedProjectDocument.object();
      duplicateProject.insert(QStringLiteral("configuration"),
                              duplicateConfiguration);
      const QUrl duplicateUrl = QUrl::fromLocalFile(
          temporary.filePath(QStringLiteral("duplicate-ids.dpsim.json")));
      QFile duplicateFile(duplicateUrl.toLocalFile());
      const QByteArray duplicateBytes =
          QJsonDocument(duplicateProject).toJson();
      if (!duplicateFile.open(QIODevice::WriteOnly) ||
          duplicateFile.write(duplicateBytes) != duplicateBytes.size() ||
          !duplicateFile.flush())
        throw std::runtime_error("Could not create a duplicate-ID project.");
      duplicateFile.close();
      if (controller.loadCase(duplicateUrl) ||
          controller.configuration() != beforeInvalidLoad ||
          controller.projectPath() != pathBeforeInvalidLoad ||
          !controller.errorDetails().contains(QStringLiteral("duplicate id")))
        throw std::runtime_error(
            "A project with duplicate bus IDs was accepted or replaced the "
            "current model.");
      QFile::remove(resultReference);
      std::cout << "Version 2 project save/load and version 1 migration "
                   "preserved network parameters, layout, events, workspace, "
                   "symbol style, mode, and clean/dirty state; malformed "
                   "project data was rejected without replacing the current "
                   "model\n";
      return EXIT_SUCCESS;
    } catch (const std::exception &error) {
      std::cerr << "Project persistence verification failed: " << error.what()
                << '\n';
      return EXIT_FAILURE;
    }
  }
  if (app.arguments().contains(QStringLiteral("--verify-network-validator"))) {
    const QVariantMap validConfiguration{
        {QStringLiteral("timeStepSeconds"), 0.001},
        {QStringLiteral("simulationTimeSeconds"), 0.1},
        {QStringLiteral("buses"),
         QVariantList{
             QVariantMap{{QStringLiteral("id"), QStringLiteral("bus1")}}}},
        {QStringLiteral("loads"),
         QVariantList{
             QVariantMap{{QStringLiteral("id"), QStringLiteral("load1")},
                         {QStringLiteral("bus"), QStringLiteral("bus1")}}}},
        {QStringLiteral("generators"),
         QVariantList{
             QVariantMap{{QStringLiteral("id"), QStringLiteral("generator1")},
                         {QStringLiteral("bus"), QStringLiteral("bus1")}}}}};
    const QVariantMap valid = NetworkValidator::validate(
        QStringLiteral("EMT"), QStringLiteral("test"), validConfiguration);
    QVariantMap badEvent{
        {QStringLiteral("type"), QStringLiteral("load-step")},
        {QStringLiteral("target"), QStringLiteral("ghost")},
        {QStringLiteral("parameter"), QStringLiteral("activePowerW")},
        {QStringLiteral("value"), 100.0},
        {QStringLiteral("timeSeconds"), 0.15}};
    QVariantMap invalidConfiguration = validConfiguration;
    invalidConfiguration.insert(QStringLiteral("timeStepSeconds"), 0.0);
    invalidConfiguration.insert(QStringLiteral("events"),
                                QVariantList{badEvent});
    const QVariantMap invalid = NetworkValidator::validate(
        QStringLiteral("EMT"), QStringLiteral("test"), invalidConfiguration);
    const QVariantMap powerFlowEvents = NetworkValidator::validate(
        QStringLiteral("PF"), QStringLiteral("test"), invalidConfiguration);
    QVariantMap excessiveStepsConfiguration = validConfiguration;
    excessiveStepsConfiguration.insert(QStringLiteral("timeStepSeconds"), 1e-8);
    excessiveStepsConfiguration.insert(QStringLiteral("simulationTimeSeconds"),
                                       1.0);
    const QVariantMap excessiveSteps = NetworkValidator::validate(
        QStringLiteral("EMT"), QStringLiteral("test"),
        excessiveStepsConfiguration);
    const QVariantMap invalidTopology = NetworkValidator::validate(
        QStringLiteral("EMT"), QStringLiteral("emt3-canvas"),
        QVariantMap{{QStringLiteral("buses"),
                     QVariantList{QVariantMap{
                         {QStringLiteral("id"), QStringLiteral("bus1")}}}},
                    {QStringLiteral("emt3Components"),
                     QVariantList{QVariantMap{
                         {QStringLiteral("id"), QStringLiteral("line_fault")},
                         {QStringLiteral("kind"), QStringLiteral("pi-line")},
                         {QStringLiteral("terminalCount"), 2},
                         {QStringLiteral("connections"),
                          QVariantList{QStringLiteral("bus1"),
                                       QStringLiteral("missing_bus")}}}}}});
    const QVariantMap groundedBranch = NetworkValidator::validate(
        QStringLiteral("EMT"), QStringLiteral("emt3-canvas"),
        QVariantMap{
            {QStringLiteral("buses"),
             QVariantList{
                 QVariantMap{{QStringLiteral("id"), QStringLiteral("bus1")}}}},
            {QStringLiteral("emt3Components"),
             QVariantList{QVariantMap{
                 {QStringLiteral("id"), QStringLiteral("line_grounded")},
                 {QStringLiteral("kind"), QStringLiteral("pi-line")},
                 {QStringLiteral("terminalCount"), 2},
                 {QStringLiteral("connections"),
                  QVariantList{QStringLiteral("bus1"), QString{}}}}}}});
    const QVariantMap danglingBenchmarkBranch = NetworkValidator::validate(
        QStringLiteral("PF"), QStringLiteral("ieee-test"),
        QVariantMap{
            {QStringLiteral("buses"),
             QVariantList{
                 QVariantMap{{QStringLiteral("id"), QStringLiteral("bus1")}},
                 QVariantMap{{QStringLiteral("id"), QStringLiteral("bus2")}},
                 QVariantMap{{QStringLiteral("id"), QStringLiteral("bus3")}}}},
            {QStringLiteral("lines"),
             QVariantList{QVariantMap{
                 {QStringLiteral("id"), QStringLiteral("line_bad")},
                 {QStringLiteral("from"), QStringLiteral("bus1")},
                 {QStringLiteral("to"), QStringLiteral("missing_bus")}}}},
            {QStringLiteral("transformers"),
             QVariantList{QVariantMap{
                 {QStringLiteral("id"), QStringLiteral("transformer1")},
                 {QStringLiteral("from"), QStringLiteral("bus1")},
                 {QStringLiteral("to"), QStringLiteral("bus2")}}}},
            {QStringLiteral("loads"),
             QVariantList{
                 QVariantMap{{QStringLiteral("id"), QStringLiteral("load1")},
                             {QStringLiteral("bus"), QStringLiteral("bus1")}}}},
            {QStringLiteral("generators"),
             QVariantList{QVariantMap{
                 {QStringLiteral("id"), QStringLiteral("generator1")},
                 {QStringLiteral("bus"), QStringLiteral("bus2")}}}}});
    QVariantMap missingReferenceConfiguration = validConfiguration;
    missingReferenceConfiguration.remove(QStringLiteral("generators"));
    const QVariantMap missingPowerFlowReference = NetworkValidator::validate(
        QStringLiteral("PF"), QStringLiteral("editable"),
        missingReferenceConfiguration);
    QVariantMap gfmReferenceConfiguration = missingReferenceConfiguration;
    gfmReferenceConfiguration.insert(
        QStringLiteral("emt3Components"),
        QVariantList{
            QVariantMap{{QStringLiteral("id"), QStringLiteral("gfm1")},
                        {QStringLiteral("kind"), QStringLiteral("ssn-gfm")},
                        {QStringLiteral("terminalCount"), 1},
                        {QStringLiteral("connections"),
                         QVariantList{QStringLiteral("bus1")}}}});
    const QVariantMap gfmPowerFlowReference = NetworkValidator::validate(
        QStringLiteral("PF"), QStringLiteral("editable"),
        gfmReferenceConfiguration);
    const QVariantMap unsupportedComponent = NetworkValidator::validate(
        QStringLiteral("EMT"), QStringLiteral("emt3-canvas"),
        QVariantMap{
            {QStringLiteral("buses"),
             QVariantList{
                 QVariantMap{{QStringLiteral("id"), QStringLiteral("bus1")}}}},
            {QStringLiteral("emt3Components"),
             QVariantList{QVariantMap{
                 {QStringLiteral("id"), QStringLiteral("gen_unavailable")},
                 {QStringLiteral("kind"),
                  QStringLiteral("synchronous-generator-dq")},
                 {QStringLiteral("terminalCount"), 1},
                 {QStringLiteral("connections"),
                  QVariantList{QStringLiteral("bus1")}}}}}});
    QVariantMap inverterEventConfiguration = validConfiguration;
    inverterEventConfiguration.insert(
        QStringLiteral("buses"),
        QVariantList{
            QVariantMap{{QStringLiteral("id"), QStringLiteral("bus1")}}});
    inverterEventConfiguration.insert(
        QStringLiteral("emt3Components"),
        QVariantList{QVariantMap{
            {QStringLiteral("id"), QStringLiteral("inv1")},
            {QStringLiteral("kind"), QStringLiteral("vsi-average-dq")},
            {QStringLiteral("terminalCount"), 1},
            {QStringLiteral("connections"),
             QVariantList{QStringLiteral("bus1")}}}});
    inverterEventConfiguration.insert(
        QStringLiteral("events"),
        QVariantList{QVariantMap{
            {QStringLiteral("type"), QStringLiteral("setpoint")},
            {QStringLiteral("target"), QStringLiteral("inv1")},
            {QStringLiteral("parameter"), QStringLiteral("reactivePowerVar")},
            {QStringLiteral("value"), -250.0},
            {QStringLiteral("timeSeconds"), 0.05}}});
    const bool inverterEventAccepted =
        NetworkValidator::validate(QStringLiteral("EMT"),
                                   QStringLiteral("test"),
                                   inverterEventConfiguration)
            .value(QStringLiteral("errors"))
            .toStringList()
            .isEmpty();
    const bool inverterEventRejectedInDp =
        !NetworkValidator::validate(QStringLiteral("DP"),
                                    QStringLiteral("test"),
                                    inverterEventConfiguration)
             .value(QStringLiteral("errors"))
             .toStringList()
             .isEmpty();
    QVariantMap gfmEventConfiguration = inverterEventConfiguration;
    QVariantList gfmComponents =
        gfmEventConfiguration.value(QStringLiteral("emt3Components")).toList();
    QVariantMap gfmComponent = gfmComponents.first().toMap();
    gfmComponent.insert(QStringLiteral("kind"), QStringLiteral("ssn-gfm"));
    gfmComponent.insert(
        QStringLiteral("parameters"),
        QVariantMap{{QStringLiteral("activePowerW"), 10000.0},
                    {QStringLiteral("reactivePowerVar"), 5000.0},
                    {QStringLiteral("ratedApparentPowerVA"), 100000.0}});
    gfmComponents[0] = gfmComponent;
    gfmEventConfiguration.insert(QStringLiteral("emt3Components"),
                                 gfmComponents);
    const bool gfmEventAccepted =
        NetworkValidator::validate(QStringLiteral("EMT"),
                                   QStringLiteral("emt3-canvas"),
                                   gfmEventConfiguration)
            .value(QStringLiteral("errors"))
            .toStringList()
            .isEmpty();
    QVariantMap benchmarkGfmEventConfiguration = validConfiguration;
    QVariantList benchmarkGenerators =
        benchmarkGfmEventConfiguration.value(QStringLiteral("generators"))
            .toList();
    benchmarkGenerators.push_back(
        QVariantMap{{QStringLiteral("id"), QStringLiteral("benchmark_gfm")},
                    {QStringLiteral("bus"), QStringLiteral("bus1")},
                    {QStringLiteral("modelKind"), QStringLiteral("ssn-gfm")},
                    {QStringLiteral("ratedPowerVA"), 100000.0}});
    benchmarkGfmEventConfiguration.insert(QStringLiteral("generators"),
                                          benchmarkGenerators);
    benchmarkGfmEventConfiguration.insert(
        QStringLiteral("events"),
        QVariantList{QVariantMap{
            {QStringLiteral("type"), QStringLiteral("setpoint")},
            {QStringLiteral("target"), QStringLiteral("benchmark_gfm")},
            {QStringLiteral("parameter"), QStringLiteral("reactivePowerVar")},
            {QStringLiteral("value"), -250.0},
            {QStringLiteral("timeSeconds"), 0.05}}});
    const bool benchmarkGfmEventAccepted =
        NetworkValidator::validate(QStringLiteral("EMT"),
                                   QStringLiteral("ieee39"),
                                   benchmarkGfmEventConfiguration)
            .value(QStringLiteral("errors"))
            .toStringList()
            .isEmpty();
    const bool benchmarkGfmEventRejectedInDp =
        !NetworkValidator::validate(QStringLiteral("DP"),
                                    QStringLiteral("ieee39"),
                                    benchmarkGfmEventConfiguration)
             .value(QStringLiteral("errors"))
             .toStringList()
             .isEmpty();
    const QStringList invalidErrors =
        invalid.value(QStringLiteral("errors")).toStringList();
    const QStringList invalidComponentIds =
        invalid.value(QStringLiteral("errorComponentIds")).toStringList();
    const bool validAccepted =
        valid.value(QStringLiteral("errors")).toStringList().isEmpty();
    const bool invalidRejected =
        invalidErrors.size() >= 2 &&
        invalidComponentIds.contains(QStringLiteral("ghost"));
    const bool pfEventRejected =
        powerFlowEvents.value(QStringLiteral("errors"))
            .toStringList()
            .contains(QStringLiteral(
                "Scheduled events require DP or EMT because power "
                "flow has no time axis."));
    const bool excessiveStepsRejected =
        excessiveSteps.value(QStringLiteral("errors"))
            .toStringList()
            .contains(QStringLiteral(
                "Timestep and Runtime require more than 10 million steps, "
                "which exceeds the backend limit. Increase Timestep or "
                "reduce Runtime."));
    const bool danglingBusRejected =
        invalidTopology.value(QStringLiteral("errors"))
            .toStringList()
            .join(QLatin1Char('\n'))
            .contains(QStringLiteral("missing bus 'missing_bus'")) &&
        invalidTopology.value(QStringLiteral("errorComponentIds"))
            .toStringList()
            .contains(QStringLiteral("line_fault"));
    const bool oneBusGroundingAccepted =
        groundedBranch.value(QStringLiteral("errors")).toStringList().isEmpty();
    const bool danglingBenchmarkReferenceRejected =
        danglingBenchmarkBranch.value(QStringLiteral("errors"))
            .toStringList()
            .join(QLatin1Char('\n'))
            .contains(
                QStringLiteral("Line 'line_bad' references missing bus")) &&
        danglingBenchmarkBranch.value(QStringLiteral("errorComponentIds"))
            .toStringList()
            .contains(QStringLiteral("line_bad")) &&
        danglingBenchmarkBranch.value(QStringLiteral("warnings"))
            .toStringList()
            .join(QLatin1Char('\n'))
            .contains(QStringLiteral("Bus 'bus3' has no connected"));
    GuiController benchmarkValidator;
    QStringList benchmarkValidationErrors;
    for (const QString &benchmarkId :
         {QStringLiteral("ieee9-pf"), QStringLiteral("ieee39"),
          QStringLiteral("ieee118")}) {
      benchmarkValidator.setTemplateId(benchmarkId);
      for (const QString &domain : {QStringLiteral("PF"), QStringLiteral("DP"),
                                    QStringLiteral("EMT")}) {
        const QVariantMap findings = NetworkValidator::validate(
            domain, benchmarkId, benchmarkValidator.configuration());
        const QStringList errors =
            findings.value(QStringLiteral("errors")).toStringList();
        if (!errors.isEmpty())
          benchmarkValidationErrors
              << QStringLiteral("%1/%2: %3")
                     .arg(benchmarkId, domain,
                          errors.join(QStringLiteral("; ")));
      }
    }
    const bool missingPowerFlowReferenceRejected =
        missingPowerFlowReference.value(QStringLiteral("errors"))
            .toStringList()
            .join(QLatin1Char('\n'))
            .contains(QStringLiteral("Power flow needs a voltage reference"));
    const bool gfmPowerFlowReferenceAccepted =
        gfmPowerFlowReference.value(QStringLiteral("errors"))
            .toStringList()
            .isEmpty();
    const bool unsupportedComponentRejected =
        unsupportedComponent.value(QStringLiteral("errors"))
            .toStringList()
            .join(QLatin1Char('\n'))
            .contains(QStringLiteral("unavailable in the current EMT")) &&
        unsupportedComponent.value(QStringLiteral("errorComponentIds"))
            .toStringList()
            .contains(QStringLiteral("gen_unavailable"));
    GuiController preflightController;
    preflightController.setMode(QStringLiteral("EMT"));
    preflightController.setConfigurationValue(QStringLiteral("timeStepSeconds"),
                                              -1.0);
    preflightController.runSimulation();
    const QStringList preflightLogs = preflightController.logs();
    const bool rejectedBeforeLaunch =
        !preflightController.running() &&
        preflightController.errorTitle() ==
            QStringLiteral("Check the model before running") &&
        preflightController.errorDetails().contains(QStringLiteral(
            "Timestep must be a finite number greater than 0")) &&
        std::none_of(preflightLogs.cbegin(), preflightLogs.cend(),
                     [](const QString &line) {
                       return line.contains(QStringLiteral("Starting run "));
                     });
    GuiController disconnectedComponentController;
    disconnectedComponentController.setTemplateId(
        QStringLiteral("emt3-canvas"));
    disconnectedComponentController.createComponent(QStringLiteral("bus"), 0.25,
                                                    0.5);
    disconnectedComponentController.createComponent(QStringLiteral("bus"), 0.75,
                                                    0.5);
    const QString disconnectedLine =
        disconnectedComponentController.createComponent(
            QStringLiteral("pi-line"), 0.5, 0.5);
    disconnectedComponentController.runSimulation();
    const bool disconnectedComponentHighlighted =
        !disconnectedComponentController.running() &&
        disconnectedComponentController.validationComponentIds().contains(
            disconnectedLine);
    GuiController invalidParameterController;
    invalidParameterController.setTemplateId(QStringLiteral("emt3-canvas"));
    const QString parameterBus = invalidParameterController.createComponent(
        QStringLiteral("bus"), 0.5, 0.5);
    const QString invalidSource = invalidParameterController.createComponent(
        QStringLiteral("voltage-source-norton"), 0.5, 0.25);
    invalidParameterController.connectComponent(
        QStringLiteral("voltage-source-norton"), invalidSource, parameterBus,
        0);
    invalidParameterController.setComponentValue(
        QStringLiteral("voltage-source-norton"), invalidSource,
        QStringLiteral("resistanceOhm"), 0.0);
    invalidParameterController.runSimulation();
    const bool invalidParameterHighlighted =
        !invalidParameterController.running() &&
        invalidParameterController.validationComponentIds().contains(
            invalidSource) &&
        invalidParameterController.errorDetails().contains(invalidSource);
    if (!validAccepted || !invalidRejected || !pfEventRejected ||
        !excessiveStepsRejected || !rejectedBeforeLaunch ||
        !inverterEventAccepted || !inverterEventRejectedInDp ||
        !gfmEventAccepted || !benchmarkGfmEventAccepted ||
        !benchmarkGfmEventRejectedInDp || !danglingBusRejected ||
        !oneBusGroundingAccepted || !danglingBenchmarkReferenceRejected ||
        !missingPowerFlowReferenceRejected || !gfmPowerFlowReferenceAccepted ||
        !benchmarkValidationErrors.isEmpty() || !unsupportedComponentRejected ||
        !disconnectedComponentHighlighted || !invalidParameterHighlighted) {
      std::cerr
          << "Network validator failed: valid=" << validAccepted
          << ", invalid=" << invalidRejected
          << ", PF events=" << pfEventRejected
          << ", step limit=" << excessiveStepsRejected
          << ", preflight launch guard=" << rejectedBeforeLaunch
          << ", EMT inverter event=" << inverterEventAccepted
          << ", EMT GFM event=" << gfmEventAccepted
          << ", benchmark generator-list GFM event="
          << benchmarkGfmEventAccepted
          << ", benchmark DP GFM rejection=" << benchmarkGfmEventRejectedInDp
          << ", DP inverter rejection=" << inverterEventRejectedInDp
          << ", dangling bus=" << danglingBusRejected
          << ", one-bus grounded branch=" << oneBusGroundingAccepted
          << ", benchmark dangling references="
          << danglingBenchmarkReferenceRejected << ", valid IEEE cases="
          << benchmarkValidationErrors.join(QStringLiteral(" | ")).toStdString()
          << ", missing PF reference rejected="
          << missingPowerFlowReferenceRejected
          << ", GFM PF reference accepted=" << gfmPowerFlowReferenceAccepted
          << ", unsupported block=" << unsupportedComponentRejected
          << ", disconnected component highlighted="
          << disconnectedComponentHighlighted
          << ", invalid parameter highlighted=" << invalidParameterHighlighted
          << '\n';
      return EXIT_FAILURE;
    }
    std::cout << "Network validator: invalid time/events, dangling bus "
                 "references in benchmark and native topologies, and "
                 "unsupported blocks rejected with component "
                 "IDs and highlighted before launch; generator parameter "
                 "errors also identify/highlight their component; one-bus "
                 "grounded branches accepted; oversized runs rejected before "
                 "PF reference sources validated; "
                 "solver start; IEEE 9/39/118 pass PF/DP/EMT preflight; "
                 "supported VSI/GFM P/Q setpoints accepted in EMT only\n";
    return EXIT_SUCCESS;
  }
  if (app.arguments().contains(QStringLiteral("--verify-undo-redo"))) {
    GuiController controller;
    const double original = controller.configuration()
                                .value(QStringLiteral("loadActiveKw"))
                                .toDouble();
    controller.setConfigurationValue(QStringLiteral("loadActiveKw"), 275.0);
    const bool editIsUndoable = controller.canUndo();
    controller.undo();
    const double undone = controller.configuration()
                              .value(QStringLiteral("loadActiveKw"))
                              .toDouble();
    const bool editCanBeRedone = controller.canRedo();
    controller.redo();
    const double redone = controller.configuration()
                              .value(QStringLiteral("loadActiveKw"))
                              .toDouble();
    controller.setConfigurationValue(QStringLiteral("loadActiveKw"), 300.0);
    controller.setConfigurationValue(QStringLiteral("loadActiveKw"), 325.0);
    controller.undo();
    const double coalescedUndo = controller.configuration()
                                     .value(QStringLiteral("loadActiveKw"))
                                     .toDouble();
    controller.redo();
    const double coalescedRedo = controller.configuration()
                                     .value(QStringLiteral("loadActiveKw"))
                                     .toDouble();
    const bool consecutiveFieldEditsCoalesced =
        coalescedUndo == 275.0 && coalescedRedo == 325.0;
    controller.setConfigurationValue(QStringLiteral("loadReactiveKvar"), 60.0);
    controller.setConfigurationValue(QStringLiteral("loadActiveKw"), 350.0);
    controller.undo();
    const bool separateFieldsRemainSeparate =
        controller.configuration()
                .value(QStringLiteral("loadActiveKw"))
                .toDouble() == 325.0 &&
        controller.configuration()
                .value(QStringLiteral("loadReactiveKvar"))
                .toDouble() == 60.0;
    controller.createStarterModel();
    const auto componentWithId = [&controller](const QString &id) {
      for (const QVariant &entry : controller.configuration()
                                       .value(QStringLiteral("emt3Components"))
                                       .toList()) {
        const QVariantMap component = entry.toMap();
        if (component.value(QStringLiteral("id")).toString() == id)
          return component;
      }
      return QVariantMap{};
    };
    const QString createdId =
        controller.createComponent(QStringLiteral("pi-line"), 0.35, 0.35);
    const bool creationApplied =
        !createdId.isEmpty() && !componentWithId(createdId).isEmpty();
    controller.undo();
    const bool creationUndoRemoved = componentWithId(createdId).isEmpty();
    controller.redo();
    const bool creationRedoRestored = !componentWithId(createdId).isEmpty();
    controller.connectComponent(QStringLiteral("pi-line"), createdId,
                                QStringLiteral("bus1"), 0);
    const bool connectionApplied = componentWithId(createdId)
                                       .value(QStringLiteral("connections"))
                                       .toList()
                                       .value(0)
                                       .toString() == QStringLiteral("bus1");
    controller.undo();
    const bool connectionUndoRestored =
        componentWithId(createdId)
            .value(QStringLiteral("connections"))
            .toList()
            .value(0)
            .toString()
            .isEmpty();
    controller.redo();
    controller.moveComponent(QStringLiteral("pi-line"), createdId, 0.6, 0.7);
    controller.undo();
    const bool movementUndoRestored =
        std::abs(
            componentWithId(createdId).value(QStringLiteral("x")).toDouble() -
            0.35) < 1e-9 &&
        std::abs(
            componentWithId(createdId).value(QStringLiteral("y")).toDouble() -
            0.35) < 1e-9;
    controller.redo();
    controller.deleteComponent(QStringLiteral("pi-line"), createdId);
    const bool deletionApplied = componentWithId(createdId).isEmpty();
    controller.undo();
    const bool deletionUndoRestored = !componentWithId(createdId).isEmpty();
    const QString duplicateId =
        controller.duplicateComponent(QStringLiteral("pi-line_1"), 0.6, 0.7);
    controller.rotateComponent(duplicateId);
    const bool duplicateAndRotationApplied =
        !duplicateId.isEmpty() && componentWithId(duplicateId)
                                          .value(QStringLiteral("rotationDeg"))
                                          .toInt() == 90;
    controller.undo();
    const bool rotationUndoRestored = componentWithId(duplicateId)
                                          .value(QStringLiteral("rotationDeg"))
                                          .toInt() == 0;
    controller.undo();
    const bool duplicateUndoRemoved = componentWithId(duplicateId).isEmpty();
    const double originalLineResistance =
        componentWithId(createdId)
            .value(QStringLiteral("parameters"))
            .toMap()
            .value(QStringLiteral("resistanceOhm"), 0.01)
            .toDouble();
    controller.setComponentValue(QStringLiteral("pi-line"), createdId,
                                 QStringLiteral("resistanceOhm"), 0.2);
    const bool componentParameterApplied =
        std::abs(componentWithId(createdId)
                     .value(QStringLiteral("parameters"))
                     .toMap()
                     .value(QStringLiteral("resistanceOhm"))
                     .toDouble() -
                 0.2) < 1e-9;
    controller.undo();
    const bool componentParameterUndoRestored =
        std::abs(componentWithId(createdId)
                     .value(QStringLiteral("parameters"))
                     .toMap()
                     .value(QStringLiteral("resistanceOhm"))
                     .toDouble() -
                 originalLineResistance) < 1e-9;
    controller.redo();
    const bool componentParameterRedoRestored =
        std::abs(componentWithId(createdId)
                     .value(QStringLiteral("parameters"))
                     .toMap()
                     .value(QStringLiteral("resistanceOhm"))
                     .toDouble() -
                 0.2) < 1e-9;
    const int eventIndex =
        controller.addCanvasEvent(QStringLiteral("load-step"));
    const auto eventList = [&controller]() {
      return controller.configuration()
          .value(QStringLiteral("events"))
          .toList();
    };
    const bool eventCreationApplied =
        eventIndex >= 0 && eventList().size() == 1;
    controller.undo();
    const bool eventCreationUndoRemoved = eventList().isEmpty();
    controller.redo();
    const bool eventCreationRedoRestored = eventList().size() == 1;
    if (eventCreationRedoRestored) {
      controller.updateCanvasEvent(eventIndex, QStringLiteral("timeSeconds"),
                                   0.025);
    }
    const double changedEventTime =
        eventList().isEmpty() ? 0.0
                              : eventList()
                                    .first()
                                    .toMap()
                                    .value(QStringLiteral("timeSeconds"))
                                    .toDouble();
    controller.undo();
    const bool eventEditUndoRestored =
        eventList().size() == 1 && eventList()
                                           .first()
                                           .toMap()
                                           .value(QStringLiteral("timeSeconds"))
                                           .toDouble() != changedEventTime;
    controller.redo();
    const bool eventEditRedoRestored =
        eventList().size() == 1 &&
        std::abs(eventList()
                     .first()
                     .toMap()
                     .value(QStringLiteral("timeSeconds"))
                     .toDouble() -
                 changedEventTime) < 1e-9;
    controller.removeCanvasEvent(eventIndex);
    const bool eventRemovalApplied = eventList().isEmpty();
    controller.undo();
    const bool eventRemovalUndoRestored = eventList().size() == 1;
    controller.redo();
    const bool eventRemovalRedoRemoved = eventList().isEmpty();
    if (!editIsUndoable || !editCanBeRedone || undone != original ||
        redone != 275.0 || !controller.modified() ||
        !consecutiveFieldEditsCoalesced || !separateFieldsRemainSeparate ||
        !creationApplied || !creationUndoRemoved || !creationRedoRestored ||
        !connectionApplied || !connectionUndoRestored ||
        !movementUndoRestored || !deletionApplied || !deletionUndoRestored ||
        !duplicateAndRotationApplied || !rotationUndoRestored ||
        !duplicateUndoRemoved || !componentParameterApplied ||
        !componentParameterUndoRestored || !componentParameterRedoRestored ||
        !eventCreationApplied || !eventCreationUndoRemoved ||
        !eventCreationRedoRestored || !eventEditUndoRestored ||
        !eventEditRedoRestored || !eventRemovalApplied ||
        !eventRemovalUndoRestored || !eventRemovalRedoRemoved) {
      std::cerr << "Undo/redo verification failed: undoable=" << editIsUndoable
                << ", redoable=" << editCanBeRedone << ", original=" << original
                << ", after undo=" << undone << ", after redo=" << redone
                << ", duplicate=" << duplicateAndRotationApplied
                << ", rotation undo=" << rotationUndoRestored
                << ", duplicate undo=" << duplicateUndoRemoved
                << ", coalesced edits=" << consecutiveFieldEditsCoalesced
                << ", distinct fields=" << separateFieldsRemainSeparate
                << " (undo=" << coalescedUndo << ", redo=" << coalescedRedo
                << "), create=" << creationUndoRemoved << "/"
                << creationRedoRestored
                << ", connection=" << connectionUndoRestored
                << ", move=" << movementUndoRestored
                << ", delete=" << deletionUndoRestored
                << ", component parameter=" << componentParameterUndoRestored
                << "/" << componentParameterRedoRestored
                << ", event create=" << eventCreationUndoRemoved << "/"
                << eventCreationRedoRestored
                << ", event edit=" << eventEditUndoRestored << "/"
                << eventEditRedoRestored
                << ", event removal=" << eventRemovalUndoRestored << "/"
                << eventRemovalRedoRemoved << "\n";
      return EXIT_FAILURE;
    }
    std::cout << "Undo/redo covers creation, deletion, movement, connection, "
                 "rotation, component parameters, event creation/edit/removal, "
                 "same-field coalescing, and separate-field boundaries\n";
    return EXIT_SUCCESS;
  }
  if (app.arguments().contains(QStringLiteral("--verify-ieee9-edits"))) {
    try {
      GuiController startupDefaults;
      if (startupDefaults.mode() != QStringLiteral("EMT"))
        throw std::runtime_error(
            "A newly opened GUI did not select EMT as its default mode.");
      GuiController staleEventController;
      staleEventController.setTemplateId(QStringLiteral("ieee9-pf"));
      const QString staleExtraLoad = staleEventController.createComponent(
          QStringLiteral("rx-load"), 0.4, 0.4);
      staleEventController.setTemplateId(QStringLiteral("ieee118"));
      if (staleEventController.mode() != QStringLiteral("EMT"))
        throw std::runtime_error(
            "Selecting a benchmark changed the normal EMT mode.");
      const int ieee118LoadStep =
          staleEventController.addCanvasEvent(QStringLiteral("load-step"));
      const QVariantList ieee118Events = staleEventController.configuration()
                                             .value(QStringLiteral("events"))
                                             .toList();
      const QVariantList ieee118Loads = staleEventController.configuration()
                                            .value(QStringLiteral("loads"))
                                            .toList();
      if (ieee118LoadStep < 0 || ieee118Events.isEmpty() ||
          ieee118Events.last().toMap().value(QStringLiteral("target")) ==
              staleExtraLoad ||
          std::none_of(
              ieee118Loads.cbegin(), ieee118Loads.cend(),
              [&ieee118Events](const QVariant &entry) {
                return entry.toMap().value(QStringLiteral("id")) ==
                       ieee118Events.last().toMap().value(
                           QStringLiteral("target"));
              }))
        throw std::runtime_error(
            "Switching from IEEE 9 left an orphan load in the IEEE 118 event "
            "target list.");
      GuiController defaults;
      const QVariantMap baselineConfiguration = defaults.configuration();
      const QVariantMap baseline =
          DpsimPowerFlow{}.solveIeee9(baselineConfiguration);
      const QVariantList baselineVoltages =
          baseline.value(QStringLiteral("voltagePu")).toList();
      QVariantMap slackLoadConfiguration = baselineConfiguration;
      slackLoadConfiguration.insert(
          QStringLiteral("extraLoads"),
          QVariantList{QVariantMap{
              {QStringLiteral("id"), QStringLiteral("rx-load-test")},
              {QStringLiteral("bus"), QStringLiteral("BUS1")},
              {QStringLiteral("activePowerMw"), 3.0},
              {QStringLiteral("reactivePowerMvar"), 0.015}}});
      const QVariantList slackLoadResults =
          DpsimPowerFlow{}
              .solveIeee9(slackLoadConfiguration)
              .value(QStringLiteral("loadConsumptionMw"))
              .toList();
      if (slackLoadResults.size() != baselineVoltages.size() ||
          std::abs(slackLoadResults[0].toDouble() + 3.0) > 1e-9)
        throw std::runtime_error(
            "An RX load on the IEEE 9 slack bus was not reflected in the "
            "load-consumption result series.");
      const auto baseValue = [&baselineConfiguration](const QString &id,
                                                      const QString &field) {
        for (const QVariant &entry :
             baselineConfiguration.value(QStringLiteral("baseComponents"))
                 .toList()) {
          const QVariantMap component = entry.toMap();
          if (component.value(QStringLiteral("id")).toString() == id)
            return component.value(field).toDouble();
        }
        throw std::runtime_error(
            ("Missing IEEE 9-bus component " + id.toStdString()).c_str());
      };
      const auto verifyChange =
          [&baselineVoltages](GuiController &controller, const QString &kind,
                              const QString &id, const QString &field,
                              double changedValue) {
            controller.setComponentValue(kind, id, field, changedValue);
            const QVariantMap changed =
                DpsimPowerFlow{}.solveIeee9(controller.configuration());
            const QVariantList voltages =
                changed.value(QStringLiteral("voltagePu")).toList();
            bool different = voltages.size() != baselineVoltages.size();
            for (qsizetype i = 0; !different && i < voltages.size(); ++i)
              different = std::abs(voltages[i].toDouble() -
                                   baselineVoltages[i].toDouble()) > 1e-9;
            if (!different)
              throw std::runtime_error(
                  (id + QStringLiteral(" edit did not affect ") +
                   QStringLiteral("IEEE 9-bus PF results"))
                      .toStdString());
          };
      std::vector<std::tuple<QString, QString, QString, double>> edits;
      for (const QVariant &entry :
           baselineConfiguration.value(QStringLiteral("baseComponents"))
               .toList()) {
        const QVariantMap component = entry.toMap();
        const QString kind = component.value(QStringLiteral("kind")).toString();
        const QString id = component.value(QStringLiteral("id")).toString();
        QString field;
        double value = 0.0;
        if (kind == QStringLiteral("load")) {
          field = QStringLiteral("activePowerMw");
          value = baseValue(id, field) * 1.5;
        } else if (kind == QStringLiteral("source") &&
                   component.value(QStringLiteral("busType")).toString() ==
                       QStringLiteral("Slack")) {
          field = QStringLiteral("voltageV");
          value = baseValue(id, field) * 1.01;
        } else if (kind == QStringLiteral("source")) {
          field = QStringLiteral("activePowerKw");
          value = baseValue(id, field) + 1000.0;
        } else if (kind == QStringLiteral("line")) {
          field = QStringLiteral("resistanceOhm");
          value = baseValue(id, field) * 1.5;
        } else if (kind == QStringLiteral("transformer")) {
          field = QStringLiteral("inductanceH");
          value = baseValue(id, field) * 1.5;
        }
        if (!field.isEmpty())
          edits.emplace_back(kind, id, field, value);
      }
      for (const auto &edit : edits) {
        GuiController edited;
        const auto [kind, id, field, value] = edit;
        verifyChange(edited, kind, id, field, value);
        std::cout << "IEEE 9-bus " << kind.toStdString() << ' '
                  << id.toStdString() << " edit changes PF results\n";
      }
      QVariantMap network = baselineConfiguration;
      QVariantList buses =
          network.value(QStringLiteral("layoutBuses")).toList();
      QVariantList lines, transformers, loads, generators;
      QVariantMap nominalVoltages;
      QString sourceBus;
      double sourceVoltage = 0.0;
      for (const QVariant &value :
           baselineConfiguration.value(QStringLiteral("baseComponents"))
               .toList()) {
        const QVariantMap component = value.toMap();
        const QString kind = component.value(QStringLiteral("kind")).toString();
        const QString id = component.value(QStringLiteral("id")).toString();
        if (kind == QStringLiteral("source")) {
          const QString bus = component.value(QStringLiteral("bus")).toString();
          const double voltage =
              component.value(QStringLiteral("voltageV")).toDouble();
          nominalVoltages.insert(bus, voltage);
          if (component.value(QStringLiteral("busType")).toString() ==
              QStringLiteral("Slack")) {
            sourceBus = bus;
            sourceVoltage = voltage;
          } else {
            const double activePowerW =
                component.value(QStringLiteral("activePowerKw")).toDouble() *
                1000.0;
            const double reactivePowerVar =
                component.value(QStringLiteral("reactivePowerKvar"))
                    .toDouble() *
                1000.0;
            generators.push_back(QVariantMap{
                {QStringLiteral("id"), id},
                {QStringLiteral("bus"), bus},
                {QStringLiteral("ratedPowerVA"),
                 std::max(component.value(QStringLiteral("ratedPowerKVA"))
                                  .toDouble() *
                              1000.0,
                          std::hypot(activePowerW, reactivePowerVar) * 1.01)},
                {QStringLiteral("activePowerW"), activePowerW},
                {QStringLiteral("reactivePowerVar"), reactivePowerVar},
                {QStringLiteral("voltageV"), voltage}});
          }
        } else if (kind == QStringLiteral("load")) {
          loads.push_back(QVariantMap{
              {QStringLiteral("id"), id},
              {QStringLiteral("bus"), component.value(QStringLiteral("bus"))},
              {QStringLiteral("activePowerKw"),
               component.value(QStringLiteral("activePowerMw")).toDouble() *
                   1000.0},
              {QStringLiteral("reactivePowerKvar"),
               component.value(QStringLiteral("reactivePowerMvar")).toDouble() *
                   1000.0}});
        } else if (kind == QStringLiteral("line")) {
          lines.push_back(component);
        } else if (kind == QStringLiteral("transformer")) {
          QVariantMap transformer = component;
          transformer.insert(QStringLiteral("ratedPowerVA"), 100e6);
          transformers.push_back(transformer);
          nominalVoltages.insert(
              component.value(QStringLiteral("from")).toString(),
              component.value(QStringLiteral("nominalVoltagePrimaryV")));
          nominalVoltages.insert(
              component.value(QStringLiteral("to")).toString(),
              component.value(QStringLiteral("nominalVoltageSecondaryV")));
        }
      }
      for (QVariant &value : buses) {
        QVariantMap bus = value.toMap();
        bus.insert(QStringLiteral("nominalVoltageV"),
                   nominalVoltages.value(
                       bus.value(QStringLiteral("id")).toString(), 230000.0));
        value = bus;
      }
      network.insert(QStringLiteral("buses"), buses);
      network.insert(QStringLiteral("lines"), lines);
      network.insert(QStringLiteral("transformers"), transformers);
      network.insert(QStringLiteral("loads"), loads);
      network.insert(QStringLiteral("generators"), generators);
      network.insert(QStringLiteral("sourceBus"), sourceBus);
      network.insert(QStringLiteral("sourceVoltageKv"), sourceVoltage / 1000.0);
      network.insert(QStringLiteral("plotLine"), QStringLiteral("baseLine54"));
      network.insert(QStringLiteral("_mergeExistingNetwork"), true);
      network.insert(
          QStringLiteral("emt3Components"),
          QVariantList{QVariantMap{
              {QStringLiteral("id"), QStringLiteral("test_added_gfm")},
              {QStringLiteral("kind"), QStringLiteral("ssn-gfm")},
              {QStringLiteral("terminalCount"), 1},
              {QStringLiteral("connections"),
               QVariantList{QStringLiteral("BUS4")}},
              {QStringLiteral("parameters"),
               QVariantMap{{QStringLiteral("ratedApparentPowerVA"), 100e6},
                           {QStringLiteral("activePowerW"), 25e6},
                           {QStringLiteral("voltageV"), 230000.0}}}}});
      const QVariantMap translated =
          DpsimEmt3CaseGenerator::toNetworkConfiguration(network);
      const QStringList translationErrors =
          translated.value(QStringLiteral("errors")).toStringList();
      if (!translationErrors.isEmpty())
        throw std::runtime_error(
            translationErrors.join(QLatin1Char('\n')).toStdString());
      network.insert(QStringLiteral("_canvasNetworkConfiguration"),
                     translated.value(QStringLiteral("configuration")));
      const QVariantMap addedResult = DpsimSimulationAdapter{}.run(
          QStringLiteral("PF"), QStringLiteral("ieee9-pf"), network);
      const QVariantList addedVoltages =
          addedResult.value(QStringLiteral("voltagePu")).toList();
      bool addedComponentChangedResults =
          addedVoltages.size() != baselineVoltages.size();
      for (qsizetype i = 0;
           !addedComponentChangedResults && i < addedVoltages.size(); ++i)
        addedComponentChangedResults =
            std::abs(addedVoltages[i].toDouble() -
                     baselineVoltages[i].toDouble()) > 1e-9;
      if (!addedComponentChangedResults)
        throw std::runtime_error(
            "IEEE 9-bus did not include the added GFM in the next PF run");
      QVariantMap rxLoadInput = network;
      rxLoadInput.remove(QStringLiteral("_canvasNetworkConfiguration"));
      rxLoadInput.insert(
          QStringLiteral("emt3Components"),
          QVariantList{QVariantMap{
              {QStringLiteral("id"), QStringLiteral("rx-load_1")},
              {QStringLiteral("kind"), QStringLiteral("rx-load")},
              {QStringLiteral("terminalCount"), 1},
              {QStringLiteral("connections"), QVariantList{sourceBus}},
              {QStringLiteral("parameters"),
               QVariantMap{{QStringLiteral("activePowerW"), 3e6},
                           {QStringLiteral("reactivePowerVar"), 15e3}}}}});
      const QVariantMap translatedRxLoad =
          DpsimEmt3CaseGenerator::toNetworkConfiguration(rxLoadInput);
      const QStringList rxTranslationErrors =
          translatedRxLoad.value(QStringLiteral("errors")).toStringList();
      if (!rxTranslationErrors.isEmpty())
        throw std::runtime_error(
            rxTranslationErrors.join(QLatin1Char('\n')).toStdString());
      QVariantMap rxLoadNetwork =
          translatedRxLoad.value(QStringLiteral("configuration")).toMap();
      rxLoadNetwork.insert(QStringLiteral("timeStepSeconds"), 5e-5);
      rxLoadNetwork.insert(QStringLiteral("simulationTimeSeconds"), 0.1);
      const QVariantMap rxLoadEmt =
          DpsimNetworkRunner{}.run(QStringLiteral("EMT"), rxLoadNetwork);
      if (rxLoadEmt.value(QStringLiteral("sampleCount")).toInt() < 2)
        throw std::runtime_error(
            "IEEE 9-bus EMT did not return samples after adding an RX load.");
      GuiController rxLoadController;
      rxLoadController.setTemplateId(QStringLiteral("ieee9-pf"));
      rxLoadController.setMode(QStringLiteral("EMT"));
      rxLoadController.setConfigurationValue(QStringLiteral("timeStepSeconds"),
                                             5e-5);
      rxLoadController.setConfigurationValue(
          QStringLiteral("simulationTimeSeconds"), 0.1);
      const QString rxLoadId =
          rxLoadController.createComponent(QStringLiteral("rx-load"), 0.5, 0.5);
      rxLoadController.connectComponent(QStringLiteral("rx-load"), rxLoadId,
                                        QStringLiteral("BUS1"), 0);
      rxLoadController.setComponentValue(QStringLiteral("rx-load"), rxLoadId,
                                         QStringLiteral("activePowerW"), 3e6);
      rxLoadController.setComponentValue(QStringLiteral("rx-load"), rxLoadId,
                                         QStringLiteral("reactivePowerVar"),
                                         15e3);
      const int loadStepEvent =
          rxLoadController.addCanvasEvent(QStringLiteral("load-step"));
      if (loadStepEvent < 0)
        throw std::runtime_error(
            "The IEEE 9-bus model did not offer scheduled load events.");
      rxLoadController.updateCanvasEvent(loadStepEvent,
                                         QStringLiteral("timeSeconds"), 0.05);
      rxLoadController.updateCanvasEvent(loadStepEvent,
                                         QStringLiteral("target"), rxLoadId);
      rxLoadController.updateCanvasEvent(loadStepEvent,
                                         QStringLiteral("parameter"),
                                         QStringLiteral("activePowerW"));
      rxLoadController.updateCanvasEvent(loadStepEvent, QStringLiteral("value"),
                                         4e6);
      QEventLoop simulationLoop;
      QObject::connect(&rxLoadController, &GuiController::runningChanged,
                       &simulationLoop, [&]() {
                         if (!rxLoadController.running())
                           simulationLoop.quit();
                       });
      QTimer::singleShot(120000, &simulationLoop, &QEventLoop::quit);
      rxLoadController.runSimulation();
      if (rxLoadController.running())
        simulationLoop.exec();
      const QVariantMap guiRxResults = rxLoadController.results();
      if (!rxLoadController.errorTitle().isEmpty() ||
          guiRxResults.value(QStringLiteral("sampleCount")).toInt() < 2)
        throw std::runtime_error(("IEEE 9-bus GUI EMT with RX load failed: " +
                                  rxLoadController.errorDetails().toStdString())
                                     .c_str());
      const QVariantList time =
          guiRxResults.value(QStringLiteral("time")).toList();
      const QVariantList active =
          guiRxResults.value(QStringLiteral("activePower")).toList();
      if (time.size() != active.size() || time.size() < 1500)
        throw std::runtime_error(
            "The scheduled IEEE 9-bus EMT run returned too few samples.");
      qsizetype beforeEvent = 0;
      qsizetype afterEvent = active.size() - 1;
      for (qsizetype i = 0; i < time.size(); ++i) {
        if (time[i].toDouble() < 0.045)
          beforeEvent = i;
        if (time[i].toDouble() < 0.095)
          afterEvent = i;
      }
      if (std::abs(active[afterEvent].toDouble() -
                   active[beforeEvent].toDouble()) < 0.1)
        throw std::runtime_error("The IEEE 9-bus load-step event did not "
                                 "change logged active power.");
      const QVariantList series =
          guiRxResults.value(QStringLiteral("plotSeries")).toList();
      const bool hasRmsPu = std::any_of(
          series.cbegin(), series.cend(), [](const QVariant &entry) {
            const QVariantMap map = entry.toMap();
            return map.value(QStringLiteral("unit")).toString() ==
                       QStringLiteral("pu") &&
                   map.value(QStringLiteral("name"))
                       .toString()
                       .contains(QStringLiteral("Voltage RMS"));
          });
      if (!hasRmsPu)
        throw std::runtime_error("The IEEE 9-bus EMT plots did not include "
                                 "selectable RMS voltage in per unit.");
      std::cout << "IEEE 9-bus added GFM changes the next PF results\n";
      std::cout << "IEEE 9-bus GUI load-step event changes EMT results; RMS "
                   "voltage in pu is available as a plot series\n";
      std::cout << "GUI startup defaults to EMT and IEEE case switching clears "
                   "stale event targets\n";
      return EXIT_SUCCESS;
    } catch (const std::exception &error) {
      std::cerr << "IEEE 9-bus edit verification failed: " << error.what()
                << '\n';
      return EXIT_FAILURE;
    }
  }
  if (app.arguments().contains(QStringLiteral("--run-ieee9-timing-smoke"))) {
    DpsimIeee9Runner runner;
    const QVariantMap configuration{
        {QStringLiteral("timeStepSeconds"), 1e-4},
        {QStringLiteral("simulationTimeSeconds"), 2e-4}};
    try {
      for (const QString &mode :
           {QStringLiteral("DP"), QStringLiteral("EMT")}) {
        const QVariantMap result = runner.run(mode, configuration);
        if (result.value(QStringLiteral("sampleCount")).toInt() < 2)
          throw std::runtime_error(
              (mode +
               QStringLiteral(" ignored the configured duration or timestep."))
                  .toStdString());
        const QVariantList time = result.value(QStringLiteral("time")).toList();
        if (time.isEmpty() || time.back().toDouble() > 2.1e-4)
          throw std::runtime_error(
              (mode + QStringLiteral(" ran beyond the configured duration."))
                  .toStdString());
      }
      bool rejectedHugeRun = false;
      try {
        runner.run(QStringLiteral("DP"),
                   {{QStringLiteral("timeStepSeconds"), 1e-9},
                    {QStringLiteral("simulationTimeSeconds"), 1.0}});
      } catch (const std::invalid_argument &) {
        rejectedHugeRun = true;
      }
      if (!rejectedHugeRun)
        throw std::runtime_error(
            "The IEEE 9-bus runner accepted an impractical step count.");
      std::cout << "IEEE 9-bus DP/EMT timing controls and step limit passed.\n";
      return EXIT_SUCCESS;
    } catch (const std::exception &error) {
      std::cerr << "IEEE 9-bus timing smoke failed: " << error.what() << '\n';
      return EXIT_FAILURE;
    }
  }
  if (app.arguments().contains(
          QStringLiteral("--run-canvas-pv-generator-smoke"))) {
    const QVariantMap configuration{
        {QStringLiteral("sourceBus"), QStringLiteral("bus1")},
        {QStringLiteral("sourceVoltageKv"), 0.4},
        {QStringLiteral("frequencyHz"), 50.0},
        {QStringLiteral("timeStepSeconds"), 1e-5},
        {QStringLiteral("simulationTimeSeconds"), 1e-4},
        {QStringLiteral("plotBus"), QStringLiteral("bus2")},
        {QStringLiteral("plotLine"), QStringLiteral("line1")},
        {QStringLiteral("buses"),
         QVariantList{
             QVariantMap{{QStringLiteral("id"), QStringLiteral("bus1")},
                         {QStringLiteral("name"), QStringLiteral("Slack")},
                         {QStringLiteral("nominalVoltageV"), 400.0}},
             QVariantMap{
                 {QStringLiteral("id"), QStringLiteral("bus2")},
                 {QStringLiteral("name"), QStringLiteral("Generator bus")},
                 {QStringLiteral("nominalVoltageV"), 400.0}}}},
        {QStringLiteral("lines"),
         QVariantList{
             QVariantMap{{QStringLiteral("id"), QStringLiteral("line1")},
                         {QStringLiteral("from"), QStringLiteral("bus1")},
                         {QStringLiteral("to"), QStringLiteral("bus2")},
                         {QStringLiteral("resistanceOhm"), 0.05},
                         {QStringLiteral("inductanceH"), 1e-3},
                         {QStringLiteral("capacitanceF"), 1e-6}}}},
        {QStringLiteral("loads"),
         QVariantList{
             QVariantMap{{QStringLiteral("id"), QStringLiteral("load1")},
                         {QStringLiteral("bus"), QStringLiteral("bus2")},
                         {QStringLiteral("activePowerKw"), 10.0},
                         {QStringLiteral("reactivePowerKvar"), 2.0}}}},
        {QStringLiteral("generators"),
         QVariantList{
             QVariantMap{{QStringLiteral("id"), QStringLiteral("generator1")},
                         {QStringLiteral("bus"), QStringLiteral("bus2")},
                         {QStringLiteral("ratedPowerVA"), 50000.0},
                         {QStringLiteral("activePowerW"), 5000.0},
                         {QStringLiteral("voltageV"), 400.0}}}}};
    try {
      DpsimNetworkRunner runner;
      const QVariantMap pf = runner.run(QStringLiteral("PF"), configuration);
      const QVariantList voltages =
          pf.value(QStringLiteral("voltagePu")).toList();
      if (voltages.size() != 2 ||
          std::abs(voltages[0].toDouble() - 1.0) > 1e-3 ||
          std::abs(voltages[1].toDouble() - 1.0) > 1e-3)
        throw std::runtime_error(
            "The PV generator PF operating point was not correct.");
      const QVariantMap dp = runner.run(QStringLiteral("DP"), configuration);
      const QVariantMap emt = runner.run(QStringLiteral("EMT"), configuration);
      if (dp.value(QStringLiteral("sampleCount")).toInt() < 2 ||
          emt.value(QStringLiteral("sampleCount")).toInt() < 2)
        throw std::runtime_error("The PV generator dynamic runs did not return "
                                 "time-series samples.");
      QVariantMap oversizedRun = configuration;
      oversizedRun.insert(QStringLiteral("timeStepSeconds"), 1e-9);
      oversizedRun.insert(QStringLiteral("simulationTimeSeconds"), 1.0);
      bool rejectedOversizedRun = false;
      try {
        runner.run(QStringLiteral("DP"), oversizedRun);
      } catch (const std::invalid_argument &) {
        rejectedOversizedRun = true;
      }
      if (!rejectedOversizedRun)
        throw std::runtime_error(
            "The editable network runner accepted an impractical step count.");
      std::cout << "PV generator PF/DP/EMT initialization and dynamic step "
                   "limit passed.\n";
      return EXIT_SUCCESS;
    } catch (const std::exception &error) {
      std::cerr << "PV generator PF/DP/EMT smoke failed: " << error.what()
                << '\n';
      return EXIT_FAILURE;
    }
  }
  if (app.arguments().contains(
          QStringLiteral("--run-canvas-multidomain-smoke"))) {
    const auto component = [](const QString &id, const QString &kind,
                              const QStringList &connections,
                              const QVariantMap &parameters) {
      return QVariantMap{{QStringLiteral("id"), id},
                         {QStringLiteral("kind"), kind},
                         {QStringLiteral("connections"), connections},
                         {QStringLiteral("parameters"), parameters}};
    };
    QVariantMap canvas{
        {QStringLiteral("frequencyHz"), 50.0},
        {QStringLiteral("timeStepSeconds"), 1e-5},
        {QStringLiteral("simulationTimeSeconds"), 1e-4},
        {QStringLiteral("nominalVoltageV"), 400.0},
        {QStringLiteral("buses"),
         QVariantList{
             QVariantMap{{QStringLiteral("id"), QStringLiteral("bus1")},
                         {QStringLiteral("name"), QStringLiteral("Bus 1")}},
             QVariantMap{{QStringLiteral("id"), QStringLiteral("bus2")},
                         {QStringLiteral("name"), QStringLiteral("Bus 2")}},
             QVariantMap{{QStringLiteral("id"), QStringLiteral("bus3")},
                         {QStringLiteral("name"), QStringLiteral("Bus 3")}}}},
        {QStringLiteral("emt3Components"),
         QVariantList{
             component(QStringLiteral("slack"),
                       QStringLiteral("voltage-source"),
                       {QStringLiteral("bus1")},
                       {{QStringLiteral("voltageV"), 400.0}}),
             component(QStringLiteral("ideal_generator"),
                       QStringLiteral("synchronous-generator-ideal"),
                       {QStringLiteral("bus2")},
                       {{QStringLiteral("ratedApparentPowerVA"), 50000.0},
                        {QStringLiteral("activePowerW"), 5000.0},
                        {QStringLiteral("voltageV"), 400.0}}),
             component(QStringLiteral("line1"), QStringLiteral("rx-line"),
                       {QStringLiteral("bus1"), QStringLiteral("bus2")},
                       {{QStringLiteral("resistanceOhm"), 0.05},
                        {QStringLiteral("inductanceH"), 1e-3},
                        {QStringLiteral("capacitanceF"), 1e-6}}),
             component(QStringLiteral("half_line"),
                       QStringLiteral("half-decoupling-line"),
                       {QStringLiteral("bus1"), QStringLiteral("bus2")},
                       {{QStringLiteral("resistanceOhm"), 0.05},
                        {QStringLiteral("inductanceH"), 1e-3},
                        {QStringLiteral("capacitanceF"), 1e-6}}),
             component(QStringLiteral("transformer1"),
                       QStringLiteral("transformer"),
                       {QStringLiteral("bus2"), QStringLiteral("bus3")},
                       {{QStringLiteral("nominalVoltagePrimaryV"), 400.0},
                        {QStringLiteral("nominalVoltageSecondaryV"), 230.0},
                        {QStringLiteral("ratedPowerVA"), 100000.0},
                        {QStringLiteral("ratioAbs"), 400.0 / 230.0},
                        {QStringLiteral("resistanceOhm"), 0.05},
                        {QStringLiteral("inductanceH"), 1e-3}}),
             component(QStringLiteral("load1"), QStringLiteral("pq-load"),
                       {QStringLiteral("bus3")},
                       {{QStringLiteral("activePowerW"), 10000.0},
                        {QStringLiteral("reactivePowerVar"), 2000.0}}),
             component(QStringLiteral("gfl_injection"), QStringLiteral("gfl"),
                       {QStringLiteral("bus3")},
                       {{QStringLiteral("activePowerW"), 1000.0},
                        {QStringLiteral("reactivePowerVar"), 200.0}}),
             component(QStringLiteral("state_space_injection"),
                       QStringLiteral("vsi-state-space"),
                       {QStringLiteral("bus3")},
                       {{QStringLiteral("activePowerW"), 1000.0},
                        {QStringLiteral("reactivePowerVar"), 200.0},
                        {QStringLiteral("couplingResistanceOhm"), 0.2}}),
             component(QStringLiteral("ideal_current_load"),
                       QStringLiteral("current-source"),
                       {QStringLiteral("bus3")},
                       {{QStringLiteral("activePowerW"), 100.0},
                        {QStringLiteral("reactivePowerVar"), 20.0}}),
             component(QStringLiteral("controlled_current_load"),
                       QStringLiteral("controlled-current-source"),
                       {QStringLiteral("bus3")},
                       {{QStringLiteral("activePowerW"), 100.0},
                        {QStringLiteral("reactivePowerVar"), 20.0}}),
             component(QStringLiteral("grounded_resistor"),
                       QStringLiteral("resistor"),
                       {QStringLiteral("bus3"), QString()},
                       {{QStringLiteral("resistanceOhm"), 100.0}}),
             component(QStringLiteral("bus_resistor"),
                       QStringLiteral("resistor"),
                       {QStringLiteral("bus1"), QStringLiteral("bus2")},
                       {{QStringLiteral("resistanceOhm"), 1000.0}}),
             component(QStringLiteral("grounded_capacitor"),
                       QStringLiteral("capacitor"),
                       {QString(), QStringLiteral("bus3")},
                       {{QStringLiteral("capacitanceF"), 1e-6}}),
             component(QStringLiteral("grounded_inductor"),
                       QStringLiteral("inductor"),
                       {QStringLiteral("bus3"), QString()},
                       {{QStringLiteral("inductanceH"), 0.1}}),
             component(QStringLiteral("piecewise_inductor"),
                       QStringLiteral("piecewise-linear-inductor"),
                       {QStringLiteral("bus3")},
                       {{QStringLiteral("inductanceH"), 0.01},
                        {QStringLiteral("kneeCurrentA"), 100.0},
                        {QStringLiteral("saturationCurrentA"), 200.0},
                        {QStringLiteral("saturationInductanceH"), 0.001}}),
             component(QStringLiteral("grounded_shunt"),
                       QStringLiteral("shunt"), {QStringLiteral("bus3")},
                       {{QStringLiteral("conductanceS"), 1e-6},
                        {QStringLiteral("susceptanceS"), 1e-5}}),
             component(QStringLiteral("tie_switch"), QStringLiteral("switch"),
                       {QStringLiteral("bus1"), QStringLiteral("bus2")},
                       {{QStringLiteral("openResistanceOhm"), 1e6},
                        {QStringLiteral("closedResistanceOhm"), 1e-3},
                        {QStringLiteral("closed"), true}}),
             component(QStringLiteral("series_tie"),
                       QStringLiteral("series-switch"),
                       {QStringLiteral("bus1"), QStringLiteral("bus2")},
                       {{QStringLiteral("openResistanceOhm"), 1e6},
                        {QStringLiteral("closedResistanceOhm"), 1e-3},
                        {QStringLiteral("closed"), false}})}}};
    const QVariantMap translated =
        DpsimEmt3CaseGenerator::toNetworkConfiguration(canvas);
    const QStringList errors =
        translated.value(QStringLiteral("errors")).toStringList();
    if (!errors.isEmpty()) {
      std::cerr << "Canvas domain translation failed:\n"
                << errors.join(QLatin1Char('\n')).toStdString() << '\n';
      return EXIT_FAILURE;
    }
    const QVariantList translatedSwitches =
        translated.value(QStringLiteral("configuration"))
            .toMap()
            .value(QStringLiteral("switches"))
            .toList();
    const bool seriesSwitchPreserved =
        std::any_of(translatedSwitches.cbegin(), translatedSwitches.cend(),
                    [](const QVariant &value) {
                      const QVariantMap sw = value.toMap();
                      return sw.value(QStringLiteral("id")).toString() ==
                                 QStringLiteral("series_tie") &&
                             !sw.value(QStringLiteral("closed"), true).toBool();
                    });
    if (!seriesSwitchPreserved) {
      std::cerr << "Canvas domain translation did not preserve the open "
                   "series-switch state.\n";
      return EXIT_FAILURE;
    }
    const QVariantList translatedLines =
        translated.value(QStringLiteral("configuration"))
            .toMap()
            .value(QStringLiteral("lines"))
            .toList();
    if (std::none_of(
            translatedLines.cbegin(), translatedLines.cend(),
            [](const QVariant &value) {
              return value.toMap().value(QStringLiteral("id")).toString() ==
                     QStringLiteral("half_line");
            })) {
      std::cerr << "Canvas domain translation did not include the "
                   "half-decoupling line's PF/DP equivalent.\n";
      return EXIT_FAILURE;
    }
    const QVariantList translatedGenerators =
        translated.value(QStringLiteral("configuration"))
            .toMap()
            .value(QStringLiteral("generators"))
            .toList();
    if (std::none_of(
            translatedGenerators.cbegin(), translatedGenerators.cend(),
            [](const QVariant &value) {
              return value.toMap().value(QStringLiteral("id")).toString() ==
                         QStringLiteral("ideal_generator") &&
                     value.toMap()
                             .value(QStringLiteral("activePowerW"))
                             .toDouble() == 5000.0;
            })) {
      std::cerr << "Canvas domain translation did not preserve the ideal "
                   "generator's PV setpoint.\n";
      return EXIT_FAILURE;
    }
    const QVariantList translatedCurrentSources =
        translated.value(QStringLiteral("configuration"))
            .toMap()
            .value(QStringLiteral("currentSources"))
            .toList();
    const auto hasCurrentSourceType = [&translatedCurrentSources](
                                          const QString &id, bool controlled) {
      return std::any_of(
          translatedCurrentSources.cbegin(), translatedCurrentSources.cend(),
          [&id, controlled](const QVariant &value) {
            const QVariantMap source = value.toMap();
            return source.value(QStringLiteral("id")).toString() == id &&
                   source.value(QStringLiteral("controlled")).toBool() ==
                       controlled;
          });
    };
    if (!hasCurrentSourceType(QStringLiteral("ideal_current_load"), false) ||
        !hasCurrentSourceType(QStringLiteral("controlled_current_load"),
                              true)) {
      std::cerr << "Canvas domain translation did not preserve the two "
                   "current-source model types.\n";
      return EXIT_FAILURE;
    }
    const QVariantList translatedLoads =
        translated.value(QStringLiteral("configuration"))
            .toMap()
            .value(QStringLiteral("loads"))
            .toList();
    const auto hasNegativeInjection = [&translatedLoads](const QString &id) {
      return std::any_of(
          translatedLoads.cbegin(), translatedLoads.cend(),
          [&id](const QVariant &value) {
            const QVariantMap load = value.toMap();
            return load.value(QStringLiteral("id")).toString() == id &&
                   load.value(QStringLiteral("activePowerKw")).toDouble() <
                       0.0 &&
                   load.value(QStringLiteral("reactivePowerKvar")).toDouble() <
                       0.0;
          });
    };
    if (!hasNegativeInjection(QStringLiteral("gfl_injection")) ||
        !hasNegativeInjection(QStringLiteral("state_space_injection"))) {
      std::cerr << "Canvas domain translation did not preserve the converter "
                   "P/Q injection signs.\n";
      return EXIT_FAILURE;
    }
    const QVariantList translatedPassives =
        translated.value(QStringLiteral("configuration"))
            .toMap()
            .value(QStringLiteral("passives"))
            .toList();
    if (std::none_of(
            translatedPassives.cbegin(), translatedPassives.cend(),
            [](const QVariant &value) {
              const QVariantMap passive = value.toMap();
              return passive.value(QStringLiteral("id")).toString() ==
                         QStringLiteral("piecewise_inductor") &&
                     passive.value(QStringLiteral("kind")).toString() ==
                         QStringLiteral("inductor") &&
                     std::abs(
                         passive.value(QStringLiteral("value")).toDouble() -
                         0.01) < 1e-12;
            })) {
      std::cerr << "Canvas domain translation did not preserve the piecewise "
                   "inductor's unsaturated PF/DP value.\n";
      return EXIT_FAILURE;
    }
    try {
      DpsimNetworkRunner runner;
      const QVariantMap pf =
          runner.run(QStringLiteral("PF"),
                     translated.value(QStringLiteral("configuration")).toMap());
      const QVariantList pfVoltages =
          pf.value(QStringLiteral("voltagePu")).toList();
      if (pfVoltages.size() != 3)
        throw std::runtime_error("PF did not return all three bus voltages.");
      if (std::abs(pfVoltages[0].toDouble() - 1.0) > 0.01 ||
          std::abs(pfVoltages[2].toDouble() - 1.0) > 0.05)
        throw std::runtime_error(
            "PF transformer initialization did not preserve the expected "
            "per-unit voltage bases.");
      const QVariantMap dp =
          runner.run(QStringLiteral("DP"),
                     translated.value(QStringLiteral("configuration")).toMap());
      const int samples = dp.value(QStringLiteral("sampleCount")).toInt();
      if (samples < 2)
        throw std::runtime_error(
            "DP did not return the expected time-series samples.");
      if (dp.value(QStringLiteral("initializedCurrentSources")).toInt() != 2)
        throw std::runtime_error(
            ("DP initialized " +
             std::to_string(
                 dp.value(QStringLiteral("initializedCurrentSources"))
                     .toInt()) +
             " of 2 current sources from the PF operating point.")
                .c_str());
      const QVariantMap emt =
          runner.run(QStringLiteral("EMT"),
                     translated.value(QStringLiteral("configuration")).toMap());
      if (emt.value(QStringLiteral("sampleCount")).toInt() < 2)
        throw std::runtime_error(
            "EMT did not return the expected time-series samples.");
      if (emt.value(QStringLiteral("initializedCurrentSources")).toInt() != 2)
        throw std::runtime_error(
            ("EMT initialized " +
             std::to_string(
                 emt.value(QStringLiteral("initializedCurrentSources"))
                     .toInt()) +
             " of 2 current sources from the PF operating point.")
                .c_str());
      std::cout
          << "Canvas transformer, line, resistor, switch, and current-source "
             "PF/DP/EMT smoke passed with correct bus voltage bases and "
          << samples << " DP samples.\n";
      return EXIT_SUCCESS;
    } catch (const std::exception &error) {
      std::cerr << "Canvas PF/DP smoke failed: " << error.what() << '\n';
      return EXIT_FAILURE;
    }
  }
  if (app.arguments().contains(QStringLiteral("--run-emt3-ground-smoke"))) {
    const auto component = [](const QString &id, const QString &kind,
                              const QStringList &connections,
                              const QVariantMap &parameters) {
      return QVariantMap{{QStringLiteral("id"), id},
                         {QStringLiteral("kind"), kind},
                         {QStringLiteral("terminalCount"), connections.size()},
                         {QStringLiteral("connections"), connections},
                         {QStringLiteral("parameters"), parameters}};
    };
    const QVariantList components{
        component(QStringLiteral("source"), QStringLiteral("voltage-source"),
                  {QStringLiteral("bus1")},
                  {{QStringLiteral("voltageV"), 400.0}}),
        component(QStringLiteral("load_resistor"), QStringLiteral("resistor"),
                  {QStringLiteral("bus1"), QString()},
                  {{QStringLiteral("resistanceOhm"), 100.0}}),
        component(QStringLiteral("load_step"), QStringLiteral("pq-load"),
                  {QStringLiteral("bus1")},
                  {{QStringLiteral("activePowerW"), 10000.0},
                   {QStringLiteral("reactivePowerVar"), 1000.0}}),
        component(QStringLiteral("rx_load_step"), QStringLiteral("rx-load"),
                  {QStringLiteral("bus1")},
                  {{QStringLiteral("activePowerW"), 10000.0},
                   {QStringLiteral("reactivePowerVar"), 1000.0}}),
        component(QStringLiteral("ground_switch"), QStringLiteral("switch"),
                  {QStringLiteral("bus1"), QString()},
                  {{QStringLiteral("closed"), true}})};
    const QVariantList events{
        QVariantMap{
            {QStringLiteral("type"), QStringLiteral("load-step")},
            {QStringLiteral("timeSeconds"), 1e-4},
            {QStringLiteral("target"), QStringLiteral("load_step")},
            {QStringLiteral("parameter"), QStringLiteral("activePowerW")},
            {QStringLiteral("value"), 30000.0}},
        QVariantMap{
            {QStringLiteral("type"), QStringLiteral("load-step")},
            {QStringLiteral("timeSeconds"), 1e-4},
            {QStringLiteral("target"), QStringLiteral("rx_load_step")},
            {QStringLiteral("parameter"), QStringLiteral("activePowerW")},
            {QStringLiteral("value"), 30000.0}},
        QVariantMap{{QStringLiteral("type"), QStringLiteral("switch")},
                    {QStringLiteral("timeSeconds"), 1.5e-4},
                    {QStringLiteral("target"), QStringLiteral("ground_switch")},
                    {QStringLiteral("parameter"), QStringLiteral("closed")},
                    {QStringLiteral("value"), false}}};
    QVariantMap configuration{
        {QStringLiteral("frequencyHz"), 50.0},
        {QStringLiteral("timeStepSeconds"), 50e-6},
        {QStringLiteral("simulationTimeSeconds"), 2e-4},
        {QStringLiteral("nominalVoltageV"), 400.0},
        {QStringLiteral("buses"),
         QVariantList{
             QVariantMap{{QStringLiteral("id"), QStringLiteral("bus1")}}}},
        {QStringLiteral("emt3Components"), components},
        {QStringLiteral("events"), events}};
    QVariantMap generated = DpsimEmt3CaseGenerator::generate(configuration);
    const QStringList errors =
        generated.value(QStringLiteral("errors")).toStringList();
    if (!errors.isEmpty()) {
      qCritical().noquote() << "Grounded-branch model validation failed:"
                            << errors.join(QLatin1Char('\n'));
      return EXIT_FAILURE;
    }
    configuration.insert(QStringLiteral("_generatedCppSource"),
                         generated.value(QStringLiteral("source")));
    try {
      DpsimSimulationAdapter adapter;
      auto stop = std::make_shared<std::atomic_bool>(false);
      const QVariantMap result =
          adapter.run(QStringLiteral("EMT"), QStringLiteral("emt3-canvas"),
                      configuration, stop);
      const int samples = result.value(QStringLiteral("sampleCount")).toInt();
      const QVariantList series =
          result.value(QStringLiteral("plotSeries")).toList();
      const auto signalByName = [&](const QString &name) -> QVariantMap {
        for (const QVariant &value : series) {
          const QVariantMap signal = value.toMap();
          if (signal.value(QStringLiteral("name")).toString() == name)
            return signal;
        }
        return {};
      };
      const QVariantMap activePower =
          signalByName(QStringLiteral("p_load_step"));
      const QVariantMap switchState =
          signalByName(QStringLiteral("state_ground_switch"));
      const QVariantList powerValues =
          activePower.value(QStringLiteral("values")).toList();
      const QVariantList powerTimes =
          activePower.value(QStringLiteral("times")).toList();
      const QVariantList switchValues =
          switchState.value(QStringLiteral("values")).toList();
      const QVariantList switchTimes =
          switchState.value(QStringLiteral("times")).toList();
      bool sawOldPower = false, sawNewPower = false, sawClosed = false,
           sawOpen = false;
      for (qsizetype i = 0; i < qMin(powerValues.size(), powerTimes.size());
           ++i) {
        const double time = powerTimes[i].toDouble();
        const double value = powerValues[i].toDouble();
        if (time < 1e-4 && qAbs(value - 10000.0) < 1.0)
          sawOldPower = true;
        if (time >= 1e-4 && qAbs(value - 30000.0) < 1.0)
          sawNewPower = true;
      }
      for (qsizetype i = 0; i < qMin(switchValues.size(), switchTimes.size());
           ++i) {
        const double time = switchTimes[i].toDouble();
        const double value = switchValues[i].toDouble();
        if (time < 1.5e-4 && value > 0.5)
          sawClosed = true;
        if (time >= 1.5e-4 && value < 0.5)
          sawOpen = true;
      }
      bool sawRxOldPower = false, sawRxNewPower = false;
      for (const QVariant &value : series) {
        const QVariantMap signal = value.toMap();
        if (!signal.value(QStringLiteral("name"))
                 .toString()
                 .startsWith(QStringLiteral("p_rx_load_step")))
          continue;
        const QVariantList values =
            signal.value(QStringLiteral("values")).toList();
        const QVariantList times =
            signal.value(QStringLiteral("times")).toList();
        for (qsizetype i = 0; i < qMin(values.size(), times.size()); ++i) {
          const double time = times[i].toDouble();
          const double power = values[i].toDouble();
          if (time < 1e-4 && qAbs(power - 10000.0 / 3.0) < 1.0)
            sawRxOldPower = true;
          if (time >= 1e-4 && qAbs(power - 30000.0 / 3.0) < 1.0)
            sawRxNewPower = true;
        }
      }
      if (samples < 2 || !sawOldPower || !sawNewPower || !sawRxOldPower ||
          !sawRxNewPower || !sawClosed || !sawOpen) {
        qCritical() << "Grounded-branch event smoke did not observe the "
                       "scheduled power and switch changes."
                    << "samples:" << samples
                    << "P samples:" << powerValues.size()
                    << "switch samples:" << switchValues.size()
                    << "RX power events:" << sawRxOldPower << sawRxNewPower;
        return EXIT_FAILURE;
      }
      QVariantMap singleBusConfiguration;
      singleBusConfiguration.insert(QStringLiteral("frequencyHz"), 50.0);
      singleBusConfiguration.insert(QStringLiteral("timeStepSeconds"), 50e-6);
      singleBusConfiguration.insert(QStringLiteral("simulationTimeSeconds"),
                                    2e-4);
      singleBusConfiguration.insert(QStringLiteral("nominalVoltageV"), 400.0);
      singleBusConfiguration.insert(
          QStringLiteral("buses"),
          QVariantList{
              QVariantMap{{QStringLiteral("id"), QStringLiteral("bus1")}}});
      singleBusConfiguration.insert(
          QStringLiteral("emt3Components"),
          QVariantList{
              component(QStringLiteral("source"),
                        QStringLiteral("voltage-source"),
                        {QStringLiteral("bus1")},
                        {{QStringLiteral("voltageV"), 400.0}}),
              component(QStringLiteral("load"), QStringLiteral("pq-load"),
                        {QStringLiteral("bus1")},
                        {{QStringLiteral("activePowerW"), 30000.0},
                         {QStringLiteral("reactivePowerVar"), 15000.0}})});
      const QVariantMap singleBusGenerated =
          DpsimEmt3CaseGenerator::generate(singleBusConfiguration);
      const QStringList singleBusErrors =
          singleBusGenerated.value(QStringLiteral("errors")).toStringList();
      if (!singleBusErrors.isEmpty()) {
        qCritical().noquote() << "Single-bus EMT validation failed:"
                              << singleBusErrors.join(QLatin1Char('\n'));
        return EXIT_FAILURE;
      }
      singleBusConfiguration.insert(
          QStringLiteral("_generatedCppSource"),
          singleBusGenerated.value(QStringLiteral("source")));
      const QVariantMap singleBusResult =
          adapter.run(QStringLiteral("EMT"), QStringLiteral("emt3-canvas"),
                      singleBusConfiguration, stop);
      if (singleBusResult.value(QStringLiteral("sampleCount")).toInt() < 2) {
        qCritical() << "Single-bus source/load EMT smoke returned no samples.";
        return EXIT_FAILURE;
      }
      QVariantMap gfmConfiguration = singleBusConfiguration;
      gfmConfiguration.insert(
          QStringLiteral("emt3Components"),
          QVariantList{
              component(QStringLiteral("gfm"), QStringLiteral("ssn-gfm"),
                        {QStringLiteral("bus1")},
                        {{QStringLiteral("ratedApparentPowerVA"), 100000.0},
                         {QStringLiteral("activePowerW"), 30000.0},
                         {QStringLiteral("reactivePowerVar"), 15000.0},
                         {QStringLiteral("voltageV"), 400.0}}),
              component(QStringLiteral("load"), QStringLiteral("pq-load"),
                        {QStringLiteral("bus1")},
                        {{QStringLiteral("activePowerW"), 10000.0},
                         {QStringLiteral("reactivePowerVar"), 3000.0}})});
      const QVariantMap gfmGenerated =
          DpsimEmt3CaseGenerator::generate(gfmConfiguration);
      const QStringList gfmErrors =
          gfmGenerated.value(QStringLiteral("errors")).toStringList();
      if (!gfmErrors.isEmpty()) {
        qCritical().noquote() << "GFM-slack EMT validation failed:"
                              << gfmErrors.join(QLatin1Char('\n'));
        return EXIT_FAILURE;
      }
      const QString gfmSource =
          gfmGenerated.value(QStringLiteral("source")).toString();
      if (!gfmSource.contains(QStringLiteral(
              "gfmPF->modifyPowerFlowBusType(PowerflowBusType::VD)"))) {
        qCritical() << "GFM was not selected as the PF initialization slack.";
        return EXIT_FAILURE;
      }
      gfmConfiguration.insert(QStringLiteral("_generatedCppSource"), gfmSource);
      const QVariantMap gfmResult =
          adapter.run(QStringLiteral("EMT"), QStringLiteral("emt3-canvas"),
                      gfmConfiguration, stop);
      if (gfmResult.value(QStringLiteral("sampleCount")).toInt() < 2) {
        qCritical() << "GFM-slack EMT smoke returned no samples.";
        return EXIT_FAILURE;
      }
      QVariantMap generatorEventConfiguration = singleBusConfiguration;
      generatorEventConfiguration.insert(
          QStringLiteral("simulationTimeSeconds"), 0.01);
      generatorEventConfiguration.insert(
          QStringLiteral("emt3Components"),
          QVariantList{
              component(
                  QStringLiteral("machine"),
                  QStringLiteral("synchronous-generator-transient-stability"),
                  {QStringLiteral("bus1")},
                  {{QStringLiteral("ratedApparentPowerVA"), 100000.0},
                   {QStringLiteral("activePowerW"), 30000.0},
                   {QStringLiteral("voltageV"), 400.0},
                   {QStringLiteral("inertiaSeconds"), 3.5},
                   {QStringLiteral("resistancePu"), 0.003},
                   {QStringLiteral("transientReactancePu"), 0.3},
                   {QStringLiteral("dampingPu"), 1.0}}),
              component(QStringLiteral("machine_load"),
                        QStringLiteral("pq-load"), {QStringLiteral("bus1")},
                        {{QStringLiteral("activePowerW"), 30000.0},
                         {QStringLiteral("reactivePowerVar"), 5000.0}})});
      generatorEventConfiguration.insert(
          QStringLiteral("events"),
          QVariantList{QVariantMap{
              {QStringLiteral("type"), QStringLiteral("setpoint")},
              {QStringLiteral("timeSeconds"), 0.005},
              {QStringLiteral("target"), QStringLiteral("machine")},
              {QStringLiteral("parameter"), QStringLiteral("activePowerW")},
              {QStringLiteral("value"), 40000.0}}});
      const QVariantMap generatorEventGenerated =
          DpsimEmt3CaseGenerator::generate(generatorEventConfiguration);
      const QStringList generatorEventErrors =
          generatorEventGenerated.value(QStringLiteral("errors"))
              .toStringList();
      if (!generatorEventErrors.isEmpty()) {
        qCritical().noquote() << "Generator-setpoint EMT validation failed:"
                              << generatorEventErrors.join(QLatin1Char('\n'));
        return EXIT_FAILURE;
      }
      generatorEventConfiguration.insert(
          QStringLiteral("_generatedCppSource"),
          generatorEventGenerated.value(QStringLiteral("source")));
      const QVariantMap generatorEventResult =
          adapter.run(QStringLiteral("EMT"), QStringLiteral("emt3-canvas"),
                      generatorEventConfiguration, stop);
      bool sawOldMechanicalPower = false;
      bool sawNewMechanicalPower = false;
      for (const QVariant &signalValue :
           generatorEventResult.value(QStringLiteral("plotSeries")).toList()) {
        const QVariantMap signal = signalValue.toMap();
        if (signal.value(QStringLiteral("name")).toString() !=
            QStringLiteral("p_mech_machine"))
          continue;
        const QVariantList times =
            signal.value(QStringLiteral("times")).toList();
        const QVariantList values =
            signal.value(QStringLiteral("values")).toList();
        for (qsizetype i = 0; i < qMin(times.size(), values.size()); ++i) {
          const double time = times[i].toDouble();
          const double value = values[i].toDouble();
          if (time < 0.005 && qAbs(value - 30000.0) < 1.0)
            sawOldMechanicalPower = true;
          if (time >= 0.005 && qAbs(value - 40000.0) < 1.0)
            sawNewMechanicalPower = true;
        }
      }
      if (generatorEventResult.value(QStringLiteral("sampleCount")).toInt() <
              2 ||
          !sawOldMechanicalPower || !sawNewMechanicalPower) {
        qCritical() << "Generator active-power event did not change the logged "
                       "mechanical-power setpoint."
                    << "samples:"
                    << generatorEventResult.value(QStringLiteral("sampleCount"))
                    << "old/new observed:" << sawOldMechanicalPower
                    << sawNewMechanicalPower;
        return EXIT_FAILURE;
      }
      QVariantMap ratingConfiguration = gfmConfiguration;
      ratingConfiguration.insert(
          QStringLiteral("buses"),
          QVariantList{
              QVariantMap{{QStringLiteral("id"), QStringLiteral("bus1")}},
              QVariantMap{{QStringLiteral("id"), QStringLiteral("bus2")}}});
      ratingConfiguration.insert(
          QStringLiteral("emt3Components"),
          QVariantList{
              component(QStringLiteral("gfm"), QStringLiteral("ssn-gfm"),
                        {QStringLiteral("bus1")},
                        {{QStringLiteral("ratedApparentPowerVA"), 100000.0},
                         {QStringLiteral("activePowerW"), 10000.0},
                         {QStringLiteral("reactivePowerVar"), 3000.0},
                         {QStringLiteral("voltageV"), 400.0}}),
              component(QStringLiteral("feeder"), QStringLiteral("pi-line"),
                        {QStringLiteral("bus1"), QStringLiteral("bus2")},
                        {{QStringLiteral("resistanceOhm"), 0.01},
                         {QStringLiteral("inductanceH"), 1e-4},
                         {QStringLiteral("capacitanceF"), 1e-6}}),
              component(QStringLiteral("large_generator"),
                        QStringLiteral("synchronous-generator-ideal"),
                        {QStringLiteral("bus2")},
                        {{QStringLiteral("ratedApparentPowerVA"), 500000.0},
                         {QStringLiteral("activePowerW"), 20000.0},
                         {QStringLiteral("voltageV"), 400.0}}),
              component(QStringLiteral("load"), QStringLiteral("pq-load"),
                        {QStringLiteral("bus2")},
                        {{QStringLiteral("activePowerW"), 10000.0},
                         {QStringLiteral("reactivePowerVar"), 3000.0}})});
      const QVariantMap ratingGenerated =
          DpsimEmt3CaseGenerator::generate(ratingConfiguration);
      const QStringList ratingErrors =
          ratingGenerated.value(QStringLiteral("errors")).toStringList();
      const QString ratingSource =
          ratingGenerated.value(QStringLiteral("source")).toString();
      if (!ratingErrors.isEmpty() ||
          !ratingSource.contains(
              QStringLiteral("large_generatorPF->modifyPowerFlowBusType("
                             "PowerflowBusType::VD)")) ||
          !ratingSource.contains(QStringLiteral(
              "gfmPF->modifyPowerFlowBusType(PowerflowBusType::PV)"))) {
        qCritical().noquote() << "The highest-rated voltage-forming component "
                                 "was not selected as the PF slack."
                              << ratingErrors.join(QLatin1Char('\n'));
        return EXIT_FAILURE;
      }
      qInfo().noquote()
          << "Grounded resistor PF-init/EMT smoke passed with" << samples
          << "samples and verified load-step and switch events; "
             "single-bus source/load, source-free GFM, and generator "
             "setpoint-event PF-init/EMT passed; "
             "the strongest generator was selected as VD slack.";
      return EXIT_SUCCESS;
    } catch (const std::exception &error) {
      qCritical().noquote()
          << "Grounded resistor PF-init/EMT smoke failed:" << error.what();
      return EXIT_FAILURE;
    }
  }
  if (app.arguments().contains(
          QStringLiteral("--run-blank-emt3-transformer-smoke"))) {
    QVariantMap configuration{
        {QStringLiteral("frequencyHz"), 50.0},
        {QStringLiteral("timeStepSeconds"), 50e-6},
        {QStringLiteral("simulationTimeSeconds"), 2e-4},
        {QStringLiteral("nominalVoltageV"), 400.0},
        {QStringLiteral("buses"),
         QVariantList{
             QVariantMap{{QStringLiteral("id"), QStringLiteral("high_bus")}},
             QVariantMap{{QStringLiteral("id"), QStringLiteral("low_bus")}}}},
        {QStringLiteral("emt3Components"),
         QVariantList{
             QVariantMap{{QStringLiteral("id"), QStringLiteral("source")},
                         {QStringLiteral("kind"),
                          QStringLiteral("voltage-source-norton")},
                         {QStringLiteral("terminalCount"), 1},
                         {QStringLiteral("connections"),
                          QStringList{QStringLiteral("high_bus")}},
                         {QStringLiteral("parameters"),
                          QVariantMap{{QStringLiteral("voltageV"), 400.0},
                                      {QStringLiteral("resistanceOhm"), 0.1}}}},
             QVariantMap{
                 {QStringLiteral("id"), QStringLiteral("step_down")},
                 {QStringLiteral("kind"), QStringLiteral("transformer")},
                 {QStringLiteral("terminalCount"), 2},
                 {QStringLiteral("connections"),
                  QStringList{QStringLiteral("high_bus"),
                              QStringLiteral("low_bus")}},
                 {QStringLiteral("parameters"),
                  QVariantMap{
                      {QStringLiteral("nominalVoltagePrimaryV"), 400.0},
                      {QStringLiteral("nominalVoltageSecondaryV"), 230.0},
                      {QStringLiteral("ratedPowerVA"), 100000.0},
                      {QStringLiteral("ratioAbs"), 400.0 / 230.0},
                      {QStringLiteral("phaseShiftRad"), 0.0},
                      {QStringLiteral("resistanceOhm"), 0.05},
                      {QStringLiteral("inductanceH"), 1e-3}}}},
             QVariantMap{
                 {QStringLiteral("id"), QStringLiteral("ssn_step_down")},
                 {QStringLiteral("kind"), QStringLiteral("ssn-transformer")},
                 {QStringLiteral("terminalCount"), 2},
                 {QStringLiteral("connections"),
                  QStringList{QStringLiteral("high_bus"),
                              QStringLiteral("low_bus")}},
                 {QStringLiteral("parameters"),
                  QVariantMap{
                      {QStringLiteral("nominalVoltagePrimaryV"), 400.0},
                      {QStringLiteral("nominalVoltageSecondaryV"), 230.0},
                      {QStringLiteral("ratedPowerVA"), 100000.0},
                      {QStringLiteral("ratioAbs"), 400.0 / 230.0},
                      {QStringLiteral("phaseShiftRad"), 0.0},
                      {QStringLiteral("resistanceOhm"), 0.05},
                      {QStringLiteral("inductanceH"), 1e-3},
                      {QStringLiteral("noLoadCurrentPu"), 0.01},
                      {QStringLiteral("noLoadLossPu"), 0.001}}}},
             QVariantMap{
                 {QStringLiteral("id"), QStringLiteral("load")},
                 {QStringLiteral("kind"), QStringLiteral("pq-load")},
                 {QStringLiteral("terminalCount"), 1},
                 {QStringLiteral("connections"),
                  QStringList{QStringLiteral("low_bus")}},
                 {QStringLiteral("parameters"),
                  QVariantMap{{QStringLiteral("activePowerW"), 5000.0},
                              {QStringLiteral("reactivePowerVar"), 1000.0}}}},
             QVariantMap{
                 {QStringLiteral("id"), QStringLiteral("flux_reactor")},
                 {QStringLiteral("kind"),
                  QStringLiteral("piecewise-linear-inductor")},
                 {QStringLiteral("terminalCount"), 1},
                 {QStringLiteral("connections"),
                  QStringList{QStringLiteral("low_bus")}},
                 {QStringLiteral("parameters"),
                  QVariantMap{
                      {QStringLiteral("inductanceH"), 0.01},
                      {QStringLiteral("kneeCurrentA"), 100.0},
                      {QStringLiteral("saturationCurrentA"), 200.0},
                      {QStringLiteral("saturationInductanceH"), 0.001}}}},
             QVariantMap{
                 {QStringLiteral("id"), QStringLiteral("ssn_coil")},
                 {QStringLiteral("kind"), QStringLiteral("ssn-inductor")},
                 {QStringLiteral("terminalCount"), 1},
                 {QStringLiteral("connections"),
                  QStringList{QStringLiteral("low_bus")}},
                 {QStringLiteral("parameters"),
                  QVariantMap{{QStringLiteral("inductanceH"), 0.5}}}},
             QVariantMap{
                 {QStringLiteral("id"), QStringLiteral("ssn_cap")},
                 {QStringLiteral("kind"), QStringLiteral("ssn-capacitor")},
                 {QStringLiteral("terminalCount"), 1},
                 {QStringLiteral("connections"),
                  QStringList{QStringLiteral("low_bus")}},
                 {QStringLiteral("parameters"),
                  QVariantMap{{QStringLiteral("capacitanceF"), 10e-6}}}},
             QVariantMap{
                 {QStringLiteral("id"), QStringLiteral("impedance_busload")},
                 {QStringLiteral("kind"), QStringLiteral("ssn-impedance-load")},
                 {QStringLiteral("terminalCount"), 1},
                 {QStringLiteral("connections"),
                  QStringList{QStringLiteral("low_bus")}},
                 {QStringLiteral("parameters"),
                  QVariantMap{{QStringLiteral("activePowerW"), 1000.0},
                              {QStringLiteral("reactivePowerVar"), 100.0}}}}}}};
    try {
      const QVariantMap results = DpsimSimulationAdapter{}.run(
          QStringLiteral("EMT"), QStringLiteral("emt3-canvas"), configuration,
          std::make_shared<std::atomic_bool>(false));
      const QVariantList series =
          results.value(QStringLiteral("plotSeries")).toList();
      const int samples = results.value(QStringLiteral("sampleCount")).toInt();
      bool secondaryVoltageReady = false;
      bool inductorCurrentReady = false;
      bool ssnInductorCurrentReady = false;
      bool ssnCapacitorCurrentReady = false;
      bool ssnImpedanceLoadCurrentReady = false;
      bool ssnTransformerCurrentReady = false;
      double measuredSecondaryVoltage = 0.0;
      for (const QVariant &entry : series) {
        const QVariantMap plot = entry.toMap();
        const QString plotName = plot.value(QStringLiteral("name")).toString();
        if (plotName.contains(QStringLiteral("i_flux_reactor_0"))) {
          const QVariantList values =
              plot.value(QStringLiteral("values")).toList();
          bool finite = !values.isEmpty();
          bool nonzero = false;
          for (const QVariant &value : values) {
            bool ok = false;
            const double sample = value.toDouble(&ok);
            finite = finite && ok && std::isfinite(sample);
            nonzero = nonzero || (ok && std::abs(sample) > 1e-6);
          }
          inductorCurrentReady = finite && nonzero;
        }
        auto hasFiniteNonzeroSeries = [&plot](const QString &needle) {
          if (!plot.value(QStringLiteral("name")).toString().contains(needle))
            return false;
          const QVariantList values =
              plot.value(QStringLiteral("values")).toList();
          bool finite = !values.isEmpty();
          bool nonzero = false;
          for (const QVariant &value : values) {
            bool ok = false;
            const double sample = value.toDouble(&ok);
            finite = finite && ok && std::isfinite(sample);
            nonzero = nonzero || (ok && std::abs(sample) > 1e-6);
          }
          return finite && nonzero;
        };
        ssnInductorCurrentReady =
            ssnInductorCurrentReady ||
            hasFiniteNonzeroSeries(QStringLiteral("i_ssn_coil_0"));
        ssnCapacitorCurrentReady =
            ssnCapacitorCurrentReady ||
            hasFiniteNonzeroSeries(QStringLiteral("i_ssn_cap_0"));
        ssnImpedanceLoadCurrentReady =
            ssnImpedanceLoadCurrentReady ||
            hasFiniteNonzeroSeries(QStringLiteral("i_impedance_busload"));
        ssnTransformerCurrentReady =
            ssnTransformerCurrentReady ||
            hasFiniteNonzeroSeries(QStringLiteral("i_ssn_step_down"));
        if (!plot.value(QStringLiteral("name"))
                 .toString()
                 .endsWith(QStringLiteral("v_low_bus_0")))
          continue;
        const QVariantList values =
            plot.value(QStringLiteral("values")).toList();
        if (!values.isEmpty()) {
          const double phaseVoltage = std::abs(values.front().toDouble());
          measuredSecondaryVoltage = phaseVoltage;
          secondaryVoltageReady =
              secondaryVoltageReady ||
              (phaseVoltage > 150.0 && phaseVoltage < 220.0);
        }
      }
      QTextStream(stdout)
          << "Norton source and transformer canvas case completed with "
          << samples << " samples; 230 V-level PF/EMT transfer "
          << (secondaryVoltageReady ? "passed" : "failed")
          << " (first low-side phase sample: " << measuredSecondaryVoltage
          << " V); piecewise inductor waveform "
          << (inductorCurrentReady ? "passed" : "failed") << "; SSN inductor "
          << (ssnInductorCurrentReady ? "passed" : "failed")
          << "; SSN capacitor "
          << (ssnCapacitorCurrentReady ? "passed" : "failed")
          << "; SSN impedance load "
          << (ssnImpedanceLoadCurrentReady ? "passed" : "failed")
          << "; SSN transformer voltage-level mapping and current "
          << (ssnTransformerCurrentReady ? "passed" : "failed") << ".\n";
      return samples > 0 && secondaryVoltageReady && inductorCurrentReady &&
                     ssnInductorCurrentReady && ssnCapacitorCurrentReady &&
                     ssnImpedanceLoadCurrentReady && ssnTransformerCurrentReady
                 ? EXIT_SUCCESS
                 : EXIT_FAILURE;
    } catch (const std::exception &error) {
      qCritical().noquote()
          << "Generated EMT transformer smoke run failed:" << error.what();
      return EXIT_FAILURE;
    }
  }
  if (app.arguments().contains(QStringLiteral("--run-blank-emt3-smoke"))) {
    QVariantMap configuration{
        {QStringLiteral("frequencyHz"), 50.0},
        {QStringLiteral("timeStepSeconds"), 50e-6},
        {QStringLiteral("simulationTimeSeconds"), 2e-4},
        {QStringLiteral("nominalVoltageV"), 400.0},
        {QStringLiteral("buses"),
         QVariantList{
             QVariantMap{{QStringLiteral("id"), QStringLiteral("bus1")}},
             QVariantMap{{QStringLiteral("id"), QStringLiteral("bus2")}},
             QVariantMap{{QStringLiteral("id"), QStringLiteral("bus3")}},
             QVariantMap{{QStringLiteral("id"), QStringLiteral("bus4")}},
             QVariantMap{{QStringLiteral("id"), QStringLiteral("bus5")}},
             QVariantMap{{QStringLiteral("id"), QStringLiteral("bus6")}},
             QVariantMap{{QStringLiteral("id"), QStringLiteral("bus7")}},
             QVariantMap{{QStringLiteral("id"), QStringLiteral("bus8")}},
             QVariantMap{{QStringLiteral("id"), QStringLiteral("bus9")}},
             QVariantMap{{QStringLiteral("id"), QStringLiteral("bus10")}},
             QVariantMap{{QStringLiteral("id"), QStringLiteral("bus11")}},
             QVariantMap{{QStringLiteral("id"), QStringLiteral("bus12")}},
             QVariantMap{{QStringLiteral("id"), QStringLiteral("bus13")}}}},
        {QStringLiteral("emt3Components"),
         QVariantList{
             QVariantMap{{QStringLiteral("id"),
                          QStringLiteral("controlled-voltage-source_1")},
                         {QStringLiteral("kind"),
                          QStringLiteral("controlled-voltage-source")},
                         {QStringLiteral("terminalCount"), 1},
                         {QStringLiteral("connections"),
                          QStringList{QStringLiteral("bus1")}},
                         {QStringLiteral("parameters"),
                          QVariantMap{{QStringLiteral("voltageV"), 400.0}}}},
             QVariantMap{
                 {QStringLiteral("id"), QStringLiteral("pi-line_1")},
                 {QStringLiteral("kind"), QStringLiteral("pi-line")},
                 {QStringLiteral("terminalCount"), 2},
                 {QStringLiteral("connections"),
                  QStringList{QStringLiteral("bus1"), QStringLiteral("bus2")}},
                 {QStringLiteral("parameters"),
                  QVariantMap{{QStringLiteral("resistanceOhm"), 0.05},
                              {QStringLiteral("inductanceH"), 0.1e-3},
                              {QStringLiteral("capacitanceF"), 1e-6}}}},
             QVariantMap{
                 {QStringLiteral("id"), QStringLiteral("rx-line_1")},
                 {QStringLiteral("kind"), QStringLiteral("rx-line")},
                 {QStringLiteral("terminalCount"), 2},
                 {QStringLiteral("connections"),
                  QStringList{QStringLiteral("bus1"), QStringLiteral("bus2")}},
                 {QStringLiteral("parameters"),
                  QVariantMap{{QStringLiteral("resistanceOhm"), 0.02},
                              {QStringLiteral("inductanceH"), 0.2e-3}}}},
             QVariantMap{
                 {QStringLiteral("id"), QStringLiteral("resistor_1")},
                 {QStringLiteral("kind"), QStringLiteral("resistor")},
                 {QStringLiteral("terminalCount"), 2},
                 {QStringLiteral("connections"),
                  QStringList{QStringLiteral("bus1"), QStringLiteral("bus2")}},
                 {QStringLiteral("parameters"),
                  QVariantMap{{QStringLiteral("resistanceOhm"), 100.0}}}},
             QVariantMap{
                 {QStringLiteral("id"), QStringLiteral("inductor_1")},
                 {QStringLiteral("kind"), QStringLiteral("inductor")},
                 {QStringLiteral("terminalCount"), 2},
                 {QStringLiteral("connections"),
                  QStringList{QStringLiteral("bus1"), QStringLiteral("bus2")}},
                 {QStringLiteral("parameters"),
                  QVariantMap{{QStringLiteral("inductanceH"), 0.5e-3}}}},
             QVariantMap{
                 {QStringLiteral("id"), QStringLiteral("capacitor_1")},
                 {QStringLiteral("kind"), QStringLiteral("capacitor")},
                 {QStringLiteral("terminalCount"), 2},
                 {QStringLiteral("connections"),
                  QStringList{QStringLiteral("bus1"), QStringLiteral("bus2")}},
                 {QStringLiteral("parameters"),
                  QVariantMap{{QStringLiteral("capacitanceF"), 1e-6}}}},
             QVariantMap{{QStringLiteral("id"), QStringLiteral("rx-load_1")},
                         {QStringLiteral("kind"), QStringLiteral("rx-load")},
                         {QStringLiteral("terminalCount"), 1},
                         {QStringLiteral("connections"),
                          QStringList{QStringLiteral("bus2")}},
                         {QStringLiteral("parameters"),
                          QVariantMap{{QStringLiteral("activePowerW"), 30000.0},
                                      {QStringLiteral("reactivePowerVar"),
                                       15000.0}}}}}}};
    QVariantList smokeComponents =
        configuration.value(QStringLiteral("emt3Components")).toList();
#ifdef WITH_SUNDIALS
    QVariantList smokeBuses =
        configuration.value(QStringLiteral("buses")).toList();
    smokeBuses.push_back(
        QVariantMap{{QStringLiteral("id"), QStringLiteral("bus14")}});
    configuration.insert(QStringLiteral("buses"), smokeBuses);
#endif
    smokeComponents.push_back(QVariantMap{
        {QStringLiteral("id"), QStringLiteral("shunt_1")},
        {QStringLiteral("kind"), QStringLiteral("shunt")},
        {QStringLiteral("terminalCount"), 1},
        {QStringLiteral("connections"), QStringList{QStringLiteral("bus2")}},
        {QStringLiteral("parameters"),
         QVariantMap{{QStringLiteral("conductanceS"), 1e-6},
                     {QStringLiteral("susceptanceS"), 1e-6}}}});
    smokeComponents.push_back(QVariantMap{
        {QStringLiteral("id"), QStringLiteral("series-switch_1")},
        {QStringLiteral("kind"), QStringLiteral("series-switch")},
        {QStringLiteral("terminalCount"), 2},
        {QStringLiteral("connections"),
         QStringList{QStringLiteral("bus1"), QStringLiteral("bus2")}},
        {QStringLiteral("parameters"),
         QVariantMap{{QStringLiteral("openResistanceOhm"), 1e6},
                     {QStringLiteral("closedResistanceOhm"), 1e-3},
                     {QStringLiteral("closed"), true}}}});
    smokeComponents.push_back(QVariantMap{
        {QStringLiteral("id"), QStringLiteral("ssn-gfm_1")},
        {QStringLiteral("kind"), QStringLiteral("ssn-gfm")},
        {QStringLiteral("terminalCount"), 1},
        {QStringLiteral("connections"), QStringList{QStringLiteral("bus2")}},
        {QStringLiteral("parameters"),
         QVariantMap{{QStringLiteral("ratedApparentPowerVA"), 100000.0},
                     {QStringLiteral("activePowerW"), 10000.0},
                     {QStringLiteral("voltageV"), 400.0}}}});
    smokeComponents.push_back(QVariantMap{
        {QStringLiteral("id"), QStringLiteral("pi-line_2")},
        {QStringLiteral("kind"), QStringLiteral("pi-line")},
        {QStringLiteral("terminalCount"), 2},
        {QStringLiteral("connections"),
         QStringList{QStringLiteral("bus2"), QStringLiteral("bus3")}},
        {QStringLiteral("parameters"),
         QVariantMap{{QStringLiteral("resistanceOhm"), 0.05},
                     {QStringLiteral("inductanceH"), 0.1e-3},
                     {QStringLiteral("capacitanceF"), 1e-6}}}});
    smokeComponents.push_back(QVariantMap{
        {QStringLiteral("id"), QStringLiteral("ssn-synchronous-generator_1")},
        {QStringLiteral("kind"), QStringLiteral("ssn-synchronous-generator")},
        {QStringLiteral("terminalCount"), 1},
        {QStringLiteral("connections"), QStringList{QStringLiteral("bus3")}},
        {QStringLiteral("parameters"),
         QVariantMap{{QStringLiteral("ratedApparentPowerVA"), 100000.0},
                     {QStringLiteral("activePowerW"), 20000.0},
                     {QStringLiteral("voltageV"), 400.0}}}});
    smokeComponents.push_back(QVariantMap{
        {QStringLiteral("id"), QStringLiteral("vsi-average-dq_1")},
        {QStringLiteral("kind"), QStringLiteral("vsi-average-dq")},
        {QStringLiteral("terminalCount"), 1},
        {QStringLiteral("connections"), QStringList{QStringLiteral("bus2")}},
        {QStringLiteral("parameters"),
         QVariantMap{{QStringLiteral("activePowerW"), 1000.0},
                     {QStringLiteral("reactivePowerVar"), 200.0}}}});
    smokeComponents.push_back(QVariantMap{
        {QStringLiteral("id"), QStringLiteral("vsi-state-space_1")},
        {QStringLiteral("kind"), QStringLiteral("vsi-state-space")},
        {QStringLiteral("terminalCount"), 1},
        {QStringLiteral("connections"), QStringList{QStringLiteral("bus2")}},
        {QStringLiteral("parameters"),
         QVariantMap{{QStringLiteral("activePowerW"), 1000.0},
                     {QStringLiteral("reactivePowerVar"), 200.0},
                     {QStringLiteral("filterInductanceH"), 2e-3},
                     {QStringLiteral("filterCapacitanceF"), 10e-6},
                     {QStringLiteral("filterResistanceOhm"), 0.2},
                     {QStringLiteral("couplingResistanceOhm"), 0.2}}}});
    smokeComponents.push_back(QVariantMap{
        {QStringLiteral("id"), QStringLiteral("pi-line_3")},
        {QStringLiteral("kind"), QStringLiteral("pi-line")},
        {QStringLiteral("terminalCount"), 2},
        {QStringLiteral("connections"),
         QStringList{QStringLiteral("bus2"), QStringLiteral("bus4")}},
        {QStringLiteral("parameters"),
         QVariantMap{{QStringLiteral("resistanceOhm"), 0.05},
                     {QStringLiteral("inductanceH"), 0.1e-3},
                     {QStringLiteral("capacitanceF"), 1e-6}}}});
    smokeComponents.push_back(QVariantMap{
        {QStringLiteral("id"),
         QStringLiteral("synchronous-generator-transient-stability_1")},
        {QStringLiteral("kind"),
         QStringLiteral("synchronous-generator-transient-stability")},
        {QStringLiteral("terminalCount"), 1},
        {QStringLiteral("connections"), QStringList{QStringLiteral("bus4")}},
        {QStringLiteral("parameters"),
         QVariantMap{{QStringLiteral("ratedApparentPowerVA"), 100000.0},
                     {QStringLiteral("activePowerW"), 10000.0},
                     {QStringLiteral("voltageV"), 400.0},
                     {QStringLiteral("inertiaSeconds"), 3.5},
                     {QStringLiteral("resistancePu"), 0.003},
                     {QStringLiteral("transientReactancePu"), 0.3},
                     {QStringLiteral("dampingPu"), 1.0}}}});
    smokeComponents.push_back(QVariantMap{
        {QStringLiteral("id"), QStringLiteral("pi-line_4")},
        {QStringLiteral("kind"), QStringLiteral("pi-line")},
        {QStringLiteral("terminalCount"), 2},
        {QStringLiteral("connections"),
         QStringList{QStringLiteral("bus2"), QStringLiteral("bus5")}},
        {QStringLiteral("parameters"),
         QVariantMap{{QStringLiteral("resistanceOhm"), 0.05},
                     {QStringLiteral("inductanceH"), 0.1e-3},
                     {QStringLiteral("capacitanceF"), 1e-6}}}});
    smokeComponents.push_back(QVariantMap{
        {QStringLiteral("id"), QStringLiteral("vsi-voltage-control-vco_1")},
        {QStringLiteral("kind"), QStringLiteral("vsi-voltage-control-vco")},
        {QStringLiteral("terminalCount"), 1},
        {QStringLiteral("connections"), QStringList{QStringLiteral("bus5")}},
        {QStringLiteral("parameters"),
         QVariantMap{{QStringLiteral("ratedApparentPowerVA"), 100000.0},
                     {QStringLiteral("activePowerW"), 5000.0},
                     {QStringLiteral("voltageV"), 400.0},
                     {QStringLiteral("filterInductanceH"), 100e-6},
                     {QStringLiteral("filterCapacitanceF"), 2.5e-3},
                     {QStringLiteral("filterResistanceOhm"), 2.07e-3},
                     {QStringLiteral("couplingResistanceOhm"), 10e-6}}}});
    smokeComponents.push_back(QVariantMap{
        {QStringLiteral("id"), QStringLiteral("ssn-transformer_1")},
        {QStringLiteral("kind"), QStringLiteral("ssn-transformer")},
        {QStringLiteral("terminalCount"), 2},
        {QStringLiteral("connections"),
         QStringList{QStringLiteral("bus2"), QStringLiteral("bus3")}},
        {QStringLiteral("parameters"),
         QVariantMap{{QStringLiteral("nominalVoltagePrimaryV"), 400.0},
                     {QStringLiteral("nominalVoltageSecondaryV"), 400.0},
                     {QStringLiteral("ratedPowerVA"), 100000.0},
                     {QStringLiteral("ratioAbs"), 1.0},
                     {QStringLiteral("phaseShiftRad"), 0.0},
                     {QStringLiteral("resistanceOhm"), 0.01},
                     {QStringLiteral("inductanceH"), 0.1e-3},
                     {QStringLiteral("noLoadCurrentPu"), 0.01},
                     {QStringLiteral("noLoadLossPu"), 0.001}}}});
    smokeComponents.push_back(QVariantMap{
        {QStringLiteral("id"), QStringLiteral("ssn-induction-motor_1")},
        {QStringLiteral("kind"), QStringLiteral("ssn-induction-motor")},
        {QStringLiteral("terminalCount"), 1},
        {QStringLiteral("connections"), QStringList{QStringLiteral("bus1")}},
        {QStringLiteral("parameters"),
         QVariantMap{
             {QStringLiteral("activePowerW"), 2818.25588286459},
             {QStringLiteral("reactivePowerVar"), 3282.7396512536484},
             {QStringLiteral("polePairs"), 2},
             {QStringLiteral("statorResistanceOhm"), 2.0},
             {QStringLiteral("rotorResistanceOhm"), 1.5},
             {QStringLiteral("statorInductanceH"), 0.16},
             {QStringLiteral("rotorInductanceH"), 0.16},
             {QStringLiteral("mutualInductanceH"), 0.15},
             {QStringLiteral("rotorInertiaKgM2"), 0.05},
             {QStringLiteral("mechanicalDampingNmS"), 0.003183098861837907}}}});
    smokeComponents.push_back(QVariantMap{
        {QStringLiteral("id"), QStringLiteral("pi-line_5")},
        {QStringLiteral("kind"), QStringLiteral("pi-line")},
        {QStringLiteral("terminalCount"), 2},
        {QStringLiteral("connections"),
         QStringList{QStringLiteral("bus5"), QStringLiteral("bus6")}},
        {QStringLiteral("parameters"),
         QVariantMap{{QStringLiteral("resistanceOhm"), 0.05},
                     {QStringLiteral("inductanceH"), 0.1e-3},
                     {QStringLiteral("capacitanceF"), 1e-6}}}});
    smokeComponents.push_back(QVariantMap{
        {QStringLiteral("id"), QStringLiteral("synchronous-generator-4vbr_1")},
        {QStringLiteral("kind"), QStringLiteral("synchronous-generator-4vbr")},
        {QStringLiteral("terminalCount"), 1},
        {QStringLiteral("connections"), QStringList{QStringLiteral("bus6")}},
        {QStringLiteral("parameters"),
         QVariantMap{{QStringLiteral("ratedApparentPowerVA"), 100000.0},
                     {QStringLiteral("activePowerW"), 5000.0},
                     {QStringLiteral("voltageV"), 400.0},
                     {QStringLiteral("inertiaSeconds"), 3.5},
                     {QStringLiteral("xdPu"), 1.8},
                     {QStringLiteral("xqPu"), 1.7},
                     {QStringLiteral("x0Pu"), 0.1},
                     {QStringLiteral("xdTransientPu"), 0.3},
                     {QStringLiteral("xqTransientPu"), 0.55},
                     {QStringLiteral("td0TransientSeconds"), 8.0},
                     {QStringLiteral("tq0TransientSeconds"), 0.4}}}});
    QString previousGeneratorBus = QStringLiteral("bus6");
    int vbrIndex = 0;
    for (const auto &model : std::vector<std::pair<QString, QString>>{
             {QStringLiteral("bus7"),
              QStringLiteral("synchronous-generator-3vbr")},
             {QStringLiteral("bus8"),
              QStringLiteral("synchronous-generator-5vbr")},
             {QStringLiteral("bus9"),
              QStringLiteral("synchronous-generator-6avbr")},
             {QStringLiteral("bus10"),
              QStringLiteral("synchronous-generator-6bvbr")},
             {QStringLiteral("bus11"),
              QStringLiteral("synchronous-generator-4pcm")},
             {QStringLiteral("bus12"),
              QStringLiteral("synchronous-generator-dq-trapezoidal")},
#ifdef WITH_SUNDIALS
             {QStringLiteral("bus13"),
              QStringLiteral("synchronous-generator-dq-ode")},
             {QStringLiteral("bus14"),
              QStringLiteral("synchronous-generator-vbr")}}) {
#else
             {QStringLiteral("bus13"),
              QStringLiteral("synchronous-generator-vbr")}}) {
#endif
      const QString lineId = QStringLiteral("vbr-line-%1").arg(++vbrIndex);
      smokeComponents.push_back(
          QVariantMap{{QStringLiteral("id"), lineId},
                      {QStringLiteral("kind"), QStringLiteral("pi-line")},
                      {QStringLiteral("terminalCount"), 2},
                      {QStringLiteral("connections"),
                       QStringList{previousGeneratorBus, model.first}},
                      {QStringLiteral("parameters"),
                       QVariantMap{{QStringLiteral("resistanceOhm"), 0.05},
                                   {QStringLiteral("inductanceH"), 0.1e-3},
                                   {QStringLiteral("capacitanceF"), 1e-6}}}});
      const QString id = model.second + QStringLiteral("_1");
      smokeComponents.push_back(QVariantMap{
          {QStringLiteral("id"), id},
          {QStringLiteral("kind"), model.second},
          {QStringLiteral("terminalCount"), 1},
          {QStringLiteral("connections"), QStringList{model.first}},
          {QStringLiteral("parameters"),
           QVariantMap{{QStringLiteral("ratedApparentPowerVA"), 100000.0},
                       {QStringLiteral("activePowerW"), 1000.0},
                       {QStringLiteral("voltageV"), 400.0}}}});
      previousGeneratorBus = model.first;
    }
    for (const auto &inverter : std::vector<std::pair<QString, QString>>{
             {QStringLiteral("gfl_1"), QStringLiteral("gfl")},
             {QStringLiteral("ssn-gfl_1"), QStringLiteral("ssn-gfl")},
             {QStringLiteral("ssn-gfl-split_1"),
              QStringLiteral("ssn-gfl-split")}}) {
      smokeComponents.push_back(QVariantMap{
          {QStringLiteral("id"), inverter.first},
          {QStringLiteral("kind"), inverter.second},
          {QStringLiteral("terminalCount"), 1},
          {QStringLiteral("connections"), QStringList{QStringLiteral("bus2")}},
          {QStringLiteral("parameters"),
           QVariantMap{{QStringLiteral("activePowerW"), 1000.0},
                       {QStringLiteral("reactivePowerVar"), 200.0}}}});
    }
    smokeComponents.push_back(QVariantMap{
        {QStringLiteral("id"), QStringLiteral("series-resistor_1")},
        {QStringLiteral("kind"), QStringLiteral("series-resistor")},
        {QStringLiteral("terminalCount"), 2},
        {QStringLiteral("connections"),
         QStringList{QStringLiteral("bus1"), QStringLiteral("bus2")}},
        {QStringLiteral("parameters"),
         QVariantMap{{QStringLiteral("resistanceOhm"), 50.0}}}});
    smokeComponents.push_back(QVariantMap{
        {QStringLiteral("id"), QStringLiteral("half-decoupling-line_1")},
        {QStringLiteral("kind"), QStringLiteral("half-decoupling-line")},
        {QStringLiteral("terminalCount"), 2},
        {QStringLiteral("connections"),
         QStringList{QStringLiteral("bus1"), QStringLiteral("bus2")}},
        {QStringLiteral("parameters"),
         QVariantMap{{QStringLiteral("resistanceOhm"), 0.5},
                     {QStringLiteral("inductanceH"), 0.01},
                     {QStringLiteral("capacitanceF"), 1e-4}}}});
    smokeComponents.push_back(QVariantMap{
        {QStringLiteral("id"), QStringLiteral("switch_1")},
        {QStringLiteral("kind"), QStringLiteral("switch")},
        {QStringLiteral("terminalCount"), 2},
        {QStringLiteral("connections"),
         QStringList{QStringLiteral("bus1"), QStringLiteral("bus2")}},
        {QStringLiteral("parameters"),
         QVariantMap{{QStringLiteral("openResistanceOhm"), 1e6},
                     {QStringLiteral("closedResistanceOhm"), 1e-3},
                     {QStringLiteral("closed"), false}}}});
    smokeComponents.push_back(QVariantMap{
        {QStringLiteral("id"), QStringLiteral("current-source_1")},
        {QStringLiteral("kind"), QStringLiteral("current-source")},
        {QStringLiteral("terminalCount"), 1},
        {QStringLiteral("connections"), QStringList{QStringLiteral("bus2")}},
        {QStringLiteral("parameters"),
         QVariantMap{{QStringLiteral("activePowerW"), 5000.0},
                     {QStringLiteral("reactivePowerVar"), 1000.0}}}});
    smokeComponents.push_back(QVariantMap{
        {QStringLiteral("id"), QStringLiteral("controlled-current-source_1")},
        {QStringLiteral("kind"), QStringLiteral("controlled-current-source")},
        {QStringLiteral("terminalCount"), 1},
        {QStringLiteral("connections"), QStringList{QStringLiteral("bus2")}},
        {QStringLiteral("parameters"),
         QVariantMap{{QStringLiteral("activePowerW"), 5000.0},
                     {QStringLiteral("reactivePowerVar"), 1000.0}}}});
    smokeComponents.push_back(QVariantMap{
        {QStringLiteral("id"), QStringLiteral("transformer_1")},
        {QStringLiteral("kind"), QStringLiteral("transformer")},
        {QStringLiteral("terminalCount"), 2},
        {QStringLiteral("connections"),
         QStringList{QStringLiteral("bus1"), QStringLiteral("bus2")}},
        {QStringLiteral("parameters"),
         QVariantMap{{QStringLiteral("nominalVoltagePrimaryV"), 400.0},
                     {QStringLiteral("nominalVoltageSecondaryV"), 400.0},
                     {QStringLiteral("ratedPowerVA"), 100000.0},
                     {QStringLiteral("ratioAbs"), 1.0},
                     {QStringLiteral("phaseShiftRad"), 0.0},
                     {QStringLiteral("resistanceOhm"), 0.01},
                     {QStringLiteral("inductanceH"), 0.1e-3}}}});
    smokeComponents.push_back(QVariantMap{
        {QStringLiteral("id"), QStringLiteral("ssn_pi_line_1")},
        {QStringLiteral("kind"), QStringLiteral("ssn-pi-line")},
        {QStringLiteral("terminalCount"), 2},
        {QStringLiteral("connections"),
         QStringList{QStringLiteral("bus1"), QStringLiteral("bus2")}},
        {QStringLiteral("parameters"),
         QVariantMap{{QStringLiteral("resistanceOhm"), 0.05},
                     {QStringLiteral("inductanceH"), 0.1e-3},
                     {QStringLiteral("capacitanceF"), 1e-6}}}});
    smokeComponents.push_back(QVariantMap{
        {QStringLiteral("id"), QStringLiteral("ssn_rlc_1")},
        {QStringLiteral("kind"), QStringLiteral("ssn-rlc")},
        {QStringLiteral("terminalCount"), 2},
        {QStringLiteral("connections"),
         QStringList{QStringLiteral("bus1"), QStringLiteral("bus2")}},
        {QStringLiteral("parameters"),
         QVariantMap{{QStringLiteral("resistanceOhm"), 10.0},
                     {QStringLiteral("inductanceH"), 0.05},
                     {QStringLiteral("capacitanceF"), 15e-6}}}});
    configuration.insert(QStringLiteral("emt3Components"), smokeComponents);
    try {
      const QVariantMap results = DpsimSimulationAdapter{}.run(
          QStringLiteral("EMT"), QStringLiteral("emt3-canvas"), configuration,
          std::make_shared<std::atomic_bool>(false));
      const auto series = results.value(QStringLiteral("plotSeries")).toList();
      const int samples = results.value(QStringLiteral("sampleCount")).toInt();
      bool idealCurrentInitialized = false;
      bool controlledCurrentInitialized = false;
      bool ssnPiLineInitialized = false;
      bool ssnRlcInitialized = false;
      bool ssnGfmInitialized = false;
      bool gflInitialized = false;
      bool ssnGflInitialized = false;
      bool ssnGflSplitInitialized = false;
      bool ssnSynchronousGeneratorInitialized = false;
      bool averageDqVsiInitialized = false;
      bool stateSpaceVsiInitialized = false;
      bool transientStabilityGeneratorInitialized = false;
      bool voltageControlVcoInitialized = false;
      bool reducedOrderVbrGeneratorInitialized = false;
      bool vbr3Initialized = false;
      bool vbr5Initialized = false;
      bool vbr6aInitialized = false;
      bool vbr6bInitialized = false;
      bool pcm4Initialized = false;
      bool dqTrapezoidalGeneratorInitialized = false;
      bool dqOdeGeneratorInitialized = false;
      bool genericVbrGeneratorInitialized = false;
      bool ssnTransformerInitialized = false;
      bool ssnInductionMotorInitialized = false;
      for (const QVariant &entry : series) {
        const QVariantMap plot = entry.toMap();
        const QString name = plot.value(QStringLiteral("name")).toString();
        bool hasSignal = false;
        for (const QVariant &value :
             plot.value(QStringLiteral("values")).toList())
          hasSignal = hasSignal || std::abs(value.toDouble()) > 1e-6;
        if (name.contains(QStringLiteral("i_current-source_1")))
          idealCurrentInitialized = idealCurrentInitialized || hasSignal;
        if (name.contains(QStringLiteral("i_controlled-current-source_1")))
          controlledCurrentInitialized =
              controlledCurrentInitialized || hasSignal;
        if (name.contains(QStringLiteral("i_ssn_pi_line_1_0"))) {
          bool finite = true;
          for (const QVariant &value :
               plot.value(QStringLiteral("values")).toList()) {
            const double sample = value.toDouble();
            finite = finite && std::isfinite(sample);
          }
          ssnPiLineInitialized = ssnPiLineInitialized || (hasSignal && finite);
        }
        if (name.contains(QStringLiteral("i_ssn_rlc_1_0"))) {
          bool finite = true;
          for (const QVariant &value :
               plot.value(QStringLiteral("values")).toList()) {
            const double sample = value.toDouble();
            finite = finite && std::isfinite(sample);
          }
          ssnRlcInitialized = ssnRlcInitialized || (hasSignal && finite);
        }
        if (name.contains(QStringLiteral("i_ssn-gfm_1_0"))) {
          bool finite = true;
          for (const QVariant &value :
               plot.value(QStringLiteral("values")).toList()) {
            const double sample = value.toDouble();
            finite = finite && std::isfinite(sample);
          }
          ssnGfmInitialized = ssnGfmInitialized || (hasSignal && finite);
        }
        if (name.contains(QStringLiteral("i_gfl_1_0"))) {
          bool finite = true;
          for (const QVariant &value :
               plot.value(QStringLiteral("values")).toList()) {
            const double sample = value.toDouble();
            finite = finite && std::isfinite(sample);
          }
          gflInitialized = gflInitialized || (hasSignal && finite);
        }
        if (name.contains(QStringLiteral("i_ssn-gfl_1_0"))) {
          bool finite = true;
          for (const QVariant &value :
               plot.value(QStringLiteral("values")).toList()) {
            const double sample = value.toDouble();
            finite = finite && std::isfinite(sample);
          }
          ssnGflInitialized = ssnGflInitialized || (hasSignal && finite);
        }
        if (name.contains(QStringLiteral("i_ssn-gfl-split_1_0"))) {
          bool finite = true;
          for (const QVariant &value :
               plot.value(QStringLiteral("values")).toList()) {
            const double sample = value.toDouble();
            finite = finite && std::isfinite(sample);
          }
          ssnGflSplitInitialized =
              ssnGflSplitInitialized || (hasSignal && finite);
        }
        if (name.contains(QStringLiteral("i_ssn-synchronous-generator_1_0"))) {
          bool finite = true;
          for (const QVariant &value :
               plot.value(QStringLiteral("values")).toList()) {
            const double sample = value.toDouble();
            finite = finite && std::isfinite(sample);
          }
          ssnSynchronousGeneratorInitialized =
              ssnSynchronousGeneratorInitialized || (hasSignal && finite);
        }
        if (name.contains(QStringLiteral("i_vsi-average-dq_1_0"))) {
          bool finite = true;
          for (const QVariant &value :
               plot.value(QStringLiteral("values")).toList()) {
            const double sample = value.toDouble();
            finite = finite && std::isfinite(sample);
          }
          averageDqVsiInitialized =
              averageDqVsiInitialized || (hasSignal && finite);
        }
        if (name.contains(QStringLiteral("i_vsi-state-space_1_0"))) {
          bool finite = true;
          for (const QVariant &value :
               plot.value(QStringLiteral("values")).toList()) {
            const double sample = value.toDouble();
            finite = finite && std::isfinite(sample);
          }
          stateSpaceVsiInitialized =
              stateSpaceVsiInitialized || (hasSignal && finite);
        }
        if (name.contains(QStringLiteral(
                "i_synchronous-generator-transient-stability_1"))) {
          bool finite = true;
          for (const QVariant &value :
               plot.value(QStringLiteral("values")).toList()) {
            const double sample = value.toDouble();
            finite = finite && std::isfinite(sample);
          }
          transientStabilityGeneratorInitialized =
              transientStabilityGeneratorInitialized || (hasSignal && finite);
        }
        if (name.contains(QStringLiteral("i_vsi-voltage-control-vco_1_0"))) {
          bool finite = true;
          for (const QVariant &value :
               plot.value(QStringLiteral("values")).toList()) {
            const double sample = value.toDouble();
            finite = finite && std::isfinite(sample);
          }
          voltageControlVcoInitialized =
              voltageControlVcoInitialized || (hasSignal && finite);
        }
        if (name.contains(QStringLiteral("i_synchronous-generator-4vbr_1_0"))) {
          bool finite = true;
          for (const QVariant &value :
               plot.value(QStringLiteral("values")).toList()) {
            const double sample = value.toDouble();
            finite = finite && std::isfinite(sample);
          }
          reducedOrderVbrGeneratorInitialized =
              reducedOrderVbrGeneratorInitialized || (hasSignal && finite);
        }
        if (name.contains(QStringLiteral("i_synchronous-generator-3vbr_1_0")) ||
            name.contains(QStringLiteral("i_synchronous-generator-5vbr_1_0")) ||
            name.contains(
                QStringLiteral("i_synchronous-generator-6avbr_1_0")) ||
            name.contains(
                QStringLiteral("i_synchronous-generator-6bvbr_1_0")) ||
            name.contains(QStringLiteral("i_synchronous-generator-4pcm_1_0"))) {
          bool finite = true;
          for (const QVariant &value :
               plot.value(QStringLiteral("values")).toList()) {
            const double sample = value.toDouble();
            finite = finite && std::isfinite(sample);
          }
          if (name.contains(QStringLiteral("3vbr")))
            vbr3Initialized = hasSignal && finite;
          if (name.contains(QStringLiteral("5vbr")))
            vbr5Initialized = hasSignal && finite;
          if (name.contains(QStringLiteral("6avbr")))
            vbr6aInitialized = hasSignal && finite;
          if (name.contains(QStringLiteral("6bvbr")))
            vbr6bInitialized = hasSignal && finite;
          if (name.contains(QStringLiteral("4pcm")))
            pcm4Initialized = hasSignal && finite;
        }
        if (name.contains(
                QStringLiteral("i_synchronous-generator-dq-trapezoidal_1_0"))) {
          bool finite = true;
          for (const QVariant &value :
               plot.value(QStringLiteral("values")).toList()) {
            const double sample = value.toDouble();
            finite = finite && std::isfinite(sample);
          }
          dqTrapezoidalGeneratorInitialized = hasSignal && finite;
        }
        if (name.contains(
                QStringLiteral("i_synchronous-generator-dq-ode_1_0"))) {
          bool finite = true;
          for (const QVariant &value :
               plot.value(QStringLiteral("values")).toList()) {
            const double sample = value.toDouble();
            finite = finite && std::isfinite(sample);
          }
          dqOdeGeneratorInitialized = hasSignal && finite;
        }
        if (name.contains(QStringLiteral("i_synchronous-generator-vbr_1_0"))) {
          bool finite = true;
          for (const QVariant &value :
               plot.value(QStringLiteral("values")).toList()) {
            const double sample = value.toDouble();
            finite = finite && std::isfinite(sample);
          }
          genericVbrGeneratorInitialized = hasSignal && finite;
        }
        if (name.contains(QStringLiteral("i_ssn-transformer_1_0")) ||
            name.contains(QStringLiteral("i_ssn-induction-motor_1_0"))) {
          bool finite = true;
          for (const QVariant &value :
               plot.value(QStringLiteral("values")).toList()) {
            const double sample = value.toDouble();
            finite = finite && std::isfinite(sample);
          }
          if (name.contains(QStringLiteral("ssn-transformer")))
            ssnTransformerInitialized = hasSignal && finite;
          if (name.contains(QStringLiteral("ssn-induction-motor")))
            ssnInductionMotorInitialized = hasSignal && finite;
        }
      }
      QTextStream(stdout)
          << "Generated EMT canvas case completed with " << samples
          << " samples and " << series.size()
          << " plotted signals; current-source PF initialization "
          << (idealCurrentInitialized && controlledCurrentInitialized
                  ? "passed"
                  : "failed")
          << "; SSN PiLine initialization "
          << (ssnPiLineInitialized ? "passed" : "failed")
          << "; SSN series RLC initialization "
          << (ssnRlcInitialized ? "passed" : "failed")
          << "; SSN GFM initialization "
          << (ssnGfmInitialized ? "passed" : "failed")
          << "; GFL family initialization "
          << (gflInitialized && ssnGflInitialized && ssnGflSplitInitialized
                  ? "passed"
                  : "failed")
          << "; SSN synchronous generator initialization "
          << (ssnSynchronousGeneratorInitialized ? "passed" : "failed")
          << "; average-value VSI initialization "
          << (averageDqVsiInitialized ? "passed" : "failed")
          << "; state-space VSI initialization "
          << (stateSpaceVsiInitialized ? "passed" : "failed")
          << "; transient-stability generator initialization "
          << (transientStabilityGeneratorInitialized ? "passed" : "failed")
          << "; voltage-control VCO initialization "
          << (voltageControlVcoInitialized ? "passed" : "failed")
          << "; fourth-order VBR generator initialization "
          << (reducedOrderVbrGeneratorInitialized ? "passed" : "failed")
          << "; 3rd/5th/6th-order VBR generator initialization "
          << (vbr3Initialized && vbr5Initialized && vbr6aInitialized &&
                      vbr6bInitialized
                  ? "passed"
                  : "failed")
          << "; fourth-order PCM generator initialization "
          << (pcm4Initialized ? "passed" : "failed")
          << "; dq trapezoidal generator initialization "
          << (dqTrapezoidalGeneratorInitialized ? "passed" : "failed")
#ifdef WITH_SUNDIALS
          << "; dq ODE generator initialization "
          << (dqOdeGeneratorInitialized ? "passed" : "failed")
#endif
          << "; generic VBR generator initialization "
          << (genericVbrGeneratorInitialized ? "passed" : "failed")
          << "; SSN transformer initialization "
          << (ssnTransformerInitialized ? "passed" : "failed")
          << "; SSN induction-motor initialization "
          << (ssnInductionMotorInitialized ? "passed" : "failed") << ".\n";
      return samples > 0 && !series.isEmpty() && idealCurrentInitialized &&
                     controlledCurrentInitialized && ssnPiLineInitialized &&
                     ssnRlcInitialized && ssnGfmInitialized && gflInitialized &&
                     ssnGflInitialized && ssnGflSplitInitialized &&
                     ssnSynchronousGeneratorInitialized &&
                     averageDqVsiInitialized && stateSpaceVsiInitialized &&
                     transientStabilityGeneratorInitialized &&
                     voltageControlVcoInitialized &&
                     reducedOrderVbrGeneratorInitialized && vbr3Initialized &&
                     vbr5Initialized && vbr6aInitialized && vbr6bInitialized &&
                     pcm4Initialized && dqTrapezoidalGeneratorInitialized &&
#ifdef WITH_SUNDIALS
                     dqOdeGeneratorInitialized &&
#endif
                     genericVbrGeneratorInitialized &&
                     ssnTransformerInitialized && ssnInductionMotorInitialized
                 ? EXIT_SUCCESS
                 : EXIT_FAILURE;
    } catch (const std::exception &error) {
      qCritical().noquote()
          << "Generated EMT canvas smoke run failed:" << error.what();
      return EXIT_FAILURE;
    }
  }
  if (app.arguments().contains(QStringLiteral("--solve-ieee9-pf"))) {
    try {
      const QVariantMap results = DpsimSimulationAdapter{}.run(
          QStringLiteral("PF"), QStringLiteral("ieee9-pf"));
      const QVariantList voltage =
          results.value(QStringLiteral("voltagePu")).toList();
      const QVariantList active =
          results.value(QStringLiteral("activePowerMw")).toList();
      const QVariantList reactive =
          results.value(QStringLiteral("reactivePowerMvar")).toList();
      QTextStream output(stdout);
      output << "Bus\tVoltage (pu)\tP injection (MW)\tQ injection (Mvar)\n";
      for (qsizetype i = 0; i < voltage.size(); ++i)
        output << "Bus " << i + 1 << '\t' << voltage[i].toDouble() << '\t'
               << active[i].toDouble() << '\t' << reactive[i].toDouble()
               << '\n';
      return voltage.size() == 9 && active.size() == 9 && reactive.size() == 9
                 ? EXIT_SUCCESS
                 : EXIT_FAILURE;
    } catch (const std::exception &error) {
      qCritical().noquote() << "IEEE 9-bus PF failed:" << error.what();
      return EXIT_FAILURE;
    }
  }
  if (app.arguments().contains(QStringLiteral("--list-cxx-examples"))) {
    QTextStream output(stdout);
    for (const QVariant &value : DpsimSimulationAdapter{}.templates()) {
      const QVariantMap item = value.toMap();
      if (item.value(QStringLiteral("executionKind")).toString() !=
          QStringLiteral("standalone-cxx"))
        continue;
      output << item.value(QStringLiteral("id")).toString() << '\t'
             << item.value(QStringLiteral("source")).toString() << '\n';
    }
    return EXIT_SUCCESS;
  }
  const int previewExampleIndex =
      app.arguments().indexOf(QStringLiteral("--preview-cxx-example"));
  if (previewExampleIndex >= 0 &&
      app.arguments().size() > previewExampleIndex + 1) {
    const QString templateId = app.arguments().at(previewExampleIndex + 1);
    QVariantMap configuration{
        {QStringLiteral("_previewOnly"), true},
        {QStringLiteral("_guiTopologyLayout"), QStringLiteral("Quadratic")}};
    try {
      const QVariantMap preview = DpsimSimulationAdapter{}.run(
          QStringLiteral("Preview"), templateId, configuration, {});
      const QVariantMap topology =
          preview.value(QStringLiteral("topology")).toMap();
      const int buses = topology.value(QStringLiteral("buses")).toList().size();
      const int components =
          topology.value(QStringLiteral("components")).toList().size();
      const int routes =
          topology.value(QStringLiteral("routes")).toMap().size();
      const QVariantMap topologyLayouts =
          preview.value(QStringLiteral("topologyLayouts")).toMap();
      bool allLayoutsReady = topologyLayouts.size() == 3;
      for (const QString &layout :
           {QStringLiteral("Quadratic"), QStringLiteral("Left to right"),
            QStringLiteral("Top to bottom")}) {
        const QVariantMap rendered = topologyLayouts.value(layout).toMap();
        allLayoutsReady =
            allLayoutsReady &&
            !rendered.value(QStringLiteral("buses")).toList().isEmpty() &&
            !rendered.value(QStringLiteral("components")).toList().isEmpty() &&
            !rendered.value(QStringLiteral("routes")).toMap().isEmpty();
      }
      QTextStream(stdout) << "C++ topology preview: " << buses << " buses, "
                          << components << " components, " << routes
                          << " routed connections; " << topologyLayouts.size()
                          << " cached layouts\n";
      return buses > 0 && components > 0 && routes > 0 && allLayoutsReady
                 ? EXIT_SUCCESS
                 : EXIT_FAILURE;
    } catch (const std::exception &error) {
      qCritical().noquote() << "C++ topology preview failed:" << error.what();
      return EXIT_FAILURE;
    }
  }
  const int verifyLayoutsIndex =
      app.arguments().indexOf(QStringLiteral("--verify-cxx-layout-plots"));
  if (verifyLayoutsIndex >= 0) {
    if (app.arguments().size() <= verifyLayoutsIndex + 1) {
      qCritical() << "Usage: dpsim-gui --verify-cxx-layout-plots cpp-TARGET";
      return EXIT_FAILURE;
    }
    try {
      const QString templateId = app.arguments().at(verifyLayoutsIndex + 1);
      const QStringList layouts{QStringLiteral("Quadratic"),
                                QStringLiteral("Left to right"),
                                QStringLiteral("Top to bottom")};
      QVariantList referenceTime;
      QVariantList referenceSeries;
      QByteArray previousSvg;
      bool sawVoltage = false;
      bool sawCurrent = false;
      for (const QString &layout : layouts) {
        QVariantMap configuration{
            {QStringLiteral("_guiTopologyLayout"), layout}};
        const QVariantMap results = DpsimSimulationAdapter{}.run(
            QStringLiteral("PF"), templateId, configuration,
            std::make_shared<std::atomic_bool>(false));
        const QVariantList time =
            results.value(QStringLiteral("time")).toList();
        const QVariantList series =
            results.value(QStringLiteral("plotSeries")).toList();
        const QString svgPath =
            results.value(QStringLiteral("topologySvgPath")).toString();
        QFile svg(svgPath);
        if (time.isEmpty() || series.isEmpty() ||
            !svg.open(QIODevice::ReadOnly))
          throw std::runtime_error(
              QStringLiteral("Layout %1 did not produce both a topology SVG "
                             "and CSV plot data.")
                  .arg(layout)
                  .toStdString());
        const QByteArray currentSvg = svg.readAll();
        if (currentSvg.isEmpty())
          throw std::runtime_error(
              QStringLiteral("Layout %1 produced an empty topology SVG.")
                  .arg(layout)
                  .toStdString());
        for (const QVariant &value : series) {
          const QVariantMap signal = value.toMap();
          const QVariantList values =
              signal.value(QStringLiteral("values")).toList();
          const QVariantList signalTimes =
              signal.value(QStringLiteral("times")).toList();
          if (values.isEmpty() || values.size() != signalTimes.size())
            throw std::runtime_error(
                QStringLiteral(
                    "Signal %1 has no matching per-signal time axis.")
                    .arg(signal.value(QStringLiteral("name")).toString())
                    .toStdString());
          sawVoltage =
              sawVoltage || signal.value(QStringLiteral("unit")).toString() ==
                                QStringLiteral("V");
          sawCurrent =
              sawCurrent || signal.value(QStringLiteral("unit")).toString() ==
                                QStringLiteral("A");
        }
        if (!referenceTime.isEmpty() &&
            (time != referenceTime || series != referenceSeries))
          throw std::runtime_error(
              QStringLiteral(
                  "Plot samples changed when switching topology layout to %1.")
                  .arg(layout)
                  .toStdString());
        if (!previousSvg.isEmpty() && currentSvg == previousSvg)
          throw std::runtime_error(
              QStringLiteral("Topology SVG did not change for layout %1.")
                  .arg(layout)
                  .toStdString());
        referenceTime = time;
        referenceSeries = series;
        previousSvg = currentSvg;
      }
      if (!sawVoltage || !sawCurrent)
        throw std::runtime_error("The example CSV data did not expose both "
                                 "voltage and current signals.");
      QTextStream(stdout)
          << "C++ topology and plot layouts: passed (3 layouts, "
          << referenceTime.size() << " samples, " << referenceSeries.size()
          << " signals with per-series time axes)\n";
      return EXIT_SUCCESS;
    } catch (const std::exception &error) {
      qCritical().noquote() << "C++ layout plot check failed:" << error.what();
      return EXIT_FAILURE;
    }
  }
  if (app.arguments().contains(
          QStringLiteral("--verify-case-file-roundtrip"))) {
    QTemporaryDir temporary;
    if (!temporary.isValid())
      return EXIT_FAILURE;
    GuiController layoutController;
    layoutController.autoLayout(QStringLiteral("Quadratic"), 1600.0, 900.0);
    const QVariantMap ieee9RendererConfig = layoutController.configuration();
    const bool rendererProducedConnections =
        ieee9RendererConfig.value(QStringLiteral("diagramRoutes"))
                .toMap()
                .size() >= 20 &&
        ieee9RendererConfig.value(QStringLiteral("diagramPositions"))
            .toMap()
            .contains(QStringLiteral("baseTransformer14"));
    layoutController.setTemplateId(QStringLiteral("ieee9-pf"));
    const QVariantMap beforeBus2 = layoutController.configuration();
    auto point = [](const QVariantMap &root, const QString &group,
                    const QString &id) {
      if (group == QStringLiteral("layoutBuses")) {
        for (const QVariant &value : root.value(group).toList()) {
          const QVariantMap bus = value.toMap();
          if (bus.value(QStringLiteral("id")).toString() == id)
            return QPointF(bus.value(QStringLiteral("x")).toDouble(),
                           bus.value(QStringLiteral("y")).toDouble());
        }
      }
      const QVariantMap p = root.value(group).toMap().value(id).toMap();
      return QPointF(p.value(QStringLiteral("x")).toDouble(),
                     p.value(QStringLiteral("y")).toDouble());
    };
    const QVariantList reversedGraphRoute =
        ieee9RendererConfig.value(QStringLiteral("diagramRoutes"))
            .toMap()
            .value(QStringLiteral("baseLine54|BUS4"))
            .toList();
    const QPointF bus4Center =
        point(ieee9RendererConfig, QStringLiteral("layoutBuses"),
              QStringLiteral("BUS4"));
    const QPointF line54Center =
        point(ieee9RendererConfig, QStringLiteral("diagramPositions"),
              QStringLiteral("baseLine54"));
    auto routePoint = [](const QVariant &value) {
      const QVariantMap point = value.toMap();
      return QPointF(point.value(QStringLiteral("x")).toDouble(),
                     point.value(QStringLiteral("y")).toDouble());
    };
    auto distance = [](const QPointF &a, const QPointF &b) {
      return std::hypot(a.x() - b.x(), a.y() - b.y());
    };
    const bool rendererRoutesStartAtBus =
        reversedGraphRoute.size() >= 2 &&
        distance(routePoint(reversedGraphRoute.first()), bus4Center) <
            distance(routePoint(reversedGraphRoute.first()), line54Center) &&
        distance(routePoint(reversedGraphRoute.last()), line54Center) <
            distance(routePoint(reversedGraphRoute.last()), bus4Center);
    QVector<QRectF> renderedBlocks;
    for (const QVariant &value :
         ieee9RendererConfig.value(QStringLiteral("layoutBuses")).toList()) {
      const QVariantMap bus = value.toMap();
      const QPointF center(bus.value(QStringLiteral("x")).toDouble() * 1600.0,
                           bus.value(QStringLiteral("y")).toDouble() * 900.0);
      renderedBlocks.push_back(
          QRectF(center.x() - 40.0, center.y() - 25.0, 80.0, 50.0));
    }
    const QVariantMap renderedPositions =
        ieee9RendererConfig.value(QStringLiteral("diagramPositions")).toMap();
    for (auto it = renderedPositions.cbegin(); it != renderedPositions.cend();
         ++it) {
      const QVariantMap position = it.value().toMap();
      const QPointF center(
          position.value(QStringLiteral("x")).toDouble() * 1600.0,
          position.value(QStringLiteral("y")).toDouble() * 900.0);
      renderedBlocks.push_back(
          QRectF(center.x() - 46.0, center.y() - 27.0, 92.0, 54.0));
    }
    bool ieee9BlocksSeparated = true;
    for (qsizetype i = 0; i < renderedBlocks.size(); ++i)
      for (qsizetype j = i + 1; j < renderedBlocks.size(); ++j)
        if (renderedBlocks[i].intersects(renderedBlocks[j]))
          ieee9BlocksSeparated = false;
    const QPointF originalBus2 = point(
        beforeBus2, QStringLiteral("layoutBuses"), QStringLiteral("BUS2"));
    const QPointF originalGenerator2 =
        point(beforeBus2, QStringLiteral("diagramPositions"),
              QStringLiteral("baseGenerator2"));
    const QPointF originalTransformer27 =
        point(beforeBus2, QStringLiteral("diagramPositions"),
              QStringLiteral("baseTransformer27"));
    layoutController.moveBus(QStringLiteral("BUS2"), 0.60, 0.30);
    const QVariantMap movedGenerator =
        layoutController.configuration()
            .value(QStringLiteral("diagramPositions"))
            .toMap()
            .value(QStringLiteral("baseGenerator2"))
            .toMap();
    const QVariantMap movedTransformer =
        layoutController.configuration()
            .value(QStringLiteral("diagramPositions"))
            .toMap()
            .value(QStringLiteral("baseTransformer27"))
            .toMap();
    const bool busKeepsGeneratorAligned =
        std::abs(movedGenerator.value(QStringLiteral("x")).toDouble() -
                 originalGenerator2.x() - (0.60 - originalBus2.x())) < 1e-9 &&
        std::abs(movedGenerator.value(QStringLiteral("y")).toDouble() -
                 originalGenerator2.y() - (0.30 - originalBus2.y())) < 1e-9 &&
        std::abs(movedTransformer.value(QStringLiteral("x")).toDouble() -
                 originalTransformer27.x() - (0.60 - originalBus2.x()) / 2.0) <
            1e-9 &&
        std::abs(movedTransformer.value(QStringLiteral("y")).toDouble() -
                 originalTransformer27.y() - (0.30 - originalBus2.y()) / 2.0) <
            1e-9;
    GuiController bus1LayoutController;
    // Controller startup intentionally avoids synchronous layout so opening
    // the GUI stays responsive. Seed this verifier fixture explicitly before
    // checking that moving a bus keeps its attached components aligned.
    bus1LayoutController.autoLayout(QStringLiteral("Quadratic"), 1600.0, 900.0);
    const QVariantMap beforeBus1 = bus1LayoutController.configuration();
    const QPointF originalBus1 = point(
        beforeBus1, QStringLiteral("layoutBuses"), QStringLiteral("BUS1"));
    const QPointF originalGenerator1 =
        point(beforeBus1, QStringLiteral("diagramPositions"),
              QStringLiteral("baseGenerator1"));
    const QPointF originalTransformer14 =
        point(beforeBus1, QStringLiteral("diagramPositions"),
              QStringLiteral("baseTransformer14"));
    bus1LayoutController.moveBus(QStringLiteral("BUS1"), 0.60, 0.30);
    const QVariantMap movedBus1Blocks =
        bus1LayoutController.configuration()
            .value(QStringLiteral("diagramPositions"))
            .toMap();
    const QVariantMap movedGenerator1 =
        movedBus1Blocks.value(QStringLiteral("baseGenerator1")).toMap();
    const QVariantMap movedTransformer14 =
        movedBus1Blocks.value(QStringLiteral("baseTransformer14")).toMap();
    const bool bus1BranchFollows =
        std::abs(movedGenerator1.value(QStringLiteral("x")).toDouble() -
                 originalGenerator1.x() - (0.60 - originalBus1.x())) < 1e-9 &&
        std::abs(movedGenerator1.value(QStringLiteral("y")).toDouble() -
                 originalGenerator1.y() - (0.30 - originalBus1.y())) < 1e-9 &&
        std::abs(movedTransformer14.value(QStringLiteral("x")).toDouble() -
                 originalTransformer14.x() - (0.60 - originalBus1.x()) / 2.0) <
            1e-9 &&
        std::abs(movedTransformer14.value(QStringLiteral("y")).toDouble() -
                 originalTransformer14.y() - (0.30 - originalBus1.y()) / 2.0) <
            1e-9;
    GuiController networkLayoutController;
    networkLayoutController.setTemplateId(QStringLiteral("slack-piline-load"));
    networkLayoutController.autoLayout();
    const QVariantMap genericLayoutConfig =
        networkLayoutController.configuration();
    const QVariantMap genericPositions =
        genericLayoutConfig.value(QStringLiteral("diagramPositions")).toMap();
    const QVariantList genericBuses =
        genericLayoutConfig.value(QStringLiteral("buses")).toList();
    const bool compactGenericLayout =
        genericBuses.size() == 2 && genericPositions.size() >= 3 &&
        genericLayoutConfig.value(QStringLiteral("diagramRoutes"))
                .toMap()
                .size() >= 4;
    networkLayoutController.autoLayout(QStringLiteral("Left to right"));
    const QVariantMap leftToRight = networkLayoutController.configuration();
    networkLayoutController.autoLayout(QStringLiteral("Top to bottom"));
    const QVariantMap topToBottom = networkLayoutController.configuration();
    const bool layoutModesProduceRoutes =
        leftToRight.value(QStringLiteral("diagramRoutes")).toMap().size() >=
            4 &&
        topToBottom.value(QStringLiteral("diagramRoutes")).toMap().size() >=
            4 &&
        leftToRight.value(QStringLiteral("diagramPositions")).toMap().size() >=
            3 &&
        topToBottom.value(QStringLiteral("diagramPositions")).toMap().size() >=
            3;
    GuiController controller;
    controller.setTemplateId(QStringLiteral("slack-piline-load"));
    controller.setMode(QStringLiteral("DP"));
    controller.addBus();
    controller.setConfigurationValue(QStringLiteral("loadActiveKw"), 175.0);
    controller.setComponentValue("load", "load1", "activePowerKw", 275.0);
    controller.setComponentValue("load", "load1", "reactivePowerKvar", 75.0);
    controller.setComponentValue("line", "line1", "resistanceOhm", 0.15);
    controller.setComponentValue("line", "line1", "inductanceH", 0.2);
    controller.setComponentValue("line", "line1", "capacitanceF", 0.2e-6);
    controller.setConfigurationString("plotLine", "line2");
    const QVariantMap genericConfig = controller.configuration();
    const auto genericPf =
        DpsimSimulationAdapter{}.run("PF", "slack-piline-load", genericConfig);
    const auto genericDp =
        DpsimSimulationAdapter{}.run("DP", "slack-piline-load", genericConfig);
    const auto genericEmt =
        DpsimSimulationAdapter{}.run("EMT", "slack-piline-load", genericConfig);
    const QVariantList genericPfPower =
        genericPf.value(QStringLiteral("activePowerMw")).toList();
    const bool genericModesRun =
        genericPfPower.size() == 3 &&
        std::abs(genericPfPower[1].toDouble() + 0.275) < 1e-5 &&
        genericDp.value(QStringLiteral("voltage")).toList().size() > 1 &&
        genericEmt.value(QStringLiteral("voltage")).toList().size() > 1 &&
        genericDp.value(QStringLiteral("plotLineName")).toString() == "line2" &&
        genericEmt.value(QStringLiteral("plotLineName")).toString() == "line2";
    const QUrl fileUrl = QUrl::fromLocalFile(
        temporary.filePath(QStringLiteral("roundtrip.dpsim.json")));
    controller.saveCase(fileUrl);
    const bool saveMarkedProjectClean = !controller.modified();
    controller.removeBus(QStringLiteral("bus3"));
    const bool editMarkedProjectDirty = controller.modified();
    controller.loadCase(fileUrl);
    const bool loadMarkedProjectClean = !controller.modified();
    const QVariantMap config = controller.configuration();
    const bool genericRestored =
        controller.templateId() == QStringLiteral("slack-piline-load") &&
        controller.mode() == QStringLiteral("DP") &&
        config.value(QStringLiteral("buses")).toList().size() == 3 &&
        config.value(QStringLiteral("loadActiveKw")).toDouble() == 175.0 &&
        config.value(QStringLiteral("loads"))
                .toList()[0]
                .toMap()
                .value(QStringLiteral("activePowerKw"))
                .toDouble() == 275.0 &&
        config.value(QStringLiteral("lines"))
                .toList()[0]
                .toMap()
                .value(QStringLiteral("resistanceOhm"))
                .toDouble() == 0.15 &&
        config.value(QStringLiteral("lines"))
                .toList()[0]
                .toMap()
                .value(QStringLiteral("inductanceH"))
                .toDouble() == 0.2 &&
        std::abs(config.value(QStringLiteral("lines"))
                     .toList()[0]
                     .toMap()
                     .value(QStringLiteral("capacitanceF"))
                     .toDouble() -
                 0.2e-6) < 1e-12 &&
        config.value(QStringLiteral("plotLine")).toString() == "line2";
    controller.setTemplateId(QStringLiteral("ieee9-pf"));
    controller.setMode(QStringLiteral("DP"));
    controller.moveBus(QStringLiteral("BUS5"), 0.4, 0.6);
    controller.addLoad(QStringLiteral("BUS5"));
    controller.addLine(QStringLiteral("BUS4"), QStringLiteral("BUS5"));
    controller.addTransformer(QStringLiteral("BUS1"), QStringLiteral("BUS5"));
    const QString addedBus = controller.createComponent("bus", 0.9, 0.84);
    const QString placedLine =
        controller.createComponent("pi-line", 0.72, 0.74);
    const QString placedLoad = controller.createComponent("pq-load", 0.9, 0.66);
    const QString placedTransformer =
        controller.createComponent("transformer", 0.74, 0.62);
    controller.connectComponent("pi-line", placedLine, "BUS9", 0, 2);
    controller.connectComponent("pi-line", placedLine, addedBus, 1, 3);
    controller.connectComponent("pq-load", placedLoad, addedBus, 0);
    controller.connectComponent("transformer", placedTransformer, "BUS2", 0);
    controller.connectComponent("transformer", placedTransformer, addedBus, 1);
    controller.setComponentValue("pi-line", placedLine, "resistanceOhm", 0.2);
    controller.setComponentValue("pi-line", placedLine, "inductanceH", 0.2);
    controller.setComponentValue("pi-line", placedLine, "capacitanceF", 0.2e-6);
    controller.setComponentValue("pq-load", placedLoad, "activePowerW", 20e6);
    controller.setComponentValue("pq-load", placedLoad, "reactivePowerVar",
                                 8e6);
    controller.setComponentValue("transformer", placedTransformer,
                                 "resistanceOhm", 0.3);
    controller.setComponentValue("transformer", placedTransformer,
                                 "inductanceH", 0.12);
    controller.moveComponent("line", "baseLine54", 0.333, 0.456);
    controller.moveComponent("source", "baseGenerator1", 0.18, 0.09);
    controller.setConfigurationString("plotBus", addedBus);
    controller.setConfigurationString("plotLine", "baseLine64");
    const auto ieee9EditedConfig = controller.configuration();
    // The direct adapter path exercises the legacy IEEE9 backend, which does
    // not consume the library-component list. Added canvas components are
    // translated to a network model by GuiController::startSimulation(). Keep
    // this round-trip's backend check scoped to the static IEEE9 backend data.
    QVariantMap ieee9BackendConfig = ieee9EditedConfig;
    ieee9BackendConfig.remove(QStringLiteral("extraBuses"));
    ieee9BackendConfig.remove(QStringLiteral("emt3Components"));
    ieee9BackendConfig.insert(QStringLiteral("plotBus"),
                              QStringLiteral("BUS5"));
    const auto pfResult =
        DpsimSimulationAdapter{}.run("PF", "ieee9-pf", ieee9BackendConfig);
    const auto dpResult =
        DpsimSimulationAdapter{}.run("DP", "ieee9-pf", ieee9BackendConfig);
    const auto emtResult =
        DpsimSimulationAdapter{}.run("EMT", "ieee9-pf", ieee9BackendConfig);
    const bool ieee9ModesRun =
        pfResult.value("voltagePu").toList().size() == 9 &&
        dpResult.value("voltage").toList().size() > 1 &&
        emtResult.value("voltage").toList().size() > 1 &&
        dpResult.value("plotLineName").toString() == "LINE64" &&
        emtResult.value("plotLineName").toString() == "LINE64";
    controller.saveCase(fileUrl);
    controller.removeLoad(QStringLiteral("extraLoad1"));
    controller.removeLine(QStringLiteral("extraLine1"));
    controller.removeTransformer(QStringLiteral("extraTransformer1"));
    controller.removeLoad(QStringLiteral("extraLoad2"));
    controller.removeLine(QStringLiteral("extraLine2"));
    controller.removeTransformer(QStringLiteral("extraTransformer2"));
    controller.removeBus(addedBus);
    controller.moveBus(QStringLiteral("BUS5"), 0.7, 0.8);
    controller.loadCase(fileUrl);
    const auto ieee9Buses = controller.configuration()
                                .value(QStringLiteral("layoutBuses"))
                                .toList();
    double bus5X = -1.0;
    const QVariantMap diagramPositions =
        controller.configuration()
            .value(QStringLiteral("diagramPositions"))
            .toMap();
    const QVariantMap baseLinePosition =
        diagramPositions.value(QStringLiteral("baseLine54")).toMap();
    const double baseLineX =
        baseLinePosition.contains(QStringLiteral("x"))
            ? baseLinePosition.value(QStringLiteral("x")).toDouble()
            : -1.0;
    const QVariantList restoredLines =
        controller.configuration().value(QStringLiteral("extraLines")).toList();
    const QVariantList restoredLoads =
        controller.configuration().value(QStringLiteral("extraLoads")).toList();
    const QVariantList restoredTransformers =
        controller.configuration()
            .value(QStringLiteral("extraTransformers"))
            .toList();
    auto restoredLibraryComponent =
        [&controller](const QString &id) -> QVariantMap {
      for (const QVariant &value : controller.configuration()
                                       .value(QStringLiteral("emt3Components"))
                                       .toList()) {
        const QVariantMap component = value.toMap();
        if (component.value(QStringLiteral("id")).toString() == id)
          return component;
      }
      return {};
    };
    const QVariantMap restoredPlacedLine = restoredLibraryComponent(placedLine);
    const QVariantMap restoredPlacedLoad = restoredLibraryComponent(placedLoad);
    const QVariantMap restoredPlacedTransformer =
        restoredLibraryComponent(placedTransformer);
    const QVariantMap restoredLineParameters =
        restoredPlacedLine.value(QStringLiteral("parameters")).toMap();
    const QVariantMap restoredTransformerParameters =
        restoredPlacedTransformer.value(QStringLiteral("parameters")).toMap();
    for (const QVariant &value : ieee9Buses)
      if (value.toMap().value(QStringLiteral("id")).toString() ==
          QStringLiteral("BUS5"))
        bus5X = value.toMap().value(QStringLiteral("x")).toDouble();
    const bool ieee9Restored =
        controller.templateId() == QStringLiteral("ieee9-pf") &&
        controller.mode() == QStringLiteral("DP") &&
        controller.configuration()
                .value(QStringLiteral("extraLoads"))
                .toList()
                .size() == 1 &&
        controller.configuration()
                .value(QStringLiteral("extraLines"))
                .toList()
                .size() == 1 &&
        controller.configuration()
                .value(QStringLiteral("extraTransformers"))
                .toList()
                .size() == 1 &&
        controller.configuration()
                .value(QStringLiteral("extraBuses"))
                .toList()
                .size() == 1 &&
        controller.configuration()
                .value(QStringLiteral("plotBus"))
                .toString() == QStringLiteral("BUS10") &&
        controller.configuration()
                .value(QStringLiteral("plotLine"))
                .toString() == QStringLiteral("baseLine64") &&
        std::abs(bus5X - 0.4) < 1e-9 && std::abs(baseLineX - 0.333) < 1e-9 &&
        restoredPlacedLine.value(QStringLiteral("connections"))
                .toList()
                .size() == 2 &&
        restoredPlacedLine.value(QStringLiteral("connections"))
                .toList()[0]
                .toString() == QStringLiteral("BUS9") &&
        restoredPlacedLine.value(QStringLiteral("connections"))
                .toList()[1]
                .toString() == addedBus &&
        std::abs(restoredLineParameters.value(QStringLiteral("resistanceOhm"))
                     .toDouble() -
                 0.2) < 1e-9 &&
        std::abs(restoredLineParameters.value(QStringLiteral("inductanceH"))
                     .toDouble() -
                 0.2) < 1e-9 &&
        std::abs(restoredLineParameters.value(QStringLiteral("capacitanceF"))
                     .toDouble() -
                 0.2e-6) < 1e-12 &&
        std::abs(restoredPlacedLoad.value(QStringLiteral("parameters"))
                     .toMap()
                     .value(QStringLiteral("activePowerW"))
                     .toDouble() -
                 20e6) < 1e-6 &&
        std::abs(
            restoredTransformerParameters.value(QStringLiteral("resistanceOhm"))
                .toDouble() -
            0.3) < 1e-9 &&
        std::abs(
            restoredTransformerParameters.value(QStringLiteral("inductanceH"))
                .toDouble() -
            0.12) < 1e-9;
    const bool restored = rendererProducedConnections &&
                          busKeepsGeneratorAligned && bus1BranchFollows &&
                          compactGenericLayout && layoutModesProduceRoutes &&
                          ieee9BlocksSeparated && rendererRoutesStartAtBus &&
                          genericRestored && genericModesRun && ieee9Restored &&
                          ieee9ModesRun && saveMarkedProjectClean &&
                          editMarkedProjectDirty && loadMarkedProjectClean;
    if (!restored)
      QTextStream(stderr)
          << "Layout checks: renderer=" << rendererProducedConnections
          << ", bus2=" << busKeepsGeneratorAligned
          << ", bus1=" << bus1BranchFollows
          << ", compact=" << compactGenericLayout << '\n'
          << "Layout modes routes=" << layoutModesProduceRoutes << '\n'
          << "IEEE9 non-overlap=" << ieee9BlocksSeparated << '\n'
          << "IEEE9 restored=" << ieee9Restored << ", modes=" << ieee9ModesRun
          << ", generic restored=" << genericRestored
          << ", generic modes=" << genericModesRun << '\n'
          << "Renderer route direction=" << rendererRoutesStartAtBus << '\n'
          << "IEEE9 positions="
          << ieee9RendererConfig.value(QStringLiteral("diagramPositions"))
                 .toMap()
                 .size()
          << ", routes="
          << ieee9RendererConfig.value(QStringLiteral("diagramRoutes"))
                 .toMap()
                 .size()
          << '\n'
          << "route endpoints="
          << (reversedGraphRoute.isEmpty()
                  ? QStringLiteral("empty")
                  : QStringLiteral("%1,%2 -> %3,%4")
                        .arg(routePoint(reversedGraphRoute.first()).x())
                        .arg(routePoint(reversedGraphRoute.first()).y())
                        .arg(routePoint(reversedGraphRoute.last()).x())
                        .arg(routePoint(reversedGraphRoute.last()).y()))
          << ", bus4=" << bus4Center.x() << ',' << bus4Center.y()
          << ", line54=" << line54Center.x() << ',' << line54Center.y() << '\n'
          << layoutController.logs().join(QLatin1Char('\n')) << '\n';
    QTextStream(stdout) << "Case file round trip: "
                        << (restored ? "passed" : "failed") << '\n';
    return restored ? EXIT_SUCCESS : EXIT_FAILURE;
  }
  const int runCaseIndex =
      app.arguments().indexOf(QStringLiteral("--run-case"));
  if (runCaseIndex >= 0) {
    if (app.arguments().size() < runCaseIndex + 3) {
      qCritical() << "Usage: dpsim-gui --run-case PF|DP|EMT TEMPLATE_ID";
      return EXIT_FAILURE;
    }
    try {
      const QString mode = app.arguments().at(runCaseIndex + 1);
      const QString templateId = app.arguments().at(runCaseIndex + 2);
      QVariantMap configuration;
      int cancelAfterMs = 0;
      for (int i = runCaseIndex + 3; i + 1 < app.arguments().size(); i += 2) {
        const QString option = app.arguments().at(i);
        if (option == QStringLiteral("--plot-bus")) {
          configuration.insert(QStringLiteral("plotBus"),
                               app.arguments().at(i + 1));
          continue;
        }
        if (option == QStringLiteral("--layout")) {
          configuration.insert(QStringLiteral("_guiTopologyLayout"),
                               app.arguments().at(i + 1));
          continue;
        }
        if (option == QStringLiteral("--add-load-at")) {
          QVariantList loads =
              configuration.value(QStringLiteral("extraLoads")).toList();
          loads.push_back(QVariantMap{
              {"id", QStringLiteral("extraLoad%1").arg(loads.size() + 1)},
              {"bus", app.arguments().at(i + 1)},
              {"activePowerMw", 10.0},
              {"reactivePowerMvar", 5.0}});
          configuration.insert(QStringLiteral("extraLoads"), loads);
          continue;
        }
        if (option == QStringLiteral("--add-bus")) {
          const QString busId = app.arguments().at(i + 1).toUpper();
          QVariantList buses =
              configuration.value(QStringLiteral("extraBuses")).toList();
          const QString expected =
              QStringLiteral("BUS%1").arg(10 + buses.size());
          if (busId != expected)
            throw std::invalid_argument("IEEE9 added buses must be numbered "
                                        "BUS10 and upward in order.");
          buses.push_back(QVariantMap{{"id", busId}, {"baseVoltageKv", 230.0}});
          configuration.insert(QStringLiteral("extraBuses"), buses);
          continue;
        }
        if (option == QStringLiteral("--add-line")) {
          const QStringList buses =
              app.arguments().at(i + 1).split(QLatin1Char(','));
          if (buses.size() != 2)
            throw std::invalid_argument(
                "--add-line requires BUS4,BUS5 style endpoints.");
          QVariantList lines =
              configuration.value(QStringLiteral("extraLines")).toList();
          lines.push_back(QVariantMap{
              {"id", QStringLiteral("extraLine%1").arg(lines.size() + 1)},
              {"from", buses[0]},
              {"to", buses[1]}});
          configuration.insert(QStringLiteral("extraLines"), lines);
          continue;
        }
        if (option == QStringLiteral("--add-transformer")) {
          const QStringList buses =
              app.arguments().at(i + 1).split(QLatin1Char(','));
          if (buses.size() != 2)
            throw std::invalid_argument(
                "--add-transformer requires BUS1,BUS5 style endpoints.");
          QVariantList transformers =
              configuration.value(QStringLiteral("extraTransformers")).toList();
          transformers.push_back(
              QVariantMap{{"id", QStringLiteral("extraTransformer%1")
                                     .arg(transformers.size() + 1)},
                          {"from", buses[0]},
                          {"to", buses[1]}});
          configuration.insert(QStringLiteral("extraTransformers"),
                               transformers);
          continue;
        }
        bool ok = false;
        const double value = app.arguments().at(i + 1).toDouble(&ok);
        if (!ok)
          throw std::invalid_argument("Case parameter values must be numeric.");
        if (option == QStringLiteral("--voltage-kv"))
          configuration.insert(QStringLiteral("sourceVoltageKv"), value);
        else if (option == QStringLiteral("--load-kw"))
          configuration.insert(QStringLiteral("loadActiveKw"), value);
        else if (option == QStringLiteral("--load-kvar"))
          configuration.insert(QStringLiteral("loadReactiveKvar"), value);
        else if (option == QStringLiteral("--line-resistance"))
          configuration.insert(QStringLiteral("lineResistance"), value);
        else if (option == QStringLiteral("--line-count"))
          configuration.insert(QStringLiteral("lineCount"), value);
        else if (option == QStringLiteral("--load-count"))
          configuration.insert(QStringLiteral("loadCount"), value);
        else if (option == QStringLiteral("--bus-count"))
          configuration.insert(QStringLiteral("busCount"), value);
        else if (option == QStringLiteral("--cancel-after-ms"))
          cancelAfterMs = static_cast<int>(value);
        else
          throw std::invalid_argument("Unknown case parameter option.");
      }
      auto stopRequested = std::make_shared<std::atomic_bool>(false);
      std::thread cancelThread;
      if (cancelAfterMs > 0)
        cancelThread = std::thread([stopRequested, cancelAfterMs]() {
          std::this_thread::sleep_for(std::chrono::milliseconds(cancelAfterMs));
          stopRequested->store(true);
        });
      QVariantMap results;
      try {
        results = DpsimSimulationAdapter{}.run(mode, templateId, configuration,
                                               stopRequested);
      } catch (...) {
        if (cancelThread.joinable())
          cancelThread.join();
        throw;
      }
      if (cancelThread.joinable())
        cancelThread.join();
      QTextStream output(stdout);
      output << "Mode: " << mode << "\nCase: "
             << results.value(QStringLiteral("caseName")).toString() << '\n';
      if (results.value(QStringLiteral("executionKind")).toString() ==
          QStringLiteral("standalone-cxx")) {
        const QVariantList genericTime =
            results.value(QStringLiteral("time")).toList();
        const QVariantList genericSeries =
            results.value(QStringLiteral("plotSeries")).toList();
        output << "Execution: standalone C++ example as authored\n"
               << "Logged samples: " << genericTime.size() << "\n"
               << "Plotted signals: " << genericSeries.size() << "\n"
               << "Topology SVG: "
               << (results.contains(QStringLiteral("topologySvgPath"))
                       ? QStringLiteral("available")
                       : QStringLiteral("not exported"))
               << '\n';
        for (const QVariant &seriesValue : genericSeries) {
          const QVariantMap series = seriesValue.toMap();
          output << "  " << series.value(QStringLiteral("name")).toString()
                 << " (" << series.value(QStringLiteral("unit")).toString()
                 << ")\n";
        }
        output << results.value(QStringLiteral("externalLog")).toString();
        return EXIT_SUCCESS;
      }
      if (results.contains(QStringLiteral("plotBusName")))
        output << "Plot bus: "
               << results.value(QStringLiteral("plotBusName")).toString()
               << '\n';
      if (results.contains(QStringLiteral("time"))) {
        const QVariantList time =
            results.value(QStringLiteral("time")).toList();
        output << "Samples: " << time.size()
               << "\nTime range: " << time.first().toDouble() << " to "
               << time.last().toDouble() << " s\n";
        output << "Stopped early: "
               << (results.value(QStringLiteral("cancelled")).toBool() ? "yes"
                                                                       : "no")
               << '\n';
        const QVariantList voltage =
            results.value(QStringLiteral("voltage")).toList();
        output << "Voltage samples: " << voltage.size() << " ("
               << voltage.first().toDouble() << " to "
               << voltage.last().toDouble() << " V)\n";
      } else {
        const QVariantList voltage =
            results.value(QStringLiteral("voltagePu")).toList();
        const QVariantList active =
            results.value(QStringLiteral("activePowerMw")).toList();
        const QVariantList reactive =
            results.value(QStringLiteral("reactivePowerMvar")).toList();
        output << "Bus\tVoltage (pu)\tP injection (MW)\tQ injection (Mvar)\n";
        for (qsizetype i = 0; i < voltage.size(); ++i)
          output << "Bus " << i + 1 << '\t' << voltage[i].toDouble() << '\t'
                 << active[i].toDouble() << '\t' << reactive[i].toDouble()
                 << '\n';
      }
      return EXIT_SUCCESS;
    } catch (const std::exception &error) {
      qCritical().noquote() << "DPsim case failed:" << error.what();
      return EXIT_FAILURE;
    }
  }

  GuiOutputRetentionResult retainedOutput;
  if (!automatedLaunch) {
    retainedOutput = GuiOutputRetention::prune(
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
  }
  GuiController controller;
  if (retainedOutput.removedFiles > 0 ||
      retainedOutput.removedDirectories > 0) {
    controller.appendLog(
        QStringLiteral(
            "Freed %1 MiB by removing old generated simulation files; "
            "the latest runs and saved plot history were kept.")
            .arg(static_cast<double>(retainedOutput.removedBytes) /
                     (1024.0 * 1024.0),
                 0, 'f', 1));
  }
  if (app.arguments().contains(QStringLiteral("--verify-canvas-settings"))) {
    const double originalFontScale = controller.canvasFontScale();
    const double originalBlockScale = controller.blockSizeScale();
    const QString originalSymbolStyle = controller.symbolStyle();
    controller.setCanvasFontScale(1.23);
    controller.setBlockSizeScale(1.31);
    controller.setSymbolStyle(QStringLiteral("IEEE"));
    GuiController reloadedController;
    const bool settingsPersisted =
        std::abs(reloadedController.canvasFontScale() - 1.23) < 1e-9 &&
        std::abs(reloadedController.blockSizeScale() - 1.31) < 1e-9 &&
        reloadedController.symbolStyle() == QStringLiteral("IEC");
    const bool scalesClamped = [&controller]() {
      controller.setCanvasFontScale(3.0);
      controller.setBlockSizeScale(0.1);
      return std::abs(controller.canvasFontScale() - 1.5) < 1e-9 &&
             std::abs(controller.blockSizeScale() - 0.75) < 1e-9;
    }();
    controller.setCanvasFontScale(originalFontScale);
    controller.setBlockSizeScale(originalBlockScale);
    controller.setSymbolStyle(originalSymbolStyle);
    QTextStream(stdout) << "Canvas display settings persistence and range: "
                        << (settingsPersisted && scalesClamped ? "passed"
                                                               : "failed")
                        << '\n';
    return settingsPersisted && scalesClamped ? EXIT_SUCCESS : EXIT_FAILURE;
  }
  const int openExampleIndex =
      app.arguments().indexOf(QStringLiteral("--open-cxx-example"));
  if (openExampleIndex >= 0 && app.arguments().size() > openExampleIndex + 1)
    controller.setTemplateId(app.arguments().at(openExampleIndex + 1));
  const int openBenchmarkIndex =
      app.arguments().indexOf(QStringLiteral("--open-benchmark"));
  if (openBenchmarkIndex >= 0 &&
      app.arguments().size() > openBenchmarkIndex + 1)
    controller.setTemplateId(app.arguments().at(openBenchmarkIndex + 1));
  QQmlApplicationEngine engine;
  engine.addImageProvider(QStringLiteral("dpsim-symbols"),
                          new SvgSymbolImageProvider());
  engine.rootContext()->setContextProperty(QStringLiteral("guiController"),
                                           &controller);
  QObject::connect(
      &engine, &QQmlApplicationEngine::objectCreated, &app,
      [&app](QObject *object, const QUrl &) {
        if (!object)
          QCoreApplication::exit(EXIT_FAILURE);
      },
      Qt::QueuedConnection);
  QObject::connect(&engine, &QQmlApplicationEngine::warnings, &app,
                   [](const QList<QQmlError> &warnings) {
                     for (const QQmlError &warning : warnings)
                       qWarning().noquote() << warning.toString();
                   });
  engine.loadFromModule("DPsim.Gui", "Main");
  if (engine.rootObjects().isEmpty())
    return EXIT_FAILURE;
  if (app.arguments().contains(QStringLiteral("--verify-cim-canvas"))) {
    try {
      const bool expectIncompleteProfileGuidance = app.arguments().contains(
          QStringLiteral("--expect-incomplete-cim-guidance"));
      struct SymbolStyleRestore {
        GuiController &controller;
        QString original;
        ~SymbolStyleRestore() { controller.setSymbolStyle(original); }
      } restoreSymbolStyle{controller, controller.symbolStyle()};
      controller.setSymbolStyle(QStringLiteral("IEC"));
      const int flagIndex =
          app.arguments().indexOf(QStringLiteral("--verify-cim-canvas"));
      QVariantList files;
      for (int i = flagIndex + 1; i < app.arguments().size(); ++i) {
        if (app.arguments()[i].startsWith(QLatin1Char('-')))
          break;
        files.push_back(QUrl::fromLocalFile(app.arguments()[i]));
      }
      if (files.isEmpty())
        throw std::runtime_error(
            "Pass the real CIM/CGMES profile XML files to this canvas check.");
      controller.importCimFiles(files);
      if (!controller.errorTitle().isEmpty())
        throw std::runtime_error(controller.errorDetails().toStdString());
      QCoreApplication::processEvents();

      QObject *root = engine.rootObjects().first();
      const auto invokeRoot = [root](const char *method) {
        QVariant value;
        if (!QMetaObject::invokeMethod(root, method,
                                       Q_RETURN_ARG(QVariant, value)))
          throw std::runtime_error(
              (std::string("Could not read canvas ") + method + ".").c_str());
        return value;
      };
      const QVariantList buses = invokeRoot("diagramBuses").toList();
      const QVariantList blocks = invokeRoot("componentBlocks").toList();
      if (!invokeRoot("largeNetworkView").toBool())
        throw std::runtime_error("The imported CIM network did not activate "
                                 "the large-network canvas.");
      const QVariantMap configuration = controller.configuration();
      QObject *canvas =
          root->findChild<QObject *>(QStringLiteral("networkCanvas"));
      const QVariantList modelBuses =
          configuration.value(QStringLiteral("buses")).toList();
      const QVariantList lines =
          configuration.value(QStringLiteral("lines")).toList();
      const QVariantList transformers =
          configuration.value(QStringLiteral("transformers")).toList();
      const QVariantList loads =
          configuration.value(QStringLiteral("loads")).toList();
      const QVariantList generators =
          configuration.value(QStringLiteral("generators")).toList();
      const qsizetype slackSource =
          configuration.value(QStringLiteral("sourceBus")).toString().isEmpty()
              ? 0
              : 1;
      const qsizetype expectedBlocks = lines.size() + transformers.size() +
                                       loads.size() + generators.size() +
                                       slackSource;
      if (!canvas ||
          canvas->property("overviewBusCount").toInt() != modelBuses.size() ||
          canvas->property("overviewComponentCount").toInt() !=
              expectedBlocks ||
          buses.size() != modelBuses.size() || blocks.size() != expectedBlocks)
        throw std::runtime_error(
            QStringLiteral(
                "CIM canvas mapping counts differ (canvas buses/components "
                "%1/%2, QML buses %3/%4, blocks %5/%6).")
                .arg(canvas ? canvas->property("overviewBusCount").toInt() : -1)
                .arg(canvas ? canvas->property("overviewComponentCount").toInt()
                            : -1)
                .arg(buses.size())
                .arg(modelBuses.size())
                .arg(blocks.size())
                .arg(expectedBlocks)
                .toStdString());

      QSet<QString> busIds;
      for (const QVariant &busValue : buses) {
        const QVariantMap bus = busValue.toMap();
        const QString id = bus.value(QStringLiteral("id")).toString();
        if (id.isEmpty() || busIds.contains(id))
          throw std::runtime_error(
              "The CIM canvas contains a missing or duplicate bus identifier.");
        busIds.insert(id);
      }
      QSet<QString> blockIds;
      QMap<QString, int> artworkCounts;
      int mappedGenerators = 0;
      for (const QVariant &blockValue : blocks) {
        const QVariantMap block = blockValue.toMap();
        const QString id = block.value(QStringLiteral("id")).toString();
        const QString kind = block.value(QStringLiteral("kind")).toString();
        const QString symbolKind =
            block.value(QStringLiteral("symbolKind")).toString();
        const QString title = block.value(QStringLiteral("title")).toString();
        if (id.isEmpty() || blockIds.contains(id))
          throw std::runtime_error("The CIM canvas contains a missing or "
                                   "duplicate component identifier.");
        blockIds.insert(id);
        if (symbolKind == QStringLiteral("generator") ||
            kind.contains(QStringLiteral("generator"), Qt::CaseInsensitive) ||
            title.contains(QStringLiteral("generator"), Qt::CaseInsensitive))
          ++mappedGenerators;
        if (!block.value(QStringLiteral("bus")).toString().isEmpty() &&
            !busIds.contains(block.value(QStringLiteral("bus")).toString()))
          throw std::runtime_error(("CIM canvas device " + id.toStdString() +
                                    " references an unknown bus.")
                                       .c_str());
        for (const QString &terminal :
             {block.value(QStringLiteral("from")).toString(),
              block.value(QStringLiteral("to")).toString()})
          if (!terminal.isEmpty() && !busIds.contains(terminal))
            throw std::runtime_error(("CIM canvas branch " + id.toStdString() +
                                      " references an unknown terminal bus.")
                                         .c_str());
        QVariant symbol;
        if (!QMetaObject::invokeMethod(root, "componentArtworkName",
                                       Q_RETURN_ARG(QVariant, symbol),
                                       Q_ARG(QVariant, QVariant(kind)),
                                       Q_ARG(QVariant, QVariant(title)),
                                       Q_ARG(QVariant, QVariant(symbolKind))) ||
            symbol.toString().isEmpty())
          throw std::runtime_error(("CIM canvas component " + id.toStdString() +
                                    " has no IEC artwork for kind " +
                                    kind.toStdString() + ".")
                                       .c_str());
        artworkCounts.insert(symbol.toString(),
                             artworkCounts.value(symbol.toString()) + 1);
      }
      if (mappedGenerators != generators.size())
        throw std::runtime_error(
            "Imported generators must use generator artwork even when their "
            "CIM names are generic.");
      for (const QString &requiredArtwork :
           {QStringLiteral("line"), QStringLiteral("transformer"),
            QStringLiteral("load"), QStringLiteral("generator")})
        if (artworkCounts.value(requiredArtwork) == 0)
          throw std::runtime_error(("The imported CIM canvas is missing " +
                                    requiredArtwork.toStdString() + " artwork.")
                                       .c_str());

      QEventLoop runLoop;
      QObject::connect(&controller, &GuiController::runningChanged, &runLoop,
                       [&controller, &runLoop]() {
                         if (!controller.running())
                           runLoop.quit();
                       });
      QTimer::singleShot(120000, &runLoop, &QEventLoop::quit);
      controller.runSimulation();
      if (controller.running())
        runLoop.exec();
      if (expectIncompleteProfileGuidance) {
        const bool usefulHint =
            !controller.running() && !controller.errorTitle().isEmpty() &&
            controller.errorDetails().contains(QStringLiteral("Transformer"),
                                               Qt::CaseInsensitive) &&
            controller.errorGuidance().contains(
                QStringLiteral("boundary/common-data"), Qt::CaseInsensitive);
        if (!usefulHint)
          throw std::runtime_error("Incomplete CIM profiles did not produce an "
                                   "actionable boundary-profile hint.");
        QTextStream(stdout) << "Partial CIM import: transformer mismatch "
                               "reports boundary/common-data guidance\n";
        return EXIT_SUCCESS;
      }
      const QVariantList voltagePu =
          controller.results().value(QStringLiteral("voltagePu")).toList();
      bool finiteVoltages = voltagePu.size() == buses.size();
      for (const QVariant &voltage : voltagePu)
        finiteVoltages = finiteVoltages && std::isfinite(voltage.toDouble());
      if (controller.running() || !controller.errorTitle().isEmpty() ||
          !finiteVoltages)
        throw std::runtime_error(controller.errorDetails().isEmpty()
                                     ? "The imported CIM canvas did not "
                                       "produce one finite PF voltage per bus."
                                     : controller.errorDetails().toStdString());
      QTextStream(stdout) << "Real CIM canvas: " << buses.size() << " buses, "
                          << blocks.size() << " equipment blocks, "
                          << mappedGenerators
                          << " generator symbols; PF produced "
                          << voltagePu.size() << " finite bus voltages.\n";
      return EXIT_SUCCESS;
    } catch (const std::exception &error) {
      std::cerr << "CIM canvas verification failed: " << error.what() << '\n';
      return EXIT_FAILURE;
    }
  }
  if (app.arguments().contains(QStringLiteral("--verify-layout-menus"))) {
    QObject *root = engine.rootObjects().first();
    const QStringList expectedObjects{
        QStringLiteral("viewMenuButton"),
        QStringLiteral("viewMenu"),
        QStringLiteral("viewLayoutMenu"),
        QStringLiteral("viewLayoutQuadratic"),
        QStringLiteral("viewLayoutLeftToRight"),
        QStringLiteral("viewLayoutTopToBottom"),
        QStringLiteral("canvasContextMenu"),
        QStringLiteral("canvasAddComponentAction"),
        QStringLiteral("canvasLayoutMenu"),
        QStringLiteral("canvasLayoutQuadratic"),
        QStringLiteral("canvasLayoutLeftToRight"),
        QStringLiteral("canvasLayoutTopToBottom")};
    for (const QString &objectName : expectedObjects)
      if (!root->findChild<QObject *>(objectName))
        throw std::runtime_error(
            ("Missing layout menu item " + objectName.toStdString()).c_str());
    QTextStream(stdout) << "View and canvas menus expose all three layouts: "
                           "passed\n";
    return EXIT_SUCCESS;
  }
  if (app.arguments().contains(QStringLiteral("--verify-symbol-assets"))) {
    QObject *root = engine.rootObjects().first();
    controller.setSymbolStyle(QStringLiteral("IEC"));
    const auto waitForLayout = [&controller]() {
      if (!controller.layouting())
        return;
      QEventLoop layoutLoop;
      QObject::connect(&controller, &GuiController::layoutingChanged,
                       &layoutLoop, [&controller, &layoutLoop]() {
                         if (!controller.layouting())
                           layoutLoop.quit();
                       });
      QTimer::singleShot(30000, &layoutLoop, &QEventLoop::quit);
      layoutLoop.exec();
      if (controller.layouting())
        throw std::runtime_error("Timed out waiting for canvas auto-layout.");
      QCoreApplication::processEvents();
    };
    controller.setTemplateId(QStringLiteral("ieee39"));
    QCoreApplication::processEvents();
    waitForLayout();
    QVariant largeGlyphScale;
    QVariant largeView;
    if (!QMetaObject::invokeMethod(root, "canvasGlyphScale",
                                   Q_RETURN_ARG(QVariant, largeGlyphScale)) ||
        !QMetaObject::invokeMethod(root, "largeNetworkView",
                                   Q_RETURN_ARG(QVariant, largeView)) ||
        !largeView.toBool() || largeGlyphScale.toDouble() < 1.5)
      throw std::runtime_error("Large-network IEC symbols must retain readable "
                               "screen size at the overview zoom.");
#ifdef DPSIM_GUI_ENABLE_QML_TESTS
    // Inspect the actual QML Image instances used by the visible canvas, not
    // only direct SVG-provider output. This catches broken image URLs and tint
    // queries that would otherwise make the canvas show black dashes or blanks.
    int qmlSymbolImages = 0;
    int qmlSymbolImageErrors = 0;
    auto *window = qobject_cast<QQuickWindow *>(root);
    std::function<void(QQuickItem *)> inspectVisualTree;
    inspectVisualTree = [&](QQuickItem *item) {
      if (!item)
        return;
      const QString source = item->property("source").toUrl().toString();
      if (source.startsWith(QStringLiteral("image://dpsim-symbols/"))) {
        ++qmlSymbolImages;
        if (item->property("status").toInt() != 1 ||
            !source.contains(QStringLiteral("?tint=%23")))
          ++qmlSymbolImageErrors;
      }
      for (QQuickItem *child : item->childItems())
        inspectVisualTree(child);
    };
    inspectVisualTree(window ? window->contentItem() : nullptr);
    if (qmlSymbolImages < 30 || qmlSymbolImageErrors != 0)
      throw std::runtime_error(
          QStringLiteral(
              "Live canvas QML loaded %1 SVG images with %2 missing, "
              "untinted, or failed images.")
              .arg(qmlSymbolImages)
              .arg(qmlSymbolImageErrors)
              .toStdString());
    const QImage canvasCapture = window ? window->grabWindow() : QImage{};
    if (!window || canvasCapture.isNull() ||
        !canvasCapture.save(
            QDir(QDir::tempPath())
                .filePath(QStringLiteral("dpsim-symbol-verification.png"))))
      throw std::runtime_error(
          "Could not capture the live QML canvas for symbol inspection.");
    QTextStream(stdout) << "Live QML rendered " << qmlSymbolImages
                        << " tinted SVG images; canvas capture saved for "
                           "visual inspection.\n";
#endif
    const QVariantMap expectedSymbols{
        {QStringLiteral("PiLine"), QStringLiteral("line")},
        {QStringLiteral("emt-ph3-pi-line"), QStringLiteral("line")},
        {QStringLiteral("emt-ph3-resistor"), QStringLiteral("resistor")},
        {QStringLiteral("emt-ph3-capacitor"), QStringLiteral("capacitor")},
        {QStringLiteral("emt-ph3-inductor"), QStringLiteral("inductor")},
        {QStringLiteral("piecewise-linear-inductor"),
         QStringLiteral("inductor")},
        {QStringLiteral("emt-ph3-transformer"), QStringLiteral("transformer")},
        {QStringLiteral("network-injection"), QStringLiteral("source")},
        {QStringLiteral("controlled-current-source"), QStringLiteral("source")},
        {QStringLiteral("ssn-induction-motor"), QStringLiteral("motor")},
        {QStringLiteral("synchronous-generator"), QStringLiteral("generator")},
        {QStringLiteral("emt-ph3-pq-load"), QStringLiteral("load")},
        {QStringLiteral("gfm-inverter"), QStringLiteral("converter")},
        {QStringLiteral("unrecognized-component-kind"), QString{}}};
    for (auto it = expectedSymbols.cbegin(); it != expectedSymbols.cend();
         ++it) {
      QVariant result;
      const bool invoked = QMetaObject::invokeMethod(
          root, "componentSymbolName", Q_RETURN_ARG(QVariant, result),
          Q_ARG(QVariant, QVariant(it.key())),
          Q_ARG(QVariant, QVariant(QString{})));
      if (!invoked || result.toString() != it.value().toString())
        throw std::runtime_error(("Wrong SVG for " + it.key().toStdString() +
                                  ": expected " +
                                  it.value().toString().toStdString() +
                                  ", got " + result.toString().toStdString())
                                     .c_str());
    }
    QVariant linearArtwork;
    if (!QMetaObject::invokeMethod(
            root, "componentSymbolName", Q_RETURN_ARG(QVariant, linearArtwork),
            Q_ARG(QVariant, QVariant(QStringLiteral("linear-control"))),
            Q_ARG(QVariant, QVariant(QStringLiteral("Linear control")))) ||
        !linearArtwork.toString().isEmpty())
      throw std::runtime_error(
          "A component with 'linear' in its name must not be drawn as a line.");
    const QList<QVariantList> kindFirstSymbolCases{
        {QStringLiteral("line"), QStringLiteral("Generator line monitor"),
         QStringLiteral("line")},
        {QStringLiteral("transformer"), QStringLiteral("Line 12"),
         QStringLiteral("transformer")},
        {QStringLiteral("load"), QStringLiteral("Synchronous generator"),
         QStringLiteral("load")},
        {QStringLiteral("source"), QStringLiteral("Generator"),
         QStringLiteral("generator")}};
    for (const QVariantList &testCase : kindFirstSymbolCases) {
      QVariant actualArtwork;
      if (!QMetaObject::invokeMethod(root, "componentSymbolName",
                                     Q_RETURN_ARG(QVariant, actualArtwork),
                                     Q_ARG(QVariant, testCase[0]),
                                     Q_ARG(QVariant, testCase[1])) ||
          actualArtwork.toString() != testCase[2].toString())
        throw std::runtime_error(
            ("Component kind " + testCase[0].toString().toStdString() +
             " must use " + testCase[2].toString().toStdString() +
             " artwork regardless of its display name.")
                .c_str());
    }
    QVariant cimGeneratorArtwork;
    if (!QMetaObject::invokeMethod(
            root, "componentArtworkName",
            Q_RETURN_ARG(QVariant, cimGeneratorArtwork),
            Q_ARG(QVariant, QVariant(QStringLiteral("source"))),
            Q_ARG(QVariant, QVariant(QStringLiteral("Machine 1"))),
            Q_ARG(QVariant, QVariant(QStringLiteral("generator")))) ||
        cimGeneratorArtwork.toString() != QStringLiteral("generator"))
      throw std::runtime_error(
          "A CIM generator hint must select the generator artwork.");
    QVariant conflictingArtworkHint;
    if (!QMetaObject::invokeMethod(
            root, "componentArtworkName",
            Q_RETURN_ARG(QVariant, conflictingArtworkHint),
            Q_ARG(QVariant, QVariant(QStringLiteral("transformer"))),
            Q_ARG(QVariant, QVariant(QStringLiteral("Line 12"))),
            Q_ARG(QVariant, QVariant(QStringLiteral("line")))) ||
        conflictingArtworkHint.toString() != QStringLiteral("transformer"))
      throw std::runtime_error(
          "An artwork hint must not replace a recognized component model.");
    QVariant generatorSymbol;
    if (!QMetaObject::invokeMethod(
            root, "componentSymbolName",
            Q_RETURN_ARG(QVariant, generatorSymbol),
            Q_ARG(QVariant, QVariant(QStringLiteral("source"))),
            Q_ARG(QVariant, QVariant(QStringLiteral("Generator")))) ||
        generatorSymbol.toString() != QStringLiteral("generator"))
      throw std::runtime_error(
          "Benchmark generator blocks must use the generator SVG, not the "
          "generic source artwork.");
    QSet<QString> paletteSymbols;
    for (const QVariant &entry : controller.emt3Components()) {
      const QVariantMap descriptor = entry.toMap();
      const QString kind = descriptor.value(QStringLiteral("kind")).toString();
      const QString title =
          descriptor.value(QStringLiteral("title")).toString();
      const QString group =
          descriptor.value(QStringLiteral("group")).toString();
      QVariant symbolValue;
      if (!QMetaObject::invokeMethod(
              root, "componentSymbolName", Q_RETURN_ARG(QVariant, symbolValue),
              Q_ARG(QVariant, kind), Q_ARG(QVariant, title)) ||
          symbolValue.toString().isEmpty())
        throw std::runtime_error(("The EMT palette component " +
                                  kind.toStdString() +
                                  " has no component-specific SVG artwork.")
                                     .c_str());
      const QString normalizedKind = kind.toLower();
      QString expectedSymbol;
      if (group == QStringLiteral("Sources"))
        expectedSymbol = QStringLiteral("source");
      else if (group == QStringLiteral("Generators"))
        expectedSymbol = QStringLiteral("generator");
      else if (group == QStringLiteral("Passives"))
        expectedSymbol = normalizedKind.contains(QStringLiteral("capacitor")) ||
                                 normalizedKind == QStringLiteral("shunt")
                             ? QStringLiteral("capacitor")
                         : normalizedKind.contains(QStringLiteral("inductor"))
                             ? QStringLiteral("inductor")
                             : QStringLiteral("resistor");
      else if (group == QStringLiteral("Loads"))
        expectedSymbol = QStringLiteral("load");
      else if (group == QStringLiteral("Lines"))
        expectedSymbol = QStringLiteral("line");
      else if (group == QStringLiteral("Switches"))
        expectedSymbol = QStringLiteral("switch");
      else if (group == QStringLiteral("Transformers"))
        expectedSymbol = QStringLiteral("transformer");
      else if (group == QStringLiteral("Converters"))
        expectedSymbol = QStringLiteral("converter");
      else if (group == QStringLiteral("SSN")) {
        expectedSymbol =
            normalizedKind.contains(QStringLiteral("generator"))
                ? QStringLiteral("generator")
            : normalizedKind.contains(QStringLiteral("motor"))
                ? QStringLiteral("motor")
            : normalizedKind.contains(QStringLiteral("transformer"))
                ? QStringLiteral("transformer")
            : normalizedKind.contains(QStringLiteral("line"))
                ? QStringLiteral("line")
            : normalizedKind.contains(QStringLiteral("capacitor"))
                ? QStringLiteral("capacitor")
            : normalizedKind.contains(QStringLiteral("inductor"))
                ? QStringLiteral("inductor")
            : normalizedKind.contains(QStringLiteral("load")) ||
                    normalizedKind.contains(QStringLiteral("impedance"))
                ? QStringLiteral("load")
            : normalizedKind.contains(QStringLiteral("rlc"))
                ? QStringLiteral("resistor")
                : QStringLiteral("converter");
      }
      if (symbolValue.toString() != expectedSymbol)
        throw std::runtime_error(
            ("The EMT palette component " + kind.toStdString() + " (" +
             title.toStdString() + ") must use " +
             expectedSymbol.toStdString() + " artwork, but resolves to " +
             symbolValue.toString().toStdString() + ".")
                .c_str());
      paletteSymbols.insert(symbolValue.toString());
    }
    QTextStream(stdout) << controller.emt3Components().size()
                        << " EMT palette components map across "
                        << paletteSymbols.size()
                        << " semantic SVG artwork types\n";
    // Exercise the symbols using the actual benchmark component blocks too.
    // This catches regressions where the component palette is correctly
    // mapped, but benchmark topology blocks all arrive with the same kind.
    const QStringList benchmarkIds{QStringLiteral("ieee9-pf"),
                                   QStringLiteral("ieee39"),
                                   QStringLiteral("ieee118")};
    for (const QString &benchmarkId : benchmarkIds) {
      controller.setTemplateId(benchmarkId);
      QCoreApplication::processEvents();
      waitForLayout();
      QVariant blocksValue;
      if (!QMetaObject::invokeMethod(root, "componentBlocks",
                                     Q_RETURN_ARG(QVariant, blocksValue)))
        throw std::runtime_error(
            "Could not read benchmark canvas component blocks.");
      const QVariantList blocks = blocksValue.toList();
      QSet<QString> resolvedSymbols;
      QMap<QString, int> symbolsByKind;
      for (const QVariant &blockValue : blocks) {
        const QVariantMap block = blockValue.toMap();
        const QString kind = block.value(QStringLiteral("kind")).toString();
        const QString title = block.value(QStringLiteral("title")).toString();
        const QString symbolKind =
            block.value(QStringLiteral("symbolKind")).toString();
        if (symbolKind.isEmpty())
          throw std::runtime_error(
              (benchmarkId.toStdString() + " component " +
               block.value(QStringLiteral("id")).toString().toStdString() +
               " is missing its explicit artwork kind.")
                  .c_str());
        QVariant symbolValue;
        if (!QMetaObject::invokeMethod(root, "componentArtworkName",
                                       Q_RETURN_ARG(QVariant, symbolValue),
                                       Q_ARG(QVariant, QVariant(kind)),
                                       Q_ARG(QVariant, QVariant(title)),
                                       Q_ARG(QVariant, QVariant(symbolKind))))
          throw std::runtime_error(
              ("Could not resolve canvas symbol for " + kind.toStdString())
                  .c_str());
        resolvedSymbols.insert(symbolValue.toString());
        symbolsByKind.insert(kind, symbolsByKind.value(kind) + 1);
        if (symbolValue.toString().isEmpty())
          throw std::runtime_error(
              (benchmarkId.toStdString() + " component " + kind.toStdString() +
               " (" + title.toStdString() + ") has no matching artwork.")
                  .c_str());
        if (symbolValue.toString() != symbolKind)
          throw std::runtime_error((benchmarkId.toStdString() + " component " +
                                    kind.toStdString() + " must render as " +
                                    symbolKind.toStdString() +
                                    " artwork, but resolves to " +
                                    symbolValue.toString().toStdString() + ".")
                                       .c_str());
      }
      if (resolvedSymbols.contains(QStringLiteral("line")) &&
          resolvedSymbols.size() == 1)
        throw std::runtime_error(
            (benchmarkId.toStdString() +
             " maps every component block to the line SVG.")
                .c_str());
      for (const QString &requiredKind :
           {QStringLiteral("line"), QStringLiteral("load"),
            QStringLiteral("transformer"), QStringLiteral("source")})
        if (symbolsByKind.value(requiredKind) == 0)
          throw std::runtime_error((benchmarkId.toStdString() + " is missing " +
                                    requiredKind.toStdString() +
                                    " blocks for symbol verification.")
                                       .c_str());
      QTextStream(stdout) << benchmarkId << ": " << blocks.size()
                          << " component blocks use "
                          << resolvedSymbols.values().join(QStringLiteral(", "))
                          << " SVG types\n";
    }
    const QStringList svgAssets{
        QStringLiteral("bus"),       QStringLiteral("capacitor"),
        QStringLiteral("converter"), QStringLiteral("generator"),
        QStringLiteral("inductor"),  QStringLiteral("line"),
        QStringLiteral("load"),      QStringLiteral("motor"),
        QStringLiteral("resistor"),  QStringLiteral("source"),
        QStringLiteral("switch"),    QStringLiteral("transformer")};
    SvgSymbolImageProvider tintedSymbols;
    const QString tintQuery = QStringLiteral("?tint=%23087e70");
    const QImage smallPaletteSymbol = tintedSymbols.requestImage(
        QStringLiteral("generator") + tintQuery, nullptr, QSize(16, 16));
    const QImage canvasGeneratorSymbol = tintedSymbols.requestImage(
        QStringLiteral("generator") + tintQuery, nullptr, QSize(176, 120));
    if (smallPaletteSymbol.isNull() || canvasGeneratorSymbol.isNull() ||
        canvasGeneratorSymbol.width() <= smallPaletteSymbol.width() * 4 ||
        canvasGeneratorSymbol.height() <= smallPaletteSymbol.height() * 4)
      throw std::runtime_error(
          "Canvas IEC symbols must be rasterized at canvas resolution, not "
          "reused from the small palette icon cache.");
    QSet<QByteArray> distinctArtwork;
    for (const QString &asset : svgAssets) {
      const QString assetPath =
          QStringLiteral(":/qt/qml/DPsim/Gui/data/symbols/%1.svg").arg(asset);
      if (!QFileInfo::exists(assetPath))
        throw std::runtime_error(
            ("The packaged " + asset.toStdString() +
             " SVG is missing from the application resources.")
                .c_str());
      if (asset == QStringLiteral("transformer")) {
        QFile transformerAsset(assetPath);
        if (!transformerAsset.open(QIODevice::ReadOnly) ||
            !transformerAsset.readAll().contains(
                QByteArrayLiteral("id=\"transformer-enclosure\"")))
          throw std::runtime_error(
              "The transformer SVG must retain its winding enclosure.");
      }
      QImageReader reader(assetPath);
      reader.setScaledSize(QSize(128, 88));
      const QImage rendered = reader.read();
      if (rendered.isNull())
        throw std::runtime_error(
            ("Qt cannot render the " + asset.toStdString() +
             " SVG asset: " + reader.errorString().toStdString())
                .c_str());
      bool containsArtwork = false;
      for (int y = 0; y < rendered.height() && !containsArtwork; ++y)
        for (int x = 0; x < rendered.width(); ++x)
          if (qAlpha(rendered.pixel(x, y)) != 0) {
            containsArtwork = true;
            break;
          }
      if (!containsArtwork)
        throw std::runtime_error(
            ("The " + asset.toStdString() + " SVG renders as empty.").c_str());
      const QImage tinted = tintedSymbols.requestImage(
          asset + QStringLiteral("?tint=%23087e70"), nullptr, QSize{});
      if (tinted.isNull())
        throw std::runtime_error(
            ("The " + asset.toStdString() + " tinted SVG did not render.")
                .c_str());
      const QColor expectedTint(QStringLiteral("#087e70"));
      bool containsTint = false;
      bool containsUntintedArtwork = false;
      for (int y = 0; y < tinted.height(); ++y)
        for (int x = 0; x < tinted.width(); ++x) {
          const QColor pixel = tinted.pixelColor(x, y);
          if (pixel.alpha() > 180 && pixel.red() == expectedTint.red() &&
              pixel.green() == expectedTint.green() &&
              pixel.blue() == expectedTint.blue()) {
            containsTint = true;
          }
          if (pixel.alpha() > 0 && (pixel.red() != expectedTint.red() ||
                                    pixel.green() != expectedTint.green() ||
                                    pixel.blue() != expectedTint.blue()))
            containsUntintedArtwork = true;
        }
      if (!containsTint)
        throw std::runtime_error(
            ("The " + asset.toStdString() +
             " SVG did not receive the requested theme tint.")
                .c_str());
      if (containsUntintedArtwork)
        throw std::runtime_error(
            ("The " + asset.toStdString() +
             " SVG contains strokes that were not recolored for the theme.")
                .c_str());
      QByteArray shape;
      shape.reserve(tinted.width() * tinted.height() + 24);
      shape.append(QByteArray::number(tinted.width()));
      shape.append('x');
      shape.append(QByteArray::number(tinted.height()));
      shape.append(':');
      for (int y = 0; y < tinted.height(); ++y)
        for (int x = 0; x < tinted.width(); ++x)
          shape.append(static_cast<char>(qAlpha(tinted.pixel(x, y))));
      distinctArtwork.insert(
          QCryptographicHash::hash(shape, QCryptographicHash::Sha256));
    }
    // Loads intentionally reuse the IEC resistor glyph; the remaining assets
    // must still keep distinct shapes to catch an accidental all-line mapping.
    if (distinctArtwork.size() < svgAssets.size() - 2)
      throw std::runtime_error(
          "Canvas SVG assets render as too few distinct shapes; component "
          "artwork may have collapsed to a generic line.");
    QTextStream(stdout)
        << "All " << svgAssets.size()
        << " SVGs render with the requested tint and " << distinctArtwork.size()
        << " distinct shapes (load/resistor share IEC artwork).\n";
    QTextStream(stdout) << "PiLine, passive, source, generator, transformer, "
                           "load, and converter "
                           "kinds map to their own SVG assets: passed\n";
    return EXIT_SUCCESS;
  }
  if (app.arguments().contains(
          QStringLiteral("--verify-inprocess-emt-canvas"))) {
    const auto runCase = [](const QString &sourceKind, const QString &loadKind,
                            bool withLoadStep) {
      QVariantMap sourceParameters{{QStringLiteral("voltageV"), 400.0}};
      if (sourceKind == QStringLiteral("voltage-source-norton"))
        sourceParameters.insert(QStringLiteral("resistanceOhm"), 0.2);
      const QVariantMap source{
          {QStringLiteral("id"), QStringLiteral("source_1")},
          {QStringLiteral("kind"), sourceKind},
          {QStringLiteral("connections"), QVariantList{QStringLiteral("bus1")}},
          {QStringLiteral("parameters"), sourceParameters}};
      const QVariantMap line{
          {QStringLiteral("id"), QStringLiteral("pi_line_1")},
          {QStringLiteral("kind"), QStringLiteral("pi-line")},
          {QStringLiteral("connections"),
           QVariantList{QStringLiteral("bus1"), QStringLiteral("bus2")}},
          {QStringLiteral("parameters"),
           QVariantMap{{QStringLiteral("resistanceOhm"), 0.2},
                       {QStringLiteral("inductanceH"), 0.002},
                       {QStringLiteral("capacitanceF"), 10e-6}}}};
      const QVariantMap load{
          {QStringLiteral("id"), QStringLiteral("load_1")},
          {QStringLiteral("kind"), loadKind},
          {QStringLiteral("connections"), QVariantList{QStringLiteral("bus2")}},
          {QStringLiteral("parameters"),
           QVariantMap{{QStringLiteral("activePowerW"), 25e3},
                       {QStringLiteral("reactivePowerVar"), 5e3}}}};
      QVariantMap config{
          {QStringLiteral("buses"),
           QVariantList{
               QVariantMap{{QStringLiteral("id"), QStringLiteral("bus1")},
                           {QStringLiteral("name"), QStringLiteral("Bus 1")},
                           {QStringLiteral("nominalVoltageV"), 400.0}},
               QVariantMap{{QStringLiteral("id"), QStringLiteral("bus2")},
                           {QStringLiteral("name"), QStringLiteral("Bus 2")},
                           {QStringLiteral("nominalVoltageV"), 400.0}}}},
          {QStringLiteral("emt3Components"), QVariantList{source, line, load}},
          {QStringLiteral("frequencyHz"), 50.0},
          {QStringLiteral("timeStepSeconds"), 50e-6},
          {QStringLiteral("simulationTimeSeconds"), 0.02},
          {QStringLiteral("nominalVoltageV"), 400.0}};
      if (withLoadStep)
        config.insert(
            QStringLiteral("events"),
            QVariantList{QVariantMap{
                {QStringLiteral("type"), QStringLiteral("load-step")},
                {QStringLiteral("target"), QStringLiteral("load_1")},
                {QStringLiteral("parameter"), QStringLiteral("activePowerW")},
                {QStringLiteral("timeSeconds"), 0.01},
                {QStringLiteral("value"), 50e3}}});
      return DpsimSimulationAdapter{}.run(
          QStringLiteral("EMT"), QStringLiteral("emt3-canvas"), config,
          std::make_shared<std::atomic_bool>(false));
    };
    try {
      const QVariantMap networkSourceResult =
          runCase(QStringLiteral("network-injection"),
                  QStringLiteral("pq-load"), false);
      const QVariantMap idealVoltageResult = runCase(
          QStringLiteral("voltage-source"), QStringLiteral("pq-load"), false);
      const QVariantMap controlledVoltageResult =
          runCase(QStringLiteral("controlled-voltage-source"),
                  QStringLiteral("pq-load"), false);
      const QVariantMap nortonVoltageResult =
          runCase(QStringLiteral("voltage-source-norton"),
                  QStringLiteral("pq-load"), false);
      const QVariantMap pqStepResult = runCase(
          QStringLiteral("network-injection"), QStringLiteral("pq-load"), true);
      const QVariantMap rxStepResult = runCase(QStringLiteral("voltage-source"),
                                               QStringLiteral("rx-load"), true);
      const auto samples = [](const QVariantMap &result) {
        return result.value(QStringLiteral("sampleCount")).toInt();
      };
      const auto hasLoggedSamples = [](const QVariantMap &result) {
        const QVariantList series =
            result.value(QStringLiteral("plotSeries")).toList();
        return std::any_of(
            series.cbegin(), series.cend(), [](const QVariant &value) {
              const QVariantMap entry = value.toMap();
              return entry.value(QStringLiteral("times")).toList().size() >
                         10 &&
                     entry.value(QStringLiteral("values")).toList().size() > 10;
            });
      };
      for (const QVariantMap *result :
           {&networkSourceResult, &idealVoltageResult, &controlledVoltageResult,
            &nortonVoltageResult, &pqStepResult, &rxStepResult})
        if (samples(*result) < 300 || !hasLoggedSamples(*result))
          throw std::runtime_error(
              "An installed-runner EMT case did not produce time-series data.");

      const auto changedPower = [](const QVariantMap &result) {
        const QVariantList power =
            result.value(QStringLiteral("activePower")).toList();
        if (power.size() < 100)
          return false;
        const qsizetype split = power.size() / 2;
        double before = 0.0, after = 0.0;
        for (qsizetype i = 0; i < split; ++i)
          before += power[i].toDouble();
        for (qsizetype i = split; i < power.size(); ++i)
          after += power[i].toDouble();
        before /= split;
        after /= power.size() - split;
        QTextStream(stdout) << "load active-power window: " << before << " -> "
                            << after << " MW\n";
        return std::isfinite(before) && std::isfinite(after) &&
               std::abs(after - before) > 0.01;
      };
      if (!changedPower(pqStepResult) || !changedPower(rxStepResult))
        throw std::runtime_error(
            "An EMT load-step event did not change the logged load power for "
            "both PQ and RX load models.");

      GuiController generatedController;
      generatedController.createStarterModel();
      generatedController.setConfigurationValue(
          QStringLiteral("simulationTimeSeconds"), 0.002);
      std::vector<double> generatedProgressUpdates;
      generatedController.setConfigurationValue(
          QStringLiteral("_guiForceGeneratedEmtForVerification"), true);
      QObject::connect(&generatedController, &GuiController::progressChanged,
                       [&generatedController, &generatedProgressUpdates]() {
                         if (generatedController.running() &&
                             !generatedController.progressIndeterminate())
                           generatedProgressUpdates.push_back(
                               generatedController.progress());
                       });
      QEventLoop generatedLoop;
      QObject::connect(&generatedController, &GuiController::runningChanged,
                       &generatedLoop,
                       [&generatedController, &generatedLoop]() {
                         if (!generatedController.running())
                           generatedLoop.quit();
                       });
      QTimer::singleShot(120000, &generatedLoop, &QEventLoop::quit);
      generatedController.runSimulation();
      if (generatedController.running())
        generatedLoop.exec();
      const QVariantMap generatedProgressResult = generatedController.results();
      const QStringList generatedActivity = generatedController.logs();
      if (generatedProgressUpdates.size() < 2 ||
          generatedProgressUpdates.back() < 0.999 ||
          generatedController.progressIndeterminate() ||
          generatedController.running() ||
          !generatedController.errorTitle().isEmpty() ||
          generatedProgressResult.value(QStringLiteral("sampleCount")).toInt() <
              2 ||
          !generatedProgressResult.value(QStringLiteral("externalLog"))
               .toString()
               .contains(QStringLiteral("DPsimGUI_PROGRESS=100")) ||
          std::any_of(generatedActivity.cbegin(), generatedActivity.cend(),
                      [](const QString &line) {
                        return line.startsWith(
                            QStringLiteral("DPsimGUI_PROGRESS="));
                      }))
        throw std::runtime_error(
            "The generated EMT executable did not report percentage progress "
            "through the GUI without polluting Activity.");

      QVariantMap unsupportedConfig;
      unsupportedConfig.insert(
          QStringLiteral("buses"),
          QVariantList{
              QVariantMap{{QStringLiteral("id"), QStringLiteral("b1")}},
              QVariantMap{{QStringLiteral("id"), QStringLiteral("b2")}}});
      unsupportedConfig.insert(
          QStringLiteral("emt3Components"),
          QVariantList{QVariantMap{
              {QStringLiteral("id"), QStringLiteral("unsupported_gfl")},
              {QStringLiteral("kind"), QStringLiteral("gfl")}}});
      const QStringList unsupportedErrors =
          DpsimEmt3CaseGenerator::toInProcessEmtConfiguration(unsupportedConfig)
              .value(QStringLiteral("errors"))
              .toStringList();
      if (unsupportedErrors.join(QLatin1Char('\n'))
                  .contains(QStringLiteral("approximation"),
                            Qt::CaseInsensitive) == false ||
          !unsupportedErrors.join(QLatin1Char('\n'))
               .contains(QStringLiteral("unsupported_gfl")))
        throw std::runtime_error(
            "Unsupported EMT models must identify the component and state that "
            "no approximation was substituted.");
      const QString applicationDirectory =
          QDir::cleanPath(QCoreApplication::applicationDirPath());
      const QString buildGuiDirectory =
          QDir::cleanPath(QDir(QStringLiteral(DPSIM_GUI_BUILD_DIR))
                              .filePath(QStringLiteral("gui")));
      if (applicationDirectory != buildGuiDirectory) {
        QVariantMap runnableUnsupportedConfig = unsupportedConfig;
        runnableUnsupportedConfig.insert(QStringLiteral("nominalVoltageV"),
                                         400.0);
        const QVariantMap installedSource{
            {QStringLiteral("id"), QStringLiteral("source_1")},
            {QStringLiteral("kind"), QStringLiteral("network-injection")},
            {QStringLiteral("connections"), QVariantList{QStringLiteral("b1")}},
            {QStringLiteral("parameters"),
             QVariantMap{{QStringLiteral("voltageV"), 400.0}}}};
        const QVariantMap installedLine{
            {QStringLiteral("id"), QStringLiteral("pi_line_1")},
            {QStringLiteral("kind"), QStringLiteral("pi-line")},
            {QStringLiteral("connections"),
             QVariantList{QStringLiteral("b1"), QStringLiteral("b2")}},
            {QStringLiteral("parameters"), QVariantMap{}}};
        const QVariantMap installedUnsupported{
            {QStringLiteral("id"), QStringLiteral("unsupported_gfl")},
            {QStringLiteral("kind"), QStringLiteral("gfl")},
            {QStringLiteral("connections"),
             QVariantList{QStringLiteral("b2")}}};
        runnableUnsupportedConfig.insert(
            QStringLiteral("emt3Components"),
            QVariantList{installedSource, installedLine, installedUnsupported});
        bool rejectedByInstalledAdapter = false;
        try {
          DpsimSimulationAdapter{}.run(
              QStringLiteral("EMT"), QStringLiteral("emt3-canvas"),
              runnableUnsupportedConfig,
              std::make_shared<std::atomic_bool>(false));
        } catch (const std::invalid_argument &error) {
          const QString message = QString::fromUtf8(error.what());
          rejectedByInstalledAdapter =
              message.contains(QStringLiteral("unsupported_gfl")) &&
              message.contains(QStringLiteral("no approximation"));
        }
        if (!rejectedByInstalledAdapter)
          throw std::runtime_error(
              "The installed adapter did not report the unsupported model "
              "without substituting another component.");
      }
      QTextStream(stdout)
          << "Installed EMT canvas runner: network injection, ideal voltage "
             "source, controlled voltage source, Norton source, PQ/RX load "
             "steps, plotted samples, generated-run progress, and explicit "
             "unsupported-model diagnostics passed\n";
      return EXIT_SUCCESS;
    } catch (const std::exception &error) {
      QTextStream(stderr) << "Installed EMT canvas verification failed: "
                          << error.what() << '\n';
      return EXIT_FAILURE;
    }
  }
  if (app.arguments().contains(QStringLiteral("--verify-activity-severity"))) {
    controller.appendLog(QStringLiteral("Completed a test simulation run."));
    controller.appendLog(QStringLiteral("Warning: test topology warning."));
    controller.reportError(QStringLiteral("Test simulation failed"),
                           QStringLiteral("Full diagnostic details."),
                           QStringLiteral("Check the test component."));
    const QVariantList entries = controller.logEntries();
    const QStringList logs = controller.logs();
    if (entries.size() < 3 || logs.size() < 3 ||
        entries[0].toMap().value(QStringLiteral("severity")).toString() !=
            QStringLiteral("error") ||
        entries[0].toMap().value(QStringLiteral("message")).toString() !=
            QStringLiteral(
                "Test simulation failed: Full diagnostic details.") ||
        entries[1].toMap().value(QStringLiteral("severity")).toString() !=
            QStringLiteral("warning") ||
        entries[2].toMap().value(QStringLiteral("severity")).toString() !=
            QStringLiteral("activity") ||
        logs[0] !=
            entries[0].toMap().value(QStringLiteral("message")).toString() ||
        logs[1] !=
            entries[1].toMap().value(QStringLiteral("message")).toString() ||
        logs[2] !=
            entries[2].toMap().value(QStringLiteral("message")).toString())
      throw std::runtime_error(
          "Activity severity or message ordering is inconsistent.");
    QTextStream(stdout) << "Activity keeps full messages and distinguishes "
                           "errors, warnings and general updates: passed\n";
    return EXIT_SUCCESS;
  }
#ifdef DPSIM_GUI_ENABLE_QML_TESTS
  if (app.arguments().contains(QStringLiteral("--verify-theme-consistency"))) {
    QObject *root = engine.rootObjects().first();
    const QString originalTheme = controller.theme();
    const auto snapshot = [root]() {
      QVariant value;
      if (!QMetaObject::invokeMethod(root, "themePaletteSnapshot",
                                     Q_RETURN_ARG(QVariant, value)))
        throw std::runtime_error("Could not read the QML control palette.");
      return value.toMap();
    };
    controller.setTheme(QStringLiteral("Light"));
    QCoreApplication::processEvents();
    const QVariantMap light = snapshot();
    const bool lightWorked =
        !root->property("dark").toBool() &&
        light.value(QStringLiteral("base")).value<QColor>() ==
            QColor(QStringLiteral("#ffffff")) &&
        light.value(QStringLiteral("text")).value<QColor>() ==
            QColor(QStringLiteral("#202a35")) &&
        light.value(QStringLiteral("busSymbol")).value<QColor>() ==
            QColor(QStringLiteral("#286bb4")) &&
        light.value(QStringLiteral("loadSymbol")).value<QColor>() ==
            QColor(QStringLiteral("#087e70"));
    controller.setTheme(QStringLiteral("Dark"));
    QCoreApplication::processEvents();
    const QVariantMap dark = snapshot();
    const bool darkWorked =
        root->property("dark").toBool() &&
        dark.value(QStringLiteral("base")).value<QColor>() ==
            QColor(QStringLiteral("#111923")) &&
        dark.value(QStringLiteral("text")).value<QColor>() ==
            QColor(QStringLiteral("#e7edf4")) &&
        dark.value(QStringLiteral("busSymbol")).value<QColor>() ==
            QColor(QStringLiteral("#7eb8ff")) &&
        dark.value(QStringLiteral("loadSymbol")).value<QColor>() ==
            QColor(QStringLiteral("#54c8b0"));
    controller.setTheme(QStringLiteral("System"));
    QCoreApplication::processEvents();
    const bool systemWorked =
        root->property("dark").toBool() ==
        (QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark);
    controller.setTheme(originalTheme);
    QTextStream(stdout) << "Qt Quick Controls Light/Dark/System palette: "
                        << (lightWorked && darkWorked && systemWorked
                                ? "passed"
                                : "failed")
                        << '\n';
    return lightWorked && darkWorked && systemWorked ? EXIT_SUCCESS
                                                     : EXIT_FAILURE;
  }
  if (app.arguments().contains(QStringLiteral("--verify-plot-render-cache"))) {
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    QQuickItem *plot =
        window ? findVisualItem(window->contentItem(),
                                QStringLiteral("compactPrimaryPlot"))
               : nullptr;
    QQuickItem *canvas =
        window ? findVisualItem(window->contentItem(),
                                QStringLiteral("compactPrimaryPlotCanvas"))
               : nullptr;
    if (!plot || !canvas)
      throw std::runtime_error("The compact primary plot was not created.");
    if (window) {
      window->setWidth(1440);
      window->setHeight(900);
      QTest::qWait(100);
      QCoreApplication::processEvents();
    }

    constexpr int sampleCount = 100000;
    QVariantList samples;
    samples.reserve(sampleCount);
    for (int index = 0; index < sampleCount; ++index)
      samples.push_back(0.5);
    samples[40000] = 9.0;
    samples[60000] = -4.0;
    QVariantList overlaySamples = samples;
    overlaySamples[50000] = 12.0;
    QVariantMap overlay{{QStringLiteral("name"), QStringLiteral("comparison")},
                        {QStringLiteral("values"), overlaySamples},
                        {QStringLiteral("color"), QStringLiteral("#d98b32")}};
    plot->setProperty("unit", QStringLiteral("test"));
    plot->setProperty("values", samples);
    plot->setProperty("overlays", QVariantList{overlay});
    QTest::qWait(50);
    QCoreApplication::processEvents();

    const QVariantList primaryEnvelope =
        plot->property("primaryEnvelope").toList();
    const QVariantList overlayEnvelopes =
        plot->property("overlayEnvelopes").toList();
    bool preservedPrimaryMinimum = false;
    bool preservedPrimaryMaximum = false;
    for (const QVariant &entry : primaryEnvelope) {
      const QVariantMap bucket = entry.toMap();
      preservedPrimaryMinimum |=
          bucket.value(QStringLiteral("minValue")).toDouble() == -4.0;
      preservedPrimaryMaximum |=
          bucket.value(QStringLiteral("maxValue")).toDouble() == 9.0;
    }
    bool preservedOverlayPeak = false;
    for (const QVariant &entry : overlayEnvelopes.value(0).toList())
      preservedOverlayPeak |=
          entry.toMap().value(QStringLiteral("maxValue")).toDouble() == 12.0;
    const double cachedLow = plot->property("cachedRangeLow").toDouble();
    const double cachedHigh = plot->property("cachedRangeHigh").toDouble();
    const int columns = plot->property("renderCacheColumns").toInt();
    const int generation = plot->property("renderCacheGeneration").toInt();
    plot->setProperty("hoverX", 120.0);
    if (!QMetaObject::invokeMethod(canvas, "requestPaint"))
      throw std::runtime_error("Could not request a plot hover repaint.");
    QCoreApplication::processEvents();
    const bool hoverDidNotRebuild =
        plot->property("renderCacheGeneration").toInt() == generation;
    plot->setProperty("xViewStart", 0.2);
    plot->setProperty("xViewEnd", 0.8);
    QCoreApplication::processEvents();
    const bool zoomRebuiltCache =
        plot->property("renderCacheGeneration").toInt() > generation;
    plot->setProperty("xViewStart", 0.4999);
    plot->setProperty("xViewEnd", 0.5001);
    QCoreApplication::processEvents();
    const QVariantList narrowEnvelope =
        plot->property("primaryEnvelope").toList();
    const int narrowLastColumn = narrowEnvelope.isEmpty()
                                     ? -1
                                     : narrowEnvelope.last()
                                           .toMap()
                                           .value(QStringLiteral("column"))
                                           .toInt();

    if (!preservedPrimaryMinimum || !preservedPrimaryMaximum ||
        !preservedOverlayPeak || cachedLow != -4.0 || cachedHigh != 12.0 ||
        columns <= 0 || primaryEnvelope.size() > columns ||
        !hoverDidNotRebuild || !zoomRebuiltCache ||
        narrowLastColumn < columns - 2) {
      std::cerr << "Plot cache diagnostics: primary extrema="
                << preservedPrimaryMinimum << '/' << preservedPrimaryMaximum
                << ", overlay peak=" << preservedOverlayPeak
                << ", range=" << cachedLow << '/' << cachedHigh
                << ", columns=" << columns
                << ", primary envelope=" << primaryEnvelope.size()
                << ", hover stable=" << hoverDidNotRebuild
                << ", zoom rebuilt=" << zoomRebuiltCache
                << ", narrow last column=" << narrowLastColumn << '\n';
      throw std::runtime_error(
          "Large-series plot cache did not preserve extrema or avoid pointer-"
          "move rescans.");
    }
    QTextStream(stdout)
        << "100,000-point plots preserve primary/overlay extrema, keep hover "
           "redraws cache-stable, and span the viewport when zoomed: passed\n";
    return EXIT_SUCCESS;
  }
  if (app.arguments().contains(QStringLiteral("--verify-plot-workspace"))) {
    try {
      controller.setTemplateId(QStringLiteral("ieee39"));
      controller.setMode(QStringLiteral("EMT"));
      controller.setConfigurationValue(QStringLiteral("timeStepSeconds"), 5e-5);
      controller.setConfigurationValue(QStringLiteral("simulationTimeSeconds"),
                                       0.005);
      const auto runAndWait = [&controller]() {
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
      QCoreApplication::processEvents();
      const QVariantList recordedRuns = root->property("plotRuns").toList();
      if (first.value(QStringLiteral("plotSeries")).toList().isEmpty() ||
          second.value(QStringLiteral("plotSeries")).toList().isEmpty() ||
          recordedRuns.size() < 2)
        throw std::runtime_error(
            "The workspace did not retain results from both simulation runs.");
      const bool assignedFirstRun = QMetaObject::invokeMethod(
          root, "setTileConfiguration", Q_ARG(QVariant, 0),
          Q_ARG(QVariant, QStringLiteral("run")), Q_ARG(QVariant, 1));
      const bool assignedSecondRunComparison = QMetaObject::invokeMethod(
          root, "setTileConfiguration", Q_ARG(QVariant, 0),
          Q_ARG(QVariant, QStringLiteral("compareRun")), Q_ARG(QVariant, 0));
      if (!assignedFirstRun || !assignedSecondRunComparison)
        throw std::runtime_error(
            "Could not configure stable run assignments for a subplot.");
      controller.setComponentValue(
          QStringLiteral("load"), loadId, QStringLiteral("activePowerKw"),
          firstLoad.value(QStringLiteral("activePowerKw")).toDouble() * 1.6);
      const QVariantMap third = runAndWait();
      QCoreApplication::processEvents();
      const QVariantList threeRecordedRuns =
          root->property("plotRuns").toList();
      const QVariantList tileConfigurations =
          root->property("plotTileConfigurations").toList();
      const QVariantMap firstTileConfiguration =
          tileConfigurations.isEmpty() ? QVariantMap{}
                                       : tileConfigurations.first().toMap();
      if (third.value(QStringLiteral("plotSeries")).toList().isEmpty() ||
          threeRecordedRuns.size() != 3 || tileConfigurations.isEmpty() ||
          firstTileConfiguration.value(QStringLiteral("run")).toInt() != 2 ||
          firstTileConfiguration.value(QStringLiteral("compareRun")).toInt() !=
              1 ||
          threeRecordedRuns[1]
              .toMap()
              .value(QStringLiteral("loaded"))
              .toBool() ||
          !threeRecordedRuns[1]
               .toMap()
               .value(QStringLiteral("result"))
               .toMap()
               .isEmpty() ||
          threeRecordedRuns[2].toMap().value(QStringLiteral("runId")) !=
              first.value(QStringLiteral("runId")) ||
          threeRecordedRuns[1].toMap().value(QStringLiteral("runId")) !=
              second.value(QStringLiteral("runId")))
        throw std::runtime_error(
            "A third run did not preserve the subplot's selected run IDs and "
            "comparison assignment.");
      if (!QMetaObject::invokeMethod(root, "openPlotWorkspace"))
        throw std::runtime_error("Could not open the plot workspace.");
      QCoreApplication::processEvents();
      QEventLoop archivedRunLoadLoop;
      QTimer archivedRunLoadPoll, archivedRunLoadTimeout;
      archivedRunLoadPoll.setInterval(20);
      archivedRunLoadTimeout.setSingleShot(true);
      const auto selectedTileRunsLoaded = [&root]() {
        const QVariantList runs = root->property("plotRuns").toList();
        const QVariantList configurations =
            root->property("plotTileConfigurations").toList();
        if (runs.size() < 3 || configurations.isEmpty())
          return false;
        const QVariantMap configuration = configurations.first().toMap();
        const int runIndex = configuration.value(QStringLiteral("run")).toInt();
        const int compareRunIndex =
            configuration.value(QStringLiteral("compareRun")).toInt();
        return runIndex >= 0 && runIndex < runs.size() &&
               compareRunIndex >= 0 && compareRunIndex < runs.size() &&
               runs[runIndex]
                   .toMap()
                   .value(QStringLiteral("loaded"))
                   .toBool() &&
               runs[runIndex]
                       .toMap()
                       .value(QStringLiteral("result"))
                       .toMap()
                       .value(QStringLiteral("runId")) ==
                   runs[runIndex].toMap().value(QStringLiteral("runId")) &&
               runs[compareRunIndex]
                   .toMap()
                   .value(QStringLiteral("loaded"))
                   .toBool() &&
               runs[compareRunIndex]
                       .toMap()
                       .value(QStringLiteral("result"))
                       .toMap()
                       .value(QStringLiteral("runId")) ==
                   runs[compareRunIndex].toMap().value(QStringLiteral("runId"));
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
      QQuickItem *tile =
          workspaceWindow
              ? findVisualItem(workspaceWindow->contentItem(),
                               QStringLiteral("plotWorkspaceTile_0"))
              : nullptr;
      QQuickItem *chart =
          workspaceWindow
              ? findVisualItem(workspaceWindow->contentItem(),
                               QStringLiteral("plotWorkspaceResult_0"))
              : nullptr;
      QQuickItem *secondChart =
          workspaceWindow
              ? findVisualItem(workspaceWindow->contentItem(),
                               QStringLiteral("plotWorkspaceResult_1"))
              : nullptr;
      QQuickItem *timeStartField =
          workspaceWindow
              ? findVisualItem(workspaceWindow->contentItem(),
                               QStringLiteral("plotWorkspaceTimeStart_0"))
              : nullptr;
      QQuickItem *timeEndField =
          workspaceWindow
              ? findVisualItem(workspaceWindow->contentItem(),
                               QStringLiteral("plotWorkspaceTimeEnd_0"))
              : nullptr;
      QQuickItem *applyTimeRangeButton =
          workspaceWindow
              ? findVisualItem(workspaceWindow->contentItem(),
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
      if (!QMetaObject::invokeMethod(root, "exportPlotWorkspace",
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
          root, "setTileConfiguration", Q_ARG(QVariant, 0),
          Q_ARG(QVariant, QStringLiteral("compareRun")), Q_ARG(QVariant, 1));
      QVariant signalListValue;
      QVariant overlayListValue;
      const bool signalsInvoked = QMetaObject::invokeMethod(
          root, "workspaceSignals", Q_RETURN_ARG(QVariant, signalListValue),
          Q_ARG(QVariant, 0));
      const bool overlaysInvoked = QMetaObject::invokeMethod(
          root, "tileOverlays", Q_RETURN_ARG(QVariant, overlayListValue),
          Q_ARG(QVariant, 0));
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
      if (!QMetaObject::invokeMethod(root, "tileSignal",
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
      const double firstTime = primaryTimes.first().toDouble();
      const double lastTime = primaryTimes.last().toDouble();
      const double requestedStart = firstTime + (lastTime - firstTime) * 0.2;
      const double requestedEnd = firstTime + (lastTime - firstTime) * 0.8;
      QVariant normalizedRangeValue;
      if (!QMetaObject::invokeMethod(
              root, "normalizedTimeRange",
              Q_RETURN_ARG(QVariant, normalizedRangeValue),
              Q_ARG(QVariant, primarySignalValue),
              Q_ARG(QVariant, requestedStart), Q_ARG(QVariant, requestedEnd)))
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
              root, "applyTileTimeRange",
              Q_RETURN_ARG(QVariant, appliedTimeRangeValue), Q_ARG(QVariant, 0),
              Q_ARG(QVariant,
                    QVariant::fromValue(static_cast<QObject *>(chart))),
              Q_ARG(QVariant, requestedStart), Q_ARG(QVariant, requestedEnd)) ||
          !appliedTimeRangeValue.toBool() ||
          std::abs(chart->property("xViewStart").toDouble() - 0.2) > 1e-6 ||
          std::abs(chart->property("xViewEnd").toDouble() - 0.8) > 1e-6)
        throw std::runtime_error("Applying a transient time-range selection "
                                 "did not update the subplot.");
      QVariant overlayOptionsValue;
      if (!QMetaObject::invokeMethod(
              root, "tileOverlayOptions",
              Q_RETURN_ARG(QVariant, overlayOptionsValue), Q_ARG(QVariant, 0)))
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
                root, "addTileOverlay", Q_RETURN_ARG(QVariant, addedOverlay),
                Q_ARG(QVariant, 0),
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
              root, "tileOverlaySignalIndices",
              Q_RETURN_ARG(QVariant, selectedOverlayIndicesValue),
              Q_ARG(QVariant, 0)) ||
          selectedOverlayIndicesValue.toList().size() != 2 ||
          !QMetaObject::invokeMethod(
              root, "tileOverlays",
              Q_RETURN_ARG(QVariant, multiOverlayListValue),
              Q_ARG(QVariant, 0)) ||
          multiOverlayListValue.toList().size() < 3)
        throw std::runtime_error(
            "A subplot did not retain and render multiple signal overlays "
            "alongside its run comparison.");
      QVariant workspaceColumnsValue;
      const bool workspaceColumnsInvoked = QMetaObject::invokeMethod(
          root, "plotWorkspaceCsvColumns",
          Q_RETURN_ARG(QVariant, workspaceColumnsValue));
      const QString csvPath =
          exportFolder.filePath(QStringLiteral("workspace.csv"));
      QVariant csvExportValue;
      const bool csvExportInvoked = QMetaObject::invokeMethod(
          root, "exportPlotWorkspace", Q_RETURN_ARG(QVariant, csvExportValue),
          Q_ARG(QVariant, csvPath));
      if (!workspaceColumnsInvoked ||
          workspaceColumnsValue.toList().isEmpty() || !csvExportInvoked ||
          !csvExportValue.toBool())
        throw std::runtime_error(
            "The selected Plot Workspace data could not be exported as CSV.");
      QFile exportedCsv(csvPath);
      if (!exportedCsv.open(QIODevice::ReadOnly | QIODevice::Text))
        throw std::runtime_error(
            "The Plot Workspace CSV file was not written.");
      const QByteArray csvContents = exportedCsv.readAll();
      if (!csvContents.startsWith("Run,Plot,Time (s),Category,Value,Unit\n") ||
          csvContents.count('\n') < 2)
        throw std::runtime_error(
            "The Plot Workspace CSV did not contain its selected signal data.");
      const QString layoutName = QStringLiteral("workspace-test-%1")
                                     .arg(QUuid::createUuid().toString());
      QMetaObject::invokeMethod(root, "setTileConfiguration",
                                Q_ARG(QVariant, 0),
                                Q_ARG(QVariant, QStringLiteral("plotColor")),
                                Q_ARG(QVariant, QStringLiteral("Purple")));
      QVariant plotColorValue;
      const bool colorSelectionWorked = QMetaObject::invokeMethod(
          root, "plotColorValue", Q_RETURN_ARG(QVariant, plotColorValue),
          Q_ARG(QVariant, QStringLiteral("Purple")));
      if (!colorSelectionWorked ||
          plotColorValue.value<QColor>() != QColor(QStringLiteral("#a65ad1")))
        throw std::runtime_error(
            "The workspace plot color choice was not applied.");
      root->setProperty("plotWorkspaceLayoutName", layoutName);
      root->setProperty("plotWorkspaceRows", 2);
      root->setProperty("plotWorkspaceColumns", 2);
      const bool layoutSaved =
          QMetaObject::invokeMethod(root, "saveCurrentPlotWorkspaceLayout");
      root->setProperty("selectedPlotWorkspaceLayout", layoutName);
      root->setProperty("plotWorkspaceRows", 1);
      const bool layoutLoaded =
          QMetaObject::invokeMethod(root, "loadSelectedPlotWorkspaceLayout");
      const QVariantMap savedLayout =
          controller.plotWorkspaceLayout(layoutName);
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
      const bool layoutRemoved =
          QMetaObject::invokeMethod(root, "removeSelectedPlotWorkspaceLayout");
      if (!layoutRemoved)
        controller.removePlotWorkspaceLayout(layoutName);
      if (!layoutRoundTrip ||
          controller.plotWorkspaceLayoutNames().contains(layoutName))
        throw std::runtime_error(
            "Saved plot workspace layouts did not persist correctly.");
      QVariant workspaceStateValue;
      if (!QMetaObject::invokeMethod(
              root, "currentProjectWorkspaceState",
              Q_RETURN_ARG(QVariant, workspaceStateValue)))
        throw std::runtime_error(
            "Could not capture the current plot run references.");
      controller.setWorkspaceState(workspaceStateValue.toMap());
      root->setProperty("plotRuns", QVariantList{});
      if (!QMetaObject::invokeMethod(root, "restoreProjectWorkspaceState"))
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
            QMetaObject::invokeMethod(root, "workspaceRunResult",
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
      QVariant emptyMessageValue;
      const bool emptyMessageRead = QMetaObject::invokeMethod(
          root, "tileEmptyMessage", Q_RETURN_ARG(QVariant, emptyMessageValue),
          Q_ARG(QVariant, 0));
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
          mainWindow ? findVisualItem(mainWindow->contentItem(),
                                      QStringLiteral("networkCanvas"))
                     : nullptr;
      const bool projectStateApplied =
          root->property("plotWorkspaceRows").toInt() == 3 &&
          root->property("plotWorkspaceColumns").toInt() == 1 &&
          root->property("plotWorkspaceSyncX").toBool() &&
          !root->property("leftPanelExpanded").toBool() &&
          !root->property("resultsExpanded").toBool() && mainCanvas &&
          std::abs(mainCanvas->property("scaleFactor").toDouble() - 1.25) <
              1e-9;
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
  if (app.arguments().contains(QStringLiteral("--verify-engineering-units"))) {
    QObject *root = engine.rootObjects().first();
    const auto format = [root](const QString &key, double value,
                               const QString &label) {
      QVariant result;
      const bool invoked = QMetaObject::invokeMethod(
          root, "engineeringParameterView", Q_RETURN_ARG(QVariant, result),
          Q_ARG(QVariant, QVariant(key)), Q_ARG(QVariant, QVariant(value)),
          Q_ARG(QVariant, QVariant(label)));
      if (!invoked)
        throw std::runtime_error(
            "Could not invoke QML engineering unit formatter.");
      return result.toMap();
    };
    const QVariantMap power = format(QStringLiteral("activePowerW"), 3e6,
                                     QStringLiteral("Active power · W"));
    const QVariantMap inductance = format(QStringLiteral("inductanceH"), 5e-4,
                                          QStringLiteral("Inductance · H"));
    const QVariantMap voltage = format(QStringLiteral("voltageV"), 132000.0,
                                       QStringLiteral("Voltage setpoint · V"));
    const QVariantMap resistance =
        format(QStringLiteral("resistanceOhm"), 0.004,
               QStringLiteral("Resistance · Ω"));
    const QVariantMap capacitance =
        format(QStringLiteral("capacitanceF"), 2.2e-6,
               QStringLiteral("Capacitance · F"));
    const double updatedSiValue =
        600.0 / inductance.value(QStringLiteral("factor")).toDouble();
    const auto plotScale = [root](const QVariantList &values,
                                  const QString &unit,
                                  const QVariantList &overlays) {
      QVariant result;
      const bool invoked = QMetaObject::invokeMethod(
          root, "engineeringPlotScale", Q_RETURN_ARG(QVariant, result),
          Q_ARG(QVariant, QVariant(values)), Q_ARG(QVariant, QVariant(unit)),
          Q_ARG(QVariant, QVariant(overlays)));
      if (!invoked)
        throw std::runtime_error("Could not invoke QML plot unit formatter.");
      return result.toMap();
    };
    const QVariantMap scaledVoltage =
        plotScale({330000.0, 400000.0}, QStringLiteral("V"), {});
    const QVariantMap scaledPower =
        plotScale({100.0}, QStringLiteral("MW"), {});
    const QVariantMap perUnit =
        plotScale({0.98, 1.02}, QStringLiteral("pu"), {});
    const QVariantMap overlayScale = plotScale(
        {1.0}, QStringLiteral("A"),
        {QVariantMap{{QStringLiteral("values"), QVariantList{2500.0}}}});
    const QString originalTemplate = controller.templateId();
    const auto benchmarkParameterRow = [root](const QVariantMap &component,
                                              const QString &kind,
                                              const QString &key) {
      root->setProperty("selectedComponentId",
                        component.value(QStringLiteral("id")));
      root->setProperty("selectedComponentKind", kind);
      QVariant rowsValue;
      if (!QMetaObject::invokeMethod(root, "selectedParameterRows",
                                     Q_RETURN_ARG(QVariant, rowsValue)))
        return QVariantMap{};
      for (const QVariant &rowValue : rowsValue.toList()) {
        const QVariantMap row = rowValue.toMap();
        if (row.value(QStringLiteral("key")).toString() == key)
          return row;
      }
      return QVariantMap{};
    };
    const auto benchmarkParameterEditable =
        [&benchmarkParameterRow](const QVariantMap &component,
                                 const QString &kind, const QString &key) {
          return benchmarkParameterRow(component, kind, key)
              .value(QStringLiteral("editable"))
              .toBool();
        };
    bool benchmarkLoadFieldsEditable = true;
    bool benchmarkLineFieldsEditable = true;
    bool benchmarkSiDisplayScaled = false;
    QString benchmarkScaleDetails;
    for (const QString &templateId :
         {QStringLiteral("ieee9-pf"), QStringLiteral("ieee39"),
          QStringLiteral("ieee118")}) {
      controller.setTemplateId(templateId);
      const QVariantMap configuration = controller.configuration();
      const auto firstComponent = [&configuration](const QString &kind) {
        QStringList keys{QStringLiteral("baseComponents")};
        if (kind == QStringLiteral("load"))
          keys << QStringLiteral("loads") << QStringLiteral("extraLoads");
        else if (kind == QStringLiteral("line"))
          keys << QStringLiteral("lines") << QStringLiteral("extraLines");
        else if (kind == QStringLiteral("transformer"))
          keys << QStringLiteral("extraTransformers");
        for (const QString &listKey : keys)
          for (const QVariant &entry : configuration.value(listKey).toList()) {
            QVariantMap component = entry.toMap();
            if (listKey == QStringLiteral("baseComponents")) {
              if (component.value(QStringLiteral("kind")).toString() == kind)
                return component;
            } else {
              component.insert(QStringLiteral("kind"), kind);
              return component;
            }
          }
        return QVariantMap{};
      };
      const QVariantMap load = firstComponent(QStringLiteral("load"));
      const QVariantMap line = firstComponent(QStringLiteral("line"));
      QString loadKey, lineKey;
      for (const QString &key :
           {QStringLiteral("activePowerMw"), QStringLiteral("activePowerKw"),
            QStringLiteral("reactivePowerMvar"),
            QStringLiteral("reactivePowerKvar")})
        if (load.contains(key)) {
          loadKey = key;
          break;
        }
      for (const QString &key :
           {QStringLiteral("resistanceOhm"), QStringLiteral("inductanceH")})
        if (line.contains(key)) {
          lineKey = key;
          break;
        }
      benchmarkLoadFieldsEditable =
          benchmarkLoadFieldsEditable && !load.isEmpty() &&
          !loadKey.isEmpty() &&
          benchmarkParameterEditable(load, QStringLiteral("load"), loadKey);
      benchmarkLineFieldsEditable =
          benchmarkLineFieldsEditable && !line.isEmpty() &&
          !lineKey.isEmpty() &&
          benchmarkParameterEditable(line, QStringLiteral("line"), lineKey);
      if (templateId == QStringLiteral("ieee9-pf")) {
        const QVariantMap transformer =
            firstComponent(QStringLiteral("transformer"));
        const QVariantMap row =
            benchmarkParameterRow(transformer, QStringLiteral("transformer"),
                                  QStringLiteral("nominalVoltagePrimaryV"));
        const double factor =
            row.value(QStringLiteral("displayFactor")).toDouble();
        const double displayed =
            row.value(QStringLiteral("displayValue")).toString().toDouble();
        benchmarkSiDisplayScaled =
            row.value(QStringLiteral("label"))
                .toString()
                .contains(QStringLiteral("kV")) &&
            std::abs(factor - 1e-3) < 1e-15 &&
            std::abs(displayed / factor -
                     transformer.value(QStringLiteral("nominalVoltagePrimaryV"))
                         .toDouble()) < 1e-6 &&
            row.value(QStringLiteral("editable")).toBool();
        if (!benchmarkSiDisplayScaled)
          benchmarkScaleDetails =
              QString::fromUtf8(QJsonDocument::fromVariant(row).toJson(
                  QJsonDocument::Compact)) +
              QStringLiteral(" ") +
              QString::fromUtf8(QJsonDocument::fromVariant(transformer)
                                    .toJson(QJsonDocument::Compact));
      }
    }
    controller.setTemplateId(originalTemplate);
    const bool passed =
        power.value(QStringLiteral("value")).toString() ==
            QStringLiteral("3") &&
        power.value(QStringLiteral("label")).toString() ==
            QStringLiteral("Active power · MW") &&
        std::abs(power.value(QStringLiteral("factor")).toDouble() - 1e-6) <
            1e-15 &&
        inductance.value(QStringLiteral("value")).toString() ==
            QStringLiteral("500") &&
        inductance.value(QStringLiteral("label")).toString() ==
            QStringLiteral("Inductance · µH") &&
        std::abs(updatedSiValue - 6e-4) < 1e-15 &&
        voltage.value(QStringLiteral("value")).toString() ==
            QStringLiteral("132") &&
        voltage.value(QStringLiteral("label")).toString() ==
            QStringLiteral("Voltage setpoint · kV") &&
        resistance.value(QStringLiteral("value")).toString() ==
            QStringLiteral("4") &&
        resistance.value(QStringLiteral("label")).toString() ==
            QStringLiteral("Resistance · mΩ") &&
        capacitance.value(QStringLiteral("value")).toString() ==
            QStringLiteral("2.2") &&
        capacitance.value(QStringLiteral("label")).toString() ==
            QStringLiteral("Capacitance · µF") &&
        scaledVoltage.value(QStringLiteral("unit")).toString() ==
            QStringLiteral("kV") &&
        std::abs(scaledVoltage.value(QStringLiteral("factor")).toDouble() -
                 1e-3) < 1e-15 &&
        scaledPower.value(QStringLiteral("unit")).toString() ==
            QStringLiteral("MW") &&
        std::abs(scaledPower.value(QStringLiteral("factor")).toDouble() - 1.0) <
            1e-15 &&
        perUnit.value(QStringLiteral("unit")).toString() ==
            QStringLiteral("pu") &&
        std::abs(perUnit.value(QStringLiteral("factor")).toDouble() - 1.0) <
            1e-15 &&
        overlayScale.value(QStringLiteral("unit")).toString() ==
            QStringLiteral("kA") &&
        std::abs(overlayScale.value(QStringLiteral("factor")).toDouble() -
                 1e-3) < 1e-15 &&
        benchmarkLoadFieldsEditable && benchmarkLineFieldsEditable &&
        benchmarkSiDisplayScaled;
    QTextStream(stdout)
        << "Engineering unit display and SI writeback: "
        << (passed ? "passed" : "failed") << "; benchmark load/line fields "
        << (benchmarkLoadFieldsEditable && benchmarkLineFieldsEditable
                ? "editable"
                : "not editable")
        << "; benchmark SI fields "
        << (benchmarkSiDisplayScaled
                ? QStringLiteral("scaled for display")
                : QStringLiteral("not scaled: ") + benchmarkScaleDetails)
        << (passed ? QString()
                   : QStringLiteral(
                         " (power: %1; inductance: %2; SI writeback: %3)")
                         .arg(QString::fromUtf8(
                             QJsonDocument::fromVariant(power).toJson(
                                 QJsonDocument::Compact)))
                         .arg(QString::fromUtf8(
                             QJsonDocument::fromVariant(inductance)
                                 .toJson(QJsonDocument::Compact)))
                         .arg(updatedSiValue, 0, 'g', 12))
        << "\n";
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
  }
  if (app.arguments().contains(
          QStringLiteral("--verify-inverter-setpoint-events"))) {
    GuiController controller;
    controller.createStarterModel();
    const QVariantList buses =
        controller.configuration().value(QStringLiteral("buses")).toList();
    if (buses.size() < 2)
      throw std::runtime_error("Starter EMT model has no load bus.");
    const QString inverterId = controller.createComponent(
        QStringLiteral("vsi-average-dq"), 0.65, 0.35);
    controller.connectComponent(
        QStringLiteral("vsi-average-dq"), inverterId,
        buses[1].toMap().value(QStringLiteral("id")).toString(), 0);
    const int reactiveEvent =
        controller.addCanvasEvent(QStringLiteral("setpoint"));
    if (inverterId.isEmpty() || reactiveEvent < 0)
      throw std::runtime_error(
          "The connected VSI did not appear in setpoint event targets.");
    controller.updateCanvasEvent(reactiveEvent, QStringLiteral("target"),
                                 inverterId);
    controller.updateCanvasEvent(reactiveEvent, QStringLiteral("parameter"),
                                 QStringLiteral("reactivePowerVar"));
    controller.updateCanvasEvent(reactiveEvent, QStringLiteral("timeSeconds"),
                                 0.01);
    controller.updateCanvasEvent(reactiveEvent, QStringLiteral("value"),
                                 -500.0);
    const int activeEvent =
        controller.addCanvasEvent(QStringLiteral("setpoint"));
    if (activeEvent < 0)
      throw std::runtime_error("The active-power event could not be added.");
    controller.updateCanvasEvent(activeEvent, QStringLiteral("target"),
                                 inverterId);
    controller.updateCanvasEvent(activeEvent, QStringLiteral("parameter"),
                                 QStringLiteral("activePowerW"));
    controller.updateCanvasEvent(activeEvent, QStringLiteral("timeSeconds"),
                                 0.015);
    controller.updateCanvasEvent(activeEvent, QStringLiteral("value"), 20000.0);
    const QVariantMap generated =
        DpsimEmt3CaseGenerator::generate(controller.configuration());
    const QString generatedSource =
        generated.value(QStringLiteral("source")).toString();
    const bool generatedEvents =
        generated.value(QStringLiteral("runnable")).toBool() &&
        generatedSource.contains(QStringLiteral("mQref, -500")) &&
        generatedSource.contains(QStringLiteral("mPref, 20000"));
    DpsimSimulationAdapter adapter;
    QVariantMap baselineConfiguration = controller.configuration();
    baselineConfiguration.remove(QStringLiteral("events"));
    const QVariantMap baseline =
        adapter.run(QStringLiteral("EMT"), QStringLiteral("emt3-canvas"),
                    baselineConfiguration);
    const QVariantMap stepped =
        adapter.run(QStringLiteral("EMT"), QStringLiteral("emt3-canvas"),
                    controller.configuration());
    const QString currentPrefix = QStringLiteral("i_") + inverterId;
    QMap<QString, QVariantList> baselineCurrents;
    for (const QVariant &entry :
         baseline.value(QStringLiteral("plotSeries")).toList()) {
      const QVariantMap series = entry.toMap();
      const QString name = series.value(QStringLiteral("name")).toString();
      if (name.contains(currentPrefix))
        baselineCurrents.insert(
            name, series.value(QStringLiteral("values")).toList());
    }
    double maximumCurrentChange = 0.0;
    qsizetype comparedCurrentSeries = 0;
    QStringList currentNames;
    for (const QVariant &entry :
         stepped.value(QStringLiteral("plotSeries")).toList()) {
      const QVariantMap series = entry.toMap();
      const QString name = series.value(QStringLiteral("name")).toString();
      if (series.value(QStringLiteral("unit")).toString() ==
          QStringLiteral("A"))
        currentNames.push_back(name);
      if (!name.contains(currentPrefix) || !baselineCurrents.contains(name))
        continue;
      ++comparedCurrentSeries;
      const QVariantList current =
          series.value(QStringLiteral("values")).toList();
      const QVariantList prior = baselineCurrents.value(name);
      const QVariantList times = series.value(QStringLiteral("times")).toList();
      const qsizetype count =
          std::min({current.size(), prior.size(), times.size()});
      for (qsizetype i = 0; i < count; ++i)
        if (times[i].toDouble() >= 0.016)
          maximumCurrentChange =
              std::max(maximumCurrentChange,
                       std::abs(current[i].toDouble() - prior[i].toDouble()));
    }
    const bool plottedSetpoints =
        stepped.value(QStringLiteral("sampleCount")).toInt() > 100 &&
        maximumCurrentChange > 1e-6;
    GuiController gfmController;
    gfmController.createStarterModel();
    const QVariantList gfmBuses =
        gfmController.configuration().value(QStringLiteral("buses")).toList();
    const QString gfmId =
        gfmController.createComponent(QStringLiteral("ssn-gfm"), 0.65, 0.35);
    gfmController.connectComponent(
        QStringLiteral("ssn-gfm"), gfmId,
        gfmBuses.value(1).toMap().value(QStringLiteral("id")).toString(), 0);
    const int gfmEvent =
        gfmController.addCanvasEvent(QStringLiteral("setpoint"));
    if (gfmEvent < 0)
      throw std::runtime_error(
          "The connected SSN GFM was not offered a P/Q setpoint event.");
    gfmController.updateCanvasEvent(gfmEvent, QStringLiteral("target"), gfmId);
    gfmController.updateCanvasEvent(gfmEvent, QStringLiteral("parameter"),
                                    QStringLiteral("activePowerW"));
    gfmController.updateCanvasEvent(gfmEvent, QStringLiteral("timeSeconds"),
                                    0.01);
    gfmController.updateCanvasEvent(gfmEvent, QStringLiteral("value"), 60000.0);
    const QVariantMap generatedGfmEvent =
        DpsimEmt3CaseGenerator::generate(gfmController.configuration());
    const QString generatedGfmSource =
        generatedGfmEvent.value(QStringLiteral("source")).toString();
    const bool generatedGfmEventWorks =
        generatedGfmEvent.value(QStringLiteral("runnable")).toBool() &&
        generatedGfmSource.contains(QStringLiteral("CanvasCallbackEvent")) &&
        generatedGfmSource.contains(QStringLiteral("setActivePowerReference"));
    QVariantMap gfmBaselineConfiguration = gfmController.configuration();
    gfmBaselineConfiguration.remove(QStringLiteral("events"));
    const QVariantMap gfmBaseline =
        adapter.run(QStringLiteral("EMT"), QStringLiteral("emt3-canvas"),
                    gfmBaselineConfiguration);
    const QVariantMap gfmStepped =
        adapter.run(QStringLiteral("EMT"), QStringLiteral("emt3-canvas"),
                    gfmController.configuration());
    const QString gfmPowerName =
        QStringLiteral("p_") + gfmId + QStringLiteral("_inst");
    QVariantList baselineGfmPower, steppedGfmPower, steppedGfmTimes;
    QStringList gfmSeriesNames;
    for (const QVariant &entry :
         gfmBaseline.value(QStringLiteral("plotSeries")).toList()) {
      const QVariantMap series = entry.toMap();
      const QString name = series.value(QStringLiteral("name")).toString();
      if (name.startsWith(QStringLiteral("p_") + gfmId)) {
        gfmSeriesNames.push_back(name);
        baselineGfmPower = series.value(QStringLiteral("values")).toList();
      }
    }
    for (const QVariant &entry :
         gfmStepped.value(QStringLiteral("plotSeries")).toList()) {
      const QVariantMap series = entry.toMap();
      const QString name = series.value(QStringLiteral("name")).toString();
      if (name.startsWith(QStringLiteral("p_") + gfmId)) {
        gfmSeriesNames.push_back(name);
        steppedGfmPower = series.value(QStringLiteral("values")).toList();
        steppedGfmTimes = series.value(QStringLiteral("times")).toList();
      }
    }
    double gfmPowerChange = 0.0;
    const qsizetype gfmCount =
        std::min({baselineGfmPower.size(), steppedGfmPower.size(),
                  steppedGfmTimes.size()});
    for (qsizetype i = 0; i < gfmCount; ++i)
      if (steppedGfmTimes[i].toDouble() >= 0.011)
        gfmPowerChange =
            std::max(gfmPowerChange, std::abs(steppedGfmPower[i].toDouble() -
                                              baselineGfmPower[i].toDouble()));
    const bool gfmSetpointWorks =
        gfmController.configuration()
                .value(QStringLiteral("events"))
                .toList()
                .size() == 1 &&
        generatedGfmEventWorks &&
        gfmStepped.value(QStringLiteral("sampleCount")).toInt() > 100 &&
        gfmPowerChange > 1.0;
    GuiController benchmarkGfmController;
    benchmarkGfmController.setTemplateId(QStringLiteral("ieee39"));
    QVariantMap benchmarkGfmConfiguration =
        benchmarkGfmController.configuration();
    const QVariantList benchmarkBuses =
        benchmarkGfmConfiguration.value(QStringLiteral("buses")).toList();
    const QString benchmarkGfmBus =
        benchmarkBuses.value(1).toMap().value(QStringLiteral("id")).toString();
    benchmarkGfmConfiguration.insert(QStringLiteral("loads"), QVariantList{});
    benchmarkGfmConfiguration.insert(QStringLiteral("events"), QVariantList{});
    benchmarkGfmConfiguration.insert(
        QStringLiteral("generators"),
        QVariantList{QVariantMap{
            {QStringLiteral("id"), QStringLiteral("benchmark_gfm")},
            {QStringLiteral("bus"), benchmarkGfmBus},
            {QStringLiteral("modelKind"), QStringLiteral("ssn-gfm")},
            {QStringLiteral("ratedPowerVA"), 100000.0},
            {QStringLiteral("activePowerW"), 30000.0},
            {QStringLiteral("reactivePowerVar"), 0.0},
            {QStringLiteral("voltageV"), 345000.0},
            {QStringLiteral("modelParameters"), QVariantMap{}}}});
    QTemporaryDir eventProjectDirectory;
    const QString eventProjectPath =
        eventProjectDirectory.filePath(QStringLiteral("benchmark-gfm.json"));
    QJsonObject eventProject{
        {QStringLiteral("schemaVersion"), 2},
        {QStringLiteral("templateId"), QStringLiteral("ieee39")},
        {QStringLiteral("mode"), QStringLiteral("EMT")},
        {QStringLiteral("configuration"),
         QJsonObject::fromVariantMap(benchmarkGfmConfiguration)},
        {QStringLiteral("workspace"), QJsonObject{}},
        {QStringLiteral("appearance"), QJsonObject{}}};
    QFile eventProjectFile(eventProjectPath);
    if (!eventProjectFile.open(QIODevice::WriteOnly) ||
        eventProjectFile.write(QJsonDocument(eventProject).toJson()) < 0 ||
        !eventProjectFile.flush())
      throw std::runtime_error(
          "Could not prepare a benchmark GFM event project for testing.");
    eventProjectFile.close();
    GuiController loadedBenchmarkGfmController;
    const bool benchmarkProjectLoaded = loadedBenchmarkGfmController.loadCase(
        QUrl::fromLocalFile(eventProjectPath));
    const int benchmarkGfmEvent =
        benchmarkProjectLoaded ? loadedBenchmarkGfmController.addCanvasEvent(
                                     QStringLiteral("setpoint"))
                               : -1;
    const QVariantList benchmarkGfmEvents =
        loadedBenchmarkGfmController.configuration()
            .value(QStringLiteral("events"))
            .toList();
    const bool benchmarkGfmTargetOffered =
        benchmarkGfmEvent >= 0 && !benchmarkGfmEvents.isEmpty() &&
        benchmarkGfmEvents.first()
                .toMap()
                .value(QStringLiteral("target"))
                .toString() == QStringLiteral("benchmark_gfm");
    if (!gfmSetpointWorks)
      QTextStream(stderr) << "GFM event diagnostics: expected=" << gfmPowerName
                          << ", series="
                          << gfmSeriesNames.join(QStringLiteral(", "))
                          << ", baseline/step sample counts="
                          << baselineGfmPower.size() << "/"
                          << steppedGfmPower.size()
                          << ", event response=" << gfmPowerChange << " W\n";
    const bool passed = generatedEvents && plottedSetpoints &&
                        gfmSetpointWorks && benchmarkGfmTargetOffered;
    QTextStream(stdout)
        << "VSI and SSN GFM P/Q event generation and plotted response: "
        << (passed ? "passed" : "failed")
        << (passed
                ? QString()
                : QStringLiteral(
                      " (VSI generation=%1, sample count=%2, maximum current "
                      "change=%3 A, compared channels=%4, current channels=%5; "
                      "GFM active-power change=%6 W; benchmark GFM target=%7; "
                      "errors: %8)")
                      .arg(generatedEvents)
                      .arg(stepped.value(QStringLiteral("sampleCount")).toInt())
                      .arg(maximumCurrentChange, 0, 'g', 8)
                      .arg(comparedCurrentSeries)
                      .arg(currentNames.join(QStringLiteral(", ")))
                      .arg(gfmPowerChange, 0, 'g', 8)
                      .arg(benchmarkGfmTargetOffered)
                      .arg(generated.value(QStringLiteral("errors"))
                               .toStringList()
                               .join(QStringLiteral("; "))))
        << "\n";
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
  }
  if (app.arguments().contains(QStringLiteral("--verify-ieee118-open"))) {
    const auto started = std::chrono::steady_clock::now();
    controller.setTemplateId(QStringLiteral("ieee118"));
    QCoreApplication::processEvents(QEventLoop::AllEvents, 250);
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    QQuickItem *canvas = window
                             ? findVisualItem(window->contentItem(),
                                              QStringLiteral("networkCanvas"))
                             : nullptr;
    QQuickItem *hitArea =
        window ? findVisualItem(window->contentItem(),
                                QStringLiteral("largeNetworkHitArea"))
               : nullptr;
    QObject *busRepeater =
        window
            ? window->findChild<QObject *>(QStringLiteral("networkBusRepeater"))
            : nullptr;
    QObject *componentRepeater =
        window ? window->findChild<QObject *>(
                     QStringLiteral("networkComponentRepeater"))
               : nullptr;
    const QVariantMap openConfiguration = controller.configuration();
    const QVariantList openBuses =
        openConfiguration.value(QStringLiteral("buses")).toList();
    const qsizetype buses = openBuses.size();
    QSet<int> previewColumns;
    QSet<int> previewRows;
    for (const QVariant &value : openBuses) {
      const QVariantMap bus = value.toMap();
      previewColumns.insert(
          qRound(bus.value(QStringLiteral("x")).toDouble() * 1000.0));
      previewRows.insert(
          qRound(bus.value(QStringLiteral("y")).toDouble() * 1000.0));
    }
    const bool readableInitialGrid =
        previewColumns.size() >= 8 && previewRows.size() >= 8;
    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                             std::chrono::steady_clock::now() - started)
                             .count();
    const bool responsive =
        controller.templateId() == QStringLiteral("ieee118") && buses == 118 &&
        readableInitialGrid && canvas && canvas->isVisible() && hitArea &&
        hitArea->isVisible() && busRepeater &&
        busRepeater->property("count").toInt() == 0 && componentRepeater &&
        componentRepeater->property("count").toInt() == 0 && elapsed < 3000;
    QTextStream(stdout)
        << "IEEE 118 benchmark canvas open: "
        << (responsive ? "passed" : "failed") << " (" << buses << " buses, "
        << elapsed << " ms; canvas visible while "
        << (controller.layouting() ? "layout continues" : "layout is ready")
        << "; initial grid " << (readableInitialGrid ? "visible" : "missing")
        << "; lightweight canvas "
        << (hitArea && hitArea->isVisible() ? "visible" : "missing") << ")\n";
    return responsive ? EXIT_SUCCESS : EXIT_FAILURE;
  }
  if (app.arguments().contains(
          QStringLiteral("--verify-benchmark-switching"))) {
    const QString originalBenchmarkSymbolStyle = controller.symbolStyle();
    controller.setSymbolStyle(QStringLiteral("IEC"));
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    QQuickItem *canvas = window
                             ? findVisualItem(window->contentItem(),
                                              QStringLiteral("networkCanvas"))
                             : nullptr;
    QQuickItem *hitArea =
        window ? findVisualItem(window->contentItem(),
                                QStringLiteral("largeNetworkHitArea"))
               : nullptr;
    QObject *busRepeater =
        window
            ? window->findChild<QObject *>(QStringLiteral("networkBusRepeater"))
            : nullptr;
    QObject *componentRepeater =
        window ? window->findChild<QObject *>(
                     QStringLiteral("networkComponentRepeater"))
               : nullptr;
    QStringList failures;
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    const QVariantMap terminalFixture{
        {QStringLiteral("kind"), QStringLiteral("line")},
        {QStringLiteral("terminalCount"), 2},
        {QStringLiteral("connections"),
         QVariantList{QStringLiteral("BUS1"), QStringLiteral("BUS4")}},
        {QStringLiteral("x"), 0.3},
        {QStringLiteral("y"), 0.3},
        {QStringLiteral("rotationDeg"), 0}};
    const auto terminalSide = [window, &terminalFixture](int terminal) {
      QVariant result;
      if (!window ||
          !QMetaObject::invokeMethod(
              window, "componentPortSide", Q_RETURN_ARG(QVariant, result),
              Q_ARG(QVariant, QVariant::fromValue(terminalFixture)),
              Q_ARG(QVariant, terminal)))
        return -1;
      return result.toInt();
    };
    const int terminalZeroSide = terminalSide(0);
    const int terminalOneSide = terminalSide(1);
    QVariantMap rotatedTerminalFixture = terminalFixture;
    rotatedTerminalFixture.insert(QStringLiteral("rotationDeg"), 90);
    QVariant rotatedTerminalZero, rotatedTerminalOne;
    const bool rotationQueriesWorked =
        window &&
        QMetaObject::invokeMethod(
            window, "componentPortSide",
            Q_RETURN_ARG(QVariant, rotatedTerminalZero),
            Q_ARG(QVariant, QVariant::fromValue(rotatedTerminalFixture)),
            Q_ARG(QVariant, 0)) &&
        QMetaObject::invokeMethod(
            window, "componentPortSide",
            Q_RETURN_ARG(QVariant, rotatedTerminalOne),
            Q_ARG(QVariant, QVariant::fromValue(rotatedTerminalFixture)),
            Q_ARG(QVariant, 1));
    const int oppositeSides[] = {1, 0, 3, 2};
    const int rotatedSides[] = {2, 3, 1, 0};
    const bool validTerminalSides = terminalZeroSide >= 0 &&
                                    terminalZeroSide < 4 &&
                                    terminalOneSide >= 0 && terminalOneSide < 4;
    const bool opposingTerminalSides =
        validTerminalSides &&
        terminalOneSide == oppositeSides[terminalZeroSide];
    const bool rotationPreservesTerminalIdentity =
        validTerminalSides && rotationQueriesWorked &&
        rotatedTerminalZero.toInt() == rotatedSides[terminalZeroSide] &&
        rotatedTerminalOne.toInt() == rotatedSides[terminalOneSide];
    const auto symbolSide = [window](const QString &kind, int rotation,
                                     int terminal) {
      QVariantMap fixture{{QStringLiteral("kind"), kind},
                          {QStringLiteral("terminalCount"), 2},
                          {QStringLiteral("x"), 0.3},
                          {QStringLiteral("y"), 0.3},
                          {QStringLiteral("rotationDeg"), rotation}};
      QVariant result;
      if (!window ||
          !QMetaObject::invokeMethod(
              window, "componentPortSide", Q_RETURN_ARG(QVariant, result),
              Q_ARG(QVariant, QVariant::fromValue(fixture)),
              Q_ARG(QVariant, terminal)))
        return -1;
      return result.toInt();
    };
    const auto symbolTerminalReach = [window](const QString &kind) {
      const QVariantMap fixture{{QStringLiteral("kind"), kind}};
      QVariant result;
      if (!window || !QMetaObject::invokeMethod(
                         window, "componentSymbolTerminalReach",
                         Q_RETURN_ARG(QVariant, result),
                         Q_ARG(QVariant, QVariant::fromValue(fixture))))
        return -1.0;
      return result.toDouble();
    };
    const bool symbolAxesCorrect =
        symbolSide(QStringLiteral("resistor"), 0, 0) == 0 &&
        symbolSide(QStringLiteral("resistor"), 0, 1) == 1 &&
        symbolSide(QStringLiteral("load"), 0, 0) == 0 &&
        symbolSide(QStringLiteral("load"), 0, 1) == 1 &&
        symbolSide(QStringLiteral("resistor"), 90, 0) == 2 &&
        symbolSide(QStringLiteral("resistor"), 90, 1) == 3 &&
        symbolSide(QStringLiteral("transformer"), 0, 0) == 0 &&
        symbolSide(QStringLiteral("transformer"), 0, 1) == 1 &&
        symbolSide(QStringLiteral("transformer"), 90, 0) == 2 &&
        symbolSide(QStringLiteral("transformer"), 90, 1) == 3 &&
        std::abs(symbolTerminalReach(QStringLiteral("transformer")) - 24.49) <
            0.05 &&
        symbolSide(QStringLiteral("generator"), 0, 0) == 2 &&
        symbolSide(QStringLiteral("generator"), 0, 1) == 3 &&
        symbolSide(QStringLiteral("generator"), 90, 0) == 1 &&
        symbolSide(QStringLiteral("generator"), 90, 1) == 0;
    if (!symbolAxesCorrect)
      failures.push_back(QStringLiteral(
          "IEC terminals do not follow the symbol artwork axes: horizontal "
          "symbols (including the boxed transformer) should use left/right, "
          "vertical symbols top/bottom, and rotation should turn terminals "
          "with the artwork."));
    if (!opposingTerminalSides || !rotationPreservesTerminalIdentity) {
      if (!rotationPreservesTerminalIdentity)
        failures.push_back(
            QStringLiteral("Two-terminal symbol anchors changed identity "
                           "during rotation (base %1/%2, rotated %3/%4).")
                .arg(terminalZeroSide)
                .arg(terminalOneSide)
                .arg(rotatedTerminalZero.toInt())
                .arg(rotatedTerminalOne.toInt()));
      else
        failures.push_back(
            QStringLiteral(
                "Two-terminal symbol anchors are not opposing (base %1/%2).")
                .arg(terminalZeroSide)
                .arg(terminalOneSide));
    }
    bool layoutModesVerified = false;
    for (const QString &templateId :
         {QStringLiteral("ieee39"), QStringLiteral("ieee118"),
          QStringLiteral("ieee9-pf"), QStringLiteral("ieee118"),
          QStringLiteral("ieee9-pf")}) {
      controller.setTemplateId(templateId);
      const bool isIeee9 = templateId == QStringLiteral("ieee9-pf");
      const auto layoutDeadline =
          std::chrono::steady_clock::now() + std::chrono::seconds(20);
      bool sawLayoutStart = false;
      while (!isIeee9 && std::chrono::steady_clock::now() < layoutDeadline) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
        sawLayoutStart = sawLayoutStart || controller.layouting();
        if (sawLayoutStart && !controller.layouting())
          break;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
      }
      QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
      const QVariantMap config = controller.configuration();
      const qsizetype expectedBuses =
          isIeee9 ? config.value(QStringLiteral("layoutBuses")).toList().size()
                  : config.value(QStringLiteral("buses")).toList().size();
      bool busRectanglesSeparated = true;
      bool componentRectanglesSeparated = true;
      bool componentsHaveLayout = true;
      QStringList missingComponentIds;
      QString firstBusCollision;
      QString firstComponentCollision;
      if (!isIeee9) {
        const QVariantList buses =
            config.value(QStringLiteral("buses")).toList();
        const QVariantMap positions =
            config.value(QStringLiteral("diagramPositions")).toMap();
        QVariantList componentPoints;
        for (const QString &group :
             {QStringLiteral("lines"), QStringLiteral("transformers"),
              QStringLiteral("generators"), QStringLiteral("loads")}) {
          for (const QVariant &value : config.value(group).toList()) {
            const QString id =
                value.toMap().value(QStringLiteral("id")).toString();
            const QVariantMap point = positions.value(id).toMap();
            if (point.isEmpty()) {
              componentsHaveLayout = false;
              if (missingComponentIds.size() < 5)
                missingComponentIds.push_back(id);
              continue;
            }
            componentPoints.push_back(point);
          }
        }
        const QVariantMap sourcePoint =
            positions.value(QStringLiteral("source")).toMap();
        if (!sourcePoint.isEmpty())
          componentPoints.push_back(sourcePoint);
        else
          componentsHaveLayout = false;
        for (qsizetype i = 0; i < buses.size(); ++i) {
          const QVariantMap first = buses[i].toMap();
          for (qsizetype j = i + 1; j < buses.size(); ++j) {
            const QVariantMap second = buses[j].toMap();
            const bool overlapsX =
                std::abs(first.value(QStringLiteral("x")).toDouble() -
                         second.value(QStringLiteral("x")).toDouble()) *
                    (canvas ? canvas->width() : 1600.0) <
                112.0;
            const bool overlapsY =
                std::abs(first.value(QStringLiteral("y")).toDouble() -
                         second.value(QStringLiteral("y")).toDouble()) *
                    (canvas ? canvas->height() : 900.0) <
                52.0;
            if (overlapsX && overlapsY) {
              busRectanglesSeparated = false;
              if (firstBusCollision.isEmpty())
                firstBusCollision =
                    QStringLiteral("%1/%2@%3x%4")
                        .arg(first.value(QStringLiteral("id")).toString(),
                             second.value(QStringLiteral("id")).toString())
                        .arg(std::abs(
                                 first.value(QStringLiteral("x")).toDouble() -
                                 second.value(QStringLiteral("x")).toDouble()) *
                             (canvas ? canvas->width() : 1600.0))
                        .arg(std::abs(
                                 first.value(QStringLiteral("y")).toDouble() -
                                 second.value(QStringLiteral("y")).toDouble()) *
                             (canvas ? canvas->height() : 900.0));
            }
          }
          for (const QVariant &componentValue : componentPoints) {
            const QVariantMap component = componentValue.toMap();
            const bool overlapsBusX =
                std::abs(first.value(QStringLiteral("x")).toDouble() -
                         component.value(QStringLiteral("x")).toDouble()) *
                    (canvas ? canvas->width() : 1600.0) <
                99.0;
            const bool overlapsBusY =
                std::abs(first.value(QStringLiteral("y")).toDouble() -
                         component.value(QStringLiteral("y")).toDouble()) *
                    (canvas ? canvas->height() : 900.0) <
                46.0;
            if (overlapsBusX && overlapsBusY) {
              componentRectanglesSeparated = false;
              if (firstComponentCollision.isEmpty())
                firstComponentCollision = QStringLiteral("%1/%2").arg(
                    first.value(QStringLiteral("id")).toString(),
                    component.value(QStringLiteral("id")).toString());
            }
          }
        }
        for (qsizetype i = 0; i < componentPoints.size(); ++i) {
          const QVariantMap first = componentPoints[i].toMap();
          for (qsizetype j = i + 1; j < componentPoints.size(); ++j) {
            const QVariantMap second = componentPoints[j].toMap();
            const bool overlapsX =
                std::abs(first.value(QStringLiteral("x")).toDouble() -
                         second.value(QStringLiteral("x")).toDouble()) *
                    (canvas ? canvas->width() : 1600.0) <
                86.0;
            const bool overlapsY =
                std::abs(first.value(QStringLiteral("y")).toDouble() -
                         second.value(QStringLiteral("y")).toDouble()) *
                    (canvas ? canvas->height() : 900.0) <
                40.0;
            if (overlapsX && overlapsY) {
              componentRectanglesSeparated = false;
              if (firstComponentCollision.isEmpty())
                firstComponentCollision = QStringLiteral("%1/%2").arg(
                    first.value(QStringLiteral("id")).toString(),
                    second.value(QStringLiteral("id")).toString());
            }
          }
        }
      }
      const bool canvasReady =
          controller.templateId() == templateId && canvas &&
          canvas->isVisible() && hitArea && hitArea->isVisible() != isIeee9 &&
          busRepeater && componentRepeater &&
          (isIeee9
               ? expectedBuses == 9 &&
                     busRepeater->property("count").toInt() == 9 &&
                     componentRepeater->property("count").toInt() > 0
               : expectedBuses ==
                         (templateId == QStringLiteral("ieee118") ? 118 : 39) &&
                     busRectanglesSeparated && componentsHaveLayout &&
                     componentRectanglesSeparated &&
                     canvas->width() >= (templateId == QStringLiteral("ieee118")
                                             ? 5720
                                             : 3640) &&
                     canvas->height() >=
                         (templateId == QStringLiteral("ieee118") ? 3960
                                                                  : 2160) &&
                     canvas->property("overviewComponentCount").toInt() >
                         expectedBuses &&
                     busRepeater->property("count").toInt() == 0 &&
                     componentRepeater->property("count").toInt() == 0);
      if (!canvasReady)
        failures.push_back(
            QStringLiteral("%1 (%2x%3, %4 blocks, buses=%5, visible=%6, "
                           "hit-area=%7, repeaters=%8/%9, buses-separated=%10, "
                           "components-present=%11, components-separated=%12, "
                           "positions=%13, routes=%14, missing=%15, "
                           "bus-collision=%16, component-collision=%17)")
                .arg(templateId)
                .arg(canvas ? canvas->width() : 0)
                .arg(canvas ? canvas->height() : 0)
                .arg(canvas ? canvas->property("overviewComponentCount").toInt()
                            : 0)
                .arg(expectedBuses)
                .arg(canvas && canvas->isVisible())
                .arg(hitArea && hitArea->isVisible())
                .arg(busRepeater ? busRepeater->property("count").toInt() : -1)
                .arg(componentRepeater
                         ? componentRepeater->property("count").toInt()
                         : -1)
                .arg(busRectanglesSeparated)
                .arg(componentsHaveLayout)
                .arg(componentRectanglesSeparated)
                .arg(config.value(QStringLiteral("diagramPositions"))
                         .toMap()
                         .size())
                .arg(config.value(QStringLiteral("diagramRoutes"))
                         .toMap()
                         .size())
                .arg(missingComponentIds.join(QLatin1Char(',')))
                .arg(firstBusCollision)
                .arg(firstComponentCollision));
      if (templateId == QStringLiteral("ieee118") && !layoutModesVerified &&
          canvas) {
        for (const QString &layoutName : {QStringLiteral("Left to right"),
                                          QStringLiteral("Top to bottom")}) {
          controller.autoLayoutAsync(layoutName, canvas->width(),
                                     canvas->height());
          bool modeLayoutStarted = false;
          const auto modeDeadline =
              std::chrono::steady_clock::now() + std::chrono::seconds(45);
          while (std::chrono::steady_clock::now() < modeDeadline) {
            QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
            modeLayoutStarted = modeLayoutStarted || controller.layouting();
            if (modeLayoutStarted && !controller.layouting())
              break;
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
          }
          QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
          const QVariantMap modeConfiguration = controller.configuration();
          if (controller.templateId() != QStringLiteral("ieee118") ||
              modeConfiguration.value(QStringLiteral("buses"))
                      .toList()
                      .size() != 118 ||
              modeConfiguration.value(QStringLiteral("diagramPositions"))
                      .toMap()
                      .size() < 200 ||
              controller.layouting())
            failures.push_back(
                QStringLiteral("ieee118 %1 layout (%2 buses, %3 positions, "
                               "busy=%4)")
                    .arg(layoutName)
                    .arg(modeConfiguration.value(QStringLiteral("buses"))
                             .toList()
                             .size())
                    .arg(modeConfiguration
                             .value(QStringLiteral("diagramPositions"))
                             .toMap()
                             .size())
                    .arg(controller.layouting()));
        }
        layoutModesVerified = true;
      }
    }
    QTextStream(stdout) << "Benchmark canvas switching: "
                        << (failures.isEmpty() ? "passed" : "failed");
    if (!failures.isEmpty())
      QTextStream(stdout) << " (canvas failed after: " << failures.join(", ")
                          << ')';
    QTextStream(stdout) << '\n';
    controller.setSymbolStyle(originalBenchmarkSymbolStyle);
    return failures.isEmpty() ? EXIT_SUCCESS : EXIT_FAILURE;
  }
  if (app.arguments().contains(QStringLiteral("--verify-emt3-canvas-ui"))) {
    QTest::qWait(100);
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    QQuickItem *eventsButton =
        window ? findVisualItem(window->contentItem(),
                                QStringLiteral("eventsPanelButton"))
               : nullptr;
    QQuickItem *settingsButton =
        window ? findVisualItem(window->contentItem(),
                                QStringLiteral("settingsPanelButton"))
               : nullptr;
    QQuickItem *simulationMenuButton =
        window ? findVisualItem(window->contentItem(),
                                QStringLiteral("simulationMenuButton"))
               : nullptr;
    QQuickItem *canvas = window
                             ? findVisualItem(window->contentItem(),
                                              QStringLiteral("networkCanvas"))
                             : nullptr;
    QQuickItem *resultsDock =
        window ? findVisualItem(window->contentItem(),
                                QStringLiteral("resultsDock"))
               : nullptr;
    bool eventsPopoverReady = false;
    bool settingsPopoverReady = false;
    bool simulationMenuReady = false;
    if (simulationMenuButton)
      QMetaObject::invokeMethod(simulationMenuButton, "click");
    QCoreApplication::processEvents();
    QObject *simulationMenu =
        window ? window->findChild<QObject *>(QStringLiteral("simulationMenu"))
               : nullptr;
    simulationMenuReady = simulationMenu &&
                          simulationMenu->property("visible").toBool() &&
                          canvas && canvas->isVisible();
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
    settingsPopoverReady = settingsPopup &&
                           settingsPopup->property("visible").toBool() &&
                           canvas && canvas->isVisible() && resultsDock &&
                           resultsDock->isVisible();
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
    QQuickItem *busBlock =
        window ? findVisualItem(window->contentItem(),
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
        updatedBusFontPixels > 0 &&
        updatedBusFontPixels != originalBusFontPixels;
    controller.setCanvasFontScale(originalFontScale);
    controller.setBlockSizeScale(originalBlockScale);
    controller.setTemplateId(QStringLiteral("slack-piline-load"));
    QCoreApplication::processEvents();
    const bool editableNetworkTimingControlsReady = timingControlsVisible();
    controller.setTemplateId(QStringLiteral("emt3-canvas"));
    QTest::qWait(180);
    const bool blankEmtTimingControlsReady = timingControlsVisible();
    bool starterSimulationReady = false;
    QString starterFailure;
    controller.createStarterModel();
    const QVariantMap starterConfiguration = controller.configuration();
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
            QStringLiteral("EMT"), QStringLiteral("emt3-canvas"),
            runnableStarter, std::make_shared<std::atomic_bool>(false));
        const QVariantList starterRawSources =
            starterResult.value(QStringLiteral("rawDataSources")).toList();
        const bool retainedStarterCsv =
            !starterRawSources.isEmpty() &&
            std::all_of(starterRawSources.cbegin(), starterRawSources.cend(),
                        [](const QVariant &source) {
                          const QVariantMap dataSource = source.toMap();
                          return QFileInfo::exists(
                                     dataSource.value(QStringLiteral("path"))
                                         .toString()) &&
                                 dataSource.value(QStringLiteral("sampleCount"))
                                         .toInt() > 1;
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
        starterComponents[0]
                .toMap()
                .value(QStringLiteral("title"))
                .toString() == QStringLiteral("Grid source");
    controller.createNewModel();
    controller.runSimulation();
    const bool invalidEmtCaseRejected =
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
    const int catalogCount = controller.emt3Components().size();
    const bool paletteReady =
        palette && canvas &&
        palette->property("count").toInt() == catalogCount + 1 &&
        findVisualItem(window->contentItem(),
                       QStringLiteral("componentPaletteBlock-bus"));
    const QString bus1 =
        controller.createComponent(QStringLiteral("bus"), 0.35, 0.5);
    const QString bus2 =
        controller.createComponent(QStringLiteral("bus"), 0.65, 0.5);
    const QString source = controller.createComponent(
        QStringLiteral("network-injection"), 0.2, 0.5);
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
    controller.connectComponent(QStringLiteral("network-injection"), source,
                                bus1, 0);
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
    controller.connectComponent(QStringLiteral("vsi-state-space"),
                                stateSpaceVsi, bus2, 0);
    controller.connectComponent(
        QStringLiteral("synchronous-generator-transient-stability"),
        transientStabilityGenerator, bus2, 0);
    controller.connectComponent(QStringLiteral("synchronous-generator-4vbr"),
                                reducedOrderVbrGenerator, bus2, 0);
    controller.connectComponent(QStringLiteral("vsi-voltage-control-vco"),
                                voltageControlVco, bus2, 0);
    controller.connectComponent(QStringLiteral("ssn-inductor"), ssnInductor,
                                bus2, 0);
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
    auto contextCanReceive = [window](const QString &id, const QString &kind,
                                      const QString &eventType) {
      window->setProperty("contextComponent",
                          QVariantMap{{QStringLiteral("id"), id},
                                      {QStringLiteral("kind"), kind},
                                      {QStringLiteral("emt3"), true},
                                      {QStringLiteral("removable"), true}});
      QVariant supported;
      return QMetaObject::invokeMethod(window, "contextComponentSupportsEvent",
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
    controller.setComponentValue(QStringLiteral("ssn-inductor"), ssnInductor,
                                 QStringLiteral("inductanceH"), 0.5);
    controller.setComponentValue(QStringLiteral("ssn-capacitor"), ssnCapacitor,
                                 QStringLiteral("capacitanceF"), 10e-6);
    controller.setComponentValue(QStringLiteral("ssn-impedance-load"),
                                 ssnImpedanceLoad,
                                 QStringLiteral("activePowerW"), 1000.0);
    controller.setComponentValue(QStringLiteral("ssn-pi-line"), ssnPiLine,
                                 QStringLiteral("inductanceH"), 0.0001);
    controller.setComponentValue(QStringLiteral("ssn-rlc"), ssnRlc,
                                 QStringLiteral("resistanceOhm"), 10.0);
    controller.setComponentValue(QStringLiteral("ssn-rlc"), ssnRlc,
                                 QStringLiteral("inductanceH"), 0.05);
    controller.setComponentValue(QStringLiteral("ssn-rlc"), ssnRlc,
                                 QStringLiteral("capacitanceF"), 15e-6);
    controller.setComponentValue(QStringLiteral("vsi-average-dq"), averageDqVsi,
                                 QStringLiteral("activePowerW"), 1000.0);
    controller.setComponentValue(QStringLiteral("vsi-state-space"),
                                 stateSpaceVsi,
                                 QStringLiteral("filterInductanceH"), 1.5e-3);
    controller.setComponentValue(
        QStringLiteral("synchronous-generator-transient-stability"),
        transientStabilityGenerator, QStringLiteral("transientReactancePu"),
        0.3);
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
    const QString editableTransformer =
        controller.createComponent(QStringLiteral("transformer"), 0.55, 0.5);
    controller.setComponentValue(
        QStringLiteral("transformer"), editableTransformer,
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
      if (component.value(QStringLiteral("id")).toString() !=
          editableTransformer)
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
        generatedSource.contains(QStringLiteral("EMT::Ph3::GFL")) &&
        generatedSource.contains(QStringLiteral("EMT::Ph3::SSN_GFL")) &&
        generatedSource.contains(QStringLiteral("EMT::Ph3::SSN_GFL_Split")) &&
        generatedSource.contains(
            QStringLiteral("EMT::Ph3::AvVoltageSourceInverterDQ")) &&
        generatedSource.contains(
            QStringLiteral("EMT::Ph3::AvVoltSourceInverterStateSpace")) &&
        generatedSource.contains(QStringLiteral("0.0015")) &&
        generatedSource.contains(
            QStringLiteral("EMT::Ph3::SynchronGeneratorTrStab")) &&
        generatedSource.contains(
            QStringLiteral("EMT::Ph3::SynchronGenerator4OrderVBR")) &&
        generatedSource.contains(
            QStringLiteral("setOperationalParametersPerUnit")) &&
        generatedSource.contains(
            QStringLiteral("EMT::Ph3::VSIVoltageControlVCO")) &&
        generatedSource.contains(
            QStringLiteral("Matrix::Identity(3, 3) * 0.5")) &&
        generatedSource.contains(
            QStringLiteral("Matrix::Identity(3, 3) * 1.0000000000000001e-05"));
    const bool passed =
        simulationMenuReady && starterModelReady && starterSimulationReady &&
        ieee9TimingControlsReady && editableNetworkTimingControlsReady &&
        blankEmtTimingControlsReady && eventsPopoverReady &&
        settingsPopoverReady && invalidEmtCaseRejected &&
        canvasAppearanceApplied && paletteReady && topologyReady &&
        ssnBlocksReady && ratioFollowsWindingVoltages &&
        inconsistentRatioRejected && caseRoundTripPassed &&
        !ssnImpedanceLoad.isEmpty() && !ssnPiLine.isEmpty() &&
        !ssnRlc.isEmpty() && !ssnGfm.isEmpty() && !gfl.isEmpty() &&
        !ssnGfl.isEmpty() && !ssnGflSplit.isEmpty() &&
        !averageDqVsi.isEmpty() && !transientStabilityGenerator.isEmpty() &&
        !stateSpaceVsi.isEmpty() && !reducedOrderVbrGenerator.isEmpty() &&
        !voltageControlVco.isEmpty() && contextLoadEventsReady &&
        contextGeneratorEventsReady && contextInverterEventsReady &&
        contextSwitchEventsReady;
    const QString testError =
        QStringLiteral("std::runtime_error: diagnostics remain complete across "
                       "wrapped detail text: ") +
        QString(900, QLatin1Char('x'));
    controller.reportError(QStringLiteral("Verification error dialog"),
                           testError,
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
        errorDetailsToggle && !logs.isEmpty() &&
        logs.front().contains(testError);
    if (errorDialog)
      QMetaObject::invokeMethod(errorDialog, "close");
    const bool completePassed = passed && errorDialogReady;
    QTextStream(stdout)
        << "Blank EMT canvas UI: " << (completePassed ? "passed" : "failed")
        << " (" << catalogCount << " EMT components, "
        << controller.configuration()
               .value(QStringLiteral("buses"))
               .toList()
               .size()
        << " connected buses; top timing controls IEEE9/editable/EMT "
        << (ieee9TimingControlsReady && editableNetworkTimingControlsReady &&
                    blankEmtTimingControlsReady
                ? "passed"
                : "failed")
        << "; Events and Settings popovers "
        << (eventsPopoverReady && settingsPopoverReady ? "passed" : "failed")
        << "; Simulation menu " << (simulationMenuReady ? "passed" : "failed")
        << "; guided EMT/PF initialization and plots "
        << (starterSimulationReady ? "passed" : "failed")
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
        << "; SSN passive blocks "
        << (ssnBlocksReady ? "wired and generated" : "missing")
        << "; SSN impedance load "
        << (!ssnImpedanceLoad.isEmpty() ? "generated" : "missing")
        << "; SSN PiLine " << (!ssnPiLine.isEmpty() ? "generated" : "missing")
        << "; SSN series RLC " << (!ssnRlc.isEmpty() ? "generated" : "missing")
        << "; SSN GFM " << (!ssnGfm.isEmpty() ? "generated" : "missing")
        << "; GFL family "
        << (!gfl.isEmpty() && !ssnGfl.isEmpty() && !ssnGflSplit.isEmpty()
                ? "generated"
                : "missing")
        << "; average-value VSI "
        << (!averageDqVsi.isEmpty() ? "generated" : "missing")
        << "; state-space VSI "
        << (!stateSpaceVsi.isEmpty() ? "generated" : "missing")
        << "; transient-stability generator "
        << (!transientStabilityGenerator.isEmpty() ? "generated" : "missing")
        << "; fourth-order VBR generator "
        << (!reducedOrderVbrGenerator.isEmpty() ? "generated" : "missing")
        << "; voltage-control VCO "
        << (!voltageControlVco.isEmpty() ? "generated" : "missing")
        << "; component context events for loads/generators/inverters/switches "
        << (contextLoadEventsReady && contextGeneratorEventsReady &&
                    contextInverterEventsReady && contextSwitchEventsReady
                ? "passed"
                : "failed")
        << "; full error popup/log " << (errorDialogReady ? "passed" : "failed")
        << ")\n";
    return completePassed ? EXIT_SUCCESS : EXIT_FAILURE;
  }
  if (app.arguments().contains(
          QStringLiteral("--verify-large-network-interactions"))) {
    controller.setTemplateId(QStringLiteral("ieee39"));
    const auto layoutDeadline =
        std::chrono::steady_clock::now() + std::chrono::seconds(20);
    while (controller.layouting() &&
           std::chrono::steady_clock::now() < layoutDeadline) {
      QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    QQuickItem *canvas = window
                             ? findVisualItem(window->contentItem(),
                                              QStringLiteral("networkCanvas"))
                             : nullptr;
    QQuickItem *viewport =
        window ? findVisualItem(window->contentItem(),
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
    QVariant collapsedValue;
    QMetaObject::invokeMethod(
        window, "paletteGroupCollapsed", Q_RETURN_ARG(QVariant, collapsedValue),
        Q_ARG(QVariant, QVariant(QStringLiteral("Sources"))));
    if (collapsedValue.toBool())
      QMetaObject::invokeMethod(
          window, "togglePaletteGroup",
          Q_ARG(QVariant, QVariant(QStringLiteral("Sources"))));
    QCoreApplication::processEvents();
    QTest::qWait(60);
    QQuickItem *source = findVisualItem(
        window->contentItem(),
        QStringLiteral("componentPaletteBlock-controlled-current-source"));
    if (!source) {
      QTextStream(stderr) << "Large network interaction verification: source "
                             "palette item missing\n";
      return EXIT_FAILURE;
    }
    const qsizetype before = controller.configuration()
                                 .value(QStringLiteral("emt3Components"))
                                 .toList()
                                 .size();
    const QPoint target = viewport
                              ->mapToScene(QPointF(viewport->width() * 0.62,
                                                   viewport->height() * 0.58))
                              .toPoint();
    const QPoint start =
        source->mapToScene(QPointF(source->width() / 2, source->height() / 2))
            .toPoint();
    QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, start);
    for (int step = 1; step <= 8; ++step) {
      const QPoint point = start + (target - start) * step / 8;
      QMouseEvent moveEvent(QEvent::MouseMove, QPointF(point),
                            QPointF(window->mapToGlobal(point)), Qt::NoButton,
                            Qt::LeftButton, Qt::NoModifier);
      QCoreApplication::sendEvent(window, &moveEvent);
      QTest::qWait(12);
    }
    QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, target);
    QTest::qWait(120);
    QVariant blocksValue;
    const bool blocksRead = QMetaObject::invokeMethod(
        window, "componentBlocks", Q_RETURN_ARG(QVariant, blocksValue));
    const QVariantList blocks = blocksValue.toList();
    QVariantMap addedBlock;
    for (const QVariant &value : blocks) {
      const QVariantMap block = value.toMap();
      if (block.value(QStringLiteral("kind")).toString() ==
              QStringLiteral("controlled-current-source") &&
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
    const bool paletteDropWorked =
        blocksRead &&
        before + 1 == controller.configuration()
                          .value(QStringLiteral("emt3Components"))
                          .toList()
                          .size() &&
        !addedBlock.isEmpty();
    QObject *contextMenu =
        window->findChild<QObject *>(QStringLiteral("componentContextMenu"));
    QObject *removeAction = window->findChild<QObject *>(
        QStringLiteral("contextDeleteComponentAction"));
    bool contextMenuOpened = false;
    bool contextMenuVisible = false;
    QString selectedId;
    if (!addedBlock.isEmpty() && contextMenu) {
      const QPoint componentPosition =
          hitArea
              ->mapToScene(
                  QPointF(addedBlock.value(QStringLiteral("x")).toDouble() *
                              canvas->width(),
                          addedBlock.value(QStringLiteral("y")).toDouble() *
                              canvas->height()))
              .toPoint();
      QTest::mouseClick(window, Qt::RightButton, Qt::NoModifier,
                        componentPosition);
      QCoreApplication::processEvents();
      QTest::qWait(50);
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
    auto *removeActionItem = qobject_cast<QQuickItem *>(removeAction);
    const QString duplicateId = controller.duplicateComponent(
        addedBlock.value(QStringLiteral("id")).toString(), 0.67, 0.62);
    const QString deleteKeyId = controller.duplicateComponent(
        addedBlock.value(QStringLiteral("id")).toString(), 0.72, 0.67);
    bool menuRemovalWorked = false;
    if (removeActionAvailable && removeActionItem && !duplicateId.isEmpty()) {
      const QPoint removeActionPosition =
          removeActionItem
              ->mapToScene(QPointF(removeActionItem->width() / 2,
                                   removeActionItem->height() / 2))
              .toPoint();
      QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                        removeActionPosition);
      QCoreApplication::processEvents();
      const QVariantList afterMenuRemoval =
          controller.configuration()
              .value(QStringLiteral("emt3Components"))
              .toList();
      menuRemovalWorked = std::none_of(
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
    QObject *canvasAddAction = window->findChild<QObject *>(
        QStringLiteral("canvasAddComponentAction"));
    bool canvasMenuRemainsDistinct = false;
    if (canvasMenu && canvasAddAction) {
      const QPoint emptyCanvasPosition =
          hitArea->mapToScene(QPointF(8, 8)).toPoint();
      QTest::mouseClick(window, Qt::RightButton, Qt::NoModifier,
                        emptyCanvasPosition);
      QCoreApplication::processEvents();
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
    const bool passed =
        paletteDropWorked && contextMenuOpened &&
        selectedId == addedBlock.value(QStringLiteral("id")).toString() &&
        removeActionAvailable && menuRemovalWorked && keyboardRemovalWorked &&
        canvasMenuRemainsDistinct;
    QTextStream(stdout) << "IEEE 39 palette drop and component context menu: "
                        << (passed ? "passed" : "failed") << " (model drop "
                        << (paletteDropWorked ? "passed" : "failed")
                        << ", context menu "
                        << (contextMenuOpened ? "passed" : "failed")
                        << ", remove menu "
                        << (menuRemovalWorked ? "passed" : "failed")
                        << ", Backspace "
                        << (keyboardRemovalWorked ? "passed" : "failed")
                        << ", empty-canvas menu "
                        << (canvasMenuRemainsDistinct ? "passed" : "failed")
                        << ", item "
                        << addedBlock.value(QStringLiteral("id")).toString()
                        << ", selected " << selectedId << ", menu visible "
                        << contextMenuVisible << ")\n";
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
  }
  if (app.arguments().contains(QStringLiteral("--verify-component-drop"))) {
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    if (!window) {
      QTextStream(stderr) << "Component drop verification: no Quick window\n";
      return EXIT_FAILURE;
    }
    window->requestActivate();
    QTest::qWait(150);
    const bool networkFolderOpened = QMetaObject::invokeMethod(
        window, "togglePaletteGroup",
        Q_ARG(QVariant, QVariant(QStringLiteral("Network"))));
    QVariant networkCollapsed;
    QMetaObject::invokeMethod(
        window, "paletteGroupCollapsed",
        Q_RETURN_ARG(QVariant, networkCollapsed),
        Q_ARG(QVariant, QVariant(QStringLiteral("Network"))));
    QCoreApplication::processEvents();
    QTest::qWait(80);
    QQuickItem *source = findVisualItem(
        window->contentItem(), QStringLiteral("componentPaletteBlock-bus"));
    QQuickItem *canvas =
        findVisualItem(window->contentItem(), QStringLiteral("networkCanvas"));
    QQuickItem *viewport =
        findVisualItem(window->contentItem(), QStringLiteral("canvasViewport"));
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
        QTextStream(stderr)
            << " paletteCount=" << palette->property("count").toInt()
            << " visible=" << palette->property("visible").toBool();
      QTextStream(stderr) << " template=" << controller.templateId() << "\n";
      return EXIT_FAILURE;
    }
    QVariant searchBusResult, searchComponentResult;
    const bool searchBusInvoked = QMetaObject::invokeMethod(
        window, "findCanvasComponent", Q_RETURN_ARG(QVariant, searchBusResult),
        Q_ARG(QVariant, QStringLiteral("BUS5")));
    const bool busSearchSelected =
        searchBusInvoked && searchBusResult.toBool() &&
        window->property("selectedBusId").toString() == QStringLiteral("BUS5");
    const bool searchComponentInvoked =
        QMetaObject::invokeMethod(window, "findCanvasComponent",
                                  Q_RETURN_ARG(QVariant, searchComponentResult),
                                  Q_ARG(QVariant, QStringLiteral("baseLoad5")));
    const bool componentSearchSelected =
        searchComponentInvoked && searchComponentResult.toBool() &&
        window->property("selectedComponentId").toString() ==
            QStringLiteral("baseLoad5");
    const qsizetype before = controller.configuration()
                                 .value(QStringLiteral("layoutBuses"))
                                 .toList()
                                 .size();
    const QPoint to = viewport
                          ->mapToScene(QPointF(viewport->width() * 0.55,
                                               viewport->height() * 0.55))
                          .toPoint();
    auto dragPaletteItem = [window](QQuickItem *item, const QPoint &target) {
      const QPoint start =
          item->mapToScene(QPointF(item->width() / 2, item->height() / 2))
              .toPoint();
      QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, start);
      QTest::qWait(80);
      for (int step = 1; step <= 6; ++step) {
        const QPoint point = start + (target - start) * step / 6;
        QMouseEvent moveEvent(QEvent::MouseMove, QPointF(point),
                              QPointF(window->mapToGlobal(point)), Qt::NoButton,
                              Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(window, &moveEvent);
        QTest::qWait(15);
      }
      QTest::qWait(80);
      QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, target);
      QTest::qWait(100);
    };
    dragPaletteItem(source, to);
    const qsizetype after = controller.configuration()
                                .value(QStringLiteral("layoutBuses"))
                                .toList()
                                .size();
    QMetaObject::invokeMethod(
        window, "togglePaletteGroup",
        Q_ARG(QVariant, QVariant(QStringLiteral("Sources"))));
    QCoreApplication::processEvents();
    QTest::qWait(80);
    QQuickItem *componentSource = findVisualItem(
        window->contentItem(),
        QStringLiteral("componentPaletteBlock-controlled-current-source"));
    const qsizetype beforeComponents =
        controller.configuration()
            .value(QStringLiteral("emt3Components"))
            .toList()
            .size();
    if (componentSource) {
      const QPoint loadTarget =
          viewport
              ->mapToScene(
                  QPointF(viewport->width() * 0.65, viewport->height() * 0.65))
              .toPoint();
      dragPaletteItem(componentSource, loadTarget);
    }
    const qsizetype afterComponents =
        controller.configuration()
            .value(QStringLiteral("emt3Components"))
            .toList()
            .size();
    QObject *addComponentAction = window->findChild<QObject *>(
        QStringLiteral("canvasAddComponentAction"));
    window->setProperty("contextCanvasPosition",
                        QVariant::fromValue(QPointF(0.72, 0.38)));
    const bool placementStarted =
        QMetaObject::invokeMethod(window, "beginPalettePlacementAtContext");
    const bool palettePlacementArmed =
        placementStarted &&
        window->property("awaitingPaletteComponent").toBool();
    QVariant placedComponentId;
    const bool placementFinished = QMetaObject::invokeMethod(
        window, "finishPalettePlacementAtContext",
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
    window->setProperty(
        "contextComponent",
        QVariant::fromValue(
            QVariantMap{{QStringLiteral("id"), placedComponentId},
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
        window, "pasteCopiedComponentAt",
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
        window->property("selectedComponentId").toString() ==
            pastedComponentId.toString();
    auto busX = [&controller]() {
      for (const QVariant &value : controller.configuration()
                                       .value(QStringLiteral("layoutBuses"))
                                       .toList()) {
        const QVariantMap bus = value.toMap();
        if (bus.value(QStringLiteral("id")).toString() ==
            QStringLiteral("BUS10"))
          return bus.value(QStringLiteral("x")).toDouble();
      }
      return -1.0;
    };
    const double busXBeforeDrag = busX();
    QQuickItem *busItem = findVisualItem(window->contentItem(),
                                         QStringLiteral("networkBus-BUS10"));
    bool dragPreviewStayedLocal = false;
    bool dragCommittedOnRelease = false;
    QVariantMap releasedDragPreview;
    if (busItem) {
      const QPoint start =
          busItem
              ->mapToScene(QPointF(busItem->width() / 2, busItem->height() / 2))
              .toPoint();
      const QPoint target = start + QPoint(42, 24);
      QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, start);
      QTest::qWait(80);
      QMouseEvent moveEvent(QEvent::MouseMove, QPointF(target),
                            QPointF(window->mapToGlobal(target)), Qt::NoButton,
                            Qt::LeftButton, Qt::NoModifier);
      QCoreApplication::sendEvent(window, &moveEvent);
      QTest::qWait(60);
      const QVariantMap dragState = window->property("dragPreview").toMap();
      dragPreviewStayedLocal =
          !dragState.isEmpty() && std::abs(busX() - busXBeforeDrag) < 1e-9;
      QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, target);
      QTest::qWait(100);
      releasedDragPreview = window->property("dragPreview").toMap();
      dragCommittedOnRelease = releasedDragPreview.isEmpty() &&
                               std::abs(busX() - busXBeforeDrag) > 1e-4;
    }
    const bool passed = busSearchSelected && componentSearchSelected &&
                        after == before + 1 && componentSource &&
                        afterComponents == beforeComponents + 1 &&
                        addComponentAction && palettePlacementArmed &&
                        palettePlacementFinished && pasteActionsAvailable &&
                        componentPasteWorks && busItem &&
                        dragPreviewStayedLocal && dragCommittedOnRelease;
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
        << "; actions=" << pasteActionsAvailable
        << ", operation=" << pasteInvoked
        << ", copied=" << placedComponentId.toString()
        << ", pasted=" << pastedComponentId.toString()
        << ", model=" << pastedComponentCorrectly << ", selected="
        << (window->property("selectedComponentId").toString() ==
            pastedComponentId.toString())
        << ")"
        << " (buses " << before << " -> " << after << ", components "
        << beforeComponents << " -> " << afterComponents << ")\n"
        << "Live wire drag preview: "
        << (dragPreviewStayedLocal && dragCommittedOnRelease ? "passed"
                                                             : "failed")
        << " (wire preview during drag; model commit on release)\n";
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
  }
  if (app.arguments().contains(
          QStringLiteral("--verify-emt-simulation-matrix"))) {
    struct Scenario {
      QString name;
      std::function<void()> build;
    };
    const auto addBus = [&controller](double x, double y) {
      return controller.createComponent(QStringLiteral("bus"), x, y);
    };
    const auto addComponent = [&controller](const char *kind, double x,
                                            double y) {
      return controller.createComponent(QString::fromLatin1(kind), x, y);
    };
    const auto connect = [&controller](const char *kind,
                                       const QString &component,
                                       const QString &bus, int port) {
      controller.connectComponent(QString::fromLatin1(kind), component, bus,
                                  port);
    };
    const auto connectTwo = [&controller](
                                const char *kind, const QString &component,
                                const QString &from, const QString &to) {
      controller.connectComponent(QString::fromLatin1(kind), component, from,
                                  0);
      controller.connectComponent(QString::fromLatin1(kind), component, to, 1);
    };
    const QList<Scenario> scenarios{
        {QStringLiteral("single-bus source and PQ load"),
         [&]() {
           const QString bus = addBus(0.5, 0.5);
           const QString source = addComponent("voltage-source", 0.2, 0.5);
           const QString load = addComponent("pq-load", 0.8, 0.5);
           connect("voltage-source", source, bus, 0);
           connect("pq-load", load, bus, 0);
           const int eventIndex = controller.addCanvasEvent("load-step");
           controller.updateCanvasEvent(eventIndex, "timeSeconds", 1e-4);
           controller.updateCanvasEvent(eventIndex, "target", load);
           controller.updateCanvasEvent(eventIndex, "value", 45000.0);
         }},
        {QStringLiteral("voltage source, PiLine and PQ load"),
         [&]() {
           const QString bus1 = addBus(0.25, 0.5);
           const QString bus2 = addBus(0.75, 0.5);
           const QString source = addComponent("voltage-source", 0.15, 0.5);
           const QString line = addComponent("pi-line", 0.5, 0.5);
           const QString load = addComponent("pq-load", 0.85, 0.5);
           connect("voltage-source", source, bus1, 0);
           connectTwo("pi-line", line, bus1, bus2);
           connect("pq-load", load, bus2, 0);
         }},
        {QStringLiteral("source, line, closed switch and RX load"),
         [&]() {
           const QString bus1 = addBus(0.18, 0.5);
           const QString bus2 = addBus(0.5, 0.5);
           const QString bus3 = addBus(0.82, 0.5);
           const QString source = addComponent("voltage-source", 0.1, 0.25);
           const QString line = addComponent("pi-line", 0.35, 0.5);
           const QString sw = addComponent("series-switch", 0.65, 0.5);
           const QString load = addComponent("rx-load", 0.9, 0.5);
           connect("voltage-source", source, bus1, 0);
           connectTwo("pi-line", line, bus1, bus2);
           connectTwo("series-switch", sw, bus2, bus3);
           connect("rx-load", load, bus3, 0);
           const int eventIndex = controller.addCanvasEvent("switch");
           controller.updateCanvasEvent(eventIndex, "timeSeconds", 1e-4);
           controller.updateCanvasEvent(eventIndex, "target", sw);
           controller.updateCanvasEvent(eventIndex, "value", false);
         }},
        {QStringLiteral("source, transformer and PQ load"),
         [&]() {
           const QString high = addBus(0.25, 0.5);
           const QString low = addBus(0.75, 0.5);
           const QString source = addComponent("voltage-source", 0.15, 0.5);
           const QString transformer = addComponent("transformer", 0.5, 0.5);
           const QString load = addComponent("pq-load", 0.85, 0.5);
           connect("voltage-source", source, high, 0);
           connectTwo("transformer", transformer, high, low);
           connect("pq-load", load, low, 0);
         }},
        {QStringLiteral("grounded resistor, source and PQ load"),
         [&]() {
           const QString bus = addBus(0.5, 0.5);
           const QString source = addComponent("voltage-source", 0.2, 0.5);
           const QString resistor = addComponent("resistor", 0.5, 0.25);
           const QString load = addComponent("pq-load", 0.8, 0.5);
           connect("voltage-source", source, bus, 0);
           connect("resistor", resistor, bus, 0);
           connect("pq-load", load, bus, 0);
         }},
        {QStringLiteral("source-free grid-forming inverter and PQ load"),
         [&]() {
           const QString bus = addBus(0.5, 0.5);
           const QString gfm = addComponent("ssn-gfm", 0.25, 0.5);
           const QString load = addComponent("pq-load", 0.75, 0.5);
           controller.setComponentValue("ssn-gfm", gfm, "virtualInertia", 0.3);
           controller.setComponentValue("ssn-gfm", gfm, "dampingCoefficient",
                                        24.5);
           controller.setComponentValue("ssn-gfm", gfm, "voltageDroopGain",
                                        0.08);
           controller.setComponentValue("ssn-gfm", gfm, "reactiveIntegralGain",
                                        0.35);
           controller.setComponentValue("ssn-gfm", gfm,
                                        "reactivePowerDroopGain", 0.07);
           controller.setComponentValue("ssn-gfm", gfm, "reactiveDroopCutoffHz",
                                        12.0);
           connect("ssn-gfm", gfm, bus, 0);
           connect("pq-load", load, bus, 0);
         }},
        {QStringLiteral("source-free synchronous generator and load"), [&]() {
           const QString bus = addBus(0.5, 0.5);
           const QString generator =
               addComponent("synchronous-generator-ideal", 0.25, 0.5);
           const QString load = addComponent("pq-load", 0.75, 0.5);
           connect("synchronous-generator-ideal", generator, bus, 0);
           connect("pq-load", load, bus, 0);
         }}};
    QStringList passedScenarios;
    QStringList failedScenarios;
    for (const Scenario &scenario : scenarios) {
      controller.createNewModel();
      controller.setMode(QStringLiteral("EMT"));
      controller.setConfigurationValue(QStringLiteral("timeStepSeconds"),
                                       50e-6);
      controller.setConfigurationValue(QStringLiteral("simulationTimeSeconds"),
                                       0.02);
      scenario.build();
      bool propertiesPanelWorked = true;
      int visibleGfmProperties = 0;
      if (scenario.name.contains(QStringLiteral("grid-forming inverter"))) {
        auto *window =
            qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        const QVariantList components =
            controller.configuration()
                .value(QStringLiteral("emt3Components"))
                .toList();
        QString gfmId;
        for (const QVariant &value : components) {
          const QVariantMap component = value.toMap();
          if (component.value(QStringLiteral("kind")).toString() ==
              QStringLiteral("ssn-gfm"))
            gfmId = component.value(QStringLiteral("id")).toString();
        }
        if (window) {
          window->setWidth(1200);
          window->setProperty("selectedComponentId", gfmId);
          window->setProperty("selectedComponentKind",
                              QStringLiteral("ssn-gfm"));
        }
        QCoreApplication::processEvents();
        for (const QString &key : {QStringLiteral("virtualInertia"),
                                   QStringLiteral("dampingCoefficient"),
                                   QStringLiteral("voltageDroopGain"),
                                   QStringLiteral("reactiveIntegralGain"),
                                   QStringLiteral("reactivePowerDroopGain"),
                                   QStringLiteral("reactiveDroopCutoffHz")}) {
          QQuickItem *field =
              window ? findVisualItem(window->contentItem(),
                                      QStringLiteral("gfmParameter_") + key)
                     : nullptr;
          if (field)
            ++visibleGfmProperties;
          propertiesPanelWorked = propertiesPanelWorked && field &&
                                  field->property("visible").toBool();
        }
      }
      QObject *eventsPopup = nullptr;
      bool eventPanelWorked = true;
      if (!controller.configuration()
               .value(QStringLiteral("events"))
               .toList()
               .isEmpty()) {
        auto *window =
            qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QQuickItem *eventsButton =
            window ? findVisualItem(window->contentItem(),
                                    QStringLiteral("eventsPanelButton"))
                   : nullptr;
        if (eventsButton)
          QMetaObject::invokeMethod(eventsButton, "click");
        QCoreApplication::processEvents();
        eventsPopup =
            window ? window->findChild<QObject *>(QStringLiteral("eventsPopup"))
                   : nullptr;
        QQuickItem *canvas =
            window ? findVisualItem(window->contentItem(),
                                    QStringLiteral("networkCanvas"))
                   : nullptr;
        QQuickItem *resultsDock =
            window ? findVisualItem(window->contentItem(),
                                    QStringLiteral("resultsDock"))
                   : nullptr;
        eventPanelWorked = eventsPopup &&
                           eventsPopup->property("visible").toBool() &&
                           canvas && canvas->isVisible() && resultsDock &&
                           resultsDock->isVisible();
      }
      QEventLoop runLoop;
      QTimer timeout;
      timeout.setSingleShot(true);
      QObject::connect(&controller, &GuiController::runningChanged, &runLoop,
                       [&controller, &runLoop]() {
                         if (!controller.running())
                           runLoop.quit();
                       });
      QObject::connect(&timeout, &QTimer::timeout, &runLoop, &QEventLoop::quit);
      controller.runSimulation();
      if (controller.running()) {
        timeout.start(120000);
        runLoop.exec();
      }
      const QVariantMap results = controller.results();
      const QVariantList plotSeries =
          results.value(QStringLiteral("plotSeries")).toList();
      const bool hasRmsVoltagePu = std::any_of(
          plotSeries.cbegin(), plotSeries.cend(), [](const QVariant &entry) {
            const QVariantMap series = entry.toMap();
            return series.value(QStringLiteral("unit")).toString() ==
                       QStringLiteral("pu") &&
                   series.value(QStringLiteral("name"))
                       .toString()
                       .contains(QStringLiteral("Voltage RMS"));
          });
      const bool hasPlottedResults =
          eventPanelWorked && propertiesPanelWorked && !controller.running() &&
          results.value(QStringLiteral("sampleCount")).toInt() > 1 &&
          !plotSeries.isEmpty() && hasRmsVoltagePu;
      if (hasPlottedResults)
        passedScenarios.push_back(scenario.name);
      else {
        const QStringList activity = controller.logs();
        const QStringList recentActivity =
            activity.mid(qMax(0, activity.size() - 12));
        const QString failure =
            QStringLiteral("%1: %2\nStatus: %3\nSamples: %4\nSignals: %5\n"
                           "Event panel: %6\nRecent activity:\n%7")
                .arg(scenario.name, controller.errorDetails(),
                     controller.status())
                .arg(results.value(QStringLiteral("sampleCount")).toInt())
                .arg(
                    results.value(QStringLiteral("plotSeries")).toList().size())
                .arg(eventPanelWorked ? QStringLiteral("visible")
                                      : QStringLiteral("not visible"),
                     recentActivity.join(QLatin1Char('\n')));
        failedScenarios.push_back(failure);
        if (!propertiesPanelWorked)
          failedScenarios.last().append(
              QStringLiteral("\nGFM droop properties: found %1 of 6")
                  .arg(visibleGfmProperties));
        if (QObject *dialog =
                engine.rootObjects().first()->findChild<QObject *>(
                    QStringLiteral("simulationErrorDialog")))
          QMetaObject::invokeMethod(dialog, "close");
      }
      if (timeout.isActive())
        timeout.stop();
      if (eventsPopup)
        QMetaObject::invokeMethod(eventsPopup, "close");
    }
    controller.createNewModel();
    controller.setMode(QStringLiteral("EMT"));
    const QString invalidBus = addBus(0.5, 0.5);
    const QString invalidSource = addComponent("voltage-source", 0.2, 0.5);
    const QString disconnectedLoad = addComponent("pq-load", 0.8, 0.5);
    connect("voltage-source", invalidSource, invalidBus, 0);
    Q_UNUSED(disconnectedLoad);
    controller.runSimulation();
    const bool usefulFailure =
        !controller.running() &&
        controller.errorDetails().contains(QStringLiteral("pq-load_1")) &&
        !controller.logs().isEmpty() &&
        controller.logs().first().contains(QStringLiteral("pq-load_1"));
    if (QObject *dialog = engine.rootObjects().first()->findChild<QObject *>(
            QStringLiteral("simulationErrorDialog")))
      QMetaObject::invokeMethod(dialog, "close");
    QTextStream output(passedScenarios.isEmpty() ? stderr : stdout);
    output << "GUI EMT simulation matrix: "
           << (failedScenarios.isEmpty() && usefulFailure ? "passed" : "failed")
           << " (" << passedScenarios.size() << "/" << scenarios.size()
           << " produced plotted results)\n"
           << "  " << (usefulFailure ? "PASS" : "FAIL")
           << "  disconnected load gives actionable validation\n";
    if (!usefulFailure)
      output << "  validation details: " << controller.errorDetails() << '\n';
    for (const QString &name : passedScenarios)
      output << "  PASS  " << name << '\n';
    for (const QString &name : failedScenarios)
      output << "  FAIL  " << name << '\n';
    return failedScenarios.isEmpty() && usefulFailure ? EXIT_SUCCESS
                                                      : EXIT_FAILURE;
  }
#endif
  // The default IEEE9 template starts with its ready-made results. When a
  // standalone C++ example is opened directly, keep its native topology
  // preview visible and wait for the user's Run action.
  if (singleInstance)
    singleInstance->setActivationHandler([&engine]() {
      if (engine.rootObjects().isEmpty())
        return;
      if (auto *window =
              qobject_cast<QQuickWindow *>(engine.rootObjects().first())) {
        if (!window->isVisible() || window->visibility() == QWindow::Minimized)
          window->showNormal();
        window->raise();
        window->requestActivate();
      }
    });
  if (!automatedLaunch) {
    QObject::connect(&app, &QCoreApplication::aboutToQuit, &app, []() {
      GuiOutputRetention::prune(
          QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
    });
  }
  if (openExampleIndex < 0)
    controller.runSimulation();
  return app.exec();
}
