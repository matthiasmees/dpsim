#include "DpsimEmt3CaseGenerator.h"
#include "DpsimIeee9Runner.h"
#include "DpsimNetworkRunner.h"
#include "DpsimPowerFlow.h"
#include "DpsimTopologyLayout.h"
#include "GuiController.h"
#include "GuiOutputRetention.h"
#include "GuiPaths.h"
#ifdef __APPLE__
#include "MacDockIcon.h"
#endif
#include "NetworkValidator.h"
#include "SimulationAdapter.h"
#include "SimulationErrorDetails.h"
#include "SingleInstanceGuard.h"
#include "SvgSymbolImageProvider.h"

#include <dpsim-models/Components.h>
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
#include <QIcon>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QMap>
#include <QMouseEvent>
#include <QPointF>
#include <QProcess>
#include <QProcessEnvironment>
#include <QPointer>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlError>
#include <QQuickWindow>
#include <QRectF>
#include <QRegularExpression>
#include <QSet>
#include <QSettings>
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
#include <cstdint>
#include <cstring>
#include <exception>
#include <functional>
#include <iostream>
#include <limits>
#include <memory>
#include <thread>
#include <tuple>
#include <utility>
#include <vector>

namespace {
class TextInputEscapeCancelFilter final : public QObject {
public:
  bool eventFilter(QObject *watched, QEvent *event) override {
    QObject *editor = textEditor(watched);
    if (!editor)
      return QObject::eventFilter(watched, event);
    const int textIndex = editor->metaObject()->indexOfProperty("text");
    if (textIndex < 0)
      return QObject::eventFilter(watched, event);
    const QMetaProperty textProperty =
        editor->metaObject()->property(textIndex);
    if (event->type() == QEvent::FocusIn) {
      editor->setProperty("_dpsimTextBeforeEdit", textProperty.read(editor));
    } else if (event->type() == QEvent::KeyPress) {
      auto *keyEvent = static_cast<QKeyEvent *>(event);
      if (keyEvent->key() == Qt::Key_Escape) {
        const QVariant originalText = editor->property("_dpsimTextBeforeEdit");
        if (originalText.isValid()) {
          editor->setProperty("text", originalText);
          return true;
        }
      }
    }
    return QObject::eventFilter(watched, event);
  }

private:
  static QObject *textEditor(QObject *object) {
    if (object && object->metaObject()->indexOfProperty("text") >= 0)
      return object;
    QObject *focused = QGuiApplication::focusObject();
    return focused && focused->metaObject()->indexOfProperty("text") >= 0
               ? focused
               : nullptr;
  }
};

class CanvasZoomShortcutFilter final : public QObject {
public:
  void setWindow(QObject *window) { m_window = window; }

  bool eventFilter(QObject *watched, QEvent *event) override {
    if (event->type() != QEvent::KeyPress &&
        event->type() != QEvent::ShortcutOverride)
      return QObject::eventFilter(watched, event);
    auto *keyEvent = static_cast<QKeyEvent *>(event);
    const Qt::KeyboardModifiers modifiers = keyEvent->modifiers();
    if (!(modifiers & Qt::ControlModifier) ||
        (modifiers & (Qt::AltModifier | Qt::MetaModifier)))
      return QObject::eventFilter(watched, event);
    const int key = keyEvent->key();
    // Keyboard layouts report the physical + key as either Plus or Equal;
    // Keypad keys report Plus/Minus with the KeypadModifier. Accept each
    // representation so this works on German and US layouts.
    const bool zoomIn = key == Qt::Key_Plus || key == Qt::Key_Equal;
    const bool zoomOut = key == Qt::Key_Minus || key == Qt::Key_Underscore;
    if (!zoomIn && !zoomOut)
      return QObject::eventFilter(watched, event);
    if (event->type() == QEvent::ShortcutOverride) {
      keyEvent->accept();
      return false;
    }
    const QVariant factor = zoomIn ? 1.2 : (1.0 / 1.2);
    if (QMetaObject::invokeMethod(m_window, "zoomCanvas", Qt::DirectConnection,
                                  Q_ARG(QVariant, factor))) {
      keyEvent->accept();
      return true;
    }
    return QObject::eventFilter(watched, event);
  }

private:
  QObject *m_window = nullptr;
};
} // namespace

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
  QGuiApplication::setApplicationName(QStringLiteral("DPsim GUI"));
  QGuiApplication::setOrganizationName(QStringLiteral("DPsim"));
  QGuiApplication::setDesktopFileName(QStringLiteral("dpsim-gui"));
  QGuiApplication app(argc, argv);
#if defined(__APPLE__)
  // Qt's macOS Dock tile can keep the icon it discovered before the app bundle
  // was refreshed. Set the current branded mark directly on NSApplication via
  // Qt as well as declaring the bundle's .icns icon in Info.plist.
  const QString dockIconPath =
      QDir(QCoreApplication::applicationDirPath())
          .filePath(QStringLiteral("../Resources/dpsim_icon_dark.png"));
  app.setWindowIcon(QIcon(dockIconPath));
  setMacDockIcon();
#endif
#if defined(__APPLE__) && defined(WITH_GRAPHVIZ)
  const QString graphvizPluginDirectory =
      QDir::cleanPath(QDir(QCoreApplication::applicationDirPath())
                          .filePath(QStringLiteral("../PlugIns/graphviz")));
  if (QFileInfo(graphvizPluginDirectory).isDir())
    qputenv("GVBINDIR", graphvizPluginDirectory.toUtf8());
#endif
  TextInputEscapeCancelFilter textInputEscapeCancelFilter;
  app.installEventFilter(&textInputEscapeCancelFilter);
  CanvasZoomShortcutFilter canvasZoomShortcutFilter;
  app.installEventFilter(&canvasZoomShortcutFilter);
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
  if (app.arguments().contains(QStringLiteral("--verify-logging-settings"))) {
    QTemporaryDir settingsDirectory;
    if (!settingsDirectory.isValid())
      return EXIT_FAILURE;
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope,
                       settingsDirectory.path());
    const QStringList optionKeys{QStringLiteral("busVoltages"),
                                 QStringLiteral("componentCurrents"),
                                 QStringLiteral("power"),
                                 QStringLiteral("deviceState"),
                                 QStringLiteral("controllerStates"),
                                 QStringLiteral("voltageRms"),
                                 QStringLiteral("voltagePhases"),
                                 QStringLiteral("currentRms"),
                                 QStringLiteral("currentPhases")};
    GuiController writer;
    for (const QString &key : optionKeys)
      writer.setLoggingOption(key, false);
    const QVariantMap disabledOptions = writer.loggingOptions();
    GuiController reloadedDisabled;
    const bool disabledPersisted =
        std::all_of(optionKeys.cbegin(), optionKeys.cend(),
                    [&disabledOptions, &reloadedDisabled](const QString &key) {
                      return !disabledOptions.value(key, true).toBool() &&
                             !reloadedDisabled.loggingOptionEnabled(key);
                    });
    for (const QString &key : optionKeys)
      writer.setLoggingOption(key, true);
    const QVariantMap enabledOptions = writer.loggingOptions();
    GuiController reloadedEnabled;
    const bool enabledPersisted =
        std::all_of(optionKeys.cbegin(), optionKeys.cend(),
                    [&enabledOptions, &reloadedEnabled](const QString &key) {
                      return enabledOptions.value(key, false).toBool() &&
                             reloadedEnabled.loggingOptionEnabled(key);
                    });
    const bool passed = disabledPersisted && enabledPersisted;
    QTextStream(stdout)
        << "Logging checkbox preferences persist across controller reloads: "
        << (passed ? "passed" : "failed") << '\n';
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
  }
  if (app.arguments().contains(QStringLiteral("--verify-built-in-logging"))) {
    DpsimSimulationAdapter adapter;
    try {
      for (const QString &templateId :
           {QStringLiteral("ieee39"), QStringLiteral("ieee118")}) {
        QVariantMap configuration;
        for (const QVariant &entry : adapter.templates()) {
          const QVariantMap map = entry.toMap();
          if (map.value(QStringLiteral("id")).toString() == templateId) {
            configuration =
                map.value(QStringLiteral("initialConfiguration")).toMap();
            break;
          }
        }
        if (configuration.isEmpty())
          throw std::runtime_error("Could not load built-in template " +
                                   templateId.toStdString());
        configuration.insert(QStringLiteral("timeStepSeconds"), 50e-6);
        configuration.insert(QStringLiteral("simulationTimeSeconds"), 0.001);
        configuration.insert(
            QStringLiteral("guiLoggingOptions"),
            QVariantMap{{QStringLiteral("busVoltages"), true},
                        {QStringLiteral("componentCurrents"), false},
                        {QStringLiteral("power"), false},
                        {QStringLiteral("deviceState"), false},
                        {QStringLiteral("voltageRms"), false},
                        {QStringLiteral("voltagePhases"), true}});
        const QVariantMap allBusResult =
            adapter.run(QStringLiteral("EMT"), templateId, configuration,
                        std::make_shared<std::atomic_bool>(false));
        QStringList busVoltageNames;
        bool currentSeriesWhenDisabled = false;
        for (const QVariant &series :
             allBusResult.value(QStringLiteral("plotSeries")).toList()) {
          const QString name =
              series.toMap().value(QStringLiteral("name")).toString();
          if (name.startsWith(QStringLiteral("Voltage at Bus ")))
            busVoltageNames.push_back(name);
          currentSeriesWhenDisabled =
              currentSeriesWhenDisabled ||
              name.startsWith(QStringLiteral("Current in ")) ||
              name.startsWith(QStringLiteral("Current through "));
        }
        if (currentSeriesWhenDisabled)
          throw std::runtime_error(
              templateId.toStdString() +
              " logged component currents with current logging disabled.");
        const int expectedBuses =
            templateId == QStringLiteral("ieee39") ? 39 : 118;
        if (busVoltageNames.size() < expectedBuses)
          throw std::runtime_error(
              QStringLiteral(
                  "%1 EMT logged %2 bus voltage signals, expected at least %3.")
                  .arg(templateId)
                  .arg(busVoltageNames.size())
                  .arg(expectedBuses)
                  .append(
                      QStringLiteral(": %1").arg(busVoltageNames.join(", ")))
                  .toStdString());
        QVariantMap selectedOnly = configuration;
        QString selectedBusName;
        const QString selectedBusId =
            configuration.value(QStringLiteral("plotBus")).toString();
        for (const QVariant &busValue :
             configuration.value(QStringLiteral("buses")).toList()) {
          const QVariantMap bus = busValue.toMap();
          if (bus.value(QStringLiteral("id")).toString() == selectedBusId) {
            selectedBusName = bus.value(QStringLiteral("name")).toString();
            break;
          }
        }
        QVariantMap selectedOptions =
            configuration.value(QStringLiteral("guiLoggingOptions")).toMap();
        selectedOptions.insert(QStringLiteral("busVoltages"), false);
        selectedOnly.insert(QStringLiteral("guiLoggingOptions"),
                            selectedOptions);
        const QVariantMap selectedResult =
            adapter.run(QStringLiteral("EMT"), templateId, selectedOnly,
                        std::make_shared<std::atomic_bool>(false));
        for (const QVariant &series :
             selectedResult.value(QStringLiteral("plotSeries")).toList()) {
          const QString name =
              series.toMap().value(QStringLiteral("name")).toString();
          if (name.startsWith(QStringLiteral("Voltage at Bus ")) &&
              !name.contains(selectedBusName))
            throw std::runtime_error((templateId.toStdString() +
                                      " logged non-selected bus voltages "
                                      "with bus logging disabled."));
        }
        QVariantMap rmsOnly = configuration;
        rmsOnly.insert(QStringLiteral("simulationTimeSeconds"), 0.02);
        rmsOnly.insert(QStringLiteral("guiLoggingOptions"),
                       QVariantMap{{QStringLiteral("busVoltages"), true},
                                   {QStringLiteral("componentCurrents"), true},
                                   {QStringLiteral("power"), false},
                                   {QStringLiteral("deviceState"), false},
                                   {QStringLiteral("voltageRms"), true},
                                   {QStringLiteral("voltagePhases"), false},
                                   {QStringLiteral("currentRms"), true},
                                   {QStringLiteral("currentPhases"), false}});
        const QVariantMap rmsResult =
            adapter.run(QStringLiteral("EMT"), templateId, rmsOnly,
                        std::make_shared<std::atomic_bool>(false));
        int voltageRmsCount = 0;
        int currentRmsCount = 0;
        bool phaseSeriesPresent = false;
        for (const QVariant &series :
             rmsResult.value(QStringLiteral("plotSeries")).toList()) {
          const QString name =
              series.toMap().value(QStringLiteral("name")).toString();
          voltageRmsCount += name.startsWith(QStringLiteral("Voltage RMS "));
          currentRmsCount += name.startsWith(QStringLiteral("Current RMS "));
          phaseSeriesPresent =
              phaseSeriesPresent ||
              ((name.startsWith(QStringLiteral("Voltage at ")) ||
                name.startsWith(QStringLiteral("Current in ")) ||
                name.startsWith(QStringLiteral("Current through "))) &&
               name.contains(QStringLiteral(" · phase ")));
        }
        const int expectedLines =
            configuration.value(QStringLiteral("lines")).toList().size();
        if (voltageRmsCount < expectedBuses ||
            currentRmsCount < expectedLines || phaseSeriesPresent)
          throw std::runtime_error(
              QStringLiteral("%1 EMT RMS-only logging produced %2 voltage RMS "
                             "and %3 current RMS series (expected at least "
                             "%5); phase series present=%4.")
                  .arg(templateId)
                  .arg(voltageRmsCount)
                  .arg(currentRmsCount)
                  .arg(phaseSeriesPresent)
                  .arg(expectedLines)
                  .toStdString());
        QTextStream(stdout)
            << templateId << " EMT logging: all " << expectedBuses
            << " buses, category toggles, and RMS-only logging passed\n";
      }
      return EXIT_SUCCESS;
    } catch (const std::exception &error) {
      std::cerr << "Built-in logging verification failed: " << error.what()
                << '\n';
      return EXIT_FAILURE;
    }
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
      QStringLiteral("--verify-"),
      QStringLiteral("--run-"),
      QStringLiteral("--solve-"),
      QStringLiteral("--list-"),
      QStringLiteral("--preview-"),
      QStringLiteral("--prune-"),
      QStringLiteral("--diagnose-"),
      QStringLiteral("--export-benchmark-layout"),
      QStringLiteral("--export-cim-layout-cache")};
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
  const int layoutCacheExportIndex =
      app.arguments().indexOf(QStringLiteral("--export-cim-layout-cache"));
  if (layoutCacheExportIndex >= 0) {
    try {
      if (app.arguments().size() < layoutCacheExportIndex + 3)
        throw std::runtime_error(
            "Provide a CIM profile path and an output JSON path.");
      const QString profilePath =
          app.arguments().at(layoutCacheExportIndex + 1);
      const QString outputPath = app.arguments().at(layoutCacheExportIndex + 2);
      GuiController cacheController;
      cacheController.importCimFiles(
          QVariantList{QUrl::fromLocalFile(profilePath)});
      if (!cacheController.errorTitle().isEmpty())
        throw std::runtime_error(cacheController.errorDetails().toStdString());
      cacheController.autoLayout(QStringLiteral("Grid-aware Graphviz"), 1600.0,
                                 900.0);
      if (!cacheController.errorTitle().isEmpty())
        throw std::runtime_error(cacheController.errorDetails().toStdString());
      const QVariantMap configuration = cacheController.configuration();
      QFile profile(profilePath);
      if (!profile.open(QIODevice::ReadOnly))
        throw std::runtime_error("Could not read the source CIM profile.");
      const QString profileHash =
          QString::fromLatin1(QCryptographicHash::hash(
                                  profile.readAll(), QCryptographicHash::Sha256)
                                  .toHex());
      const QJsonObject cache{
          {QStringLiteral("schemaVersion"), 1},
          {QStringLiteral("profileSha256"), profileHash},
          {QStringLiteral("buses"),
           QJsonArray::fromVariantList(
               configuration.value(QStringLiteral("buses")).toList())},
          {QStringLiteral("diagramPositions"),
           QJsonObject::fromVariantMap(
               configuration.value(QStringLiteral("diagramPositions"))
                   .toMap())},
          {QStringLiteral("diagramRoutes"),
           QJsonObject::fromVariantMap(
               configuration.value(QStringLiteral("diagramRoutes")).toMap())},
          {QStringLiteral("diagramCanvasWidth"),
           configuration.value(QStringLiteral("diagramCanvasWidth"))
               .toDouble()},
          {QStringLiteral("diagramCanvasHeight"),
           configuration.value(QStringLiteral("diagramCanvasHeight"))
               .toDouble()}};
      const QFileInfo outputInfo(outputPath);
      if (!QDir().mkpath(outputInfo.absolutePath()))
        throw std::runtime_error("Could not create the layout cache folder.");
      QFile output(outputPath);
      if (!output.open(QIODevice::WriteOnly | QIODevice::Truncate))
        throw std::runtime_error("Could not write the layout cache file.");
      output.write(QJsonDocument(cache).toJson(QJsonDocument::Indented));
      if (output.error() != QFileDevice::NoError)
        throw std::runtime_error("Writing the layout cache file failed.");
      QTextStream(stdout)
          << "Saved "
          << configuration.value(QStringLiteral("diagramPositions"))
                 .toMap()
                 .size()
          << " component positions and "
          << configuration.value(QStringLiteral("diagramRoutes")).toMap().size()
          << " routes to " << outputPath << '\n';
      return EXIT_SUCCESS;
    } catch (const std::exception &error) {
      QTextStream(stderr) << "CIM layout cache export failed: " << error.what()
                          << '\n';
      return EXIT_FAILURE;
    }
  }
  if (app.arguments().contains(QStringLiteral("--verify-cim-layout-cache"))) {
    try {
      for (const auto &demo : {std::pair{QStringLiteral("ieee9"), 9},
                               std::pair{QStringLiteral("ieee39"), 39},
                               std::pair{QStringLiteral("ieee118"), 118}}) {
        GuiController cachedController;
        cachedController.loadCimDemo(demo.first);
        const QVariantMap before = cachedController.configuration();
        const QVariantMap positions =
            before.value(QStringLiteral("diagramPositions")).toMap();
        const QVariantMap routes =
            before.value(QStringLiteral("diagramRoutes")).toMap();
        if (!cachedController.errorTitle().isEmpty() ||
            before.value(QStringLiteral("buses")).toList().size() !=
                demo.second ||
            positions.isEmpty() || routes.isEmpty() ||
            before.value(QStringLiteral("diagramCanvasWidth")).toDouble() <=
                0.0 ||
            before.value(QStringLiteral("diagramCanvasHeight")).toDouble() <=
                0.0)
          throw std::runtime_error(
              ("The built-in " + demo.first.toStdString() +
               " demo did not load its verified layout cache.")
                  .c_str());
        const QVariantList loads =
            before.value(QStringLiteral("loads")).toList();
        if (loads.isEmpty())
          throw std::runtime_error("The CIM demo has no movable load.");
        const QVariantMap load = loads.first().toMap();
        const QString loadId = load.value(QStringLiteral("id")).toString();
        const double movedX = 0.61;
        const double movedY = 0.62;
        cachedController.moveComponent(QStringLiteral("load"), loadId, movedX,
                                       movedY);
        const QVariantMap after = cachedController.configuration();
        const QVariantMap moved =
            after.value(QStringLiteral("diagramPositions"))
                .toMap()
                .value(loadId)
                .toMap();
        if (!qFuzzyCompare(moved.value(QStringLiteral("x")).toDouble(),
                           movedX) ||
            !qFuzzyCompare(moved.value(QStringLiteral("y")).toDouble(),
                           movedY) ||
            !after.value(QStringLiteral("diagramRoutes")).toMap().isEmpty() ||
            after.value(QStringLiteral("loads")).toList() != loads)
          throw std::runtime_error(
              ("Moving a component in " + demo.first.toStdString() +
               " did not update only its diagram position.")
                  .c_str());
      }
      QTextStream(stdout)
          << "Built-in IEEE9/39/118 opened with cached layouts; moving a load "
             "updated its diagram position and invalidated the affected "
             "routes\n";
      return EXIT_SUCCESS;
    } catch (const std::exception &error) {
      QTextStream(stderr) << "CIM layout cache verification failed: "
                          << error.what() << '\n';
      return EXIT_FAILURE;
    }
  }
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
      const QVariantList shunts =
          configuration.value(QStringLiteral("shunts")).toList();
      const QString cgmesAssessment =
          configuration.value(QStringLiteral("cgmesProfileAssessment"))
              .toString();
      const QStringList declaredReleases =
          configuration.value(QStringLiteral("cgmesProfileReleases"))
              .toStringList();
      const QStringList declaredProfiles =
          configuration.value(QStringLiteral("cgmesProfileUris"))
              .toStringList();
      if (cgmesAssessment.isEmpty())
        throw std::runtime_error("CIM import did not report a CGMES profile "
                                 "compatibility assessment.");
      if (!realProfiles &&
          (cgmesAssessment != QStringLiteral("declared-profiles-reviewed") ||
           !declaredReleases.contains(QStringLiteral("3.0")) ||
           configuration.value(QStringLiteral("cgmesFullModelCount")).toInt() !=
               3 ||
           !std::any_of(declaredProfiles.cbegin(), declaredProfiles.cend(),
                        [](const QString &profile) {
                          return profile.contains(
                              QStringLiteral("CoreEquipment"));
                        }) ||
           !configuration.value(QStringLiteral("cgmesCompatibilityWarnings"))
                .toStringList()
                .isEmpty()))
        throw std::runtime_error("CGMES profile compatibility metadata was not "
                                 "classified correctly for the v3.0 fixture.");
      if (!realProfiles) {
        QFile fixtureFile(GuiPaths::dataFile(QStringLiteral("test-cim.xml")));
        if (!fixtureFile.open(QIODevice::ReadOnly))
          throw std::runtime_error(
              "Could not read the CGMES profile policy fixture.");
        const QByteArray completeFixture = fixtureFile.readAll();
        fixtureFile.close();
        QTemporaryDir profilePolicyDirectory;
        if (!profilePolicyDirectory.isValid())
          throw std::runtime_error(
              "Could not create the CGMES profile policy test directory.");
        const auto checkMissingRequiredProfile =
            [&completeFixture, &profilePolicyDirectory](
                const QString &profile, const QString &profileName) {
              QByteArray incompleteFixture = completeFixture;
              const QByteArray declaration = "    <md:Model.profile>" +
                                             profile.toUtf8() +
                                             "</md:Model.profile>\n";
              if (!incompleteFixture.contains(declaration))
                throw std::runtime_error(("CGMES test fixture is missing the " +
                                          profileName.toStdString() +
                                          " declaration.")
                                             .c_str());
              incompleteFixture.replace(declaration, QByteArray{});
              const QString path = profilePolicyDirectory.filePath(
                  QStringLiteral("missing-%1-profile.xml")
                      .arg(profileName.toLower().replace(QLatin1Char(' '),
                                                         QLatin1Char('-'))));
              QFile incompleteFile(path);
              if (!incompleteFile.open(QIODevice::WriteOnly) ||
                  incompleteFile.write(incompleteFixture) !=
                      incompleteFixture.size() ||
                  !incompleteFile.flush())
                throw std::runtime_error(("Could not write the missing " +
                                          profileName.toStdString() +
                                          " fixture.")
                                             .c_str());
              incompleteFile.close();
              GuiController incompleteController;
              incompleteController.importCim(QUrl::fromLocalFile(path));
              if (!incompleteController.errorTitle().isEmpty())
                throw std::runtime_error(
                    ("Missing " + profileName.toStdString() +
                     " fixture import failed: " +
                     incompleteController.errorDetails().toStdString())
                        .c_str());
              const QVariantMap incompleteConfiguration =
                  incompleteController.configuration();
              const QStringList warnings =
                  incompleteConfiguration
                      .value(QStringLiteral("cgmesCompatibilityWarnings"))
                      .toStringList();
              const QString expectedWarning =
                  QStringLiteral("no declared %1 profile was found")
                      .arg(profileName);
              if (incompleteConfiguration
                          .value(QStringLiteral("cgmesProfileAssessment"))
                          .toString() != QStringLiteral("review-required") ||
                  !std::any_of(warnings.cbegin(), warnings.cend(),
                               [&expectedWarning](const QString &warning) {
                                 return warning.contains(expectedWarning);
                               }))
                throw std::runtime_error(
                    ("Missing " + profileName.toStdString() +
                     " profile did not require compatibility review.")
                        .c_str());
            };
        checkMissingRequiredProfile(
            QStringLiteral("http://iec.ch/TC57/ns/CIM/Topology-EU/3.0"),
            QStringLiteral("Topology"));
        checkMissingRequiredProfile(
            QStringLiteral(
                "http://iec.ch/TC57/ns/CIM/SteadyStateHypothesis-EU/3.0"),
            QStringLiteral("SteadyStateHypothesis"));
      }
      if (!declaredProfiles.isEmpty()) {
        std::cout
            << "CGMES profile assessment: " << cgmesAssessment.toStdString()
            << "; release(s): "
            << (declaredReleases.isEmpty()
                    ? "unidentified"
                    : declaredReleases.join(QStringLiteral(", ")).toStdString())
            << "; profile URIs: "
            << declaredProfiles.join(QStringLiteral(", ")).toStdString()
            << '\n';
        for (const QString &warning :
             configuration.value(QStringLiteral("cgmesCompatibilityWarnings"))
                 .toStringList())
          std::cout << "CGMES profile review required: "
                    << warning.toStdString() << '\n';
      }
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
      verifyDeviceBuses(shunts, QStringLiteral("shunt"));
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
      if (!realProfiles && (shunts.size() != 1 ||
                            std::abs(shunts.first()
                                         .toMap()
                                         .value(QStringLiteral("susceptanceS"))
                                         .toDouble() -
                                     0.00002) > 1e-12))
        throw std::runtime_error(
            "CIM shunt susceptance was not mapped to the connected bus.");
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
      if (realProfiles && !generators.isEmpty()) {
        const QString generatorId =
            generators.first().toMap().value(QStringLiteral("id")).toString();
        for (const QString &dynamicMode :
             {QStringLiteral("DP"), QStringLiteral("EMT")}) {
          controller.setMode(dynamicMode);
          const int eventIndex =
              controller.addCanvasEvent(QStringLiteral("setpoint"));
          if (eventIndex < 0)
            throw std::runtime_error(
                ("CIM " + dynamicMode.toStdString() +
                 " canvas did not offer the mapped SSN synchronous-generator "
                 "mechanical-power event.")
                    .c_str());
          controller.updateCanvasEvent(eventIndex, QStringLiteral("target"),
                                       generatorId);
          const QVariantList guiEvents = controller.configuration()
                                             .value(QStringLiteral("events"))
                                             .toList();
          const QVariantMap event = guiEvents.at(eventIndex).toMap();
          if (event.value(QStringLiteral("target")).toString() != generatorId ||
              event.value(QStringLiteral("parameter")).toString() !=
                  QStringLiteral("activePowerW"))
            throw std::runtime_error(
                ("CIM " + dynamicMode.toStdString() +
                 " canvas selected the wrong synchronous-generator event "
                 "target.")
                    .c_str());
          controller.removeCanvasEvent(eventIndex);
        }
      }
      DpsimSimulationAdapter adapter;
      const QStringList modes{QStringLiteral("PF"), QStringLiteral("DP"),
                              QStringLiteral("EMT")};
      for (const QString &mode : modes) {
        QVariantMap modeConfiguration = configuration;
        if (mode != QStringLiteral("PF")) {
          // Imported benchmark cases must exercise the same registered SSN
          // path in both dynamic domains. Keep the verifier short and
          // deterministic while retaining enough samples for waveform checks.
          modeConfiguration.insert(QStringLiteral("timeStepSeconds"), 5e-5);
          modeConfiguration.insert(QStringLiteral("simulationTimeSeconds"),
                                   0.02);
        }
        const QVariantMap result =
            adapter.run(mode, controller.templateId(), modeConfiguration);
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
        if (mode != QStringLiteral("PF")) {
          const QVariantList series =
              result.value(QStringLiteral("plotSeries")).toList();
          bool hasFiniteElectricalWaveform = false;
          bool hasCimNamedLoadSignal = loads.isEmpty();
          QStringList loadDisplayNames;
          for (const QVariant &loadValue : loads) {
            const QVariantMap load = loadValue.toMap();
            const QString loadName =
                load.value(QStringLiteral("displayName"),
                           load.value(QStringLiteral("name")))
                    .toString()
                    .trimmed();
            if (!loadName.isEmpty() &&
                !QRegularExpression(
                     QStringLiteral("[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-"
                                    "[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-"
                                    "[0-9a-fA-F]{12}"))
                     .match(loadName)
                     .hasMatch())
              loadDisplayNames.push_back(loadName);
          }
          for (const QVariant &entry : series) {
            const QVariantMap signal = entry.toMap();
            const QString signalName =
                signal.value(QStringLiteral("name")).toString();
            const bool loadPowerSignal =
                signalName.startsWith(QStringLiteral("Active power · ")) ||
                signalName.startsWith(QStringLiteral("Reactive power · "));
            if (loadPowerSignal &&
                std::any_of(loadDisplayNames.cbegin(), loadDisplayNames.cend(),
                            [&signalName](const QString &loadName) {
                              return signalName.contains(loadName,
                                                         Qt::CaseInsensitive);
                            }))
              hasCimNamedLoadSignal = true;
            const bool electricalSignal =
                signalName.startsWith(QStringLiteral("Voltage at ")) ||
                signalName.startsWith(QStringLiteral("Current in ")) ||
                signalName.startsWith(QStringLiteral("Current from "));
            if (!electricalSignal)
              continue;
            const QVariantList values =
                signal.value(QStringLiteral("values")).toList();
            if (values.size() < 2)
              continue;
            double minimum = std::numeric_limits<double>::infinity();
            double maximum = -std::numeric_limits<double>::infinity();
            for (const QVariant &sample : values) {
              const double value = sample.toDouble();
              if (!std::isfinite(value))
                throw std::runtime_error(
                    ("CIM " + mode.toStdString() +
                     " produced a non-finite waveform for " +
                     signalName.toStdString())
                        .c_str());
              minimum = std::min(minimum, value);
              maximum = std::max(maximum, value);
            }
            hasFiniteElectricalWaveform |= maximum - minimum > 1e-12;
          }
          if (result.value(QStringLiteral("sampleCount")).toInt() < 2 ||
              !hasFiniteElectricalWaveform || !hasCimNamedLoadSignal)
            throw std::runtime_error(
                ("CIM " + mode.toStdString() +
                 " run did not produce a finite, varying electrical SSN "
                 "waveform with a CIM-named load power signal.")
                    .c_str());
        }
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
        if (realProfiles && mode != QStringLiteral("PF") &&
            !generators.isEmpty()) {
          const QVariantMap generator = generators.first().toMap();
          const QString generatorId =
              generator.value(QStringLiteral("id")).toString();
          const double ratedPower =
              generator.value(QStringLiteral("ratedPowerVA")).toDouble();
          const double currentPower =
              generator
                  .value(QStringLiteral("activePowerW"),
                         generator.value(QStringLiteral("activePowerKw"))
                                 .toDouble() *
                             1000.0)
                  .toDouble();
          const double mechanicalPowerSetpoint =
              currentPower > 0.0 ? currentPower * 0.8 : ratedPower * 0.1;
          if (generatorId.isEmpty() || ratedPower <= 0.0 ||
              mechanicalPowerSetpoint > ratedPower)
            throw std::runtime_error(
                "Imported CIM generator has no valid rating for the SSN "
                "mechanical-power event regression.");
          QVariantMap eventConfiguration = modeConfiguration;
          eventConfiguration.insert(
              QStringLiteral("events"),
              QVariantList{QVariantMap{
                  {QStringLiteral("timeSeconds"), 0.01},
                  {QStringLiteral("type"), QStringLiteral("setpoint")},
                  {QStringLiteral("target"), generatorId},
                  {QStringLiteral("parameter"), QStringLiteral("activePowerW")},
                  {QStringLiteral("value"), mechanicalPowerSetpoint}}});
          const QVariantMap eventResult =
              adapter.run(mode, controller.templateId(), eventConfiguration);
          const QVariantList baselineSeries =
              result.value(QStringLiteral("plotSeries")).toList();
          const QVariantList eventSeries =
              eventResult.value(QStringLiteral("plotSeries")).toList();
          double maximumFrequencyChange = 0.0;
          for (const QVariant &baselineEntry : baselineSeries) {
            const QVariantMap baseline = baselineEntry.toMap();
            const QString signalName =
                baseline.value(QStringLiteral("name")).toString();
            if (!signalName.startsWith(QStringLiteral("Frequency · ")))
              continue;
            const auto changedEntry =
                std::find_if(eventSeries.cbegin(), eventSeries.cend(),
                             [&signalName](const QVariant &entry) {
                               return entry.toMap()
                                          .value(QStringLiteral("name"))
                                          .toString() == signalName;
                             });
            if (changedEntry == eventSeries.cend())
              continue;
            const QVariantList baselineValues =
                baseline.value(QStringLiteral("values")).toList();
            const QVariantList baselineTimes =
                baseline.value(QStringLiteral("times")).toList();
            const QVariantMap changed = changedEntry->toMap();
            const QVariantList changedValues =
                changed.value(QStringLiteral("values")).toList();
            const QVariantList changedTimes =
                changed.value(QStringLiteral("times")).toList();
            const qsizetype count =
                std::min({baselineValues.size(), baselineTimes.size(),
                          changedValues.size(), changedTimes.size()});
            for (qsizetype sample = 0; sample < count; ++sample) {
              if (baselineTimes.at(sample).toDouble() < 0.015 ||
                  changedTimes.at(sample).toDouble() < 0.015)
                continue;
              maximumFrequencyChange =
                  std::max(maximumFrequencyChange,
                           std::abs(changedValues.at(sample).toDouble() -
                                    baselineValues.at(sample).toDouble()));
            }
          }
          if (eventResult.value(QStringLiteral("sampleCount")).toInt() < 2 ||
              !std::isfinite(maximumFrequencyChange) ||
              maximumFrequencyChange < 1e-7)
            throw std::runtime_error(
                ("CIM " + mode.toStdString() +
                 " SSN synchronous-generator mechanical-power event did not "
                 "change its measured frequency.")
                    .c_str());
        }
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
            QStringLiteral("generators"), QStringLiteral("shunts")}) {
        const QVariantList originalItems = configuration.value(key).toList();
        const QVariantList roundTripItems = roundTrip.value(key).toList();
        if (roundTripItems.size() != originalItems.size())
          throw std::runtime_error(
              ("CIM round-trip changed the " + key.toStdString() + " count.")
                  .c_str());
        const auto indexByStableIdentity = [&key](const QVariantList &items) {
          QMap<QString, QVariantMap> indexed;
          for (const QVariant &value : items) {
            const QVariantMap item = value.toMap();
            QString identity =
                item.value(QStringLiteral("cgmesMRID")).toString().trimmed();
            if (identity.isEmpty())
              identity = item.value(QStringLiteral("id")).toString().trimmed();
            if (identity.isEmpty() || indexed.contains(identity))
              throw std::runtime_error(
                  ("CIM round-trip cannot uniquely identify a " +
                   key.toStdString() + " item.")
                      .c_str());
            indexed.insert(identity, item);
          }
          return indexed;
        };
        const QMap<QString, QVariantMap> originalByIdentity =
            indexByStableIdentity(originalItems);
        const QMap<QString, QVariantMap> restoredByIdentity =
            indexByStableIdentity(roundTripItems);
        if (originalByIdentity.keys() != restoredByIdentity.keys())
          throw std::runtime_error(
              ("CIM round-trip changed stable identities in the " +
               key.toStdString() + " collection.")
                  .c_str());
        for (auto originalIt = originalByIdentity.cbegin();
             originalIt != originalByIdentity.cend(); ++originalIt) {
          const QVariantMap original = originalIt.value();
          const QVariantMap restored =
              restoredByIdentity.value(originalIt.key());
          if (original.value(QStringLiteral("cgmesMRID")) !=
                  restored.value(QStringLiteral("cgmesMRID")) ||
              original.value(QStringLiteral("cgmesOriginalName")) !=
                  restored.value(QStringLiteral("cgmesOriginalName")))
            throw std::runtime_error(("CIM round-trip changed the source mRID "
                                      "or original name for " +
                                      key.toStdString() + " item " +
                                      originalIt.key().toStdString() + ".")
                                         .c_str());
          if (key == QStringLiteral("generators") &&
              original.value(QStringLiteral("modelParameters")) !=
                  restored.value(QStringLiteral("modelParameters")))
            throw std::runtime_error(("CIM round-trip changed dynamic "
                                      "parameters or DY identity for " +
                                      original.value(QStringLiteral("name"))
                                          .toString()
                                          .toStdString())
                                         .c_str());
          if (key == QStringLiteral("transformers") &&
              std::abs(original.value(QStringLiteral("ratioAbs")).toDouble() -
                       restored.value(QStringLiteral("ratioAbs")).toDouble()) >
                  1e-8)
            throw std::runtime_error(
                ("CIM round-trip changed winding ratio for " +
                 original.value(QStringLiteral("name"))
                     .toString()
                     .toStdString())
                    .c_str());
          if (key == QStringLiteral("shunts") &&
              (std::abs(
                   original.value(QStringLiteral("conductanceS")).toDouble() -
                   restored.value(QStringLiteral("conductanceS")).toDouble()) >
                   1e-12 ||
               std::abs(
                   original.value(QStringLiteral("susceptanceS")).toDouble() -
                   restored.value(QStringLiteral("susceptanceS")).toDouble()) >
                   1e-12))
            throw std::runtime_error(
                ("CIM round-trip changed shunt admittance for " +
                 original.value(QStringLiteral("name"))
                     .toString()
                     .toStdString())
                    .c_str());
        }
      }
      if (roundTrip.value(QStringLiteral("slackMachineMRID")) !=
              configuration.value(QStringLiteral("slackMachineMRID")) ||
          roundTrip.value(QStringLiteral("sourceOriginalName")) !=
              configuration.value(QStringLiteral("sourceOriginalName")) ||
          std::abs(
              roundTrip.value(QStringLiteral("frequencyHz")).toDouble() -
              configuration.value(QStringLiteral("frequencyHz")).toDouble()) >
              1e-9)
        throw std::runtime_error(
            "CIM round-trip changed the reference machine, original name, or "
            "system frequency.");
      const QString unnamedProfilePath =
          roundTripFolder.filePath(QStringLiteral("unnamed-topology.xml"));
      const QByteArray unnamedProfile = R"xml(<?xml version="1.0"?>
<rdf:RDF xmlns:rdf="http://www.w3.org/1999/02/22-rdf-syntax-ns#"
 xmlns:cim="http://iec.ch/TC57/CIM-schema-cim16#">
 <cim:BaseVoltage rdf:ID="base20"><cim:BaseVoltage.nominalVoltage>20</cim:BaseVoltage.nominalVoltage></cim:BaseVoltage>
 <cim:VoltageLevel rdf:ID="level"><cim:VoltageLevel.BaseVoltage rdf:resource="#base20"/></cim:VoltageLevel>
 <cim:ConnectivityNode rdf:ID="node_a"><cim:ConnectivityNode.ConnectivityNodeContainer rdf:resource="#level"/></cim:ConnectivityNode>
 <cim:ConnectivityNode rdf:ID="node_b"><cim:ConnectivityNode.ConnectivityNodeContainer rdf:resource="#level"/></cim:ConnectivityNode>
 <cim:ExternalNetworkInjection rdf:ID="grid"><cim:ExternalNetworkInjection.ratedU>20</cim:ExternalNetworkInjection.ratedU></cim:ExternalNetworkInjection>
 <cim:ACLineSegment rdf:ID="branch"><cim:ACLineSegment.r>0.05</cim:ACLineSegment.r><cim:ACLineSegment.x>0.3</cim:ACLineSegment.x></cim:ACLineSegment>
 <cim:EnergyConsumer rdf:ID="consumer"><cim:EnergyConsumer.pfixed>5</cim:EnergyConsumer.pfixed><cim:EnergyConsumer.qfixed>1</cim:EnergyConsumer.qfixed></cim:EnergyConsumer>
 <cim:Terminal rdf:ID="t_grid"><cim:Terminal.ConductingEquipment rdf:resource="#grid"/><cim:Terminal.ConnectivityNode rdf:resource="#node_a"/></cim:Terminal>
 <cim:Terminal rdf:ID="t_branch_a"><cim:Terminal.ConductingEquipment rdf:resource="#branch"/><cim:Terminal.ConnectivityNode rdf:resource="#node_a"/></cim:Terminal>
 <cim:Terminal rdf:ID="t_branch_b"><cim:Terminal.ConductingEquipment rdf:resource="#branch"/><cim:Terminal.ConnectivityNode rdf:resource="#node_b"/></cim:Terminal>
 <cim:Terminal rdf:ID="t_consumer"><cim:Terminal.ConductingEquipment rdf:resource="#consumer"/><cim:Terminal.ConnectivityNode rdf:resource="#node_b"/></cim:Terminal>
</rdf:RDF>)xml";
      QFile unnamedProfileFile(unnamedProfilePath);
      if (!unnamedProfileFile.open(QIODevice::WriteOnly) ||
          unnamedProfileFile.write(unnamedProfile) != unnamedProfile.size() ||
          !unnamedProfileFile.flush())
        throw std::runtime_error("Could not write the unnamed CGMES fixture.");
      unnamedProfileFile.close();
      GuiController unnamedController;
      unnamedController.importCim(QUrl::fromLocalFile(unnamedProfilePath));
      if (!unnamedController.errorTitle().isEmpty())
        throw std::runtime_error(
            ("Unnamed CGMES fixture import failed: " +
             unnamedController.errorDetails().toStdString())
                .c_str());
      const QVariantMap unnamedConfiguration =
          unnamedController.configuration();
      const QVariantList unnamedBuses =
          unnamedConfiguration.value(QStringLiteral("buses")).toList();
      const QVariantList unnamedLines =
          unnamedConfiguration.value(QStringLiteral("lines")).toList();
      const QVariantList unnamedLoads =
          unnamedConfiguration.value(QStringLiteral("loads")).toList();
      if (unnamedBuses.size() != 2 || unnamedLines.size() != 1 ||
          unnamedLoads.size() != 1 ||
          unnamedBuses.first().toMap().value(QStringLiteral("name")) !=
              QStringLiteral("Bus 1") ||
          unnamedBuses.last().toMap().value(QStringLiteral("name")) !=
              QStringLiteral("Bus 2") ||
          unnamedLines.first().toMap().value(QStringLiteral("name")) !=
              QStringLiteral("Line Bus 1–Bus 2") ||
          unnamedLoads.first().toMap().value(QStringLiteral("name")) !=
              QStringLiteral("Load @ Bus 2") ||
          unnamedConfiguration.value(QStringLiteral("sourceName")) !=
              QStringLiteral("Grid source @ Bus 1"))
        throw std::runtime_error(
            "CGMES naming did not derive readable labels from topology.");
      const QString unnamedExportPath =
          roundTripFolder.filePath(QStringLiteral("unnamed-round-trip.xml"));
      unnamedController.exportCim(QUrl::fromLocalFile(unnamedExportPath));
      GuiController unnamedRoundTripController;
      unnamedRoundTripController.importCim(
          QUrl::fromLocalFile(unnamedExportPath));
      const QVariantMap unnamedRoundTrip =
          unnamedRoundTripController.configuration();
      if (!unnamedRoundTripController.errorTitle().isEmpty() ||
          unnamedRoundTrip.value(QStringLiteral("sourceName")) !=
              unnamedConfiguration.value(QStringLiteral("sourceName")))
        throw std::runtime_error(
            "CGMES export/re-import did not preserve generated display names.");
      for (const QString &key :
           {QStringLiteral("buses"), QStringLiteral("lines"),
            QStringLiteral("loads")}) {
        const QVariantList originalItems =
            unnamedConfiguration.value(key).toList();
        const QVariantList restoredItems = unnamedRoundTrip.value(key).toList();
        if (originalItems.size() != restoredItems.size())
          throw std::runtime_error(("Unnamed CGMES round-trip changed the " +
                                    key.toStdString() + " count.")
                                       .c_str());
        for (qsizetype item = 0; item < originalItems.size(); ++item) {
          const QVariantMap original = originalItems.at(item).toMap();
          const QVariantMap restored = restoredItems.at(item).toMap();
          if (original.value(QStringLiteral("cgmesMRID")) !=
                  restored.value(QStringLiteral("cgmesMRID")) ||
              original.value(QStringLiteral("name")) !=
                  restored.value(QStringLiteral("name")))
            throw std::runtime_error(
                ("Unnamed CGMES round-trip changed IDs or labels for " +
                 key.toStdString() + ".")
                    .c_str());
        }
      }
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
  if (app.arguments().contains(QStringLiteral("--verify-ssn-rlc-pf"))) {
    try {
      DpsimSimulationAdapter adapter;
      const auto makeConfiguration = [](double frequency, double resistance,
                                        double inductance, double capacitance,
                                        const QString &lineModel) {
        return QVariantMap{
            {QStringLiteral("frequencyHz"), frequency},
            {QStringLiteral("sourceVoltageKv"), 20.0},
            {QStringLiteral("sourceBus"), QStringLiteral("bus1")},
            {QStringLiteral("sourceId"), QStringLiteral("grid")},
            {QStringLiteral("sourceKind"), QStringLiteral("network-injection")},
            {QStringLiteral("sourceResistanceOhm"), 0.01},
            {QStringLiteral("plotBus"), QStringLiteral("bus2")},
            {QStringLiteral("plotLine"), QStringLiteral("series_rlc")},
            {QStringLiteral("buses"),
             QVariantList{
                 QVariantMap{{QStringLiteral("id"), QStringLiteral("bus1")},
                             {QStringLiteral("name"), QStringLiteral("Bus 1")},
                             {QStringLiteral("nominalVoltageV"), 20000.0}},
                 QVariantMap{{QStringLiteral("id"), QStringLiteral("bus2")},
                             {QStringLiteral("name"), QStringLiteral("Bus 2")},
                             {QStringLiteral("nominalVoltageV"), 20000.0}}}},
            {QStringLiteral("lines"),
             QVariantList{QVariantMap{
                 {QStringLiteral("id"), QStringLiteral("series_rlc")},
                 {QStringLiteral("name"), QStringLiteral("Series RLC")},
                 {QStringLiteral("from"), QStringLiteral("bus1")},
                 {QStringLiteral("to"), QStringLiteral("bus2")},
                 {QStringLiteral("modelKind"), lineModel},
                 {QStringLiteral("resistanceOhm"), resistance},
                 {QStringLiteral("inductanceH"), inductance},
                 {QStringLiteral("capacitanceF"), capacitance}}}},
            {QStringLiteral("loads"),
             QVariantList{
                 QVariantMap{{QStringLiteral("id"), QStringLiteral("load")},
                             {QStringLiteral("name"), QStringLiteral("Load")},
                             {QStringLiteral("bus"), QStringLiteral("bus2")},
                             {QStringLiteral("modelKind"),
                              QStringLiteral("ssn-impedance-load")},
                             {QStringLiteral("activePowerKw"), 1000.0},
                             {QStringLiteral("reactivePowerKvar"), 200.0}}}}};
      };
      for (const auto &[frequency, resistance, inductance, capacitance] :
           {std::tuple<double, double, double, double>{50.0, 0.5, 0.01, 0.0005},
            std::tuple<double, double, double, double>{60.0, 0.5, 0.04,
                                                       0.005}}) {
        const double omega = 2.0 * std::acos(-1.0) * frequency;
        const double seriesReactance =
            omega * inductance - 1.0 / (omega * capacitance);
        const QVariantMap rlcConfiguration =
            makeConfiguration(frequency, resistance, inductance, capacitance,
                              QStringLiteral("ssn-rlc"));
        const double referenceInductance = inductance + 0.01;
        const double referenceCapacitance =
            1.0 / (omega * (omega * referenceInductance - seriesReactance));
        const QVariantMap referenceConfiguration =
            makeConfiguration(frequency, resistance, referenceInductance,
                              referenceCapacitance, QStringLiteral("ssn-rlc"));
        const QVariantMap rlcResult =
            adapter.run(QStringLiteral("PF"),
                        QStringLiteral("slack-piline-load"), rlcConfiguration);
        const QVariantMap referenceResult = adapter.run(
            QStringLiteral("PF"), QStringLiteral("slack-piline-load"),
            referenceConfiguration);
        const QVariantList rlcVoltages =
            rlcResult.value(QStringLiteral("voltagePu")).toList();
        const QVariantList referenceVoltages =
            referenceResult.value(QStringLiteral("voltagePu")).toList();
        if (!rlcResult.value(QStringLiteral("converged")).toBool() ||
            !referenceResult.value(QStringLiteral("converged")).toBool() ||
            rlcVoltages.size() != 2 || referenceVoltages.size() != 2)
          throw std::runtime_error(
              "Series RLC PF equivalent did not converge for the test case.");
        double maximumVoltageError = 0.0;
        for (qsizetype bus = 0; bus < rlcVoltages.size(); ++bus) {
          const double actual = rlcVoltages.at(bus).toDouble();
          const double expected = referenceVoltages.at(bus).toDouble();
          if (!std::isfinite(actual) || !std::isfinite(expected))
            throw std::runtime_error(
                "Series RLC PF equivalent produced a non-finite voltage.");
          maximumVoltageError =
              std::max(maximumVoltageError, std::abs(actual - expected));
        }
        if (maximumVoltageError > 1e-9)
          throw std::runtime_error(
              "Series RLC PF result differs from its frequency-equivalent "
              "series impedance.");
      }
      QVariantMap invalidConfiguration =
          makeConfiguration(50.0, 0.5, 0.01, 0.0, QStringLiteral("ssn-rlc"));
      bool zeroCapacitanceRejected = false;
      try {
        (void)adapter.run(QStringLiteral("PF"),
                          QStringLiteral("slack-piline-load"),
                          invalidConfiguration);
      } catch (const std::invalid_argument &) {
        zeroCapacitanceRejected = true;
      }
      if (!zeroCapacitanceRejected)
        throw std::runtime_error(
            "Series RLC PF accepted a zero series-capacitance value.");
      QTextStream(stdout)
          << "Series RLC PF mapping: capacitive and inductive net reactance at "
             "50/60 Hz matches the equivalent series impedance; invalid "
             "capacitance rejected.\n";
      return EXIT_SUCCESS;
    } catch (const std::exception &error) {
      std::cerr << "Series RLC PF verification failed: " << error.what()
                << '\n';
      return EXIT_FAILURE;
    }
  }
  const bool verifyDpGfmStability =
      app.arguments().contains(QStringLiteral("--verify-dp-gfm-stability"));
  const bool diagnoseDpGfmLongStability = app.arguments().contains(
      QStringLiteral("--diagnose-dp-gfm-long-stability"));
  const bool diagnoseDpGfmPOnly =
      app.arguments().contains(QStringLiteral("--diagnose-dp-gfm-p-only"));
  const bool diagnoseDpGfmQOnly =
      app.arguments().contains(QStringLiteral("--diagnose-dp-gfm-q-only"));
  const bool diagnoseDpGfm =
      diagnoseDpGfmLongStability || diagnoseDpGfmPOnly || diagnoseDpGfmQOnly;
  if (verifyDpGfmStability || diagnoseDpGfm ||
      app.arguments().contains(QStringLiteral("--verify-network-benchmarks"))) {
    DpsimSimulationAdapter adapter;
    try {
      if (verifyDpGfmStability || diagnoseDpGfm) {
        const bool longRun = diagnoseDpGfm;
        double duration = longRun ? 2.0 : 0.2;
        double dpStep = 5e-6;
        double emtStep = 5e-5;
        QVariantMap gfmModelParameters;
        const QList<QPair<QString, QString>> tuningOptions{
            {QStringLiteral("--gfm-damping="),
             QStringLiteral("dampingCoefficient")},
            {QStringLiteral("--gfm-inertia="),
             QStringLiteral("virtualInertia")},
            {QStringLiteral("--gfm-q-droop-cutoff="),
             QStringLiteral("reactiveDroopCutoffHz")},
            {QStringLiteral("--gfm-q-droop-gain="),
             QStringLiteral("reactivePowerDroopGain")},
            {QStringLiteral("--gfm-grid-current-feedforward="),
             QStringLiteral("gridCurrentFeedforward")},
            {QStringLiteral("--gfm-voltage-bandwidth-hz="),
             QStringLiteral("voltageBandwidthHz")},
            {QStringLiteral("--gfm-current-bandwidth-hz="),
             QStringLiteral("currentBandwidthHz")},
            {QStringLiteral("--gfm-rv="),
             QStringLiteral("virtualResistanceOhm")},
            {QStringLiteral("--gfm-xv="),
             QStringLiteral("virtualReactanceOhm")}};
        for (const QString &argument : arguments) {
          const QList<QPair<QString, double *>> diagnosticOptions{
              {QStringLiteral("--gfm-duration-seconds="), &duration},
              {QStringLiteral("--gfm-dp-step-seconds="), &dpStep},
              {QStringLiteral("--gfm-emt-step-seconds="), &emtStep}};
          bool diagnosticOption = false;
          for (const auto &[prefix, destination] : diagnosticOptions) {
            if (!argument.startsWith(prefix))
              continue;
            bool ok = false;
            const double value = argument.mid(prefix.size()).toDouble(&ok);
            if (!ok || !std::isfinite(value) || value <= 0.0)
              throw std::invalid_argument(
                  ("Invalid positive GFM diagnostic argument: " +
                   argument.toStdString())
                      .c_str());
            *destination = value;
            diagnosticOption = true;
            break;
          }
          if (diagnosticOption)
            continue;
          for (const auto &[prefix, parameter] : tuningOptions) {
            if (!argument.startsWith(prefix))
              continue;
            bool ok = false;
            const double value = argument.mid(prefix.size()).toDouble(&ok);
            if (!ok || !std::isfinite(value))
              throw std::invalid_argument(
                  ("Invalid numeric GFM tuning argument: " +
                   argument.toStdString())
                      .c_str());
            gfmModelParameters.insert(parameter, value);
          }
        }
        const double activeEventTime = longRun ? 0.5 : 0.05;
        const double reactiveEventTime = longRun ? 0.8 : 0.08;
        const double tailStart = longRun ? duration * 0.75 : 0.15;
        const double tailEnd = longRun ? duration * 0.95 : 0.19;
        if (longRun && duration <= reactiveEventTime)
          throw std::invalid_argument(
              "Long-run GFM diagnostic duration must exceed 0.8 seconds.");
        QVariantMap gfmGenerator{
            {QStringLiteral("id"), QStringLiteral("verify_gfm")},
            {QStringLiteral("bus"), QStringLiteral("bus2")},
            {QStringLiteral("ratedPowerVA"), 50000.0},
            {QStringLiteral("activePowerW"), 5000.0},
            {QStringLiteral("reactivePowerVar"), 0.0},
            {QStringLiteral("voltageV"), 400.0},
            {QStringLiteral("modelKind"), QStringLiteral("ssn-gfm")}};
        if (!gfmModelParameters.isEmpty())
          gfmGenerator.insert(QStringLiteral("modelParameters"),
                              gfmModelParameters);
        const QVariantMap network{
            {QStringLiteral("sourceBus"), QStringLiteral("bus1")},
            {QStringLiteral("sourceVoltageKv"), 0.4},
            {QStringLiteral("frequencyHz"), 50.0},
            {QStringLiteral("timeStepSeconds"), dpStep},
            {QStringLiteral("simulationTimeSeconds"), duration},
            {QStringLiteral("plotBus"), QStringLiteral("bus2")},
            {QStringLiteral("plotLine"), QStringLiteral("line1")},
            {QStringLiteral("guiLoggingOptions"),
             QVariantMap{{QStringLiteral("controllerStates"), true}}},
            {QStringLiteral("buses"),
             QVariantList{
                 QVariantMap{{QStringLiteral("id"), QStringLiteral("bus1")},
                             {QStringLiteral("name"), QStringLiteral("Grid")},
                             {QStringLiteral("nominalVoltageV"), 400.0}},
                 QVariantMap{{QStringLiteral("id"), QStringLiteral("bus2")},
                             {QStringLiteral("name"), QStringLiteral("GFM")},
                             {QStringLiteral("nominalVoltageV"), 400.0}}}},
            {QStringLiteral("lines"),
             QVariantList{
                 QVariantMap{{QStringLiteral("id"), QStringLiteral("line1")},
                             {QStringLiteral("from"), QStringLiteral("bus1")},
                             {QStringLiteral("to"), QStringLiteral("bus2")},
                             {QStringLiteral("resistanceOhm"), 0.05},
                             {QStringLiteral("inductanceH"), 1e-3},
                             {QStringLiteral("capacitanceF"), 1e-6},
                             {QStringLiteral("modelKind"),
                              QStringLiteral("ssn-pi-line")}}}},
            {QStringLiteral("loads"),
             QVariantList{
                 QVariantMap{{QStringLiteral("id"), QStringLiteral("load1")},
                             {QStringLiteral("bus"), QStringLiteral("bus2")},
                             {QStringLiteral("activePowerKw"), 10.0},
                             {QStringLiteral("reactivePowerKvar"), 0.0},
                             {QStringLiteral("modelKind"),
                              QStringLiteral("ssn-impedance-load")}}}},
            {QStringLiteral("generators"), QVariantList{gfmGenerator}}};
        const QString gfmDisplayName = QStringLiteral("Generator 1 at GFM");
        const QString gfmActivePowerName =
            QStringLiteral("Active power · %1").arg(gfmDisplayName);
        const QString gfmReactivePowerName =
            QStringLiteral("Reactive power · %1").arg(gfmDisplayName);
        const QString gfmFrequencyName =
            QStringLiteral("Frequency · %1").arg(gfmDisplayName);
        QVariantMap eventNetwork = network;
        QVariantList events;
        if (!diagnoseDpGfmQOnly)
          events.push_back(QVariantMap{
              {QStringLiteral("type"), QStringLiteral("setpoint")},
              {QStringLiteral("target"), QStringLiteral("verify_gfm")},
              {QStringLiteral("parameter"), QStringLiteral("activePowerW")},
              {QStringLiteral("value"), 10000.0},
              {QStringLiteral("timeSeconds"), activeEventTime}});
        if (!diagnoseDpGfmPOnly)
          events.push_back(QVariantMap{
              {QStringLiteral("type"), QStringLiteral("setpoint")},
              {QStringLiteral("target"), QStringLiteral("verify_gfm")},
              {QStringLiteral("parameter"), QStringLiteral("reactivePowerVar")},
              {QStringLiteral("value"), 2000.0},
              {QStringLiteral("timeSeconds"), reactiveEventTime}});
        eventNetwork.insert(QStringLiteral("events"), events);
        const QVariantMap baseline =
            DpsimNetworkRunner{}.run(QStringLiteral("DP"), network);
        const QVariantMap stepped =
            DpsimNetworkRunner{}.run(QStringLiteral("DP"), eventNetwork);
        QVariantMap emtNetwork = network;
        QVariantMap emtEventNetwork = eventNetwork;
        emtNetwork.insert(QStringLiteral("timeStepSeconds"), emtStep);
        emtEventNetwork.insert(QStringLiteral("timeStepSeconds"), emtStep);
        const QVariantMap emtBaseline =
            DpsimNetworkRunner{}.run(QStringLiteral("EMT"), emtNetwork);
        const QVariantMap emtStepped =
            DpsimNetworkRunner{}.run(QStringLiteral("EMT"), emtEventNetwork);
        const auto controllerStateCount = [](const QVariantMap &result) {
          int count = 0;
          for (const QVariant &entry :
               result.value(QStringLiteral("plotSeries")).toList())
            count += entry.toMap()
                         .value(QStringLiteral("name"))
                         .toString()
                         .startsWith(QStringLiteral("controller_verify_gfm_"));
          return count;
        };
        if (controllerStateCount(baseline) < 11 ||
            controllerStateCount(emtBaseline) < 11)
          throw std::runtime_error("GFM controller-state logging did not "
                                   "expose the expected DP and EMT states.");
        const auto findSeries = [](const QVariantMap &result,
                                   const QString &name) -> QVariantMap {
          const QVariantList series =
              result.value(QStringLiteral("plotSeries")).toList();
          const auto found = std::find_if(
              series.cbegin(), series.cend(), [&name](const QVariant &entry) {
                return entry.toMap().value(QStringLiteral("name")).toString() ==
                       name;
              });
          return found == series.cend() ? QVariantMap{} : found->toMap();
        };
        const auto frequencyResultMatchesTrace =
            [&findSeries, &gfmFrequencyName](const QVariantMap &result) {
              const QVariantList times =
                  result.value(QStringLiteral("time")).toList();
              const QVariantList values =
                  result.value(QStringLiteral("frequency")).toList();
              const QVariantMap trace = findSeries(result, gfmFrequencyName);
              const QVariantList traceValues =
                  trace.value(QStringLiteral("values")).toList();
              return !times.isEmpty() && values.size() == times.size() &&
                     !traceValues.isEmpty() &&
                     std::isfinite(values.constLast().toDouble()) &&
                     std::abs(values.constLast().toDouble() -
                              traceValues.constLast().toDouble()) < 1e-9;
            };
        const QVariantMap baselineP = findSeries(baseline, gfmActivePowerName);
        const QVariantMap baselineQ =
            findSeries(baseline, gfmReactivePowerName);
        const QVariantMap steppedP = findSeries(stepped, gfmActivePowerName);
        const QVariantMap steppedQ = findSeries(stepped, gfmReactivePowerName);
        const QVariantMap emtBaselineP =
            findSeries(emtBaseline, gfmActivePowerName);
        const QVariantMap emtBaselineQ =
            findSeries(emtBaseline, gfmReactivePowerName);
        const QVariantMap emtSteppedP =
            findSeries(emtStepped, gfmActivePowerName);
        const QVariantMap emtSteppedQ =
            findSeries(emtStepped, gfmReactivePowerName);
        const QVariantMap baselineFrequency =
            findSeries(baseline, gfmFrequencyName);
        const QVariantMap steppedFrequency =
            findSeries(stepped, gfmFrequencyName);
        const QVariantMap emtBaselineFrequency =
            findSeries(emtBaseline, gfmFrequencyName);
        const QVariantMap emtSteppedFrequency =
            findSeries(emtStepped, gfmFrequencyName);
        const auto tailMean = [tailStart, tailEnd](const QVariantMap &map) {
          const QVariantList times =
              map.value(QStringLiteral("times")).toList();
          const QVariantList values =
              map.value(QStringLiteral("values")).toList();
          double sum = 0.0, maximum = 0.0;
          qsizetype count = 0;
          for (qsizetype i = 0; i < std::min(times.size(), values.size());
               ++i) {
            const double time = times[i].toDouble();
            const double value = values[i].toDouble();
            if (!std::isfinite(time) || !std::isfinite(value))
              return std::tuple<double, double, qsizetype>{
                  std::numeric_limits<double>::quiet_NaN(), 0.0, 0};
            maximum = std::max(maximum, std::abs(value));
            if (time >= tailStart && time <= tailEnd) {
              sum += value;
              ++count;
            }
          }
          return std::tuple<double, double, qsizetype>{
              count ? sum / static_cast<double>(count) : 0.0, maximum, count};
        };
        if (baselineP.isEmpty() || baselineQ.isEmpty() || steppedP.isEmpty() ||
            steppedQ.isEmpty() || emtBaselineP.isEmpty() ||
            emtBaselineQ.isEmpty() || emtSteppedP.isEmpty() ||
            emtSteppedQ.isEmpty())
          throw std::runtime_error(
              "The focused DP/EMT GFM run omitted P/Q traces.");
        if (!frequencyResultMatchesTrace(baseline) ||
            !frequencyResultMatchesTrace(stepped) ||
            !frequencyResultMatchesTrace(emtBaseline) ||
            !frequencyResultMatchesTrace(emtStepped))
          throw std::runtime_error(
              "The GUI Frequency result is not backed by the measured SSN GFM "
              "frequency trace.");
        const auto [baseP, maxBaseP, nBaseP] = tailMean(baselineP);
        const auto [baseQ, maxBaseQ, nBaseQ] = tailMean(baselineQ);
        const auto [eventP, maxEventP, nEventP] = tailMean(steppedP);
        const auto [eventQ, maxEventQ, nEventQ] = tailMean(steppedQ);
        const auto [emtBaseP, maxEmtBaseP, nEmtBaseP] = tailMean(emtBaselineP);
        const auto [emtBaseQ, maxEmtBaseQ, nEmtBaseQ] = tailMean(emtBaselineQ);
        const auto [emtEventP, maxEmtEventP, nEmtEventP] =
            tailMean(emtSteppedP);
        const auto [emtEventQ, maxEmtEventQ, nEmtEventQ] =
            tailMean(emtSteppedQ);
        const double pStep = eventP - baseP;
        const double qStep = eventQ - baseQ;
        const double emtPStep = emtEventP - emtBaseP;
        const double emtQStep = emtEventQ - emtBaseQ;
        const auto [baseFrequency, maxBaseFrequency, nBaseFrequency] =
            tailMean(baselineFrequency);
        const auto [eventFrequency, maxEventFrequency, nEventFrequency] =
            tailMean(steppedFrequency);
        const auto [emtBaseFrequency, maxEmtBaseFrequency, nEmtBaseFrequency] =
            tailMean(emtBaselineFrequency);
        const auto [emtEventFrequency, maxEmtEventFrequency,
                    nEmtEventFrequency] = tailMean(emtSteppedFrequency);
        const bool stable =
            nBaseP > 100 && nBaseQ > 100 && nEventP > 100 && nEventQ > 100 &&
            nEmtBaseP > 100 && nEmtBaseQ > 100 && nEmtEventP > 100 &&
            nEmtEventQ > 100 && std::isfinite(baseP) && std::isfinite(baseQ) &&
            std::isfinite(eventP) && std::isfinite(eventQ) &&
            std::abs(baseP - 5000.0) < 250.0 && std::abs(baseQ) < 1500.0 &&
            std::abs(pStep) < 250.0 && qStep < -500.0 &&
            std::abs(qStep) < 2500.0 && std::abs(baseP - emtBaseP) < 250.0 &&
            std::abs(baseQ - emtBaseQ) < 250.0 &&
            std::abs(eventP - emtEventP) < 250.0 &&
            std::abs(eventQ - emtEventQ) < 250.0 &&
            std::abs(pStep - emtPStep) < 250.0 &&
            std::abs(qStep - emtQStep) < 250.0 && nBaseFrequency > 100 &&
            nEventFrequency > 100 && nEmtBaseFrequency > 100 &&
            nEmtEventFrequency > 100 && std::isfinite(baseFrequency) &&
            std::isfinite(eventFrequency) && std::isfinite(emtBaseFrequency) &&
            std::isfinite(emtEventFrequency) &&
            std::abs(baseFrequency - 50.0) < 0.05 &&
            std::abs(emtBaseFrequency - 50.0) < 0.05 &&
            std::abs(baseFrequency - emtBaseFrequency) < 0.05 &&
            std::abs(eventFrequency - emtEventFrequency) < 0.05 &&
            std::max({maxBaseFrequency, maxEventFrequency, maxEmtBaseFrequency,
                      maxEmtEventFrequency}) < 55.0 &&
            std::max({maxBaseP, maxBaseQ, maxEventP, maxEventQ, maxEmtBaseP,
                      maxEmtBaseQ, maxEmtEventP, maxEmtEventQ}) < 50000.0;
        const double expectedEventP = diagnoseDpGfmQOnly ? 5000.0 : 10000.0;
        const bool qResponseAcceptable =
            diagnoseDpGfmPOnly
                ? std::abs(eventQ - baseQ) < 500.0 &&
                      std::abs(emtEventQ - emtBaseQ) < 500.0
                : eventQ > baseQ + 100.0 && emtEventQ > emtBaseQ + 100.0;
        const bool longRunStable =
            nBaseP > 100 && nBaseQ > 100 && nEventP > 100 && nEventQ > 100 &&
            nEmtBaseP > 100 && nEmtBaseQ > 100 && nEmtEventP > 100 &&
            nEmtEventQ > 100 && std::isfinite(baseP) && std::isfinite(baseQ) &&
            std::isfinite(eventP) && std::isfinite(eventQ) &&
            std::isfinite(emtBaseP) && std::isfinite(emtBaseQ) &&
            std::isfinite(emtEventP) && std::isfinite(emtEventQ) &&
            std::abs(baseP - 5000.0) < 500.0 && std::abs(baseQ) < 1500.0 &&
            std::abs(emtBaseP - 5000.0) < 500.0 &&
            std::abs(emtBaseQ) < 1500.0 &&
            std::abs(eventP - expectedEventP) < 1000.0 &&
            std::abs(emtEventP - expectedEventP) < 1000.0 &&
            qResponseAcceptable && std::abs(eventP - emtEventP) < 1500.0 &&
            std::abs(eventQ - emtEventQ) < 750.0 &&
            std::max({maxBaseP, maxBaseQ, maxEventP, maxEventQ, maxEmtBaseP,
                      maxEmtBaseQ, maxEmtEventP, maxEmtEventQ}) < 50000.0 &&
            std::max({maxBaseFrequency, maxEventFrequency, maxEmtBaseFrequency,
                      maxEmtEventFrequency}) < 55.0;
        std::cout << (diagnoseDpGfm ? "Long-run DP SSN GFM "
                                    : "Focused DP SSN GFM ")
                  << dpStep * 1e6 << " μs: baseline tail P/Q=" << baseP << "/"
                  << baseQ << ", stepped tail P/Q=" << eventP << "/" << eventQ
                  << ", peak |P/Q|=" << std::max(maxBaseP, maxEventP) << "/"
                  << std::max(maxBaseQ, maxEventQ) << "\n";
        std::cout << (diagnoseDpGfm ? "Long-run EMT SSN GFM "
                                    : "Matched EMT SSN GFM ")
                  << emtStep * 1e6 << " μs: baseline tail P/Q=" << emtBaseP
                  << "/" << emtBaseQ << ", stepped tail P/Q=" << emtEventP
                  << "/" << emtEventQ
                  << ", peak |P/Q|=" << std::max(maxEmtBaseP, maxEmtEventP)
                  << "/" << std::max(maxEmtBaseQ, maxEmtEventQ)
                  << ", samples=" << nEmtBaseP << "/" << nEmtBaseQ << "/"
                  << nEmtEventP << "/" << nEmtEventQ << "\n";
        std::cout << "DP tail frequency (baseline/event): " << baseFrequency
                  << "/" << eventFrequency
                  << " Hz; EMT tail frequency: " << emtBaseFrequency << "/"
                  << emtEventFrequency << " Hz; "
                  << "finite frequency samples=" << nBaseFrequency << "/"
                  << nEventFrequency << "/" << nEmtBaseFrequency << "/"
                  << nEmtEventFrequency
                  << ", peak magnitudes=" << maxBaseFrequency << "/"
                  << maxEventFrequency << "/" << maxEmtBaseFrequency << "/"
                  << maxEmtEventFrequency << " Hz\n";
        if (!stable && !diagnoseDpGfm)
          throw std::runtime_error(
              QStringLiteral(
                  "Focused DP GFM reference/stability check failed (ΔP=%1 W, "
                  "ΔQ=%2 var).")
                  .arg(pStep, 0, 'g', 8)
                  .arg(qStep, 0, 'g', 8)
                  .toStdString());
        if (diagnoseDpGfm && !longRunStable)
          throw std::runtime_error(
              "Long-run DP/EMT GFM stability or P/Q setpoint tracking failed; "
              "inspect the printed tails, peaks, and frequency traces.");
        if (diagnoseDpGfm)
          std::cout << "Long-run DP/EMT GFM boundedness, setpoint tracking, "
                       "and parity passed.\n";
        else
          std::cout << "Focused 0.2 s DP/EMT SSN GFM initialization, bounded "
                       "short-transient response, and P/Q parity passed; "
                       "long-run setpoint stability remains unverified.\n";
        return EXIT_SUCCESS;
      }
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
      const auto transformerResistanceCase = [](double resistance) {
        return QVariantMap{
            {QStringLiteral("sourceBus"), QStringLiteral("primary")},
            {QStringLiteral("sourceVoltageKv"), 0.4},
            {QStringLiteral("frequencyHz"), 50.0},
            {QStringLiteral("timeStepSeconds"), 5e-5},
            {QStringLiteral("simulationTimeSeconds"), 0.1},
            {QStringLiteral("plotBus"), QStringLiteral("secondary")},
            {QStringLiteral("buses"),
             QVariantList{
                 QVariantMap{{QStringLiteral("id"), QStringLiteral("primary")},
                             {QStringLiteral("name"), QStringLiteral("Grid")},
                             {QStringLiteral("nominalVoltageV"), 400.0}},
                 QVariantMap{
                     {QStringLiteral("id"), QStringLiteral("secondary")},
                     {QStringLiteral("name"), QStringLiteral("Secondary")},
                     {QStringLiteral("nominalVoltageV"), 230.0}}}},
            {QStringLiteral("transformers"),
             QVariantList{QVariantMap{
                 {QStringLiteral("id"), QStringLiteral("test_transformer")},
                 {QStringLiteral("from"), QStringLiteral("primary")},
                 {QStringLiteral("to"), QStringLiteral("secondary")},
                 {QStringLiteral("modelKind"),
                  QStringLiteral("ssn-transformer")},
                 {QStringLiteral("nominalVoltagePrimaryV"), 400.0},
                 {QStringLiteral("nominalVoltageSecondaryV"), 230.0},
                 {QStringLiteral("ratedPowerVA"), 50000.0},
                 {QStringLiteral("ratioAbs"), 400.0 / 230.0},
                 {QStringLiteral("resistanceOhm"), resistance},
                 {QStringLiteral("inductanceH"), 2e-4},
                 {QStringLiteral("noLoadCurrentPu"), 0.01},
                 {QStringLiteral("noLoadLossPu"), 0.001}}}},
            {QStringLiteral("loads"),
             QVariantList{QVariantMap{
                 {QStringLiteral("id"), QStringLiteral("test_load")},
                 {QStringLiteral("bus"), QStringLiteral("secondary")},
                 {QStringLiteral("modelKind"),
                  QStringLiteral("ssn-impedance-load")},
                 {QStringLiteral("activePowerKw"), 30.0},
                 {QStringLiteral("reactivePowerKvar"), 5.0}}}}};
      };
      const auto secondaryVoltageTail = [](const QVariantMap &result,
                                           const QString &signalName) {
        const QVariantList series =
            result.value(QStringLiteral("plotSeries")).toList();
        const auto found = std::find_if(
            series.cbegin(), series.cend(),
            [&signalName](const QVariant &entry) {
              return entry.toMap().value(QStringLiteral("name")).toString() ==
                     signalName;
            });
        if (found == series.cend())
          throw std::runtime_error(
              "Transformer loss regression omitted the secondary voltage "
              "trace.");
        const QVariantList values =
            found->toMap().value(QStringLiteral("values")).toList();
        if (values.size() < 10)
          throw std::runtime_error(
              (QStringLiteral("Transformer loss regression returned only %1 "
                              "secondary-voltage samples for %2.")
                   .arg(values.size())
                   .arg(signalName))
                  .toStdString());
        const qsizetype start = values.size() * 3 / 4;
        double sum = 0.0;
        for (qsizetype i = start; i < values.size(); ++i)
          sum += values[i].toDouble();
        return sum / static_cast<double>(values.size() - start);
      };
      for (const QString &mode :
           {QStringLiteral("DP"), QStringLiteral("EMT")}) {
        const QVariantMap lowResistance =
            adapter.run(mode, QStringLiteral("slack-piline-load"),
                        transformerResistanceCase(1e-5));
        const QVariantMap finiteResistance =
            adapter.run(mode, QStringLiteral("slack-piline-load"),
                        transformerResistanceCase(0.5));
        const QString voltageSignalName =
            mode == QStringLiteral("EMT")
                ? QStringLiteral("Voltage RMS · pu · Node 2")
                : QStringLiteral("Voltage at Secondary · phase A magnitude");
        const double lowVoltage =
            secondaryVoltageTail(lowResistance, voltageSignalName);
        const double lossyVoltage =
            secondaryVoltageTail(finiteResistance, voltageSignalName);
        const double responseThreshold =
            mode == QStringLiteral("EMT") ? 1e-3 : 0.1;
        if (!std::isfinite(lowVoltage) || !std::isfinite(lossyVoltage) ||
            std::abs(lowVoltage - lossyVoltage) < responseThreshold)
          throw std::runtime_error(
              (mode +
               QStringLiteral(" SSN transformer ignored its series "
                              "resistance (secondary-voltage delta=%1 %2).")
                   .arg(std::abs(lowVoltage - lossyVoltage), 0, 'g', 8)
                   .arg(mode == QStringLiteral("EMT") ? QStringLiteral("pu")
                                                      : QStringLiteral("V")))
                  .toStdString());
        std::cout << mode.toStdString()
                  << " SSN transformer series-resistance response: secondary "
                     "voltage "
                  << lowVoltage << " -> " << lossyVoltage << " V\n";
      }
      const auto strongestLoadStepVoltageResponse =
          [](const QVariantMap &baseline, const QVariantMap &stepped) {
            double strongestRelativeDelta = 0.0;
            double strongestBeforeDelta = 0.0;
            QString strongestSignal;
            const auto seriesByName = [](const QVariantMap &result) {
              QMap<QString, QVariantMap> indexed;
              for (const QVariant &entry :
                   result.value(QStringLiteral("plotSeries")).toList()) {
                const QVariantMap signal = entry.toMap();
                const QString name =
                    signal.value(QStringLiteral("name")).toString();
                const bool isVoltageMagnitude =
                    name.contains(QStringLiteral("Voltage")) &&
                    (name.contains(QStringLiteral("magnitude"),
                                   Qt::CaseInsensitive) ||
                     name.contains(QStringLiteral("RMS"), Qt::CaseInsensitive));
                if (isVoltageMagnitude)
                  indexed.insert(name, signal);
              }
              return indexed;
            };
            const QMap<QString, QVariantMap> baselineVoltageSeries =
                seriesByName(baseline);
            const QMap<QString, QVariantMap> eventVoltageSeries =
                seriesByName(stepped);
            for (auto it = eventVoltageSeries.cbegin();
                 it != eventVoltageSeries.cend(); ++it) {
              const auto reference = baselineVoltageSeries.constFind(it.key());
              if (reference == baselineVoltageSeries.cend())
                continue;
              const QVariantList eventTimes =
                  it.value().value(QStringLiteral("times")).toList();
              const QVariantList eventValues =
                  it.value().value(QStringLiteral("values")).toList();
              const QVariantList baseTimes =
                  reference.value().value(QStringLiteral("times")).toList();
              const QVariantList baseValues =
                  reference.value().value(QStringLiteral("values")).toList();
              const qsizetype count =
                  qMin(qMin(eventTimes.size(), eventValues.size()),
                       qMin(baseTimes.size(), baseValues.size()));
              double eventBefore = 0.0, baseBefore = 0.0;
              double eventAfter = 0.0, baseAfter = 0.0;
              qsizetype beforeSamples = 0, afterSamples = 0;
              for (qsizetype i = 0; i < count; ++i) {
                const double eventTime = eventTimes[i].toDouble();
                const double baseTime = baseTimes[i].toDouble();
                if (!std::isfinite(eventTime) || !std::isfinite(baseTime) ||
                    std::abs(eventTime - baseTime) > 1e-9)
                  continue;
                const double steppedValue = eventValues[i].toDouble();
                const double baselineValue = baseValues[i].toDouble();
                if (!std::isfinite(steppedValue) ||
                    !std::isfinite(baselineValue))
                  continue;
                if (eventTime >= 0.01 && eventTime < 0.045) {
                  eventBefore += steppedValue;
                  baseBefore += baselineValue;
                  ++beforeSamples;
                } else if (eventTime >= 0.055 && eventTime < 0.095) {
                  eventAfter += steppedValue;
                  baseAfter += baselineValue;
                  ++afterSamples;
                }
              }
              if (beforeSamples < 20 || afterSamples < 20)
                continue;
              eventBefore /= static_cast<double>(beforeSamples);
              baseBefore /= static_cast<double>(beforeSamples);
              eventAfter /= static_cast<double>(afterSamples);
              baseAfter /= static_cast<double>(afterSamples);
              const double scale =
                  std::max({1.0, std::abs(eventAfter), std::abs(baseAfter)});
              const double beforeDelta =
                  std::abs(eventBefore - baseBefore) / scale;
              const double afterDelta =
                  std::abs(eventAfter - baseAfter) / scale;
              if (afterDelta > strongestRelativeDelta) {
                strongestRelativeDelta = afterDelta;
                strongestBeforeDelta = beforeDelta;
                strongestSignal = it.key();
              }
            }
            return QVariantMap{
                {QStringLiteral("relativeDelta"), strongestRelativeDelta},
                {QStringLiteral("beforeRelativeDelta"), strongestBeforeDelta},
                {QStringLiteral("signal"), strongestSignal}};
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
              {QStringLiteral("ratedPowerVA"), 500e6},
              {QStringLiteral("activePowerW"), 100000.0},
              {QStringLiteral("reactivePowerVar"), 0.0},
              {QStringLiteral("voltageV"), 345000.0},
              {QStringLiteral("modelKind"), QStringLiteral("ssn-gfm")}});
          dpGfmEventConfiguration.insert(QStringLiteral("generators"),
                                         generators);
          QString gfmBusDisplayName = QStringLiteral("Bus");
          for (const QVariant &busValue :
               configuration.value(QStringLiteral("buses")).toList()) {
            const QVariantMap bus = busValue.toMap();
            if (bus.value(QStringLiteral("id")).toString() != gfmBus)
              continue;
            gfmBusDisplayName =
                bus.value(QStringLiteral("name"), QStringLiteral("Bus"))
                    .toString();
            if (gfmBusDisplayName.isEmpty())
              gfmBusDisplayName = QStringLiteral("Bus");
            break;
          }
          const QString dpGfmDisplayName = QStringLiteral("Generator %1 at %2")
                                               .arg(generators.size())
                                               .arg(gfmBusDisplayName);
          const QString dpGfmActivePowerName =
              QStringLiteral("Active power · %1").arg(dpGfmDisplayName);
          const QString dpGfmReactivePowerName =
              QStringLiteral("Reactive power · %1").arg(dpGfmDisplayName);
          dpGfmEventConfiguration.insert(
              QStringLiteral("simulationTimeSeconds"), 0.2);
          dpGfmEventConfiguration.insert(QStringLiteral("timeStepSeconds"),
                                         5e-6);
          QVariantMap dpGfmBaselineConfiguration = dpGfmEventConfiguration;
          dpGfmBaselineConfiguration.insert(QStringLiteral("events"),
                                            QVariantList{});
          const QVariantMap dpGfmBaselineResult = adapter.run(
              QStringLiteral("DP"), templateId, dpGfmBaselineConfiguration);
          dpGfmEventConfiguration.insert(
              QStringLiteral("events"),
              QVariantList{
                  QVariantMap{
                      {QStringLiteral("type"), QStringLiteral("setpoint")},
                      {QStringLiteral("target"), QStringLiteral("verify_gfm")},
                      {QStringLiteral("parameter"),
                       QStringLiteral("activePowerW")},
                      {QStringLiteral("value"), 200000.0},
                      {QStringLiteral("timeSeconds"), 0.05}},
                  QVariantMap{
                      {QStringLiteral("type"), QStringLiteral("setpoint")},
                      {QStringLiteral("target"), QStringLiteral("verify_gfm")},
                      {QStringLiteral("parameter"),
                       QStringLiteral("reactivePowerVar")},
                      {QStringLiteral("value"), 100000.0},
                      {QStringLiteral("timeSeconds"), 0.08}}});
          QVariantMap dpGfmEventResult;
          try {
            dpGfmEventResult = adapter.run(QStringLiteral("DP"), templateId,
                                           dpGfmEventConfiguration);
          } catch (const std::exception &error) {
            throw std::runtime_error(
                (QStringLiteral("DP GFM setpoint event run failed: ") +
                 QString::fromUtf8(error.what()))
                    .toStdString());
          }
          const QVariantList dpGfmSeries =
              dpGfmEventResult.value(QStringLiteral("plotSeries")).toList();
          const QVariantList dpGfmBaselineSeries =
              dpGfmBaselineResult.value(QStringLiteral("plotSeries")).toList();
          const auto dpGfmPower = std::find_if(
              dpGfmSeries.cbegin(), dpGfmSeries.cend(),
              [&dpGfmActivePowerName](const QVariant &v) {
                return v.toMap().value(QStringLiteral("name")).toString() ==
                       dpGfmActivePowerName;
              });
          const auto findPowerSeries = [](const QVariantList &series,
                                          const QString &name) {
            return std::find_if(series.cbegin(), series.cend(),
                                [&name](const QVariant &entry) {
                                  return entry.toMap()
                                             .value(QStringLiteral("name"))
                                             .toString() == name;
                                });
          };
          const auto dpGfmReactive =
              findPowerSeries(dpGfmSeries, dpGfmReactivePowerName);
          const auto dpGfmBaselinePower =
              findPowerSeries(dpGfmBaselineSeries, dpGfmActivePowerName);
          const auto dpGfmBaselineReactive =
              findPowerSeries(dpGfmBaselineSeries, dpGfmReactivePowerName);
          if (dpGfmPower == dpGfmSeries.cend() ||
              dpGfmReactive == dpGfmSeries.cend() ||
              dpGfmBaselinePower == dpGfmBaselineSeries.cend() ||
              dpGfmBaselineReactive == dpGfmBaselineSeries.cend())
            throw std::runtime_error("The DP GFM setpoint regression omitted "
                                     "P/Q baseline or event traces.");
          const auto tailMean = [](const QVariant &series) {
            const QVariantMap map = series.toMap();
            const QVariantList times =
                map.value(QStringLiteral("times")).toList();
            const QVariantList values =
                map.value(QStringLiteral("values")).toList();
            const qsizetype count = std::min(times.size(), values.size());
            double total = 0.0;
            qsizetype samples = 0;
            for (qsizetype i = 0; i < count; ++i) {
              const double time = times[i].toDouble();
              if (time < 0.15 || time > 0.19)
                continue;
              const double value = values[i].toDouble();
              if (!std::isfinite(time) || !std::isfinite(value))
                return std::pair<double, qsizetype>{
                    std::numeric_limits<double>::quiet_NaN(), 0};
              total += value;
              ++samples;
            }
            return std::pair<double, qsizetype>{
                samples ? total / static_cast<double>(samples) : 0.0, samples};
          };
          const auto baselineP = tailMean(*dpGfmBaselinePower);
          const auto eventP = tailMean(*dpGfmPower);
          const auto baselineQ = tailMean(*dpGfmBaselineReactive);
          const auto eventQ = tailMean(*dpGfmReactive);
          if (baselineP.second < 100 || eventP.second < 100 ||
              baselineQ.second < 100 || eventQ.second < 100 ||
              !std::isfinite(baselineP.first) || !std::isfinite(eventP.first) ||
              !std::isfinite(baselineQ.first) || !std::isfinite(eventQ.first) ||
              std::abs(eventP.first) > 1e9 || std::abs(eventQ.first) > 1e9 ||
              eventP.first - baselineP.first < 1000.0 ||
              std::abs(eventQ.first - baselineQ.first) < 1000.0)
            throw std::runtime_error(
                (QStringLiteral(
                     "The DP SSN GFM P/Q regression failed (P "
                     "baseline/event=%1/%2 W, Q baseline/event=%3/%4 var, "
                     "samples=%5/%6/%7/%8).")
                     .arg(baselineP.first, 0, 'g', 8)
                     .arg(eventP.first, 0, 'g', 8)
                     .arg(baselineQ.first, 0, 'g', 8)
                     .arg(eventQ.first, 0, 'g', 8)
                     .arg(baselineP.second)
                     .arg(eventP.second)
                     .arg(baselineQ.second)
                     .arg(eventQ.second) +
                 QStringLiteral("; ΔP=%1 W, ΔQ=%2 var")
                     .arg(eventP.first - baselineP.first, 0, 'g', 8)
                     .arg(eventQ.first - baselineQ.first, 0, 'g', 8))
                    .toStdString());
          std::cout << "ieee39 DP SSN GFM 0.15–0.19 s mean response: ΔP="
                    << eventP.first - baselineP.first
                    << " W, ΔQ=" << eventQ.first - baselineQ.first
                    << " var; baseline P/Q=" << baselineP.first << "/"
                    << baselineQ.first << ", stepped P/Q=" << eventP.first
                    << "/" << eventQ.first << "\n";
          if (verifyDpGfmStability) {
            std::cout << "DP SSN GFM 5 μs diagnostic run completed\n";
            return EXIT_SUCCESS;
          }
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
        const QVariantMap emtVoltageResponse =
            strongestLoadStepVoltageResponse(baselineEmtResult, eventResult);
        const double emtVoltageDelta =
            emtVoltageResponse.value(QStringLiteral("relativeDelta"))
                .toDouble();
        const double emtVoltageBeforeDelta =
            emtVoltageResponse.value(QStringLiteral("beforeRelativeDelta"))
                .toDouble();
        if (emtVoltageDelta < 1e-5 || emtVoltageBeforeDelta > 1e-6)
          throw std::runtime_error(
              (templateId +
               QStringLiteral(" EMT load step did not produce a clean "
                              "bus-voltage response (pre-event Δ=%1 pu, "
                              "post-event Δ=%2 pu, signal=%3).")
                   .arg(emtVoltageBeforeDelta, 0, 'g', 8)
                   .arg(emtVoltageDelta, 0, 'g', 8)
                   .arg(emtVoltageResponse.value(QStringLiteral("signal"))
                            .toString()))
                  .toStdString());
        std::cout << templateId.toStdString()
                  << " EMT load step changed bus voltage "
                  << emtVoltageResponse.value(QStringLiteral("signal"))
                         .toString()
                         .toStdString()
                  << " by " << emtVoltageDelta
                  << " pu relative to its no-event run; pre-event delta="
                  << emtVoltageBeforeDelta << " pu\n";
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
        const QVariantMap dpVoltageResponse =
            strongestLoadStepVoltageResponse(baselineDpResult, dpEventResult);
        const double dpVoltageDelta =
            dpVoltageResponse.value(QStringLiteral("relativeDelta")).toDouble();
        const double dpVoltageBeforeDelta =
            dpVoltageResponse.value(QStringLiteral("beforeRelativeDelta"))
                .toDouble();
        if (dpVoltageDelta < 1e-5 || dpVoltageBeforeDelta > 1e-6)
          throw std::runtime_error(
              (templateId +
               QStringLiteral(
                   " DP load step did not produce a clean bus-voltage response "
                   "(pre-event Δ=%1 pu, post-event Δ=%2 pu, signal=%3).")
                   .arg(dpVoltageBeforeDelta, 0, 'g', 8)
                   .arg(dpVoltageDelta, 0, 'g', 8)
                   .arg(dpVoltageResponse.value(QStringLiteral("signal"))
                            .toString()))
                  .toStdString());
        std::cout << templateId.toStdString()
                  << " DP load step changed bus voltage "
                  << dpVoltageResponse.value(QStringLiteral("signal"))
                         .toString()
                         .toStdString()
                  << " by " << dpVoltageDelta
                  << " pu relative to its no-event run; pre-event delta="
                  << dpVoltageBeforeDelta << " pu\n";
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
                     .startsWith(QStringLiteral("Current through Switch ")))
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
        QString addedGfmBusName = QStringLiteral("Bus");
        for (const QVariant &busValue :
             configuration.value(QStringLiteral("buses")).toList()) {
          const QVariantMap bus = busValue.toMap();
          if (bus.value(QStringLiteral("id")).toString() != addedGeneratorBus)
            continue;
          addedGfmBusName =
              bus.value(QStringLiteral("name"), QStringLiteral("Bus"))
                  .toString();
          if (addedGfmBusName.isEmpty())
            addedGfmBusName = QStringLiteral("Bus");
          break;
        }
        const qsizetype addedGfmGeneratorNumber =
            std::distance(translatedGenerators.cbegin(), translatedGfm) + 1;
        const QString addedGfmDisplayName = QStringLiteral("Generator %1 at %2")
                                                .arg(addedGfmGeneratorNumber)
                                                .arg(addedGfmBusName);
        const QString addedGfmCurrentName =
            QStringLiteral("Current from %1").arg(addedGfmDisplayName);
        const QString addedGfmPowerName =
            QStringLiteral("Active power · %1").arg(addedGfmDisplayName);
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
              if (!signalName.startsWith(QStringLiteral("Voltage at ")))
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
              if (signalName != addedGfmCurrentName)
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
                [&addedGfmPowerName](
                    const QVariantList &series) -> QVariantList {
              const auto found =
                  std::find_if(series.cbegin(), series.cend(),
                               [&addedGfmPowerName](const QVariant &entry) {
                                 return entry.toMap()
                                            .value(QStringLiteral("name"))
                                            .toString() == addedGfmPowerName;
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
                !(changedGfmPowerMean < originalGfmPowerMean) ||
                measuredPowerDifference < 5e6)
              throw std::runtime_error(
                  QStringLiteral("%1 EMT GFM output did not respond to the "
                                 "lower active-power setpoint (original mean "
                                 "%2 MW, edited mean %3 MW)")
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
      std::cerr << (verifyDpGfmStability || diagnoseDpGfm
                        ? "GFM verification failed: "
                        : "Network benchmark verification failed: ")
                << error.what() << '\n';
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
        if (!controller.running())
          throw std::runtime_error(
              QStringLiteral("The sequential-run simulation did not start "
                             "(previewing=%1, mode=%2, template=%3).")
                  .arg(controller.previewing())
                  .arg(controller.mode(), controller.templateId())
                  .toStdString());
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
        ieee9Controller.setTemplateId(QStringLiteral("ieee9-pf"));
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
      const QVariantMap pristineCanvas = controller.configuration();
      const double originalRuntime =
          pristineCanvas.value(QStringLiteral("simulationTimeSeconds"), 0.1)
              .toDouble();
      if (controller.templateId() != QStringLiteral("emt3-canvas") ||
          controller.mode() != QStringLiteral("EMT") || controller.modified() ||
          !pristineCanvas.value(QStringLiteral("buses")).toList().isEmpty() ||
          !pristineCanvas.value(QStringLiteral("emt3Components"))
               .toList()
               .isEmpty())
        throw std::runtime_error(
            "A fresh GUI did not start idle on a blank editable canvas.");
      controller.setConfigurationValue(QStringLiteral("simulationTimeSeconds"),
                                       0.234);
      GuiController nextSession;
      if (std::abs(nextSession.configuration()
                       .value(QStringLiteral("simulationTimeSeconds"), 0.1)
                       .toDouble() -
                   originalRuntime) > 1e-12 ||
          nextSession.modified() ||
          nextSession.templateId() != QStringLiteral("emt3-canvas") ||
          !nextSession.configuration()
               .value(QStringLiteral("buses"))
               .toList()
               .isEmpty())
        throw std::runtime_error(
            "An in-session demo edit leaked into the next fresh session.");
      controller.setConfigurationValue(QStringLiteral("simulationTimeSeconds"),
                                       originalRuntime);
      QString rejection;
      try {
        DpsimSimulationAdapter{}.run(QStringLiteral("EMT"),
                                     QStringLiteral("ieee9-pf"), {});
      } catch (const std::exception &error) {
        rejection = QString::fromUtf8(error.what());
      }
      if (!rejection.contains(QStringLiteral("not been migrated")) ||
          !rejection.contains(QStringLiteral("three-phase SSN")))
        throw std::runtime_error(
            "The unconverted IEEE 9 template did not receive its explicit "
            "SSN-only EMT rejection.");
      QTextStream(stdout)
          << "Fresh blank canvas stays idle in EMT; unmigrated IEEE 9 EMT "
             "request is explicitly rejected\n";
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
  if (app.arguments().contains(QStringLiteral("--verify-recovery-snapshot"))) {
    try {
      QStandardPaths::setTestModeEnabled(true);
      const QString appDataDirectory =
          QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
      const QString recoveryPath =
          QDir(appDataDirectory)
              .filePath(QStringLiteral("recovery/unsaved-project.sim"));
      QDir(appDataDirectory).removeRecursively();
      {
        GuiController controller;
        controller.setTemplateId(QStringLiteral("slack-piline-load"));
        controller.setMode(QStringLiteral("EMT"));
        controller.setComponentValue(QStringLiteral("load"),
                                     QStringLiteral("load1"),
                                     QStringLiteral("activePowerKw"), 432.1);
        if (!controller.modified() || !controller.autosaveRecoverySnapshot() ||
            !controller.recoveryAvailable() || !controller.modified() ||
            !controller.projectPath().isEmpty() ||
            !QFileInfo::exists(recoveryPath))
          throw std::runtime_error(
              "Autosaving a draft changed the document state or did not write "
              "a recovery copy.");
      }
      const QByteArray originalRecoveryBytes = [&recoveryPath]() {
        QFile recovery(recoveryPath);
        return recovery.open(QIODevice::ReadOnly) ? recovery.readAll()
                                                  : QByteArray{};
      }();
      {
        GuiController controller;
        if (!controller.recoveryAvailable() ||
            controller.autosaveRecoverySnapshot())
          throw std::runtime_error(
              "A fresh session did not pause for the recovery decision.");
        QFile recovery(recoveryPath);
        if (!recovery.open(QIODevice::ReadOnly) ||
            recovery.readAll() != originalRecoveryBytes)
          throw std::runtime_error(
              "The undecided recovery copy was overwritten at startup.");
        if (!controller.restoreRecoverySnapshot() ||
            !controller.projectPath().isEmpty() || !controller.modified() ||
            !controller.recoveryAvailable() ||
            !qFuzzyCompare(controller.configuration()
                               .value(QStringLiteral("loads"))
                               .toList()
                               .first()
                               .toMap()
                               .value(QStringLiteral("activePowerKw"))
                               .toDouble(),
                           432.1))
          throw std::runtime_error(
              "Restoring recovery did not preserve the draft as unsaved work.");
        controller.discardRecoverySnapshot();
        if (controller.recoveryAvailable() || QFileInfo::exists(recoveryPath))
          throw std::runtime_error("Discarding recovery left its file behind.");
      }
      QDir(appDataDirectory).removeRecursively();
      QTextStream(stdout)
          << "Autosave recovery preserved the draft, required a startup "
             "decision, restored it as unsaved, and discarded it cleanly\n";
      return EXIT_SUCCESS;
    } catch (const std::exception &error) {
      QTextStream(stderr) << "Recovery snapshot verification failed: "
                          << error.what() << '\n';
      return EXIT_FAILURE;
    }
  }
  if (app.arguments().contains(QStringLiteral("--verify-layout-persistence"))) {
    try {
      QTemporaryDir temporary;
      if (!temporary.isValid())
        throw std::runtime_error("Could not create a layout test folder.");
      GuiController controller;
      controller.setTemplateId(QStringLiteral("ieee9-pf"));
      controller.autoLayout(QStringLiteral("Ignored legacy label"), 1600.0,
                            900.0);
      const QVariantMap before = controller.configuration();
      const QVariantMap expectedPositions =
          before.value(QStringLiteral("diagramPositions")).toMap();
      const QVariantMap expectedRoutes =
          before.value(QStringLiteral("diagramRoutes")).toMap();
      const QString projectPath =
          temporary.filePath(QStringLiteral("layout-roundtrip.sim"));
      if (expectedPositions.isEmpty() || expectedRoutes.isEmpty() ||
          before.value(QStringLiteral("diagramCanvasWidth")).toDouble() <=
              0.0 ||
          before.value(QStringLiteral("diagramCanvasHeight")).toDouble() <=
              0.0 ||
          !controller.saveCase(QUrl::fromLocalFile(projectPath)))
        throw std::runtime_error(
            "Auto Layout did not produce a saveable canvas diagram.");
      GuiController restored;
      if (!restored.loadCase(QUrl::fromLocalFile(projectPath)))
        throw std::runtime_error("Could not reopen the saved layout project.");
      const QVariantMap after = restored.configuration();
      if (restored.templateId() != QStringLiteral("ieee9-pf") ||
          after.value(QStringLiteral("layoutBuses")) !=
              before.value(QStringLiteral("layoutBuses")) ||
          after.value(QStringLiteral("diagramPositions")).toMap() !=
              expectedPositions ||
          after.value(QStringLiteral("diagramRoutes")).toMap() !=
              expectedRoutes ||
          after.value(QStringLiteral("diagramCanvasWidth")) !=
              before.value(QStringLiteral("diagramCanvasWidth")) ||
          after.value(QStringLiteral("diagramCanvasHeight")) !=
              before.value(QStringLiteral("diagramCanvasHeight")))
        throw std::runtime_error(
            "Saving and reopening changed the auto-layout geometry.");
      for (const int busCount : {9, 39, 118}) {
        const QString profilePath =
            GuiPaths::dataFile(QStringLiteral("demo-ieee%1.xml").arg(busCount));
        if (!QFileInfo::exists(profilePath))
          throw std::runtime_error(("Could not find the bundled IEEE" +
                                    std::to_string(busCount) + " CIM profile.")
                                       .c_str());
        GuiController imported;
        imported.importCimFiles(QVariantList{QUrl::fromLocalFile(profilePath)});
        imported.autoLayout(QStringLiteral("Ignored legacy label"), 1600.0,
                            900.0);
        const QVariantMap importedBefore = imported.configuration();
        const QString importedPath = temporary.filePath(
            QStringLiteral("ieee%1-layout-roundtrip.sim").arg(busCount));
        if (!imported.errorTitle().isEmpty() ||
            importedBefore.value(QStringLiteral("diagramPositions"))
                .toMap()
                .isEmpty() ||
            importedBefore.value(QStringLiteral("diagramRoutes"))
                .toMap()
                .isEmpty() ||
            !imported.saveCase(QUrl::fromLocalFile(importedPath)))
          throw std::runtime_error(("Could not save the imported IEEE" +
                                    std::to_string(busCount) + " auto layout.")
                                       .c_str());
        GuiController importedRestored;
        if (!importedRestored.loadCase(QUrl::fromLocalFile(importedPath)))
          throw std::runtime_error(("Could not reopen the imported IEEE" +
                                    std::to_string(busCount) +
                                    " layout project.")
                                       .c_str());
        const QVariantMap importedAfter = importedRestored.configuration();
        if (importedRestored.templateId() != QStringLiteral("cim-import") ||
            importedAfter.value(QStringLiteral("buses")) !=
                importedBefore.value(QStringLiteral("buses")) ||
            importedAfter.value(QStringLiteral("diagramPositions")) !=
                importedBefore.value(QStringLiteral("diagramPositions")) ||
            importedAfter.value(QStringLiteral("diagramRoutes")) !=
                importedBefore.value(QStringLiteral("diagramRoutes")) ||
            importedAfter.value(QStringLiteral("diagramCanvasWidth")) !=
                importedBefore.value(QStringLiteral("diagramCanvasWidth")) ||
            importedAfter.value(QStringLiteral("diagramCanvasHeight")) !=
                importedBefore.value(QStringLiteral("diagramCanvasHeight")))
          throw std::runtime_error(
              ("Imported IEEE" + std::to_string(busCount) +
               " auto-layout geometry changed across save/reopen.")
                  .c_str());
      }
      QTextStream(stdout)
          << "Built-in IEEE9 and imported IEEE9/39/118 auto-layout positions, "
             "routes, canvas dimensions, and bus coordinates survived "
             "project save/reopen\n";
      return EXIT_SUCCESS;
    } catch (const std::exception &error) {
      QTextStream(stderr) << "Layout persistence verification failed: "
                          << error.what() << '\n';
      return EXIT_FAILURE;
    }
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
      const QString rawFixturePath =
          temporary.filePath(QStringLiteral("full-run.csv"));
      QFile rawFixture(rawFixturePath);
      const QByteArray rawFixtureBytes("time,voltage\n0,1\n0.1,0.99\n");
      if (!rawFixture.open(QIODevice::WriteOnly) ||
          rawFixture.write(rawFixtureBytes) != rawFixtureBytes.size() ||
          !rawFixture.flush())
        throw std::runtime_error(
            "Could not create the full-resolution result fixture.");
      rawFixture.close();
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
           QVariantList{QVariantMap{{QStringLiteral("path"), rawFixturePath},
                                    {QStringLiteral("sampleCount"), 2}},
                        QVariantMap{{QStringLiteral("path"),
                                     temporary.filePath(QStringLiteral(
                                         "already-missing.csv"))},
                                    {QStringLiteral("sampleCount"), 2}}}}};
      const QString resultReference =
          controller.archivePlotRunSnapshot(archivedRunId, expectedRunResult);
      if (resultReference.isEmpty())
        throw std::runtime_error("Could not archive the plot result fixture.");
      const QVariantMap expectedWorkspace{
          {QStringLiteral("rows"), 3},
          {QStringLiteral("columns"), 2},
          {QStringLiteral("syncX"), true},
          {QStringLiteral("parameterTableExpanded"), true},
          {QStringLiteral("parameterTableTabIndex"), 4},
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
          temporary.filePath(QStringLiteral("roundtrip.sim")));
      if (!controller.saveCase(projectUrl) || controller.modified())
        throw std::runtime_error(
            "Saving did not write the project or clear its dirty state.");
      QFile portableProject(projectUrl.toLocalFile());
      if (!portableProject.open(QIODevice::ReadOnly))
        throw std::runtime_error("Could not inspect the portable .sim data.");
      QJsonParseError portableProjectError{};
      const QJsonDocument portableProjectDocument = QJsonDocument::fromJson(
          portableProject.readAll(), &portableProjectError);
      const QJsonObject portableRun = portableProjectDocument.object()
                                          .value(QStringLiteral("workspace"))
                                          .toObject()
                                          .value(QStringLiteral("plotRuns"))
                                          .toArray()
                                          .first()
                                          .toObject();
      const QByteArray portableProjectBytes =
          portableProjectDocument.toJson(QJsonDocument::Compact);
      if (portableProjectError.error != QJsonParseError::NoError ||
          !portableRun.value(QStringLiteral("embeddedSnapshotZ")).isString() ||
          portableRun.value(QStringLiteral("embeddedRawFiles"))
                  .toArray()
                  .size() != 1 ||
          portableRun.contains(QStringLiteral("resultReference")) ||
          portableProjectBytes.contains(rawFixturePath.toUtf8()) ||
          portableProjectBytes.contains(
              QByteArrayLiteral("already-missing.csv")))
        throw std::runtime_error(
            "The .sim file did not bundle plot samples and full-resolution "
            "result data without an external archive path.");
      if (!QFile::remove(resultReference) || !QFile::remove(rawFixturePath))
        throw std::runtime_error(
            "Could not remove external result files before the portable "
            "project restore check.");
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
      QString restoredRawFixturePath;
      QEventLoop snapshotLoadLoop;
      QTimer snapshotLoadTimeout;
      snapshotLoadTimeout.setSingleShot(true);
      QObject::connect(
          &controller, &GuiController::plotRunSnapshotLoaded, &snapshotLoadLoop,
          [&snapshotLoadLoop, &archivedRunId, &asynchronouslyLoadedSnapshot,
           &asynchronousSnapshotNotice, &asynchronousSnapshotReceived,
           &restoredRawFixturePath](const QString &runId,
                                    const QVariantMap &result,
                                    const QString &notice) {
            if (runId != archivedRunId)
              return;
            asynchronouslyLoadedSnapshot = result;
            asynchronousSnapshotNotice = notice;
            const QVariantList rawSources =
                result.value(QStringLiteral("rawDataSources")).toList();
            if (!rawSources.isEmpty())
              restoredRawFixturePath = rawSources.first()
                                           .toMap()
                                           .value(QStringLiteral("path"))
                                           .toString();
            asynchronousSnapshotReceived = true;
            snapshotLoadLoop.quit();
          });
      QObject::connect(&snapshotLoadTimeout, &QTimer::timeout,
                       &snapshotLoadLoop, &QEventLoop::quit);
      const QString restoredResultReference =
          restoredWorkspace.value(QStringLiteral("plotRuns"))
              .toList()
              .first()
              .toMap()
              .value(QStringLiteral("resultReference"))
              .toString();
      controller.loadPlotRunSnapshotAsync(archivedRunId,
                                          restoredResultReference);
      snapshotLoadTimeout.start(5000);
      snapshotLoadLoop.exec();
      QFile restoredRawFixture(restoredRawFixturePath);
      if (!asynchronousSnapshotReceived ||
          asynchronouslyLoadedSnapshot.value(QStringLiteral("plotSeries")) !=
              expectedRunResult.value(QStringLiteral("plotSeries")) ||
          !asynchronousSnapshotNotice.contains(
              QStringLiteral("unavailable when this project was saved")) ||
          !restoredRawFixture.open(QIODevice::ReadOnly) ||
          restoredRawFixture.readAll() != rawFixtureBytes)
        throw std::runtime_error(
            "The project did not restore its plot samples and full-resolution "
            "result data after the external files were removed.");
      if (controller.projectPath() != projectUrl.toLocalFile() ||
          controller.templateId() != QStringLiteral("slack-piline-load") ||
          controller.mode() != QStringLiteral("EMT") ||
          controller.symbolStyle() != QStringLiteral("IEC") ||
          restoredConfiguration != expectedConfiguration ||
          restoredWorkspace != expectedWorkspace || events.size() != 1 ||
          controller.loadPlotRunSnapshot(restoredResultReference)
                  .value(QStringLiteral("plotSeries")) !=
              expectedRunResult.value(QStringLiteral("plotSeries")) ||
          events.first()
                  .toMap()
                  .value(QStringLiteral("timeSeconds"))
                  .toDouble() != 0.025)
        throw std::runtime_error(
            "Project round-trip changed the network, layout, parameters, or "
            "scheduled event.");
      const QStringList activityLogs = controller.logs();
      if (std::any_of(activityLogs.cbegin(), activityLogs.cend(),
                      [](const QString &message) {
                        return message.contains(
                            QStringLiteral("Full-resolution CSV data is "
                                           "unavailable"));
                      }))
        throw std::runtime_error(
            "Restoring bundled plot data reported a missing full-resolution "
            "CSV source.");
      QFile savedProject(projectUrl.toLocalFile());
      if (!savedProject.open(QIODevice::ReadOnly))
        throw std::runtime_error("Could not inspect the saved project schema.");
      QJsonParseError savedProjectError{};
      const QJsonDocument savedProjectDocument =
          QJsonDocument::fromJson(savedProject.readAll(), &savedProjectError);
      if (savedProjectError.error != QJsonParseError::NoError ||
          savedProjectDocument.object()
                  .value(QStringLiteral("schemaVersion"))
                  .toInt() != 4 ||
          savedProjectDocument.object()
                  .value(QStringLiteral("formatId"))
                  .toString() != QStringLiteral("org.dpsim.gui.project") ||
          savedProjectDocument.object()
                  .value(QStringLiteral("appearance"))
                  .toObject()
                  .value(QStringLiteral("canvasSymbolStyle"))
                  .toString() != QStringLiteral("IEC"))
        throw std::runtime_error(
            "Saving did not write the version 4 .sim project schema.");
      QJsonObject legacyProject = savedProjectDocument.object();
      legacyProject.insert(QStringLiteral("schemaVersion"), 1);
      legacyProject.remove(QStringLiteral("formatId"));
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
      QJsonObject version2Project = savedProjectDocument.object();
      version2Project.insert(QStringLiteral("schemaVersion"), 2);
      version2Project.remove(QStringLiteral("formatId"));
      const QUrl version2Url = QUrl::fromLocalFile(
          temporary.filePath(QStringLiteral("legacy-v2.dpsim.json")));
      QFile version2File(version2Url.toLocalFile());
      const QByteArray version2Bytes = QJsonDocument(version2Project).toJson();
      if (!version2File.open(QIODevice::WriteOnly) ||
          version2File.write(version2Bytes) != version2Bytes.size() ||
          !version2File.flush())
        throw std::runtime_error("Could not create a version 2 project file.");
      version2File.close();
      if (!controller.loadCase(version2Url) ||
          controller.symbolStyle() != QStringLiteral("IEC") ||
          controller.configuration() != expectedConfiguration ||
          controller.modified())
        throw std::runtime_error(
            "Version 2 project migration did not preserve its appearance or "
            "network configuration.");
      QJsonObject version3Project = savedProjectDocument.object();
      version3Project.insert(QStringLiteral("schemaVersion"), 3);
      QJsonObject version3Workspace =
          version3Project.value(QStringLiteral("workspace")).toObject();
      QJsonArray version3Runs =
          version3Workspace.value(QStringLiteral("plotRuns")).toArray();
      if (version3Runs.isEmpty())
        throw std::runtime_error("The project fixture has no plot run.");
      QJsonObject version3Run = version3Runs.first().toObject();
      version3Run.remove(QStringLiteral("embeddedSnapshotZ"));
      version3Run.remove(QStringLiteral("embeddedRawFiles"));
      version3Run.insert(QStringLiteral("resultReference"),
                         QStringLiteral("legacy-v3-result.json"));
      version3Runs.replace(0, version3Run);
      version3Workspace.insert(QStringLiteral("plotRuns"), version3Runs);
      version3Project.insert(QStringLiteral("workspace"), version3Workspace);
      const QUrl version3Url = QUrl::fromLocalFile(
          temporary.filePath(QStringLiteral("legacy-v3.sim")));
      QFile version3File(version3Url.toLocalFile());
      const QByteArray version3Bytes = QJsonDocument(version3Project).toJson();
      if (!version3File.open(QIODevice::WriteOnly) ||
          version3File.write(version3Bytes) != version3Bytes.size() ||
          !version3File.flush())
        throw std::runtime_error("Could not create a version 3 project file.");
      version3File.close();
      if (!controller.loadCase(version3Url) ||
          controller.symbolStyle() != QStringLiteral("IEC") ||
          controller.configuration() != expectedConfiguration ||
          controller.workspaceState()
                  .value(QStringLiteral("plotRuns"))
                  .toList()
                  .first()
                  .toMap()
                  .value(QStringLiteral("resultReference")) !=
              QStringLiteral("legacy-v3-result.json") ||
          controller.modified())
        throw std::runtime_error(
            "Version 3 project migration did not preserve the model or its "
            "legacy plot reference.");
      QJsonObject unsupportedFormatProject = savedProjectDocument.object();
      unsupportedFormatProject.insert(QStringLiteral("formatId"),
                                      QStringLiteral("org.example.other"));
      const QUrl unsupportedFormatUrl = QUrl::fromLocalFile(
          temporary.filePath(QStringLiteral("unsupported-format.sim")));
      QFile unsupportedFormatFile(unsupportedFormatUrl.toLocalFile());
      const QByteArray unsupportedFormatBytes =
          QJsonDocument(unsupportedFormatProject).toJson();
      if (!unsupportedFormatFile.open(QIODevice::WriteOnly) ||
          unsupportedFormatFile.write(unsupportedFormatBytes) !=
              unsupportedFormatBytes.size() ||
          !unsupportedFormatFile.flush())
        throw std::runtime_error(
            "Could not create an unsupported project format file.");
      unsupportedFormatFile.close();
      const QVariantMap beforeUnsupportedFormat = controller.configuration();
      const QString pathBeforeUnsupportedFormat = controller.projectPath();
      if (controller.loadCase(unsupportedFormatUrl) ||
          controller.configuration() != beforeUnsupportedFormat ||
          controller.projectPath() != pathBeforeUnsupportedFormat ||
          !controller.errorTitle().contains(QStringLiteral("format"),
                                            Qt::CaseInsensitive))
        throw std::runtime_error(
            "A project with an unknown format ID was accepted or replaced "
            "the current model.");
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
      QFile::remove(restoredResultReference);
      QFile::remove(restoredRawFixturePath);
      std::cout << "Version 4 .sim save/load and version 1/2/3 migrations "
                   "preserved network parameters, layout, events, workspace, "
                   "symbol style, mode, plot samples, full-resolution data, "
                   "and clean/dirty state after external files were removed; "
                   "unknown format IDs and malformed project data were "
                   "rejected without replacing the current model\n";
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
                                   0.015);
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
  if (app.arguments().contains(
          QStringLiteral("--verify-ieee9-dynamic-ssn-gate"))) {
    try {
      const auto modesFor = [](const QString &templateId) {
        for (const QVariant &value : DpsimSimulationAdapter{}.templates()) {
          const QVariantMap entry = value.toMap();
          if (entry.value(QStringLiteral("id")).toString() == templateId)
            return entry.value(QStringLiteral("modes")).toStringList();
        }
        return QStringList{};
      };
      if (modesFor(QStringLiteral("ieee9-pf")) !=
              QStringList{QStringLiteral("PF")} ||
          modesFor(QStringLiteral("emt3-canvas")) !=
              QStringList{QStringLiteral("PF"), QStringLiteral("DP"),
                          QStringLiteral("EMT")})
        throw std::runtime_error(
            "The GUI domain selector does not match template SSN support.");
      GuiController startupDefaults;
      if (startupDefaults.mode() != QStringLiteral("PF"))
        throw std::runtime_error(
            "The IEEE9 GUI did not start in its supported PF domain.");
      for (const char *mode : {"DP", "EMT"}) {
        bool rejected = false;
        try {
          DpsimSimulationAdapter{}.run(mode, "ieee9-pf", {});
        } catch (const std::runtime_error &error) {
          rejected = std::string(error.what()).find("not been migrated") !=
                     std::string::npos;
        }
        if (!rejected)
          throw std::runtime_error(
              std::string("Built-in IEEE9 ") + mode +
              " simulation did not reject its non-SSN legacy model.");
      }
      DpsimIeee9Runner legacyRunner;
      for (const char *mode : {"DP", "EMT"}) {
        bool rejected = false;
        try {
          legacyRunner.run(mode, {});
        } catch (const std::invalid_argument &error) {
          rejected = std::string(error.what())
                         .find("registered three-phase SSN models") !=
                     std::string::npos;
        }
        if (!rejected)
          throw std::runtime_error(
              std::string("The direct IEEE9 ") + mode +
              " runner still allows its conventional dynamic assembly.");
      }
      std::cout << "Built-in IEEE9 DP/EMT requests reject legacy dynamic "
                   "models at both the adapter and runner entry points.\n";
      return EXIT_SUCCESS;
    } catch (const std::exception &error) {
      std::cerr << "IEEE9 SSN-only gate verification failed: " << error.what()
                << '\n';
      return EXIT_FAILURE;
    }
  }
  if (app.arguments().contains(QStringLiteral("--verify-ieee9-edits"))) {
    try {
      GuiController startupDefaults;
      if (startupDefaults.mode() != QStringLiteral("PF"))
        throw std::runtime_error(
            "A newly opened IEEE9 GUI did not select its supported PF mode.");
      GuiController staleEventController;
      staleEventController.setTemplateId(QStringLiteral("ieee9-pf"));
      const QString staleExtraLoad = staleEventController.createComponent(
          QStringLiteral("rx-load"), 0.4, 0.4);
      staleEventController.setTemplateId(QStringLiteral("ieee118"));
      if (staleEventController.mode() != QStringLiteral("PF"))
        throw std::runtime_error(
            "Selecting a benchmark changed the current PF mode.");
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
          std::none_of(ieee118Loads.cbegin(), ieee118Loads.cend(),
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
      std::cout << "GUI startup defaults to IEEE9's supported PF domain and "
                   "IEEE case switching clears stale event targets\n";
      return EXIT_SUCCESS;
    } catch (const std::exception &error) {
      std::cerr << "IEEE 9-bus edit verification failed: " << error.what()
                << '\n';
      return EXIT_FAILURE;
    }
  }
  if (app.arguments().contains(QStringLiteral("--run-ieee9-timing-smoke"))) {
    DpsimIeee9Runner runner;
    try {
      for (const QString &mode :
           {QStringLiteral("DP"), QStringLiteral("EMT")}) {
        bool rejected = false;
        try {
          runner.run(mode, {});
        } catch (const std::invalid_argument &error) {
          rejected = std::string(error.what())
                         .find("registered three-phase SSN models") !=
                     std::string::npos;
        }
        if (!rejected)
          throw std::runtime_error(
              (mode + QStringLiteral(" bypassed the IEEE9 SSN-only gate."))
                  .toStdString());
      }
      std::cout << "IEEE 9-bus direct dynamic runner rejects conventional "
                   "models.\n";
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
        {QStringLiteral("timeStepSeconds"), 5e-5},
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
      const auto hasFrequencyAndRotorSpeed = [](const QVariantMap &result) {
        const QVariantList plots =
            result.value(QStringLiteral("plotSeries")).toList();
        const auto frequency = std::find_if(
            plots.cbegin(), plots.cend(), [](const QVariant &entry) {
              return entry.toMap()
                  .value(QStringLiteral("name"))
                  .toString()
                  .startsWith(QStringLiteral("Frequency · "));
            });
        if (frequency == plots.cend())
          return false;
        const QVariantMap trace = frequency->toMap();
        const QVariantList values =
            trace.value(QStringLiteral("values")).toList();
        const bool frequencyIsValid =
            trace.value(QStringLiteral("unit")).toString() ==
                QStringLiteral("Hz") &&
            values.size() >= 2 &&
            std::all_of(values.cbegin(), values.cend(),
                        [](const QVariant &value) {
                          const double hz = value.toDouble();
                          return std::isfinite(hz) && std::abs(hz - 50.0) < 1.0;
                        });
        const bool rotorSpeedIsPresent = std::any_of(
            plots.cbegin(), plots.cend(), [](const QVariant &entry) {
              const QVariantMap signal = entry.toMap();
              return signal.value(QStringLiteral("name"))
                         .toString()
                         .startsWith(QStringLiteral("Rotor speed · ")) &&
                     signal.value(QStringLiteral("unit")).toString() ==
                         QStringLiteral("pu");
            });
        return frequencyIsValid && rotorSpeedIsPresent;
      };
      if (!hasFrequencyAndRotorSpeed(dp) || !hasFrequencyAndRotorSpeed(emt)) {
        const auto signalValues = [](const QVariantMap &result) {
          QStringList details;
          for (const QVariant &entry :
               result.value(QStringLiteral("plotSeries")).toList()) {
            const QVariantMap signal = entry.toMap();
            const QString name =
                signal.value(QStringLiteral("name")).toString();
            if (!name.startsWith(QStringLiteral("Frequency · ")) &&
                !name.startsWith(QStringLiteral("Rotor speed · ")))
              continue;
            const QVariantList values =
                signal.value(QStringLiteral("values")).toList();
            details << QStringLiteral("%1 [%2] n=%3 first=%4 last=%5")
                           .arg(name,
                                signal.value(QStringLiteral("unit")).toString())
                           .arg(values.size())
                           .arg(values.isEmpty() ? 0.0
                                                 : values.first().toDouble())
                           .arg(values.isEmpty() ? 0.0
                                                 : values.last().toDouble());
          }
          return details.join(QStringLiteral("; "));
        };
        throw std::runtime_error(
            QStringLiteral("The SSN synchronous-generator DP/EMT results did "
                           "not include a human-readable measured frequency "
                           "and per-unit rotor speed (DP: %1; EMT: %2).")
                .arg(signalValues(dp), signalValues(emt))
                .toStdString());
      }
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
  if (app.arguments().contains(QStringLiteral("--run-dp-ph3-ssn-smoke"))) {
    QVariantMap configuration{
        {QStringLiteral("sourceVoltageKv"), 0.4},
        {QStringLiteral("sourceBus"), QStringLiteral("bus1")},
        {QStringLiteral("frequencyHz"), 50.0},
        {QStringLiteral("timeStepSeconds"), 1e-5},
        {QStringLiteral("simulationTimeSeconds"), 1.0},
        {QStringLiteral("plotBus"), QStringLiteral("bus2")},
        {QStringLiteral("plotLine"), QStringLiteral("line1")},
        {QStringLiteral("buses"),
         QVariantList{
             QVariantMap{{QStringLiteral("id"), QStringLiteral("bus1")},
                         {QStringLiteral("name"), QStringLiteral("Bus 1")},
                         {QStringLiteral("nominalVoltageV"), 400.0}},
             QVariantMap{{QStringLiteral("id"), QStringLiteral("bus2")},
                         {QStringLiteral("name"), QStringLiteral("Bus 2")},
                         {QStringLiteral("nominalVoltageV"), 400.0}}}},
        {QStringLiteral("lines"),
         QVariantList{QVariantMap{
             {QStringLiteral("id"), QStringLiteral("line1")},
             {QStringLiteral("from"), QStringLiteral("bus1")},
             {QStringLiteral("to"), QStringLiteral("bus2")},
             {QStringLiteral("modelKind"), QStringLiteral("ssn-pi-line")},
             {QStringLiteral("resistanceOhm"), 1e-6},
             {QStringLiteral("inductanceH"), 1e-6},
             {QStringLiteral("capacitanceF"), 1e-6}}}},
        {QStringLiteral("loads"),
         QVariantList{
             QVariantMap{{QStringLiteral("id"), QStringLiteral("load1")},
                         {QStringLiteral("bus"), QStringLiteral("bus2")},
                         {QStringLiteral("modelKind"),
                          QStringLiteral("ssn-impedance-load")},
                         {QStringLiteral("activePowerKw"), 5.0},
                         {QStringLiteral("reactivePowerKvar"), 1.0}}}}};
    configuration.insert(
        QStringLiteral("passives"),
        QVariantList{
            QVariantMap{
                {QStringLiteral("id"), QStringLiteral("capacitor1")},
                {QStringLiteral("kind"), QStringLiteral("ssn-capacitor")},
                {QStringLiteral("bus"), QStringLiteral("bus2")},
                {QStringLiteral("value"), 10e-6}},
            QVariantMap{
                {QStringLiteral("id"), QStringLiteral("inductor1")},
                {QStringLiteral("kind"), QStringLiteral("ssn-inductor")},
                {QStringLiteral("bus"), QStringLiteral("bus2")},
                {QStringLiteral("value"), 0.1}}});
    configuration.insert(
        QStringLiteral("resistors"),
        QVariantList{
            QVariantMap{{QStringLiteral("id"), QStringLiteral("resistor1")},
                        {QStringLiteral("to"), QStringLiteral("bus2")},
                        {QStringLiteral("resistanceOhm"), 100.0}}});
    configuration.insert(
        QStringLiteral("generators"),
        QVariantList{QVariantMap{
            {QStringLiteral("id"), QStringLiteral("gfl1")},
            {QStringLiteral("bus"), QStringLiteral("bus2")},
            {QStringLiteral("ratedPowerVA"), 50000.0},
            {QStringLiteral("activePowerW"), 5000.0},
            {QStringLiteral("reactivePowerVar"), 1000.0},
            {QStringLiteral("voltageV"), 400.0},
            {QStringLiteral("modelKind"), QStringLiteral("ssn-gfl")}}});
    configuration.insert(QStringLiteral("switches"),
                         QVariantList{QVariantMap{
                             {QStringLiteral("id"), QStringLiteral("switch1")},
                             {QStringLiteral("from"), QStringLiteral("bus1")},
                             {QStringLiteral("to"), QStringLiteral("bus2")},
                             {QStringLiteral("openResistanceOhm"), 1e6},
                             {QStringLiteral("closedResistanceOhm"), 1e-3},
                             {QStringLiteral("closed"), true}}});
    configuration.insert(
        QStringLiteral("events"),
        QVariantList{
            QVariantMap{{QStringLiteral("type"), QStringLiteral("switch")},
                        {QStringLiteral("target"), QStringLiteral("switch1")},
                        {QStringLiteral("parameter"), QStringLiteral("closed")},
                        {QStringLiteral("timeSeconds"), 9.95e-1},
                        {QStringLiteral("value"), false}},
            QVariantMap{
                {QStringLiteral("type"), QStringLiteral("setpoint")},
                {QStringLiteral("target"), QStringLiteral("gfl1")},
                {QStringLiteral("parameter"), QStringLiteral("activePowerW")},
                {QStringLiteral("timeSeconds"), 3e-3},
                {QStringLiteral("value"), 6000.0}},
            QVariantMap{{QStringLiteral("type"), QStringLiteral("setpoint")},
                        {QStringLiteral("target"), QStringLiteral("gfl1")},
                        {QStringLiteral("parameter"),
                         QStringLiteral("reactivePowerVar")},
                        {QStringLiteral("timeSeconds"), 3.2e-1},
                        {QStringLiteral("value"), 1500.0}}});
    try {
      const QVariantMap result = DpsimSimulationAdapter{}.run(
          QStringLiteral("DP"), QStringLiteral("slack-piline-load"),
          configuration, std::make_shared<std::atomic_bool>(false));
      const int samples = result.value(QStringLiteral("sampleCount")).toInt();
      const auto series = result.value(QStringLiteral("plotSeries")).toList();
      const auto hasTrace = [&series](const QString &part) {
        return std::any_of(series.cbegin(), series.cend(),
                           [&part](const QVariant &entry) {
                             return entry.toMap()
                                 .value(QStringLiteral("name"))
                                 .toString()
                                 .contains(part, Qt::CaseInsensitive);
                           });
      };
      const auto hasMeasuredGflFrequency = [](const QVariantList &plots) {
        const auto signal = std::find_if(
            plots.cbegin(), plots.cend(), [](const QVariant &entry) {
              const QVariantMap trace = entry.toMap();
              const QString name =
                  trace.value(QStringLiteral("name")).toString();
              return name.startsWith(QStringLiteral("Frequency · ")) &&
                     name.contains(QStringLiteral("Generator 1 at Bus 2"));
            });
        if (signal == plots.cend())
          return false;
        const QVariantMap trace = signal->toMap();
        const QVariantList values =
            trace.value(QStringLiteral("values")).toList();
        return trace.value(QStringLiteral("unit")).toString() ==
                   QStringLiteral("Hz") &&
               values.size() >= 100 &&
               std::all_of(values.cbegin(), values.cend(),
                           [](const QVariant &value) {
                             const double hz = value.toDouble();
                             return std::isfinite(hz) && hz > 45.0 && hz < 55.0;
                           });
      };
      const bool dpGflFrequencyValid = hasMeasuredGflFrequency(series);
      const QVariantList dpFrequency =
          result.value(QStringLiteral("frequency")).toList();
      const bool dpFrequencySummaryValid =
          dpFrequency.size() >= 100 &&
          std::all_of(dpFrequency.cbegin(), dpFrequency.cend(),
                      [](const QVariant &value) {
                        const double hz = value.toDouble();
                        return std::isfinite(hz) && hz > 45.0 && hz < 55.0;
                      });
      const auto gflSignal = std::find_if(
          series.cbegin(), series.cend(), [](const QVariant &entry) {
            const QString name =
                entry.toMap().value(QStringLiteral("name")).toString();
            return name.startsWith(QStringLiteral("Active power · ")) &&
                   name.contains(QStringLiteral("Generator 1 at Bus 2"));
          });
      const auto meanPowerInWindow = [](const QVariant &entry, double start,
                                        double end) {
        const QVariantMap series = entry.toMap();
        const QVariantList times =
            series.value(QStringLiteral("times")).toList();
        const QVariantList values =
            series.value(QStringLiteral("values")).toList();
        double sum = 0.0;
        int count = 0;
        for (qsizetype i = 0; i < std::min(times.size(), values.size()); ++i) {
          const double time = times[i].toDouble();
          if (time < start || time >= end)
            continue;
          sum += values[i].toDouble();
          ++count;
        }
        return std::pair<double, int>{count ? sum / count : 0.0, count};
      };
      bool gflSignalFiniteAndResponsive = false;
      double dpGflInitialPower = 0.0;
      double dpGflFinalPower = 0.0;
      double dpGflWindowMean = 0.0;
      int dpGflWindowSamples = 0;
      if (gflSignal != series.cend()) {
        const QVariantList values =
            gflSignal->toMap().value(QStringLiteral("values")).toList();
        const bool bounded = std::all_of(
            values.cbegin(), values.cend(), [](const QVariant &value) {
              return std::abs(value.toDouble()) < 2e4;
            });
        gflSignalFiniteAndResponsive =
            values.size() >= 100 && bounded &&
            std::abs(values.last().toDouble() - values.first().toDouble()) >
                50.0;
        if (!values.isEmpty()) {
          dpGflInitialPower = values.first().toDouble();
          dpGflFinalPower = values.last().toDouble();
        }
        const auto window = meanPowerInWindow(*gflSignal, 2e-1, 3e-1);
        dpGflWindowMean = window.first;
        dpGflWindowSamples = window.second;
      }
      const auto dpGflReactiveSignal = std::find_if(
          series.cbegin(), series.cend(), [](const QVariant &entry) {
            const QString name =
                entry.toMap().value(QStringLiteral("name")).toString();
            return name.startsWith(QStringLiteral("Reactive power · ")) &&
                   name.contains(QStringLiteral("Generator 1 at Bus 2"));
          });
      double dpGflReactiveWindowMean = 0.0;
      double dpGflPreReactiveWindowMean = 0.0;
      int dpGflReactiveWindowSamples = 0;
      bool dpGflReactiveResponsive = false;
      if (dpGflReactiveSignal != series.cend()) {
        const QVariantList values = dpGflReactiveSignal->toMap()
                                        .value(QStringLiteral("values"))
                                        .toList();
        const bool bounded = std::all_of(
            values.cbegin(), values.cend(), [](const QVariant &value) {
              return std::abs(value.toDouble()) < 2e4;
            });
        dpGflReactiveResponsive = values.size() >= 900 && bounded &&
                                  std::abs(values.last().toDouble() -
                                           values.first().toDouble()) > 50.0;
        const auto window =
            meanPowerInWindow(*dpGflReactiveSignal, 4e-1, 4.4e-1);
        dpGflReactiveWindowMean = window.first;
        dpGflReactiveWindowSamples = window.second;
        dpGflPreReactiveWindowMean =
            meanPowerInWindow(*dpGflReactiveSignal, 2e-1, 3e-1).first;
      }
      const auto dpGflLateP = gflSignal != series.cend()
                                  ? meanPowerInWindow(*gflSignal, 8e-1, 9e-1)
                                  : std::pair<double, int>{0.0, 0};
      const auto dpGflLateQ =
          dpGflReactiveSignal != series.cend()
              ? meanPowerInWindow(*dpGflReactiveSignal, 8e-1, 9e-1)
              : std::pair<double, int>{0.0, 0};
      if (samples < 99000 || !gflSignalFiniteAndResponsive ||
          !dpGflFrequencyValid || !dpFrequencySummaryValid ||
          !hasTrace(QStringLiteral("Line Bus 1–Bus 2")) ||
          !hasTrace(QStringLiteral("Load 1 at Bus 2")) ||
          !hasTrace(QStringLiteral("Capacitor at Bus 2")) ||
          !hasTrace(QStringLiteral("Inductor at Bus 2")) ||
          !hasTrace(QStringLiteral("Resistor at Bus 2")) ||
          !hasTrace(QStringLiteral("Switch Bus 1–Bus 2")) ||
          !hasTrace(QStringLiteral("Generator 1 at Bus 2"))) {
        QStringList names;
        for (const QVariant &entry : series)
          names.push_back(
              entry.toMap().value(QStringLiteral("name")).toString());
        throw std::runtime_error(
            QStringLiteral("DP Ph3 SSN result check failed (samples=%1, "
                           "GFL responsive=%2, series=[%3]).")
                .arg(samples)
                .arg(gflSignalFiniteAndResponsive)
                .arg(names.join(QStringLiteral("; ")))
                .toStdString());
      }
      QVariantMap emtConfiguration = configuration;
      QVariantList emtGenerators =
          emtConfiguration.value(QStringLiteral("generators")).toList();
      if (!emtGenerators.isEmpty()) {
        QVariantMap gfl = emtGenerators.front().toMap();
        gfl.insert(QStringLiteral("modelKind"),
                   QStringLiteral("ssn-gfl-split"));
        emtGenerators.front() = gfl;
        emtConfiguration.insert(QStringLiteral("generators"), emtGenerators);
      }
      const QVariantMap emtResult = DpsimSimulationAdapter{}.run(
          QStringLiteral("EMT"), QStringLiteral("slack-piline-load"),
          emtConfiguration, std::make_shared<std::atomic_bool>(false));
      const auto emtSeries =
          emtResult.value(QStringLiteral("plotSeries")).toList();
      const bool emtGflFrequencyValid = hasMeasuredGflFrequency(emtSeries);
      const QVariantList emtFrequency =
          emtResult.value(QStringLiteral("frequency")).toList();
      const bool emtFrequencySummaryValid =
          emtFrequency.size() >= 100 &&
          std::all_of(emtFrequency.cbegin(), emtFrequency.cend(),
                      [](const QVariant &value) {
                        const double hz = value.toDouble();
                        return std::isfinite(hz) && hz > 45.0 && hz < 55.0;
                      });
      const bool emtResistorTrace = std::any_of(
          emtSeries.cbegin(), emtSeries.cend(), [](const QVariant &entry) {
            return entry.toMap()
                .value(QStringLiteral("name"))
                .toString()
                .contains(QStringLiteral("Resistor at Bus 2"),
                          Qt::CaseInsensitive);
          });
      const bool emtSwitchTrace = std::any_of(
          emtSeries.cbegin(), emtSeries.cend(), [](const QVariant &entry) {
            return entry.toMap()
                .value(QStringLiteral("name"))
                .toString()
                .contains(QStringLiteral("Switch Bus 1–Bus 2"),
                          Qt::CaseInsensitive);
          });
      const auto emtGflSignal = std::find_if(
          emtSeries.cbegin(), emtSeries.cend(), [](const QVariant &entry) {
            const QString name =
                entry.toMap().value(QStringLiteral("name")).toString();
            return name.startsWith(QStringLiteral("Active power · ")) &&
                   name.contains(QStringLiteral("Generator 1 at Bus 2"));
          });
      bool emtGflSignalFiniteAndResponsive = false;
      double emtGflInitialPower = 0.0;
      double emtGflFinalPower = 0.0;
      double emtGflWindowMean = 0.0;
      int emtGflWindowSamples = 0;
      if (emtGflSignal != emtSeries.cend()) {
        const QVariantList values =
            emtGflSignal->toMap().value(QStringLiteral("values")).toList();
        const bool bounded = std::all_of(
            values.cbegin(), values.cend(), [](const QVariant &value) {
              return std::abs(value.toDouble()) < 2e4;
            });
        emtGflSignalFiniteAndResponsive =
            values.size() >= 900 && bounded &&
            std::abs(values.last().toDouble() - values.first().toDouble()) >
                50.0;
        if (!values.isEmpty()) {
          emtGflInitialPower = values.first().toDouble();
          emtGflFinalPower = values.last().toDouble();
        }
        const auto window = meanPowerInWindow(*emtGflSignal, 2e-1, 3e-1);
        emtGflWindowMean = window.first;
        emtGflWindowSamples = window.second;
      }
      const auto emtGflReactiveSignal = std::find_if(
          emtSeries.cbegin(), emtSeries.cend(), [](const QVariant &entry) {
            const QString name =
                entry.toMap().value(QStringLiteral("name")).toString();
            return name.startsWith(QStringLiteral("Reactive power · ")) &&
                   name.contains(QStringLiteral("Generator 1 at Bus 2"));
          });
      double emtGflReactiveWindowMean = 0.0;
      double emtGflPreReactiveWindowMean = 0.0;
      int emtGflReactiveWindowSamples = 0;
      bool emtGflReactiveResponsive = false;
      if (emtGflReactiveSignal != emtSeries.cend()) {
        const QVariantList values = emtGflReactiveSignal->toMap()
                                        .value(QStringLiteral("values"))
                                        .toList();
        const bool bounded = std::all_of(
            values.cbegin(), values.cend(), [](const QVariant &value) {
              return std::abs(value.toDouble()) < 2e4;
            });
        emtGflReactiveResponsive = values.size() >= 900 && bounded &&
                                   std::abs(values.last().toDouble() -
                                            values.first().toDouble()) > 50.0;
        const auto window =
            meanPowerInWindow(*emtGflReactiveSignal, 4e-1, 4.4e-1);
        emtGflReactiveWindowMean = window.first;
        emtGflReactiveWindowSamples = window.second;
        emtGflPreReactiveWindowMean =
            meanPowerInWindow(*emtGflReactiveSignal, 2e-1, 3e-1).first;
      }
      const auto emtGflLateP =
          emtGflSignal != emtSeries.cend()
              ? meanPowerInWindow(*emtGflSignal, 8e-1, 9e-1)
              : std::pair<double, int>{0.0, 0};
      const auto emtGflLateQ =
          emtGflReactiveSignal != emtSeries.cend()
              ? meanPowerInWindow(*emtGflReactiveSignal, 8e-1, 9e-1)
              : std::pair<double, int>{0.0, 0};
      if (emtResult.value(QStringLiteral("sampleCount")).toInt() < 99000 ||
          !emtResistorTrace || !emtSwitchTrace || !emtGflFrequencyValid ||
          !emtFrequencySummaryValid || !emtGflSignalFiniteAndResponsive ||
          dpGflWindowSamples < 50 || emtGflWindowSamples < 50 ||
          !dpGflReactiveResponsive || !emtGflReactiveResponsive ||
          dpGflReactiveWindowSamples < 50 || emtGflReactiveWindowSamples < 50 ||
          dpGflLateP.second < 50 || dpGflLateQ.second < 50 ||
          emtGflLateP.second < 50 || emtGflLateQ.second < 50 ||
          dpGflPreReactiveWindowMean - dpGflReactiveWindowMean < 500.0 ||
          emtGflPreReactiveWindowMean - emtGflReactiveWindowMean < 500.0 ||
          std::abs(dpGflReactiveWindowMean - emtGflReactiveWindowMean) >
              0.05 * std::max(std::abs(dpGflReactiveWindowMean),
                              std::abs(emtGflReactiveWindowMean)) ||
          std::abs(dpGflWindowMean - 6000.0) > 600.0 ||
          std::abs(emtGflWindowMean - 6000.0) > 600.0 ||
          std::abs(dpGflWindowMean - emtGflWindowMean) >
              0.05 * std::max(std::abs(dpGflWindowMean),
                              std::abs(emtGflWindowMean)) ||
          std::abs(dpGflLateP.first - 6000.0) > 600.0 ||
          std::abs(emtGflLateP.first - 6000.0) > 600.0 ||
          std::abs(dpGflLateQ.first - 1500.0) > 100.0 ||
          std::abs(emtGflLateQ.first - 1500.0) > 100.0 ||
          std::abs(dpGflLateP.first - emtGflLateP.first) > 300.0 ||
          std::abs(dpGflLateQ.first - emtGflLateQ.first) > 100.0)
        throw std::runtime_error(
            QStringLiteral(
                "The EMT Ph3 SSN validation failed (samples=%1, resistor=%2, "
                "switch=%3, GFL frequency=%4, frequency summary=%5, P "
                "response=%6, "
                "Q response=%7, P mean=%8 W, Q pre/post means=%9/%10 var, "
                "Q window samples=%11).")
                .arg(emtResult.value(QStringLiteral("sampleCount")).toInt())
                .arg(emtResistorTrace)
                .arg(emtSwitchTrace)
                .arg(emtGflFrequencyValid)
                .arg(emtFrequencySummaryValid)
                .arg(emtGflSignalFiniteAndResponsive)
                .arg(emtGflReactiveResponsive)
                .arg(emtGflWindowMean)
                .arg(emtGflPreReactiveWindowMean)
                .arg(emtGflReactiveWindowMean)
                .arg(emtGflReactiveWindowSamples)
                .toStdString());
      const auto runStateSpaceVsi = [&configuration](const QString &domain) {
        QVariantMap testConfiguration = configuration;
        testConfiguration.insert(QStringLiteral("timeStepSeconds"), 50e-6);
        testConfiguration.insert(QStringLiteral("simulationTimeSeconds"), 0.05);
        testConfiguration.insert(QStringLiteral("events"), QVariantList{});
        QVariantList generators =
            testConfiguration.value(QStringLiteral("generators")).toList();
        if (generators.isEmpty())
          throw std::runtime_error(
              "The state-space VSI regression has no generator fixture.");
        QVariantMap converter = generators.front().toMap();
        converter.insert(QStringLiteral("modelKind"),
                         QStringLiteral("vsi-state-space"));
        generators.front() = converter;
        testConfiguration.insert(QStringLiteral("generators"), generators);
        const QVariantMap result = DpsimSimulationAdapter{}.run(
            domain, QStringLiteral("slack-piline-load"), testConfiguration,
            std::make_shared<std::atomic_bool>(false));
        const QVariantList plots =
            result.value(QStringLiteral("plotSeries")).toList();
        const auto meanSignal = [&plots, &domain](const QString &prefix) {
          const auto signal = std::find_if(
              plots.cbegin(), plots.cend(), [&prefix](const QVariant &entry) {
                const QVariantMap series = entry.toMap();
                return series.value(QStringLiteral("name"))
                           .toString()
                           .startsWith(prefix) &&
                       series.value(QStringLiteral("name"))
                           .toString()
                           .contains(QStringLiteral("Generator 1 at Bus 2"));
              });
          if (signal == plots.cend())
            throw std::runtime_error(("The " + domain.toStdString() +
                                      " state-space VSI result omitted " +
                                      prefix.toStdString())
                                         .c_str());
          const QVariantMap series = signal->toMap();
          const QVariantList times =
              series.value(QStringLiteral("times")).toList();
          const QVariantList values =
              series.value(QStringLiteral("values")).toList();
          double sum = 0.0;
          int count = 0;
          for (qsizetype i = 0; i < std::min(times.size(), values.size());
               ++i) {
            const double time = times[i].toDouble();
            const double value = values[i].toDouble();
            if (!std::isfinite(time) || !std::isfinite(value) ||
                std::abs(value) > 1e8)
              throw std::runtime_error(
                  ("The " + domain.toStdString() +
                   " state-space VSI produced non-finite or unbounded " +
                   prefix.toStdString())
                      .c_str());
            if (time >= 0.02 && time < 0.04) {
              sum += value;
              ++count;
            }
          }
          if (count < 100)
            throw std::runtime_error(
                ("The " + domain.toStdString() +
                 " state-space VSI has too few late-window samples for " +
                 prefix.toStdString())
                    .c_str());
          return sum / count;
        };
        if (result.value(QStringLiteral("sampleCount")).toInt() < 100)
          throw std::runtime_error(
              ("The " + domain.toStdString() +
               " state-space VSI returned too few samples.")
                  .c_str());
        return std::pair<double, double>{
            meanSignal(QStringLiteral("Active power · ")),
            meanSignal(QStringLiteral("Reactive power · "))};
      };
      const auto dpStateSpaceVsi = runStateSpaceVsi(QStringLiteral("DP"));
      const auto emtStateSpaceVsi = runStateSpaceVsi(QStringLiteral("EMT"));
      const auto withinRelativeTolerance = [](double left, double right,
                                              double tolerance) {
        return std::abs(left - right) <=
               tolerance * std::max({1.0, std::abs(left), std::abs(right)});
      };
      if (!withinRelativeTolerance(dpStateSpaceVsi.first,
                                   emtStateSpaceVsi.first, 0.3) ||
          !withinRelativeTolerance(dpStateSpaceVsi.second,
                                   emtStateSpaceVsi.second, 0.3))
        throw std::runtime_error(
            QStringLiteral("The DP/EMT state-space VSI powers diverged "
                           "(P=%1/%2 W, Q=%3/%4 var).")
                .arg(dpStateSpaceVsi.first)
                .arg(emtStateSpaceVsi.first)
                .arg(dpStateSpaceVsi.second)
                .arg(emtStateSpaceVsi.second)
                .toStdString());
      std::cout << "DP/EMT Ph3 SSN grid-following inverter, PiLine, "
                   "impedance-load, capacitor, "
                   "inductor, and resistor simulations passed "
                << "with " << samples << " DP and "
                << emtResult.value(QStringLiteral("sampleCount")).toInt()
                << " EMT samples; GFL P initial/final " << dpGflInitialPower
                << "/" << dpGflFinalPower << " W (DP), " << emtGflInitialPower
                << "/" << emtGflFinalPower << " W (EMT); 200-300 ms mean P "
                << dpGflWindowMean << "/" << emtGflWindowMean
                << " W (DP/EMT); 400-440 ms mean Q " << dpGflReactiveWindowMean
                << "/" << emtGflReactiveWindowMean
                << " var (DP/EMT); 800-900 ms mean P/Q " << dpGflLateP.first
                << "/" << emtGflLateP.first << " W, " << dpGflLateQ.first << "/"
                << emtGflLateQ.first << " var (DP/EMT).\n";
      return EXIT_SUCCESS;
    } catch (const std::exception &error) {
      std::cerr << "DP Ph3 SSN simulation failed: " << error.what() << '\n';
      return EXIT_FAILURE;
    }
  }
  if (app.arguments().contains(
          QStringLiteral("--run-canvas-multidomain-smoke"))) {
    const auto component = [](const QString &id, const QString &kind,
                              const QStringList &connections,
                              const QVariantMap &parameters,
                              const QString &displayName = QString()) {
      QVariantMap result{{QStringLiteral("id"), id},
                         {QStringLiteral("kind"), kind},
                         {QStringLiteral("connections"), connections},
                         {QStringLiteral("parameters"), parameters}};
      if (!displayName.isEmpty())
        result.insert(QStringLiteral("displayName"), displayName);
      return result;
    };
    QVariantMap canvas{
        {QStringLiteral("frequencyHz"), 50.0},
        {QStringLiteral("timeStepSeconds"), 1e-5},
        {QStringLiteral("simulationTimeSeconds"), 0.06},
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
             component(QStringLiteral("ssn_generator"),
                       QStringLiteral("ssn-synchronous-generator"),
                       {QStringLiteral("bus3")},
                       {{QStringLiteral("ratedApparentPowerVA"), 50000.0},
                        {QStringLiteral("activePowerW"), 5000.0},
                        {QStringLiteral("voltageV"), 230.0},
                        {QStringLiteral("inertiaSeconds"), 3.5},
                        {QStringLiteral("resistancePu"), 0.003},
                        {QStringLiteral("xdTransientPu"), 0.3},
                        {QStringLiteral("xqTransientPu"), 0.55},
                        {QStringLiteral("xdPu"), 1.8},
                        {QStringLiteral("xqPu"), 1.7},
                        {QStringLiteral("td0TransientSeconds"), 8.0},
                        {QStringLiteral("tq0TransientSeconds"), 0.4},
                        {QStringLiteral("dampingPu"), 1.0}},
                       QStringLiteral("SSN synchronous generator")),
             component(QStringLiteral("line1"), QStringLiteral("rx-line"),
                       {QStringLiteral("bus1"), QStringLiteral("bus2")},
                       {{QStringLiteral("resistanceOhm"), 0.05},
                        {QStringLiteral("inductanceH"), 1e-3},
                        {QStringLiteral("capacitanceF"), 1e-6}}),
             component(QStringLiteral("ssn_pi_line"),
                       QStringLiteral("ssn-pi-line"),
                       {QStringLiteral("bus1"), QStringLiteral("bus2")},
                       {{QStringLiteral("resistanceOhm"), 0.05},
                        {QStringLiteral("inductanceH"), 1e-3},
                        {QStringLiteral("capacitanceF"), 1e-6}},
                       QStringLiteral("SSN PiLine")),
             component(QStringLiteral("ssn_series_rlc"),
                       QStringLiteral("ssn-rlc"),
                       {QStringLiteral("bus1"), QStringLiteral("bus2")},
                       {{QStringLiteral("resistanceOhm"), 0.05},
                        {QStringLiteral("inductanceH"), 1e-3},
                        {QStringLiteral("capacitanceF"), 1e-6}},
                       QStringLiteral("SSN Series RLC")),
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
             component(QStringLiteral("ssn_impedance_load"),
                       QStringLiteral("ssn-impedance-load"),
                       {QStringLiteral("bus3")},
                       {{QStringLiteral("activePowerW"), 1000.0},
                        {QStringLiteral("reactivePowerVar"), 200.0}},
                       QStringLiteral("SSN impedance load")),
             component(
                 QStringLiteral("ssn_induction_motor"),
                 QStringLiteral("ssn-induction-motor"),
                 {QStringLiteral("bus1")},
                 {{QStringLiteral("activePowerW"), 2818.25588286459},
                  {QStringLiteral("reactivePowerVar"), 3282.7396512536484},
                  {QStringLiteral("polePairs"), 2},
                  {QStringLiteral("statorResistanceOhm"), 2.0},
                  {QStringLiteral("rotorResistanceOhm"), 1.5},
                  {QStringLiteral("statorInductanceH"), 0.16},
                  {QStringLiteral("rotorInductanceH"), 0.16},
                  {QStringLiteral("mutualInductanceH"), 0.15},
                  {QStringLiteral("rotorInertiaKgM2"), 0.05},
                  {QStringLiteral("mechanicalDampingNmS"),
                   0.003183098861837907}},
                 QStringLiteral("SSN induction motor")),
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
             component(QStringLiteral("ssn_grounded_capacitor"),
                       QStringLiteral("ssn-capacitor"),
                       {QStringLiteral("bus3")},
                       {{QStringLiteral("capacitanceF"), 10e-6}}),
             component(QStringLiteral("ssn_grounded_inductor"),
                       QStringLiteral("ssn-inductor"), {QStringLiteral("bus3")},
                       {{QStringLiteral("inductanceH"), 0.1}}),
             component(QStringLiteral("piecewise_inductor"),
                       QStringLiteral("piecewise-linear-inductor"),
                       {QStringLiteral("bus3")},
                       {{QStringLiteral("inductanceH"), 0.01},
                        {QStringLiteral("kneeCurrentA"), 50.0},
                        {QStringLiteral("saturationCurrentA"), 100.0},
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
    const bool translatedSsnGenerator = std::any_of(
        translatedGenerators.cbegin(), translatedGenerators.cend(),
        [](const QVariant &value) {
          const QVariantMap generator = value.toMap();
          return generator.value(QStringLiteral("id")).toString() ==
                     QStringLiteral("ssn_generator") &&
                 generator.value(QStringLiteral("modelKind")).toString() ==
                     QStringLiteral("ssn-synchronous-generator");
        });
    if (!translatedSsnGenerator) {
      QStringList generatorSummary;
      for (const QVariant &value : translatedGenerators) {
        const QVariantMap generator = value.toMap();
        generatorSummary
            << generator.value(QStringLiteral("id")).toString() +
                   QLatin1Char('[') +
                   generator.value(QStringLiteral("modelKind")).toString() +
                   QLatin1Char(']');
      }
      std::cerr << "Canvas domain translation did not preserve the DP SSN "
                   "synchronous-generator model selection; translated: "
                << generatorSummary.join(QStringLiteral(", ")).toStdString()
                << '\n';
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
                         QStringLiteral("piecewise-linear-inductor") &&
                     std::abs(
                         passive.value(QStringLiteral("value")).toDouble() -
                         0.01) < 1e-12 &&
                     passive.value(QStringLiteral("modelParameters"))
                             .toMap()
                             .value(QStringLiteral("kneeCurrentA"))
                             .toDouble() == 50.0;
            })) {
      std::cerr << "Canvas domain translation did not preserve the piecewise "
                   "inductor model and saturation parameters.\n";
      return EXIT_FAILURE;
    }
    for (const auto &expected :
         {std::pair{QStringLiteral("ssn_grounded_capacitor"),
                    QStringLiteral("ssn-capacitor")},
          std::pair{QStringLiteral("ssn_grounded_inductor"),
                    QStringLiteral("ssn-inductor")}}) {
      if (std::none_of(
              translatedPassives.cbegin(), translatedPassives.cend(),
              [&expected](const QVariant &value) {
                const QVariantMap passive = value.toMap();
                return passive.value(QStringLiteral("id")).toString() ==
                           expected.first &&
                       passive.value(QStringLiteral("kind")).toString() ==
                           expected.second;
              }))
        throw std::runtime_error(
            "Canvas translation did not preserve the SSN passive model kind.");
    }
    try {
      DpsimNetworkRunner runner;
      QVariantMap runnerConfiguration =
          translated.value(QStringLiteral("configuration")).toMap();
      const auto removeById = [](QVariantMap &configuration, const QString &key,
                                 const QSet<QString> &ids) {
        QVariantList retained;
        for (const QVariant &entry : configuration.value(key).toList()) {
          const QVariantMap item = entry.toMap();
          if (!ids.contains(item.value(QStringLiteral("id")).toString()))
            retained.push_back(entry);
        }
        configuration.insert(key, retained);
      };
      // The translation assertions above cover legacy canvas objects for PF.
      // Dynamic checks deliberately use only components with registered SSN
      // models; unsupported physical devices are rejected by the runner.
      removeById(runnerConfiguration, QStringLiteral("lines"),
                 {QStringLiteral("half_line")});
      removeById(runnerConfiguration, QStringLiteral("generators"),
                 {QStringLiteral("ideal_generator")});
      removeById(runnerConfiguration, QStringLiteral("loads"),
                 {QStringLiteral("gfl_injection"),
                  QStringLiteral("state_space_injection")});
      runnerConfiguration.insert(QStringLiteral("switches"), QVariantList{});
      runnerConfiguration.insert(QStringLiteral("currentSources"),
                                 QVariantList{});
      const QVariantMap unsupportedResult = [&runner, &translated]() {
        QVariantMap unsupported =
            translated.value(QStringLiteral("configuration")).toMap();
        try {
          runner.run(QStringLiteral("DP"), unsupported);
        } catch (const std::exception &error) {
          return QVariantMap{
              {QStringLiteral("rejected"), true},
              {QStringLiteral("message"), QString::fromUtf8(error.what())}};
        }
        return QVariantMap{{QStringLiteral("rejected"), false}};
      }();
      if (!unsupportedResult.value(QStringLiteral("rejected")).toBool() ||
          !unsupportedResult.value(QStringLiteral("message"))
               .toString()
               .contains(QStringLiteral("SSN models only")))
        throw std::runtime_error("DP accepted a canvas containing a component "
                                 "without an SSN model.");
      const auto runMode = [&runner,
                            &runnerConfiguration](const QString &mode) {
        try {
          return runner.run(mode, runnerConfiguration);
        } catch (const std::exception &error) {
          throw std::runtime_error((mode +
                                    QStringLiteral(" canvas run failed: ") +
                                    QString::fromUtf8(error.what()))
                                       .toStdString());
        }
      };
      const QVariantMap pf = runMode(QStringLiteral("PF"));
      const QVariantList pfVoltages =
          pf.value(QStringLiteral("voltagePu")).toList();
      if (pfVoltages.size() != 3)
        throw std::runtime_error("PF did not return all three bus voltages.");
      if (std::abs(pfVoltages[0].toDouble() - 1.0) > 0.01 ||
          std::abs(pfVoltages[2].toDouble() - 1.0) > 0.05)
        throw std::runtime_error(
            "PF transformer initialization did not preserve the expected "
            "per-unit voltage bases.");
      const QVariantMap dp = runMode(QStringLiteral("DP"));
      const int samples = dp.value(QStringLiteral("sampleCount")).toInt();
      if (samples < 5000)
        throw std::runtime_error(
            "DP did not return enough samples for a multi-cycle waveform.");
      const auto hasPassiveTrace = [](const QVariantMap &result,
                                      const QString &componentId) {
        const QVariantList series =
            result.value(QStringLiteral("plotSeries")).toList();
        return std::any_of(series.cbegin(), series.cend(),
                           [&componentId](const QVariant &value) {
                             return value.toMap()
                                 .value(QStringLiteral("name"))
                                 .toString()
                                 .contains(componentId);
                           });
      };
      const auto hasMotorPower = [](const QVariantMap &result,
                                    const QString &signalName,
                                    double expected) {
        const QVariantList series =
            result.value(QStringLiteral("plotSeries")).toList();
        const auto signal = std::find_if(
            series.cbegin(), series.cend(),
            [&signalName](const QVariant &value) {
              return value.toMap().value(QStringLiteral("name")).toString() ==
                     signalName;
            });
        if (signal == series.cend())
          return false;
        const QVariantList values =
            signal->toMap().value(QStringLiteral("values")).toList();
        return !values.isEmpty() && std::isfinite(values.front().toDouble()) &&
               std::abs(values.front().toDouble() - expected) < 0.1;
      };
      const auto firstMotorSpeed = [](const QVariantMap &result,
                                      double &speed) {
        const QVariantList series =
            result.value(QStringLiteral("plotSeries")).toList();
        const auto signal = std::find_if(
            series.cbegin(), series.cend(), [](const QVariant &value) {
              return value.toMap().value(QStringLiteral("name")).toString() ==
                     QStringLiteral("Mechanical speed · SSN induction motor");
            });
        if (signal == series.cend())
          return false;
        const QVariantList values =
            signal->toMap().value(QStringLiteral("values")).toList();
        if (values.isEmpty() || !std::isfinite(values.front().toDouble()))
          return false;
        speed = values.front().toDouble();
        return true;
      };
      if (!hasPassiveTrace(dp, QStringLiteral("Capacitor at Bus 3")) ||
          !hasPassiveTrace(dp, QStringLiteral("Inductor at Bus 3"))) {
        QStringList signalNames;
        for (const QVariant &signal :
             dp.value(QStringLiteral("plotSeries")).toList())
          signalNames.push_back(
              signal.toMap().value(QStringLiteral("name")).toString());
        throw std::runtime_error(
            ("DP run did not log both registry-selected SSN passive models; " +
             signalNames.join(QStringLiteral(", ")).toStdString())
                .c_str());
      }
      if (!hasPassiveTrace(dp, QStringLiteral("Saturable inductor at Bus 3")))
        throw std::runtime_error(
            "DP run did not log the registered saturable SSN inductor.");
      const auto signalPeak = [](const QVariantMap &result,
                                 const QString &nameFragment, double &peak,
                                 double &minimum, double &maximum) {
        const QVariantList series =
            result.value(QStringLiteral("plotSeries")).toList();
        const auto signal = std::find_if(series.cbegin(), series.cend(),
                                         [&nameFragment](const QVariant &v) {
                                           return v.toMap()
                                               .value(QStringLiteral("name"))
                                               .toString()
                                               .contains(nameFragment);
                                         });
        if (signal == series.cend())
          return false;
        const QVariantMap map = signal->toMap();
        const QVariantList values =
            map.value(QStringLiteral("values")).toList();
        if (map.value(QStringLiteral("unit")).toString() !=
                QStringLiteral("A") ||
            values.size() < 100)
          return false;
        minimum = std::numeric_limits<double>::infinity();
        maximum = -std::numeric_limits<double>::infinity();
        for (const QVariant &value : values) {
          const double sample = value.toDouble();
          if (!std::isfinite(sample))
            return false;
          minimum = std::min(minimum, sample);
          maximum = std::max(maximum, sample);
        }
        peak = std::max(std::abs(minimum), std::abs(maximum));
        return std::isfinite(peak);
      };
      double dpSaturablePeak = 0.0, dpSaturableMinimum = 0.0,
             dpSaturableMaximum = 0.0;
      if (!signalPeak(
              dp, QStringLiteral("Current through Saturable inductor at Bus 3"),
              dpSaturablePeak, dpSaturableMinimum, dpSaturableMaximum) ||
          dpSaturablePeak < 1.0 || dpSaturablePeak > 5000.0 ||
          dpSaturableMaximum - dpSaturableMinimum < 1.0)
        throw std::runtime_error(
            "DP saturable-inductor trace is missing, non-finite, flat, or "
            "outside the expected bounded current range.");
      if (!hasPassiveTrace(dp, QStringLiteral("SSN impedance load")))
        throw std::runtime_error(
            "DP run did not emit an SSN impedance-load component trace.");
      if (!hasPassiveTrace(dp, QStringLiteral("SSN PiLine")))
        throw std::runtime_error(
            "DP run did not emit a registry-selected SSN PiLine trace.");
      if (!hasPassiveTrace(dp, QStringLiteral("SSN Series RLC")))
        throw std::runtime_error(
            "DP run did not emit a registry-selected SSN series RLC trace.");
      if (!hasPassiveTrace(dp, QStringLiteral("SSN synchronous generator")))
        throw std::runtime_error(
            "DP run did not emit a PF-initialized Ph3 SSN generator trace.");
      if (!hasPassiveTrace(dp, QStringLiteral("SSN induction motor")))
        throw std::runtime_error("DP run did not emit a PF-initialized Ph3 SSN "
                                 "induction-motor trace.");
      if (!hasMotorPower(dp,
                         QStringLiteral("Active power · SSN induction motor"),
                         2818.25588286459) ||
          !hasMotorPower(dp,
                         QStringLiteral("Reactive power · SSN induction motor"),
                         3282.7396512536484))
        throw std::runtime_error("DP induction-motor P/Q did not initialize to "
                                 "the solved PF point.");
      const QVariantMap emt = runMode(QStringLiteral("EMT"));
      if (emt.value(QStringLiteral("sampleCount")).toInt() < 5000)
        throw std::runtime_error(
            "EMT did not return enough samples for a multi-cycle waveform.");
      if (!hasPassiveTrace(emt, QStringLiteral("Capacitor at Bus 3")) ||
          !hasPassiveTrace(emt, QStringLiteral("Inductor at Bus 3")))
        throw std::runtime_error(
            "EMT run did not log both SSN passive models.");
      if (!hasPassiveTrace(emt, QStringLiteral("Saturable inductor at Bus 3")))
        throw std::runtime_error(
            "EMT run did not log the registered saturable SSN inductor.");
      double emtSaturablePeak = 0.0, emtSaturableMinimum = 0.0,
             emtSaturableMaximum = 0.0;
      if (!signalPeak(
              emt,
              QStringLiteral("Current through Saturable inductor at Bus 3"),
              emtSaturablePeak, emtSaturableMinimum, emtSaturableMaximum) ||
          emtSaturablePeak < 1.0 || emtSaturablePeak > 5000.0 ||
          emtSaturableMaximum - emtSaturableMinimum < 1.0)
        throw std::runtime_error(
            "EMT saturable-inductor trace is missing, non-finite, flat, or "
            "outside the expected bounded current range.");
      if (!hasPassiveTrace(emt, QStringLiteral("SSN impedance load")))
        throw std::runtime_error(
            "EMT run did not emit an SSN impedance-load component trace.");
      if (!hasPassiveTrace(emt, QStringLiteral("SSN PiLine")))
        throw std::runtime_error("EMT run did not emit an SSN PiLine trace.");
      if (!hasPassiveTrace(emt, QStringLiteral("SSN Series RLC")))
        throw std::runtime_error(
            "EMT run did not emit an SSN series RLC trace.");
      if (!hasPassiveTrace(emt, QStringLiteral("SSN induction motor")))
        throw std::runtime_error("EMT run did not emit a PF-initialized Ph3 "
                                 "SSN induction-motor trace.");
      if (!hasMotorPower(emt,
                         QStringLiteral("Active power · SSN induction motor"),
                         2818.25588286459) ||
          !hasMotorPower(emt,
                         QStringLiteral("Reactive power · SSN induction motor"),
                         3282.7396512536484))
        throw std::runtime_error("EMT induction-motor P/Q did not initialize "
                                 "to the solved PF point.");
      double dpMotorSpeed = 0.0, emtMotorSpeed = 0.0;
      if (!firstMotorSpeed(dp, dpMotorSpeed) ||
          !firstMotorSpeed(emt, emtMotorSpeed) ||
          std::abs(dpMotorSpeed - emtMotorSpeed) > 1e-5)
        throw std::runtime_error(
            "DP and EMT induction-motor speeds differ at PF initialization.");
      std::cout
          << "SSN-only canvas transformer, line, resistor, generator, and "
             "induction-motor PF/DP/EMT smoke passed with "
             "correct bus voltage bases and "
          << samples << " DP samples.\n";
      return EXIT_SUCCESS;
    } catch (const std::exception &error) {
      std::cerr << "Canvas PF/DP smoke failed: " << error.what() << '\n';
      return EXIT_FAILURE;
    }
  }
  if (app.arguments().contains(
          QStringLiteral("--run-induction-motor-trip-regression"))) {
    const auto finiteIeeeDouble = [](double value) {
      std::uint64_t bits = 0;
      static_assert(sizeof(bits) == sizeof(value));
      std::memcpy(&bits, &value, sizeof(bits));
      return (bits & UINT64_C(0x7ff0000000000000)) !=
             UINT64_C(0x7ff0000000000000);
    };
    const QVariantMap motorParameters{
        {QStringLiteral("polePairs"), 2},
        {QStringLiteral("statorResistanceOhm"), 2.0},
        {QStringLiteral("rotorResistanceOhm"), 1.5},
        {QStringLiteral("statorInductanceH"), 0.16},
        {QStringLiteral("rotorInductanceH"), 0.16},
        {QStringLiteral("mutualInductanceH"), 0.15},
        {QStringLiteral("rotorInertiaKgM2"), 0.05},
        {QStringLiteral("mechanicalDampingNmS"), 0.003183098861837907}};
    const QVariantMap configuration{
        {QStringLiteral("sourceVoltageKv"), 0.4},
        {QStringLiteral("sourceBus"), QStringLiteral("bus1")},
        {QStringLiteral("sourceId"), QStringLiteral("slack")},
        {QStringLiteral("sourceKind"), QStringLiteral("network-injection")},
        {QStringLiteral("frequencyHz"), 50.0},
        {QStringLiteral("timeStepSeconds"), 5e-5},
        {QStringLiteral("simulationTimeSeconds"), 0.08},
        {QStringLiteral("plotBus"), QStringLiteral("bus3")},
        {QStringLiteral("buses"),
         QVariantList{
             QVariantMap{{QStringLiteral("id"), QStringLiteral("bus1")},
                         {QStringLiteral("name"), QStringLiteral("Source")},
                         {QStringLiteral("nominalVoltageV"), 400.0}},
             QVariantMap{{QStringLiteral("id"), QStringLiteral("bus2")},
                         {QStringLiteral("name"), QStringLiteral("Switch")},
                         {QStringLiteral("nominalVoltageV"), 400.0}},
             QVariantMap{{QStringLiteral("id"), QStringLiteral("bus3")},
                         {QStringLiteral("name"), QStringLiteral("Motor")},
                         {QStringLiteral("nominalVoltageV"), 400.0}}}},
        {QStringLiteral("lines"),
         QVariantList{QVariantMap{
             {QStringLiteral("id"), QStringLiteral("line1")},
             {QStringLiteral("from"), QStringLiteral("bus1")},
             {QStringLiteral("to"), QStringLiteral("bus2")},
             {QStringLiteral("modelKind"), QStringLiteral("rx-line")},
             {QStringLiteral("resistanceOhm"), 1e-6},
             {QStringLiteral("inductanceH"), 1e-6},
             {QStringLiteral("capacitanceF"), 1e-12}}}},
        {QStringLiteral("switches"),
         QVariantList{
             QVariantMap{{QStringLiteral("id"), QStringLiteral("trip_switch")},
                         {QStringLiteral("from"), QStringLiteral("bus2")},
                         {QStringLiteral("to"), QStringLiteral("bus3")},
                         {QStringLiteral("closed"), true}}}},
        {QStringLiteral("loads"),
         QVariantList{QVariantMap{
             {QStringLiteral("id"), QStringLiteral("motor")},
             {QStringLiteral("bus"), QStringLiteral("bus3")},
             {QStringLiteral("modelKind"),
              QStringLiteral("ssn-induction-motor")},
             {QStringLiteral("activePowerKw"), 2.81825588286459},
             {QStringLiteral("reactivePowerKvar"), 3.2827396512536484},
             {QStringLiteral("modelParameters"), motorParameters}}}},
        {QStringLiteral("events"),
         QVariantList{QVariantMap{
             {QStringLiteral("type"), QStringLiteral("switch")},
             {QStringLiteral("target"), QStringLiteral("trip_switch")},
             {QStringLiteral("parameter"), QStringLiteral("closed")},
             {QStringLiteral("timeSeconds"), 0.02},
             {QStringLiteral("value"), false}}}}};
    const auto readMotorSpeed = [](const QVariantMap &result,
                                   QVariantList &times, QVariantList &speeds) {
      const QVariantList series =
          result.value(QStringLiteral("plotSeries")).toList();
      const auto signal = std::find_if(
          series.cbegin(), series.cend(), [](const QVariant &entry) {
            return entry.toMap()
                .value(QStringLiteral("name"))
                .toString()
                .startsWith(QStringLiteral("mechanical_speed_"));
          });
      if (signal == series.cend())
        return false;
      times = signal->toMap().value(QStringLiteral("times")).toList();
      speeds = signal->toMap().value(QStringLiteral("values")).toList();
      return times.size() > 2 && times.size() == speeds.size() &&
             times.back().toDouble() >= 0.08 - 5e-5 &&
             std::all_of(speeds.cbegin(), speeds.cend(), [](const QVariant &v) {
               const double value = v.toDouble();
               std::uint64_t bits = 0;
               std::memcpy(&bits, &value, sizeof(bits));
               return (bits & UINT64_C(0x7ff0000000000000)) !=
                      UINT64_C(0x7ff0000000000000);
             });
    };
    try {
      DpsimNetworkRunner runner;
      const QVariantMap dp = runner.run(QStringLiteral("DP"), configuration);
      const QVariantMap emt = runner.run(QStringLiteral("EMT"), configuration);
      QVariantList dpTimes, dpSpeeds, emtTimes, emtSpeeds;
      if (!readMotorSpeed(dp, dpTimes, dpSpeeds) ||
          !readMotorSpeed(emt, emtTimes, emtSpeeds))
        throw std::runtime_error("The induction-motor trip run did not produce "
                                 "finite speed traces.");
      const auto indexAt = [](const QVariantList &times, double requested) {
        const auto it =
            std::lower_bound(times.cbegin(), times.cend(), requested,
                             [](const QVariant &time, double value) {
                               return time.toDouble() < value;
                             });
        return std::min(static_cast<qsizetype>(it - times.cbegin()),
                        static_cast<qsizetype>(times.size() - 1));
      };
      const qsizetype dpTrip = indexAt(dpTimes, 0.021);
      const qsizetype emtTrip = indexAt(emtTimes, 0.021);
      const double dpInitial = dpSpeeds.front().toDouble();
      const double emtInitial = emtSpeeds.front().toDouble();
      const double dpAtTrip = dpSpeeds[dpTrip].toDouble();
      const double emtAtTrip = emtSpeeds[emtTrip].toDouble();
      const double dpFinal = dpSpeeds.back().toDouble();
      const double emtFinal = emtSpeeds.back().toDouble();
      const double speedDifference = dpFinal - emtFinal;
      if (!finiteIeeeDouble(dpInitial) || !finiteIeeeDouble(emtInitial) ||
          !finiteIeeeDouble(dpAtTrip) || !finiteIeeeDouble(emtAtTrip) ||
          !finiteIeeeDouble(dpFinal) || !finiteIeeeDouble(emtFinal) ||
          !finiteIeeeDouble(speedDifference) ||
          std::abs(dpInitial - emtInitial) > 1e-5 ||
          dpFinal >= dpAtTrip - 1.0 || emtFinal >= emtAtTrip - 1.0 ||
          std::abs(dpFinal - emtFinal) > 1.0)
        throw std::runtime_error(
            "DP and EMT induction-motor trip responses did not show matching "
            "shaft deceleration.");
      std::cout << "Ph3 DP/EMT induction-motor trip regression passed: DP/EMT "
                   "shaft-speed difference at end = "
                << std::abs(speedDifference) << " rad/s.\n";
      return EXIT_SUCCESS;
    } catch (const std::exception &error) {
      std::cerr << "Ph3 induction-motor trip regression failed: "
                << error.what() << '\n';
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
      [[maybe_unused]] bool dqOdeGeneratorInitialized = false;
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
      const QVariantList components =
          topology.value(QStringLiteral("components")).toList();
      const QVariantMap layoutConfiguration{
          {QStringLiteral("buses"), topology.value(QStringLiteral("buses"))},
          {QStringLiteral("baseComponents"), components}};
      const QVariantMap layout = DpsimTopologyLayout{}.renderLayout(
          templateId, layoutConfiguration,
          QStringLiteral("Grid-aware Graphviz"), 1600.0, 900.0);
      const QVariantMap positions =
          layout.value(QStringLiteral("positions")).toMap();
      const QVariantMap routes = layout.value(QStringLiteral("routes")).toMap();
      const double canvasWidth =
          layout.value(QStringLiteral("canvasWidth")).toDouble();
      const double canvasHeight =
          layout.value(QStringLiteral("canvasHeight")).toDouble();
      bool routesOrthogonalAndOnBusPorts = !routes.isEmpty();
      for (auto route = routes.cbegin();
           route != routes.cend() && routesOrthogonalAndOnBusPorts; ++route) {
        const QString busId = route.key().section(QLatin1Char('|'), 1);
        const QVariantMap bus =
            positions.value(QStringLiteral("bus:") + busId).toMap();
        const QVariantList points = route.value().toList();
        if (bus.isEmpty() || points.size() < 2) {
          routesOrthogonalAndOnBusPorts = false;
          break;
        }
        const QVariantMap anchor = points.front().toMap();
        const double dx = (anchor.value(QStringLiteral("x")).toDouble() -
                           bus.value(QStringLiteral("x")).toDouble()) *
                          canvasWidth;
        const double dy = (anchor.value(QStringLiteral("y")).toDouble() -
                           bus.value(QStringLiteral("y")).toDouble()) *
                          canvasHeight;
        const bool verticalBar =
            qRound(bus.value(QStringLiteral("rotationDeg")).toDouble()) % 180 !=
            0;
        const bool midpointPort =
            verticalBar
                ? std::abs(std::abs(dx) - 4.0) < 1e-5 && std::abs(dy) < 1e-5
                : std::abs(dx) < 1e-5 && std::abs(std::abs(dy) - 4.0) < 1e-5;
        if (!midpointPort) {
          routesOrthogonalAndOnBusPorts = false;
          break;
        }
        for (qsizetype pointIndex = 1; pointIndex < points.size();
             ++pointIndex) {
          const QVariantMap previous = points[pointIndex - 1].toMap();
          const QVariantMap current = points[pointIndex].toMap();
          const double segmentX =
              (current.value(QStringLiteral("x")).toDouble() -
               previous.value(QStringLiteral("x")).toDouble()) *
              canvasWidth;
          const double segmentY =
              (current.value(QStringLiteral("y")).toDouble() -
               previous.value(QStringLiteral("y")).toDouble()) *
              canvasHeight;
          if (std::abs(segmentX) > 1e-5 && std::abs(segmentY) > 1e-5) {
            routesOrthogonalAndOnBusPorts = false;
            break;
          }
        }
      }
      bool generatorModelFound = false;
      for (const QVariant &value : components) {
        const QVariantMap component = value.toMap();
        const QString modelType =
            component.value(QStringLiteral("modelType")).toString().toLower();
        const QString identity =
            (component.value(QStringLiteral("id")).toString() +
             QLatin1Char(' ') +
             component.value(QStringLiteral("name")).toString())
                .toLower();
        if (component.value(QStringLiteral("kind")).toString() ==
                QStringLiteral("source") &&
            (modelType.contains(QStringLiteral("generator")) ||
             modelType.contains(QStringLiteral("synchron")) ||
             modelType.contains(QStringLiteral("syngen")) ||
             identity.contains(QStringLiteral("generator")) ||
             identity.contains(QStringLiteral("syngen")) ||
             identity.contains(QStringLiteral("syncgen")) ||
             identity.startsWith(QStringLiteral("gen")))) {
          generatorModelFound = true;
          break;
        }
      }
      const int routeCount = routes.size();
      QTextStream(stdout) << "C++ topology preview: " << buses << " buses, "
                          << components.size() << " components, " << routeCount
                          << " routed connections; auto layout "
                          << (routesOrthogonalAndOnBusPorts ? "passed"
                                                            : "failed")
                          << "; generator model recognition "
                          << (generatorModelFound ? "passed" : "failed")
                          << '\n';
      return buses > 0 && !components.isEmpty() && routeCount > 0 &&
                     routesOrthogonalAndOnBusPorts && generatorModelFound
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
      QVariantMap configuration{
          {QStringLiteral("_guiTopologyLayout"), QStringLiteral("Quadratic")}};
      const QVariantMap results = DpsimSimulationAdapter{}.run(
          QStringLiteral("PF"), templateId, configuration,
          std::make_shared<std::atomic_bool>(false));
      const QVariantList referenceTime =
          results.value(QStringLiteral("time")).toList();
      const QVariantList referenceSeries =
          results.value(QStringLiteral("plotSeries")).toList();
      const QString svgPath =
          results.value(QStringLiteral("topologySvgPath")).toString();
      QFile svg(svgPath);
      if (referenceTime.isEmpty() || referenceSeries.isEmpty() ||
          !svg.open(QIODevice::ReadOnly))
        throw std::runtime_error(
            "The C++ auto layout did not produce both a topology SVG and "
            "CSV plot data.");
      const QByteArray currentSvg = svg.readAll();
      if (currentSvg.isEmpty())
        throw std::runtime_error("The C++ auto layout produced an empty SVG.");
      bool sawVoltage = false;
      bool sawCurrent = false;
      for (const QVariant &value : referenceSeries) {
        const QVariantMap signal = value.toMap();
        const QVariantList values =
            signal.value(QStringLiteral("values")).toList();
        const QVariantList signalTimes =
            signal.value(QStringLiteral("times")).toList();
        if (values.isEmpty() || values.size() != signalTimes.size())
          throw std::runtime_error(
              QStringLiteral("Signal %1 has no matching per-signal time axis.")
                  .arg(signal.value(QStringLiteral("name")).toString())
                  .toStdString());
        sawVoltage =
            sawVoltage || signal.value(QStringLiteral("unit")).toString() ==
                              QStringLiteral("V");
        sawCurrent =
            sawCurrent || signal.value(QStringLiteral("unit")).toString() ==
                              QStringLiteral("A");
      }
      if (!sawVoltage || !sawCurrent)
        throw std::runtime_error("The example CSV data did not expose both "
                                 "voltage and current signals.");
      QTextStream(stdout) << "C++ auto layout and plots: passed ("
                          << referenceTime.size() << " samples, "
                          << referenceSeries.size()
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
    layoutController.setTemplateId(QStringLiteral("ieee9-pf"));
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
    const QPointF movedBus2 =
        point(layoutController.configuration(), QStringLiteral("layoutBuses"),
              QStringLiteral("BUS2"));
    const bool busDragKeepsNeighborsStationary =
        std::abs(movedBus2.x() - 0.60) < 1e-9 &&
        std::abs(movedBus2.y() - 0.30) < 1e-9 &&
        std::abs(movedGenerator.value(QStringLiteral("x")).toDouble() -
                 originalGenerator2.x()) < 1e-9 &&
        std::abs(movedGenerator.value(QStringLiteral("y")).toDouble() -
                 originalGenerator2.y()) < 1e-9 &&
        std::abs(movedTransformer.value(QStringLiteral("x")).toDouble() -
                 originalTransformer27.x()) < 1e-9 &&
        std::abs(movedTransformer.value(QStringLiteral("y")).toDouble() -
                 originalTransformer27.y()) < 1e-9;
    GuiController bus1LayoutController;
    // Controller startup intentionally avoids synchronous layout so opening
    // the GUI stays responsive. Seed this verifier fixture explicitly before
    // checking that moving a bus keeps its attached components aligned.
    bus1LayoutController.setTemplateId(QStringLiteral("ieee9-pf"));
    bus1LayoutController.autoLayout(QStringLiteral("Quadratic"), 1600.0, 900.0);
    const QVariantMap beforeBus1 = bus1LayoutController.configuration();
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
    const QPointF movedBus1 =
        point(bus1LayoutController.configuration(),
              QStringLiteral("layoutBuses"), QStringLiteral("BUS1"));
    const bool bus1DragKeepsNeighborsStationary =
        std::abs(movedBus1.x() - 0.60) < 1e-9 &&
        std::abs(movedBus1.y() - 0.30) < 1e-9 &&
        std::abs(movedGenerator1.value(QStringLiteral("x")).toDouble() -
                 originalGenerator1.x()) < 1e-9 &&
        std::abs(movedGenerator1.value(QStringLiteral("y")).toDouble() -
                 originalGenerator1.y()) < 1e-9 &&
        std::abs(movedTransformer14.value(QStringLiteral("x")).toDouble() -
                 originalTransformer14.x()) < 1e-9 &&
        std::abs(movedTransformer14.value(QStringLiteral("y")).toDouble() -
                 originalTransformer14.y()) < 1e-9;
    GuiController networkLayoutController;
    networkLayoutController.setTemplateId(QStringLiteral("slack-piline-load"));
    networkLayoutController.autoLayout();
    const QVariantMap firstAutoLayoutConfig =
        networkLayoutController.configuration();
    const QVariantMap genericPositions =
        firstAutoLayoutConfig.value(QStringLiteral("diagramPositions")).toMap();
    const QVariantList genericBuses =
        firstAutoLayoutConfig.value(QStringLiteral("buses")).toList();
    const bool compactGenericLayout =
        genericBuses.size() == 2 && genericPositions.size() >= 3 &&
        firstAutoLayoutConfig.value(QStringLiteral("diagramRoutes"))
                .toMap()
                .size() >= 4;
    // Legacy mode names are ignored; repeated requests produce exactly the
    // same positions, routes, and bus orientations for the same model.
    networkLayoutController.autoLayout(QStringLiteral("Left to right"));
    const QVariantMap secondAutoLayoutConfig =
        networkLayoutController.configuration();
    const bool repeatedAutoLayoutStable =
        secondAutoLayoutConfig.value(QStringLiteral("diagramRoutes")) ==
            firstAutoLayoutConfig.value(QStringLiteral("diagramRoutes")) &&
        secondAutoLayoutConfig.value(QStringLiteral("diagramPositions")) ==
            firstAutoLayoutConfig.value(QStringLiteral("diagramPositions")) &&
        secondAutoLayoutConfig.value(QStringLiteral("buses")) ==
            firstAutoLayoutConfig.value(QStringLiteral("buses"));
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
    // Keep the direct adapter's static IEEE9 check on PF. Its legacy dynamic
    // runner is deliberately rejected until it is migrated to three-phase SSN
    // components; editable SSN canvas configurations use DpsimNetworkRunner.
    QVariantMap ieee9BackendConfig = ieee9EditedConfig;
    ieee9BackendConfig.remove(QStringLiteral("extraBuses"));
    ieee9BackendConfig.remove(QStringLiteral("emt3Components"));
    ieee9BackendConfig.insert(QStringLiteral("plotBus"),
                              QStringLiteral("BUS5"));
    const auto pfResult =
        DpsimSimulationAdapter{}.run("PF", "ieee9-pf", ieee9BackendConfig);
    const auto rejectsLegacyDynamic = [&ieee9BackendConfig](const char *mode) {
      try {
        DpsimSimulationAdapter{}.run(mode, "ieee9-pf", ieee9BackendConfig);
      } catch (const std::runtime_error &error) {
        return std::string(error.what()).find("not been migrated") !=
               std::string::npos;
      }
      return false;
    };
    const bool ieee9PfAndDynamicGate =
        pfResult.value("voltagePu").toList().size() == 9 &&
        rejectsLegacyDynamic("DP") && rejectsLegacyDynamic("EMT");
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
    const bool restored =
        rendererProducedConnections && busDragKeepsNeighborsStationary &&
        bus1DragKeepsNeighborsStationary && compactGenericLayout &&
        repeatedAutoLayoutStable && ieee9BlocksSeparated &&
        rendererRoutesStartAtBus && genericRestored && genericModesRun &&
        ieee9Restored && ieee9PfAndDynamicGate && saveMarkedProjectClean &&
        editMarkedProjectDirty && loadMarkedProjectClean;
    if (!restored)
      QTextStream(stderr)
          << "Layout checks: renderer=" << rendererProducedConnections
          << ", bus2 stationary=" << busDragKeepsNeighborsStationary
          << ", bus1 stationary=" << bus1DragKeepsNeighborsStationary
          << ", compact=" << compactGenericLayout << '\n'
          << "Repeated auto layout stable=" << repeatedAutoLayoutStable << '\n'
          << "IEEE9 non-overlap=" << ieee9BlocksSeparated << '\n'
          << "IEEE9 restored=" << ieee9Restored
          << ", PF and SSN-only gate=" << ieee9PfAndDynamicGate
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
  const int exportLayoutIndex =
      app.arguments().indexOf(QStringLiteral("--export-benchmark-layout"));
  if (exportLayoutIndex >= 0 &&
      app.arguments().size() > exportLayoutIndex + 2) {
    const QString templateId = app.arguments().at(exportLayoutIndex + 1);
    const QString outputPath = app.arguments().at(exportLayoutIndex + 2);
    controller.setTemplateId(templateId);
    DpsimTopologyLayout topologyLayout;
    const QVariantMap rendered =
        topologyLayout.renderLayout(templateId, controller.configuration(),
                                    QStringLiteral("Quadratic"), 1600.0, 900.0);
    const QVariantMap renderedPositions =
        rendered.value(QStringLiteral("positions")).toMap();
    QVariantMap busPositions, componentPositions;
    for (auto it = renderedPositions.cbegin(); it != renderedPositions.cend();
         ++it) {
      if (it.key().startsWith(QStringLiteral("bus:")))
        busPositions.insert(it.key().mid(4), it.value());
      else if (it.key().startsWith(QStringLiteral("component:")))
        componentPositions.insert(it.key().mid(10), it.value());
    }
    const QVariantMap metadata{
        {QStringLiteral("schemaVersion"), 1},
        {QStringLiteral("benchmark"), templateId},
        {QStringLiteral("positions"), busPositions},
        {QStringLiteral("components"), componentPositions},
        {QStringLiteral("routes"), rendered.value(QStringLiteral("routes"))},
        {QStringLiteral("edgeCount"),
         controller.configuration()
                 .value(QStringLiteral("lines"))
                 .toList()
                 .size() +
             controller.configuration()
                 .value(QStringLiteral("transformers"))
                 .toList()
                 .size()}};
    QFile output(outputPath);
    if (!output.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
      QTextStream(stderr) << "Could not write layout metadata: "
                          << output.errorString() << '\n';
      return EXIT_FAILURE;
    }
    output.write(
        QJsonDocument::fromVariant(metadata).toJson(QJsonDocument::Indented));
    QTextStream(stdout) << "Exported " << templateId << " layout metadata to "
                        << outputPath << '\n';
    return EXIT_SUCCESS;
  }
  QQmlApplicationEngine engine;
  engine.addImageProvider(QStringLiteral("dpsim-symbols"),
                          new SvgSymbolImageProvider());
  engine.rootContext()->setContextProperty(QStringLiteral("guiController"),
                                           &controller);
  QObject::connect(
      &engine, &QQmlApplicationEngine::objectCreated, &app,
      [](QObject *object, const QUrl &) {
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
  canvasZoomShortcutFilter.setWindow(engine.rootObjects().first());
  if (app.arguments().contains(QStringLiteral("--verify-logging-checkbox"))) {
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    QObject *loggingPopup = window ? window->findChild<QObject *>(
                                        QStringLiteral("loggingPopup"))
                                   : nullptr;
    QObject *currentPhases = window ? window->findChild<QObject *>(
                                          QStringLiteral("logCurrentPhasesCheckBox"))
                                    : nullptr;
    const QVariantMap originalOptions = controller.loggingOptions();
    if (loggingPopup)
      QMetaObject::invokeMethod(loggingPopup, "open");
    controller.setLoggingOption(QStringLiteral("componentCurrents"), false);
    QCoreApplication::processEvents(QEventLoop::AllEvents, 25);
    const bool disabledLooksClear =
        currentPhases && !currentPhases->property("enabled").toBool() &&
        !currentPhases->property("checked").toBool();
    controller.setLoggingOption(QStringLiteral("componentCurrents"), true);
    controller.setLoggingOption(QStringLiteral("currentPhases"), true);
    QCoreApplication::processEvents(QEventLoop::AllEvents, 25);
    const bool canTurnOn =
        currentPhases && currentPhases->property("enabled").toBool() &&
        currentPhases->property("checked").toBool();
    controller.setLoggingOption(QStringLiteral("currentPhases"), false);
    QCoreApplication::processEvents(QEventLoop::AllEvents, 25);
    const bool canTurnOff =
        currentPhases && !currentPhases->property("checked").toBool();
    const bool restoreCurrents =
        originalOptions.value(QStringLiteral("componentCurrents"), true)
            .toBool();
    controller.setLoggingOption(QStringLiteral("componentCurrents"),
                                restoreCurrents);
    controller.setLoggingOption(
        QStringLiteral("currentPhases"),
        restoreCurrents &&
            originalOptions.value(QStringLiteral("currentPhases"), false)
                .toBool());
    if (loggingPopup)
      QMetaObject::invokeMethod(loggingPopup, "close");
    const bool passed = disabledLooksClear && canTurnOn && canTurnOff;
    QTextStream(stdout)
        << "Current phase logging checkbox " << (passed ? "passed" : "failed")
        << " (disabled appears clear=" << disabledLooksClear
        << ", can turn on=" << canTurnOn
        << ", can turn off=" << canTurnOff << ")\n";
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
  }
  const int simRerunIndex =
      app.arguments().indexOf(QStringLiteral("--verify-sim-rerun"));
  if (simRerunIndex >= 0) {
    try {
      if (app.arguments().size() <= simRerunIndex + 2)
        throw std::runtime_error("Pass a saved .sim path and a JSON result "
                                 "path to the rerun check.");
      QEventLoop initialUiSettleLoop;
      QTimer::singleShot(300, &initialUiSettleLoop, &QEventLoop::quit);
      initialUiSettleLoop.exec();
      QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
      if (controller.layouting()) {
        QEventLoop initialLayoutLoop;
        QTimer initialLayoutTimeout;
        initialLayoutTimeout.setSingleShot(true);
        QObject::connect(&controller, &GuiController::layoutingChanged,
                         &initialLayoutLoop,
                         [&controller, &initialLayoutLoop]() {
                           if (!controller.layouting())
                             initialLayoutLoop.quit();
                         });
        QObject::connect(&initialLayoutTimeout, &QTimer::timeout,
                         &initialLayoutLoop, &QEventLoop::quit);
        initialLayoutTimeout.start(120000);
        initialLayoutLoop.exec();
        if (controller.layouting())
          throw std::runtime_error("The initial template layout did not settle "
                                   "before project open.");
      }
      QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
      const QUrl projectUrl =
          QUrl::fromLocalFile(app.arguments().at(simRerunIndex + 1));
      if (!controller.loadCase(projectUrl) ||
          !controller.errorTitle().isEmpty())
        throw std::runtime_error(("Could not reopen the saved .sim project: " +
                                  controller.errorDetails().toStdString())
                                     .c_str());
      QEventLoop simulationLoop;
      QTimer simulationTimeout;
      simulationTimeout.setSingleShot(true);
      QObject::connect(&controller, &GuiController::runningChanged,
                       &simulationLoop, [&controller, &simulationLoop]() {
                         if (!controller.running())
                           simulationLoop.quit();
                       });
      QObject::connect(&simulationTimeout, &QTimer::timeout, &simulationLoop,
                       &QEventLoop::quit);
      controller.runSimulation();
      if (controller.running()) {
        simulationTimeout.start(120000);
        simulationLoop.exec();
      }
      if (controller.running() || !controller.errorTitle().isEmpty())
        throw std::runtime_error(("The reopened .sim project did not rerun: " +
                                  controller.errorDetails().toStdString())
                                     .c_str());
      if (controller.results().isEmpty())
        throw std::runtime_error(
            ("The reopened .sim run returned no measurements (template=" +
             controller.templateId() + ", mode=" + controller.mode() +
             ", status=" + controller.status() +
             ", log=" + controller.logs().join(QStringLiteral(" | ")) + ")")
                .toStdString()
                .c_str());
      const QByteArray serialized =
          QJsonDocument::fromVariant(controller.results())
              .toJson(QJsonDocument::Compact);
      QFile resultsFile(app.arguments().at(simRerunIndex + 2));
      if (!resultsFile.open(QIODevice::WriteOnly | QIODevice::Truncate) ||
          resultsFile.write(serialized) != serialized.size() ||
          !resultsFile.flush())
        throw std::runtime_error(
            "Could not write the reopened .sim run results.");
      QTextStream(stdout) << "Reopened .sim process rerun completed.\n";
      return EXIT_SUCCESS;
    } catch (const std::exception &error) {
      std::cerr << ".sim process round-trip failed: " << error.what() << '\n';
      return EXIT_FAILURE;
    }
  }
  const bool verifyCimRun =
      app.arguments().contains(QStringLiteral("--verify-cim-run")) ||
      app.arguments().contains(QStringLiteral("--verify-cim-emt"));
  if (verifyCimRun) {
    try {
      const bool expectTestDynamics = app.arguments().contains(
          QStringLiteral("--expect-test-cim-dynamics"));
      const bool legacyEmtFlag =
          app.arguments().contains(QStringLiteral("--verify-cim-emt"));
      const int flagIndex = app.arguments().indexOf(
          legacyEmtFlag ? QStringLiteral("--verify-cim-emt")
                        : QStringLiteral("--verify-cim-run"));
      const int modeIndex = flagIndex + 1;
      const int filesIndex = legacyEmtFlag ? modeIndex : modeIndex + 1;
      if (filesIndex >= app.arguments().size())
        throw std::runtime_error(
            "Pass a simulation mode and one or more CIM RDF/XML profile files "
            "to the import check.");
      const QString mode = legacyEmtFlag
                               ? QStringLiteral("EMT")
                               : app.arguments().at(modeIndex).toUpper();
      if (mode != QStringLiteral("PF") && mode != QStringLiteral("DP") &&
          mode != QStringLiteral("EMT"))
        throw std::runtime_error("Choose PF, DP, or EMT for the CIM run.");
      const bool checkPfInitializedDynamic = app.arguments().contains(
          QStringLiteral("--check-pf-initialized-dynamic"));
      if (checkPfInitializedDynamic && mode == QStringLiteral("PF"))
        throw std::runtime_error(
            "--check-pf-initialized-dynamic requires DP or EMT mode.");
      const QVariantMap originalLoggingOptions = controller.loggingOptions();
      struct LoggingOptionsRestore {
        GuiController &controller;
        QVariantMap originalOptions;
        ~LoggingOptionsRestore() {
          const bool componentCurrents =
              originalOptions.value(QStringLiteral("componentCurrents"), true)
                  .toBool();
          controller.setLoggingOption(QStringLiteral("componentCurrents"),
                                      componentCurrents);
          controller.setLoggingOption(
              QStringLiteral("currentPhases"),
              componentCurrents &&
                  originalOptions.value(QStringLiteral("currentPhases"),
                                        false)
                      .toBool());
        }
      } restoreLoggingOptions{controller, originalLoggingOptions};
      if (mode == QStringLiteral("EMT") && checkPfInitializedDynamic) {
        // This verifier inspects phase-resolved current traces. Make its input
        // independent of the user's saved logging preferences; the scoped
        // restore also keeps direct verifier invocations from changing them.
        controller.setLoggingOption(QStringLiteral("componentCurrents"), true);
        controller.setLoggingOption(QStringLiteral("currentPhases"), true);
      }
      QVariantList profileFiles;
      for (int i = filesIndex; i < app.arguments().size(); ++i) {
        if (app.arguments().at(i).startsWith(QLatin1Char('-')))
          break;
        profileFiles.push_back(QUrl::fromLocalFile(app.arguments().at(i)));
      }
      if (profileFiles.isEmpty())
        throw std::runtime_error("No CIM RDF/XML profile files were provided.");
      controller.importCimFiles(profileFiles);
      if (!controller.errorTitle().isEmpty())
        throw std::runtime_error(controller.errorDetails().toStdString());
      QCoreApplication::processEvents();
      if (expectTestDynamics) {
        const QVariantList importedGenerators =
            controller.configuration()
                .value(QStringLiteral("generators"))
                .toList();
        const auto testGenerator = std::find_if(
            importedGenerators.cbegin(), importedGenerators.cend(),
            [](const QVariant &value) {
              return value.toMap().value(QStringLiteral("cgmesOriginalName")) ==
                     QStringLiteral("Test synchronous generator");
            });
        const QVariantMap parameters =
            testGenerator == importedGenerators.cend()
                ? QVariantMap{}
                : testGenerator->toMap()
                      .value(QStringLiteral("modelParameters"))
                      .toMap();
        const QMap<QString, double> expected{
            {QStringLiteral("inertiaSeconds"), 4.2},
            {QStringLiteral("dampingPu"), 0.8},
            {QStringLiteral("resistancePu"), 0.002},
            {QStringLiteral("xdPu"), 1.9},
            {QStringLiteral("xqPu"), 1.8},
            {QStringLiteral("xdTransientPu"), 0.3},
            {QStringLiteral("xqTransientPu"), 0.55},
            {QStringLiteral("td0TransientSeconds"), 6.5},
            {QStringLiteral("tq0TransientSeconds"), 0.5}};
        for (auto entry = expected.cbegin(); entry != expected.cend();
             ++entry) {
          bool ok = false;
          const double actual = parameters.value(entry.key()).toDouble(&ok);
          if (!ok || std::abs(actual - entry.value()) > 1e-12)
            throw std::runtime_error(
                ("CGMES DY field " + entry.key().toStdString() +
                 " was not mapped to the expected SSN value.")
                    .c_str());
        }
      }
      if (controller.layouting()) {
        QEventLoop layoutLoop;
        QTimer layoutTimeout;
        layoutTimeout.setSingleShot(true);
        QObject::connect(&controller, &GuiController::layoutingChanged,
                         &layoutLoop, [&controller, &layoutLoop]() {
                           if (!controller.layouting())
                             layoutLoop.quit();
                         });
        QObject::connect(&layoutTimeout, &QTimer::timeout, &layoutLoop,
                         &QEventLoop::quit);
        layoutTimeout.start(120000);
        layoutLoop.exec();
        if (controller.layouting())
          throw std::runtime_error("CIM topology layout timed out.");
      }
      controller.setMode(mode);
      QEventLoop simulationLoop;
      QTimer simulationTimeout;
      simulationTimeout.setSingleShot(true);
      QObject::connect(&controller, &GuiController::runningChanged,
                       &simulationLoop, [&controller, &simulationLoop]() {
                         if (!controller.running())
                           simulationLoop.quit();
                       });
      QObject::connect(&simulationTimeout, &QTimer::timeout, &simulationLoop,
                       &QEventLoop::quit);
      controller.runSimulation();
      if (controller.running()) {
        simulationTimeout.start(120000);
        simulationLoop.exec();
      }
      if (controller.running())
        throw std::runtime_error("CIM benchmark simulation timed out.");
      if (!controller.errorTitle().isEmpty())
        throw std::runtime_error(controller.errorDetails().toStdString());
      const QVariantMap result = controller.results();
      double maxInitialVoltagePuError = 0.0;
      double maxRelativePhaseAngleErrorDeg = 0.0;
      qsizetype checkedInitialVoltagePhases = 0;
      if (mode == QStringLiteral("PF")) {
        const QVariantList angles =
            result.value(QStringLiteral("voltageAngleDeg")).toList();
        const QVariantList buses =
            controller.configuration().value(QStringLiteral("buses")).toList();
        if (angles.size() != buses.size() ||
            !std::all_of(angles.cbegin(), angles.cend(),
                         [](const QVariant &angle) {
                           return std::isfinite(angle.toDouble());
                         }))
          throw std::runtime_error(
              "The imported PF result omitted finite bus voltage angles.");
        QObject *root = engine.rootObjects().isEmpty()
                            ? nullptr
                            : engine.rootObjects().first();
        if (!root)
          throw std::runtime_error(
              "The PF voltage-angle plot has no GUI root object.");
        root->setProperty("resultMetric", QStringLiteral("Voltage angle"));
        QVariant selectedSeries;
        QVariant selectedUnit;
        if (!QMetaObject::invokeMethod(
                root, "secondarySeries", Qt::DirectConnection,
                Q_RETURN_ARG(QVariant, selectedSeries)) ||
            !QMetaObject::invokeMethod(root, "secondaryUnit",
                                       Qt::DirectConnection,
                                       Q_RETURN_ARG(QVariant, selectedUnit)) ||
            selectedSeries.toList() != angles ||
            selectedUnit.toString() != QStringLiteral("deg"))
          throw std::runtime_error("The PF Voltage angle plot did not select "
                                   "bus angles in degrees.");
      }
      if (checkPfInitializedDynamic) {
        const QVariantMap importedConfiguration = controller.configuration();
        const QVariantMap pfReference = DpsimSimulationAdapter{}.run(
            QStringLiteral("PF"), controller.templateId(),
            importedConfiguration);
        const QVariantList pfVoltages =
            pfReference.value(QStringLiteral("voltagePu")).toList();
        const QVariantList pfAngles =
            pfReference.value(QStringLiteral("voltageAngleDeg")).toList();
        const QVariantList buses =
            importedConfiguration.value(QStringLiteral("buses")).toList();
        const QVariantList timeline =
            result.value(QStringLiteral("time")).toList();
        const QVariantList plotSignals =
            result.value(QStringLiteral("plotSeries")).toList();
        if (!pfReference.value(QStringLiteral("converged")).toBool() ||
            pfVoltages.size() != buses.size() ||
            pfAngles.size() != buses.size() || timeline.size() < 3 ||
            plotSignals.isEmpty())
          throw std::runtime_error(
              "Could not obtain a converged PF reference for the imported "
              "dynamic initialization check.");
        const double frequency =
            importedConfiguration.value(QStringLiteral("frequencyHz"), 50.0)
                .toDouble();
        if (!std::isfinite(frequency) || frequency <= 0.0)
          throw std::runtime_error(
              "The imported dynamic initialization check has an invalid "
              "frequency.");
        const double cycleEnd = 1.0 / frequency;
        qsizetype cycleSamples = 0;
        for (const QVariant &timeValue : timeline) {
          const double time = timeValue.toDouble();
          if (!std::isfinite(time))
            throw std::runtime_error(
                "The imported dynamic timeline contains a non-finite time.");
          if (time <= cycleEnd + 1e-12)
            ++cycleSamples;
        }
        if (mode == QStringLiteral("EMT") && cycleSamples < 3)
          throw std::runtime_error(
              "The imported EMT run has too few samples in its first cycle "
              "to compare against PF initialization.");
        const QStringList phases{QStringLiteral("A"), QStringLiteral("B"),
                                 QStringLiteral("C")};
        QVariantMap dpPhaseAngleDegreesByBusAndPhase;
        QVariantMap emtPhaseAngleRadiansByBusId;
        constexpr double twoPi = 2.0 * 3.14159265358979323846;
        for (qsizetype busIndex = 0; busIndex < buses.size(); ++busIndex) {
          const QVariantMap bus = buses.at(busIndex).toMap();
          const QString busName = bus.value(QStringLiteral("displayName"),
                                            bus.value(QStringLiteral("name")))
                                      .toString()
                                      .trimmed();
          const double nominalVoltage =
              bus.value(QStringLiteral("nominalVoltageV")).toDouble();
          const double pfVoltagePu = pfVoltages.at(busIndex).toDouble();
          if (busName.isEmpty() || !std::isfinite(nominalVoltage) ||
              nominalVoltage <= 0.0 || !std::isfinite(pfVoltagePu) ||
              pfVoltagePu <= 0.0)
            throw std::runtime_error(
                "The imported PF result has an invalid bus voltage base or "
                "operating-point magnitude.");
          for (const QString &phase : phases) {
            const QString signalName =
                QStringLiteral("Voltage at %1 · phase %2").arg(busName, phase);
            const QString expectedSignalName =
                mode == QStringLiteral("DP")
                    ? signalName + QStringLiteral(" magnitude")
                    : signalName;
            const auto signal =
                std::find_if(plotSignals.cbegin(), plotSignals.cend(),
                             [&expectedSignalName](const QVariant &entry) {
                               return entry.toMap()
                                          .value(QStringLiteral("name"))
                                          .toString() == expectedSignalName;
                             });
            if (signal == plotSignals.cend())
              throw std::runtime_error(("The " + mode.toStdString() +
                                        " results do not contain " +
                                        expectedSignalName.toStdString() + ".")
                                           .c_str());
            const QVariantMap trace = signal->toMap();
            const QVariantList traceTimes =
                trace.value(QStringLiteral("times")).toList();
            const QVariantList values =
                trace.value(QStringLiteral("values")).toList();
            if (traceTimes.size() != timeline.size() ||
                values.size() != timeline.size())
              throw std::runtime_error(
                  ("The dynamic voltage trace length differs from the run "
                   "timeline for " +
                   expectedSignalName.toStdString() + ".")
                      .c_str());
            const qsizetype measuredSamples =
                mode == QStringLiteral("DP") ? 1 : cycleSamples;
            double mean = 0.0;
            for (qsizetype sample = 0; sample < measuredSamples; ++sample) {
              const double traceTime = traceTimes.at(sample).toDouble();
              const double runTime = timeline.at(sample).toDouble();
              const double value = values.at(sample).toDouble();
              if (!std::isfinite(traceTime) || !std::isfinite(value) ||
                  std::abs(traceTime - runTime) > 1e-12)
                throw std::runtime_error(
                    ("The dynamic voltage trace is invalid or misaligned for " +
                     expectedSignalName.toStdString() + ".")
                        .c_str());
              mean += value;
            }
            double squaredAcVoltage = 0.0;
            double measuredVoltagePu = 0.0;
            if (mode == QStringLiteral("DP")) {
              if (std::abs(traceTimes.first().toDouble()) > 1e-12)
                throw std::runtime_error(
                    "The DP initialization trace does not start at t=0.");
              measuredVoltagePu =
                  mean / (nominalVoltage * std::sqrt(2.0 / 3.0));
            } else {
              mean /= static_cast<double>(measuredSamples);
              for (qsizetype sample = 0; sample < measuredSamples; ++sample) {
                const double ac = values.at(sample).toDouble() - mean;
                squaredAcVoltage += ac * ac;
              }
              const double phaseRms = std::sqrt(
                  squaredAcVoltage / static_cast<double>(measuredSamples));
              measuredVoltagePu = phaseRms / (nominalVoltage / std::sqrt(3.0));
            }
            const double errorPu = std::abs(measuredVoltagePu - pfVoltagePu);
            const double maximumErrorPu =
                mode == QStringLiteral("DP") ? 1e-6 : 0.03;
            if (!std::isfinite(measuredVoltagePu) || errorPu > maximumErrorPu)
              throw std::runtime_error(
                  ("The " + mode.toStdString() + " initialized voltage for " +
                   expectedSignalName.toStdString() +
                   " differs from its PF "
                   "operating-point voltage by " +
                   std::to_string(errorPu) + " pu (maximum allowed " +
                   std::to_string(maximumErrorPu) + " pu).")
                      .c_str());
            maxInitialVoltagePuError =
                std::max(maxInitialVoltagePuError, errorPu);
            if (mode == QStringLiteral("DP")) {
              const QString angleSignalName =
                  signalName + QStringLiteral(" angle");
              const auto angleSignal =
                  std::find_if(plotSignals.cbegin(), plotSignals.cend(),
                               [&angleSignalName](const QVariant &entry) {
                                 return entry.toMap()
                                            .value(QStringLiteral("name"))
                                            .toString() == angleSignalName;
                               });
              if (angleSignal == plotSignals.cend())
                throw std::runtime_error(("The DP results do not contain " +
                                          angleSignalName.toStdString() + ".")
                                             .c_str());
              const QVariantMap angleTrace = angleSignal->toMap();
              const QVariantList angleTimes =
                  angleTrace.value(QStringLiteral("times")).toList();
              const QVariantList angleValues =
                  angleTrace.value(QStringLiteral("values")).toList();
              if (angleTrace.value(QStringLiteral("unit")).toString() !=
                      QStringLiteral("deg") ||
                  angleTimes.size() != timeline.size() ||
                  angleValues.size() != timeline.size() ||
                  std::abs(angleTimes.first().toDouble()) > 1e-12 ||
                  std::abs(angleTimes.first().toDouble() -
                           timeline.first().toDouble()) > 1e-12 ||
                  !std::isfinite(angleValues.first().toDouble()))
                throw std::runtime_error(
                    ("The DP phase-angle trace is invalid for " +
                     angleSignalName.toStdString() + ".")
                        .c_str());
              const QString phaseKey =
                  bus.value(QStringLiteral("id")).toString() +
                  QLatin1Char('|') + phase;
              dpPhaseAngleDegreesByBusAndPhase.insert(phaseKey,
                                                      angleValues.first());
            }
            if (mode == QStringLiteral("EMT") && phase == QStringLiteral("A")) {
              double cosineCoefficient = 0.0;
              double sineCoefficient = 0.0;
              qsizetype phasorSamples = 0;
              for (qsizetype sample = 0; sample < measuredSamples; ++sample) {
                const double time = timeline.at(sample).toDouble();
                if (time >= cycleEnd - 1e-12)
                  break;
                const double angle = twoPi * frequency * time;
                const double ac = values.at(sample).toDouble() - mean;
                cosineCoefficient += ac * std::cos(angle);
                sineCoefficient += ac * std::sin(angle);
                ++phasorSamples;
              }
              if (phasorSamples < 3 || (std::abs(cosineCoefficient) < 1e-12 &&
                                        std::abs(sineCoefficient) < 1e-12))
                throw std::runtime_error(
                    ("The first-cycle EMT phase-A voltage is too small to "
                     "estimate its angle at " +
                     busName.toStdString() + ".")
                        .c_str());
              const double phaseAngle =
                  std::atan2(-sineCoefficient, cosineCoefficient);
              emtPhaseAngleRadiansByBusId.insert(
                  bus.value(QStringLiteral("id")).toString(), phaseAngle);
            }
            ++checkedInitialVoltagePhases;
          }
        }
        if (checkedInitialVoltagePhases != buses.size() * 3)
          throw std::runtime_error(
              "The PF/EMT initialization comparison did not cover every bus "
              "phase.");
        if (mode == QStringLiteral("DP")) {
          const QString referenceBusId =
              importedConfiguration.value(QStringLiteral("sourceBus"))
                  .toString();
          qsizetype referenceBusIndex = -1;
          for (qsizetype busIndex = 0; busIndex < buses.size(); ++busIndex)
            if (buses.at(busIndex)
                    .toMap()
                    .value(QStringLiteral("id"))
                    .toString() == referenceBusId) {
              referenceBusIndex = busIndex;
              break;
            }
          const QString referenceKey = referenceBusId + QStringLiteral("|A");
          if (referenceBusIndex < 0 ||
              !dpPhaseAngleDegreesByBusAndPhase.contains(referenceKey))
            throw std::runtime_error(
                "The DP phase-angle check has no connected source-bus "
                "reference.");
          const double pfReferenceAngle =
              pfAngles.at(referenceBusIndex).toDouble();
          const double dpReferenceAngle =
              dpPhaseAngleDegreesByBusAndPhase.value(referenceKey).toDouble();
          const QMap<QString, double> phaseOffsets{
              {QStringLiteral("A"), 0.0},
              {QStringLiteral("B"), -120.0},
              {QStringLiteral("C"), 120.0}};
          for (qsizetype busIndex = 0; busIndex < buses.size(); ++busIndex) {
            const QVariantMap bus = buses.at(busIndex).toMap();
            const QString busId = bus.value(QStringLiteral("id")).toString();
            for (const QString &phase : phases) {
              const QString key = busId + QLatin1Char('|') + phase;
              if (!dpPhaseAngleDegreesByBusAndPhase.contains(key))
                throw std::runtime_error(
                    "The DP phase-angle check omitted a bus phase trace.");
              const double dpAngle =
                  dpPhaseAngleDegreesByBusAndPhase.value(key).toDouble();
              const double pfAngle = pfAngles.at(busIndex).toDouble();
              const double angleError = std::remainder(
                  (dpAngle - dpReferenceAngle) - (pfAngle - pfReferenceAngle) -
                      phaseOffsets.value(phase),
                  360.0);
              maxRelativePhaseAngleErrorDeg =
                  std::max(maxRelativePhaseAngleErrorDeg, std::abs(angleError));
            }
          }
          if (!std::isfinite(maxRelativePhaseAngleErrorDeg) ||
              maxRelativePhaseAngleErrorDeg > 1e-3)
            throw std::runtime_error(
                ("The initial DP phasor angles differ from their PF relative "
                 "angles by " +
                 std::to_string(maxRelativePhaseAngleErrorDeg) +
                 " degrees (maximum allowed 0.001 degrees).")
                    .c_str());
        }
        if (mode == QStringLiteral("EMT")) {
          const QString referenceBusId =
              importedConfiguration.value(QStringLiteral("sourceBus"))
                  .toString();
          qsizetype referenceBusIndex = -1;
          for (qsizetype busIndex = 0; busIndex < buses.size(); ++busIndex)
            if (buses.at(busIndex)
                    .toMap()
                    .value(QStringLiteral("id"))
                    .toString() == referenceBusId) {
              referenceBusIndex = busIndex;
              break;
            }
          if (referenceBusIndex < 0 ||
              !emtPhaseAngleRadiansByBusId.contains(referenceBusId))
            throw std::runtime_error(
                "The imported EMT phase-angle check has no connected source "
                "bus reference.");
          const double pfReferenceAngle =
              pfAngles.at(referenceBusIndex).toDouble() *
              (3.14159265358979323846 / 180.0);
          const double emtReferenceAngle =
              emtPhaseAngleRadiansByBusId.value(referenceBusId).toDouble();
          for (qsizetype busIndex = 0; busIndex < buses.size(); ++busIndex) {
            const QVariantMap bus = buses.at(busIndex).toMap();
            const QString busId = bus.value(QStringLiteral("id")).toString();
            if (!emtPhaseAngleRadiansByBusId.contains(busId))
              throw std::runtime_error(
                  "The EMT phase-angle check omitted a bus voltage trace.");
            const double pfAngle = pfAngles.at(busIndex).toDouble() *
                                   (3.14159265358979323846 / 180.0);
            const double emtAngle =
                emtPhaseAngleRadiansByBusId.value(busId).toDouble();
            const double phaseError = std::remainder(
                (emtAngle - emtReferenceAngle) - (pfAngle - pfReferenceAngle),
                twoPi);
            maxRelativePhaseAngleErrorDeg = std::max(
                maxRelativePhaseAngleErrorDeg,
                std::abs(phaseError) * (180.0 / 3.14159265358979323846));
          }
          if (!std::isfinite(maxRelativePhaseAngleErrorDeg) ||
              maxRelativePhaseAngleErrorDeg > 10.0)
            throw std::runtime_error(
                ("The first-cycle EMT phase angles differ from their PF "
                 "relative angles by " +
                 std::to_string(maxRelativePhaseAngleErrorDeg) +
                 " degrees (maximum allowed 10 degrees).")
                    .c_str());
        }
      }
      const int pfReferenceIndex =
          app.arguments().indexOf(QStringLiteral("--expect-pf-reference"));
      if (pfReferenceIndex >= 0) {
        if (mode != QStringLiteral("PF") ||
            pfReferenceIndex + 1 >= app.arguments().size())
          throw std::runtime_error(
              "Pass a case number after --expect-pf-reference in PF mode.");
        QFile referenceFile(
            GuiPaths::dataFile(QStringLiteral("matpower-pf-reference.json")));
        if (!referenceFile.open(QIODevice::ReadOnly))
          throw std::runtime_error("Could not open MATPOWER PF references.");
        QJsonParseError referenceError;
        const QJsonDocument referenceDocument =
            QJsonDocument::fromJson(referenceFile.readAll(), &referenceError);
        if (referenceError.error != QJsonParseError::NoError ||
            !referenceDocument.isObject())
          throw std::runtime_error("MATPOWER PF reference data is invalid.");
        const QString caseNumber = app.arguments().at(pfReferenceIndex + 1);
        const QJsonObject referenceCase = referenceDocument.object()
                                              .value(QStringLiteral("cases"))
                                              .toObject()
                                              .value(caseNumber)
                                              .toObject();
        const QJsonArray referenceBusNumbers =
            referenceCase.value(QStringLiteral("busNumbers")).toArray();
        const QJsonArray referenceVoltages =
            referenceCase.value(QStringLiteral("voltagePu")).toArray();
        const QJsonArray referenceAngles =
            referenceCase.value(QStringLiteral("voltageAngleDeg")).toArray();
        const QJsonArray referenceActiveInjection =
            referenceCase.value(QStringLiteral("netInjectionMw")).toArray();
        const QJsonArray referenceReactiveInjection =
            referenceCase.value(QStringLiteral("netInjectionMvar")).toArray();
        const QJsonArray referenceBranchFlows =
            referenceCase.value(QStringLiteral("branchFlows")).toArray();
        const double maxAllowedError =
            referenceCase.value(QStringLiteral("maxVoltageErrorPu"))
                .toDouble(-1.0);
        const QVariantList actualVoltages =
            result.value(QStringLiteral("voltagePu")).toList();
        const QVariantList actualAngles =
            result.value(QStringLiteral("voltageAngleDeg")).toList();
        const QVariantList actualActiveInjection =
            result.value(QStringLiteral("activePowerMw")).toList();
        const QVariantList actualReactiveInjection =
            result.value(QStringLiteral("reactivePowerMvar")).toList();
        const QVariantList actualBranchFlows =
            result.value(QStringLiteral("branchFlows")).toList();
        const double powerMismatchPu =
            result.value(QStringLiteral("powerFlowMismatchPu")).toDouble();
        const double powerMismatchTolerancePu =
            result.value(QStringLiteral("powerFlowMismatchTolerancePu"))
                .toDouble();
        const QVariantList referenceBuses =
            controller.configuration().value(QStringLiteral("buses")).toList();
        if (referenceBusNumbers.isEmpty() ||
            referenceBusNumbers.size() != referenceVoltages.size() ||
            referenceAngles.size() != referenceBusNumbers.size() ||
            referenceActiveInjection.size() != referenceBusNumbers.size() ||
            referenceReactiveInjection.size() != referenceBusNumbers.size() ||
            referenceBranchFlows.isEmpty() ||
            actualBranchFlows.size() != referenceBranchFlows.size() ||
            referenceBuses.size() != actualVoltages.size() ||
            actualVoltages.size() != referenceVoltages.size() ||
            actualAngles.size() != referenceAngles.size() ||
            actualActiveInjection.size() != referenceActiveInjection.size() ||
            actualReactiveInjection.size() !=
                referenceReactiveInjection.size() ||
            !std::isfinite(powerMismatchPu) ||
            !std::isfinite(powerMismatchTolerancePu) ||
            powerMismatchTolerancePu <= 0.0 ||
            powerMismatchPu > powerMismatchTolerancePu ||
            !(std::isfinite(maxAllowedError) && maxAllowedError > 0.0))
          throw std::runtime_error(
              "MATPOWER PF reference and imported bus counts do not match.");
        QMap<int, double> voltageByBusNumber;
        QMap<int, double> angleByBusNumber;
        QMap<int, double> activeInjectionByBusNumber;
        QMap<int, double> reactiveInjectionByBusNumber;
        for (qsizetype i = 0; i < referenceBusNumbers.size(); ++i) {
          const int busNumber = referenceBusNumbers.at(i).toInt();
          voltageByBusNumber.insert(busNumber,
                                    referenceVoltages.at(i).toDouble());
          angleByBusNumber.insert(busNumber, referenceAngles.at(i).toDouble());
          activeInjectionByBusNumber.insert(
              busNumber, referenceActiveInjection.at(i).toDouble());
          reactiveInjectionByBusNumber.insert(
              busNumber, referenceReactiveInjection.at(i).toDouble());
        }
        const int referenceBusNumber =
            referenceCase.value(QStringLiteral("referenceBusNumber")).toInt();
        const double maxAllowedAngleError =
            referenceCase.value(QStringLiteral("maxRelativeAngleErrorDeg"))
                .toDouble(-1.0);
        if (referenceBusNumber <= 0 ||
            !angleByBusNumber.contains(referenceBusNumber) ||
            !(std::isfinite(maxAllowedAngleError) &&
              maxAllowedAngleError > 0.0))
          throw std::runtime_error("MATPOWER PF angle reference has no valid "
                                   "reference bus or tolerance.");
        const double maxAllowedActiveInjectionError =
            referenceCase.value(QStringLiteral("maxNetInjectionErrorMw"))
                .toDouble(-1.0);
        const double maxAllowedReactiveInjectionError =
            referenceCase.value(QStringLiteral("maxNetInjectionErrorMvar"))
                .toDouble(-1.0);
        const double maxAllowedBranchActiveError =
            referenceCase.value(QStringLiteral("maxBranchActiveErrorMw"))
                .toDouble(-1.0);
        const double maxAllowedBranchReactiveError =
            referenceCase.value(QStringLiteral("maxBranchReactiveErrorMvar"))
                .toDouble(-1.0);
        if (!(std::isfinite(maxAllowedActiveInjectionError) &&
              maxAllowedActiveInjectionError > 0.0 &&
              std::isfinite(maxAllowedReactiveInjectionError) &&
              maxAllowedReactiveInjectionError > 0.0 &&
              std::isfinite(maxAllowedBranchActiveError) &&
              maxAllowedBranchActiveError > 0.0 &&
              std::isfinite(maxAllowedBranchReactiveError) &&
              maxAllowedBranchReactiveError > 0.0))
          throw std::runtime_error(
              "MATPOWER PF power reference has invalid tolerances.");
        double actualReferenceAngle = std::numeric_limits<double>::quiet_NaN();
        for (qsizetype i = 0; i < referenceBuses.size(); ++i) {
          const QVariantMap bus = referenceBuses.at(i).toMap();
          const QString label = bus.value(QStringLiteral("displayName"),
                                          bus.value(QStringLiteral("name")))
                                    .toString();
          const QRegularExpressionMatch numberMatch =
              QRegularExpression(QStringLiteral("(\\d+)$")).match(label);
          if (numberMatch.hasMatch() &&
              numberMatch.captured(1).toInt() == referenceBusNumber) {
            actualReferenceAngle = actualAngles.at(i).toDouble();
            break;
          }
        }
        if (!std::isfinite(actualReferenceAngle))
          throw std::runtime_error(
              "Could not find the PF reference-bus voltage angle.");
        double maximumVoltageError = 0.0;
        double maximumRelativeAngleError = 0.0;
        double maximumActiveInjectionError = 0.0;
        double maximumReactiveInjectionError = 0.0;
        double maximumBranchActiveError = 0.0;
        double maximumBranchReactiveError = 0.0;
        QString maximumBranchActiveEndpoints;
        QString maximumBranchReactiveEndpoints;
        int maximumActiveInjectionErrorBus = -1;
        int maximumReactiveInjectionErrorBus = -1;
        QMap<QPair<int, int>, QVariantMap> actualBranchByEndpoints;
        for (const QVariant &entry : actualBranchFlows) {
          const QVariantMap branch = entry.toMap();
          const QPair<int, int> key{
              branch.value(QStringLiteral("fromBusNumber")).toInt(),
              branch.value(QStringLiteral("toBusNumber")).toInt()};
          if (key.first <= 0 || key.second <= key.first ||
              actualBranchByEndpoints.contains(key))
            throw std::runtime_error(
                "PF returned an invalid or duplicate branch endpoint pair.");
          actualBranchByEndpoints.insert(key, branch);
        }
        QSet<QPair<int, int>> expectedBranchEndpoints;
        for (const QJsonValue &entry : referenceBranchFlows) {
          const QJsonObject referenceBranch = entry.toObject();
          const QPair<int, int> key{
              referenceBranch.value(QStringLiteral("fromBusNumber")).toInt(),
              referenceBranch.value(QStringLiteral("toBusNumber")).toInt()};
          if (key.first <= 0 || key.second <= key.first ||
              expectedBranchEndpoints.contains(key) ||
              !actualBranchByEndpoints.contains(key))
            throw std::runtime_error("MATPOWER PF branch reference topology "
                                     "does not match the imported case.");
          expectedBranchEndpoints.insert(key);
          const QVariantMap actualBranch = actualBranchByEndpoints.value(key);
          for (const QString &field :
               {QStringLiteral("pFromMw"), QStringLiteral("qFromMvar"),
                QStringLiteral("pToMw"), QStringLiteral("qToMvar")}) {
            const double expected = referenceBranch.value(field).toDouble();
            const double actual = actualBranch.value(field).toDouble();
            if (!std::isfinite(expected) || !std::isfinite(actual))
              throw std::runtime_error("MATPOWER PF branch comparison "
                                       "encountered a non-finite flow.");
            const double error = std::abs(actual - expected);
            const QString endpointLabel =
                QStringLiteral("%1-%2").arg(key.first).arg(key.second);
            if (field.startsWith(QLatin1Char('p'))) {
              if (error > maximumBranchActiveError)
                maximumBranchActiveEndpoints = endpointLabel;
              maximumBranchActiveError =
                  std::max(maximumBranchActiveError, error);
            } else {
              if (error > maximumBranchReactiveError)
                maximumBranchReactiveEndpoints = endpointLabel;
              maximumBranchReactiveError =
                  std::max(maximumBranchReactiveError, error);
            }
          }
        }
        for (qsizetype i = 0; i < actualVoltages.size(); ++i) {
          const QVariantMap bus = referenceBuses.at(i).toMap();
          QString busLabel = bus.value(QStringLiteral("displayName"),
                                       bus.value(QStringLiteral("name")))
                                 .toString();
          if (busLabel.isEmpty())
            busLabel = bus.value(QStringLiteral("id")).toString();
          const QRegularExpressionMatch busNumberMatch =
              QRegularExpression(QStringLiteral("(\\d+)$")).match(busLabel);
          if (!busNumberMatch.hasMatch())
            throw std::runtime_error(
                ("Could not identify a benchmark bus number from " +
                 busLabel.toStdString())
                    .c_str());
          const int busNumber = busNumberMatch.captured(1).toInt();
          if (!voltageByBusNumber.contains(busNumber))
            throw std::runtime_error(("MATPOWER reference is missing bus " +
                                      std::to_string(busNumber))
                                         .c_str());
          maximumVoltageError =
              std::max(maximumVoltageError,
                       std::abs(actualVoltages.at(i).toDouble() -
                                voltageByBusNumber.value(busNumber)));
          const double actualAngle = actualAngles.at(i).toDouble();
          const double referenceAngle = angleByBusNumber.value(busNumber);
          if (!std::isfinite(actualAngle) || !std::isfinite(referenceAngle))
            throw std::runtime_error(
                "MATPOWER PF comparison encountered a non-finite bus angle.");
          const double relativeAngleError = std::remainder(
              (actualAngle - actualReferenceAngle) -
                  (referenceAngle - angleByBusNumber.value(referenceBusNumber)),
              360.0);
          maximumRelativeAngleError =
              std::max(maximumRelativeAngleError, std::abs(relativeAngleError));
          const double actualActive = actualActiveInjection.at(i).toDouble();
          const double actualReactive =
              actualReactiveInjection.at(i).toDouble();
          if (!std::isfinite(actualActive) || !std::isfinite(actualReactive))
            throw std::runtime_error(
                "MATPOWER PF comparison encountered a non-finite bus power.");
          const double activeInjectionError = std::abs(
              actualActive - activeInjectionByBusNumber.value(busNumber));
          if (activeInjectionError > maximumActiveInjectionError) {
            maximumActiveInjectionError = activeInjectionError;
            maximumActiveInjectionErrorBus = busNumber;
          }
          const double reactiveInjectionError = std::abs(
              actualReactive - reactiveInjectionByBusNumber.value(busNumber));
          if (reactiveInjectionError > maximumReactiveInjectionError) {
            maximumReactiveInjectionError = reactiveInjectionError;
            maximumReactiveInjectionErrorBus = busNumber;
          }
        }
        if (maximumVoltageError > maxAllowedError)
          throw std::runtime_error(("MATPOWER PF voltage error for IEEE" +
                                    caseNumber.toStdString() + " is " +
                                    std::to_string(maximumVoltageError) +
                                    " pu, above the allowed " +
                                    std::to_string(maxAllowedError) + " pu.")
                                       .c_str());
        if (maximumRelativeAngleError > maxAllowedAngleError)
          throw std::runtime_error(
              ("MATPOWER PF relative voltage-angle error for IEEE" +
               caseNumber.toStdString() + " is " +
               std::to_string(maximumRelativeAngleError) +
               " degrees, above the allowed " +
               std::to_string(maxAllowedAngleError) + " degrees.")
                  .c_str());
        if (maximumActiveInjectionError > maxAllowedActiveInjectionError ||
            maximumReactiveInjectionError > maxAllowedReactiveInjectionError ||
            maximumBranchActiveError > maxAllowedBranchActiveError ||
            maximumBranchReactiveError > maxAllowedBranchReactiveError)
          throw std::runtime_error(
              ("MATPOWER PF net-injection error for IEEE" +
               caseNumber.toStdString() +
               " is ΔP=" + std::to_string(maximumActiveInjectionError) +
               " MW at bus " + std::to_string(maximumActiveInjectionErrorBus) +
               " and ΔQ=" + std::to_string(maximumReactiveInjectionError) +
               " Mvar at bus " +
               std::to_string(maximumReactiveInjectionErrorBus) +
               ", branch-flow errors ΔP=" +
               std::to_string(maximumBranchActiveError) + " MW at " +
               maximumBranchActiveEndpoints.toStdString() + " and ΔQ=" +
               std::to_string(maximumBranchReactiveError) + " Mvar at " +
               maximumBranchReactiveEndpoints.toStdString() + "; limits are " +
               std::to_string(maxAllowedActiveInjectionError) + " MW and " +
               std::to_string(maxAllowedReactiveInjectionError) +
               " Mvar, branch " + std::to_string(maxAllowedBranchActiveError) +
               " MW and " + std::to_string(maxAllowedBranchReactiveError) +
               " Mvar.")
                  .c_str());
        QTextStream(stdout)
            << "MATPOWER PF comparison: IEEE" << caseNumber << " max error "
            << maximumVoltageError << " pu (limit " << maxAllowedError
            << " pu), relative angle max error " << maximumRelativeAngleError
            << " degrees (limit " << maxAllowedAngleError
            << " degrees), bus net injection max errors ΔP="
            << maximumActiveInjectionError << " MW at bus "
            << maximumActiveInjectionErrorBus
            << ", ΔQ=" << maximumReactiveInjectionError << " Mvar at bus "
            << maximumReactiveInjectionErrorBus
            << ", branch-flow max errors ΔP=" << maximumBranchActiveError
            << " MW at " << maximumBranchActiveEndpoints
            << ", ΔQ=" << maximumBranchReactiveError << " Mvar at "
            << maximumBranchReactiveEndpoints
            << ", PF mismatch=" << powerMismatchPu << " pu (tolerance "
            << powerMismatchTolerancePu << ").\n";
      }
      const int resultDumpIndex =
          app.arguments().indexOf(QStringLiteral("--dump-cim-results"));
      if (resultDumpIndex >= 0) {
        if (resultDumpIndex + 1 >= app.arguments().size())
          throw std::runtime_error(
              "Pass a JSON path after --dump-cim-results.");
        const QVariantMap dump{
            {QStringLiteral("configuration"), controller.configuration()},
            {QStringLiteral("results"), result}};
        QFile dumpFile(app.arguments().at(resultDumpIndex + 1));
        const QByteArray serialized =
            QJsonDocument::fromVariant(dump).toJson(QJsonDocument::Indented);
        if (!dumpFile.open(QIODevice::WriteOnly | QIODevice::Truncate) ||
            dumpFile.write(serialized) != serialized.size() ||
            !dumpFile.flush())
          throw std::runtime_error(
              "Could not write imported CIM simulation results.");
      }
      const QVariantList pfVoltages =
          result.value(QStringLiteral("voltagePu")).toList();
      const int samples =
          mode == QStringLiteral("PF")
              ? pfVoltages.size()
              : result.value(QStringLiteral("sampleCount")).toInt();
      const QVariantList series =
          result.value(QStringLiteral("plotSeries")).toList();
      bool waveformTimelineReady = mode == QStringLiteral("PF");
      bool waveformSignalReady = mode != QStringLiteral("EMT");
      bool threePhaseWaveformsReady = mode != QStringLiteral("EMT");
      double threePhaseRmsSpread = 0.0;
      bool threePhaseCurrentReady = mode != QStringLiteral("EMT");
      double threePhaseCurrentRmsSpread = 0.0;
      QString currentWaveformName;
      const QRegularExpression uuidPattern(
          QStringLiteral("[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-"
                         "[0-9a-fA-F]{4}-[0-9a-fA-F]{12}"));
      const QStringList internalSignalPrefixes{
          QStringLiteral("v_"),
          QStringLiteral("i_"),
          QStringLiteral("p_"),
          QStringLiteral("q_"),
          QStringLiteral("voltage_"),
          QStringLiteral("current_"),
          QStringLiteral("mechanical_speed_"),
          QStringLiteral("frequency_"),
          QStringLiteral("omega_"),
          QStringLiteral("rotor_speed_pu_"),
          QStringLiteral("slip_")};
      const bool signalNamesReadable = std::none_of(
          series.cbegin(), series.cend(),
          [&uuidPattern, &internalSignalPrefixes](const QVariant &entry) {
            const QString name =
                entry.toMap().value(QStringLiteral("name")).toString();
            if (uuidPattern.match(name).hasMatch())
              return true;
            return std::any_of(internalSignalPrefixes.cbegin(),
                               internalSignalPrefixes.cend(),
                               [&name](const QString &prefix) {
                                 return name.startsWith(prefix);
                               });
          });
      QStringList importedEquipmentNames;
      QStringList importedLoadNames;
      const QVariantMap importedConfiguration = controller.configuration();
      const QStringList equipmentCollections{
          QStringLiteral("lines"),          QStringLiteral("transformers"),
          QStringLiteral("loads"),          QStringLiteral("generators"),
          QStringLiteral("currentSources"), QStringLiteral("switches"),
          QStringLiteral("resistors"),      QStringLiteral("passives"),
          QStringLiteral("shunts")};
      for (const QString &collection : equipmentCollections) {
        for (const QVariant &component :
             importedConfiguration.value(collection).toList()) {
          const QVariantMap fields = component.toMap();
          const QString displayName =
              fields
                  .value(QStringLiteral("displayName"),
                         fields.value(QStringLiteral("name")))
                  .toString()
                  .trimmed();
          if (!displayName.isEmpty() &&
              !uuidPattern.match(displayName).hasMatch()) {
            importedEquipmentNames.push_back(displayName);
            if (collection == QStringLiteral("loads"))
              importedLoadNames.push_back(displayName);
          }
        }
      }
      bool importedEquipmentNameVisible =
          mode == QStringLiteral("PF") || importedEquipmentNames.isEmpty();
      for (const QVariant &entry : series) {
        const QString signalName =
            entry.toMap().value(QStringLiteral("name")).toString();
        if (std::any_of(importedEquipmentNames.cbegin(),
                        importedEquipmentNames.cend(),
                        [&signalName](const QString &equipmentName) {
                          return signalName.contains(equipmentName,
                                                     Qt::CaseInsensitive);
                        })) {
          importedEquipmentNameVisible = true;
          break;
        }
      }
      bool importedLoadNameVisible =
          mode == QStringLiteral("PF") || importedLoadNames.isEmpty();
      for (const QVariant &entry : series) {
        const QString signalName =
            entry.toMap().value(QStringLiteral("name")).toString();
        const bool loadSignal =
            signalName.startsWith(QStringLiteral("Active power · ")) ||
            signalName.startsWith(QStringLiteral("Reactive power · ")) ||
            signalName.startsWith(QStringLiteral("Voltage at ")) ||
            signalName.startsWith(QStringLiteral("Current in "));
        if (loadSignal &&
            std::any_of(importedLoadNames.cbegin(), importedLoadNames.cend(),
                        [&signalName](const QString &loadName) {
                          return signalName.contains(loadName,
                                                     Qt::CaseInsensitive);
                        })) {
          importedLoadNameVisible = true;
          break;
        }
      }
      double waveformMinimum = std::numeric_limits<double>::infinity();
      double waveformMaximum = -std::numeric_limits<double>::infinity();
      qsizetype waveformZeroCrossings = 0;
      qsizetype waveformExtrema = 0;
      QString waveformName;
      double waveformVoltageBasePu = 0.0;
      double waveformExpectedPhasePeak = 0.0;
      double waveformMeasuredPhasePeak = 0.0;
      qsizetype waveformCycleSamples = 0;
      bool waveformVoltageBaseReady = mode != QStringLiteral("EMT");
      QString selectedBusId =
          importedConfiguration.value(QStringLiteral("plotBus")).toString();
      QString selectedBusName;
      double selectedBusVoltageBase = 0.0;
      const QVariantList importedBuses =
          importedConfiguration.value(QStringLiteral("buses")).toList();
      if (selectedBusId.isEmpty() && !importedBuses.isEmpty())
        selectedBusId = importedBuses.first()
                            .toMap()
                            .value(QStringLiteral("id"))
                            .toString();
      for (const QVariant &busValue : importedBuses) {
        const QVariantMap bus = busValue.toMap();
        if (bus.value(QStringLiteral("id")).toString() != selectedBusId)
          continue;
        selectedBusName = bus.value(QStringLiteral("displayName"),
                                    bus.value(QStringLiteral("name")))
                              .toString()
                              .trimmed();
        selectedBusVoltageBase =
            bus.value(QStringLiteral("nominalVoltageV")).toDouble();
        break;
      }
      if (mode != QStringLiteral("PF")) {
        const QVariantList timeline =
            result.value(QStringLiteral("time")).toList();
        const double expectedDuration =
            controller.configuration()
                .value(QStringLiteral("simulationTimeSeconds"))
                .toDouble();
        const auto timesMatchTimeline = [&timeline](const QVariantList &times) {
          if (times.size() != timeline.size())
            return false;
          for (qsizetype i = 0; i < times.size(); ++i)
            if (!std::isfinite(times.at(i).toDouble()) ||
                std::abs(times.at(i).toDouble() - timeline.at(i).toDouble()) >
                    1e-12)
              return false;
          return true;
        };
        waveformTimelineReady =
            timeline.size() >= 3 &&
            std::abs(timeline.first().toDouble()) < 1e-12 &&
            std::abs(timeline.last().toDouble() - expectedDuration) <
                std::max(1e-9, expectedDuration * 1e-6);
        for (const QVariant &entry : series) {
          const QVariantMap signal = entry.toMap();
          const QString name = signal.value(QStringLiteral("name")).toString();
          const QString voltagePrefix = QStringLiteral("Voltage at ");
          const QString phaseSuffix = QStringLiteral(" · phase A");
          if (!name.startsWith(voltagePrefix) || !name.endsWith(phaseSuffix))
            continue;
          const QString signalBusName =
              name.mid(voltagePrefix.size(),
                       name.size() - voltagePrefix.size() - phaseSuffix.size());
          if (selectedBusName.isEmpty())
            selectedBusName = signalBusName;
          if (name !=
              QStringLiteral("Voltage at %1 · phase A").arg(selectedBusName))
            continue;
          if (!(selectedBusVoltageBase > 0.0)) {
            const auto matchingBus =
                std::find_if(importedBuses.cbegin(), importedBuses.cend(),
                             [&signalBusName](const QVariant &busValue) {
                               const QVariantMap bus = busValue.toMap();
                               const QString busName =
                                   bus.value(QStringLiteral("displayName"),
                                             bus.value(QStringLiteral("name")))
                                       .toString()
                                       .trimmed();
                               return busName.compare(signalBusName,
                                                      Qt::CaseInsensitive) == 0;
                             });
            if (matchingBus != importedBuses.cend())
              selectedBusVoltageBase =
                  matchingBus->toMap()
                      .value(QStringLiteral("nominalVoltageV"))
                      .toDouble();
          }
          const QVariantList times =
              signal.value(QStringLiteral("times")).toList();
          const QVariantList values =
              signal.value(QStringLiteral("values")).toList();
          if (times.size() != values.size() || values.size() < 3 ||
              !std::all_of(times.cbegin(), times.cend(),
                           [](const QVariant &value) {
                             return std::isfinite(value.toDouble());
                           }) ||
              !std::all_of(values.cbegin(), values.cend(),
                           [](const QVariant &value) {
                             return std::isfinite(value.toDouble());
                           }))
            continue;
          waveformName = name;
          waveformMinimum = std::numeric_limits<double>::infinity();
          waveformMaximum = -std::numeric_limits<double>::infinity();
          waveformZeroCrossings = 0;
          waveformExtrema = 0;
          for (const QVariant &value : values) {
            waveformMinimum = std::min(waveformMinimum, value.toDouble());
            waveformMaximum = std::max(waveformMaximum, value.toDouble());
          }
          for (qsizetype i = 1; i < values.size(); ++i) {
            const double previous = values.at(i - 1).toDouble();
            const double current = values.at(i).toDouble();
            if ((previous < 0.0 && current >= 0.0) ||
                (previous > 0.0 && current <= 0.0))
              ++waveformZeroCrossings;
          }
          for (qsizetype i = 1; i + 1 < values.size(); ++i) {
            const double previous = values.at(i - 1).toDouble();
            const double current = values.at(i).toDouble();
            const double next = values.at(i + 1).toDouble();
            if ((current > previous && current >= next) ||
                (current < previous && current <= next))
              ++waveformExtrema;
          }
          waveformSignalReady =
              mode != QStringLiteral("EMT") ||
              (times.first().toDouble() >= -1e-12 &&
               times.last().toDouble() <= expectedDuration + 1e-9 &&
               waveformMinimum < 0.0 && waveformMaximum > 0.0 &&
               waveformMaximum - waveformMinimum > 100.0 &&
               waveformZeroCrossings >= 2 && waveformExtrema >= 1 &&
               name.contains(QStringLiteral("Bus")) &&
               !name.contains(QStringLiteral("882f")));
          if (mode == QStringLiteral("EMT") &&
              std::isfinite(selectedBusVoltageBase) &&
              selectedBusVoltageBase > 0.0) {
            const double frequency =
                importedConfiguration.value(QStringLiteral("frequencyHz"), 50.0)
                    .toDouble();
            const double period = frequency > 0.0 ? 1.0 / frequency : 0.0;
            double squaredVoltageSum = 0.0;
            waveformCycleSamples = 0;
            for (qsizetype i = 0; i < values.size() && i < times.size(); ++i) {
              if (times.at(i).toDouble() > period + 1e-12)
                break;
              const double voltage = values.at(i).toDouble();
              squaredVoltageSum += voltage * voltage;
              ++waveformCycleSamples;
            }
            if (waveformCycleSamples >= 3) {
              const double phaseRms =
                  std::sqrt(squaredVoltageSum / waveformCycleSamples);
              waveformMeasuredPhasePeak = std::sqrt(2.0) * phaseRms;
              waveformExpectedPhasePeak =
                  selectedBusVoltageBase * std::sqrt(2.0 / 3.0);
              waveformVoltageBasePu =
                  waveformMeasuredPhasePeak / waveformExpectedPhasePeak;
              waveformVoltageBaseReady = std::isfinite(waveformVoltageBasePu) &&
                                         waveformVoltageBasePu >= 0.75 &&
                                         waveformVoltageBasePu <= 1.25;
            }
          }
          if (mode == QStringLiteral("EMT") &&
              name.endsWith(QStringLiteral("phase A"))) {
            const QString phasePrefix =
                name.left(name.size() - QStringLiteral("phase A").size());
            std::array<QVariantList, 3> phaseValues;
            phaseValues[0] = values;
            bool allPhasesPresent = true;
            for (int phase = 1; phase < 3; ++phase) {
              const QString expectedName =
                  phasePrefix + (phase == 1 ? QStringLiteral("phase B")
                                            : QStringLiteral("phase C"));
              const auto phaseSignal =
                  std::find_if(series.cbegin(), series.cend(),
                               [&expectedName](const QVariant &candidate) {
                                 return candidate.toMap()
                                            .value(QStringLiteral("name"))
                                            .toString() == expectedName;
                               });
              if (phaseSignal == series.cend()) {
                allPhasesPresent = false;
                break;
              }
              const QVariantMap phaseMap = phaseSignal->toMap();
              if (!timesMatchTimeline(
                      phaseMap.value(QStringLiteral("times")).toList())) {
                allPhasesPresent = false;
                break;
              }
              phaseValues[static_cast<std::size_t>(phase)] =
                  phaseMap.value(QStringLiteral("values")).toList();
            }
            std::array<double, 3> acRms{};
            std::array<double, 3> phaseMeans{};
            bool eachPhaseIsWaveform = allPhasesPresent;
            for (int phase = 0; eachPhaseIsWaveform && phase < 3; ++phase) {
              const QVariantList &samples =
                  phaseValues[static_cast<std::size_t>(phase)];
              if (samples.size() != times.size() || samples.size() < 3 ||
                  !std::all_of(samples.cbegin(), samples.cend(),
                               [](const QVariant &sample) {
                                 return std::isfinite(sample.toDouble());
                               })) {
                eachPhaseIsWaveform = false;
                break;
              }
              double mean = 0.0;
              double minimum = std::numeric_limits<double>::infinity();
              double maximum = -std::numeric_limits<double>::infinity();
              qsizetype crossings = 0;
              qsizetype extrema = 0;
              for (const QVariant &sample : samples) {
                const double value = sample.toDouble();
                mean += value;
                minimum = std::min(minimum, value);
                maximum = std::max(maximum, value);
              }
              mean /= static_cast<double>(samples.size());
              phaseMeans[static_cast<std::size_t>(phase)] = mean;
              double squaredAc = 0.0;
              for (qsizetype i = 0; i < samples.size(); ++i) {
                const double value = samples.at(i).toDouble();
                const double ac = value - mean;
                squaredAc += ac * ac;
                if (i > 0) {
                  const double previous = samples.at(i - 1).toDouble();
                  if ((previous < 0.0 && value >= 0.0) ||
                      (previous > 0.0 && value <= 0.0))
                    ++crossings;
                }
                if (i > 0 && i + 1 < samples.size()) {
                  const double previous = samples.at(i - 1).toDouble();
                  const double next = samples.at(i + 1).toDouble();
                  if ((value > previous && value >= next) ||
                      (value < previous && value <= next))
                    ++extrema;
                }
              }
              acRms[static_cast<std::size_t>(phase)] =
                  std::sqrt(squaredAc / static_cast<double>(samples.size()));
              eachPhaseIsWaveform =
                  maximum - minimum > 100.0 && crossings >= 2 && extrema >= 1 &&
                  acRms[static_cast<std::size_t>(phase)] > 1.0;
            }
            if (eachPhaseIsWaveform) {
              const auto [minimumRms, maximumRms] =
                  std::minmax_element(acRms.cbegin(), acRms.cend());
              const double meanRms = (acRms[0] + acRms[1] + acRms[2]) / 3.0;
              threePhaseRmsSpread = (*maximumRms - *minimumRms) / meanRms;
              bool distinctPhaseTraces = true;
              for (int phase = 1; phase < 3; ++phase) {
                double covariance = 0.0;
                double phaseASquared = 0.0;
                double phaseSquared = 0.0;
                for (qsizetype i = 0; i < values.size(); ++i) {
                  const double phaseA = values.at(i).toDouble() - phaseMeans[0];
                  const double phaseOther =
                      phaseValues[static_cast<std::size_t>(phase)]
                          .at(i)
                          .toDouble() -
                      phaseMeans[static_cast<std::size_t>(phase)];
                  covariance += phaseA * phaseOther;
                  phaseASquared += phaseA * phaseA;
                  phaseSquared += phaseOther * phaseOther;
                }
                const double correlation =
                    covariance /
                    std::sqrt(std::max(1e-30, phaseASquared * phaseSquared));
                distinctPhaseTraces = distinctPhaseTraces &&
                                      std::isfinite(correlation) &&
                                      std::abs(correlation) < 0.95;
              }
              threePhaseWaveformsReady =
                  threePhaseRmsSpread <= 0.4 && distinctPhaseTraces;
            }
            break;
          }
          break;
        }
        if (mode == QStringLiteral("EMT") && !threePhaseCurrentReady) {
          for (const QVariant &entry : series) {
            const QString name =
                entry.toMap().value(QStringLiteral("name")).toString();
            if ((!name.startsWith(QStringLiteral("Current in ")) &&
                 !name.startsWith(QStringLiteral("Current from "))) ||
                !name.endsWith(QStringLiteral("phase A")))
              continue;
            const QString phasePrefix =
                name.left(name.size() - QStringLiteral("phase A").size());
            std::array<QVariantList, 3> phases;
            const QVariantMap phaseAMap = entry.toMap();
            if (!timesMatchTimeline(
                    phaseAMap.value(QStringLiteral("times")).toList()))
              continue;
            phases[0] = phaseAMap.value(QStringLiteral("values")).toList();
            bool complete = true;
            for (int phase = 1; phase < 3; ++phase) {
              const QString expectedName =
                  phasePrefix + (phase == 1 ? QStringLiteral("phase B")
                                            : QStringLiteral("phase C"));
              const auto found =
                  std::find_if(series.cbegin(), series.cend(),
                               [&expectedName](const QVariant &candidate) {
                                 return candidate.toMap()
                                            .value(QStringLiteral("name"))
                                            .toString() == expectedName;
                               });
              if (found == series.cend()) {
                complete = false;
                break;
              }
              const QVariantMap phaseMap = found->toMap();
              if (!timesMatchTimeline(
                      phaseMap.value(QStringLiteral("times")).toList())) {
                complete = false;
                break;
              }
              phases[static_cast<std::size_t>(phase)] =
                  phaseMap.value(QStringLiteral("values")).toList();
            }
            if (!complete)
              continue;
            std::array<double, 3> means{};
            std::array<double, 3> rms{};
            bool waveforms = true;
            for (int phase = 0; phase < 3 && waveforms; ++phase) {
              const QVariantList &values =
                  phases[static_cast<std::size_t>(phase)];
              if (values.size() != timeline.size() || values.size() < 3 ||
                  !std::all_of(values.cbegin(), values.cend(),
                               [](const QVariant &value) {
                                 return std::isfinite(value.toDouble());
                               })) {
                waveforms = false;
                break;
              }
              double minimum = std::numeric_limits<double>::infinity();
              double maximum = -std::numeric_limits<double>::infinity();
              for (const QVariant &value : values) {
                means[static_cast<std::size_t>(phase)] += value.toDouble();
                minimum = std::min(minimum, value.toDouble());
                maximum = std::max(maximum, value.toDouble());
              }
              means[static_cast<std::size_t>(phase)] /=
                  static_cast<double>(values.size());
              double squaredAc = 0.0;
              qsizetype crossings = 0;
              qsizetype extrema = 0;
              for (qsizetype i = 0; i < values.size(); ++i) {
                const double value = values.at(i).toDouble();
                const double ac =
                    value - means[static_cast<std::size_t>(phase)];
                squaredAc += ac * ac;
                if (i > 0) {
                  const double previous = values.at(i - 1).toDouble();
                  if ((previous < 0.0 && value >= 0.0) ||
                      (previous > 0.0 && value <= 0.0))
                    ++crossings;
                }
                if (i > 0 && i + 1 < values.size()) {
                  const double previous = values.at(i - 1).toDouble();
                  const double next = values.at(i + 1).toDouble();
                  if ((value > previous && value >= next) ||
                      (value < previous && value <= next))
                    ++extrema;
                }
              }
              rms[static_cast<std::size_t>(phase)] =
                  std::sqrt(squaredAc / static_cast<double>(values.size()));
              waveforms = maximum - minimum > 1.0 && crossings >= 2 &&
                          extrema >= 1 &&
                          rms[static_cast<std::size_t>(phase)] > 0.1;
            }
            if (!waveforms)
              continue;
            const auto [minimumRms, maximumRms] =
                std::minmax_element(rms.cbegin(), rms.cend());
            const double meanRms = (rms[0] + rms[1] + rms[2]) / 3.0;
            const double spread = (*maximumRms - *minimumRms) / meanRms;
            bool distinctPhases = true;
            for (int phase = 1; phase < 3; ++phase) {
              double covariance = 0.0;
              double phaseASquared = 0.0;
              double phaseSquared = 0.0;
              for (qsizetype i = 0; i < phases[0].size(); ++i) {
                const double phaseA = phases[0].at(i).toDouble() - means[0];
                const double phaseOther =
                    phases[static_cast<std::size_t>(phase)].at(i).toDouble() -
                    means[static_cast<std::size_t>(phase)];
                covariance += phaseA * phaseOther;
                phaseASquared += phaseA * phaseA;
                phaseSquared += phaseOther * phaseOther;
              }
              const double correlation =
                  covariance /
                  std::sqrt(std::max(1e-30, phaseASquared * phaseSquared));
              distinctPhases = distinctPhases && std::isfinite(correlation) &&
                               std::abs(correlation) < 0.99;
            }
            if (spread <= 0.5 && distinctPhases) {
              threePhaseCurrentReady = true;
              threePhaseCurrentRmsSpread = spread;
              currentWaveformName = name;
              break;
            }
          }
        }
      }
      const bool finitePowerFlow =
          mode != QStringLiteral("PF") ||
          (result.value(QStringLiteral("converged")).toBool() &&
           std::all_of(pfVoltages.cbegin(), pfVoltages.cend(),
                       [](const QVariant &value) {
                         return std::isfinite(value.toDouble());
                       }));
      const bool hasImportedGenerators =
          controller.configuration()
              .value(QStringLiteral("generators"))
              .toList()
              .isEmpty() == false;
      const QStringList requiredGeneratorDynamics{
          QStringLiteral("inertiaSeconds"),
          QStringLiteral("resistancePu"),
          QStringLiteral("xdTransientPu"),
          QStringLiteral("xqTransientPu"),
          QStringLiteral("xdPu"),
          QStringLiteral("xqPu"),
          QStringLiteral("td0TransientSeconds"),
          QStringLiteral("tq0TransientSeconds"),
          QStringLiteral("dampingPu")};
      bool allGeneratorDynamicsMapped = hasImportedGenerators;
      for (const QVariant &generatorValue :
           controller.configuration()
               .value(QStringLiteral("generators"))
               .toList()) {
        const QVariantMap parameters =
            generatorValue.toMap()
                .value(QStringLiteral("modelParameters"))
                .toMap();
        for (const QString &key : requiredGeneratorDynamics)
          allGeneratorDynamicsMapped = allGeneratorDynamicsMapped &&
                                       parameters.contains(key) &&
                                       parameters.value(key).isValid();
      }
      const QStringList controllerLogs = controller.logs();
      const bool generatorDynamicsStatusReported =
          mode == QStringLiteral("PF") || !hasImportedGenerators ||
          (allGeneratorDynamicsMapped
               ? std::none_of(controllerLogs.cbegin(), controllerLogs.cend(),
                              [](const QString &entry) {
                                return entry.contains(QStringLiteral(
                                    "imported CGMES generator dynamics are "
                                    "incomplete"));
                              })
               : std::any_of(controllerLogs.cbegin(), controllerLogs.cend(),
                             [](const QString &entry) {
                               return entry.contains(QStringLiteral(
                                   "imported CGMES generator dynamics are "
                                   "incomplete"));
                             }));
      QStringList currentSignalCandidates;
      for (const QVariant &entry : series) {
        const QVariantMap signal = entry.toMap();
        const QString name = signal.value(QStringLiteral("name")).toString();
        if (name.startsWith(QStringLiteral("Current in ")) ||
            name.startsWith(QStringLiteral("Current from "))) {
          const QVariantList values =
              signal.value(QStringLiteral("values")).toList();
          double minimum = std::numeric_limits<double>::infinity();
          double maximum = -std::numeric_limits<double>::infinity();
          for (const QVariant &value : values) {
            minimum = std::min(minimum, value.toDouble());
            maximum = std::max(maximum, value.toDouble());
          }
          currentSignalCandidates << QStringLiteral("%1 [%2 values, %3..%4]")
                                         .arg(name)
                                         .arg(values.size())
                                         .arg(values.isEmpty() ? 0.0 : minimum)
                                         .arg(values.isEmpty() ? 0.0 : maximum);
        }
      }
      if (samples < 2 || !finitePowerFlow ||
          (mode != QStringLiteral("PF") && series.isEmpty()) ||
          !waveformTimelineReady || !waveformSignalReady ||
          !threePhaseWaveformsReady || !threePhaseCurrentReady ||
          (mode == QStringLiteral("EMT") && !waveformVoltageBaseReady) ||
          !signalNamesReadable || !importedEquipmentNameVisible ||
          !importedLoadNameVisible || !generatorDynamicsStatusReported)
        throw std::runtime_error(
            ("Imported CIM " + mode.toStdString() + " simulation produced " +
             std::to_string(samples) + " finite samples and " +
             std::to_string(series.size()) + " plotted signals; timeline=" +
             (waveformTimelineReady ? "valid" : "invalid") +
             ", waveform=" + (waveformSignalReady ? "valid" : "invalid") +
             ", three-phase waveforms=" +
             (threePhaseWaveformsReady ? "valid" : "invalid") +
             ", phase RMS spread=" + std::to_string(threePhaseRmsSpread) +
             ", three-phase current=" +
             (threePhaseCurrentReady ? "valid" : "invalid") +
             ", current RMS spread=" +
             std::to_string(threePhaseCurrentRmsSpread) +
             ", voltage/base pu=" + std::to_string(waveformVoltageBasePu) +
             " (bus=" + selectedBusId.toStdString() + "/" +
             selectedBusName.toStdString() +
             ", base=" + std::to_string(selectedBusVoltageBase) +
             ", phase peak=" + std::to_string(waveformMeasuredPhasePeak) + "/" +
             std::to_string(waveformExpectedPhasePeak) +
             ", samples=" + std::to_string(waveformCycleSamples) + ")" +
             ", readable names=" + (signalNamesReadable ? "valid" : "invalid") +
             ", imported equipment names=" +
             (importedEquipmentNameVisible ? "mapped" : "not mapped") +
             ", CIM load names=" +
             (importedLoadNameVisible ? "mapped" : "not mapped") +
             ", mapped generator dynamics=" +
             (allGeneratorDynamicsMapped ? "complete" : "incomplete") +
             ", dynamics status=" +
             (generatorDynamicsStatusReported ? "consistent" : "inconsistent") +
             ", signal=" + waveformName.toStdString() +
             ", range=" + std::to_string(waveformMinimum) + ".." +
             std::to_string(waveformMaximum) +
             ", zero crossings=" + std::to_string(waveformZeroCrossings) +
             ", extrema=" + std::to_string(waveformExtrema) +
             ", current candidates=" +
             currentSignalCandidates.join(QStringLiteral("; ")).toStdString() +
             ".")
                .c_str());

      QTemporaryDir projectDirectory;
      if (!projectDirectory.isValid())
        throw std::runtime_error(
            "Could not create a temporary directory for the .sim round-trip.");
      const QUrl projectUrl = QUrl::fromLocalFile(
          projectDirectory.filePath(QStringLiteral("imported-network.sim")));
      if (!controller.saveCase(projectUrl))
        throw std::runtime_error(
            "Could not save the imported network as .sim.");
      const QString restoredResultsPath = projectDirectory.filePath(
          QStringLiteral("restarted-process-results.json"));
      QProcess restartedApplication;
      QProcessEnvironment childEnvironment =
          QProcessEnvironment::systemEnvironment();
      childEnvironment.insert(QStringLiteral("QT_QPA_PLATFORM"),
                              QStringLiteral("offscreen"));
      restartedApplication.setProcessEnvironment(childEnvironment);
      restartedApplication.start(QCoreApplication::applicationFilePath(),
                                 {QStringLiteral("--verify-sim-rerun"),
                                  projectUrl.toLocalFile(),
                                  restoredResultsPath});
      if (!restartedApplication.waitForStarted(30000) ||
          !restartedApplication.waitForFinished(150000) ||
          restartedApplication.exitStatus() != QProcess::NormalExit ||
          restartedApplication.exitCode() != 0)
        throw std::runtime_error(
            ("The fresh application process could not restore/rerun the .sim "
             "project: " +
             QString::fromLocal8Bit(
                 restartedApplication.readAllStandardOutput() +
                 restartedApplication.readAllStandardError())
                 .toStdString())
                .c_str());
      QFile restoredResultsFile(restoredResultsPath);
      if (!restoredResultsFile.open(QIODevice::ReadOnly))
        throw std::runtime_error(
            "The restarted application did not write simulation results.");
      QJsonParseError restoredResultsError{};
      const QJsonDocument restoredResultsDocument = QJsonDocument::fromJson(
          restoredResultsFile.readAll(), &restoredResultsError);
      if (restoredResultsError.error != QJsonParseError::NoError ||
          !restoredResultsDocument.isObject())
        throw std::runtime_error(
            "The restarted application wrote invalid simulation results.");
      const QVariantMap restoredResult =
          restoredResultsDocument.object().toVariantMap();
      QString mismatchDetails;
      const auto numericListsMatch =
          [&mismatchDetails](const QVariantList &left,
                             const QVariantList &right) {
            if (left.size() != right.size()) {
              mismatchDetails = QStringLiteral("list sizes differ (%1 vs %2)")
                                    .arg(left.size())
                                    .arg(right.size());
              return false;
            }
            for (qsizetype i = 0; i < left.size(); ++i) {
              const double a = left.at(i).toDouble();
              const double b = right.at(i).toDouble();
              if (!std::isfinite(a) || !std::isfinite(b) ||
                  std::abs(a - b) >
                      1e-10 * std::max({1.0, std::abs(a), std::abs(b)})) {
                mismatchDetails = QStringLiteral("value %1 differs (%2 vs %3)")
                                      .arg(i)
                                      .arg(a, 0, 'g', 16)
                                      .arg(b, 0, 'g', 16);
                return false;
              }
            }
            return true;
          };
      bool roundTripMatches = false;
      if (mode == QStringLiteral("PF")) {
        roundTripMatches = numericListsMatch(
            pfVoltages,
            restoredResult.value(QStringLiteral("voltagePu")).toList());
      } else {
        const QVariantList originalTime =
            result.value(QStringLiteral("time")).toList();
        const QVariantList restoredTime =
            restoredResult.value(QStringLiteral("time")).toList();
        const QVariantList restoredSeries =
            restoredResult.value(QStringLiteral("plotSeries")).toList();
        roundTripMatches = numericListsMatch(originalTime, restoredTime) &&
                           series.size() == restoredSeries.size();
        for (qsizetype i = 0; roundTripMatches && i < series.size(); ++i) {
          const QVariantMap original = series.at(i).toMap();
          const QVariantMap restored = restoredSeries.at(i).toMap();
          roundTripMatches =
              original.value(QStringLiteral("name")) ==
                  restored.value(QStringLiteral("name")) &&
              original.value(QStringLiteral("unit")) ==
                  restored.value(QStringLiteral("unit")) &&
              numericListsMatch(
                  original.value(QStringLiteral("times")).toList(),
                  restored.value(QStringLiteral("times")).toList()) &&
              numericListsMatch(
                  original.value(QStringLiteral("values")).toList(),
                  restored.value(QStringLiteral("values")).toList());
        }
      }
      if (!roundTripMatches)
        throw std::runtime_error(
            ("The .sim restore-and-rerun changed simulation measurements: " +
             mismatchDetails)
                .toStdString()
                .c_str());
      QTextStream(stdout) << "CIM " << mode << " import: " << samples
                          << (mode == QStringLiteral("PF") ? " buses, "
                                                           : " samples, ")
                          << series.size() << " plotted signals";
      if (mode == QStringLiteral("EMT"))
        QTextStream(stdout)
            << "; " << waveformName << " spans " << waveformMinimum << ".."
            << waveformMaximum << " with " << waveformZeroCrossings
            << " zero crossings and " << waveformExtrema
            << " local extrema; three-phase AC RMS spread "
            << threePhaseRmsSpread << "; " << currentWaveformName
            << " has three distinct phases with AC RMS spread "
            << threePhaseCurrentRmsSpread << "; phase RMS/base ratio "
            << waveformVoltageBasePu;
      if (checkPfInitializedDynamic)
        QTextStream(stdout)
            << (mode == QStringLiteral("DP")
                    ? "; initial DP phasor magnitude vs PF maximum error "
                    : "; first-cycle EMT phase RMS vs PF maximum error ")
            << maxInitialVoltagePuError << " pu across "
            << checkedInitialVoltagePhases << " bus phases";
      if (checkPfInitializedDynamic)
        QTextStream(stdout)
            << (mode == QStringLiteral("DP")
                    ? "; relative DP phasor angle vs PF maximum error "
                    : "; relative phase-A angle vs PF maximum error ")
            << maxRelativePhaseAngleErrorDeg << " degrees";
      QTextStream(stdout) << "; .sim process restart/rerun matches";
      if (mode != QStringLiteral("PF") && hasImportedGenerators)
        QTextStream(stdout) << (allGeneratorDynamicsMapped
                                    ? "; CGMES generator dynamics mapped"
                                    : "; missing generator dynamics reported");
      if (expectTestDynamics)
        QTextStream(stdout) << "; expected DY values match";
      QTextStream(stdout) << ".\n";
      return EXIT_SUCCESS;
    } catch (const std::exception &error) {
      std::cerr << "CIM simulation verification failed: " << error.what()
                << '\n';
      return EXIT_FAILURE;
    }
  }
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
      const QVariantMap importedLayout = DpsimTopologyLayout{}.renderLayout(
          QStringLiteral("cim-import"), controller.configuration(),
          QStringLiteral("Grid-aware Graphviz"), 1600.0, 900.0);
      if (importedLayout.value(QStringLiteral("positions")).toMap().isEmpty())
        throw std::runtime_error(
            "The imported CIM layout produced no positions.");
      {
        const QVariantMap positions =
            importedLayout.value(QStringLiteral("positions")).toMap();
        const QVariantMap routes =
            importedLayout.value(QStringLiteral("routes")).toMap();
        const double width =
            importedLayout.value(QStringLiteral("canvasWidth")).toDouble();
        const double height =
            importedLayout.value(QStringLiteral("canvasHeight")).toDouble();
        for (auto route = routes.cbegin(); route != routes.cend(); ++route) {
          const QString busId = route.key().section(QLatin1Char('|'), 1);
          const QVariantMap bus =
              positions.value(QStringLiteral("bus:") + busId).toMap();
          const QVariantList points = route.value().toList();
          if (bus.isEmpty() || points.isEmpty())
            throw std::runtime_error(
                "An IEC route is missing its bus or port anchor.");
          const QVariantMap anchor = points.front().toMap();
          const QVariantMap escape =
              points.size() > 1 ? points[1].toMap() : QVariantMap{};
          const double dx = (anchor.value(QStringLiteral("x")).toDouble() -
                             bus.value(QStringLiteral("x")).toDouble()) *
                            width;
          const double dy = (anchor.value(QStringLiteral("y")).toDouble() -
                             bus.value(QStringLiteral("y")).toDouble()) *
                            height;
          const bool verticalBus =
              qRound(bus.value(QStringLiteral("rotationDeg")).toDouble()) %
                  180 !=
              0;
          const bool midpointPort =
              verticalBus
                  ? std::abs(std::abs(dx) - 4.0) < 1e-5 && std::abs(dy) < 1e-5
                  : std::abs(dx) < 1e-5 && std::abs(std::abs(dy) - 4.0) < 1e-5;
          if (!midpointPort)
            throw std::runtime_error(
                "An IEC route misses the midpoint connector on its busbar.");
          const double escapeDx =
              (escape.value(QStringLiteral("x")).toDouble() -
               anchor.value(QStringLiteral("x")).toDouble()) *
              width;
          const double escapeDy =
              (escape.value(QStringLiteral("y")).toDouble() -
               anchor.value(QStringLiteral("y")).toDouble()) *
              height;
          const bool exitsLongEdge =
              verticalBus ? std::abs(escapeDy) < 1e-5 && escapeDx * dx > 1e-5
                          : std::abs(escapeDx) < 1e-5 && escapeDy * dy > 1e-5;
          if (!exitsLongEdge)
            throw std::runtime_error("An IEC route does not leave its busbar "
                                     "through the selected long edge.");
        }
      }
      const QVariantMap repeatedImportedLayout =
          DpsimTopologyLayout{}.renderLayout(
              QStringLiteral("cim-import"), controller.configuration(),
              QStringLiteral("Grid-aware Graphviz"), 1600.0, 900.0);
      for (const QString &field :
           {QStringLiteral("positions"), QStringLiteral("routes"),
            QStringLiteral("canvasWidth"), QStringLiteral("canvasHeight")})
        if (repeatedImportedLayout.value(field) != importedLayout.value(field))
          throw std::runtime_error(("Repeated CIM auto layout changed " +
                                    field.toStdString() +
                                    " for identical input.")
                                       .c_str());
      QCoreApplication::processEvents();
      QVariantMap settledConfiguration = controller.configuration();
      QElapsedTimer configurationQuietTime;
      QElapsedTimer configurationSettleDeadline;
      configurationQuietTime.start();
      configurationSettleDeadline.start();
      QEventLoop configurationSettleLoop;
      QTimer configurationSettleTimer;
      configurationSettleTimer.setInterval(20);
      QObject::connect(
          &configurationSettleTimer, &QTimer::timeout, &configurationSettleLoop,
          [&]() {
            const QVariantMap latest = controller.configuration();
            if (latest != settledConfiguration) {
              settledConfiguration = latest;
              configurationQuietTime.restart();
            }
            const bool layoutReady =
                !controller.layouting() &&
                !latest.value(QStringLiteral("diagramPositions"))
                     .toMap()
                     .isEmpty();
            if ((layoutReady && configurationQuietTime.elapsed() >= 250) ||
                configurationSettleDeadline.elapsed() >= 30000)
              configurationSettleLoop.quit();
          });
      configurationSettleTimer.start();
      configurationSettleLoop.exec();
      configurationSettleTimer.stop();
      if (controller.layouting() ||
          controller.configuration()
              .value(QStringLiteral("diagramPositions"))
              .toMap()
              .isEmpty())
        throw std::runtime_error(
            "The imported CIM Qt canvas did not finish its auto layout.");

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
      const int captureIndex =
          app.arguments().indexOf(QStringLiteral("--capture-cim-canvas"));
      if (captureIndex >= 0) {
        if (captureIndex + 1 >= app.arguments().size())
          throw std::runtime_error(
              "--capture-cim-canvas requires an output image path.");
        auto *window = qobject_cast<QQuickWindow *>(root);
        if (window)
          window->resize(1920, 1080);
        QCoreApplication::processEvents(QEventLoop::AllEvents, 300);
        QMetaObject::invokeMethod(root, "applyCanvasViewFit");
        QElapsedTimer loaderDeadline;
        loaderDeadline.start();
        const qsizetype expectedSymbols = buses.size() + blocks.size();
        bool allOverviewSymbolsReady = expectedSymbols == 0;
        qsizetype overviewSymbolCount = 0;
        qsizetype overviewReadyCount = 0;
        qsizetype overviewLoadingCount = 0;
        qsizetype overviewErrorCount = 0;
        while (loaderDeadline.elapsed() < 10000) {
          QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
          overviewSymbolCount = 0;
          overviewReadyCount = 0;
          overviewLoadingCount = 0;
          overviewErrorCount = 0;
          std::function<void(QQuickItem *)> inspectOverviewImages =
              [&](QQuickItem *parent) {
                for (QQuickItem *item : parent->childItems()) {
                  const QString source =
                      item->property("source").toUrl().toString();
                  if (source.startsWith(
                          QStringLiteral("image://dpsim-symbols/"))) {
                    ++overviewSymbolCount;
                    const int status = item->property("status").toInt();
                    if (status == 1)
                      ++overviewReadyCount;
                    else if (status == 2)
                      ++overviewLoadingCount;
                    else if (status == 3)
                      ++overviewErrorCount;
                  }
                  inspectOverviewImages(item);
                }
              };
          if (auto *window = qobject_cast<QQuickWindow *>(root))
            inspectOverviewImages(window->contentItem());
          if (overviewSymbolCount >= expectedSymbols &&
              overviewReadyCount == overviewSymbolCount) {
            allOverviewSymbolsReady = true;
            break;
          }
          QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
        }
        if (!allOverviewSymbolsReady)
          QTextStream(stderr)
              << "Large-network symbol capture after "
              << loaderDeadline.elapsed() << " ms: " << overviewReadyCount
              << "/" << overviewSymbolCount << " images ready (expected "
              << expectedSymbols << ", loading " << overviewLoadingCount
              << ", errors " << overviewErrorCount << ").\n";
        const QImage capture = window ? window->grabWindow() : QImage{};
        if (capture.isNull() ||
            !capture.save(app.arguments()[captureIndex + 1]))
          throw std::runtime_error(
              "Could not capture the imported CIM canvas window.");
      }
      const bool largeNetworkView = invokeRoot("largeNetworkView").toBool();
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
      const double layoutWidth =
          configuration.value(QStringLiteral("diagramCanvasWidth")).toDouble();
      const double layoutHeight =
          configuration.value(QStringLiteral("diagramCanvasHeight")).toDouble();
      QMap<QString, QVariantMap> positionedBuses;
      QMap<QString, std::array<double, 3>> busAxisEvidence;
      for (const QVariant &value : modelBuses) {
        const QVariantMap bus = value.toMap();
        const QString id = bus.value(QStringLiteral("id")).toString();
        if (!id.isEmpty())
          positionedBuses.insert(id, bus);
      }
      QMap<QString, QVariantMap> orientationComponents;
      const auto collectOrientationComponents = [&orientationComponents](
                                                    const QVariantList &items) {
        for (const QVariant &value : items) {
          QVariantMap item = value.toMap();
          const QVariantList connections =
              item.value(QStringLiteral("connections")).toList();
          if (item.value(QStringLiteral("from")).toString().isEmpty() &&
              connections.size() > 1)
            item.insert(QStringLiteral("from"), connections[0].toString());
          if (item.value(QStringLiteral("to")).toString().isEmpty() &&
              connections.size() > 1)
            item.insert(QStringLiteral("to"), connections[1].toString());
          if (item.value(QStringLiteral("bus")).toString().isEmpty() &&
              connections.size() == 1)
            item.insert(QStringLiteral("bus"), connections.front().toString());
          const QString id = item.value(QStringLiteral("id")).toString();
          if (!id.isEmpty())
            orientationComponents.insert(id, item);
        }
      };
      for (const QString &key :
           {QStringLiteral("baseComponents"), QStringLiteral("emt3Components"),
            QStringLiteral("lines"), QStringLiteral("transformers"),
            QStringLiteral("extraLines"), QStringLiteral("extraTransformers")})
        collectOrientationComponents(configuration.value(key).toList());
      for (const QVariantMap &branch : orientationComponents) {
        const QString kind = branch.value(QStringLiteral("kind")).toString();
        if (!branch.value(QStringLiteral("bus")).toString().isEmpty() ||
            kind == QStringLiteral("load") ||
            kind == QStringLiteral("generator") ||
            kind == QStringLiteral("source"))
          continue;
        const QString fromId = branch.value(QStringLiteral("from")).toString();
        const QString toId = branch.value(QStringLiteral("to")).toString();
        if (!positionedBuses.contains(fromId) ||
            !positionedBuses.contains(toId))
          continue;
        const QVariantMap from = positionedBuses.value(fromId);
        const QVariantMap to = positionedBuses.value(toId);
        const double dx = (to.value(QStringLiteral("x")).toDouble() -
                           from.value(QStringLiteral("x")).toDouble()) *
                          layoutWidth;
        const double dy = (to.value(QStringLiteral("y")).toDouble() -
                           from.value(QStringLiteral("y")).toDouble()) *
                          layoutHeight;
        for (const QString &busId : {fromId, toId}) {
          auto &axis = busAxisEvidence[busId];
          axis[0] += dx * dx;
          axis[1] += dx * dy;
          axis[2] += dy * dy;
        }
      }
      for (auto bus = positionedBuses.cbegin(); bus != positionedBuses.cend();
           ++bus) {
        if (!busAxisEvidence.contains(bus.key()))
          continue;
        const auto axis = busAxisEvidence.value(bus.key());
        const double angle = 0.5 * std::atan2(2.0 * axis[1], axis[0] - axis[2]);
        const bool branchHorizontal =
            std::abs(std::cos(angle)) >= std::abs(std::sin(angle));
        const int expectedRotation = branchHorizontal ? 90 : 0;
        if (std::abs(bus.value().value(QStringLiteral("rotationDeg")).toInt()) %
                180 !=
            expectedRotation)
          throw std::runtime_error(
              ("Busbar orientation mismatch at " + bus.key().toStdString() +
               " (actual=" +
               std::to_string(
                   bus.value().value(QStringLiteral("rotationDeg")).toInt()) +
               ", expected=" + std::to_string(expectedRotation) + ", xx=" +
               std::to_string(axis[0]) + ", xy=" + std::to_string(axis[1]) +
               ", yy=" + std::to_string(axis[2]) + ")."));
      }
      if (!generators.isEmpty()) {
        const QString generatorId =
            generators.first().toMap().value(QStringLiteral("id")).toString();
        for (const QString &dynamicMode :
             {QStringLiteral("DP"), QStringLiteral("EMT")}) {
          controller.setMode(dynamicMode);
          QVariant targetsValue;
          if (!QMetaObject::invokeMethod(
                  root, "eventTargets", Q_RETURN_ARG(QVariant, targetsValue),
                  Q_ARG(QVariant, QVariant(QStringLiteral("setpoint")))))
            throw std::runtime_error(
                "Could not query imported CIM event targets.");
          const QVariantList targets = targetsValue.toList();
          const bool generatorAvailable = std::any_of(
              targets.cbegin(), targets.cend(),
              [&generatorId](const QVariant &targetValue) {
                const QVariantMap target = targetValue.toMap();
                return target.value(QStringLiteral("id")) == generatorId &&
                       target.value(QStringLiteral("kind")) ==
                           QStringLiteral("generator");
              });
          if (!generatorAvailable)
            throw std::runtime_error(
                ("Imported CIM " + dynamicMode.toStdString() +
                 " event menu does not expose its SSN synchronous generator.")
                    .c_str());
        }
        controller.setMode(QStringLiteral("PF"));
      }
      if (modelBuses.size() > 40 && !largeNetworkView)
        throw std::runtime_error(
            "The imported CIM network did not activate the large-network "
            "canvas above 40 buses.");
      const qsizetype slackSource =
          configuration.value(QStringLiteral("sourceBus")).toString().isEmpty()
              ? 0
              : 1;
      const qsizetype expectedBlocks = lines.size() + transformers.size() +
                                       loads.size() + generators.size() +
                                       slackSource;
      if (!canvas ||
          (largeNetworkView &&
           (canvas->property("overviewBusCount").toInt() != modelBuses.size() ||
            canvas->property("overviewComponentCount").toInt() !=
                expectedBlocks)) ||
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
      const QList<QPair<QString, bool>> expectedArtwork{
          {QStringLiteral("line"), !lines.isEmpty()},
          {QStringLiteral("transformer"), !transformers.isEmpty()},
          {QStringLiteral("load"), !loads.isEmpty()},
          {QStringLiteral("generator"), !generators.isEmpty()}};
      for (const auto &[requiredArtwork, required] : expectedArtwork)
        if (required && artworkCounts.value(requiredArtwork) == 0)
          throw std::runtime_error(("The imported CIM canvas is missing " +
                                    requiredArtwork.toStdString() + " artwork.")
                                       .c_str());

      if (root->findChild<QObject *>(QStringLiteral("parameterTableDock")))
        throw std::runtime_error(
            "The parameter overview window was created during app startup.");
      root->setProperty("parameterTableExpanded", true);
      root->setProperty("parameterTableTabIndex", 0);
      QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
      auto *overviewWindow = qobject_cast<QQuickWindow *>(
          root->findChild<QObject *>(QStringLiteral("parameterTableDock")));
      const QVariantList parameterRows =
          invokeRoot("allParameterTableRows").toList();
      const QStringList overviewCategories{
          QStringLiteral("Buses"),      QStringLiteral("Transformers"),
          QStringLiteral("Lines"),      QStringLiteral("Loads"),
          QStringLiteral("Generators"), QStringLiteral("Converters"),
          QStringLiteral("Switches"),   QStringLiteral("Other")};
      QMap<QString, qsizetype> parameterCategoryCounts;
      bool readableParameterNames = !parameterRows.isEmpty();
      bool readableConnections = true;
      bool parameterUnitsPresent = true;
      QVariantMap firstNamedRow;
      QVariantMap firstEditableParameter;
      for (const QVariant &rowValue : parameterRows) {
        const QVariantMap row = rowValue.toMap();
        const QString name = row.value(QStringLiteral("name")).toString();
        const QString id = row.value(QStringLiteral("id")).toString();
        const int categoryIndex = row.value(QStringLiteral("category")).toInt();
        const QString category = overviewCategories.value(categoryIndex);
        const QString connected =
            row.value(QStringLiteral("connected")).toString();
        readableParameterNames =
            readableParameterNames && !name.trimmed().isEmpty() &&
            !QRegularExpression(QStringLiteral("^[0-9a-f-]{30,}$"),
                                QRegularExpression::CaseInsensitiveOption)
                 .match(name)
                 .hasMatch();
        readableConnections =
            readableConnections &&
            !QRegularExpression(QStringLiteral("^[0-9a-f-]{30,}$"),
                                QRegularExpression::CaseInsensitiveOption)
                 .match(connected)
                 .hasMatch();
        if (firstNamedRow.isEmpty() && !id.isEmpty() && !name.isEmpty())
          firstNamedRow = row;
        parameterCategoryCounts[category]++;
        const QVariantList editable =
            row.value(QStringLiteral("editable")).toList();
        for (const QVariant &parameterValue : editable) {
          const QVariantMap parameter = parameterValue.toMap();
          const QString label =
              parameter.value(QStringLiteral("label")).toString();
          parameterUnitsPresent =
              parameterUnitsPresent && !label.trimmed().isEmpty();
          if (firstEditableParameter.isEmpty() && !label.isEmpty()) {
            firstEditableParameter = parameter;
            firstEditableParameter.insert(QStringLiteral("id"), id);
            firstEditableParameter.insert(QStringLiteral("category"), category);
          }
        }
      }
      const bool parameterOverviewWindowReady =
          overviewWindow &&
          overviewWindow != qobject_cast<QQuickWindow *>(root) &&
          overviewWindow->isVisible() &&
          overviewWindow->visibility() == QWindow::Maximized &&
          overviewWindow->width() >= 600 && overviewWindow->height() >= 500 &&
          parameterCategoryCounts.value(QStringLiteral("Buses")) ==
              modelBuses.size() &&
          parameterCategoryCounts.value(QStringLiteral("Lines")) ==
              lines.size() &&
          parameterCategoryCounts.value(QStringLiteral("Transformers")) ==
              transformers.size() &&
          parameterCategoryCounts.value(QStringLiteral("Loads")) ==
              loads.size() &&
          parameterCategoryCounts.value(QStringLiteral("Generators")) ==
              generators.size() &&
          readableParameterNames && readableConnections &&
          parameterUnitsPresent;
      bool fullNameTooltip = false;
      bool fullParameterTooltip = false;
      QQuickItem *valueEditor = nullptr;
      QQuickItem *columnLabel = nullptr;
      if (overviewWindow && !firstNamedRow.isEmpty()) {
        const QString rowId =
            firstNamedRow.value(QStringLiteral("id")).toString();
        const QString name =
            firstNamedRow.value(QStringLiteral("name")).toString();
        QQuickItem *nameEditor =
            findVisualItem(overviewWindow->contentItem(),
                           QStringLiteral("parameterTableName_%1").arg(rowId));
        if (nameEditor) {
          fullNameTooltip =
              nameEditor->property("fullNameTooltipText").toString() == name;
        }
      }
      if (overviewWindow && !firstEditableParameter.isEmpty()) {
        const QString category =
            firstEditableParameter.value(QStringLiteral("category")).toString();
        const int tabIndex = overviewCategories.indexOf(category);
        root->setProperty("parameterTableTabIndex", tabIndex);
        const QString rowId =
            firstEditableParameter.value(QStringLiteral("id")).toString();
        // The parameter table uses a virtualized list, so filter to the row
        // under test before inspecting its editor and exact-value tooltip.
        root->setProperty("parameterTableSearch", rowId);
        QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
        const QString key =
            firstEditableParameter.value(QStringLiteral("key")).toString();
        valueEditor = findVisualItem(
            overviewWindow->contentItem(),
            QStringLiteral("parameterTableValue_%1_%2").arg(rowId, key));
        columnLabel = findVisualItem(
            overviewWindow->contentItem(),
            QStringLiteral("parameterTableColumnLabel_%1").arg(key));
        if (valueEditor && columnLabel) {
          const QString tooltipText =
              valueEditor->property("fullValueTooltipText").toString();
          fullParameterTooltip =
              tooltipText.startsWith(columnLabel->property("text").toString() +
                                     QStringLiteral(": ")) &&
              tooltipText.contains(QStringLiteral("[exact: ")) &&
              tooltipText.endsWith(QLatin1Char(']'));
        }
      }
      if (!parameterOverviewWindowReady || !fullNameTooltip ||
          !fullParameterTooltip)
        throw std::runtime_error(
            QStringLiteral("CIM Parameter Overview readability failed "
                           "(window/categories/names/connections/units=%1, "
                           "full-name tooltip=%2, value+unit tooltip=%3).")
                .arg(parameterOverviewWindowReady)
                .arg(fullNameTooltip)
                .arg(fullParameterTooltip)
                .toStdString());
      root->setProperty("parameterTableExpanded", false);
      QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
      if (root->findChild<QObject *>(QStringLiteral("parameterTableDock")))
        throw std::runtime_error(
            "The parameter overview window remained after it was closed.");

      QEventLoop runLoop;
      QObject::connect(&controller, &GuiController::runningChanged, &runLoop,
                       [&controller, &runLoop]() {
                         if (!controller.running())
                           runLoop.quit();
                       });
      QObject::connect(&controller, &GuiController::resultsChanged, &runLoop,
                       &QEventLoop::quit);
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
        throw std::runtime_error(
            controller.errorDetails().isEmpty()
                ? QStringLiteral(
                      "The imported CIM canvas did not produce one finite PF "
                      "voltage per bus (received %1/%2; status: %3; running: "
                      "%4; error title: %5).")
                      .arg(voltagePu.size())
                      .arg(buses.size())
                      .arg(controller.status(),
                           controller.running() ? QStringLiteral("true")
                                                : QStringLiteral("false"),
                           controller.errorTitle())
                      .toStdString()
                : controller.errorDetails().toStdString());
      QTextStream(stdout) << "Real CIM canvas: " << buses.size() << " buses, "
                          << blocks.size() << " equipment blocks, "
                          << mappedGenerators
                          << " generator symbols; PF produced "
                          << voltagePu.size() << " finite bus voltages; layout "
                          << layoutWidth << " x " << layoutHeight
                          << " logical units.\n";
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
  if (app.arguments().contains(QStringLiteral("--verify-symbol-assets"))) {
    QObject *root = engine.rootObjects().first();
    auto *symbolVerificationWindow = qobject_cast<QQuickWindow *>(root);
    if (symbolVerificationWindow) {
      symbolVerificationWindow->setVisibility(QWindow::Windowed);
      symbolVerificationWindow->resize(1440, 900);
      symbolVerificationWindow->show();
      QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    }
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
    if (!QMetaObject::invokeMethod(root, "fitCanvasView"))
      throw std::runtime_error("Could not fit the large-network canvas view.");
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    QTest::qWait(200);
    auto *viewport =
        root->findChild<QObject *>(QStringLiteral("canvasViewport"));
    const double contentWidth =
        viewport ? viewport->property("contentWidth").toDouble() : 0.0;
    const double contentHeight =
        viewport ? viewport->property("contentHeight").toDouble() : 0.0;
    const double viewportWidth =
        viewport ? viewport->property("width").toDouble() : 0.0;
    const double viewportHeight =
        viewport ? viewport->property("height").toDouble() : 0.0;
    const double contentX =
        viewport ? viewport->property("contentX").toDouble() : 0.0;
    const double contentY =
        viewport ? viewport->property("contentY").toDouble() : 0.0;
    const double expectedContentX =
        std::max(0.0, (contentWidth - viewportWidth) / 2.0);
    const double expectedContentY =
        std::max(0.0, (contentHeight - viewportHeight) / 2.0);
    if (!viewport || contentWidth <= 0.0 || contentHeight <= 0.0 ||
        std::abs(contentX - expectedContentX) > 2.0 ||
        std::abs(contentY - expectedContentY) > 2.0)
      throw std::runtime_error(
          QStringLiteral("Large-network auto-fit must center the canvas in "
                         "the visible viewport (content %1x%2, viewport "
                         "%3x%4, position %5x%6, expected %7x%8).")
              .arg(contentWidth)
              .arg(contentHeight)
              .arg(viewportWidth)
              .arg(viewportHeight)
              .arg(contentX)
              .arg(contentY)
              .arg(expectedContentX)
              .arg(expectedContentY)
              .toStdString());
#ifdef DPSIM_GUI_ENABLE_QML_TESTS
    auto *networkCanvas = findVisualItem(
        symbolVerificationWindow ? symbolVerificationWindow->contentItem()
                                : nullptr,
        QStringLiteral("networkCanvas"));
    if (!networkCanvas)
      throw std::runtime_error("The live canvas item is missing.");
    int zoomSteps = 0;
    while (networkCanvas->property("scaleFactor").toDouble() < 0.08 &&
           zoomSteps < 12) {
      if (!QMetaObject::invokeMethod(root, "zoomCanvas",
                                     Q_ARG(QVariant, QVariant(1.2))))
        throw std::runtime_error("Could not zoom into the symbol canvas.");
      QCoreApplication::processEvents(QEventLoop::AllEvents, 25);
      ++zoomSteps;
    }
    QTest::qWait(350);
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    if (networkCanvas->property("scaleFactor").toDouble() < 0.08)
      throw std::runtime_error(
          "Could not reach the canvas detail level that activates SVG tiles.");
    // Inspect the actual QML Image instances used by the visible canvas, not
    // only direct SVG-provider output. This catches broken image URLs and tint
    // queries that would otherwise make the canvas show black dashes or blanks.
    int qmlSymbolImages = 0;
    int qmlSymbolImageErrors = 0;
    int qmlOrientedAssetImages = 0;
    QStringList qmlSymbolImageErrorDetails;
    auto *window = symbolVerificationWindow;
    std::function<void(QQuickItem *)> inspectVisualTree;
    inspectVisualTree = [&](QQuickItem *item) {
      if (!item)
        return;
      const QString source = item->property("source").toUrl().toString();
      if (source.startsWith(QStringLiteral("image://dpsim-symbols/"))) {
        ++qmlSymbolImages;
        if (source.contains(QStringLiteral("/iec_")))
          ++qmlOrientedAssetImages;
        const int imageStatus = item->property("status").toInt();
        const bool hasTint = source.contains(QStringLiteral("?tint=%23"));
        if (imageStatus != 1 || !hasTint) {
          ++qmlSymbolImageErrors;
          qmlSymbolImageErrorDetails.push_back(
              QStringLiteral("%1 [status %2, tint %3]")
                  .arg(source)
                  .arg(imageStatus)
                  .arg(hasTint ? QStringLiteral("yes") : QStringLiteral("no")));
        }
      }
      for (QQuickItem *child : item->childItems())
        inspectVisualTree(child);
    };
    inspectVisualTree(window ? window->contentItem() : nullptr);
    // IEEE 39 renders 22 component SVG instances in the live canvas. Keep a
    // floor that catches a mostly blank canvas without tying the check to an
    // inflated count that is unrelated to the actual topology.
    if (qmlSymbolImages < 20 || qmlSymbolImageErrors != 0 ||
        qmlOrientedAssetImages < 10)
      throw std::runtime_error(
          QStringLiteral(
              "Live canvas QML loaded %1 SVG images (%3 supplied variants) "
              "with %2 missing, untinted, or failed images: %4")
              .arg(qmlSymbolImages)
              .arg(qmlSymbolImageErrors)
              .arg(qmlOrientedAssetImages)
              .arg(qmlSymbolImageErrorDetails.join(QStringLiteral("; ")))
              .toStdString());
    const QImage canvasCapture = window ? window->grabWindow() : QImage{};
    if (!window || canvasCapture.isNull() ||
        !canvasCapture.save(
            QDir(QDir::tempPath())
                .filePath(QStringLiteral("dpsim-symbol-verification.png"))))
      throw std::runtime_error(
          "Could not capture the live QML canvas for symbol inspection.");
    QTextStream(stdout) << "Live QML rendered " << qmlSymbolImages
                        << " tinted SVG images, including "
                        << qmlOrientedAssetImages
                        << " supplied variants; canvas capture saved for "
                           "visual inspection.\n";
#endif
    // Also exercise the regular (non-overview) canvas where the legacy card
    // remains in the QML tree for the non-IEC symbol style. IEC mode must hide
    // that card so only the IEC artwork and its ports remain visible.
    controller.setTemplateId(QStringLiteral("ieee9-pf"));
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    waitForLayout();
    QVariant componentBlocksValue;
    if (!QMetaObject::invokeMethod(
            root, "componentBlocks",
            Q_RETURN_ARG(QVariant, componentBlocksValue)))
      throw std::runtime_error("Could not inspect the regular IEC canvas.");
    const QVariantList componentBlocks = componentBlocksValue.toList();
    if (componentBlocks.isEmpty())
      throw std::runtime_error("The regular IEC canvas has no components.");
    const QString firstComponentId =
        componentBlocks.first().toMap().value(QStringLiteral("id")).toString();
    const QQuickItem *legacyComponentCard = findVisualItem(
        symbolVerificationWindow->contentItem(),
        QStringLiteral("legacyComponentCard-") + firstComponentId);
    if (!legacyComponentCard || legacyComponentCard->isVisible())
      throw std::runtime_error(
          "Legacy component rectangles must be hidden in IEC mode.");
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
      const QString dpSsnModel =
          descriptor.value(QStringLiteral("dpSsnModel")).toString();
      const QString emtSsnModel =
          descriptor.value(QStringLiteral("emtSsnModel")).toString();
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
      if ((normalizedKind == QStringLiteral("ssn-capacitor") &&
           dpSsnModel != QStringLiteral("DP::Ph3::SSN::Capacitor")) ||
          (normalizedKind == QStringLiteral("ssn-inductor") &&
           dpSsnModel != QStringLiteral("DP::Ph3::SSN::Inductor")) ||
          (normalizedKind == QStringLiteral("ssn-impedance-load") &&
           (dpSsnModel != QStringLiteral("DP::Ph3::SSN::ImpedanceLoad") ||
            emtSsnModel != QStringLiteral("EMT::Ph3::SSN::ImpedanceLoad"))) ||
          (normalizedKind == QStringLiteral("ssn-gfm") &&
           (dpSsnModel != QStringLiteral("DP::Ph3::SSN::GridFormingInverter") ||
            emtSsnModel != QStringLiteral("EMT::Ph3::SSN_GFM"))) ||
          (normalizedKind == QStringLiteral("vsi-state-space") &&
           (dpSsnModel !=
                QStringLiteral("DP::Ph3::AvVoltSourceInverterStateSpace") ||
            emtSsnModel !=
                QStringLiteral("EMT::Ph3::AvVoltSourceInverterStateSpace"))) ||
          (normalizedKind == QStringLiteral("ssn-induction-motor") &&
           (dpSsnModel != QStringLiteral("DP::Ph3::SSN::InductionMotor") ||
            emtSsnModel != QStringLiteral("EMT::Ph3::SSN_InductionMotor"))) ||
          (normalizedKind == QStringLiteral("ssn-pi-line") &&
           (dpSsnModel != QStringLiteral("DP::Ph3::SSN::PiLine") ||
            emtSsnModel != QStringLiteral("EMT::Ph3::SSN::PiLine"))) ||
          (normalizedKind == QStringLiteral("ssn-rlc") &&
           (dpSsnModel != QStringLiteral("DP::Ph3::SSN::Full_Serial_RLC") ||
            emtSsnModel != QStringLiteral("EMT::Ph3::SSN::Full_Serial_RLC"))))
        throw std::runtime_error(
            ("The model registry has an incorrect DP/EMT SSN mapping for " +
             kind.toStdString() + ".")
                .c_str());
      QString expectedSymbol;
      if (normalizedKind.contains(QStringLiteral("motor")))
        expectedSymbol = QStringLiteral("motor");
      else if (group == QStringLiteral("Sources"))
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
    const QStringList orientedAssets{QStringLiteral("ac_source_horizontal"),
                                     QStringLiteral("ac_source_vertical"),
                                     QStringLiteral("busbar_horizontal"),
                                     QStringLiteral("busbar_vertical"),
                                     QStringLiteral("capacitor_horizontal"),
                                     QStringLiteral("capacitor_vertical"),
                                     QStringLiteral("converter_horizontal"),
                                     QStringLiteral("converter_vertical"),
                                     QStringLiteral("generator_horizontal"),
                                     QStringLiteral("generator_vertical"),
                                     QStringLiteral("inductor_horizontal"),
                                     QStringLiteral("inductor_vertical"),
                                     QStringLiteral("load_horizontal"),
                                     QStringLiteral("load_vertical"),
                                     QStringLiteral("pi_line_horizontal"),
                                     QStringLiteral("pi_line_vertical"),
                                     QStringLiteral("resistor_horizontal"),
                                     QStringLiteral("resistor_vertical"),
                                     QStringLiteral("transformer_horizontal"),
                                     QStringLiteral("transformer_vertical")};
    for (const QString &asset : orientedAssets) {
      const QString assetPath =
          QStringLiteral(":/qt/qml/DPsim/Gui/assets/%1.svg").arg(asset);
      QFile file(assetPath);
      if (!file.open(QIODevice::ReadOnly))
        throw std::runtime_error(
            ("The supplied oriented SVG asset is missing: " +
             asset.toStdString())
                .c_str());
      const QByteArray source = file.readAll();
      const bool piLine = asset.startsWith(QStringLiteral("pi_line_"));
      const bool vertical = asset.endsWith(QStringLiteral("_vertical"));
      const QByteArray expectedWidth =
          piLine
              ? (vertical ? QByteArrayLiteral("20") : QByteArrayLiteral("100"))
              : QByteArrayLiteral("100");
      const QByteArray expectedHeight =
          piLine
              ? (vertical ? QByteArrayLiteral("100") : QByteArrayLiteral("20"))
              : QByteArrayLiteral("100");
      const QByteArray expectedViewBox =
          piLine ? (vertical ? QByteArrayLiteral("viewBox=\"0 0 20 100\"")
                             : QByteArrayLiteral("viewBox=\"0 0 100 20\""))
                 : QByteArrayLiteral("viewBox=\"0 0 100 100\"");
      if (!source.contains(QByteArrayLiteral("width=\"") + expectedWidth +
                           QByteArrayLiteral("\"")) ||
          !source.contains(QByteArrayLiteral("height=\"") + expectedHeight +
                           QByteArrayLiteral("\"")) ||
          !source.contains(expectedViewBox))
        throw std::runtime_error(
            ("The " + asset.toStdString() +
             " SVG must retain its supplied orientation-specific viewBox.")
                .c_str());
      const QImage tinted = tintedSymbols.requestImage(
          QStringLiteral("iec_") + asset + QStringLiteral("?tint=%23087e70"),
          nullptr, QSize(100, 100));
      if (tinted.isNull())
        throw std::runtime_error(("Qt could not render/tint the supplied " +
                                  asset.toStdString() + " SVG.")
                                     .c_str());
      bool containsRequestedColor = false;
      for (int y = 0; y < tinted.height() && !containsRequestedColor; ++y)
        for (int x = 0; x < tinted.width(); ++x) {
          const QColor pixel = tinted.pixelColor(x, y);
          if (pixel.alpha() > 180 &&
              pixel == QColor(QStringLiteral("#087e70"))) {
            containsRequestedColor = true;
            break;
          }
        }
      if (!containsRequestedColor)
        throw std::runtime_error(
            ("The " + asset.toStdString() +
             " SVG did not receive the requested theme tint.")
                .c_str());
    }
    // Loads intentionally reuse the IEC resistor glyph; the remaining assets
    // must still keep distinct shapes to catch an accidental all-line mapping.
    if (distinctArtwork.size() < svgAssets.size() - 2)
      throw std::runtime_error(
          "Canvas SVG assets render as too few distinct shapes; component "
          "artwork may have collapsed to a generic line.");
    QTextStream(stdout)
        << "All " << svgAssets.size() << " legacy SVGs plus "
        << orientedAssets.size()
        << " supplied oriented assets render with requested tint; "
        << distinctArtwork.size()
        << " legacy shapes remain distinct (load/resistor share IEC "
           "artwork).\n";
    QTextStream(stdout) << "PiLine, passive, source, generator, transformer, "
                           "load, and converter "
                           "kinds map to their own SVG assets: passed\n";
    return EXIT_SUCCESS;
  }
  if (app.arguments().contains(
          QStringLiteral("--verify-inprocess-emt-canvas"))) {
    const auto runCase = [](const QString &sourceKind, const QString &loadKind,
                            bool withLoadStep,
                            const QVariantMap &loggingOptions = {},
                            const QString &mode = QStringLiteral("EMT")) {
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
      if (!loggingOptions.isEmpty())
        config.insert(QStringLiteral("guiLoggingOptions"), loggingOptions);
      if (withLoadStep)
        config.insert(
            QStringLiteral("events"),
            QVariantList{QVariantMap{
                {QStringLiteral("type"), QStringLiteral("load-step")},
                {QStringLiteral("target"), QStringLiteral("load_1")},
                {QStringLiteral("parameter"), QStringLiteral("activePowerW")},
                {QStringLiteral("timeSeconds"), 0.01},
                {QStringLiteral("value"), 50e3}}});
      if (mode == QStringLiteral("PF") || mode == QStringLiteral("DP"))
        config.insert(
            QStringLiteral("_canvasNetworkConfiguration"),
            DpsimEmt3CaseGenerator::toNetworkConfiguration(config));
      return DpsimSimulationAdapter{}.run(
          mode, QStringLiteral("emt3-canvas"), config,
          std::make_shared<std::atomic_bool>(false));
    };
    try {
      const QVariantMap networkSourceResult =
          runCase(QStringLiteral("network-injection"),
                  QStringLiteral("pq-load"), false);
      const QVariantMap pqStepResult = runCase(
          QStringLiteral("network-injection"), QStringLiteral("pq-load"), true);
      const QVariantMap rxStepResult = runCase(
          QStringLiteral("network-injection"), QStringLiteral("rx-load"), true);
      const QVariantMap noOptionalLoggingResult = runCase(
          QStringLiteral("network-injection"), QStringLiteral("pq-load"), false,
          {{QStringLiteral("busVoltages"), false},
           {QStringLiteral("componentCurrents"), false},
           {QStringLiteral("power"), false},
           {QStringLiteral("deviceState"), false},
           {QStringLiteral("controllerStates"), false},
           {QStringLiteral("voltageRms"), false},
           {QStringLiteral("voltagePhases"), false},
           {QStringLiteral("currentRms"), false},
           {QStringLiteral("currentPhases"), false}});
      const QVariantMap rmsOnlyResult = runCase(
          QStringLiteral("network-injection"), QStringLiteral("pq-load"), false,
          {{QStringLiteral("busVoltages"), true},
           {QStringLiteral("componentCurrents"), true},
           {QStringLiteral("power"), false},
           {QStringLiteral("deviceState"), false},
           {QStringLiteral("controllerStates"), false},
           {QStringLiteral("voltageRms"), true},
           {QStringLiteral("voltagePhases"), false},
           {QStringLiteral("currentRms"), true},
           {QStringLiteral("currentPhases"), false}});
      const QVariantMap phaseOnlyResult = runCase(
          QStringLiteral("network-injection"), QStringLiteral("pq-load"), false,
          {{QStringLiteral("busVoltages"), true},
           {QStringLiteral("componentCurrents"), true},
           {QStringLiteral("power"), false},
           {QStringLiteral("deviceState"), false},
           {QStringLiteral("controllerStates"), false},
           {QStringLiteral("voltageRms"), false},
           {QStringLiteral("voltagePhases"), true},
           {QStringLiteral("currentRms"), false},
           {QStringLiteral("currentPhases"), true}});
      const QVariantMap dpPhasesOnResult = runCase(
          QStringLiteral("network-injection"), QStringLiteral("pq-load"), false,
          {{QStringLiteral("busVoltages"), true},
           {QStringLiteral("componentCurrents"), true},
           {QStringLiteral("power"), false},
           {QStringLiteral("deviceState"), false},
           {QStringLiteral("controllerStates"), false},
           {QStringLiteral("voltageRms"), false},
           {QStringLiteral("voltagePhases"), true},
           {QStringLiteral("currentRms"), false},
           {QStringLiteral("currentPhases"), true}},
          QStringLiteral("DP"));
      const QVariantMap dpPhasesOffResult = runCase(
          QStringLiteral("network-injection"), QStringLiteral("pq-load"), false,
          {{QStringLiteral("busVoltages"), true},
           {QStringLiteral("componentCurrents"), true},
           {QStringLiteral("power"), false},
           {QStringLiteral("deviceState"), false},
           {QStringLiteral("controllerStates"), false},
           {QStringLiteral("voltageRms"), false},
           {QStringLiteral("voltagePhases"), false},
           {QStringLiteral("currentRms"), false},
           {QStringLiteral("currentPhases"), false}},
          QStringLiteral("DP"));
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
      const auto hasPowerFlowInitialization = [](const QVariantMap &result) {
        const QVariantMap pf =
            result.value(QStringLiteral("powerFlowInitialization")).toMap();
        const QVariantList labels = pf.value(QStringLiteral("labels")).toList();
        const QVariantList voltage =
            pf.value(QStringLiteral("voltagePu")).toList();
        const QVariantList active =
            pf.value(QStringLiteral("activePowerMw")).toList();
        const QVariantList reactive =
            pf.value(QStringLiteral("reactivePowerMvar")).toList();
        return labels.size() == 2 && voltage.size() == labels.size() &&
               active.size() == labels.size() &&
               reactive.size() == labels.size() &&
               std::all_of(voltage.cbegin(), voltage.cend(),
                           [](const QVariant &value) {
                             return std::isfinite(value.toDouble());
                           }) &&
               std::all_of(active.cbegin(), active.cend(),
                           [](const QVariant &value) {
                             return std::isfinite(value.toDouble());
                           }) &&
               std::all_of(reactive.cbegin(), reactive.cend(),
                           [](const QVariant &value) {
                             return std::isfinite(value.toDouble());
                           });
      };
      for (const QVariantMap *result :
           {&networkSourceResult, &pqStepResult, &rxStepResult})
        if (samples(*result) < 300 || !hasLoggedSamples(*result) ||
            !hasPowerFlowInitialization(*result))
          throw std::runtime_error(
              "An installed-runner EMT case did not produce time-series data "
              "and finite PF initialization P/Q/V values.");

      const QVariantList reducedLoggingSeries =
          noOptionalLoggingResult.value(QStringLiteral("plotSeries")).toList();
      QStringList reducedLoggingNames;
      for (const QVariant &entry : reducedLoggingSeries)
        reducedLoggingNames.push_back(
            entry.toMap().value(QStringLiteral("name")).toString());
      bool unexpectedDisabledSignal = false;
      for (const QString &name : reducedLoggingNames)
        unexpectedDisabledSignal =
            unexpectedDisabledSignal ||
            name.startsWith(QStringLiteral("Voltage at ")) ||
            name.startsWith(QStringLiteral("Current in ")) ||
            name.startsWith(QStringLiteral("Current through "));
      if (unexpectedDisabledSignal)
        throw std::runtime_error(
            "Disabling bus-voltage and component-current logging still "
            "exposed those signals: " +
            reducedLoggingNames.join(QStringLiteral(", ")).toStdString());
      if (!reducedLoggingSeries.isEmpty() ||
          !noOptionalLoggingResult.value(QStringLiteral("voltage")).toList().isEmpty() ||
          !noOptionalLoggingResult.value(QStringLiteral("current")).toList().isEmpty() ||
          !noOptionalLoggingResult.value(QStringLiteral("activePower")).toList().isEmpty() ||
          !noOptionalLoggingResult.value(QStringLiteral("frequency")).toList().isEmpty())
        throw std::runtime_error(
            "Disabling every logging option still produced optional signal data.");
      QTextStream(stdout) << "Disabled EMT voltage/current logging removes "
                             "those signals: passed\n";
      const auto countNamed = [](const QVariantMap &result,
                                 const QString &prefix) {
        const QVariantList series =
            result.value(QStringLiteral("plotSeries")).toList();
        return std::count_if(
            series.cbegin(), series.cend(),
            [&prefix](const QVariant &entry) {
              return entry.toMap().value(QStringLiteral("name")).toString()
                  .startsWith(prefix);
            });
      };
      const auto containsPhase = [](const QVariantMap &result) {
        const QVariantList series =
            result.value(QStringLiteral("plotSeries")).toList();
        return std::any_of(
            series.cbegin(), series.cend(),
            [](const QVariant &entry) {
              const QString name =
                  entry.toMap().value(QStringLiteral("name")).toString();
              return !name.startsWith(QStringLiteral("Voltage RMS ")) &&
                     !name.startsWith(QStringLiteral("Current RMS ")) &&
                     name.contains(QStringLiteral(" · phase "));
            });
      };
      const auto seriesNames = [](const QVariantMap &result) {
        QStringList names;
        for (const QVariant &entry :
             result.value(QStringLiteral("plotSeries")).toList())
          names.push_back(
              entry.toMap().value(QStringLiteral("name")).toString());
        return names;
      };
      if (countNamed(rmsOnlyResult, QStringLiteral("Voltage RMS ")) == 0 ||
          countNamed(rmsOnlyResult, QStringLiteral("Current RMS ")) == 0 ||
          containsPhase(rmsOnlyResult) ||
          countNamed(phaseOnlyResult, QStringLiteral("Voltage RMS ")) != 0 ||
          countNamed(phaseOnlyResult, QStringLiteral("Current RMS ")) != 0 ||
          !containsPhase(phaseOnlyResult))
        throw std::runtime_error(
            QStringLiteral(
                "EMT RMS-only and phase-only logging settings were not honored "
                "(RMS: %1; phases: %2).")
                .arg(seriesNames(rmsOnlyResult).join(QStringLiteral(", ")),
                     seriesNames(phaseOnlyResult)
                         .join(QStringLiteral(", ")))
                .toStdString());
      if (!containsPhase(dpPhasesOnResult) ||
          containsPhase(dpPhasesOffResult))
        throw std::runtime_error(
            QStringLiteral(
                "DP complex phase logging settings were not honored (on: %1; "
                "off: %2).")
                .arg(seriesNames(dpPhasesOnResult)
                         .join(QStringLiteral(", ")),
                     seriesNames(dpPhasesOffResult)
                         .join(QStringLiteral(", ")))
                .toStdString());
      QTextStream(stdout)
          << "EMT all-off, RMS-only, phase-only and DP complex-phase logging "
             "combinations: passed\n";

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

      const QString buildTreeGuiExecutable =
          QDir(QStringLiteral(DPSIM_GUI_BUILD_DIR))
              .filePath(QStringLiteral("gui/dpsim-gui"));
      const bool runningFromBuildTree =
          QFileInfo(QCoreApplication::applicationFilePath())
              .canonicalFilePath() ==
          QFileInfo(buildTreeGuiExecutable).canonicalFilePath();
      if (runningFromBuildTree) {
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
        const QVariantMap generatedProgressResult =
            generatedController.results();
        const QStringList generatedActivity = generatedController.logs();
        if (generatedProgressUpdates.size() < 2 ||
            generatedProgressUpdates.back() < 0.999 ||
            generatedController.progressIndeterminate() ||
            generatedController.running() ||
            !generatedController.errorTitle().isEmpty() ||
            generatedProgressResult.value(QStringLiteral("sampleCount"))
                    .toInt() < 2 ||
            !generatedProgressResult.value(QStringLiteral("externalLog"))
                 .toString()
                 .contains(QStringLiteral("DPsimGUI_PROGRESS=100")) ||
            std::any_of(generatedActivity.cbegin(), generatedActivity.cend(),
                        [](const QString &line) {
                          return line.startsWith(
                              QStringLiteral("DPsimGUI_PROGRESS="));
                        }))
          throw std::runtime_error(
              "The generated EMT executable did not report percentage "
              "progress through the GUI without polluting Activity.");
      }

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
        QString installedAdapterError;
        try {
          DpsimSimulationAdapter{}.run(
              QStringLiteral("EMT"), QStringLiteral("emt3-canvas"),
              runnableUnsupportedConfig,
              std::make_shared<std::atomic_bool>(false));
        } catch (const std::invalid_argument &error) {
          installedAdapterError = QString::fromUtf8(error.what());
          rejectedByInstalledAdapter =
              installedAdapterError.contains(
                  QStringLiteral("unsupported_gfl")) &&
              installedAdapterError.contains(QStringLiteral("SSN")) &&
              (installedAdapterError.contains(QStringLiteral("fallback")) ||
               installedAdapterError.contains(QStringLiteral("approximation")));
        }
        if (!rejectedByInstalledAdapter)
          throw std::runtime_error(
              ("The installed adapter did not report the unsupported model "
               "without substituting another component: " +
               installedAdapterError.toStdString())
                  .c_str());
      }
      QTextStream(stdout)
          << "Installed EMT canvas runner: SSN network source, SSN impedance "
             "load P/Q events, plotted samples, "
          << (runningFromBuildTree ? "generated-run progress, " : "")
          << "explicit unsupported-model diagnostics passed\n";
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
  if (app.arguments().contains(
          QStringLiteral("--verify-brand-icon-theme"))) {
    QObject *root = engine.rootObjects().first();
    QObject *icon = root->findChild<QObject *>(
        QStringLiteral("dpsimBrandIcon"));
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
    const bool passed = lightSource.endsWith(
                            QStringLiteral("dpsim_icon_light.png")) &&
                        darkSource.endsWith(
                            QStringLiteral("dpsim_icon_dark.png"));
    QTextStream(stdout) << "DPsim brand icon switches with Light/Dark theme: "
                        << (passed ? "passed" : "failed") << " (light="
                        << lightSource << ", dark=" << darkSource << ")\n";
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
  }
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
            QColor(QStringLiteral("#f4f3ee")) &&
        light.value(QStringLiteral("text")).value<QColor>() ==
            QColor(QStringLiteral("#252b32")) &&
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
      const bool assignedFirstRun = QMetaObject::invokeMethod(
          root, "setTileConfiguration", Q_ARG(QVariant, 0),
          Q_ARG(QVariant, QStringLiteral("run")), Q_ARG(QVariant, 3));
      const bool assignedSecondRunComparison = QMetaObject::invokeMethod(
          root, "setTileConfiguration", Q_ARG(QVariant, 0),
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
      const QVariantList threeRecordedRuns =
          root->property("plotRuns").toList();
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
                .arg(firstTileConfiguration.value(QStringLiteral("run"))
                         .toInt())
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
      const auto selectedTileRunsLoaded = [&root]() {
        const QVariantList runs = root->property("plotRuns").toList();
        const QVariantList configurations =
            root->property("plotTileConfigurations").toList();
        QVariant assetsValue;
        if (runs.size() < 3 || configurations.isEmpty() ||
            !QMetaObject::invokeMethod(
                root, "workspaceRunAssets", Q_RETURN_ARG(QVariant, assetsValue)))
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
    const QString inverterId =
        controller.createComponent(QStringLiteral("ssn-gfl"), 0.65, 0.35);
    controller.connectComponent(
        QStringLiteral("ssn-gfl"), inverterId,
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
        generatedSource.contains(
            QStringLiteral("setReactivePowerReference(setpoint)")) &&
        generatedSource.contains(
            QStringLiteral("setActivePowerReference(setpoint)"));
    DpsimSimulationAdapter adapter;
    QVariantMap baselineConfiguration = controller.configuration();
    baselineConfiguration.remove(QStringLiteral("events"));
    const QVariantMap baseline =
        adapter.run(QStringLiteral("EMT"), QStringLiteral("emt3-canvas"),
                    baselineConfiguration);
    const QVariantMap stepped =
        adapter.run(QStringLiteral("EMT"), QStringLiteral("emt3-canvas"),
                    controller.configuration());
    const QString currentPrefix = QStringLiteral("Current from Generator ");
    QMap<QString, QVariantList> baselineCurrents;
    for (const QVariant &entry :
         baseline.value(QStringLiteral("plotSeries")).toList()) {
      const QVariantMap series = entry.toMap();
      const QString name = series.value(QStringLiteral("name")).toString();
      if (name.startsWith(currentPrefix))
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
      if (!name.startsWith(currentPrefix) || !baselineCurrents.contains(name))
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
    gfmController.setConfigurationValue(QStringLiteral("simulationTimeSeconds"),
                                        1.0);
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
    const int gfmReactiveEvent =
        gfmController.addCanvasEvent(QStringLiteral("setpoint"));
    if (gfmReactiveEvent < 0)
      throw std::runtime_error("The SSN GFM Q event could not be added.");
    gfmController.updateCanvasEvent(gfmReactiveEvent, QStringLiteral("target"),
                                    gfmId);
    gfmController.updateCanvasEvent(gfmReactiveEvent,
                                    QStringLiteral("parameter"),
                                    QStringLiteral("reactivePowerVar"));
    gfmController.updateCanvasEvent(gfmReactiveEvent,
                                    QStringLiteral("timeSeconds"), 0.02);
    gfmController.updateCanvasEvent(gfmReactiveEvent, QStringLiteral("value"),
                                    10000.0);
    const QVariantMap generatedGfmEvent =
        DpsimEmt3CaseGenerator::generate(gfmController.configuration());
    const QString generatedGfmSource =
        generatedGfmEvent.value(QStringLiteral("source")).toString();
    const bool generatedGfmEventWorks =
        generatedGfmEvent.value(QStringLiteral("runnable")).toBool() &&
        generatedGfmSource.contains(QStringLiteral("CanvasCallbackEvent")) &&
        generatedGfmSource.contains(
            QStringLiteral("setActivePowerReference")) &&
        generatedGfmSource.contains(
            QStringLiteral("setReactivePowerReference"));
    QVariantMap gfmBaselineConfiguration = gfmController.configuration();
    gfmBaselineConfiguration.remove(QStringLiteral("events"));
    const QVariantMap gfmBaseline =
        adapter.run(QStringLiteral("EMT"), QStringLiteral("emt3-canvas"),
                    gfmBaselineConfiguration);
    const QVariantMap gfmStepped =
        adapter.run(QStringLiteral("EMT"), QStringLiteral("emt3-canvas"),
                    gfmController.configuration());
    const QString gfmPowerName = QStringLiteral("Active power · Generator ");
    const QString gfmReactiveName =
        QStringLiteral("Reactive power · Generator ");
    QVariantList baselineGfmPower, steppedGfmPower, baselineGfmReactive,
        steppedGfmReactive, steppedGfmTimes;
    QStringList gfmSeriesNames;
    for (const QVariant &entry :
         gfmBaseline.value(QStringLiteral("plotSeries")).toList()) {
      const QVariantMap series = entry.toMap();
      const QString name = series.value(QStringLiteral("name")).toString();
      if (name.startsWith(gfmPowerName)) {
        gfmSeriesNames.push_back(name);
        baselineGfmPower = series.value(QStringLiteral("values")).toList();
      }
      if (name.startsWith(gfmReactiveName))
        baselineGfmReactive = series.value(QStringLiteral("values")).toList();
    }
    for (const QVariant &entry :
         gfmStepped.value(QStringLiteral("plotSeries")).toList()) {
      const QVariantMap series = entry.toMap();
      const QString name = series.value(QStringLiteral("name")).toString();
      if (name.startsWith(gfmPowerName)) {
        gfmSeriesNames.push_back(name);
        steppedGfmPower = series.value(QStringLiteral("values")).toList();
        steppedGfmTimes = series.value(QStringLiteral("times")).toList();
      }
      if (name.startsWith(gfmReactiveName))
        steppedGfmReactive = series.value(QStringLiteral("values")).toList();
    }
    double baselineGfmActiveTail = 0.0, steppedGfmActiveTail = 0.0;
    double baselineGfmReactiveTail = 0.0, steppedGfmReactiveTail = 0.0;
    double maxAbsSteppedGfmP = 0.0, maxAbsSteppedGfmQ = 0.0;
    qsizetype gfmTailSamples = 0;
    const qsizetype gfmCount =
        std::min({baselineGfmPower.size(), steppedGfmPower.size(),
                  baselineGfmReactive.size(), steppedGfmReactive.size(),
                  steppedGfmTimes.size()});
    for (qsizetype i = 0; i < gfmCount; ++i) {
      const double time = steppedGfmTimes[i].toDouble();
      maxAbsSteppedGfmP =
          std::max(maxAbsSteppedGfmP, std::abs(steppedGfmPower[i].toDouble()));
      maxAbsSteppedGfmQ = std::max(maxAbsSteppedGfmQ,
                                   std::abs(steppedGfmReactive[i].toDouble()));
      if (time < 0.8 || time > 0.95)
        continue;
      baselineGfmActiveTail += baselineGfmPower[i].toDouble();
      steppedGfmActiveTail += steppedGfmPower[i].toDouble();
      baselineGfmReactiveTail += baselineGfmReactive[i].toDouble();
      steppedGfmReactiveTail += steppedGfmReactive[i].toDouble();
      ++gfmTailSamples;
    }
    if (gfmTailSamples > 0) {
      baselineGfmActiveTail /= gfmTailSamples;
      steppedGfmActiveTail /= gfmTailSamples;
      baselineGfmReactiveTail /= gfmTailSamples;
      steppedGfmReactiveTail /= gfmTailSamples;
    }
    const double gfmActivePowerChange =
        steppedGfmActiveTail - baselineGfmActiveTail;
    const double gfmReactivePowerChange =
        steppedGfmReactiveTail - baselineGfmReactiveTail;
    const bool gfmSetpointWorks =
        gfmController.configuration()
                .value(QStringLiteral("events"))
                .toList()
                .size() == 2 &&
        generatedGfmEventWorks &&
        gfmStepped.value(QStringLiteral("sampleCount")).toInt() > 1900 &&
        gfmTailSamples > 250 && std::isfinite(gfmActivePowerChange) &&
        std::isfinite(gfmReactivePowerChange) &&
        gfmActivePowerChange > 5000.0 && gfmReactivePowerChange < -5000.0 &&
        maxAbsSteppedGfmP < 150e3 && maxAbsSteppedGfmQ < 150e3;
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
                          << ", tail P response=" << gfmActivePowerChange
                          << " W, tail Q response=" << gfmReactivePowerChange
                          << " var\n";
    const bool passed = generatedEvents && plottedSetpoints &&
                        gfmSetpointWorks && benchmarkGfmTargetOffered;
    QTextStream(stdout)
        << "SSN GFL and SSN GFM P/Q event generation and plotted response: "
        << (passed ? "passed" : "failed")
        << " (GFM 0.8–0.95 s mean ΔP=" << gfmActivePowerChange
        << " W, ΔQ=" << gfmReactivePowerChange
        << " var, max |P/Q|=" << maxAbsSteppedGfmP << "/" << maxAbsSteppedGfmQ
        << ")"
        << (passed
                ? QString()
                : QStringLiteral(
                      " (GFL generation=%1, sample count=%2, maximum current "
                      "change=%3 A, compared channels=%4, current channels=%5; "
                      "GFM tail active/reactive power change=%6/%7; "
                      "benchmark GFM target=%8; "
                      "errors: %9)")
                      .arg(generatedEvents)
                      .arg(stepped.value(QStringLiteral("sampleCount")).toInt())
                      .arg(maximumCurrentChange, 0, 'g', 8)
                      .arg(comparedCurrentSeries)
                      .arg(currentNames.join(QStringLiteral(", ")))
                      .arg(gfmActivePowerChange, 0, 'g', 8)
                      .arg(gfmReactivePowerChange, 0, 'g', 8)
                      .arg(benchmarkGfmTargetOffered)
                      .arg(generated.value(QStringLiteral("errors"))
                               .toStringList()
                               .join(QStringLiteral("; "))))
        << "\n";
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
  }
  if (app.arguments().contains(QStringLiteral("--verify-cpp-readonly-import"))) {
    QTemporaryDir directory;
    if (!directory.isValid())
      return EXIT_FAILURE;
    const QString inputPath = directory.filePath(QStringLiteral("standalone.cpp"));
    QFile input(inputPath);
    const QByteArray source =
        "#include <dpsim/Simulation.h>\nint main() { return 0; }\n";
    if (!input.open(QIODevice::WriteOnly) || input.write(source) != source.size())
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
        configuration.value(QStringLiteral("cppSourceText")).toString() ==
            QString::fromUtf8(source) &&
        sourceView && sourceView->property("readOnly").toBool() &&
        sourceView->property("visible").toBool() &&
        controller.errorTitle().isEmpty();
    const QString exportPath = directory.filePath(QStringLiteral("round-trip.cpp"));
    const bool exported = controller.exportCpp(QUrl::fromLocalFile(exportPath));
    QFile output(exportPath);
    const bool roundTripped = exported && output.open(QIODevice::ReadOnly) &&
                             output.readAll() == source;
    controller.createStarterModel();
    const QString selfExportPath =
        directory.filePath(QStringLiteral("self-export.cpp"));
    const bool selfExported =
        controller.exportCpp(QUrl::fromLocalFile(selfExportPath));
    controller.importDpsimCpp(QUrl::fromLocalFile(selfExportPath));
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    QFile selfExport(selfExportPath);
    const bool selfExportOpenedReadOnly =
        selfExported && controller.templateId() == QStringLiteral("cpp-readonly") &&
        controller.configuration().value(QStringLiteral("readOnlyCpp")).toBool() &&
        selfExport.open(QIODevice::ReadOnly) &&
        controller.configuration().value(QStringLiteral("cppSourceText"))
                .toString()
                .toUtf8() == selfExport.readAll();
    const bool passed = openedReadOnly && roundTripped && selfExportOpenedReadOnly;
    QTextStream(stdout)
        << "DPsim C++ source without SystemTopology "
        << (passed ? "opened read-only and round-tripped" : "failed")
        << " (self-export reimport=" << selfExportOpenedReadOnly << ")\n";
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
  }
  if (app.arguments().contains(QStringLiteral("--verify-cim-cpp-export"))) {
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
    const bool runnableShape =
        source.contains("#include <DPsim.h>") &&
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
        !QRegularExpression(QStringLiteral(
                                "[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-"
                                "[0-9a-f]{4}-[0-9a-f]{12}"),
                            QRegularExpression::CaseInsensitiveOption)
             .match(generatedSource)
             .hasMatch();
    const bool passed = exported && runnableShape && readableNames &&
                        controller.errorTitle().isEmpty();
    QTextStream(stdout)
        << "Loaded IEEE 39 CIM network C++ export "
        << (passed ? "passed" : "failed") << " (exported=" << exported
        << ", source bytes=" << source.size()
        << ", runnable generated topology=" << runnableShape
        << ", readable names=" << readableNames
        << " [include=" << source.contains("#include <DPsim.h>")
        << ", topology=" << source.contains("SystemTopology")
        << ", PF=" << source.contains("systemPF")
        << ", VD=" << source.contains("PowerflowBusType::VD")
        << ", EMT=" << source.contains("systemEMT")
        << ", setSystem=" << source.contains("sim.setSystem(systemEMT)")
        << "]"
        << ", error=" << controller.errorDetails() << ")\n";
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
  }
  if (app.arguments().contains(
          QStringLiteral("--verify-ieee9-cpp-integration"))) {
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    QString sourceRootPath = qEnvironmentVariable("DPSIM_GUI_TEST_SOURCE_ROOT");
    if (sourceRootPath.isEmpty())
      sourceRootPath =
          QDir(QStringLiteral(DPSIM_GUI_DATA_DIR))
              .absoluteFilePath(QStringLiteral("../.."));
    controller.setDpsimSourceRoot(sourceRootPath);
    QObject *optionsDialog = window ? window->findChild<QObject *>(
                                         QStringLiteral("exportCppOptionsDialog"))
                                    : nullptr;
    QObject *integrateCheckBox = window ? window->findChild<QObject *>(
                                              QStringLiteral("integrateCppExportCheckBox"))
                                         : nullptr;
    const bool opened = optionsDialog && QMetaObject::invokeMethod(
                                             optionsDialog, "open");
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    const bool checkboxVisible =
        opened && optionsDialog->property("visible").toBool() &&
        integrateCheckBox && integrateCheckBox->property("visible").toBool();
    const bool toggled = checkboxVisible &&
                         QMetaObject::invokeMethod(integrateCheckBox, "toggle");
    QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
    const bool checked = toggled &&
                         integrateCheckBox->property("checked").toBool();
    controller.loadCimDemo(QStringLiteral("ieee9"));
    const QString outputPath = QDir::temp().filePath(
        QStringLiteral("ieee9_roundtrip.cpp"));
    const bool exported = checked && controller.exportCpp(
                                         QUrl::fromLocalFile(outputPath), checked);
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
        controller.configuration().value(QStringLiteral("genericTopology")).toMap();
    const bool topologyRendered =
        !importedTopology.value(QStringLiteral("buses")).toList().isEmpty() &&
        !importedTopology.value(QStringLiteral("components")).toList().isEmpty();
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
        << ", error="
        << controller.errorDetails() << ")\n";
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
  }
  if (app.arguments().contains(QStringLiteral("--verify-cpp-import-path"))) {
    const QString sourcePath = qEnvironmentVariable("DPSIM_GUI_TEST_CPP_PATH");
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    controller.importDpsimCpp(QUrl::fromLocalFile(sourcePath));
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    const auto previewDeadline =
        std::chrono::steady_clock::now() + std::chrono::seconds(60);
    while (controller.previewing() &&
           std::chrono::steady_clock::now() < previewDeadline) {
      QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    const QVariantMap topology = controller.configuration()
                                     .value(QStringLiteral("genericTopology"))
                                     .toMap();
    const int buses = topology.value(QStringLiteral("buses")).toList().size();
    const int components =
        topology.value(QStringLiteral("components")).toList().size();
    QQuickItem *networkCanvas =
        window ? findVisualItem(window->contentItem(),
                               QStringLiteral("networkCanvas"))
               : nullptr;
    const bool tiledCanvas =
        networkCanvas && networkCanvas->property("viewportTiled").toBool() &&
        networkCanvas->width() < networkCanvas->property("sceneWidth").toDouble() &&
        networkCanvas->height() < networkCanvas->property("sceneHeight").toDouble();
    const double zoomBefore =
        networkCanvas ? networkCanvas->property("scaleFactor").toDouble() : 0.0;
    QElapsedTimer zoomTimer;
    zoomTimer.start();
    const bool invokedZoom =
        window && QMetaObject::invokeMethod(
                      window, "zoomCanvas", Qt::DirectConnection,
                      Q_ARG(QVariant, QVariant(1.2)));
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    if (window)
      window->grabWindow();
    const qint64 zoomLatencyMs = zoomTimer.elapsed();
    const double zoomAfter = networkCanvas
                                 ? networkCanvas->property("scaleFactor").toDouble()
                                 : 0.0;
    const bool zoomResponsive = invokedZoom && zoomAfter > zoomBefore;
    const bool passed = !sourcePath.isEmpty() &&
                        controller.errorTitle().isEmpty() && buses > 0 &&
                        components > 0 && tiledCanvas && zoomResponsive &&
                        zoomLatencyMs < 1200;
    QTextStream(stdout)
        << "DPsim C++ import " << (passed ? "passed" : "failed")
        << " (source=" << sourcePath << ", template="
        << controller.templateId() << ", buses/components=" << buses << "/"
        << components << ", tiled canvas=" << tiledCanvas
        << ", zoom changed=" << zoomResponsive
        << ", zoom render ms=" << zoomLatencyMs << ", error="
        << controller.errorTitle() << ": "
        << controller.errorDetails() << ", activity="
        << controller.logs().join(QStringLiteral(" | ")) << ")\n";
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
  }
  if (app.arguments().contains(
          QStringLiteral("--verify-error-dismissal-on-cim-import"))) {
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    QObject *errorDialog = window ? window->findChild<QObject *>(
                                       QStringLiteral("simulationErrorDialog"))
                                  : nullptr;
    controller.reportError(QStringLiteral("Preview failed"),
                           QStringLiteral("Test-only previous operation failure."),
                           QStringLiteral("Dismiss this message."));
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    const bool shown = errorDialog &&
                       errorDialog->property("visible").toBool();
    const bool closed = shown &&
                        QMetaObject::invokeMethod(errorDialog, "close");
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
        << ", imported=" << imported << ", template="
        << controller.templateId() << ", buses="
        << controller.configuration().value(QStringLiteral("buses")).toList().size()
        << ", error=" << controller.errorTitle() << ")\n";
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
  }
  if (app.arguments().contains(
          QStringLiteral("--verify-ieee9-cpp-roundtrip"))) {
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
    const bool passed = openedAsRunnableExample && topologyRendered && simulated;
    QTextStream(stdout)
        << "IEEE9 C++ import and GUI simulation "
        << (passed ? "passed" : "failed") << " (registered as "
        << importedTemplate << ", opened=" << openedAsRunnableExample
        << ", topology buses/components="
        << topology.value(QStringLiteral("buses")).toList().size() << "/"
        << topology.value(QStringLiteral("components")).toList().size()
        << ", simulated=" << simulated << ", samples="
        << results.value(QStringLiteral("sampleCount")).toInt()
        << ", status=" << controller.status()
        << ", error=" << controller.errorDetails()
        << ", external log="
        << results.value(QStringLiteral("externalLog")).toString()
        << ", activity=" << controller.logs().join(QStringLiteral(" | "))
        << ")\n";
    Q_UNUSED(window);
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
  }
  if (app.arguments().contains(QStringLiteral("--verify-busbar-bend"))) {
    controller.setSymbolStyle(QStringLiteral("IEC"));
    QObject *root = engine.rootObjects().first();
    const auto bendFor = [root](int rotation, QPointF busPoint,
                                QPointF nextPoint) {
      const QVariantMap fixture{
          {QStringLiteral("id"), QStringLiteral("testBus")},
          {QStringLiteral("rotationDeg"), rotation}};
      QVariant result;
      if (!QMetaObject::invokeMethod(
              root, "busConnectionBend", Q_RETURN_ARG(QVariant, result),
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
        << (passed ? "passed" : "failed") << " (horizontal="
        << horizontalBend.x() << "," << horizontalBend.y()
        << "; vertical=" << verticalBend.x() << "," << verticalBend.y()
        << ")\n";
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
  }
  if (app.arguments().contains(QStringLiteral("--verify-power-flow-roles"))) {
    controller.createNewModel();
    const QString originalSymbolStyle = controller.symbolStyle();
    controller.setSymbolStyle(QStringLiteral("IEC"));
    const QString generatorId = controller.createComponent(
        QStringLiteral("synchronous-generator-ideal"), 0.5, 0.5);
    const QString transformerId =
        controller.createComponent(QStringLiteral("transformer"), 0.35, 0.5);
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
    QVariant blocksValue;
    const bool blocksRead = window && QMetaObject::invokeMethod(
        window, "componentBlocks", Q_RETURN_ARG(QVariant, blocksValue));
    QVariantMap generatorBlock;
    for (const QVariant &entry : blocksValue.toList()) {
      const QVariantMap block = entry.toMap();
      if (block.value(QStringLiteral("id")).toString() == generatorId)
        generatorBlock = block;
    }
    QObject *roleAction = window ? window->findChild<QObject *>(
                                       QStringLiteral("contextPowerFlowVDAction"))
                                 : nullptr;
    QObject *contextMenu = window ? window->findChild<QObject *>(
                                        QStringLiteral("componentContextMenu"))
                                  : nullptr;
    QObject *rotateAction = window ? window->findChild<QObject *>(
                                         QStringLiteral("contextRotateComponentAction"))
                                   : nullptr;
    QQuickItem *canvas = window ? findVisualItem(
                                      window->contentItem(),
                                      QStringLiteral("networkCanvas"))
                                : nullptr;
    bool menuOpened = false;
    if (blocksRead && !generatorBlock.isEmpty() && roleAction && canvas) {
      const QVariant canvasObject =
          QVariant::fromValue(static_cast<QObject *>(canvas));
      QMetaObject::invokeMethod(
          window, "openComponentContextMenu",
          Q_ARG(QVariant, QVariant(generatorBlock)), Q_ARG(QVariant, canvasObject),
          Q_ARG(QVariant, QVariant(0.0)), Q_ARG(QVariant, QVariant(0.0)));
      QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
      menuOpened = contextMenu && contextMenu->property("visible").toBool() &&
                   roleAction->property("visible").toBool();
    }
    bool allRolesAssigned = !generatorId.isEmpty() && menuOpened;
    const QStringList roles{QStringLiteral("PQ"), QStringLiteral("PV"),
                            QStringLiteral("VD")};
    const QStringList actionNames{
        QStringLiteral("contextPowerFlowPQAction"),
        QStringLiteral("contextPowerFlowPVAction"),
        QStringLiteral("contextPowerFlowVDAction")};
    for (qsizetype i = 0; i < roles.size(); ++i) {
      const QString &role = roles[i];
      QObject *action = window->findChild<QObject *>(actionNames[i]);
      const QVariant canvasObject =
          QVariant::fromValue(static_cast<QObject *>(canvas));
      const bool menuReopened = QMetaObject::invokeMethod(
          window, "openComponentContextMenu",
          Q_ARG(QVariant, QVariant(generatorBlock)),
          Q_ARG(QVariant, canvasObject), Q_ARG(QVariant, QVariant(0.0)),
          Q_ARG(QVariant, QVariant(0.0)));
      QCoreApplication::processEvents(QEventLoop::AllEvents, 25);
      const bool triggered =
          menuReopened && action && action->property("visible").toBool() &&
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
                      window, "componentPortSide",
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
        window && QMetaObject::invokeMethod(
                      window, "componentPortSide",
                      Q_RETURN_ARG(QVariant, afterSide),
                      Q_ARG(QVariant, QVariant::fromValue(transformerAfter)),
                      Q_ARG(QVariant, 0));
    const int sideMap[] = {2, 3, 1, 0};
    const int originalSide = beforeSide.toInt();
    const auto symbolUrl = [window](const QVariantMap &component) {
      QVariant result;
      const bool queried =
          window && QMetaObject::invokeMethod(
                        window, "componentSymbolUrl",
                        Q_RETURN_ARG(QVariant, result),
                        Q_ARG(QVariant, component.value(QStringLiteral("kind"))),
                        Q_ARG(QVariant, component.value(QStringLiteral("title"))),
                        Q_ARG(QVariant,
                              component.value(QStringLiteral("symbolKind"))),
                        Q_ARG(QVariant,
                              component.value(QStringLiteral("rotationDeg"))),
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
              QVariantMap{{QStringLiteral("ratedApparentPowerVA"), 100000.0},
                          {QStringLiteral("activePowerW"), 30000.0},
                          {QStringLiteral("voltageV"), 400.0},
                          {QStringLiteral("powerFlowRole"),
                           QStringLiteral("VD")}}}}}}};
    const QVariantMap generatorInitialization =
        DpsimEmt3CaseGenerator::generate(generatorConfiguration);
    const QString generatedGeneratorCode =
        generatorInitialization.value(QStringLiteral("source")).toString();
    const bool generatorCanAnchorWithoutInjection =
        generatorInitialization.value(QStringLiteral("errors")).toStringList().isEmpty() &&
        generatedGeneratorCode.contains(QStringLiteral("PowerflowBusType::VD")) &&
        !generatedGeneratorCode.contains(QStringLiteral("NetworkInjection::make"));
    controller.setSymbolStyle(originalSymbolStyle);
    const bool complete = passed && rotationAlignedPorts &&
                          generatorCanAnchorWithoutInjection;
    QTextStream(stdout)
        << "Generator context menu exposes power-flow roles and rotation "
        << (complete ? "passed" : "failed") << " (menu=" << menuOpened
        << ", PQ/PV/VD=" << allRolesAssigned
        << ", generator VD without injection="
        << generatorCanAnchorWithoutInjection
        << ", rotated ports aligned=" << rotationAlignedPorts << ")\n";
    return complete ? EXIT_SUCCESS : EXIT_FAILURE;
  }
  if (app.arguments().contains(
          QStringLiteral("--verify-built-in-cpp-export"))) {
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
      const QString outputPath = directory.filePath(id + QStringLiteral(".cpp"));
      controller.setTemplateId(id);
      const bool exported = controller.exportCpp(QUrl::fromLocalFile(outputPath));
      QFile output(outputPath);
      const bool sameSource =
          !sourcePath.isEmpty() && source.open(QIODevice::ReadOnly) && exported &&
          output.open(QIODevice::ReadOnly) &&
          output.readAll() == source.readAll();
      if (sameSource)
        ++exportedCount;
      else
        failures << id;
    }
    const bool passed = exampleCount > 0 && exportedCount == exampleCount;
    QTextStream(stdout)
        << "Built-in C++ example export " << (passed ? "passed" : "failed")
        << " (" << exportedCount << "/" << exampleCount
        << ", failures=" << failures.join(QStringLiteral(", ")) << ")\n";
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
  }
  if (app.arguments().contains(QStringLiteral("--verify-cpp-import-export"))) {
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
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
            !importedTopology.value(QStringLiteral("buses"))
                 .toList()
                 .isEmpty() &&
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
        QMetaObject::invokeMethod(window, "allParameterTableRows",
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
      window->setProperty("parameterTableTabIndex", 0);
      window->setProperty("parameterTableExpanded", true);
      QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    }
    const int cxxOverviewTab =
        window->property("parameterTableTabIndex").toInt();
    QVariant parameterColumnsValue;
    const bool parameterColumnsRead = QMetaObject::invokeMethod(
        window, "parameterTableColumns",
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
    const bool exported = exportDirectory.isValid() &&
                          controller.exportCpp(QUrl::fromLocalFile(exportPath));
    QFile exportedFile(exportPath);
    const bool sourceLooksRunnable =
        exportedFile.open(QIODevice::ReadOnly | QIODevice::Text) &&
        exportedFile.readAll().contains("sim.setSystem(systemEMT)");
    const bool passed = allExamplesImported && cxxLayoutApplied &&
                        cxxParametersVisible && exported &&
                        sourceLooksRunnable && importMenuPresent &&
                        exportMenuPresent;
    QTextStream(stdout)
        << "DPsim C++ topology import and editable-canvas export: "
        << (passed ? "passed" : "failed") << " (imported "
        << importedExampleCount << "/" << importableExampleCount
        << ", C++ auto layout=" << cxxLayoutApplied
        << ", parameter overview=" << cxxParametersVisible
        << " (active tab=" << cxxOverviewTab << ")"
        << ", exported=" << exported
        << ", runnable source=" << sourceLooksRunnable
        << ", menu entries=" << importMenuPresent << "/" << exportMenuPresent
        << ", failures=" << failedExamples.join(QStringLiteral(", ")) << ")\n";
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
  }
  if (app.arguments().contains(QStringLiteral("--verify-ieee118-open"))) {
    const auto started = std::chrono::steady_clock::now();
    controller.setTemplateId(QStringLiteral("ieee118"));
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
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
        componentRepeater->property("count").toInt() == 0 && elapsed < 6000;
    QVariant parameterRowsValue;
    const bool parameterRowsRead =
        QMetaObject::invokeMethod(window, "allParameterTableRows",
                                  Q_RETURN_ARG(QVariant, parameterRowsValue));
    bool ieee118LoadParametersVisible = false;
    bool ieee118GeneratorParametersVisible = false;
    for (const QVariant &rowValue : parameterRowsValue.toList()) {
      const QVariantMap row = rowValue.toMap();
      const int category = row.value(QStringLiteral("category")).toInt();
      const QString id = row.value(QStringLiteral("id")).toString();
      const QVariantList editable =
          row.value(QStringLiteral("editable")).toList();
      QSet<QString> keys;
      for (const QVariant &parameter : editable)
        keys.insert(parameter.toMap().value(QStringLiteral("key")).toString());
      if (category == 3 && id == QStringLiteral("load_bus1"))
        ieee118LoadParametersVisible =
            keys.contains(QStringLiteral("activePowerKw")) &&
            keys.contains(QStringLiteral("reactivePowerKvar"));
      if (category == 4 && id == QStringLiteral("generator1"))
        ieee118GeneratorParametersVisible =
            keys.contains(QStringLiteral("activePowerKw")) &&
            keys.contains(QStringLiteral("reactivePowerKvar")) &&
            keys.contains(QStringLiteral("voltageV")) &&
            keys.contains(QStringLiteral("ratedPowerKVA"));
    }
    const bool ieee118OperatingDataVisible = parameterRowsRead &&
                                             ieee118LoadParametersVisible &&
                                             ieee118GeneratorParametersVisible;
    QTextStream(stdout)
        << "IEEE 118 benchmark canvas open: "
        << (responsive && ieee118OperatingDataVisible ? "passed" : "failed")
        << " (" << buses << " buses, " << elapsed
        << " ms; canvas visible while "
        << (controller.layouting() ? "layout continues" : "layout is ready")
        << "; initial grid " << (readableInitialGrid ? "visible" : "missing")
        << "; lightweight canvas "
        << (hitArea && hitArea->isVisible() ? "visible" : "missing")
        << "; load/generator P, Q and ratings "
        << (ieee118OperatingDataVisible ? "visible" : "missing") << ")\n";
    return responsive && ieee118OperatingDataVisible ? EXIT_SUCCESS
                                                     : EXIT_FAILURE;
  }
  if (app.arguments().contains(
          QStringLiteral("--verify-benchmark-switching"))) {
    const QString originalBenchmarkSymbolStyle = controller.symbolStyle();
    controller.setSymbolStyle(QStringLiteral("IEC"));
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    const double guiBlockSizeScale =
        window ? window->property("blockSizeScale").toDouble() : 1.0;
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
    const auto busPortsForRotation = [window](int rotation) {
      const QVariantMap fixture{
          {QStringLiteral("id"), QStringLiteral("testBus")},
          {QStringLiteral("x"), 0.5},
          {QStringLiteral("y"), 0.5},
          {QStringLiteral("rotationDeg"), rotation}};
      QVariant result;
      if (!window ||
          !QMetaObject::invokeMethod(
              window, "busPortIndices", Q_RETURN_ARG(QVariant, result),
              Q_ARG(QVariant, QVariant::fromValue(fixture))))
        return QVariantList{};
      return result.toList();
    };
    const auto busPortSideFor = [window](int rotation, double x, double y) {
      const QVariantMap fixture{
          {QStringLiteral("id"), QStringLiteral("testBus")},
          {QStringLiteral("x"), 0.5},
          {QStringLiteral("y"), 0.5},
          {QStringLiteral("rotationDeg"), rotation}};
      QVariant result;
      if (!window || !QMetaObject::invokeMethod(
                         window, "busPortSide", Q_RETURN_ARG(QVariant, result),
                         Q_ARG(QVariant, QVariant::fromValue(fixture)),
                         Q_ARG(QVariant, x), Q_ARG(QVariant, y)))
        return -1;
      return result.toInt();
    };
    const auto busPortOffsetFor = [window](int rotation, int side) {
      const QVariantMap fixture{
          {QStringLiteral("id"), QStringLiteral("testBus")},
          {QStringLiteral("rotationDeg"), rotation}};
      QVariant result;
      if (!window ||
          !QMetaObject::invokeMethod(
              window, "busPortOffset", Q_RETURN_ARG(QVariant, result),
              Q_ARG(QVariant, QVariant::fromValue(fixture)),
              Q_ARG(QVariant, side), Q_ARG(QVariant, 1.0)))
        return QPointF{};
      return result.toPointF();
    };
    const auto busSymbolForRotation = [window](int rotation) {
      const QVariantMap fixture{
          {QStringLiteral("id"), QStringLiteral("testBus")},
          {QStringLiteral("rotationDeg"), rotation}};
      QVariant result;
      if (!window || !QMetaObject::invokeMethod(
                         window, "busSymbolUrl", Q_RETURN_ARG(QVariant, result),
                         Q_ARG(QVariant, QVariant::fromValue(fixture))))
        return QString{};
      return result.toString();
    };
    const auto busConnectionBendFor = [window](int rotation, QPointF busPoint,
                                                QPointF nextPoint) {
      const QVariantMap fixture{
          {QStringLiteral("id"), QStringLiteral("testBus")},
          {QStringLiteral("rotationDeg"), rotation}};
      QVariant result;
      if (!window ||
          !QMetaObject::invokeMethod(
              window, "busConnectionBend", Q_RETURN_ARG(QVariant, result),
              Q_ARG(QVariant, QVariant::fromValue(fixture)),
              Q_ARG(QVariant, QVariant::fromValue(busPoint)),
              Q_ARG(QVariant, QVariant::fromValue(nextPoint))))
        return QPointF{};
      return result.toPointF();
    };
    const bool busApproachIsPerpendicularAndCentered =
        busConnectionBendFor(0, QPointF(100.0, 104.0),
                             QPointF(132.0, 250.0)) == QPointF(100.0, 250.0) &&
        busConnectionBendFor(90, QPointF(104.0, 100.0),
                             QPointF(250.0, 132.0)) == QPointF(250.0, 100.0);
    const bool longSideBusPortsCorrect =
        busPortsForRotation(0) == QVariantList{2, 3} &&
        busPortsForRotation(90) == QVariantList{0, 1} &&
        busPortSideFor(0, 0.5, 0.4) == 2 && busPortSideFor(0, 0.5, 0.6) == 3 &&
        busPortSideFor(90, 0.4, 0.5) == 0 &&
        busPortSideFor(90, 0.6, 0.5) == 1 &&
        busPortOffsetFor(0, 2) == QPointF(0.0, -4.0 * guiBlockSizeScale) &&
        busPortOffsetFor(0, 3) == QPointF(0.0, 4.0 * guiBlockSizeScale) &&
        busPortOffsetFor(90, 0) == QPointF(-4.0 * guiBlockSizeScale, 0.0) &&
        busPortOffsetFor(90, 1) == QPointF(4.0 * guiBlockSizeScale, 0.0) &&
        busSymbolForRotation(0) == QStringLiteral("iec_busbar_vertical") &&
        busSymbolForRotation(90) == QStringLiteral("iec_busbar_horizontal") &&
        busApproachIsPerpendicularAndCentered;
    if (!longSideBusPortsCorrect)
      failures.push_back(QStringLiteral(
          "IEC bus ports must attach at the long-side midpoint and rotate "
          "with the busbar (top/bottom for horizontal, left/right for "
          "vertical)."));
    controller.setTemplateId(QStringLiteral("ieee9-pf"));
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    const QVariantMap portTestConfiguration = controller.configuration();
    const QVariantList configuredBuses =
        controller.templateId() == QStringLiteral("ieee9-pf")
            ? portTestConfiguration.value(QStringLiteral("layoutBuses"))
                  .toList()
            : portTestConfiguration.value(QStringLiteral("buses")).toList();
    const auto oneTerminalPortFor = [window](const QVariantMap &fixture) {
      QVariant result;
      if (!window || !QMetaObject::invokeMethod(
                         window, "onePortSide", Q_RETURN_ARG(QVariant, result),
                         Q_ARG(QVariant, QVariant::fromValue(fixture))))
        return -1;
      return result.toInt();
    };
    const auto renderedComponentPortFor = [window](const QVariantMap &fixture) {
      QVariant result;
      if (!window ||
          !QMetaObject::invokeMethod(
              window, "componentPortSide", Q_RETURN_ARG(QVariant, result),
              Q_ARG(QVariant, QVariant::fromValue(fixture)),
              Q_ARG(QVariant, 0)))
        return -1;
      return result.toInt();
    };
    const auto oneTerminalSymbolFor = [window](const QVariantMap &fixture) {
      QVariant result;
      if (!window ||
          !QMetaObject::invokeMethod(
              window, "componentSymbolUrl", Q_RETURN_ARG(QVariant, result),
              Q_ARG(QVariant, fixture.value(QStringLiteral("kind"))),
              Q_ARG(QVariant, QString{}),
              Q_ARG(QVariant, fixture.value(QStringLiteral("symbolKind"))),
              Q_ARG(QVariant, 0),
              Q_ARG(QVariant, QVariant::fromValue(fixture))))
        return QString{};
      return result.toString();
    };
    QVariantMap oneTerminalPortFixture{
        {QStringLiteral("kind"), QStringLiteral("source")},
        {QStringLiteral("symbolKind"), QStringLiteral("generator")},
        {QStringLiteral("terminalCount"), 1},
        {QStringLiteral("rotationDeg"), 0}};
    bool oneTerminalPortsFaceBus = !configuredBuses.isEmpty();
    QStringList oneTerminalPortDiagnostics;
    if (oneTerminalPortsFaceBus) {
      const QString busId = configuredBuses.first()
                                .toMap()
                                .value(QStringLiteral("id"))
                                .toString();
      QVariant liveBusValue;
      const bool liveBusFound =
          window && QMetaObject::invokeMethod(
                        window, "findBus", Q_RETURN_ARG(QVariant, liveBusValue),
                        Q_ARG(QVariant, busId));
      const QVariantMap bus = liveBusValue.toMap();
      const double busX = bus.value(QStringLiteral("x")).toDouble();
      const double busY = bus.value(QStringLiteral("y")).toDouble();
      oneTerminalPortsFaceBus = liveBusFound && !bus.isEmpty();
      oneTerminalPortFixture.insert(QStringLiteral("bus"), busId);
      auto checkOneTerminalPort = [&](const double blockX, const double blockY,
                                      const int side, const QString &asset) {
        oneTerminalPortFixture.insert(QStringLiteral("x"), blockX);
        oneTerminalPortFixture.insert(QStringLiteral("y"), blockY);
        const int actualSide = oneTerminalPortFor(oneTerminalPortFixture);
        const int renderedSide =
            renderedComponentPortFor(oneTerminalPortFixture);
        const QString actualAsset =
            oneTerminalSymbolFor(oneTerminalPortFixture);
        oneTerminalPortDiagnostics.push_back(
            QStringLiteral("expected %1/%2, got %3/%4 (renderer side %5)")
                .arg(side)
                .arg(asset)
                .arg(actualSide)
                .arg(actualAsset)
                .arg(renderedSide));
        return actualSide == side && renderedSide == side &&
               actualAsset == asset;
      };
      oneTerminalPortsFaceBus =
          checkOneTerminalPort(busX + 0.1, busY, 0,
                               QStringLiteral("iec_generator_horizontal")) &&
          checkOneTerminalPort(busX - 0.1, busY, 1,
                               QStringLiteral("iec_generator_horizontal")) &&
          checkOneTerminalPort(busX, busY + 0.1, 2,
                               QStringLiteral("iec_generator_vertical")) &&
          checkOneTerminalPort(busX, busY - 0.1, 3,
                               QStringLiteral("iec_generator_vertical"));
    }
    if (!oneTerminalPortsFaceBus)
      failures.push_back(
          QStringLiteral(
              "IEC one-terminal source/generator ports must face their bus and "
              "use the matching horizontal or vertical artwork, so cables end "
              "at "
              "the glyph edge instead of crossing the symbol. Bus fixtures=%1; "
              "%2")
              .arg(configuredBuses.size())
              .arg(oneTerminalPortDiagnostics.join(QStringLiteral("; "))));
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
    const auto symbolBoxDimension =
        [window](const QString &kind, const QString &dimension, int rotation) {
          const QVariantMap fixture{{QStringLiteral("kind"), kind},
                                    {QStringLiteral("rotationDeg"), rotation}};
          QVariant result;
          if (!window || !QMetaObject::invokeMethod(
                             window, dimension.toUtf8().constData(),
                             Q_RETURN_ARG(QVariant, result),
                             Q_ARG(QVariant, QVariant::fromValue(fixture))))
            return -1.0;
          return result.toDouble();
        };
    const auto symbolUrlFor = [window](const QString &kind, int rotation) {
      QVariant result;
      if (!window ||
          !QMetaObject::invokeMethod(
              window, "componentSymbolUrl", Q_RETURN_ARG(QVariant, result),
              Q_ARG(QVariant, kind), Q_ARG(QVariant, QString{}),
              Q_ARG(QVariant, QString{}), Q_ARG(QVariant, rotation),
              Q_ARG(QVariant, QVariant{})))
        return QString{};
      return result.toString();
    };
    const auto symbolPortOffset = [window, &symbolSide](const QString &kind,
                                                        int rotation,
                                                        int terminal) {
      const QVariantMap fixture{{QStringLiteral("kind"), kind},
                                {QStringLiteral("terminalCount"), 2},
                                {QStringLiteral("x"), 0.5},
                                {QStringLiteral("y"), 0.5},
                                {QStringLiteral("rotationDeg"), rotation}};
      QVariant result;
      const int side = symbolSide(kind, rotation, terminal);
      if (!window ||
          !QMetaObject::invokeMethod(
              window, "componentPortOffset", Q_RETURN_ARG(QVariant, result),
              Q_ARG(QVariant, QVariant::fromValue(fixture)),
              Q_ARG(QVariant, terminal), Q_ARG(QVariant, 1.0),
              Q_ARG(QVariant, side)))
        return QPointF(0.0, 0.0);
      return result.toPointF();
    };
    const double transformerGlyphWidth =
        symbolBoxDimension(QStringLiteral("transformer"),
                           QStringLiteral("componentGlyphWidth"), 0);
    const double transformerGlyphHeight =
        symbolBoxDimension(QStringLiteral("transformer"),
                           QStringLiteral("componentGlyphHeight"), 0);
    const double rotatedTransformerWidth =
        symbolBoxDimension(QStringLiteral("transformer"),
                           QStringLiteral("componentGlyphWidth"), 90);
    const double rotatedTransformerHeight =
        symbolBoxDimension(QStringLiteral("transformer"),
                           QStringLiteral("componentGlyphHeight"), 90);
    const double piLineHorizontalWidth = symbolBoxDimension(
        QStringLiteral("line"), QStringLiteral("componentGlyphWidth"), 0);
    const double piLineHorizontalHeight = symbolBoxDimension(
        QStringLiteral("line"), QStringLiteral("componentGlyphHeight"), 0);
    const double piLineVerticalWidth = symbolBoxDimension(
        QStringLiteral("line"), QStringLiteral("componentGlyphWidth"), 90);
    const double piLineVerticalHeight = symbolBoxDimension(
        QStringLiteral("line"), QStringLiteral("componentGlyphHeight"), 90);
    const QPointF horizontalTransformerPort =
        symbolPortOffset(QStringLiteral("transformer"), 0, 0);
    const QPointF verticalTransformerPort =
        symbolPortOffset(QStringLiteral("transformer"), 90, 0);
    const bool symbolAxesCorrect =
        symbolUrlFor(QStringLiteral("resistor"), 0) ==
            QStringLiteral("iec_resistor_horizontal") &&
        symbolUrlFor(QStringLiteral("resistor"), 90) ==
            QStringLiteral("iec_resistor_vertical") &&
        symbolUrlFor(QStringLiteral("generator"), 0) ==
            QStringLiteral("iec_generator_vertical") &&
        symbolUrlFor(QStringLiteral("generator"), 90) ==
            QStringLiteral("iec_generator_horizontal") &&
        symbolUrlFor(QStringLiteral("transformer"), 0) ==
            QStringLiteral("iec_transformer_horizontal") &&
        symbolUrlFor(QStringLiteral("transformer"), 90) ==
            QStringLiteral("iec_transformer_vertical") &&
        symbolUrlFor(QStringLiteral("line"), 0) ==
            QStringLiteral("iec_pi_line_horizontal") &&
        symbolUrlFor(QStringLiteral("line"), 90) ==
            QStringLiteral("iec_pi_line_vertical") &&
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
        symbolSide(QStringLiteral("line"), 0, 0) == 0 &&
        symbolSide(QStringLiteral("line"), 0, 1) == 1 &&
        symbolSide(QStringLiteral("line"), 90, 0) == 2 &&
        symbolSide(QStringLiteral("line"), 90, 1) == 3 &&
        std::abs(transformerGlyphWidth - 100.0 * guiBlockSizeScale) < 1e-9 &&
        std::abs(transformerGlyphHeight - 100.0 * guiBlockSizeScale) < 1e-9 &&
        std::abs(rotatedTransformerWidth - transformerGlyphHeight) < 1e-9 &&
        std::abs(rotatedTransformerHeight - transformerGlyphWidth) < 1e-9 &&
        std::abs(piLineHorizontalWidth - 100.0 * guiBlockSizeScale) < 1e-9 &&
        std::abs(piLineHorizontalHeight - 20.0 * guiBlockSizeScale) < 1e-9 &&
        std::abs(piLineVerticalWidth - 20.0 * guiBlockSizeScale) < 1e-9 &&
        std::abs(piLineVerticalHeight - 100.0 * guiBlockSizeScale) < 1e-9 &&
        horizontalTransformerPort.x() < 0.0 &&
        std::abs(horizontalTransformerPort.x() + 50.0 * guiBlockSizeScale) <
            1e-9 &&
        std::abs(horizontalTransformerPort.y()) < 1e-9 &&
        std::abs(verticalTransformerPort.x()) < 1e-9 &&
        std::abs(verticalTransformerPort.y() + 50.0 * guiBlockSizeScale) <
            1e-9 &&
        symbolSide(QStringLiteral("generator"), 0, 0) == 2 &&
        symbolSide(QStringLiteral("generator"), 0, 1) == 3 &&
        symbolSide(QStringLiteral("generator"), 90, 0) == 1 &&
        symbolSide(QStringLiteral("generator"), 90, 1) == 0;
    if (!symbolAxesCorrect) {
      const auto axisDiagnostic = [&](const QString &kind) {
        return QStringLiteral("%1 assets=%2/%3, sides=%4/%5,%6/%7")
            .arg(kind)
            .arg(symbolUrlFor(kind, 0), symbolUrlFor(kind, 90))
            .arg(symbolSide(kind, 0, 0))
            .arg(symbolSide(kind, 0, 1))
            .arg(symbolSide(kind, 90, 0))
            .arg(symbolSide(kind, 90, 1));
      };
      failures.push_back(
          QStringLiteral(
              "IEC terminal/artwork axis mismatch: %1; %2; %3; %4; "
              "transformer dimensions=%5x%6/%7x%8, PiLine=%9x%10/%11x%12, "
              "transformer port offsets=%13/%14")
              .arg(axisDiagnostic(QStringLiteral("resistor")),
                   axisDiagnostic(QStringLiteral("load")),
                   axisDiagnostic(QStringLiteral("generator")),
                   axisDiagnostic(QStringLiteral("transformer")))
              .arg(transformerGlyphWidth)
              .arg(transformerGlyphHeight)
              .arg(rotatedTransformerWidth)
              .arg(rotatedTransformerHeight)
              .arg(piLineHorizontalWidth)
              .arg(piLineHorizontalHeight)
              .arg(piLineVerticalWidth)
              .arg(piLineVerticalHeight)
              .arg(horizontalTransformerPort.x())
              .arg(verticalTransformerPort.y()));
    }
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
    bool repeatedBenchmarkLayoutVerified = false;
    for (const QString &templateId :
         {QStringLiteral("ieee39"), QStringLiteral("ieee118"),
          QStringLiteral("ieee9-pf")}) {
      controller.setTemplateId(templateId);
      // Let the canvas consume the template/configuration signals before
      // reading its scene dimensions or starting the layout. Otherwise a
      // rapid benchmark switch can request layout with the previous case's
      // viewport state.
      QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
      controller.autoLayoutAsync(
          QStringLiteral("Quadratic"),
          canvas ? canvas->property("sceneWidth").toDouble() : 1600.0,
          canvas ? canvas->property("sceneHeight").toDouble() : 900.0);
      const bool isIeee9 = templateId == QStringLiteral("ieee9-pf");
      const auto layoutDeadline =
          std::chrono::steady_clock::now() + std::chrono::seconds(20);
      while (!isIeee9 && controller.layouting() &&
             std::chrono::steady_clock::now() < layoutDeadline) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
      }
      QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
      if (!isIeee9 && controller.layouting())
        failures.push_back(
            QStringLiteral(
                "Auto layout did not finish within 20 seconds for %1.")
                .arg(templateId));
      const QVariantMap config = controller.configuration();
      const qsizetype expectedBuses =
          isIeee9 ? config.value(QStringLiteral("layoutBuses")).toList().size()
                  : config.value(QStringLiteral("buses")).toList().size();
      bool busRectanglesSeparated = true;
      bool componentRectanglesSeparated = true;
      bool componentsHaveLayout = true;
      bool componentOrientationsCorrect = true;
      bool benchmarkRoutesComplete = true;
      QStringList missingComponentIds;
      QString firstBusCollision;
      QString firstComponentCollision;
      const double sceneWidth =
          canvas ? canvas->property("sceneWidth").toDouble() : 1600.0;
      const double sceneHeight =
          canvas ? canvas->property("sceneHeight").toDouble() : 900.0;
      if (!isIeee9) {
        const QVariantList buses =
            config.value(QStringLiteral("buses")).toList();
        const QVariantMap positions =
            config.value(QStringLiteral("diagramPositions")).toMap();
        QVariantList componentPoints;
        const QVariantMap benchmarkRoutes =
            config.value(QStringLiteral("diagramRoutes")).toMap();
        for (auto route = benchmarkRoutes.cbegin();
             route != benchmarkRoutes.cend(); ++route) {
          if (route.value().toList().size() < 2) {
            benchmarkRoutesComplete = false;
            break;
          }
        }
        const double profileWidth =
            config.value(QStringLiteral("diagramCanvasWidth")).toDouble();
        const double profileHeight =
            config.value(QStringLiteral("diagramCanvasHeight")).toDouble();
        const auto componentWidth = [](const QVariantMap &component) {
          return std::abs(
                     component.value(QStringLiteral("rotationDeg")).toInt()) %
                             180 ==
                         90
                     ? 40.0
                     : 86.0;
        };
        const auto componentHeight = [](const QVariantMap &component) {
          return std::abs(
                     component.value(QStringLiteral("rotationDeg")).toInt()) %
                             180 ==
                         90
                     ? 86.0
                     : 40.0;
        };
        for (const QString &group :
             {QStringLiteral("lines"), QStringLiteral("transformers"),
              QStringLiteral("generators"), QStringLiteral("loads")}) {
          for (const QVariant &value : config.value(group).toList()) {
            const QString id =
                value.toMap().value(QStringLiteral("id")).toString();
            QVariantMap point = positions.value(id).toMap();
            if (point.isEmpty()) {
              componentsHaveLayout = false;
              if (missingComponentIds.size() < 5)
                missingComponentIds.push_back(id);
              continue;
            }
            const QVariantMap component = value.toMap();
            int expectedRotation = 0;
            if (group == QStringLiteral("loads") ||
                group == QStringLiteral("generators")) {
              const QString busId =
                  component.value(QStringLiteral("bus")).toString();
              const auto bus = std::find_if(
                  buses.cbegin(), buses.cend(), [&](const QVariant &value) {
                    return value.toMap()
                               .value(QStringLiteral("id"))
                               .toString() == busId;
                  });
              if (bus == buses.cend()) {
                componentOrientationsCorrect = false;
              } else {
                const QVariantMap busPosition = bus->toMap();
                const double dx =
                    (busPosition.value(QStringLiteral("x")).toDouble() -
                     point.value(QStringLiteral("x")).toDouble()) *
                    profileWidth;
                const double dy =
                    (busPosition.value(QStringLiteral("y")).toDouble() -
                     point.value(QStringLiteral("y")).toDouble()) *
                    profileHeight;
                const bool verticalBranch = std::abs(dy) > std::abs(dx);
                const bool verticalArtwork =
                    group == QStringLiteral("generators");
                expectedRotation = verticalBranch == verticalArtwork ? 0 : 90;
              }
            }
            if (group == QStringLiteral("lines") ||
                group == QStringLiteral("transformers")) {
              QVariantMap fromBus, toBus;
              for (const QVariant &busValue : buses) {
                const QVariantMap bus = busValue.toMap();
                const QString busId =
                    bus.value(QStringLiteral("id")).toString();
                if (busId == component.value(QStringLiteral("from")).toString())
                  fromBus = bus;
                if (busId == component.value(QStringLiteral("to")).toString())
                  toBus = bus;
              }
              if (fromBus.isEmpty() || toBus.isEmpty()) {
                componentOrientationsCorrect = false;
              } else {
                const double dx = toBus.value(QStringLiteral("x")).toDouble() -
                                  fromBus.value(QStringLiteral("x")).toDouble();
                const double dy = toBus.value(QStringLiteral("y")).toDouble() -
                                  fromBus.value(QStringLiteral("y")).toDouble();
                expectedRotation =
                    std::abs(dy) * profileHeight > std::abs(dx) * profileWidth
                        ? 90
                        : 0;
              }
            }
            if (std::abs(point.value(QStringLiteral("rotationDeg")).toInt()) %
                    180 !=
                expectedRotation)
              componentOrientationsCorrect = false;
            QVariantList connectedBusIds;
            for (const QString &field :
                 {QStringLiteral("bus"), QStringLiteral("from"),
                  QStringLiteral("to")}) {
              const QString busId = component.value(field).toString().trimmed();
              if (!busId.isEmpty())
                connectedBusIds.push_back(busId);
            }
            for (const QVariant &connection :
                 component.value(QStringLiteral("connections")).toList()) {
              const QString busId = connection.toString().trimmed();
              if (!busId.isEmpty() && !connectedBusIds.contains(busId))
                connectedBusIds.push_back(busId);
            }
            point.insert(QStringLiteral("id"), id);
            point.insert(QStringLiteral("connectedBusIds"), connectedBusIds);
            componentPoints.push_back(point);
          }
        }
        const QVariantMap sourcePoint =
            positions.value(QStringLiteral("source")).toMap();
        if (!sourcePoint.isEmpty()) {
          QVariantMap point = sourcePoint;
          point.insert(QStringLiteral("id"), QStringLiteral("source"));
          point.insert(QStringLiteral("connectedBusIds"),
                       QVariantList{config.value(QStringLiteral("sourceBus"))});
          componentPoints.push_back(point);
        } else {
          componentsHaveLayout = false;
        }
        for (qsizetype i = 0; i < buses.size(); ++i) {
          const QVariantMap first = buses[i].toMap();
          for (qsizetype j = i + 1; j < buses.size(); ++j) {
            const QVariantMap second = buses[j].toMap();
            const bool overlapsX =
                std::abs(first.value(QStringLiteral("x")).toDouble() -
                         second.value(QStringLiteral("x")).toDouble()) *
                    sceneWidth <
                112.0;
            const bool overlapsY =
                std::abs(first.value(QStringLiteral("y")).toDouble() -
                         second.value(QStringLiteral("y")).toDouble()) *
                    sceneHeight <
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
                             sceneWidth)
                        .arg(std::abs(
                                 first.value(QStringLiteral("y")).toDouble() -
                                 second.value(QStringLiteral("y")).toDouble()) *
                             sceneHeight);
            }
          }
          for (const QVariant &componentValue : componentPoints) {
            const QVariantMap component = componentValue.toMap();
            if (component.value(QStringLiteral("connectedBusIds"))
                    .toList()
                    .contains(first.value(QStringLiteral("id"))))
              continue;
            const bool overlapsBusX =
                std::abs(first.value(QStringLiteral("x")).toDouble() -
                         component.value(QStringLiteral("x")).toDouble()) *
                    sceneWidth <
                componentWidth(component) / 2.0 + 56.0;
            const bool overlapsBusY =
                std::abs(first.value(QStringLiteral("y")).toDouble() -
                         component.value(QStringLiteral("y")).toDouble()) *
                    sceneHeight <
                componentHeight(component) / 2.0 + 26.0;
            if (overlapsBusX && overlapsBusY) {
              componentRectanglesSeparated = false;
              if (firstComponentCollision.isEmpty())
                firstComponentCollision =
                    QStringLiteral("%1/%2@%3x%4")
                        .arg(first.value(QStringLiteral("id")).toString(),
                             component.value(QStringLiteral("id")).toString())
                        .arg(std::abs(
                                 first.value(QStringLiteral("x")).toDouble() -
                                 component.value(QStringLiteral("x"))
                                     .toDouble()) *
                             sceneWidth)
                        .arg(std::abs(
                                 first.value(QStringLiteral("y")).toDouble() -
                                 component.value(QStringLiteral("y"))
                                     .toDouble()) *
                             sceneHeight);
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
                    sceneWidth <
                (componentWidth(first) + componentWidth(second)) / 2.0;
            const bool overlapsY =
                std::abs(first.value(QStringLiteral("y")).toDouble() -
                         second.value(QStringLiteral("y")).toDouble()) *
                    sceneHeight <
                (componentHeight(first) + componentHeight(second)) / 2.0;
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
                     componentOrientationsCorrect && benchmarkRoutesComplete &&
                     sceneWidth >= (templateId == QStringLiteral("ieee118")
                                        ? 5720
                                        : 3640) &&
                     sceneHeight >= (templateId == QStringLiteral("ieee118")
                                         ? 3960
                                         : 2160) &&
                     canvas->property("viewportTiled").toBool() &&
                     canvas->width() < sceneWidth &&
                     canvas->height() < sceneHeight &&
                     canvas->width() * canvas->height() <
                         sceneWidth * sceneHeight / 2.0 &&
                     canvas->property("overviewComponentCount").toInt() >
                         expectedBuses &&
                     busRepeater->property("count").toInt() == 0 &&
                     componentRepeater->property("count").toInt() == 0);
      if (!canvasReady)
        failures.push_back(
            QStringLiteral("%1 (%2x%3, %4 blocks, buses=%5, visible=%6, "
                           "hit-area=%7, repeaters=%8/%9, buses-separated=%10, "
                           "components-present=%11, components-separated=%12, "
                           "orientations=%13, local-routes=%14, positions=%15, "
                           "routes=%16, missing=%17, "
                           "bus-collision=%16, component-collision=%17, "
                           "scene=%18x%19 config=%20x%21, layout-error=%22)")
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
                .arg(componentOrientationsCorrect)
                .arg(benchmarkRoutesComplete)
                .arg(config.value(QStringLiteral("diagramPositions"))
                         .toMap()
                         .size())
                .arg(config.value(QStringLiteral("diagramRoutes"))
                         .toMap()
                         .size())
                .arg(missingComponentIds.join(QLatin1Char(',')))
                .arg(firstBusCollision)
                .arg(firstComponentCollision)
                .arg(sceneWidth)
                .arg(sceneHeight)
                .arg(config.value(QStringLiteral("diagramCanvasWidth"))
                         .toDouble())
                .arg(config.value(QStringLiteral("diagramCanvasHeight"))
                         .toDouble())
                .arg(controller.errorDetails()));
      if (!canvasReady && templateId == QStringLiteral("ieee118")) {
        const QStringList recentLogs =
            controller.logs().mid(qMax(0, controller.logs().size() - 12));
        failures.push_back(
            QStringLiteral("IEEE118 layout trace (template=%1, layouting=%2, "
                           "buses=%3, lines=%4, positions=%5, routes=%6, "
                           "recent logs=%7)")
                .arg(controller.templateId())
                .arg(controller.layouting())
                .arg(config.value(QStringLiteral("buses")).toList().size())
                .arg(config.value(QStringLiteral("lines")).toList().size())
                .arg(config.value(QStringLiteral("diagramPositions"))
                         .toMap()
                         .size())
                .arg(config.value(QStringLiteral("diagramRoutes"))
                         .toMap()
                         .size())
                .arg(recentLogs.join(QStringLiteral(" | "))));
      }
      if (templateId == QStringLiteral("ieee118") &&
          !repeatedBenchmarkLayoutVerified && canvas) {
        controller.autoLayoutAsync(QStringLiteral("Legacy mode ignored"),
                                   canvas->property("sceneWidth").toDouble(),
                                   canvas->property("sceneHeight").toDouble());
        const auto repeatDeadline =
            std::chrono::steady_clock::now() + std::chrono::seconds(20);
        while (controller.layouting() &&
               std::chrono::steady_clock::now() < repeatDeadline) {
          QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
          std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
        const QVariantMap repeated = controller.configuration();
        const bool stable =
            !controller.layouting() &&
            repeated.value(QStringLiteral("buses")) ==
                config.value(QStringLiteral("buses")) &&
            repeated.value(QStringLiteral("diagramPositions")) ==
                config.value(QStringLiteral("diagramPositions")) &&
            repeated.value(QStringLiteral("diagramRoutes")) ==
                config.value(QStringLiteral("diagramRoutes")) &&
            repeated.value(QStringLiteral("diagramCanvasWidth")) ==
                config.value(QStringLiteral("diagramCanvasWidth")) &&
            repeated.value(QStringLiteral("diagramCanvasHeight")) ==
                config.value(QStringLiteral("diagramCanvasHeight"));
        if (!stable)
          failures.push_back(QStringLiteral(
              "IEEE118 auto layout changed on an identical repeated request."));
        repeatedBenchmarkLayoutVerified = true;
      }
    }
    controller.loadCimDemo(QStringLiteral("ieee118"));
    controller.autoLayoutAsync(
        QStringLiteral("Quadratic"),
        canvas ? canvas->property("sceneWidth").toDouble() : 1600.0,
        canvas ? canvas->property("sceneHeight").toDouble() : 900.0);
    const auto importedLayoutDeadline =
        std::chrono::steady_clock::now() + std::chrono::seconds(20);
    while (controller.layouting() &&
           std::chrono::steady_clock::now() < importedLayoutDeadline) {
      QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    const QVariantMap importedLayoutConfig = controller.configuration();
    const QVariantList importedBuses =
        importedLayoutConfig.value(QStringLiteral("buses")).toList();
    const QVariantMap importedPositions =
        importedLayoutConfig.value(QStringLiteral("diagramPositions")).toMap();
    const double importedSceneWidth =
        importedLayoutConfig.value(QStringLiteral("diagramCanvasWidth"))
            .toDouble();
    const double importedSceneHeight =
        importedLayoutConfig.value(QStringLiteral("diagramCanvasHeight"))
            .toDouble();
    bool importedBusesSeparated =
        importedSceneWidth > 0.0 && importedSceneHeight > 0.0;
    for (qsizetype first = 0; first < importedBuses.size(); ++first) {
      const QVariantMap firstBus = importedBuses[first].toMap();
      for (qsizetype second = first + 1; second < importedBuses.size();
           ++second) {
        const QVariantMap secondBus = importedBuses[second].toMap();
        const bool overlapsX =
            std::abs(firstBus.value(QStringLiteral("x")).toDouble() -
                     secondBus.value(QStringLiteral("x")).toDouble()) *
                importedSceneWidth <
            112.0;
        const bool overlapsY =
            std::abs(firstBus.value(QStringLiteral("y")).toDouble() -
                     secondBus.value(QStringLiteral("y")).toDouble()) *
                importedSceneHeight <
            52.0;
        if (overlapsX && overlapsY)
          importedBusesSeparated = false;
      }
    }
    const bool importedGridLayoutReady =
        !controller.layouting() &&
        controller.templateId() == QStringLiteral("cim-import") &&
        importedBuses.size() == 118 && importedPositions.size() >= 200 &&
        importedLayoutConfig.value(QStringLiteral("diagramRoutes"))
                .toMap()
                .size() >= 200 &&
        importedBusesSeparated;
    if (!importedGridLayoutReady)
      failures.push_back(
          QStringLiteral("imported IEEE118 layout (buses=%1, positions=%2, "
                         "routes=%3, separated=%4, busy=%5, error=%6)")
              .arg(importedBuses.size())
              .arg(importedPositions.size())
              .arg(importedLayoutConfig.value(QStringLiteral("diagramRoutes"))
                       .toMap()
                       .size())
              .arg(importedBusesSeparated)
              .arg(controller.layouting())
              .arg(controller.errorDetails()));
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
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    QObject *startupErrorDialog =
        engine.rootObjects().first()->findChild<QObject *>(
            QStringLiteral("simulationErrorDialog"));
    const bool freshStartupIdle =
        controller.templateId() == QStringLiteral("emt3-canvas") &&
        controller.mode() == QStringLiteral("EMT") && !controller.running() &&
        controller.configuration()
            .value(QStringLiteral("buses"))
            .toList()
            .isEmpty() &&
        controller.errorTitle().isEmpty() && startupErrorDialog &&
        !startupErrorDialog->property("visible").toBool();
    QObject *recoveryDialog =
        engine.rootObjects().first()->findChild<QObject *>(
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
    QObject *loadBuiltInMenu = simulationMenu
                                   ? simulationMenu->findChild<QObject *>(
                                         QStringLiteral("loadBuiltInMenu"))
                                   : nullptr;
    QObject *importGridMenuItem =
        simulationMenu ? simulationMenu->findChild<QObject *>(
                             QStringLiteral("importGridMenuItem"))
                       : nullptr;
    simulationMenuReady =
        simulationMenu && simulationMenu->property("visible").toBool() &&
        loadBuiltInMenu && importGridMenuItem && canvas && canvas->isVisible();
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
    controller.setSymbolStyle(QStringLiteral("Rectangle"));
    controller.setTemplateId(QStringLiteral("ieee9-pf"));
    QCoreApplication::processEvents();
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
    controller.setSymbolStyle(originalCanvasTestSymbolStyle);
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
          QTest::keyClick(
              targetWindow,
              static_cast<Qt::Key>(Qt::Key_0 + character.digitValue()));
        } else if (character.isLetter()) {
          const int offset = character.toLower().unicode() - 'a';
          QTest::keyClick(
              targetWindow, static_cast<Qt::Key>(Qt::Key_A + offset),
              character.isUpper() ? Qt::ShiftModifier : Qt::NoModifier);
        } else if (character == QLatin1Char(' ')) {
          QTest::keyClick(targetWindow, Qt::Key_Space);
        } else if (character == QLatin1Char('.')) {
          QTest::keyClick(targetWindow, Qt::Key_Period);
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
          QTest::keyClick(
              targetWindow,
              static_cast<Qt::Key>(Qt::Key_0 + character.digitValue()));
        else if (character == QLatin1Char('.'))
          QTest::keyClick(targetWindow, Qt::Key_Period);
      }
      QCoreApplication::processEvents();
      const bool edited = editor->property("text").toString() == replacement;
      QTest::keyClick(targetWindow, Qt::Key_Return);
      QCoreApplication::processEvents();
      return edited;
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
    const bool endEventTimeWasEntered =
        loadStepEventIndex == 0 &&
        editTextAndEnter(window, eventTimeEditor,
                         QString::number(eventDuration, 'g', 9));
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
    const bool eventTimeWasEdited =
        loadStepEventIndex == 0 &&
        editTextAndEscape(window, eventTimeEditor, QStringLiteral("0.012"));
    const bool eventValueWasEdited =
        loadStepEventIndex == 0 &&
        editTextAndEscape(window, eventValueEditor, QStringLiteral("1234"));
    const QVariantList eventsAfterCancel =
        controller.configuration().value(QStringLiteral("events")).toList();
    const QVariantMap restoredLoadStep =
        eventsAfterCancel.isEmpty() ? QVariantMap{}
                                    : eventsAfterCancel.first().toMap();
    const bool eventTimeEscapeCancels =
        eventTimeEditor && eventTimeWasEdited &&
        std::abs(
            restoredLoadStep.value(QStringLiteral("timeSeconds")).toDouble() -
            initialEventTime) < 1e-15 &&
        std::abs(eventTimeEditor->property("text").toString().toDouble() -
                 initialEventTime) < 1e-15;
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
               QStringLiteral("parameterTableDock"),
               Qt::FindChildrenRecursively))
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
    for (const QVariant &value : std::as_const(libraryEntries)) {
      const QVariantMap entry = value.toMap();
      libraryHasIeee39 =
          libraryHasIeee39 ||
          (entry.value(QStringLiteral("templateId")).toString() ==
               QStringLiteral("ieee39") &&
           entry.value(QStringLiteral("availableModes"))
                   .toStringList()
                   .size() == 3);
      libraryHasIeee118 =
          libraryHasIeee118 ||
          (entry.value(QStringLiteral("templateId")).toString() ==
               QStringLiteral("ieee118") &&
           entry.value(QStringLiteral("busCount")).toInt() == 118);
    }
    QObject *networkLibrary = window
                                  ? window->findChild<QObject *>(
                                        QStringLiteral("networkLibraryWindow"))
                                  : nullptr;
    if (window)
      QMetaObject::invokeMethod(window, "refreshNetworkLibrary");
    QCoreApplication::processEvents();
    bool networkLibrarySearchWorks = false;
    bool networkLibraryModeFilterWorks = false;
    if (window) {
      window->setProperty("networkLibraryCategory", QStringLiteral("Examples"));
      window->setProperty("networkLibraryModeFilter",
                          QStringLiteral("Any mode"));
      window->setProperty("networkLibrarySearch", QStringLiteral("IEEE 118"));
      QVariant searchMatches;
      const bool searchInvoked =
          QMetaObject::invokeMethod(window, "filteredNetworkLibraryEntries",
                                    Q_RETURN_ARG(QVariant, searchMatches));
      const QVariantList searchedEntries = searchMatches.toList();
      networkLibrarySearchWorks =
          searchInvoked && searchedEntries.size() == 1 &&
          searchedEntries.first()
                  .toMap()
                  .value(QStringLiteral("templateId"))
                  .toString() == QStringLiteral("ieee118");
      window->setProperty("networkLibrarySearch", QString{});
      window->setProperty("networkLibraryModeFilter", QStringLiteral("DP"));
      QVariant modeMatches;
      const bool modeFilterInvoked =
          QMetaObject::invokeMethod(window, "filteredNetworkLibraryEntries",
                                    Q_RETURN_ARG(QVariant, modeMatches));
      const QVariantList dynamicExamples = modeMatches.toList();
      networkLibraryModeFilterWorks =
          modeFilterInvoked && !dynamicExamples.isEmpty() &&
          std::all_of(
              dynamicExamples.cbegin(), dynamicExamples.cend(),
              [](const QVariant &value) {
                const QVariantMap entry = value.toMap();
                return entry.value(QStringLiteral("availableModes"))
                           .toStringList()
                           .contains(QStringLiteral("DP")) &&
                       entry.value(QStringLiteral("templateId")).toString() !=
                           QStringLiteral("ieee9-pf");
              });
      window->setProperty("networkLibraryModeFilter",
                          QStringLiteral("Any mode"));
    }
    QObject *networkLibraryList =
        networkLibrary ? networkLibrary->findChild<QObject *>(
                             QStringLiteral("networkLibraryList"))
                       : nullptr;
    const bool networkLibraryDataReady =
        networkLibrary && networkLibraryList &&
        networkLibraryList->property("count").toInt() >= 4 &&
        libraryHasIeee39 && libraryHasIeee118 && networkLibrarySearchWorks &&
        networkLibraryModeFilterWorks;
    QTemporaryDir libraryProjectsDirectory;
    bool myNetworkIndexed = false;
    bool importedNetworkIndexed = false;
    if (libraryProjectsDirectory.isValid()) {
      GuiController savedLibraryController;
      savedLibraryController.createStarterModel();
      const QString savedLibraryPath =
          libraryProjectsDirectory.filePath(QStringLiteral("starter.sim"));
      const bool starterSaved = savedLibraryController.saveCase(
          QUrl::fromLocalFile(savedLibraryPath));
      for (const QVariant &value :
           savedLibraryController.networkLibraryEntries()) {
        const QVariantMap entry = value.toMap();
        myNetworkIndexed =
            myNetworkIndexed ||
            (entry.value(QStringLiteral("path")).toString() ==
                 savedLibraryPath &&
             entry.value(QStringLiteral("category")).toString() ==
                 QStringLiteral("My Networks") &&
             entry.value(QStringLiteral("busCount")).toInt() == 2 &&
             entry.value(QStringLiteral("availableModes"))
                     .toStringList()
                     .size() == 3);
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
                     .size() == 3);
      }
      importedNetworkIndexed = importedRestored && importedNetworkIndexed;
    }
    const bool networkLibraryPersistenceReady =
        myNetworkIndexed && importedNetworkIndexed;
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
    const QVariantList componentCatalog = controller.emt3Components();
    const int catalogCount = componentCatalog.size();
    QSet<QString> primaryPhysicalTypes;
    int primaryCount = 0;
    int ssnPaletteCount = 0;
    bool uniquePrimaryPhysicalTypes = true;
    bool registryCoverageReady = true;
    for (const QVariant &entry : componentCatalog) {
      const QVariantMap descriptor = entry.toMap();
      const QString dpSsnModel =
          descriptor.value(QStringLiteral("dpSsnModel")).toString();
      const QString emtSsnModel =
          descriptor.value(QStringLiteral("emtSsnModel")).toString();
      if (!dpSsnModel.isEmpty() && !emtSsnModel.isEmpty())
        ++ssnPaletteCount;
      registryCoverageReady =
          registryCoverageReady &&
          (dpSsnModel.isEmpty() ||
           dpSsnModel.startsWith(QStringLiteral("DP::Ph3::SSN::")) ||
           (descriptor.value(QStringLiteral("kind")).toString() ==
                QStringLiteral("vsi-state-space") &&
            dpSsnModel ==
                QStringLiteral("DP::Ph3::AvVoltSourceInverterStateSpace")));
      if (!descriptor.value(QStringLiteral("primaryPalette")).toBool())
        continue;
      ++primaryCount;
      const QString physicalType =
          descriptor.value(QStringLiteral("physicalType")).toString();
      if (physicalType.isEmpty() || primaryPhysicalTypes.contains(physicalType))
        uniquePrimaryPhysicalTypes = false;
      registryCoverageReady = registryCoverageReady &&
                              !descriptor.value(QStringLiteral("paletteGroup"))
                                   .toString()
                                   .isEmpty();
      primaryPhysicalTypes.insert(physicalType);
    }
    const int defaultPaletteCount =
        palette ? palette->property("count").toInt() : 0;
    const bool physicalPaletteReady =
        palette && canvas && primaryCount == 14 && uniquePrimaryPhysicalTypes &&
        registryCoverageReady && defaultPaletteCount == primaryCount + 1 &&
        findVisualItem(window->contentItem(),
                       QStringLiteral("componentPaletteBlock-bus")) &&
        window->findChild<QObject *>(
            QStringLiteral("advancedModelVariantsSwitch"));
    const bool advancedPaletteEnabled = QMetaObject::invokeMethod(
        window, "setAdvancedPaletteVisible", Q_ARG(QVariant, QVariant(true)));
    QCoreApplication::processEvents();
    const bool advancedPaletteReady =
        advancedPaletteEnabled && palette &&
        palette->property("count").toInt() == ssnPaletteCount + 1;
    const bool paletteReady = physicalPaletteReady && advancedPaletteReady;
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
    const int uiLoadStepIndex =
        controller.addCanvasEvent(QStringLiteral("load-step"));
    const int uiSetpointIndex =
        controller.addCanvasEvent(QStringLiteral("setpoint"));
    const int uiSwitchIndex =
        controller.addCanvasEvent(QStringLiteral("switch"));
    const int initialUiEventCount = controller.configuration()
                                        .value(QStringLiteral("events"))
                                        .toList()
                                        .size() -
                                    3;
    if (eventsPopup && !eventsPopup->property("visible").toBool() &&
        eventsButton)
      QMetaObject::invokeMethod(eventsButton, "click");
    QCoreApplication::processEvents();
    QQuickItem *uiLoadValueEditor =
        window ? findVisualItem(
                     window->contentItem(),
                     QStringLiteral("canvasEventValue_%1").arg(uiLoadStepIndex))
               : nullptr;
    const QVariantList initialUiEvents =
        controller.configuration().value(QStringLiteral("events")).toList();
    const double initialUiLoadValue = initialUiEvents.size() > 0
                                          ? initialUiEvents[0]
                                                .toMap()
                                                .value(QStringLiteral("value"))
                                                .toDouble()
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
        window ? findVisualItem(window->contentItem(),
                                QStringLiteral("canvasEventParameter_%1")
                                    .arg(uiSetpointIndex))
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
      const QPointF switchCenter = uiSwitchToggle->mapToScene(QPointF(
          uiSwitchToggle->width() / 2.0, uiSwitchToggle->height() / 2.0));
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
    if (QObject *popup = window ? window->findChild<QObject *>(
                                      QStringLiteral("settingsPopup"))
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
      return parameterWindow
                 ? findVisualItem(parameterWindow->contentItem(),
                                  parameterValueObjectName)
                 : nullptr;
    };
    QQuickItem *parameterValue = findParameterValue();
    const bool parameterInputFound = parameterValue != nullptr;
    QQuickItem *parameterCell =
        parameterWindow
            ? findVisualItem(parameterWindow->contentItem(),
                             QStringLiteral("parameterTableCell_%1_inductanceH")
                                 .arg(ssnInductor))
            : nullptr;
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
      if (parameterCell)
        parameterCell->setProperty("editing", true);
      QCoreApplication::processEvents();
      // Entering edit mode can replace the delegate's TextField. Resolve the
      // current item after QML has processed that state change instead of
      // retaining a pointer to the pre-edit delegate.
      parameterValue = findParameterValue();
      if (parameterValue) {
        parameterValue->forceActiveFocus();
        QCoreApplication::processEvents();
        QTest::keyClick(parameterWindow, Qt::Key_A, Qt::ControlModifier);
        typeNumericText(QStringLiteral("0"));
        QTest::keyClick(parameterWindow, Qt::Key_Return);
        QCoreApplication::processEvents();
      }
    }
    const bool parameterInvalidSingleEditRejected =
        parameterValue &&
        std::abs(inductorValue(ssnInductor) - 0.002) < 1e-12 &&
        parameterValue->property("text").toString() == QStringLiteral("2");
    if (parameterValue) {
      parameterValue->forceActiveFocus();
      QCoreApplication::processEvents();
      QTest::keyClick(parameterWindow, Qt::Key_A, Qt::ControlModifier);
      typeNumericText(QStringLiteral("6"));
      QTest::qWait(500);
    }
    const bool parameterTypingDoesNotCommit =
        parameterValue && std::abs(inductorValue(ssnInductor) - 0.002) < 1e-12;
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
            ? findVisualItem(
                  parameterWindow->contentItem(),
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
      QTest::keyClick(parameterWindow, Qt::Key_A, Qt::ControlModifier);
      typeNumericText(QStringLiteral("0.25"));
      QTest::keyClick(parameterWindow, Qt::Key_Return);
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
      window->setProperty(
          "parameterTableSelection",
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
    QObject *bulkEditDialog =
        engine.rootObjects().first()->findChild<QObject *>(
            QStringLiteral("parameterBulkEditDialog"));
    QObject *bulkPreview = engine.rootObjects().first()->findChild<QObject *>(
        QStringLiteral("bulkParameterPreview"));
    const bool bulkEditPreviewReady =
        bulkEditButton && bulkEditButton->property("enabled").toBool() &&
        bulkEditDialog && bulkEditDialog->property("visible").toBool() &&
        bulkPreview &&
        bulkPreview->property("text").toString().contains(QChar(0x2192));
    if (bulkEditDialog)
      QMetaObject::invokeMethod(bulkEditDialog, "close");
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
        freshStartupIdle && simulationMenuReady && starterModelReady &&
        starterSimulationReady && ieee9TimingControlsReady &&
        configurationEscapeCancels && propertyEscapeCancels &&
        eventTimeEscapeCancels && eventValueEscapeCancels &&
        invalidEventTimesRejected && editableNetworkTimingControlsReady &&
        blankEmtTimingControlsReady && eventsPopoverReady &&
        settingsPopoverReady && invalidEmtCaseRejected &&
        canvasAppearanceApplied && paletteReady && topologyReady &&
        ssnBlocksReady && ratioFollowsWindingVoltages &&
        inconsistentRatioRejected && caseRoundTripPassed &&
        parameterTableBusTabReady && parameterTableLineTabReady &&
        networkLibraryDataReady && networkLibraryPersistenceReady &&
        parameterTableFitsWindow && bulkEditApplied &&
        parameterEngineeringLabelsReady &&
        parameterInductorEngineeringLabelReady &&
        parameterInitialEngineeringValueReady && parameterGfmEditCommits &&
        parameterInvalidSingleEditRejected && bulkEditUndoReady &&
        bulkEditRedoReady && invalidBulkEditRejected && bulkEditPreviewReady &&
        parameterTypingDoesNotCommit && parameterTabCommits &&
        parameterEnterCommits && parameterEscapeCancels &&
        parameterNoopCommitPreservesPrecisionReady && recoveryDialogReady &&
        !ssnImpedanceLoad.isEmpty() && !ssnPiLine.isEmpty() &&
        !ssnRlc.isEmpty() && !ssnGfm.isEmpty() && !gfl.isEmpty() &&
        !ssnGfl.isEmpty() && !ssnGflSplit.isEmpty() &&
        !averageDqVsi.isEmpty() && !transientStabilityGenerator.isEmpty() &&
        !stateSpaceVsi.isEmpty() && !reducedOrderVbrGenerator.isEmpty() &&
        !voltageControlVco.isEmpty() && contextLoadEventsReady &&
        contextGeneratorEventsReady && contextInverterEventsReady &&
        contextSwitchEventsReady && eventUiWorkflowsReady;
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
    const bool completePassed =
        passed && errorDialogReady && networkLibraryReady;
    QTextStream(stdout)
        << "Blank EMT canvas UI: " << (completePassed ? "passed" : "failed")
        << " (" << catalogCount << " EMT components, " << primaryCount
        << " registry-defined physical palette types; DP SSN mappings use Ph3 "
           "only; "
        << controller.configuration()
               .value(QStringLiteral("buses"))
               .toList()
               .size()
        << " connected buses; top timing controls IEEE9/editable/EMT "
        << (ieee9TimingControlsReady && editableNetworkTimingControlsReady &&
                    blankEmtTimingControlsReady
                ? "passed"
                : "failed")
        << "; Settings Escape restores the uncommitted timestep "
        << (configurationEscapeCancels ? "passed" : "failed")
        << "; Properties and Events Escape cancel edits "
        << (propertyEscapeCancels && eventTimeEscapeCancels &&
                    eventValueEscapeCancels
                ? "passed"
                : QStringLiteral("failed(property=%1,time=%2,value=%3)")
                      .arg(propertyEscapeCancels)
                      .arg(eventTimeEscapeCancels)
                      .arg(eventValueEscapeCancels))
        << "; event times at zero/end are rejected and reset "
        << (invalidEventTimesRejected ? "passed" : "failed")
        << "; Events and Settings popovers "
        << (eventsPopoverReady && settingsPopoverReady ? "passed" : "failed")
        << "; Simulation menu " << (simulationMenuReady ? "passed" : "failed")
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
        << "; startup recovery choice "
        << (recoveryDialogReady ? "present" : "missing")
        << "; parameter table fits without horizontal scrolling "
        << (parameterTableFitsWindow ? "passed" : "failed")
        << "; Parameter Overview engineering labels "
        << (parameterEngineeringLabelsReady &&
                    parameterInductorEngineeringLabelReady &&
                    parameterInitialEngineeringValueReady
                ? "passed"
                : "failed")
        << "; SSN GFM parameter edit "
        << (parameterGfmEditCommits ? "passed" : "failed")
        << "; invalid single-field inductance edit "
        << (parameterInvalidSingleEditRejected
                ? "rejected and reset"
                : QStringLiteral("failed(input=%1,cell=%2,text=%3,stored=%4)")
                      .arg(parameterInputFound)
                      .arg(parameterCell != nullptr)
                      .arg(parameterValue
                               ? parameterValue->property("text").toString()
                               : QStringLiteral("<missing>"))
                      .arg(inductorValue(ssnInductor), 0, 'g', 17))
        << "; bulk parameter edit, undo/redo and preview "
        << (bulkEditApplied && bulkEditUndoReady && bulkEditRedoReady &&
                    invalidBulkEditRejected && bulkEditPreviewReady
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
                      QStringLiteral(",field=%1)").arg(parameterInputFound))
        << "; unit-scaled no-op preserves stored precision "
        << (parameterNoopCommitPreservesPrecisionReady ? "passed" : "failed")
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
                    contextInverterEventsReady && contextSwitchEventsReady &&
                    eventUiWorkflowsReady
                ? "passed"
                : "failed")
        << " (load-step/setpoint/switch edits "
        << (eventUiWorkflowsReady ? "passed" : "failed") << ")"
        << "; full error popup/log " << (errorDialogReady ? "passed" : "failed")
        << ")\n";
    return completePassed ? EXIT_SUCCESS : EXIT_FAILURE;
  }
  if (app.arguments().contains(
          QStringLiteral("--verify-component-port-connection"))) {
    controller.setTemplateId(QStringLiteral("emt3-canvas"));
    const QString leftBus =
        controller.createComponent(QStringLiteral("bus"), 0.25, 0.50);
    const QString rightBus =
        controller.createComponent(QStringLiteral("bus"), 0.75, 0.50);
    const QString gfl =
        controller.createComponent(QStringLiteral("gfl"), 0.50, 0.40);
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    QQuickItem *componentItem =
        window ? findVisualItem(window->contentItem(),
                                QStringLiteral("networkComponent-%1").arg(gfl))
               : nullptr;
    QQuickItem *componentPortItem =
        window
            ? findVisualItem(
                  window->contentItem(),
                  QStringLiteral("networkComponentPortHitArea-%1-0").arg(gfl))
            : nullptr;
    QQuickItem *busItem =
        window ? findVisualItem(window->contentItem(),
                                QStringLiteral("networkBus-%1").arg(leftBus))
               : nullptr;
    QVariant blocksValue, offsetValue;
    const bool blocksRead = window && QMetaObject::invokeMethod(
                                          window, "componentBlocks",
                                          Q_RETURN_ARG(QVariant, blocksValue));
    QVariantMap gflBlock;
    for (const QVariant &entry : blocksValue.toList())
      if (entry.toMap().value(QStringLiteral("id")).toString() == gfl)
        gflBlock = entry.toMap();
    const bool offsetRead =
        window && !gflBlock.isEmpty() &&
        QMetaObject::invokeMethod(
            window, "componentPortOffset", Q_RETURN_ARG(QVariant, offsetValue),
            Q_ARG(QVariant, QVariant(gflBlock)), Q_ARG(QVariant, QVariant(0)),
            Q_ARG(QVariant, QVariant(1.0)));
    const QPointF componentPort =
        componentPortItem ? componentPortItem->mapToItem(
                                window->contentItem(),
                                QPointF(componentPortItem->width() / 2.0,
                                        componentPortItem->height() / 2.0))
                          : QPointF{};
    window->requestActivate();
    if (window && componentPortItem && offsetRead)
      QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                        componentPort.toPoint());
    QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
    QVariant pendingActiveValue, pendingIdValue;
    const bool pendingStateReadable =
        window &&
        QMetaObject::invokeMethod(window, "hasPendingWire",
                                  Q_RETURN_ARG(QVariant, pendingActiveValue)) &&
        QMetaObject::invokeMethod(window, "pendingWireComponentId",
                                  Q_RETURN_ARG(QVariant, pendingIdValue));
    const bool componentPortStartedWire = pendingStateReadable &&
                                          pendingActiveValue.toBool() &&
                                          pendingIdValue.toString() == gfl;
    QVariant markerX, markerY;
    QVariantMap busMap;
    for (const QVariant &entry :
         controller.configuration().value(QStringLiteral("buses")).toList())
      if (entry.toMap().value(QStringLiteral("id")).toString() == leftBus)
        busMap = entry.toMap();
    const bool markerReady =
        window && busItem && !busMap.isEmpty() &&
        QMetaObject::invokeMethod(
            window, "busPortMarkerX", Q_RETURN_ARG(QVariant, markerX),
            Q_ARG(QVariant, QVariant(busMap)), Q_ARG(QVariant, QVariant(2)),
            Q_ARG(QVariant, QVariant(busItem->width()))) &&
        QMetaObject::invokeMethod(
            window, "busPortMarkerY", Q_RETURN_ARG(QVariant, markerY),
            Q_ARG(QVariant, QVariant(busMap)), Q_ARG(QVariant, QVariant(2)),
            Q_ARG(QVariant, QVariant(busItem->height())));
    const QPointF busPort =
        markerReady
            ? busItem->mapToItem(window->contentItem(),
                                 QPointF(markerX.toReal(), markerY.toReal()))
            : QPointF{};
    if (window && busItem && componentPortStartedWire && markerReady)
      QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                        busPort.toPoint());
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    QVariantList components = controller.configuration()
                                  .value(QStringLiteral("emt3Components"))
                                  .toList();
    QString connectedBus;
    for (const QVariant &entry : components) {
      const QVariantMap component = entry.toMap();
      if (component.value(QStringLiteral("id")).toString() == gfl)
        connectedBus = component.value(QStringLiteral("connections"))
                           .toList()
                           .value(0)
                           .toString();
    }
    pendingActiveValue = false;
    const bool pendingCleared =
        window &&
        QMetaObject::invokeMethod(window, "hasPendingWire",
                                  Q_RETURN_ARG(QVariant, pendingActiveValue)) &&
        !pendingActiveValue.toBool();
    const bool connected = connectedBus == leftBus && pendingCleared;
    bool largeNetworkConnected = false;
    if (connected) {
      controller.setTemplateId(QStringLiteral("ieee39"));
      const auto layoutDeadline =
          std::chrono::steady_clock::now() + std::chrono::seconds(20);
      while (controller.layouting() &&
             std::chrono::steady_clock::now() < layoutDeadline) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
      }
      const QString largeBus =
          controller.createComponent(QStringLiteral("bus"), 0.95, 0.90);
      const QString largeGfl =
          controller.createComponent(QStringLiteral("ssn-gfl"), 0.95, 0.70);
      QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
      QVariant largeBlocksValue, largeOffsetValue, largeScaleValue;
      const bool largeSetup =
          !largeBus.isEmpty() && !largeGfl.isEmpty() &&
          QMetaObject::invokeMethod(window, "componentBlocks",
                                    Q_RETURN_ARG(QVariant, largeBlocksValue)) &&
          QMetaObject::invokeMethod(window, "canvasGlyphScale",
                                    Q_RETURN_ARG(QVariant, largeScaleValue));
      QVariantMap largeBlock, largeBusMap;
      for (const QVariant &entry : largeBlocksValue.toList())
        if (entry.toMap().value(QStringLiteral("id")).toString() == largeGfl)
          largeBlock = entry.toMap();
      for (const QVariant &entry :
           controller.configuration().value(QStringLiteral("buses")).toList())
        if (entry.toMap().value(QStringLiteral("id")).toString() == largeBus)
          largeBusMap = entry.toMap();
      const int busPortIndex = 2;
      const bool largePortsReady =
          largeSetup && !largeBlock.isEmpty() && !largeBusMap.isEmpty() &&
          QMetaObject::invokeMethod(window, "componentPortOffset",
                                    Q_RETURN_ARG(QVariant, largeOffsetValue),
                                    Q_ARG(QVariant, QVariant(largeBlock)),
                                    Q_ARG(QVariant, QVariant(0)),
                                    Q_ARG(QVariant, largeScaleValue));
      QVariant largeBusOffsetValue;
      const bool largeBusOffsetReady =
          largePortsReady &&
          QMetaObject::invokeMethod(window, "busPortOffset",
                                    Q_RETURN_ARG(QVariant, largeBusOffsetValue),
                                    Q_ARG(QVariant, QVariant(largeBusMap)),
                                    Q_ARG(QVariant, QVariant(busPortIndex)),
                                    Q_ARG(QVariant, largeScaleValue));
      auto *largeCanvas = findVisualItem(window->contentItem(),
                                         QStringLiteral("networkCanvas"));
      auto invokeLargeClick = [window](double x, double y) {
        QVariant handled;
        return QMetaObject::invokeMethod(window, "handleLargeNetworkClick",
                                         Q_RETURN_ARG(QVariant, handled),
                                         Q_ARG(QVariant, QVariant(x)),
                                         Q_ARG(QVariant, QVariant(y))) &&
               handled.toBool();
      };
      if (largeBusOffsetReady && largeCanvas) {
        const double scale = largeCanvas->property("scaleFactor").toDouble();
        const double originX = largeCanvas->property("viewOriginX").toDouble();
        const double originY = largeCanvas->property("viewOriginY").toDouble();
        const QPointF componentOffset = largeOffsetValue.value<QPointF>();
        const QPointF busOffset = largeBusOffsetValue.value<QPointF>();
        const double componentX =
            (largeBlock.value(QStringLiteral("x")).toDouble() *
                 largeCanvas->property("sceneWidth").toDouble() +
             componentOffset.x() - originX) *
            scale;
        const double componentY =
            (largeBlock.value(QStringLiteral("y")).toDouble() *
                 largeCanvas->property("sceneHeight").toDouble() +
             componentOffset.y() - originY) *
            scale;
        const double busX =
            (largeBusMap.value(QStringLiteral("x")).toDouble() *
                 largeCanvas->property("sceneWidth").toDouble() +
             busOffset.x() - originX) *
            scale;
        const double busY =
            (largeBusMap.value(QStringLiteral("y")).toDouble() *
                 largeCanvas->property("sceneHeight").toDouble() +
             busOffset.y() - originY) *
            scale;
        const bool largeWireStarted = invokeLargeClick(componentX, componentY);
        const bool largeBusClicked =
            largeWireStarted && invokeLargeClick(busX, busY);
        QVariantList largeComponents =
            controller.configuration()
                .value(QStringLiteral("emt3Components"))
                .toList();
        for (const QVariant &entry : largeComponents) {
          const QVariantMap component = entry.toMap();
          if (component.value(QStringLiteral("id")).toString() != largeGfl)
            continue;
          largeNetworkConnected =
              largeBusClicked && component.value(QStringLiteral("connections"))
                                         .toList()
                                         .value(0)
                                         .toString() == largeBus;
        }
      }
    }
    if (leftBus.isEmpty() || rightBus.isEmpty() || gfl.isEmpty() ||
        !blocksRead || !componentItem || !componentPortItem || !busItem ||
        !offsetRead || !componentPortStartedWire || !markerReady ||
        !connected || !largeNetworkConnected) {
      QTextStream(stderr)
          << "Component port connection verification failed: terminal item="
          << (componentPortItem != nullptr)
          << ", pending=" << componentPortStartedWire
          << ", bus port=" << markerReady << ", connected=" << connected
          << ", large-network=" << largeNetworkConnected << '\n';
      return EXIT_FAILURE;
    }
    QTextStream(stdout)
        << "Component port connection: GFL terminal and busbar midpoint clicks "
           "connected successfully on blank and large-network canvases\n";
    return EXIT_SUCCESS;
  }
  if (app.arguments().contains(
          QStringLiteral("--verify-layout-zoom-stress"))) {
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    if (!window) {
      QTextStream(stderr) << "Layout/zoom stress test has no GUI window.\n";
      return EXIT_FAILURE;
    }
    auto *networkCanvas = findVisualItem(window->contentItem(),
                                         QStringLiteral("networkCanvas"));
    if (!networkCanvas) {
      QTextStream(stderr) << "Layout/zoom stress test has no canvas item.\n";
      return EXIT_FAILURE;
    }
    networkCanvas->setProperty("profileStressPaint", true);
    window->show();
    const QList<QPair<QString, qsizetype>> fixtures{
        {QStringLiteral("ieee9-pf"), 9}, {QStringLiteral("ieee39"), 39},
        {QStringLiteral("ieee118"), 118}};
    QStringList reports;
    bool passed = true;
    for (const auto &fixture : fixtures) {
      qint64 layoutTransitions = 0;
      const QMetaObject::Connection transitionConnection = QObject::connect(
          &controller, &GuiController::layoutingChanged, &app,
          [&layoutTransitions]() { ++layoutTransitions; });
      QElapsedTimer heartbeatClock;
      heartbeatClock.start();
      qint64 previousHeartbeatMs = 0;
      qint64 maximumHeartbeatGapMs = 0;
      QTimer heartbeat;
      heartbeat.setInterval(10);
      QObject::connect(&heartbeat, &QTimer::timeout, &app,
                       [&heartbeatClock, &previousHeartbeatMs,
                        &maximumHeartbeatGapMs]() {
                         const qint64 now = heartbeatClock.elapsed();
                         maximumHeartbeatGapMs =
                             std::max(maximumHeartbeatGapMs,
                                      now - previousHeartbeatMs);
                         previousHeartbeatMs = now;
                       });
      heartbeat.start();
      QElapsedTimer layoutTimer;
      layoutTimer.start();
      controller.setTemplateId(fixture.first);
      QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
      QElapsedTimer requestBatchTimer;
      requestBatchTimer.start();
      bool interactionsInvoked = true;
      qint64 maximumInteractionMs = 0;
      qint64 maximumLayoutRequestMs = 0;
      qint64 maximumZoomInvocationMs = 0;
      qint64 maximumPanInvocationMs = 0;
      qint64 maximumEventPumpMs = 0;
      qint64 maximumCanvasPaintMs = 0;
      for (int request = 0; request < 20; ++request) {
        QElapsedTimer interactionTimer;
        interactionTimer.start();
        QElapsedTimer layoutRequestTimer;
        layoutRequestTimer.start();
        controller.autoLayoutAsync(QString(), 1600.0, 900.0);
        maximumLayoutRequestMs =
            std::max(maximumLayoutRequestMs, layoutRequestTimer.elapsed());
        const double zoom = request % 2 == 0 ? 1.2 : 1.0 / 1.2;
        const double centerX = 0.25 + (request % 5) * 0.125;
        const double centerY = 0.25 + ((request * 3) % 5) * 0.125;
        QElapsedTimer zoomTimer;
        zoomTimer.start();
        const bool zoomInvoked = QMetaObject::invokeMethod(
            window, "zoomCanvas", Q_ARG(QVariant, QVariant(zoom)));
        maximumZoomInvocationMs =
            std::max(maximumZoomInvocationMs, zoomTimer.elapsed());
        QElapsedTimer panTimer;
        panTimer.start();
        const bool panInvoked = QMetaObject::invokeMethod(
            window, "centerCanvasPoint", Q_ARG(QVariant, QVariant(centerX)),
            Q_ARG(QVariant, QVariant(centerY)));
        maximumPanInvocationMs =
            std::max(maximumPanInvocationMs, panTimer.elapsed());
        interactionsInvoked = interactionsInvoked && zoomInvoked && panInvoked;
        QElapsedTimer eventPumpTimer;
        eventPumpTimer.start();
        QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
        maximumEventPumpMs =
            std::max(maximumEventPumpMs, eventPumpTimer.elapsed());
        maximumCanvasPaintMs =
            std::max(maximumCanvasPaintMs,
                     qRound64(networkCanvas->property(
                                  "stressPaintDurationMs")
                                  .toDouble()));
        maximumInteractionMs =
            std::max(maximumInteractionMs, interactionTimer.elapsed());
      }
      const qint64 requestBatchMs = requestBatchTimer.elapsed();
      const auto layoutDeadline =
          std::chrono::steady_clock::now() + std::chrono::seconds(90);
      while (controller.layouting() &&
             std::chrono::steady_clock::now() < layoutDeadline) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        QTest::qWait(1);
      }
      QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
      QTest::qWait(40);
      heartbeat.stop();
      QObject::disconnect(transitionConnection);
      const QVariantMap configuration = controller.configuration();
      QVariantList buses =
          fixture.first == QStringLiteral("ieee9-pf")
              ? configuration.value(QStringLiteral("layoutBuses")).toList()
              : configuration.value(QStringLiteral("buses")).toList();
      if (buses.isEmpty())
        buses = configuration.value(QStringLiteral("layoutBuses")).toList();
      const bool validLayout =
          buses.size() == fixture.second &&
          !configuration.value(QStringLiteral("diagramPositions"))
               .toMap()
               .isEmpty() &&
          controller.errorTitle().isEmpty();
      const bool responsive = maximumHeartbeatGapMs < 1000 &&
                              maximumInteractionMs < 1000 &&
                              layoutTransitions <= 2;
      const bool fixturePassed = interactionsInvoked && validLayout &&
                                 responsive && !controller.layouting();
      passed = passed && fixturePassed;
      reports.push_back(
          QStringLiteral("%1: %2 buses, layout %3 ms, request/zoom/pan batch "
                         "%4 ms, max layout request %5 ms, max zoom call %6 "
                         "ms, max pan call %7 ms, max event pump %8 ms, max "
                         "canvas JS paint %9 ms, max combined iteration "
                         "%10 ms, max GUI heartbeat gap %11 ms, layout state "
                         "transitions %12 (%13)")
              .arg(fixture.first)
              .arg(buses.size())
              .arg(layoutTimer.elapsed())
              .arg(requestBatchMs)
              .arg(maximumLayoutRequestMs)
              .arg(maximumZoomInvocationMs)
              .arg(maximumPanInvocationMs)
              .arg(maximumEventPumpMs)
              .arg(maximumCanvasPaintMs)
              .arg(maximumInteractionMs)
              .arg(maximumHeartbeatGapMs)
              .arg(layoutTransitions)
              .arg(fixturePassed ? QStringLiteral("passed")
                                 : QStringLiteral("failed")));
      if (!fixturePassed)
        break;
    }
    QTextStream(stdout)
        << "Repeated layout/zoom/pan stress "
        << (passed ? "passed" : "failed") << '\n'
        << reports.join(QLatin1Char('\n')) << '\n';
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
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
                       addedBlock.value(QStringLiteral("x")).toDouble()) >
                  1e-5 ||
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
    QObject *canvasAddAction = window->findChild<QObject *>(
        QStringLiteral("canvasAddComponentAction"));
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
    const double zoomBefore = canvas->property("scaleFactor").toDouble();
    window->requestActivate();
    QKeyEvent zoomInKey(QEvent::KeyPress, Qt::Key_Plus, Qt::ControlModifier);
    QCoreApplication::sendEvent(window, &zoomInKey);
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    const double zoomAfterIn = canvas->property("scaleFactor").toDouble();
    QKeyEvent zoomOutKey(QEvent::KeyPress, Qt::Key_Minus, Qt::ControlModifier);
    QCoreApplication::sendEvent(window, &zoomOutKey);
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    const double zoomAfterOut = canvas->property("scaleFactor").toDouble();
    QObject *zoomInShortcut =
        window->findChild<QObject *>(QStringLiteral("canvasZoomInShortcut"));
    QObject *zoomOutShortcut =
        window->findChild<QObject *>(QStringLiteral("canvasZoomOutShortcut"));
    const bool canvasZoomActionWorked = zoomInShortcut && zoomOutShortcut &&
                                        zoomAfterIn > zoomBefore + 1e-5 &&
                                        zoomAfterOut < zoomAfterIn - 1e-5;
    const bool passed =
        componentCreated && contextMenuOpened &&
        selectedId == addedBlock.value(QStringLiteral("id")).toString() &&
        removeActionAvailable && menuRemovalWorked && keyboardRemovalWorked &&
        canvasMenuRemainsDistinct && largeComponentDragWorked &&
        cim118DragWorked && largeParameterTabsWorked && canvasZoomActionWorked;
    QTextStream(stdout) << "IEEE 39 large-grid movement and canvas zoom: "
                        << (passed ? "passed" : "failed")
                        << " (component setup "
                        << (componentCreated ? "passed" : "failed")
                        << ", context menu "
                        << (contextMenuOpened ? "passed" : "failed")
                        << ", remove menu "
                        << (menuRemovalWorked ? "passed" : "failed")
                        << ", Backspace "
                        << (keyboardRemovalWorked ? "passed" : "failed")
                        << ", empty-canvas menu "
                        << (canvasMenuRemainsDistinct ? "passed" : "failed")
                        << ", component drag "
                        << (largeComponentDragWorked ? "passed" : "failed")
                        << ", IEEE118 component drag "
                        << (cim118DragWorked ? "passed" : "failed")
                        << ", IEEE118 parameter tabs "
                        << (largeParameterTabsWorked ? "passed" : "failed")
                        << " [" << parameterCategoryResults.join(", ") << "]"
                        << ", zoom action and shortcuts registered "
                        << (canvasZoomActionWorked ? "passed" : "failed")
                        << ", item "
                        << addedBlock.value(QStringLiteral("id")).toString()
                        << ", selected " << selectedId << ", menu visible "
                        << contextMenuVisible << ")\n";
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
  }
  if (app.arguments().contains(QStringLiteral("--verify-component-drop"))) {
    // This verifier covers both benchmark search and editable component
    // operations. Pin the benchmark explicitly instead of inheriting whatever
    // template was persisted by the user's last GUI session.
    controller.setTemplateId(QStringLiteral("ieee9-pf"));
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    if (!window) {
      QTextStream(stderr) << "Component drop verification: no Quick window\n";
      return EXIT_FAILURE;
    }
    window->requestActivate();
    QTest::qWait(150);
    if (!QMetaObject::invokeMethod(window, "setAdvancedPaletteVisible",
                                   Q_ARG(QVariant, QVariant(true))))
      return EXIT_FAILURE;
    QCoreApplication::processEvents();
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
    QQuickItem *busDragArea = findVisualItem(
        window->contentItem(), QStringLiteral("componentPaletteDragArea-bus"));
    if (busDragArea)
      dragPaletteItem(source, busDragArea, to);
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
        QStringLiteral("componentPaletteBlock-network-injection"));
    QQuickItem *componentDragArea = findVisualItem(
        window->contentItem(),
        QStringLiteral("componentPaletteDragArea-network-injection"));
    const qsizetype beforeComponents =
        controller.configuration()
            .value(QStringLiteral("emt3Components"))
            .toList()
            .size();
    if (componentSource && componentDragArea) {
      const QPoint loadTarget =
          toWindowPoint(viewport, QPointF(viewport->width() * 0.65,
                                          viewport->height() * 0.65));
      dragPaletteItem(componentSource, componentDragArea, loadTarget);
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
    QQuickItem *busMouseArea = findVisualItem(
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
        {QStringLiteral("SSN source, PiLine and load-step event"),
         [&]() {
           const QString bus1 = addBus(0.25, 0.5);
           const QString bus2 = addBus(0.75, 0.5);
           const QString source = addComponent("network-injection", 0.15, 0.5);
           const QString line = addComponent("ssn-pi-line", 0.5, 0.5);
           const QString load = addComponent("ssn-impedance-load", 0.85, 0.5);
           connect("network-injection", source, bus1, 0);
           connectTwo("ssn-pi-line", line, bus1, bus2);
           connect("ssn-impedance-load", load, bus2, 0);
           const int eventIndex = controller.addCanvasEvent("load-step");
           controller.updateCanvasEvent(eventIndex, "timeSeconds", 1e-4);
           controller.updateCanvasEvent(eventIndex, "target", load);
           controller.updateCanvasEvent(eventIndex, "value", 45000.0);
         }},
        {QStringLiteral("SSN source, PiLine and impedance load"),
         [&]() {
           const QString bus1 = addBus(0.25, 0.5);
           const QString bus2 = addBus(0.75, 0.5);
           const QString source = addComponent("network-injection", 0.15, 0.5);
           const QString line = addComponent("ssn-pi-line", 0.5, 0.5);
           const QString load = addComponent("ssn-impedance-load", 0.85, 0.5);
           connect("network-injection", source, bus1, 0);
           connectTwo("ssn-pi-line", line, bus1, bus2);
           connect("ssn-impedance-load", load, bus2, 0);
         }},
        {QStringLiteral("SSN source, line, switch and impedance load"),
         [&]() {
           const QString bus1 = addBus(0.18, 0.5);
           const QString bus2 = addBus(0.5, 0.5);
           const QString bus3 = addBus(0.82, 0.5);
           const QString source = addComponent("network-injection", 0.1, 0.25);
           const QString line = addComponent("ssn-pi-line", 0.35, 0.5);
           const QString sw = addComponent("switch", 0.65, 0.5);
           const QString load = addComponent("ssn-impedance-load", 0.9, 0.5);
           connect("network-injection", source, bus1, 0);
           connectTwo("ssn-pi-line", line, bus1, bus2);
           connectTwo("switch", sw, bus2, bus3);
           connect("ssn-impedance-load", load, bus3, 0);
           const int eventIndex = controller.addCanvasEvent("switch");
           controller.updateCanvasEvent(eventIndex, "timeSeconds", 1e-4);
           controller.updateCanvasEvent(eventIndex, "target", sw);
           controller.updateCanvasEvent(eventIndex, "value", false);
         }},
        {QStringLiteral("SSN source, transformer and impedance load"),
         [&]() {
           const QString high = addBus(0.25, 0.5);
           const QString low = addBus(0.75, 0.5);
           const QString source = addComponent("network-injection", 0.15, 0.5);
           const QString transformer =
               addComponent("ssn-transformer", 0.5, 0.5);
           const QString load = addComponent("ssn-impedance-load", 0.85, 0.5);
           connect("network-injection", source, high, 0);
           connectTwo("ssn-transformer", transformer, high, low);
           connect("ssn-impedance-load", load, low, 0);
         }},
        {QStringLiteral("SSN source, line, grounded resistor and load"),
         [&]() {
           const QString bus1 = addBus(0.25, 0.5);
           const QString bus2 = addBus(0.75, 0.5);
           const QString source = addComponent("network-injection", 0.15, 0.5);
           const QString line = addComponent("ssn-pi-line", 0.5, 0.5);
           const QString resistor = addComponent("resistor", 0.75, 0.25);
           const QString load = addComponent("ssn-impedance-load", 0.85, 0.5);
           connect("network-injection", source, bus1, 0);
           connectTwo("ssn-pi-line", line, bus1, bus2);
           connect("resistor", resistor, bus2, 0);
           connect("ssn-impedance-load", load, bus2, 0);
         }},
        {QStringLiteral("SSN source, line, grid-forming inverter and load"),
         [&]() {
           const QString bus1 = addBus(0.25, 0.5);
           const QString bus2 = addBus(0.75, 0.5);
           const QString source = addComponent("network-injection", 0.1, 0.25);
           const QString line = addComponent("ssn-pi-line", 0.4, 0.5);
           const QString gfm = addComponent("ssn-gfm", 0.25, 0.5);
           const QString load = addComponent("ssn-impedance-load", 0.75, 0.5);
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
           connect("network-injection", source, bus1, 0);
           connectTwo("ssn-pi-line", line, bus1, bus2);
           connect("ssn-gfm", gfm, bus2, 0);
           connect("ssn-impedance-load", load, bus2, 0);
         }},
        {QStringLiteral("SSN source, line, synchronous generator and load"),
         [&]() {
           const QString bus1 = addBus(0.25, 0.5);
           const QString bus2 = addBus(0.75, 0.5);
           const QString source = addComponent("network-injection", 0.1, 0.25);
           const QString line = addComponent("ssn-pi-line", 0.4, 0.5);
           const QString generator =
               addComponent("ssn-synchronous-generator", 0.6, 0.5);
           const QString load = addComponent("ssn-impedance-load", 0.85, 0.5);
           connect("network-injection", source, bus1, 0);
           connectTwo("ssn-pi-line", line, bus1, bus2);
           connect("ssn-synchronous-generator", generator, bus2, 0);
           connect("ssn-impedance-load", load, bus2, 0);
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
    const QString invalidSource = addComponent("network-injection", 0.2, 0.5);
    const QString unsupportedGfl = addComponent("gfl", 0.8, 0.5);
    connect("network-injection", invalidSource, invalidBus, 0);
    connect("gfl", unsupportedGfl, invalidBus, 0);
    controller.runSimulation();
    const bool usefulFailure =
        !controller.running() &&
        controller.errorDetails().contains(unsupportedGfl) &&
        !controller.logs().isEmpty() &&
        controller.logs().first().contains(unsupportedGfl);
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
  // Opening the GUI should never start a simulation implicitly. In
  // particular, the legacy IEEE9 template only supports PF; an inherited or
  // stale dynamic mode would otherwise turn a fresh window into a failed EMT
  // run and modal error. Keep all cases idle until the user presses Run.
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
  return app.exec();
}
