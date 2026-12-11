// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QString>

namespace GuiCppExamplePreviewWorkspace {

/// Prepare the isolated working tree needed by bundled C++ topology previews.
bool prepare(const QString &runDirectory, const QString &sourceRoot,
             QString *error = nullptr);

} // namespace GuiCppExamplePreviewWorkspace
