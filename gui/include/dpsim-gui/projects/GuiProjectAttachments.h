#pragma once

#include <QString>
#include <QVariantMap>
#include <functional>

namespace GuiProjectAttachments {

using ArchiveSnapshot =
    std::function<QString(const QString &, const QVariantMap &)>;

// Copies referenced plot results into a project workspace so a saved project
// remains portable across machines and operating systems.
bool prepareWorkspaceForSave(QVariantMap *workspace, QString *error,
                             QString *guidance);

// Restores embedded plot snapshots and raw result files into local storage.
// The workspace is updated only after every attachment has been restored.
bool restoreWorkspace(QVariantMap *workspace, const QString &dataDirectory,
                      const ArchiveSnapshot &archiveSnapshot, QString *error);

} // namespace GuiProjectAttachments
