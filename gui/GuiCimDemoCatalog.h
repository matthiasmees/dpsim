// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QString>
#include <QVariantList>
#include <QVariantMap>

namespace GuiCimDemoCatalog {

struct Demo {
  QString name;
  QString profileFile;
};

/// Return the immutable built-in CIM demo descriptor, or nullptr if unknown.
const Demo *find(const QString &demoId);

/// Return built-in CIM demos as Network Library entries, including their
/// cached bus geometry when the cache matches the source profile.
QVariantList networkLibraryEntries();

/// Apply a profile-hash-verified cached layout to a prepared configuration.
bool applyLayoutCache(const QString &demoId, QVariantMap &configuration);

} // namespace GuiCimDemoCatalog
