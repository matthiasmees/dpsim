#pragma once

#include <QStringList>
#include <QVariantMap>

namespace GuiPlotWorkspaceLayouts {

QStringList names();
QVariantMap load(const QString &name);
void save(const QString &name, const QVariantMap &layout);
void remove(const QString &name);

} // namespace GuiPlotWorkspaceLayouts
