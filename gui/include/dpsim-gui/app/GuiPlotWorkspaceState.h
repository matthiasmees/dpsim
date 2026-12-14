// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <QVariantMap>

struct GuiPlotWorkspaceState {
  QVariantMap value;

  bool replace(const QVariantMap &next) {
    if (value == next)
      return false;
    value = next;
    return true;
  }
};
