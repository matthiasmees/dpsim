// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QByteArray>
#include <QString>
#include <QtGlobal>

/// Document identity, revision, persistence, and recovery lifecycle state.
///
/// GuiController owns this value and publishes its fields through the
/// established QObject properties and signals.
struct GuiProjectSessionState {
  QString path;
  QString recoverySnapshotPath;
  QByteArray savedFingerprint;
  quint64 revision = 0;
  bool modified = false;
  bool recoveryAvailable = false;
  bool recoveryDecisionMade = true;
  bool writingRecoverySnapshot = false;
  bool restoringRecoverySnapshot = false;
  bool includeRunResults = true;
  bool saving = false;
  bool loading = false;
};
