#include "DecimalDoubleValidator.h"
#include "GuiCanvasZoomShortcutFilter.h"
#include "GuiController.h"
#include "GuiControllerStartupDispatcher.h"
#include "GuiOutputRetention.h"
#include "GuiPaths.h"
#include "GuiPlatformIntegration.h"
#include "GuiPreControllerCommandDispatcher.h"
#include "GuiQmlVerificationDispatcher.h"
#include "GuiTextInputEscapeFilter.h"
#include "SingleInstanceGuard.h"
#include "SvgSymbolImageProvider.h"

#include <QCoreApplication>
#include <QDir>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <qqml.h>
#if defined(DPSIM_GUI_ENABLE_QML_PROFILING)
#include <QQmlDebuggingEnabler>
#endif
#include <QQuickWindow>
#include <QSettings>
#include <QTextStream>
#include <QUrl>
#ifdef DPSIM_GUI_ENABLE_QML_TESTS
#include <QQuickItem>
#endif

#include <algorithm>
#include <atomic>
#include <exception>
#include <memory>

int main(int argc, char *argv[]) {
  QGuiApplication::setApplicationName(QStringLiteral("DPsim GUI"));
  QGuiApplication::setOrganizationName(QStringLiteral("DPsim"));
  QGuiApplication::setDesktopFileName(QStringLiteral("dpsim-gui"));
  QGuiApplication app(argc, argv);
#ifdef DPSIM_GUI_ENABLE_QML_TESTS
  const QString testRoot = qEnvironmentVariable("DPSIM_GUI_TEST_ROOT");
  if (!testRoot.isEmpty()) {
    QSettings::setDefaultFormat(QSettings::IniFormat);
    const QDir settings(QDir(testRoot).filePath(QStringLiteral("settings")));
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope,
                       settings.filePath(QStringLiteral("user")));
    QSettings::setPath(QSettings::IniFormat, QSettings::SystemScope,
                       settings.filePath(QStringLiteral("system")));
  }
#endif
#if defined(DPSIM_GUI_ENABLE_QML_PROFILING)
  if (app.arguments().contains(QStringLiteral("--profile-qml"))) {
    QQmlDebuggingEnabler::enableDebugging(true);
    QQmlDebuggingEnabler::setServices(QQmlDebuggingEnabler::profilerServices());
    if (!QQmlDebuggingEnabler::startTcpDebugServer(
            3768, QQmlDebuggingEnabler::WaitForClient,
            QStringLiteral("127.0.0.1"))) {
      QTextStream(stderr)
          << "Could not start the local QML Profiler server on port 3768.\n";
      return EXIT_FAILURE;
    }
  }
#else
  if (app.arguments().contains(QStringLiteral("--profile-qml"))) {
    QTextStream(stderr) << "QML profiling is disabled. Configure with "
                           "-DDPSIM_GUI_ENABLE_QML_PROFILING=ON and rebuild.\n";
    return EXIT_FAILURE;
  }
#endif
  GuiPlatformIntegration::initialize(app);
  GuiTextInputEscapeFilter textInputEscapeCancelFilter;
  app.installEventFilter(&textInputEscapeCancelFilter);
  GuiCanvasZoomShortcutFilter canvasZoomShortcutFilter;
  app.installEventFilter(&canvasZoomShortcutFilter);
  if (const auto result = dispatchPreControllerCommands(app.arguments()))
    return *result;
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
  GuiOutputRetentionResult retainedOutput;
  if (!automatedLaunch) {
    retainedOutput = GuiOutputRetention::prune(GuiPaths::appDataDirectory());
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
  if (const auto result =
          dispatchControllerStartupCommands(controller, app.arguments()))
    return *result;
  qmlRegisterType<DecimalDoubleValidator>("DPsim.Gui", 1, 0,
                                          "DecimalDoubleValidator");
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
  engine.loadFromModule("DPsim.Gui", "Main");
  if (engine.rootObjects().isEmpty())
    return EXIT_FAILURE;
  QObject *rootObject = engine.rootObjects().first();
  canvasZoomShortcutFilter.setViewportState(
      rootObject->property("canvasViewportState").value<QObject *>());
  canvasZoomShortcutFilter.setSelectionState(
      rootObject->property("canvasSelectionState").value<QObject *>());
  if (const auto result =
          dispatchGuiQmlVerifierCommands(controller, engine, app.arguments()))
    return *result;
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
      GuiOutputRetention::prune(GuiPaths::appDataDirectory());
    });
  }
  return app.exec();
}
