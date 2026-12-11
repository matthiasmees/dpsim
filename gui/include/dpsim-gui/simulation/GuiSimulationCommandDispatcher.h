// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QStringList>

#include <optional>

std::optional<int>
dispatchSimulationVerificationCommands(const QStringList &arguments);
