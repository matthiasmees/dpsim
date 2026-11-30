// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <QStringList>

namespace GuiZipArchive {

// Extract only XML/RDF CGMES profiles from a ZIP archive into destination.
// Throws std::runtime_error when the archive is malformed or exceeds limits.
QStringList extractCimProfiles(const QString &archivePath,
                               const QString &destination);

} // namespace GuiZipArchive
