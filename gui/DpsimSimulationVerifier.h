// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QStringList>

#include <optional>

int verifySsnRlcPowerFlow();
std::optional<int>
verifyDpsimSimulationCommands(const QStringList &arguments);
