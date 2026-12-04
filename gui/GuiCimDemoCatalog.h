// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QString>
#include <QVariantMap>

namespace GuiCimDemoCatalog {

struct Demo {
  QString name;
  QString profileFile;
};

/// Return the immutable built-in CIM demo descriptor, or nullptr if unknown.
const Demo *find(const QString &demoId);

/// Apply a profile-hash-verified cached layout to a prepared configuration.
bool applyLayoutCache(const QString &demoId, QVariantMap &configuration);

} // namespace GuiCimDemoCatalog
