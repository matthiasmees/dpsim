// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QString>
#include <QtGlobal>

#include <atomic>
#include <memory>

/// Mutable lifecycle data for one asynchronous GUI simulation run.
///
/// The controller owns this value and remains the only writer on the GUI
/// thread. A worker receives the shared cancellation token and its own
/// progress channel when the run starts.
struct GuiSimulationRunState {
  QString activeRunId;
  quint64 sequence = 0;
  double progress = 0.0;
  bool progressIndeterminate = false;
  bool preflighting = false;
  bool running = false;
  std::shared_ptr<std::atomic_bool> stopRequested;
};
