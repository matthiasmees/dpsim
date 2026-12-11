// SPDX-License-Identifier: MPL-2.0
#pragma once

#include "SimulationAdapter.h"

#include <QString>

/// Registered network sources and the checkout used to discover C++ examples.
struct GuiSourceCatalogState {
  DpsimSimulationAdapter adapter;
  QString dpsimSourceRoot;

  void reloadIntegratedCppExamples();
};
