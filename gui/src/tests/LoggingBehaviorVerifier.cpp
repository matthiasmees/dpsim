#include "LoggingBehaviorVerifier.h"

#include "GuiController.h"
#include "SimulationAdapter.h"

#include <QCoreApplication>
#include <QEventLoop>
#include <QMetaObject>
#include <QStringList>
#include <QTextStream>
#include <QVariant>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <map>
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
         {QStringLiteral("ieee9-pf"), QStringLiteral("ieee39"),
          QStringLiteral("ieee118")}) {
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
          templateId == QStringLiteral("ieee9-pf")
              ? 9
              : (templateId == QStringLiteral("ieee39") ? 39 : 118);
      if (busVoltageNames.size() < expectedBuses)
        throw std::runtime_error(
            QStringLiteral(
                "%1 EMT logged %2 bus voltage signals, expected at least %3.")
                .arg(templateId)
                .arg(busVoltageNames.size())
                .arg(expectedBuses)
                .append(QStringLiteral(": %1").arg(busVoltageNames.join(", ")))
                .toStdString());

      QVariantMap phaseOnly = configuration;
      phaseOnly.insert(
          QStringLiteral("guiLoggingOptions"),
          QVariantMap{{QStringLiteral("busVoltages"), true},
                      {QStringLiteral("componentCurrents"), true},
                      {QStringLiteral("power"), false},
                      {QStringLiteral("deviceState"), false},
                      {QStringLiteral("voltageRms"), false},
                      {QStringLiteral("voltagePhases"), true},
                      {QStringLiteral("currentRms"), false},
                      {QStringLiteral("currentPhases"), true}});
      const QVariantMap phaseResult =
          adapter.run(QStringLiteral("EMT"), templateId, phaseOnly,
                      std::make_shared<std::atomic_bool>(false));
      std::array<int, 3> voltagePhaseCounts{};
      std::array<int, 3> currentPhaseCounts{};
      std::array<int, 3> loadVoltagePhaseCounts{};
      std::array<int, 3> loadCurrentPhaseCounts{};
      std::map<QString, std::array<int, 3>> phaseCountsByCurrent;
      bool unphasedCurrentPresent = false;
      int expectedLoadCount =
          configuration.value(QStringLiteral("loads")).toList().size() +
          configuration.value(QStringLiteral("extraLoads")).toList().size();
      for (const QVariant &component :
           configuration.value(QStringLiteral("baseComponents")).toList())
        expectedLoadCount +=
            component.toMap().value(QStringLiteral("kind")).toString() ==
            QStringLiteral("load");
      for (const QVariant &series :
           phaseResult.value(QStringLiteral("plotSeries")).toList()) {
        const QString name =
            series.toMap().value(QStringLiteral("name")).toString();
        const bool currentSignal =
            name.startsWith(QStringLiteral("Current in ")) ||
            name.startsWith(QStringLiteral("Current through ")) ||
            name.startsWith(QStringLiteral("Current from "));
        bool phaseMatched = false;
        for (int phase = 0; phase < 3; ++phase) {
          const QString suffix =
              QStringLiteral(" · phase %1")
                  .arg(QChar(QLatin1Char('A').unicode() + phase));
          if (currentSignal && name.endsWith(suffix)) {
            ++phaseCountsByCurrent[name.left(name.size() - suffix.size())]
                                  [static_cast<std::size_t>(phase)];
            phaseMatched = true;
          }
          if (name.startsWith(QStringLiteral("Voltage at Bus ")) &&
              name.endsWith(suffix))
            ++voltagePhaseCounts[static_cast<std::size_t>(phase)];
          if ((name.startsWith(QStringLiteral("Current in ")) ||
               name.startsWith(QStringLiteral("Current through "))) &&
              name.endsWith(suffix))
            ++currentPhaseCounts[static_cast<std::size_t>(phase)];
          if (name.startsWith(QStringLiteral("Voltage at ")) &&
              !name.startsWith(QStringLiteral("Voltage at Bus ")) &&
              name.endsWith(suffix))
            ++loadVoltagePhaseCounts[static_cast<std::size_t>(phase)];
          if (name.startsWith(QStringLiteral("Current in Load")) &&
              name.endsWith(suffix))
            ++loadCurrentPhaseCounts[static_cast<std::size_t>(phase)];
        }
        if (currentSignal && !phaseMatched)
          unphasedCurrentPresent = true;
      }
      const bool allBusPhasesPresent =
          std::all_of(voltagePhaseCounts.cbegin(), voltagePhaseCounts.cend(),
                      [expectedBuses](int count) {
                        return count >= expectedBuses;
                      });
      const bool allCurrentPhasesPresent =
          std::all_of(currentPhaseCounts.cbegin(), currentPhaseCounts.cend(),
                      [](int count) { return count > 0; });
      const bool allLoadPhasesPresent = expectedLoadCount == 0 ||
          (std::all_of(loadVoltagePhaseCounts.cbegin(),
                       loadVoltagePhaseCounts.cend(),
                       [expectedLoadCount](int count) {
                         return count >= expectedLoadCount;
                       }) &&
           std::all_of(loadCurrentPhaseCounts.cbegin(),
                       loadCurrentPhaseCounts.cend(),
                       [expectedLoadCount](int count) {
                         return count >= expectedLoadCount;
                       }));
      const bool everyCurrentHasAllPhases =
          !phaseCountsByCurrent.empty() && !unphasedCurrentPresent &&
          std::all_of(phaseCountsByCurrent.cbegin(),
                      phaseCountsByCurrent.cend(),
                      [](const auto &component) {
                        return std::all_of(
                            component.second.cbegin(), component.second.cend(),
                            [](int count) { return count > 0; });
                      });
      if (!allBusPhasesPresent || !allCurrentPhasesPresent ||
          !allLoadPhasesPresent || !everyCurrentHasAllPhases)
        throw std::runtime_error(
            QStringLiteral("%1 EMT phase logging is incomplete: voltage A/B/C "
                           "%2/%3/%4, current A/B/C %5/%6/%7, load voltage "
                           "A/B/C %8/%9/%10, load current A/B/C %11/%12/%13 "
                           "for %14 loads.")
                .arg(templateId)
                .arg(voltagePhaseCounts[0])
                .arg(voltagePhaseCounts[1])
                .arg(voltagePhaseCounts[2])
                .arg(currentPhaseCounts[0])
                .arg(currentPhaseCounts[1])
                .arg(currentPhaseCounts[2])
                .arg(loadVoltagePhaseCounts[0])
                .arg(loadVoltagePhaseCounts[1])
                .arg(loadVoltagePhaseCounts[2])
                .arg(loadCurrentPhaseCounts[0])
                .arg(loadCurrentPhaseCounts[1])
                .arg(loadCurrentPhaseCounts[2])
                .arg(expectedLoadCount)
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

      QVariantMap powersEnabled = configuration;
      powersEnabled.insert(
          QStringLiteral("guiLoggingOptions"),
          QVariantMap{{QStringLiteral("busVoltages"), false},
                      {QStringLiteral("componentCurrents"), false},
                      {QStringLiteral("power"), true},
                      {QStringLiteral("powerSetpoints"), true},
                      {QStringLiteral("powerMeasurements"), true},
                      {QStringLiteral("deviceState"), false},
                      {QStringLiteral("controllerStates"), false},
                      {QStringLiteral("voltageRms"), false},
                      {QStringLiteral("voltagePhases"), false},
                      {QStringLiteral("currentRms"), false},
                      {QStringLiteral("currentPhases"), false}});
      const QVariantMap powerResult =
          adapter.run(QStringLiteral("EMT"), templateId, powersEnabled,
                      std::make_shared<std::atomic_bool>(false));
      bool measuredActive = false;
      bool measuredReactive = false;
      bool setpointActive = false;
      bool setpointReactive = false;
      for (const QVariant &series :
           powerResult.value(QStringLiteral("plotSeries")).toList()) {
        const QString name =
            series.toMap().value(QStringLiteral("name")).toString();
        measuredActive = measuredActive ||
                         name.startsWith(QStringLiteral("Measured active power"));
        measuredReactive =
            measuredReactive ||
            name.startsWith(QStringLiteral("Measured reactive power"));
        setpointActive =
            setpointActive ||
            (name.startsWith(QStringLiteral("Active power")) &&
             name.contains(QStringLiteral("setpoint")));
        setpointReactive =
            setpointReactive ||
            (name.startsWith(QStringLiteral("Reactive power")) &&
             name.contains(QStringLiteral("setpoint")));
      }
      if (!measuredActive || !measuredReactive || !setpointActive ||
          !setpointReactive)
        throw std::runtime_error(
            QStringLiteral(
                "%1 EMT power logging omitted active/reactive measurement or "
                "setpoint channels (measured P/Q=%2/%3, setpoint P/Q=%4/%5).")
                .arg(templateId)
                .arg(measuredActive)
                .arg(measuredReactive)
                .arg(setpointActive)
                .arg(setpointReactive)
                .toStdString());
      QTextStream(stdout)
          << templateId << " EMT logging: all " << expectedBuses
          << " buses, A/B/C phase logging, category toggles, and RMS-only "
             "logging plus active/reactive measurements and setpoints passed\n";
    }
    return EXIT_SUCCESS;
  } catch (const std::exception &error) {
    std::cerr << "Built-in logging verification failed: " << error.what()
              << '\n';
    return EXIT_FAILURE;
  }
}
