// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <QString>

struct GuiOutputRetentionResult {
  qsizetype removedFiles = 0;
  qsizetype removedDirectories = 0;
  quint64 removedBytes = 0;
};

class GuiOutputRetention {
public:
  // Removes only old, internally generated simulation outputs. Plot snapshots
  // and user-authored project files are intentionally outside this policy.
  static GuiOutputRetentionResult prune(const QString &appDataDirectory);
};
