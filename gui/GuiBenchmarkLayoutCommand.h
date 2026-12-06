// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QStringList>

#include <optional>

class GuiController;

std::optional<int> dispatchBenchmarkLayoutCommand(GuiController &controller,
                                                  const QStringList &arguments);
