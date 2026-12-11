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

  void prefersRuntimeLocationForInstanceLocks() {
    QCOMPARE(GuiPaths::runtimeDirectoryFromLocations(
                 QStringLiteral("runtime"), QStringLiteral("local"),
                 QStringLiteral("home"), QStringLiteral("temp")),
             QStringLiteral("runtime"));
  }

  void fallsBackToPortableApplicationLocationsForInstanceLocks() {
    QCOMPARE(GuiPaths::runtimeDirectoryFromLocations(
                 {}, QStringLiteral("local"), QStringLiteral("home"),
                 QStringLiteral("temp")),
             QStringLiteral("local"));
    QCOMPARE(
        GuiPaths::runtimeDirectoryFromLocations({}, {}, QStringLiteral("home"),
                                                QStringLiteral("temp")),
        QDir(QStringLiteral("home")).filePath(QStringLiteral("DPsim GUI")));
    QCOMPARE(GuiPaths::runtimeDirectoryFromLocations({}, {}, {},
                                                     QStringLiteral("temp")),
             QDir(QStringLiteral("temp"))
                 .filePath(QStringLiteral("dpsim-gui-data")));
    QVERIFY(GuiPaths::runtimeDirectoryFromLocations({}, {}, {}, {}).isEmpty());
  }

  void prefersLocalDataLocationForResults() {
    QCOMPARE(GuiPaths::localDataDirectoryFromLocations(
                 QStringLiteral("local"), QStringLiteral("roaming"),
                 QStringLiteral("home"), QStringLiteral("temp")),
             QStringLiteral("local"));
    QCOMPARE(GuiPaths::localDataDirectoryFromLocations(
                 {}, QStringLiteral("roaming"), QStringLiteral("home"),
                 QStringLiteral("temp")),
             QStringLiteral("roaming"));
    QCOMPARE(
        GuiPaths::localDataDirectoryFromLocations(
            {}, {}, QStringLiteral("home"), QStringLiteral("temp")),
        QDir(QStringLiteral("home")).filePath(QStringLiteral("DPsim GUI")));
    QCOMPARE(GuiPaths::localDataDirectoryFromLocations({}, {}, {},
                                                       QStringLiteral("temp")),
             QDir(QStringLiteral("temp"))
                 .filePath(QStringLiteral("dpsim-gui-data")));
  }

  void resolvesSingleInstanceIdentityWithPerUserFallback() {
    QCOMPARE(GuiPaths::singleInstanceIdentityRootFromLocations(
                 QStringLiteral("roaming"), QStringLiteral("local"),
                 QStringLiteral("home"), QStringLiteral("temp")),
             QStringLiteral("roaming"));
    QCOMPARE(GuiPaths::singleInstanceIdentityRootFromLocations(
                 {}, QStringLiteral("local"), QStringLiteral("home"),
                 QStringLiteral("temp")),
             QStringLiteral("local"));
    QCOMPARE(
        GuiPaths::singleInstanceIdentityRootFromLocations(
            {}, {}, QStringLiteral("home"), QStringLiteral("temp")),
        QDir(QStringLiteral("home")).filePath(QStringLiteral("DPsim GUI")));
    QVERIFY(GuiPaths::singleInstanceIdentityRootFromLocations({}, {}, {}, {})
                .isEmpty());
  }

  void resolvesResultsInsideTheLocalDataDirectory() {
    QCOMPARE(GuiPaths::resultsDirectoryFromLocalData(QStringLiteral("local")),
             QDir(QStringLiteral("local")).filePath(QStringLiteral("results")));
    QVERIFY(GuiPaths::resultsDirectoryFromLocalData({}).isEmpty());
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

  void comparesBuildPathsWithPlatformFilesystemRules() {
    QVERIFY(GuiPaths::pathsEqualForPlatform(
        QStringLiteral("C:\\Users\\Example\\DPsim"),
        QStringLiteral("c:/users/example/dpsim"), QStringLiteral("windows")));
    QVERIFY(!GuiPaths::pathsEqualForPlatform(QStringLiteral("/workspace/DPsim"),
                                             QStringLiteral("/workspace/dpsim"),
                                             QStringLiteral("linux")));
    QVERIFY(GuiPaths::pathsEqualForPlatform(
        QStringLiteral("/workspace/DPsim/build/../build/gui"),
        QStringLiteral("/workspace/DPsim/build/gui"), QStringLiteral("macos")));
    QVERIFY(!GuiPaths::isForeignPlatformBuildDirectory(
        QStringLiteral("build-Linux-gui"), QStringLiteral("linux")));
    QVERIFY(GuiPaths::isForeignPlatformBuildDirectory(
        QStringLiteral("build-Windows-gui"), QStringLiteral("linux")));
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

  void findsSymbolsInMacApplicationBundle() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QDir root(temporaryDirectory.path());
    const QString applicationDirectory =
        root.filePath(QStringLiteral("DPsim.app/Contents/MacOS"));
    const QString bundledSymbols = root.filePath(
        QStringLiteral("DPsim.app/Contents/Resources/gui-data/symbols"));
    QVERIFY(QDir().mkpath(applicationDirectory));
    QVERIFY(QDir().mkpath(bundledSymbols));

    QCOMPARE(GuiPaths::symbolDirectory(
                 QStringLiteral("missing-build-symbols"), applicationDirectory,
                 QStringLiteral("../../../share/dpsim"), true),
             bundledSymbols);
  }

  void fallsBackToGuiDataSymbolsInDevelopmentTree() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QDir root(temporaryDirectory.path());
    const QString sourceData = root.filePath(QStringLiteral("gui/data"));
    const QString sourceSymbols =
        root.filePath(QStringLiteral("gui/data/symbols"));
    QVERIFY(QDir().mkpath(sourceSymbols));

    QCOMPARE(GuiPaths::symbolDirectory(QStringLiteral("missing-build-symbols"),
                                       root.path(), QStringLiteral("missing"),
                                       false, sourceData),
             sourceSymbols);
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

  void providesGraphvizPluginLocationsForEachPlatform() {
    const QString applicationDirectory = QStringLiteral("/application/bin");
    const QStringList macCandidates = GuiPaths::graphvizPluginCandidates(
        applicationDirectory, QStringLiteral("macos"));
    const QStringList linuxCandidates = GuiPaths::graphvizPluginCandidates(
        applicationDirectory, QStringLiteral("linux"));
    const QStringList windowsCandidates = GuiPaths::graphvizPluginCandidates(
        applicationDirectory, QStringLiteral("windows"));

    QVERIFY(macCandidates.contains(
        QStringLiteral("/application/bin/../PlugIns/graphviz")));
    QVERIFY(linuxCandidates.contains(
        QStringLiteral("/application/bin/../lib/graphviz")));
    QVERIFY(windowsCandidates.contains(
        QStringLiteral("/application/bin/../plugins/graphviz")));
    QVERIFY(windowsCandidates.contains(
        QStringLiteral("/application/bin/../bin/graphviz")));
  }

  void resolvesGraphvizPluginDirectoryInConfiguredPreferenceOrder() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QDir root(temporaryDirectory.path());
    const QString applicationDirectory =
        root.filePath(QStringLiteral("app/bin"));
    const QString installedPlugins =
        root.filePath(QStringLiteral("app/bin/../plugins/graphviz"));
    const QString buildPlugins =
        root.filePath(QStringLiteral("build/lib/graphviz"));
    QVERIFY(QDir().mkpath(installedPlugins));
    QVERIFY(QDir().mkpath(buildPlugins));

    QFile installedConfig(
        QDir(installedPlugins).filePath(QStringLiteral("config8")));
    QFile buildConfig(QDir(buildPlugins).filePath(QStringLiteral("config7")));
    QVERIFY(installedConfig.open(QIODevice::WriteOnly));
    QVERIFY(buildConfig.open(QIODevice::WriteOnly));

    QCOMPARE(GuiPaths::resolveGraphvizPluginDirectory(
                 applicationDirectory, buildPlugins, true,
                 QStringLiteral("windows")),
             QFileInfo(buildPlugins).canonicalFilePath());
    QCOMPARE(GuiPaths::resolveGraphvizPluginDirectory(
                 applicationDirectory, buildPlugins, false,
                 QStringLiteral("windows")),
             QFileInfo(installedPlugins).canonicalFilePath());
  }
};

QTEST_APPLESS_MAIN(GuiPathsTests)
#include "GuiPathsTests.moc"
