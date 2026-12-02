// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems,
// EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <dpsim-models/SystemTopology.h>

#include <filesystem>

namespace CPS {

class SystemTopologyRenderer {
public:
  enum class Layout { LeftToRight, TopToBottom, Quadratic };

  // Visual styling, spacing and collision handling use renderer defaults.
  struct Options {
    Layout layout = Layout::LeftToRight;
    // Graphviz still supplies edge splines when false. This avoids the
    // quadratic collision-aware router for very large editable canvases.
    bool routeConnections = true;
    bool spaciousLayout = false;
    bool guiBlocks = false;
  };

  SystemTopologyRenderer(const SystemTopology &system,
                         std::filesystem::path symbolDirectory);

  SystemTopologyRenderer(const SystemTopology &system,
                         std::filesystem::path symbolDirectory,
                         Options options);

  void renderSvg(const std::filesystem::path &filename) const;

  String renderSvg() const;

private:
  const SystemTopology &mSystem;
  std::filesystem::path mSymbolDirectory;
  Options mOptions;
};

} // namespace CPS
