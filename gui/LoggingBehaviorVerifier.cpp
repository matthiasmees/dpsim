#include "LoggingBehaviorVerifier.h"

#include "GuiController.h"
#include "SimulationAdapter.h"

#include <QCoreApplication>
#include <QEventLoop>
#include <QMetaObject>
#include <QStringList>
#include <QTextStream>
#include <QVariant>

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <stdexcept>

int verifyActivitySeverity(GuiController &controller) {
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
          QStringLiteral("Test simulation failed: Full diagnostic details.") ||
      entries[1].toMap().value(QStringLiteral("severity")).toString() !=
          QStringLiteral("warning") ||
      entries[2].toMap().value(QStringLiteral("severity")).toString() !=
          QStringLiteral("activity") ||
      logs[0] !=
          entries[0].toMap().value(QStringLiteral("message")).toString() ||
      logs[1] !=
          entries[1].toMap().value(QStringLiteral("message")).toString() ||
      logs[2] !=
          entries[2].toMap().value(QStringLiteral("message")).toString()) {
    QTextStream(stderr)
        << "Activity severity or message ordering is inconsistent.\n";
    return EXIT_FAILURE;
  }

  for (int i = 0; i < 150; ++i)
    controller.appendLog(QStringLiteral("bounded-%1").arg(i));
  const QVariantList retainedEntries = controller.logEntries();
  const QStringList retainedLogs = controller.logs();
  bool retainedViewsMatch = retainedEntries.size() == 100 &&
                            retainedLogs.size() == retainedEntries.size();
  for (qsizetype i = 0; retainedViewsMatch && i < retainedEntries.size(); ++i) {
    retainedViewsMatch =
        retainedLogs.at(i) == retainedEntries.at(i)
                                  .toMap()
                                  .value(QStringLiteral("message"))
                                  .toString();
  }
  retainedViewsMatch = retainedViewsMatch &&
                       retainedLogs.first() == QStringLiteral("bounded-149") &&
                       retainedLogs.last() == QStringLiteral("bounded-50");
  if (!retainedViewsMatch) {
    QTextStream(stderr)
        << "Activity log retention or message projection is inconsistent.\n";
    return EXIT_FAILURE;
  }

  QTextStream(stdout)
      << "Activity keeps severity, ordering and bounded retention: passed\n";
  return EXIT_SUCCESS;
}

int verifyLoggingCheckbox(GuiController &controller, QObject *root) {
  QObject *loggingPopup =
      root ? root->findChild<QObject *>(QStringLiteral("loggingPopup"))
           : nullptr;
  QObject *currentPhases = root ? root->findChild<QObject *>(QStringLiteral(
                                      "logCurrentPhasesCheckBox"))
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
  const bool canTurnOn = currentPhases &&
                         currentPhases->property("enabled").toBool() &&
                         currentPhases->property("checked").toBool();
  controller.setLoggingOption(QStringLiteral("currentPhases"), false);
  QCoreApplication::processEvents(QEventLoop::AllEvents, 25);
  const bool canTurnOff =
      currentPhases && !currentPhases->property("checked").toBool();
  const bool restoreCurrents =
      originalOptions.value(QStringLiteral("componentCurrents"), true).toBool();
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
  QTextStream(stdout) << "Current phase logging checkbox "
                      << (passed ? "passed" : "failed")
                      << " (disabled appears clear=" << disabledLooksClear
                      << ", can turn on=" << canTurnOn
                      << ", can turn off=" << canTurnOff << ")\n";
  return passed ? EXIT_SUCCESS : EXIT_FAILURE;
}

int verifyBuiltInLogging() {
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
                .append(QStringLiteral(": %1").arg(busVoltageNames.join(", ")))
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
      selectedOnly.insert(QStringLiteral("guiLoggingOptions"), selectedOptions);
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
      if (voltageRmsCount < expectedBuses || currentRmsCount < expectedLines ||
          phaseSeriesPresent)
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
