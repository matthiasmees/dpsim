// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QStringList>

#include <optional>

class GuiController;

/// Apply controller-dependent startup options and dispatch controller commands
/// that do not require a QML engine.
std::optional<int>
dispatchControllerStartupCommands(GuiController &controller,
                                  const QStringList &arguments);
