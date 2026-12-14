// SPDX-License-Identifier: MPL-2.0

#include "CimSimulationVerifier.h"

#include "DpsimNetworkSignalNaming.h"
#include "GuiController.h"
#include "GuiPaths.h"
#include "SimulationAdapter.h"

#include <QCoreApplication>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QMap>
#include <QMetaObject>
#include <QProcess>
#include <QProcessEnvironment>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QSet>
#include <QTemporaryDir>
#include <QTextStream>
#include <QTimer>
#include <QUrl>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

std::optional<int> verifyCimSimulation(GuiController &controller,
                                       QQmlApplicationEngine &engine,
                                       const QStringList &arguments) {
  const bool verifyCimRun =
      arguments.contains(QStringLiteral("--verify-cim-run")) ||
      arguments.contains(QStringLiteral("--verify-cim-emt")) ||
      arguments.contains(QStringLiteral("--verify-cim-library-run"));
  if (verifyCimRun) {
    try {
      const bool verifyNetworkLibraryDemo =
          arguments.contains(QStringLiteral("--verify-cim-library-run"));
      const bool expectTestDynamics =
          arguments.contains(QStringLiteral("--expect-test-cim-dynamics"));
      const bool legacyEmtFlag =
          arguments.contains(QStringLiteral("--verify-cim-emt"));
      const int flagIndex = arguments.indexOf(
          verifyNetworkLibraryDemo
              ? QStringLiteral("--verify-cim-library-run")
              : (legacyEmtFlag ? QStringLiteral("--verify-cim-emt")
                               : QStringLiteral("--verify-cim-run")));
      const int modeIndex = flagIndex + 1;
      const int filesIndex = legacyEmtFlag ? modeIndex : modeIndex + 1;
      if ((!verifyNetworkLibraryDemo && filesIndex >= arguments.size()) ||
          (verifyNetworkLibraryDemo && modeIndex + 1 >= arguments.size()))
        throw std::runtime_error(
            verifyNetworkLibraryDemo
                ? "Pass a simulation mode and Network Library demo ID to the "
                  "CIM run check."
                : "Pass a simulation mode and one or more CIM RDF/XML profile "
                  "files to the import check.");
      const QString mode = legacyEmtFlag ? QStringLiteral("EMT")
                                         : arguments.at(modeIndex).toUpper();
      if (mode != QStringLiteral("PF") && mode != QStringLiteral("DP") &&
          mode != QStringLiteral("EMT"))
        throw std::runtime_error("Choose PF, DP, or EMT for the CIM run.");
      const bool checkPfInitializedDynamic =
          arguments.contains(QStringLiteral("--check-pf-initialized-dynamic"));
      if (checkPfInitializedDynamic && mode == QStringLiteral("PF"))
        throw std::runtime_error(
            "--check-pf-initialized-dynamic requires DP or EMT mode.");
      const QVariantMap originalLoggingOptions = controller.loggingOptions();
      struct LoggingOptionsRestore {
        GuiController &controller;
        QVariantMap originalOptions;
        ~LoggingOptionsRestore() {
          for (const QString &key :
               {QStringLiteral("busVoltages"), QStringLiteral("voltagePhases"),
                QStringLiteral("componentCurrents"),
                QStringLiteral("currentPhases"),
                QStringLiteral("powerSetpoints"),
                QStringLiteral("powerMeasurements"),
                QStringLiteral("power")})
            controller.setLoggingOption(
                key, originalOptions.value(key, true).toBool());
        }
      } restoreLoggingOptions{controller, originalLoggingOptions};
      if (checkPfInitializedDynamic) {
        // The verifier compares phase-resolved bus voltages independently of
        // the user's saved logging preferences. Restore the user's settings
        // after the check completes.
        controller.setLoggingOption(QStringLiteral("busVoltages"), true);
        controller.setLoggingOption(QStringLiteral("voltagePhases"), true);
      }
      if (mode == QStringLiteral("EMT") && checkPfInitializedDynamic) {
        controller.setLoggingOption(QStringLiteral("componentCurrents"), true);
        controller.setLoggingOption(QStringLiteral("currentPhases"), true);
        controller.setLoggingOption(QStringLiteral("power"), true);
      }
      if (mode == QStringLiteral("EMT")) {
        // The EMT waveform assertions below inspect balanced three-phase
        // current and voltage channels. Make their logging explicit instead
        // of depending on the user's persisted GUI logging preferences.
        controller.setLoggingOption(QStringLiteral("busVoltages"), true);
        controller.setLoggingOption(QStringLiteral("voltagePhases"), true);
        controller.setLoggingOption(QStringLiteral("componentCurrents"), true);
        controller.setLoggingOption(QStringLiteral("currentPhases"), true);
        controller.setLoggingOption(QStringLiteral("power"), true);
        controller.setLoggingOption(QStringLiteral("powerMeasurements"), true);
        controller.setLoggingOption(QStringLiteral("powerSetpoints"), true);
      }
      if (verifyNetworkLibraryDemo) {
        const QString demoId = arguments.at(modeIndex + 1);
        if (!controller.loadCimDemoAsync(demoId))
          throw std::runtime_error(
              ("Could not start loading Network Library demo '" +
               demoId.toStdString() + "'.")
                  .c_str());
        if (controller.cimImporting()) {
          QEventLoop importLoop;
          QTimer importTimeout;
          importTimeout.setSingleShot(true);
          QObject::connect(&controller, &GuiController::cimImportingChanged,
                           &importLoop, [&controller, &importLoop]() {
                             if (!controller.cimImporting())
                               importLoop.quit();
                           });
          QObject::connect(&importTimeout, &QTimer::timeout, &importLoop,
                           &QEventLoop::quit);
          importTimeout.start(120000);
          importLoop.exec();
          if (controller.cimImporting())
            throw std::runtime_error(
                "Network Library CIM demo loading timed out.");
        }
        if (controller.templateId() != QStringLiteral("cim-import") ||
            controller.configuration()
                .value(QStringLiteral("demoName"))
                .toString()
                .isEmpty())
          throw std::runtime_error(
              "The Network Library did not load a CIM benchmark model.");
      } else {
        QVariantList profileFiles;
        for (int i = filesIndex; i < arguments.size(); ++i) {
          if (arguments.at(i).startsWith(QLatin1Char('-')))
            break;
          profileFiles.push_back(QUrl::fromLocalFile(arguments.at(i)));
        }
        if (profileFiles.isEmpty())
          throw std::runtime_error(
              "No CIM RDF/XML profile files were provided.");
        controller.importCimFiles(profileFiles);
      }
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
      const int durationOption =
          arguments.indexOf(QStringLiteral("--simulation-time-seconds"));
      if (durationOption >= 0) {
        bool durationOk = false;
        const double duration =
            durationOption + 1 < arguments.size()
                ? arguments.at(durationOption + 1).toDouble(&durationOk)
                : 0.0;
        if (!durationOk || !std::isfinite(duration) || duration <= 0.0 ||
            duration > 60.0)
          throw std::runtime_error(
              "--simulation-time-seconds must be a finite value between 0 and "
              "60 seconds.");
        controller.setConfigurationValue(
            QStringLiteral("simulationTimeSeconds"), duration);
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
      if (verifyNetworkLibraryDemo) {
        QObject *root = engine.rootObjects().isEmpty()
                            ? nullptr
                            : engine.rootObjects().first();
        QObject *runButton = root ? root->findChild<QObject *>(
                                        QStringLiteral("runSimulationButton"))
                                  : nullptr;
        QVariant eligibilityValue;
        QObject *runEligibility =
            root ? root->property("networkRunEligibility").value<QObject *>()
                 : nullptr;
        if (runEligibility)
          QMetaObject::invokeMethod(runEligibility, "canRunCase",
                                    Q_RETURN_ARG(QVariant, eligibilityValue));
        if (!runButton || !runButton->property("enabled").toBool()) {
          QStringList itemState;
          for (QObject *item = runButton; item; item = item->parent()) {
            const QVariant enabled = item->property("enabled");
            const QVariant visible = item->property("visible");
            if (enabled.isValid() || visible.isValid())
              itemState.push_back(
                  QStringLiteral("%1[%2] enabled=%3 visible=%4")
                      .arg(QString::fromLatin1(item->metaObject()->className()),
                           item->objectName(),
                           enabled.isValid() ? QString::number(enabled.toBool())
                                             : QStringLiteral("n/a"),
                           visible.isValid() ? QString::number(visible.toBool())
                                             : QStringLiteral("n/a")));
          }
          const QString details =
              QStringLiteral(
                  "The Network Library run button is missing or disabled "
                  "after loading the benchmark (found=%1, enabled=%2, "
                  "eligible=%3, topologyEligible=%4, template=%5, mode=%6, "
                  "running=%7, preflight=%8, preview=%9, layout=%10; "
                  "parents: %11).")
                  .arg(runButton ? QStringLiteral("yes") : QStringLiteral("no"))
                  .arg(runButton && runButton->property("enabled").toBool())
                  .arg(eligibilityValue.toBool())
                  .arg(controller.canRunNetworkCase(false))
                  .arg(controller.templateId(), controller.mode())
                  .arg(controller.running())
                  .arg(controller.simulationPreflighting())
                  .arg(controller.previewing())
                  .arg(controller.layouting())
                  .arg(itemState.join(QStringLiteral(" <- ")));
          throw std::runtime_error(details.toStdString());
        }
        if (controller.running()) {
          // runSimulation() above was only used to prime the common path. Stop
          // it here so the UI button below is the sole source of this run.
          controller.stopPreview();
          QEventLoop preparationLoop;
          QObject::connect(&controller, &GuiController::runningChanged,
                           &preparationLoop, [&controller, &preparationLoop]() {
                             if (!controller.running())
                               preparationLoop.quit();
                           });
          QTimer::singleShot(5000, &preparationLoop, &QEventLoop::quit);
          preparationLoop.exec();
          if (controller.running())
            throw std::runtime_error(
                "Could not cancel the verifier's preliminary simulation.");
        }
        if (!QMetaObject::invokeMethod(runButton, "click",
                                       Qt::DirectConnection))
          throw std::runtime_error(
              "Could not activate the Network Library run button.");
      } else {
        controller.runSimulation();
      }
      if (controller.running()) {
        simulationTimeout.start(120000);
        simulationLoop.exec();
      }
      if (controller.running())
        throw std::runtime_error("CIM benchmark simulation timed out.");
      if (!controller.errorTitle().isEmpty())
        throw std::runtime_error(controller.errorDetails().toStdString());
      const QVariantMap result = controller.results();
      if (mode == QStringLiteral("EMT")) {
        // Check the same categorized signal model used by the GUI pickers,
        // not only the raw simulation result. This catches phase channels
        // being present in a run but hidden from the selectable Currents
        // section.
        QObject *root = engine.rootObjects().isEmpty()
                            ? nullptr
                            : engine.rootObjects().first();
        QObject *workspace =
            root ? root->property("plotWorkspaceState").value<QObject *>()
                 : nullptr;
        if (!workspace)
          throw std::runtime_error(
              "The EMT plot workspace signal picker is unavailable.");
        const QVariantList loggedSignals =
            result.value(QStringLiteral("plotSeries")).toList();
        const QString pickerScope = QStringLiteral("cim-phase-current-check");
        const auto pickerModel = [&]() {
          QVariant model;
          if (!QMetaObject::invokeMethod(
                  workspace, "signalPickerModel", Qt::DirectConnection,
                  Q_RETURN_ARG(QVariant, model),
                  Q_ARG(QVariant, QVariant::fromValue(loggedSignals)),
                  Q_ARG(QVariant, QVariant{}),
                  Q_ARG(QVariant, pickerScope),
                  Q_ARG(QVariant, QStringLiteral("EMT"))))
            throw std::runtime_error(
                "Could not build the EMT plot signal picker model.");
          return model.toList();
        };
        int pickerCurrentCount = 0;
        for (const QVariant &entry : pickerModel()) {
          const QVariantMap row = entry.toMap();
          if (row.value(QStringLiteral("kind")).toString() ==
                  QStringLiteral("category") &&
              row.value(QStringLiteral("label")).toString() ==
                  QStringLiteral("Currents"))
            pickerCurrentCount = row.value(QStringLiteral("count")).toInt();
        }
        if (pickerCurrentCount == 0 ||
            !QMetaObject::invokeMethod(
                workspace, "toggleSignalCategory", Qt::DirectConnection,
                Q_ARG(QVariant, pickerScope),
                Q_ARG(QVariant, QStringLiteral("Currents"))))
          throw std::runtime_error(
              "The EMT plot picker has no expandable Currents section.");
        QStringList selectableCurrentPhases;
        for (const QVariant &entry : pickerModel()) {
          const QVariantMap row = entry.toMap();
          if (row.value(QStringLiteral("kind")).toString() ==
                  QStringLiteral("signal") &&
              row.value(QStringLiteral("label")).toString().contains(
                  QStringLiteral("Current ")) &&
              row.value(QStringLiteral("label")).toString().contains(
                  QStringLiteral("phase ")))
            selectableCurrentPhases.push_back(
                row.value(QStringLiteral("label")).toString());
        }
        if (selectableCurrentPhases.size() < 3)
          throw std::runtime_error(
              "The EMT plot picker did not expose A/B/C current phase signals.");
        const QStringList expectedPhases{QStringLiteral("phase A"),
                                         QStringLiteral("phase B"),
                                         QStringLiteral("phase C")};
        QSet<QString> currentPrefixes;
        for (const QString &name : selectableCurrentPhases) {
          for (const QString &phase : expectedPhases) {
            if (name.endsWith(phase)) {
              currentPrefixes.insert(
                  name.left(name.size() - phase.size()).trimmed());
              break;
            }
          }
        }
        for (const QString &prefix : currentPrefixes) {
          for (const QString &phase : expectedPhases) {
            if (!selectableCurrentPhases.contains(prefix + QStringLiteral(" ") +
                                                  phase))
              throw std::runtime_error(
                  ("The EMT plot picker omitted a current phase for " +
                   prefix.toStdString())
                      .c_str());
          }
        }
        bool measuredActivePower = false;
        bool measuredReactivePower = false;
        bool activePowerSetpoint = false;
        bool reactivePowerSetpoint = false;
        for (const QVariant &entry : loggedSignals) {
          const QString name = entry.toMap()
                                   .value(QStringLiteral("name"))
                                   .toString();
          measuredActivePower =
              measuredActivePower ||
              name.startsWith(QStringLiteral("Measured active power · "));
          measuredReactivePower =
              measuredReactivePower ||
              name.startsWith(QStringLiteral("Measured reactive power · "));
          activePowerSetpoint =
              activePowerSetpoint ||
              (name.startsWith(QStringLiteral("Active power · ")) &&
               name.contains(QStringLiteral("setpoint")));
          reactivePowerSetpoint =
              reactivePowerSetpoint ||
              (name.startsWith(QStringLiteral("Reactive power · ")) &&
               name.contains(QStringLiteral("setpoint")));
        }
        int pickerPowerCount = 0;
        for (const QVariant &entry : pickerModel()) {
          const QVariantMap row = entry.toMap();
          if (row.value(QStringLiteral("kind")).toString() ==
                  QStringLiteral("category") &&
              row.value(QStringLiteral("label")).toString() ==
                  QStringLiteral("Powers"))
            pickerPowerCount = row.value(QStringLiteral("count")).toInt();
        }
        if (!measuredActivePower || !measuredReactivePower ||
            !activePowerSetpoint || !reactivePowerSetpoint ||
            pickerPowerCount == 0)
          throw std::runtime_error(
              "The imported EMT run did not expose active/reactive power "
              "measurements and setpoints in the GUI picker.");
        QTextStream(stdout)
            << "EMT plot picker exposes " << selectableCurrentPhases.size()
            << " selectable phase-current channels across "
            << currentPrefixes.size()
            << " component/source groups, plus active/reactive power "
               "measurements and setpoints: passed\n";
      }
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
        QObject *plotResultState =
            root->property("plotResultState").value<QObject *>();
        if (!plotResultState)
          throw std::runtime_error(
              "The PF voltage-angle plot state is unavailable.");
        plotResultState->setProperty("resultMetric",
                                     QStringLiteral("Voltage angle"));
        QVariant selectedSeries;
        QVariant selectedUnit;
        if (!QMetaObject::invokeMethod(
                plotResultState, "secondarySeries", Qt::DirectConnection,
                Q_RETURN_ARG(QVariant, selectedSeries)) ||
            !QMetaObject::invokeMethod(plotResultState, "secondaryUnit",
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
        const GuiNetworkCase::CaseSpec caseSpec =
            GuiNetworkCase::parse(importedConfiguration);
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
          const QString busName = GuiNetworkResults::busDisplayName(
              caseSpec, bus.value(QStringLiteral("id")).toString());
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
            QString expectedSignalName = signalName;
            if (mode == QStringLiteral("DP")) {
              // DP stores one complex phasor per phase. Its user-facing
              // voltage magnitude is the combined three-phase RMS signal,
              // rather than a separately selectable phase-A/B/C trace.
              const int nodeNumber = static_cast<int>(busIndex + 1);
              expectedSignalName =
                  QStringLiteral("Voltage RMS · pu · Node %1").arg(nodeNumber);
            }
            const auto signal =
                std::find_if(plotSignals.cbegin(), plotSignals.cend(),
                             [&expectedSignalName](const QVariant &entry) {
                               return entry.toMap()
                                          .value(QStringLiteral("name"))
                                          .toString() == expectedSignalName;
                             });
            if (signal == plotSignals.cend()) {
              QStringList availableSignalNames;
              for (const QVariant &entry : plotSignals)
                availableSignalNames.push_back(
                    entry.toMap().value(QStringLiteral("name")).toString());
              throw std::runtime_error(
                  ("The " + mode.toStdString() + " results do not contain " +
                   expectedSignalName.toStdString() + ". Available signals: " +
                   availableSignalNames.join(QStringLiteral("; "))
                       .toStdString())
                      .c_str());
            }
            const QVariantMap trace = signal->toMap();
            const QVariantList traceTimes =
                trace.value(QStringLiteral("times")).toList();
            const QVariantList values =
                trace.value(QStringLiteral("values")).toList();
            if (traceTimes.size() != values.size() || traceTimes.isEmpty() ||
                timeline.isEmpty())
              throw std::runtime_error(
                  ("The dynamic voltage trace omits samples needed for the "
                   "initialization check for " +
                   expectedSignalName.toStdString() + ".")
                      .c_str());
            qsizetype measuredSamples = 1;
            if (mode == QStringLiteral("EMT")) {
              measuredSamples = 0;
              for (const QVariant &timeValue : traceTimes) {
                bool ok = false;
                const double time = timeValue.toDouble(&ok);
                if (!ok || !std::isfinite(time))
                  throw std::runtime_error(("The dynamic voltage trace "
                                            "contains an invalid time for " +
                                            expectedSignalName.toStdString() +
                                            ".")
                                               .c_str());
                if (time <= cycleEnd + 1e-12)
                  ++measuredSamples;
              }
              if (measuredSamples < 3)
                throw std::runtime_error(
                    ("The plotted voltage trace has too few samples in its "
                     "first cycle for " +
                     expectedSignalName.toStdString() + ".")
                        .c_str());
            }
            double mean = 0.0;
            qsizetype cycleIndex = 0;
            for (qsizetype sample = 0; sample < traceTimes.size(); ++sample) {
              if (mode == QStringLiteral("DP") && cycleIndex >= 1)
                break;
              const double traceTime = traceTimes.at(sample).toDouble();
              const double value = values.at(sample).toDouble();
              if (traceTime > cycleEnd + 1e-12)
                break;
              if (!std::isfinite(traceTime) || !std::isfinite(value) ||
                  (sample > 0 &&
                   traceTime <= traceTimes.at(sample - 1).toDouble()))
                throw std::runtime_error(
                    ("The dynamic voltage trace is invalid or unordered for " +
                     expectedSignalName.toStdString() + ".")
                        .c_str());
              mean += value;
              ++cycleIndex;
            }
            if (cycleIndex != measuredSamples)
              throw std::runtime_error(
                  ("The dynamic voltage trace has inconsistent first-cycle "
                   "samples for " +
                   expectedSignalName.toStdString() + ".")
                      .c_str());
            double squaredAcVoltage = 0.0;
            double measuredVoltagePu = 0.0;
            if (mode == QStringLiteral("DP")) {
              if (std::abs(traceTimes.first().toDouble()) > 1e-12)
                throw std::runtime_error(
                    "The DP initialization trace does not start at t=0.");
              if (trace.value(QStringLiteral("unit")).toString() !=
                  QStringLiteral("pu"))
                throw std::runtime_error(
                    ("The DP three-phase voltage magnitude is not logged in "
                     "per-unit for " +
                     expectedSignalName.toStdString() + ".")
                        .c_str());
              measuredVoltagePu = mean;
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
                   std::to_string(maximumErrorPu) +
                   " pu; measured=" + std::to_string(measuredVoltagePu) +
                   " pu, PF=" + std::to_string(pfVoltagePu) +
                   " pu, bus=" + busName.toStdString() + ").")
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
                  angleTimes.size() != angleValues.size() ||
                  angleTimes.isEmpty() ||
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
                const double time = traceTimes.at(sample).toDouble();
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
          arguments.indexOf(QStringLiteral("--expect-pf-reference"));
      if (pfReferenceIndex >= 0) {
        if (mode != QStringLiteral("PF") ||
            pfReferenceIndex + 1 >= arguments.size())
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
        const QString caseNumber = arguments.at(pfReferenceIndex + 1);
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
        int maximumVoltageErrorBus = -1;
        double actualVoltageAtMaximumError = 0.0;
        double referenceVoltageAtMaximumError = 0.0;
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
          const double actualVoltage = actualVoltages.at(i).toDouble();
          const double referenceVoltage = voltageByBusNumber.value(busNumber);
          const double voltageError =
              std::abs(actualVoltage - referenceVoltage);
          if (voltageError > maximumVoltageError) {
            maximumVoltageError = voltageError;
            maximumVoltageErrorBus = busNumber;
            actualVoltageAtMaximumError = actualVoltage;
            referenceVoltageAtMaximumError = referenceVoltage;
          }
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
          throw std::runtime_error(
              ("MATPOWER PF voltage error for IEEE" + caseNumber.toStdString() +
               " is " + std::to_string(maximumVoltageError) +
               " pu, above the allowed " + std::to_string(maxAllowedError) +
               " pu at bus " + std::to_string(maximumVoltageErrorBus) +
               " (actual " + std::to_string(actualVoltageAtMaximumError) +
               " pu, reference " +
               std::to_string(referenceVoltageAtMaximumError) + " pu).")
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
          arguments.indexOf(QStringLiteral("--dump-cim-results"));
      if (resultDumpIndex >= 0) {
        if (resultDumpIndex + 1 >= arguments.size())
          throw std::runtime_error(
              "Pass a JSON path after --dump-cim-results.");
        const QVariantMap dump{
            {QStringLiteral("configuration"), controller.configuration()},
            {QStringLiteral("results"), result}};
        QFile dumpFile(arguments.at(resultDumpIndex + 1));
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
            signalName.startsWith(QStringLiteral("Measured active power · ")) ||
            signalName.startsWith(
                QStringLiteral("Measured reactive power · ")) ||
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
        const auto sampleTimesValid = [&expectedDuration](
                                          const QVariantList &times) {
          if (times.size() < 3 || std::abs(times.first().toDouble()) > 1e-12 ||
              times.last().toDouble() > expectedDuration + 1e-9)
            return false;
          for (qsizetype i = 0; i < times.size(); ++i) {
            const double time = times.at(i).toDouble();
            if (!std::isfinite(time) ||
                (i > 0 && time <= times.at(i - 1).toDouble()))
              return false;
          }
          return true;
        };
        const auto interpolate = [](const QVariantList &times,
                                    const QVariantList &values, double time) {
          const auto upper =
              std::lower_bound(times.cbegin(), times.cend(), time,
                               [](const QVariant &entry, double requested) {
                                 return entry.toDouble() < requested;
                               });
          if (upper == times.cbegin())
            return values.first().toDouble();
          if (upper == times.cend())
            return values.last().toDouble();
          const qsizetype right = std::distance(times.cbegin(), upper);
          const qsizetype left = right - 1;
          const double t0 = times.at(left).toDouble();
          const double t1 = times.at(right).toDouble();
          const double y0 = values.at(left).toDouble();
          const double y1 = values.at(right).toDouble();
          return y0 + (y1 - y0) * (time - t0) / (t1 - t0);
        };
        const auto sampleCorrelation =
            [&interpolate](const QVariantList &leftTimes,
                           const QVariantList &leftValues,
                           const QVariantList &rightTimes,
                           const QVariantList &rightValues) {
              constexpr qsizetype sampleCount = 256;
              const double start = std::max(leftTimes.first().toDouble(),
                                            rightTimes.first().toDouble());
              const double end = std::min(leftTimes.last().toDouble(),
                                          rightTimes.last().toDouble());
              if (!(end > start))
                return std::numeric_limits<double>::quiet_NaN();
              std::array<double, sampleCount> left{};
              std::array<double, sampleCount> right{};
              double leftMean = 0.0;
              double rightMean = 0.0;
              for (qsizetype i = 0; i < sampleCount; ++i) {
                const double time =
                    start +
                    (end - start) * i / static_cast<double>(sampleCount - 1);
                left[static_cast<std::size_t>(i)] =
                    interpolate(leftTimes, leftValues, time);
                right[static_cast<std::size_t>(i)] =
                    interpolate(rightTimes, rightValues, time);
                leftMean += left[static_cast<std::size_t>(i)];
                rightMean += right[static_cast<std::size_t>(i)];
              }
              leftMean /= sampleCount;
              rightMean /= sampleCount;
              double covariance = 0.0;
              double leftSquared = 0.0;
              double rightSquared = 0.0;
              for (qsizetype i = 0; i < sampleCount; ++i) {
                const double leftDelta =
                    left[static_cast<std::size_t>(i)] - leftMean;
                const double rightDelta =
                    right[static_cast<std::size_t>(i)] - rightMean;
                covariance += leftDelta * rightDelta;
                leftSquared += leftDelta * leftDelta;
                rightSquared += rightDelta * rightDelta;
              }
              return covariance /
                     std::sqrt(std::max(1e-30, leftSquared * rightSquared));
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
              !sampleTimesValid(times) ||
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
               name.startsWith(QStringLiteral("Voltage at ")) &&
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
            std::array<QVariantList, 3> phaseTimes;
            phaseValues[0] = values;
            phaseTimes[0] = times;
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
              const QVariantList phaseTimeValues =
                  phaseMap.value(QStringLiteral("times")).toList();
              if (!sampleTimesValid(phaseTimeValues)) {
                allPhasesPresent = false;
                break;
              }
              phaseTimes[static_cast<std::size_t>(phase)] = phaseTimeValues;
              phaseValues[static_cast<std::size_t>(phase)] =
                  phaseMap.value(QStringLiteral("values")).toList();
            }
            std::array<double, 3> acRms{};
            std::array<double, 3> phaseMeans{};
            bool eachPhaseIsWaveform = allPhasesPresent;
            for (int phase = 0; eachPhaseIsWaveform && phase < 3; ++phase) {
              const QVariantList &samples =
                  phaseValues[static_cast<std::size_t>(phase)];
              if (samples.size() !=
                      phaseTimes[static_cast<std::size_t>(phase)].size() ||
                  samples.size() < 3 ||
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
                const double correlation = sampleCorrelation(
                    phaseTimes[0], phaseValues[0],
                    phaseTimes[static_cast<std::size_t>(phase)],
                    phaseValues[static_cast<std::size_t>(phase)]);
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
            std::array<QVariantList, 3> phaseTimes;
            const QVariantMap phaseAMap = entry.toMap();
            const QVariantList phaseATimes =
                phaseAMap.value(QStringLiteral("times")).toList();
            if (!sampleTimesValid(phaseATimes))
              continue;
            phaseTimes[0] = phaseATimes;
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
              const QVariantList phaseTimeValues =
                  phaseMap.value(QStringLiteral("times")).toList();
              if (!sampleTimesValid(phaseTimeValues)) {
                complete = false;
                break;
              }
              phaseTimes[static_cast<std::size_t>(phase)] = phaseTimeValues;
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
              if (values.size() !=
                      phaseTimes[static_cast<std::size_t>(phase)].size() ||
                  values.size() < 3 ||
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
              const double correlation =
                  sampleCorrelation(phaseTimes[0], phases[0],
                                    phaseTimes[static_cast<std::size_t>(phase)],
                                    phases[static_cast<std::size_t>(phase)]);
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
  return std::nullopt;
}
