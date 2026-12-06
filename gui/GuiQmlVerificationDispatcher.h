// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QStringList>

#include <optional>

class GuiController;
class QQmlApplicationEngine;

std::optional<int> dispatchGuiQmlVerifierCommands(GuiController &controller,
                                                  QQmlApplicationEngine &engine,
                                                  const QStringList &arguments);
