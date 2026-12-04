#include "GuiPaths.h"

#include <QtTest>

class GuiPathsTests : public QObject {
  Q_OBJECT

private slots:
  void prefersPlatformApplicationDataLocation() {
    QCOMPARE(GuiPaths::appDataDirectoryFromLocations(
                 QStringLiteral("app-data"), QStringLiteral("local-data"),
                 QStringLiteral("home"), QStringLiteral("temp")),
             QStringLiteral("app-data"));
  }

  void fallsBackToLocalApplicationDataLocation() {
    QCOMPARE(GuiPaths::appDataDirectoryFromLocations(
                 {}, QStringLiteral("local-data"), QStringLiteral("home"),
                 QStringLiteral("temp")),
             QStringLiteral("local-data"));
  }

  void usesPortableHomeFallback() {
    QCOMPARE(GuiPaths::appDataDirectoryFromLocations(
                 {}, {}, QStringLiteral("user-home"), QStringLiteral("temp")),
             QDir(QStringLiteral("user-home"))
                 .filePath(QStringLiteral("DPsim GUI")));
  }

  void usesPortableTemporaryFallbackWhenHomeIsUnavailable() {
    QCOMPARE(GuiPaths::appDataDirectoryFromLocations(
                 {}, {}, {}, QStringLiteral("temporary")),
             QDir(QStringLiteral("temporary"))
                 .filePath(QStringLiteral("dpsim-gui-data")));
  }

  void returnsEmptyWhenNoWritableLocationExists() {
    QVERIFY(GuiPaths::appDataDirectoryFromLocations({}, {}, {}, {}).isEmpty());
  }
};

QTEST_APPLESS_MAIN(GuiPathsTests)
#include "GuiPathsTests.moc"
