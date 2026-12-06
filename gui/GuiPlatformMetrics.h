// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QtGlobal>

namespace GuiPlatformMetrics {

struct ProcessSnapshot {
  qint64 residentMemoryKiB = -1;
  qint64 peakResidentMemoryKiB = -1;
  qint64 userCpuMs = -1;
  qint64 systemCpuMs = -1;
};

/// Capture current-process CPU time and resident memory where supported.
ProcessSnapshot currentProcess();

} // namespace GuiPlatformMetrics
