// SPDX-License-Identifier: MPL-2.0

#include "GuiSimulationCommandDispatcher.h"

#include "CimImportVerifier.h"
#include "DpsimIeee9Runner.h"
#include "DpsimSimulationVerifier.h"
#include "GuiController.h"
#include "GuiDefaultNetworkConfiguration.h"
#include "GuiSimulationPreflight.h"
#include "Ieee9EditsVerifier.h"
#include "LayoutPersistenceVerifier.h"
#include "NetworkValidatorVerifier.h"
#include "ProjectPersistenceVerifier.h"
#include "RecoverySnapshotVerifier.h"
#include "SimulationAdapter.h"
#include "SimulationErrorDetails.h"
#include "UndoRedoVerifier.h"

#ifdef DPSIM_GUI_ENABLE_QML_TESTS
#include "CsvResultSamplingVerifier.h"
#include "SequentialRunsVerifier.h"
#endif

#include <QSet>
#include <QTemporaryDir>
#include <QTextStream>

#include <cmath>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>

std::optional<int>
dispatchSimulationVerificationCommands(const QStringList &arguments) {
  if (arguments.contains(QStringLiteral("--solve-ieee9-pf"))) {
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
  if (arguments.contains(QStringLiteral("--verify-cim-import")))
    return verifyCimImport(arguments);
  if (arguments.contains(QStringLiteral("--verify-hvdc-mmc-example"))) {
    try {
      const QString exampleId =
          QStringLiteral("cpp-EMT_SSN_MMC_Matlab_P2P_HotStart");
      QVariantMap example;
      for (const QVariant &value : DpsimSimulationAdapter{}.templates()) {
        const QVariantMap entry = value.toMap();
        if (entry.value(QStringLiteral("id")).toString() == exampleId) {
          example = entry;
          break;
        }
      }
      if (example.isEmpty() ||
          example.value(QStringLiteral("name")).toString() !=
              QStringLiteral("HVDC transmission line · C++ reference") ||
          example.value(QStringLiteral("modes")).toStringList() !=
              QStringList{QStringLiteral("EMT")})
        throw std::runtime_error(
            "The HVDC MMC example is missing or advertises an unsupported "
            "simulation domain.");

      const QVariantList bindings =
          example.value(QStringLiteral("argumentBindings")).toList();
      if (bindings.size() != 2 ||
          bindings[0]
                  .toMap()
                  .value(QStringLiteral("configurationKey"))
                  .toString() != QStringLiteral("timeStepSeconds") ||
          bindings[1]
                  .toMap()
                  .value(QStringLiteral("configurationKey"))
                  .toString() != QStringLiteral("simulationTimeSeconds"))
        throw std::runtime_error(
            "The HVDC MMC example does not bind the GUI timestep and "
            "duration to the C++ runner.");

      QTemporaryDir runDirectory;
      if (!runDirectory.isValid())
        throw std::runtime_error(
            "Could not create a temporary HVDC example run directory.");
      const QVariantMap configuration{
          {QStringLiteral("timeStepSeconds"), 20e-6},
          {QStringLiteral("simulationTimeSeconds"), 0.01},
          {QStringLiteral("_runDirectory"), runDirectory.path()}};
      const QVariantMap result = DpsimSimulationAdapter{}.run(
          QStringLiteral("EMT"), exampleId, configuration);
      const QVariantList times = result.value(QStringLiteral("time")).toList();
      const QVariantList series =
          result.value(QStringLiteral("plotSeries")).toList();
      const double lastTime = times.isEmpty() ? 0.0 : times.back().toDouble();
      if (result.value(QStringLiteral("cancelled")).toBool() ||
          result.value(QStringLiteral("rawSampleCount")).toLongLong() < 2 ||
          series.size() < 2 || !std::isfinite(lastTime) ||
          std::abs(lastTime - 0.01) > 40e-6 ||
          result.value(QStringLiteral("externalLog")).toString().isEmpty())
        throw std::runtime_error(
            "The HVDC MMC example did not return finite plot data through "
            "the GUI runner for the requested 0.01 s duration.");
      QTextStream(stdout) << "HVDC MMC GUI runner passed: " << times.size()
                          << " time samples, " << series.size()
                          << " plotted signals, final time " << lastTime
                          << " s.\n";
      return EXIT_SUCCESS;
    } catch (const std::exception &error) {
      std::cerr << "HVDC MMC GUI verification failed: " << error.what() << '\n';
      return EXIT_FAILURE;
    }
  }
  if (arguments.contains(QStringLiteral("--verify-cim-test-suite")))
    return verifyCimTestArchiveSuite();
  if (arguments.contains(QStringLiteral("--verify-ssn-rlc-pf")))
    return verifySsnRlcPowerFlow();
  if (const auto result = verifyDpsimSimulationCommands(arguments))
    return *result;
#ifdef DPSIM_GUI_ENABLE_QML_TESTS
  if (arguments.contains(QStringLiteral("--verify-csv-result-sampling")))
    return verifyCsvResultSampling();
  if (arguments.contains(QStringLiteral("--verify-sequential-runs")))
    return verifySequentialRuns();
#endif
  if (arguments.contains(QStringLiteral("--verify-ieee9-emt-controller"))) {
    try {
      GuiController controller;
      const QVariantMap pristineCanvas = controller.configuration();
      const double originalRuntime =
          pristineCanvas.value(QStringLiteral("simulationTimeSeconds"), 1.0)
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
                       .value(QStringLiteral("simulationTimeSeconds"), 1.0)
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
      DpsimSimulationAdapter adapter;
      QVariantMap ieee9Configuration;
      for (const QVariant &entry : adapter.templates()) {
        const QVariantMap descriptor = entry.toMap();
        if (descriptor.value(QStringLiteral("id")).toString() ==
            QStringLiteral("ieee9-pf")) {
          ieee9Configuration =
              descriptor.value(QStringLiteral("initialConfiguration")).toMap();
          break;
        }
      }
      if (ieee9Configuration.isEmpty())
        throw std::runtime_error(
            "Could not load built-in IEEE 9 configuration.");
      ieee9Configuration.insert(QStringLiteral("timeStepSeconds"), 1e-4);
      ieee9Configuration.insert(QStringLiteral("simulationTimeSeconds"), 0.05);
      const QVariantMap ieee9Emt =
          adapter.run(QStringLiteral("EMT"), QStringLiteral("ieee9-pf"),
                      ieee9Configuration);
      if (ieee9Emt.value(QStringLiteral("rawSampleCount")).toLongLong() < 2 ||
          ieee9Emt.value(QStringLiteral("plotSeries")).toList().isEmpty())
        throw std::runtime_error(
            "The built-in IEEE 9 template did not run through its registered "
            "SSN EMT models.");
      QTextStream(stdout)
          << "Fresh blank canvas stays idle in EMT; built-in IEEE 9 runs "
             "through SSN EMT models\n";
      return EXIT_SUCCESS;
    } catch (const std::exception &error) {
      QTextStream(stderr) << "IEEE 9 GUI-controller EMT failed: "
                          << error.what() << '\n';
      return EXIT_FAILURE;
    }
  }
  if (arguments.contains(QStringLiteral("--verify-simulation-error-details"))) {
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
  if (arguments.contains(QStringLiteral("--verify-recovery-snapshot")))
    return verifyRecoverySnapshot();
  if (arguments.contains(QStringLiteral("--verify-layout-persistence")))
    return verifyLayoutPersistence();
  if (arguments.contains(QStringLiteral("--verify-project-persistence")))
    return verifyProjectPersistence();
  if (arguments.contains(QStringLiteral("--verify-network-validator"))) {
    return verifyNetworkValidator();
  }
  if (arguments.contains(QStringLiteral("--verify-undo-redo"))) {
    return verifyUndoRedo();
  }
  if (arguments.contains(QStringLiteral("--verify-ieee9-dynamic-ssn-gate"))) {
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
              QStringList{QStringLiteral("PF"), QStringLiteral("SP"),
                          QStringLiteral("DP"), QStringLiteral("EMT")} ||
          modesFor(QStringLiteral("emt3-canvas")) !=
              QStringList{QStringLiteral("PF"), QStringLiteral("SP"),
                          QStringLiteral("DP"), QStringLiteral("DP-DC"),
                          QStringLiteral("EMT"), QStringLiteral("EMT-DC")})
        throw std::runtime_error(
            "The GUI domain selector does not match the supported run modes.");
      GuiController startupDefaults;
      startupDefaults.setTemplateId(QStringLiteral("ieee9-pf"));
      if (startupDefaults.mode() != QStringLiteral("PF"))
        throw std::runtime_error("Selecting the IEEE9 template did not select "
                                 "its supported PF domain.");
      const QVariantMap configuration =
          GuiDefaultNetworkConfiguration::ieee9Network();
      const QVariantMap loggingOptions{
          {QStringLiteral("busVoltages"), true},
          {QStringLiteral("componentCurrents"), true},
          {QStringLiteral("voltageRms"), true},
          {QStringLiteral("voltagePhases"), false},
          {QStringLiteral("currentRms"), true},
          {QStringLiteral("currentPhases"), false}};
      for (const QString &mode :
           {QStringLiteral("DP"), QStringLiteral("EMT")}) {
        const auto preflight = GuiSimulationPreflight::prepare(
            mode, QStringLiteral("ieee9-pf"), configuration, loggingOptions);
        if (!preflight.errors.isEmpty() ||
            !preflight.benchmarkNetworkTranslated)
          throw std::runtime_error(
              (mode + QStringLiteral(" IEEE9 preflight failed: ") +
               preflight.errors.join(QStringLiteral(" | ")))
                  .toStdString());
        const QVariantMap result = DpsimSimulationAdapter{}.run(
            mode, QStringLiteral("ieee9-pf"), preflight.configuration);
        const QVariantList plotSeries =
            result.value(QStringLiteral("plotSeries")).toList();
        QSet<QString> voltageRmsNames;
        bool hasFiniteCurrentRms = false;
        for (const QVariant &value : plotSeries) {
          const QVariantMap signal = value.toMap();
          const QString name = signal.value(QStringLiteral("name")).toString();
          if (name.startsWith(QStringLiteral("Voltage RMS · pu · Node ")))
            voltageRmsNames.insert(name);
          if (mode == QStringLiteral("EMT") &&
              name.startsWith(QStringLiteral("Current RMS · A · "))) {
            for (const QVariant &sample :
                 signal.value(QStringLiteral("values")).toList())
              hasFiniteCurrentRms =
                  hasFiniteCurrentRms ||
                  (std::isfinite(sample.toDouble()) && sample.toDouble() > 0.0);
          }
        }
        bool hasAllBusVoltageRmsSignals = true;
        for (int busNumber = 1; busNumber <= 9; ++busNumber)
          hasAllBusVoltageRmsSignals =
              hasAllBusVoltageRmsSignals &&
              voltageRmsNames.contains(
                  QStringLiteral("Voltage RMS · pu · Node %1").arg(busNumber));
        if (result.value(QStringLiteral("mode")).toString() != mode ||
            result.value(QStringLiteral("rawSampleCount")).toLongLong() < 2 ||
            !result.value(QStringLiteral("powerFlowInitialization"))
                 .toMap()
                 .value(QStringLiteral("converged"))
                 .toBool() ||
            !hasAllBusVoltageRmsSignals || voltageRmsNames.size() != 9 ||
            (mode == QStringLiteral("EMT") && !hasFiniteCurrentRms))
          throw std::runtime_error(
              (mode +
               QStringLiteral(" IEEE9 run returned incomplete RMS results."))
                  .toStdString());
        std::cout << "Built-in IEEE9 " << mode.toStdString() << " passed with "
                  << result.value(QStringLiteral("rawSampleCount")).toLongLong()
                  << " samples.\n";
      }
      return EXIT_SUCCESS;
    } catch (const std::exception &error) {
      std::cerr << "IEEE9 dynamic validation failed: " << error.what() << '\n';
      return EXIT_FAILURE;
    }
  }
  if (arguments.contains(QStringLiteral("--verify-ieee9-edits")))
    return verifyIeee9Edits();
  if (arguments.contains(QStringLiteral("--run-ieee9-timing-smoke"))) {
    DpsimIeee9Runner runner;
    try {
      QVariantMap configuration =
          GuiDefaultNetworkConfiguration::ieee9Network();
      configuration.insert(QStringLiteral("timeStepSeconds"), 1e-4);
      configuration.insert(QStringLiteral("simulationTimeSeconds"), 0.02);
      for (const QString &mode :
           {QStringLiteral("DP"), QStringLiteral("EMT")}) {
        const QVariantMap result = runner.run(mode, configuration);
        if (result.value(QStringLiteral("rawSampleCount")).toLongLong() < 2 ||
            result.value(QStringLiteral("plotSeries")).toList().isEmpty())
          throw std::runtime_error(
              (mode + QStringLiteral(" IEEE9 SSN run omitted dynamic results."))
                  .toStdString());
      }
      std::cout << "IEEE9 direct runner uses the shared DP/EMT SSN network "
                   "assembly.\n";
      return EXIT_SUCCESS;
    } catch (const std::exception &error) {
      std::cerr << "IEEE 9-bus timing smoke failed: " << error.what() << '\n';
      return EXIT_FAILURE;
    }
  }
  return std::nullopt;
}
