// SPDX-License-Identifier: MPL-2.0

#include "GuiProcessControl.h"

#include <QProcess>

namespace GuiProcessControl {

bool terminateAndWait(QProcess &process, int gracefulTimeoutMs,
                      int forcedTimeoutMs) {
  if (process.state() == QProcess::NotRunning)
    return true;

  process.terminate();
  if (process.waitForFinished(gracefulTimeoutMs) ||
      process.state() == QProcess::NotRunning)
    return true;

  process.kill();
  return process.waitForFinished(forcedTimeoutMs) ||
         process.state() == QProcess::NotRunning;
}

} // namespace GuiProcessControl
