// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QUndoStack>
#include <QVariantMap>
#include <QtGlobal>

/// Undo history and transient edit guards for one controller editing session.
struct GuiEditHistoryState {
  QUndoStack stack;
  quint64 epoch = 0;
  QVariantMap lastSnapshot;
  bool initializing = true;
  bool restoring = false;
  bool batching = false;
};
