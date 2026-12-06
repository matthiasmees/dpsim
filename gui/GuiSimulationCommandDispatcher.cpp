// SPDX-License-Identifier: MPL-2.0

#include "GuiSimulationCommandDispatcher.h"

#include "CimImportVerifier.h"
#include "DpsimIeee9Runner.h"
#include "DpsimSimulationVerifier.h"
#include "GuiController.h"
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
              QStringList{QStringLiteral("PF")} ||
          modesFor(QStringLiteral("emt3-canvas")) !=
              QStringList{QStringLiteral("PF"), QStringLiteral("DP"),
                          QStringLiteral("EMT")})
        throw std::runtime_error(
            "The GUI domain selector does not match template SSN support.");
      GuiController startupDefaults;
      startupDefaults.setTemplateId(QStringLiteral("ieee9-pf"));
      if (startupDefaults.mode() != QStringLiteral("PF"))
        throw std::runtime_error("Selecting the IEEE9 template did not select "
                                 "its supported PF domain.");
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
  if (arguments.contains(QStringLiteral("--verify-ieee9-edits")))
    return verifyIeee9Edits();
  if (arguments.contains(QStringLiteral("--run-ieee9-timing-smoke"))) {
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
  return std::nullopt;
}
