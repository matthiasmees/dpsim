// SPDX-License-Identifier: MPL-2.0
#pragma once

class QProcess;

namespace GuiProcessControl {

/// Configure a process to own a cancellable process group on platforms that
/// support it. Call before QProcess::start().
void prepareForLaunch(QProcess &process);

/// Stop a child process gracefully, then force it to stop if needed.
/// Also stops descendants created by the managed process.
/// Returns false if the managed process is still running or if the platform
/// process-tree stop could not be confirmed.
bool terminateAndWait(QProcess &process, int gracefulTimeoutMs = 2000,
                      int forcedTimeoutMs = 1000);

} // namespace GuiProcessControl
