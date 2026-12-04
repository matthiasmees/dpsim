#include "LoggingBehaviorVerifier.h"

#include "GuiController.h"

#include <QCoreApplication>
#include <QEventLoop>
#include <QMetaObject>
#include <QTextStream>
#include <QVariant>

#include <cstdio>
#include <cstdlib>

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
      logs[0] != entries[0].toMap().value(QStringLiteral("message")).toString() ||
      logs[1] != entries[1].toMap().value(QStringLiteral("message")).toString() ||
      logs[2] != entries[2].toMap().value(QStringLiteral("message")).toString()) {
    QTextStream(stderr)
        << "Activity severity or message ordering is inconsistent.\n";
    return EXIT_FAILURE;
  }

  QTextStream(stdout) << "Activity keeps full messages and distinguishes "
                         "errors, warnings and general updates: passed\n";
  return EXIT_SUCCESS;
}

int verifyLoggingCheckbox(GuiController &controller, QObject *root) {
  QObject *loggingPopup = root ? root->findChild<QObject *>(
                                    QStringLiteral("loggingPopup"))
                               : nullptr;
  QObject *currentPhases = root ? root->findChild<QObject *>(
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
      << ", can turn on=" << canTurnOn << ", can turn off=" << canTurnOff
      << ")\n";
  return passed ? EXIT_SUCCESS : EXIT_FAILURE;
}
