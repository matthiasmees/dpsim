// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QStringList>

#include <optional>

class GuiController;
class QQmlApplicationEngine;

std::optional<int> verifyCimSimulation(GuiController &controller,
                                       QQmlApplicationEngine &engine,
                                       const QStringList &arguments);
