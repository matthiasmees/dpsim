#include "GuiPlotWorkspaceLayouts.h"

#include <QSettings>

namespace GuiPlotWorkspaceLayouts {
namespace {

QStringList readNames(QSettings &settings) {
  settings.beginGroup(QStringLiteral("PlotWorkspace"));
  const QStringList storedNames =
      settings.value(QStringLiteral("layoutNames")).toStringList();
  settings.endGroup();
  return storedNames;
}

} // namespace

QStringList names() {
  QSettings settings;
  return readNames(settings);
}

QVariantMap load(const QString &name) {
  const QString cleanName = name.trimmed();
  if (cleanName.isEmpty())
    return {};

  QSettings settings;
  settings.beginGroup(QStringLiteral("PlotWorkspace"));
  settings.beginGroup(QStringLiteral("layouts"));
  const QVariantMap layout = settings.value(cleanName).toMap();
  settings.endGroup();
  settings.endGroup();
  return layout;
}

void save(const QString &name, const QVariantMap &layout) {
  const QString cleanName = name.trimmed();
  if (cleanName.isEmpty() || layout.isEmpty())
    return;

  QSettings settings;
  settings.beginGroup(QStringLiteral("PlotWorkspace"));
  settings.beginGroup(QStringLiteral("layouts"));
  settings.setValue(cleanName, layout);
  settings.endGroup();

  QStringList storedNames =
      settings.value(QStringLiteral("layoutNames")).toStringList();
  if (!storedNames.contains(cleanName))
    storedNames.push_back(cleanName);
  storedNames.sort(Qt::CaseInsensitive);
  settings.setValue(QStringLiteral("layoutNames"), storedNames);
  settings.endGroup();
}

void remove(const QString &name) {
  const QString cleanName = name.trimmed();
  if (cleanName.isEmpty())
    return;

  QSettings settings;
  settings.beginGroup(QStringLiteral("PlotWorkspace"));
  settings.beginGroup(QStringLiteral("layouts"));
  settings.remove(cleanName);
  settings.endGroup();

  QStringList storedNames =
      settings.value(QStringLiteral("layoutNames")).toStringList();
  storedNames.removeAll(cleanName);
  settings.setValue(QStringLiteral("layoutNames"), storedNames);
  settings.endGroup();
}

} // namespace GuiPlotWorkspaceLayouts
