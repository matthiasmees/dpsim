// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QString>

namespace GuiSignalMetadata {

/// Infer the display unit for a solver CSV signal or GUI fallback result key.
/// The mode is used only for the legacy aggregate voltage/current result keys.
QString unitForSignal(const QString &name, const QString &mode = {});

} // namespace GuiSignalMetadata
