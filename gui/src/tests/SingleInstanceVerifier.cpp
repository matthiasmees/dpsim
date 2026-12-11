// SPDX-License-Identifier: MPL-2.0

#include "SingleInstanceVerifier.h"

#include "SingleInstanceGuard.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QProcess>
#include <QTextStream>
#include <QUuid>

#include <cstdlib>

int verifySingleInstanceGuard() {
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
  const bool passed = primaryOutcome == SingleInstanceGuard::Outcome::Primary &&
                      duplicateProcess.exitStatus() == QProcess::NormalExit &&
                      duplicateProcess.exitCode() == EXIT_SUCCESS &&
                      activationRequested;
  QTextStream(stdout) << "Single-instance guard "
                      << (passed ? "passed" : "failed")
                      << " (second process activated the existing instance)\n";
  return passed ? EXIT_SUCCESS : EXIT_FAILURE;
}
