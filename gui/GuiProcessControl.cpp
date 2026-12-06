// SPDX-License-Identifier: MPL-2.0

#include "GuiProcessControl.h"

#include <QElapsedTimer>
#include <QProcess>
#include <QStandardPaths>
#include <QStringList>
#include <QThread>

#if defined(Q_OS_UNIX)
#include <cerrno>
#include <csignal>
#include <sys/types.h>
#include <unistd.h>
#endif

namespace GuiProcessControl {

#if defined(Q_OS_WIN)
namespace {
bool terminateWindowsProcessTree(qint64 processId, bool force, int timeoutMs) {
  const QString taskkill =
      QStandardPaths::findExecutable(QStringLiteral("taskkill"));
  if (taskkill.isEmpty())
    return false;
  QProcess terminator;
  QStringList arguments{QStringLiteral("/PID"), QString::number(processId),
                        QStringLiteral("/T")};
  if (force)
    arguments.push_back(QStringLiteral("/F"));
  const int boundedTimeoutMs = qMax(1, timeoutMs);
  QElapsedTimer wait;
  wait.start();
  terminator.start(taskkill, arguments);
  if (!terminator.waitForStarted(boundedTimeoutMs)) {
    if (terminator.state() != QProcess::NotRunning) {
      terminator.kill();
      terminator.waitForFinished(100);
    }
    return false;
  }
  const int remainingTimeoutMs =
      qMax(0, boundedTimeoutMs - static_cast<int>(wait.elapsed()));
  if (terminator.state() != QProcess::NotRunning &&
      !terminator.waitForFinished(remainingTimeoutMs)) {
    terminator.kill();
    terminator.waitForFinished(100);
    return false;
  }
  return terminator.exitStatus() == QProcess::NormalExit &&
         terminator.exitCode() == 0;
}
} // namespace
#endif

void prepareForLaunch(QProcess &process) {
#if defined(Q_OS_UNIX)
  process.setChildProcessModifier([]() { ::setsid(); });
#else
  Q_UNUSED(process);
#endif
}

bool terminateAndWait(QProcess &process, int gracefulTimeoutMs,
                      int forcedTimeoutMs) {
  if (process.state() == QProcess::NotRunning)
    return true;

#if defined(Q_OS_UNIX)
  const pid_t processId = static_cast<pid_t>(process.processId());
  if (processId <= 0)
    return false;
  const auto groupExists = [processId]() {
    if (::kill(-processId, 0) == 0)
      return true;
    return errno == EPERM;
  };
  if (::kill(-processId, SIGTERM) != 0 && errno != ESRCH)
    process.terminate();
  QElapsedTimer gracefulWait;
  gracefulWait.start();
  while (groupExists() && gracefulWait.elapsed() < gracefulTimeoutMs) {
    process.waitForFinished(20);
    QThread::msleep(10);
  }
  if (groupExists())
    ::kill(-processId, SIGKILL);
  if (process.state() != QProcess::NotRunning)
    process.waitForFinished(forcedTimeoutMs);
  QElapsedTimer forcedWait;
  forcedWait.start();
  while (groupExists() && forcedWait.elapsed() < forcedTimeoutMs)
    QThread::msleep(10);
  return process.state() == QProcess::NotRunning && !groupExists();
#elif defined(Q_OS_WIN)
  const qint64 processId = process.processId();
  if (processId <= 0)
    return false;
  // taskkill /T preserves process ancestry while asking Windows to stop the
  // process tree. If it does not exit gracefully, repeat with /F after the
  // requested grace period, even when the root process has already exited.
  const bool gracefulTreeStopRequested =
      terminateWindowsProcessTree(processId, false, gracefulTimeoutMs);
  if (!gracefulTreeStopRequested)
    process.terminate();
  process.waitForFinished(gracefulTimeoutMs);

  const bool forcedTreeStopRequested =
      terminateWindowsProcessTree(processId, true, forcedTimeoutMs);
  if (!forcedTreeStopRequested && process.state() != QProcess::NotRunning)
    process.kill();
  if (process.state() != QProcess::NotRunning)
    process.waitForFinished(forcedTimeoutMs);
  return process.state() == QProcess::NotRunning &&
         (gracefulTreeStopRequested || forcedTreeStopRequested);
#else
  process.terminate();
  if (process.waitForFinished(gracefulTimeoutMs) ||
      process.state() == QProcess::NotRunning)
    return true;

  process.kill();
  return process.waitForFinished(forcedTimeoutMs) ||
         process.state() == QProcess::NotRunning;
#endif
}

} // namespace GuiProcessControl
