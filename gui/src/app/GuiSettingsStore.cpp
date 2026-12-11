#include "GuiSettingsStore.h"

#include <QPair>
#include <QSettings>

#include <algorithm>
#include <cmath>

namespace GuiSettingsStore {
namespace {

QStringList readNames(QSettings &settings) {
  settings.beginGroup(QStringLiteral("PlotWorkspace"));
  const QStringList storedNames =
      settings.value(QStringLiteral("layoutNames")).toStringList();
  settings.endGroup();
  return storedNames;
}

} // namespace

Preferences loadPreferences() {
  QSettings settings;
  Preferences preferences;
  preferences.dpsimSourceRoot =
      settings.value(QStringLiteral("integration/dpsimSourceRoot")).toString();
  const QString storedTheme =
      settings.value(QStringLiteral("appearance/theme"), preferences.theme)
          .toString();
  if (storedTheme == QStringLiteral("Light") ||
      storedTheme == QStringLiteral("Dark") ||
      storedTheme == QStringLiteral("System"))
    preferences.theme = storedTheme;
  preferences.loggingOptions = {
      {QStringLiteral("busVoltages"),
       settings.value(QStringLiteral("logging/busVoltages"), true)},
      {QStringLiteral("componentCurrents"),
       settings.value(QStringLiteral("logging/componentCurrents"), true)},
      {QStringLiteral("power"),
       settings.value(QStringLiteral("logging/power"), true)},
      {QStringLiteral("powerSetpoints"),
       settings.value(QStringLiteral("logging/powerSetpoints"),
                      settings.value(QStringLiteral("logging/power"), true))},
      {QStringLiteral("powerMeasurements"),
       settings.value(QStringLiteral("logging/powerMeasurements"),
                      settings.value(QStringLiteral("logging/power"), true))},
      {QStringLiteral("deviceState"),
       settings.value(QStringLiteral("logging/deviceState"), true)},
      {QStringLiteral("controllerStates"),
       settings.value(QStringLiteral("logging/controllerStates"), false)},
      {QStringLiteral("voltageRms"),
       settings.value(QStringLiteral("logging/voltageRms"), true)},
      {QStringLiteral("voltagePhases"),
       settings.value(QStringLiteral("logging/voltagePhases"), true)},
      {QStringLiteral("currentRms"),
       settings.value(QStringLiteral("logging/currentRms"), true)},
      {QStringLiteral("currentPhases"),
       settings.value(QStringLiteral("logging/currentPhases"), false)}};

  for (const auto &parentAndChildren :
       {qMakePair(QStringLiteral("busVoltages"),
                  QStringList{QStringLiteral("voltageRms"),
                              QStringLiteral("voltagePhases")}),
        qMakePair(QStringLiteral("componentCurrents"),
                  QStringList{QStringLiteral("currentRms"),
                              QStringLiteral("currentPhases")})}) {
    if (preferences.loggingOptions.value(parentAndChildren.first).toBool())
      continue;
    for (const QString &child : parentAndChildren.second) {
      preferences.loggingOptions.insert(child, false);
      settings.setValue(QStringLiteral("logging/") + child, false);
    }
  }

  const double storedFontScale =
      settings.value(QStringLiteral("canvas/fontScale"), 1.0).toDouble();
  const double storedBlockScale =
      settings.value(QStringLiteral("canvas/blockScale"), 1.0).toDouble();
  if (std::isfinite(storedFontScale))
    preferences.canvasFontScale = std::clamp(storedFontScale, 0.75, 1.5);
  if (std::isfinite(storedBlockScale))
    preferences.blockSizeScale = std::clamp(storedBlockScale, 0.75, 1.5);

  const QString storedSymbolStyle =
      settings
          .value(QStringLiteral("canvas/symbolStyle"), preferences.symbolStyle)
          .toString();
  if (storedSymbolStyle == QStringLiteral("Rectangle"))
    preferences.symbolStyle = storedSymbolStyle;
  else if (storedSymbolStyle == QStringLiteral("IEC") ||
           storedSymbolStyle == QStringLiteral("IEEE"))
    preferences.symbolStyle = QStringLiteral("IEC");
  return preferences;
}

void saveDpsimSourceRoot(const QString &path) {
  QSettings().setValue(QStringLiteral("integration/dpsimSourceRoot"), path);
}

void saveTheme(const QString &theme) {
  if (theme == QStringLiteral("Light") || theme == QStringLiteral("Dark") ||
      theme == QStringLiteral("System"))
    QSettings().setValue(QStringLiteral("appearance/theme"), theme);
}

void saveCanvasFontScale(double scale) {
  QSettings().setValue(QStringLiteral("canvas/fontScale"), scale);
}

void saveBlockSizeScale(double scale) {
  QSettings().setValue(QStringLiteral("canvas/blockScale"), scale);
}

void saveSymbolStyle(const QString &style) {
  QSettings().setValue(QStringLiteral("canvas/symbolStyle"), style);
}

bool setLoggingOption(QVariantMap &options, const QString &key, bool enabled) {
  if (!options.contains(key) || options.value(key).toBool() == enabled)
    return false;

  options.insert(key, enabled);
  QSettings settings;
  settings.setValue(QStringLiteral("logging/") + key, enabled);
  if (key == QStringLiteral("power")) {
    for (const QString &child : {QStringLiteral("powerSetpoints"),
                                 QStringLiteral("powerMeasurements")}) {
      options.insert(child, enabled);
      settings.setValue(QStringLiteral("logging/") + child, enabled);
    }
  } else if (key == QStringLiteral("powerSetpoints") ||
             key == QStringLiteral("powerMeasurements")) {
    const bool anyPower =
        options.value(QStringLiteral("powerSetpoints")).toBool() ||
        options.value(QStringLiteral("powerMeasurements")).toBool();
    options.insert(QStringLiteral("power"), anyPower);
    settings.setValue(QStringLiteral("logging/power"), anyPower);
  }
  if (!enabled && (key == QStringLiteral("busVoltages") ||
                   key == QStringLiteral("componentCurrents"))) {
    const QStringList children =
        key == QStringLiteral("busVoltages")
            ? QStringList{QStringLiteral("voltageRms"),
                          QStringLiteral("voltagePhases")}
            : QStringList{QStringLiteral("currentRms"),
                          QStringLiteral("currentPhases")};
    for (const QString &child : children) {
      options.insert(child, false);
      settings.setValue(QStringLiteral("logging/") + child, false);
    }
  }
  return true;
}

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

} // namespace GuiSettingsStore
