#include "LoggingSettingsVerifier.h"

#include "GuiController.h"

#include <QSettings>
#include <QTemporaryDir>
#include <QTextStream>

#include <algorithm>
#include <cstdlib>

int verifyLoggingSettings() {
  QTemporaryDir settingsDirectory;
  if (!settingsDirectory.isValid())
    return EXIT_FAILURE;
  QSettings::setDefaultFormat(QSettings::IniFormat);
  QSettings::setPath(QSettings::IniFormat, QSettings::UserScope,
                     settingsDirectory.path());

  const QStringList optionKeys{QStringLiteral("busVoltages"),
                               QStringLiteral("componentCurrents"),
                               QStringLiteral("power"),
                               QStringLiteral("powerSetpoints"),
                               QStringLiteral("powerMeasurements"),
                               QStringLiteral("deviceState"),
                               QStringLiteral("controllerStates"),
                               QStringLiteral("voltageRms"),
                               QStringLiteral("voltagePhases"),
                               QStringLiteral("currentRms"),
                               QStringLiteral("currentPhases")};
  GuiController writer;
  for (const QString &key : optionKeys)
    writer.setLoggingOption(key, false);
  const QVariantMap disabledOptions = writer.loggingOptions();
  GuiController reloadedDisabled;
  const bool disabledPersisted =
      std::all_of(optionKeys.cbegin(), optionKeys.cend(),
                  [&disabledOptions, &reloadedDisabled](const QString &key) {
                    return !disabledOptions.value(key, true).toBool() &&
                           !reloadedDisabled.loggingOptionEnabled(key);
                  });

  for (const QString &key : optionKeys)
    writer.setLoggingOption(key, true);
  const QVariantMap enabledOptions = writer.loggingOptions();
  GuiController reloadedEnabled;
  const bool enabledPersisted =
      std::all_of(optionKeys.cbegin(), optionKeys.cend(),
                  [&enabledOptions, &reloadedEnabled](const QString &key) {
                    return enabledOptions.value(key, false).toBool() &&
                           reloadedEnabled.loggingOptionEnabled(key);
                  });

  const bool passed = disabledPersisted && enabledPersisted;
  QTextStream(stdout)
      << "Logging checkbox preferences persist across controller reloads: "
      << (passed ? "passed" : "failed") << '\n';
  return passed ? EXIT_SUCCESS : EXIT_FAILURE;
}
