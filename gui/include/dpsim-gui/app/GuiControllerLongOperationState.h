// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <atomic>
#include <memory>

/// UI-facing lifecycle flags for controller operations that outlive one call.
/// The controller remains the transition owner; this value groups state for
/// import, export, preview, and result-workspace work.
struct GuiControllerLongOperationState {
  bool topologyPreviewing = false;
  std::shared_ptr<std::atomic_bool> stopTopologyPreviewRequested;
  bool cimImporting = false;
  bool cppImporting = false;
  bool cppExporting = false;
  bool resultsExporting = false;
  bool plotWorkspaceCsvExporting = false;
  bool plotWorkspaceImageExporting = false;
  bool cimExporting = false;
};
