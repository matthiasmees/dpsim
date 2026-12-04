#include "GuiPlotWorkspaceLayouts.h"

#include <QSettings>
#include <QTemporaryDir>
#include <QtTest>

class GuiPlotWorkspaceLayoutsTests : public QObject {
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
    GuiPlotWorkspaceLayouts::save(QStringLiteral("  Zebra  "), first);
    GuiPlotWorkspaceLayouts::save(QStringLiteral("alpha"), second);

    QCOMPARE(GuiPlotWorkspaceLayouts::load(QStringLiteral(" Zebra ")), first);
    QCOMPARE(GuiPlotWorkspaceLayouts::names(),
             QStringList({QStringLiteral("alpha"), QStringLiteral("Zebra")}));
  }

  void ignoresEmptyNamesAndLayouts() {
    const QVariantMap existing{{QStringLiteral("rows"), 1}};
    GuiPlotWorkspaceLayouts::save(QStringLiteral("saved"), existing);
    GuiPlotWorkspaceLayouts::save(QStringLiteral("  "), existing);
    GuiPlotWorkspaceLayouts::save(QStringLiteral("saved"), {});

    QCOMPARE(GuiPlotWorkspaceLayouts::names(),
             QStringList{QStringLiteral("saved")});
    QCOMPARE(GuiPlotWorkspaceLayouts::load(QStringLiteral("  ")), QVariantMap{});
    QCOMPARE(GuiPlotWorkspaceLayouts::load(QStringLiteral("saved")), existing);
  }

  void removesLayoutAndItsName() {
    GuiPlotWorkspaceLayouts::save(QStringLiteral("temporary"),
                                  {{QStringLiteral("rows"), 1}});
    GuiPlotWorkspaceLayouts::remove(QStringLiteral(" temporary "));

    QVERIFY(GuiPlotWorkspaceLayouts::load(QStringLiteral("temporary")).isEmpty());
    QVERIFY(!GuiPlotWorkspaceLayouts::names().contains(
        QStringLiteral("temporary")));
  }
};

QTEST_GUILESS_MAIN(GuiPlotWorkspaceLayoutsTests)
#include "GuiPlotWorkspaceLayoutsTests.moc"
