// SPDX-License-Identifier: MPL-2.0
#pragma once

class QProcess;

namespace GuiProcessControl {

/// Stop a child process gracefully, then force it to stop if needed.
/// Returns false only if the child is still running after both waits.
bool terminateAndWait(QProcess &process, int gracefulTimeoutMs = 2000,
                      int forcedTimeoutMs = 1000);

} // namespace GuiProcessControl
