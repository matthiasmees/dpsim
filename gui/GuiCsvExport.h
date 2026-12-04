// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QTextStream>
#include <QVariantList>
#include <QVariantMap>

namespace GuiCsvExport {
/// Stream current run results as a PF table or time-series CSV.
/// On failure, returns false and provides a user-facing reason.
bool writeRunResultsCsv(QTextStream &stream, const QString &mode,
                        const QVariantMap &results, QString *error);

/// Stream selected plot-workspace columns in the workspace export format.
void writePlotWorkspaceCsv(QTextStream &stream, const QVariantList &columns);
/// Atomically write selected plot-workspace columns to a CSV file.
bool savePlotWorkspaceCsv(const QString &path, const QVariantList &columns,
                          QString *error = nullptr);
} // namespace GuiCsvExport
