// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QString>

namespace GuiPlotImageExport {

QString temporarySnapshotPath();
void removeTemporarySnapshot(const QString &path);
bool exportSnapshot(const QString &pngPath, const QString &path,
                    QString *errorMessage = nullptr);

} // namespace GuiPlotImageExport
