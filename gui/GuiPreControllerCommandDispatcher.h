// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QStringList>

#include <optional>

/// Dispatch commands that complete before the application controller or QML
/// engine needs to be constructed.
std::optional<int> dispatchPreControllerCommands(const QStringList &arguments);
