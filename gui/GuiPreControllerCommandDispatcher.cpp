// SPDX-License-Identifier: MPL-2.0

#include "GuiPreControllerCommandDispatcher.h"

#include "BlankEmt3SmokeCommand.h"
#include "BlankEmt3TransformerSmokeCommand.h"
#include "CanvasMultiDomainSmokeCommand.h"
#include "CanvasPvGeneratorSmokeCommand.h"
#include "DpsimPh3SsnSmokeCommand.h"
#include "Emt3GroundSmokeCommand.h"
#include "GuiCaseFileRoundTripVerifier.h"
#include "GuiCimLayoutCacheCommand.h"
#include "GuiCppExampleCommandDispatcher.h"
#include "GuiOutputRetention.h"
#include "GuiOutputRetentionVerifier.h"
#include "GuiPaths.h"
#include "GuiRunCaseCommand.h"
#include "GuiSimulationCommandDispatcher.h"
#include "InductionMotorTripRegression.h"
#include "LoggingBehaviorVerifier.h"
#include "LoggingSettingsVerifier.h"
#include "SingleInstanceGuard.h"
#include "SingleInstanceVerifier.h"

#include <QTextStream>

#include <cstdlib>

std::optional<int> dispatchPreControllerCommands(const QStringList &arguments) {
  const int singleInstanceClientIndex =
      arguments.indexOf(QStringLiteral("--verify-single-instance-client"));
  if (singleInstanceClientIndex >= 0 &&
      arguments.size() > singleInstanceClientIndex + 1) {
    SingleInstanceGuard duplicate(arguments.at(singleInstanceClientIndex + 1));
    return duplicate.acquire() ==
                   SingleInstanceGuard::Outcome::ExistingActivated
               ? EXIT_SUCCESS
               : EXIT_FAILURE;
  }
  if (arguments.contains(QStringLiteral("--verify-single-instance")))
    return verifySingleInstanceGuard();
  if (arguments.contains(QStringLiteral("--verify-output-retention")))
    return verifyOutputRetention();
  if (arguments.contains(QStringLiteral("--verify-logging-settings")))
    return verifyLoggingSettings();
  if (arguments.contains(QStringLiteral("--verify-built-in-logging")))
    return verifyBuiltInLogging();
  if (arguments.contains(QStringLiteral("--prune-generated-output"))) {
    const GuiOutputRetentionResult result =
        GuiOutputRetention::prune(GuiPaths::appDataDirectory());
    QTextStream(stdout) << "Removed " << result.removedFiles
                        << " old result CSVs and " << result.removedDirectories
                        << " old run folders; freed "
                        << static_cast<double>(result.removedBytes) /
                               (1024.0 * 1024.0)
                        << " MiB. Saved plot snapshots were preserved.\n";
    return EXIT_SUCCESS;
  }
  if (const auto result = dispatchCimLayoutCacheCommands(arguments))
    return result;
  if (const auto result = dispatchSimulationVerificationCommands(arguments))
    return result;
  if (arguments.contains(QStringLiteral("--run-canvas-pv-generator-smoke")))
    return runCanvasPvGeneratorSmoke();
  if (arguments.contains(QStringLiteral("--run-dp-ph3-ssn-smoke")))
    return runDpsimPh3SsnSmoke();
  if (arguments.contains(
          QStringLiteral("--run-dp-ph3-ssn-current-source-smoke")))
    return runDpsimPh3SsnCurrentSourceSmoke();
  if (arguments.contains(QStringLiteral("--run-canvas-multidomain-smoke")))
    return runCanvasMultiDomainSmoke();
  if (arguments.contains(
          QStringLiteral("--run-induction-motor-trip-regression")))
    return runInductionMotorTripRegression();
  if (arguments.contains(QStringLiteral("--run-emt3-ground-smoke")))
    return runEmt3GroundSmoke();
  if (arguments.contains(QStringLiteral("--run-blank-emt3-transformer-smoke")))
    return runBlankEmt3TransformerSmoke();
  if (arguments.contains(QStringLiteral("--run-blank-emt3-smoke")))
    return runBlankEmt3Smoke();
  if (const auto result = dispatchCppExampleCommands(arguments))
    return result;
  if (arguments.contains(QStringLiteral("--verify-case-file-roundtrip")))
    return verifyGuiCaseFileRoundTrip();
  return runCaseCommand(arguments);
}
