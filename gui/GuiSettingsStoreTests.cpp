#include "GuiSettingsStore.h"

#include <QSettings>
#include <QTemporaryDir>
#include <QtTest>

class GuiSettingsStoreTests : public QObject {
  Q_OBJECT

private:
  QTemporaryDir m_settingsDirectory;

private slots:
  void initTestCase() {
    QVERIFY(m_settingsDirectory.isValid());
    QCoreApplication::setOrganizationName(QStringLiteral("DPsimTests"));
    QCoreApplication::setApplicationName(QStringLiteral("PlotLayouts"));
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope,
                       m_settingsDirectory.path());
    QSettings().clear();
    QSettings().sync();
  }

  void init() {
    QSettings settings;
    settings.clear();
    settings.sync();
  }

  void savesTrimmedLayoutsAndSortsNames() {
    const QVariantMap first{{QStringLiteral("rows"), 2}};
    const QVariantMap second{{QStringLiteral("columns"), 3}};
    GuiSettingsStore::save(QStringLiteral("  Zebra  "), first);
    GuiSettingsStore::save(QStringLiteral("alpha"), second);

    QCOMPARE(GuiSettingsStore::load(QStringLiteral(" Zebra ")), first);
    QCOMPARE(GuiSettingsStore::names(),
             QStringList({QStringLiteral("alpha"), QStringLiteral("Zebra")}));
  }

  void ignoresEmptyNamesAndLayouts() {
    const QVariantMap existing{{QStringLiteral("rows"), 1}};
    GuiSettingsStore::save(QStringLiteral("saved"), existing);
    GuiSettingsStore::save(QStringLiteral("  "), existing);
    GuiSettingsStore::save(QStringLiteral("saved"), {});

    QCOMPARE(GuiSettingsStore::names(), QStringList{QStringLiteral("saved")});
    QCOMPARE(GuiSettingsStore::load(QStringLiteral("  ")), QVariantMap{});
    QCOMPARE(GuiSettingsStore::load(QStringLiteral("saved")), existing);
  }

  void removesLayoutAndItsName() {
    GuiSettingsStore::save(QStringLiteral("temporary"),
                           {{QStringLiteral("rows"), 1}});
    GuiSettingsStore::remove(QStringLiteral(" temporary "));

    QVERIFY(GuiSettingsStore::load(QStringLiteral("temporary")).isEmpty());
    QVERIFY(!GuiSettingsStore::names().contains(QStringLiteral("temporary")));
  }

  void normalizesStoredPreferences() {
    QSettings settings;
    settings.setValue(QStringLiteral("canvas/fontScale"), 4.0);
    settings.setValue(QStringLiteral("canvas/blockScale"), 0.5);
    settings.setValue(QStringLiteral("canvas/symbolStyle"),
                      QStringLiteral("unknown"));
    settings.setValue(QStringLiteral("appearance/theme"),
                      QStringLiteral("unknown"));
    settings.setValue(QStringLiteral("logging/busVoltages"), false);
    settings.setValue(QStringLiteral("logging/voltageRms"), true);
    settings.setValue(QStringLiteral("logging/voltagePhases"), true);
    settings.sync();

    const GuiSettingsStore::Preferences preferences =
        GuiSettingsStore::loadPreferences();
    QCOMPARE(preferences.canvasFontScale, 1.5);
    QCOMPARE(preferences.blockSizeScale, 0.75);
    QCOMPARE(preferences.symbolStyle, QStringLiteral("IEC"));
    QCOMPARE(preferences.theme, QStringLiteral("System"));
    QVERIFY(!preferences.loggingOptions.value(QStringLiteral("busVoltages"))
                 .toBool());
    QVERIFY(!preferences.loggingOptions.value(QStringLiteral("voltageRms"))
                 .toBool());
    QVERIFY(!preferences.loggingOptions.value(QStringLiteral("voltagePhases"))
                 .toBool());
    QVERIFY(!QSettings().value(QStringLiteral("logging/voltageRms")).toBool());
    QVERIFY(
        !QSettings().value(QStringLiteral("logging/voltagePhases")).toBool());
  }

  void persistsLoggingOptionDependenciesAndSourceRoot() {
    QSettings().clear();
    auto options = GuiSettingsStore::loadPreferences().loggingOptions;
    QVERIFY(GuiSettingsStore::setLoggingOption(
        options, QStringLiteral("componentCurrents"), false));
    QVERIFY(!options.value(QStringLiteral("currentRms")).toBool());
    QVERIFY(!options.value(QStringLiteral("currentPhases")).toBool());
    QVERIFY(!GuiSettingsStore::setLoggingOption(
        options, QStringLiteral("unknown"), false));
    GuiSettingsStore::saveDpsimSourceRoot(QStringLiteral("/tmp/dpsim"));

    const auto persisted = GuiSettingsStore::loadPreferences();
    QCOMPARE(persisted.dpsimSourceRoot, QStringLiteral("/tmp/dpsim"));
    QVERIFY(!persisted.loggingOptions.value(QStringLiteral("componentCurrents"))
                 .toBool());
    QVERIFY(
        !persisted.loggingOptions.value(QStringLiteral("currentRms")).toBool());
    QVERIFY(!persisted.loggingOptions.value(QStringLiteral("currentPhases"))
                 .toBool());
  }

  void persistsAndValidatesTheme() {
    for (const QString &theme :
         {QStringLiteral("Light"), QStringLiteral("Dark"),
          QStringLiteral("System")}) {
      GuiSettingsStore::saveTheme(theme);
      QCOMPARE(GuiSettingsStore::loadPreferences().theme, theme);
    }
    GuiSettingsStore::saveTheme(QStringLiteral("unknown"));
    QCOMPARE(QSettings().value(QStringLiteral("appearance/theme")).toString(),
             QStringLiteral("System"));
  }
};

QTEST_GUILESS_MAIN(GuiSettingsStoreTests)
#include "GuiSettingsStoreTests.moc"
