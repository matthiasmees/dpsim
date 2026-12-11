#include "RecoverySnapshotVerifier.h"

#include "GuiController.h"
#include "GuiPaths.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QTextStream>
#include <QVariant>

#include <cstdlib>
#include <exception>
#include <stdexcept>

int verifyRecoverySnapshot() {
  QStandardPaths::setTestModeEnabled(true);
  try {
    const QString appDataDirectory = GuiPaths::appDataDirectory();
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
