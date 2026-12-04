#include "GuiPaths.h"

#include <QFile>
#include <QTemporaryDir>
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

  void detectsBuildTreeSubdirectoriesWithoutMatchingSiblings() {
    QVERIFY(GuiPaths::runningFromBuildTree(QStringLiteral("/app/build/gui"),
                                           QStringLiteral("/app/build/gui")));
    QVERIFY(
        GuiPaths::runningFromBuildTree(QStringLiteral("/app/build/gui/plugins"),
                                       QStringLiteral("/app/build/gui")));
    QVERIFY(
        !GuiPaths::runningFromBuildTree(QStringLiteral("/app/build/gui-tools"),
                                        QStringLiteral("/app/build/gui")));
  }

  void prefersAvailableBuildOrInstalledResources() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QDir root(temporaryDirectory.path());
    const QString buildPath =
        root.filePath(QStringLiteral("build/manifest.json"));
    const QString installedPath =
        root.filePath(QStringLiteral("install/manifest.json"));
    QVERIFY(QDir().mkpath(QFileInfo(buildPath).absolutePath()));
    QVERIFY(QDir().mkpath(QFileInfo(installedPath).absolutePath()));
    QFile buildFile(buildPath);
    QFile installedFile(installedPath);
    QVERIFY(buildFile.open(QIODevice::WriteOnly));
    QVERIFY(installedFile.open(QIODevice::WriteOnly));

    QCOMPARE(GuiPaths::preferredPath(buildPath, installedPath, true),
             buildPath);
    QCOMPARE(GuiPaths::preferredPath(buildPath, installedPath, false),
             installedPath);
    QCOMPARE(
        GuiPaths::preferredPath(QStringLiteral("missing"), installedPath, true),
        installedPath);
  }

  void resolvesBundleManifestAndExecutablePaths() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QDir root(temporaryDirectory.path());
    const QString applicationDirectory =
        root.filePath(QStringLiteral("Contents/MacOS"));
    const QString manifestPath = root.filePath(
        QStringLiteral("Contents/Resources/dpsim-cxx-examples.json"));
    const QString executablePath =
        root.filePath(QStringLiteral("Contents/Helpers/cxx-examples/example"));
    QVERIFY(QDir().mkpath(applicationDirectory));
    QVERIFY(QDir().mkpath(QFileInfo(manifestPath).absolutePath()));
    QVERIFY(QDir().mkpath(QFileInfo(executablePath).absolutePath()));
    QFile manifest(manifestPath);
    QFile executable(executablePath);
    QVERIFY(manifest.open(QIODevice::WriteOnly));
    QVERIFY(executable.open(QIODevice::WriteOnly));

    QCOMPARE(
        GuiPaths::installedExamplesManifestPath(
            applicationDirectory, QStringLiteral("../../../share/dpsim"), true),
        QDir::cleanPath(manifestPath));
    QCOMPARE(GuiPaths::installedCppExecutablePath(
                 QStringLiteral("libexec/dpsim/example"), applicationDirectory,
                 QStringLiteral("../../../"), true),
             executablePath);
  }

  void resolvesInstalledResourcesOutsideApplicationBundles() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QDir root(temporaryDirectory.path());
    const QString applicationDirectory = root.filePath(QStringLiteral("bin"));
    const QString manifestPath =
        root.filePath(QStringLiteral("share/dpsim/dpsim-cxx-examples.json"));
    const QString executablePath =
        root.filePath(QStringLiteral("libexec/dpsim/example.exe"));
    const QString symbolDirectory =
        root.filePath(QStringLiteral("share/dpsim/Visuals"));
    QVERIFY(QDir().mkpath(applicationDirectory));
    QVERIFY(QDir().mkpath(QFileInfo(manifestPath).absolutePath()));
    QVERIFY(QDir().mkpath(QFileInfo(executablePath).absolutePath()));
    QVERIFY(QDir().mkpath(symbolDirectory));
    QFile manifest(manifestPath);
    QFile executable(executablePath);
    QVERIFY(manifest.open(QIODevice::WriteOnly));
    QVERIFY(executable.open(QIODevice::WriteOnly));

    QCOMPARE(GuiPaths::installedExamplesManifestPath(
                 applicationDirectory, QStringLiteral("../share/dpsim"), false),
             manifestPath);
    QCOMPARE(GuiPaths::installedCppExecutablePath(
                 QStringLiteral("libexec/dpsim/example.exe"),
                 applicationDirectory, QStringLiteral(".."), false),
             executablePath);
    QCOMPARE(GuiPaths::symbolDirectory(QStringLiteral("missing-build-symbols"),
                                       applicationDirectory,
                                       QStringLiteral("../share/dpsim")),
             symbolDirectory);
  }

  void prefersBuildSymbolDirectoryWhenPresent() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QDir root(temporaryDirectory.path());
    const QString buildSymbols = root.filePath(QStringLiteral("build/Visuals"));
    QVERIFY(QDir().mkpath(buildSymbols));
    QCOMPARE(GuiPaths::symbolDirectory(buildSymbols, root.path(),
                                       QStringLiteral("../share/dpsim")),
             buildSymbols);
  }

  void selectsBuildDirectoryForRequestedPlatform() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QDir root(temporaryDirectory.path());
    const auto createBuild = [&root](const QString &name) {
      const QString directory = root.filePath(name);
      if (!QDir().mkpath(directory))
        return false;
      QFile cache(QDir(directory).filePath(QStringLiteral("CMakeCache.txt")));
      if (!cache.open(QIODevice::WriteOnly | QIODevice::Text))
        return false;
      const QByteArray contents =
          "CMAKE_HOME_DIRECTORY:INTERNAL=" + root.path().toUtf8() +
          "\nDPSIM_BUILD_EXAMPLES:BOOL=ON\n";
      return cache.write(contents) == contents.size();
    };
    QVERIFY(createBuild(QStringLiteral("build-macos-gui")));
    QVERIFY(createBuild(QStringLiteral("build-linux-gui")));
    QVERIFY(createBuild(QStringLiteral("build-windows-gui")));
    QVERIFY(createBuild(QStringLiteral("build")));

    for (const QString &platform :
         {QStringLiteral("macos"), QStringLiteral("linux"),
          QStringLiteral("windows")}) {
      const QString expected =
          root.filePath(QStringLiteral("build-%1-gui").arg(platform));
      QCOMPARE(GuiPaths::findDpsimBuildDirectory(root.path(), platform),
               QFileInfo(expected).canonicalFilePath());
    }
  }
};

QTEST_APPLESS_MAIN(GuiPathsTests)
#include "GuiPathsTests.moc"
