#pragma once

#include <QString>
#include <QVariantMap>

namespace GuiProjectAttachments {

// Copies referenced plot results into a project workspace so a saved project
// remains portable across machines and operating systems.
bool prepareWorkspaceForSave(QVariantMap *workspace, QString *error,
                             QString *guidance);

} // namespace GuiProjectAttachments
