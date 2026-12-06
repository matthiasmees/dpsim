#pragma once

#include <QStringList>
#include <QVariantMap>

namespace GuiSettingsStore {

struct Preferences {
  QString dpsimSourceRoot;
  QString theme = QStringLiteral("System");
  QVariantMap loggingOptions;
  double canvasFontScale = 1.0;
  double blockSizeScale = 1.0;
  QString symbolStyle = QStringLiteral("IEC");
};

Preferences loadPreferences();
void saveDpsimSourceRoot(const QString &path);
void saveTheme(const QString &theme);
void saveCanvasFontScale(double scale);
void saveBlockSizeScale(double scale);
void saveSymbolStyle(const QString &style);
bool setLoggingOption(QVariantMap &options, const QString &key, bool enabled);

QStringList names();
QVariantMap load(const QString &name);
void save(const QString &name, const QVariantMap &layout);
void remove(const QString &name);

} // namespace GuiSettingsStore
