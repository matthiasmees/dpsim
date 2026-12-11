// SPDX-License-Identifier: MPL-2.0

#include "GuiPaths.h"

#include <QByteArray>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>

#include <algorithm>

namespace GuiPaths {
QString normalizedPathForPlatform(QString path, const QString &platform) {
  if (platform == QStringLiteral("windows"))
    path.replace(QLatin1Char('\\'), QLatin1Char('/'));
  else
    path = QDir::fromNativeSeparators(path);
  return QDir::cleanPath(path);
}

bool pathsEqualForPlatform(const QString &left, const QString &right,
                           const QString &platform) {
  const Qt::CaseSensitivity sensitivity = platform == QStringLiteral("windows")
                                              ? Qt::CaseInsensitive
                                              : Qt::CaseSensitive;
  return normalizedPathForPlatform(left, platform)
             .compare(normalizedPathForPlatform(right, platform),
                      sensitivity) == 0;
}

std::filesystem::path nativePath(const QString &path) {
#ifdef Q_OS_WIN
  return std::filesystem::path(path.toStdWString());
#else
  const QByteArray utf8 = path.toUtf8();
  return std::filesystem::path(utf8.constData());
#endif
}

bool runningFromBuildTree(const QString &applicationDirectory,
                          const QString &buildGuiDirectory) {
  const QString application =
      QDir::fromNativeSeparators(QDir::cleanPath(applicationDirectory));
  const QString buildGui =
      QDir::fromNativeSeparators(QDir::cleanPath(buildGuiDirectory));
#ifdef Q_OS_WIN
  constexpr Qt::CaseSensitivity sensitivity = Qt::CaseInsensitive;
#else
  constexpr Qt::CaseSensitivity sensitivity = Qt::CaseSensitive;
#endif
  return application.compare(buildGui, sensitivity) == 0 ||
         application.startsWith(buildGui + QLatin1Char('/'), sensitivity);
}

bool runningFromBuildTree() {
  return runningFromBuildTree(QCoreApplication::applicationDirPath(),
                              QDir(QStringLiteral(DPSIM_GUI_BUILD_DIR))
                                  .filePath(QStringLiteral("gui")));
}

QString preferredPath(const QString &buildPath, const QString &installedPath,
                      bool preferBuildPath) {
  const QStringList candidates = preferBuildPath
                                     ? QStringList{buildPath, installedPath}
                                     : QStringList{installedPath, buildPath};
  for (const QString &candidate : candidates)
    if (!candidate.isEmpty() && QFileInfo::exists(candidate))
      return candidate;
  return candidates.first();
}

QString
installedExamplesManifestPath(const QString &applicationDirectory,
                              const QString &installDataDirectoryFromBindir,
                              bool bundledApplication) {
  const QDir application(applicationDirectory);
  if (bundledApplication) {
    const QString bundledPath = QDir::cleanPath(application.filePath(
        QStringLiteral("../Resources/dpsim-cxx-examples.json")));
    if (QFileInfo::exists(bundledPath))
      return bundledPath;
  }
  return QDir::cleanPath(
      application.filePath(installDataDirectoryFromBindir +
                           QStringLiteral("/dpsim-cxx-examples.json")));
}

QString installedExamplesManifestPath() {
#ifdef Q_OS_MACOS
  constexpr bool bundledApplication = true;
#else
  constexpr bool bundledApplication = false;
#endif
  return installedExamplesManifestPath(
      QCoreApplication::applicationDirPath(),
      QStringLiteral(DPSIM_GUI_INSTALL_DATADIR_FROM_BINDIR),
      bundledApplication);
}

QString installedCppExecutablePath(const QString &relativePath,
                                   const QString &applicationDirectory,
                                   const QString &installPrefixFromBindir,
                                   bool bundledApplication) {
  if (relativePath.isEmpty())
    return {};
  const QDir application(applicationDirectory);
  if (bundledApplication) {
    const QString bundledPath = QDir::cleanPath(application.absoluteFilePath(
        QStringLiteral("../Helpers/cxx-examples/") +
        QFileInfo(relativePath).fileName()));
    if (QFileInfo::exists(bundledPath))
      return bundledPath;
  }
  const QString prefix = application.absoluteFilePath(installPrefixFromBindir);
  const QString candidate =
      QDir::cleanPath(QDir(prefix).absoluteFilePath(relativePath));
  return QFileInfo::exists(candidate) ? candidate : QString{};
}

QString installedCppExecutablePath(const QString &relativePath) {
#ifdef Q_OS_MACOS
  constexpr bool bundledApplication = true;
#else
  constexpr bool bundledApplication = false;
#endif
  return installedCppExecutablePath(
      relativePath, QCoreApplication::applicationDirPath(),
      QStringLiteral(DPSIM_GUI_INSTALL_PREFIX_FROM_BINDIR), bundledApplication);
}

QString symbolDirectory(const QString &buildDirectory,
                        const QString &applicationDirectory,
                        const QString &installDataDirectoryFromBindir,
                        const bool bundledApplication,
                        const QString &sourceDataDirectory) {
  if (QFileInfo::exists(buildDirectory))
    return buildDirectory;

  const QDir application(applicationDirectory);
  if (bundledApplication) {
    const QString bundledDirectory = QDir::cleanPath(
        application.filePath(QStringLiteral("../Resources/gui-data/symbols")));
    if (QFileInfo::exists(bundledDirectory))
      return bundledDirectory;
  }

  const QString installedDirectory = QDir::cleanPath(application.filePath(
      installDataDirectoryFromBindir + QStringLiteral("/Visuals")));
  if (QFileInfo::exists(installedDirectory))
    return installedDirectory;

  const QString sourceSymbols = QDir::cleanPath(
      QDir(sourceDataDirectory).filePath(QStringLiteral("symbols")));
  if (!sourceDataDirectory.isEmpty() && QFileInfo::exists(sourceSymbols))
    return sourceSymbols;

  return buildDirectory;
}

QString symbolDirectory() {
#ifdef Q_OS_MACOS
  constexpr bool bundledApplication = true;
#else
  constexpr bool bundledApplication = false;
#endif
  return symbolDirectory(QStringLiteral(DPSIM_GUI_SYMBOL_DIR),
                         QCoreApplication::applicationDirPath(),
                         QStringLiteral(DPSIM_GUI_INSTALL_DATADIR_FROM_BINDIR),
                         bundledApplication,
                         QStringLiteral(DPSIM_GUI_DATA_DIR));
}

QString appDataDirectoryFromLocations(const QString &appDataLocation,
                                      const QString &appLocalDataLocation,
                                      const QString &homeLocation,
                                      const QString &tempLocation) {
  if (!appDataLocation.isEmpty())
    return appDataLocation;
  if (!appLocalDataLocation.isEmpty())
    return appLocalDataLocation;
  if (!homeLocation.isEmpty())
    return QDir(homeLocation).filePath(QStringLiteral("DPsim GUI"));
  if (!tempLocation.isEmpty())
    return QDir(tempLocation).filePath(QStringLiteral("dpsim-gui-data"));
  return {};
}

QString runtimeDirectoryFromLocations(const QString &runtimeLocation,
                                      const QString &appLocalDataLocation,
                                      const QString &homeLocation,
                                      const QString &tempLocation) {
  if (!runtimeLocation.isEmpty())
    return runtimeLocation;
  return appDataDirectoryFromLocations({}, appLocalDataLocation, homeLocation,
                                       tempLocation);
}

QString localDataDirectoryFromLocations(const QString &appLocalDataLocation,
                                        const QString &appDataLocation,
                                        const QString &homeLocation,
                                        const QString &tempLocation) {
  if (!appLocalDataLocation.isEmpty())
    return appLocalDataLocation;
  return appDataDirectoryFromLocations(appDataLocation, {}, homeLocation,
                                       tempLocation);
}

QString singleInstanceIdentityRootFromLocations(
    const QString &appDataLocation, const QString &appLocalDataLocation,
    const QString &homeLocation, const QString &tempLocation) {
  if (!appDataLocation.isEmpty())
    return appDataLocation;
  return localDataDirectoryFromLocations(appLocalDataLocation, {}, homeLocation,
                                         tempLocation);
}

QString appDataDirectory() {
#ifdef DPSIM_GUI_ENABLE_QML_TESTS
  const QString testRoot = qEnvironmentVariable("DPSIM_GUI_TEST_ROOT");
  if (!testRoot.isEmpty())
    return QDir(testRoot).filePath(QStringLiteral("data"));
#endif
  return appDataDirectoryFromLocations(
      QStandardPaths::writableLocation(QStandardPaths::AppDataLocation),
      QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation),
      QStandardPaths::writableLocation(QStandardPaths::HomeLocation),
      QStandardPaths::writableLocation(QStandardPaths::TempLocation));
}

QString localDataDirectory() {
#ifdef DPSIM_GUI_ENABLE_QML_TESTS
  const QString testRoot = qEnvironmentVariable("DPSIM_GUI_TEST_ROOT");
  if (!testRoot.isEmpty())
    return QDir(testRoot).filePath(QStringLiteral("data"));
#endif
  return localDataDirectoryFromLocations(
      QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation),
      QStandardPaths::writableLocation(QStandardPaths::AppDataLocation),
      QStandardPaths::writableLocation(QStandardPaths::HomeLocation),
      QStandardPaths::writableLocation(QStandardPaths::TempLocation));
}

QString resultsDirectoryFromLocalData(const QString &localDataDirectory) {
  if (localDataDirectory.isEmpty())
    return {};
  return QDir(localDataDirectory).filePath(QStringLiteral("results"));
}

QString resultsDirectory() {
  return resultsDirectoryFromLocalData(localDataDirectory());
}

QString dataDirectory() {
  const QString sourceDirectory = QStringLiteral(DPSIM_GUI_DATA_DIR);
  const QString applicationDirectory =
      QDir::cleanPath(QCoreApplication::applicationDirPath());
  const QString buildGuiDirectory =
      QDir::cleanPath(QDir(QStringLiteral(DPSIM_GUI_BUILD_DIR))
                          .filePath(QStringLiteral("gui")));
  const QString installedDirectory =
      QDir(applicationDirectory)
          .filePath(QStringLiteral(DPSIM_GUI_INSTALL_DATADIR_FROM_BINDIR) +
                    QStringLiteral("/gui-data"));
#ifdef Q_OS_MACOS
  const QString bundledDirectory =
      QDir(applicationDirectory)
          .filePath(QStringLiteral("../Resources/gui-data"));
#endif

#ifdef Q_OS_MACOS
  const QStringList installedCandidates{bundledDirectory, installedDirectory};
#else
  const QStringList installedCandidates{installedDirectory};
#endif
  const QStringList candidates =
      runningFromBuildTree(applicationDirectory, buildGuiDirectory)
          ? QStringList{sourceDirectory} + installedCandidates
          : installedCandidates + QStringList{sourceDirectory};
  for (const QString &candidate : candidates)
    if (QFileInfo(candidate).isDir())
      return QDir::cleanPath(candidate);
  return candidates.first();
}

QString dataFile(const QString &fileName) {
  return QDir(dataDirectory()).filePath(fileName);
}

QString cppExampleSourceFile(const QString &relativeSource) {
  const QDir sourceRoot(QDir(QStringLiteral(DPSIM_GUI_DATA_DIR))
                            .absoluteFilePath(QStringLiteral("../..")));
  const QString buildPath =
      QFileInfo(sourceRoot.absoluteFilePath(relativeSource))
          .canonicalFilePath();
  if (!buildPath.isEmpty())
    return buildPath;

  const QString sourcePrefix = QStringLiteral("dpsim/examples/cxx/");
  if (!relativeSource.startsWith(sourcePrefix))
    return {};
  const QString sourceSuffix = relativeSource.mid(sourcePrefix.size());
#ifdef Q_OS_MACOS
  const QDir installedRoot(
      QDir(QCoreApplication::applicationDirPath())
          .absoluteFilePath(QStringLiteral("../Resources/dpsim/cxx")));
#else
  const QDir installedRoot(
      QDir(QCoreApplication::applicationDirPath())
          .absoluteFilePath(
              QStringLiteral(DPSIM_GUI_INSTALL_DATADIR_FROM_BINDIR) +
              QStringLiteral("/cxx")));
#endif
  return QFileInfo(installedRoot.absoluteFilePath(sourceSuffix))
      .canonicalFilePath();
}

bool isDpsimSourceRoot(const QString &path) {
  const QDir root(path);
  return QFileInfo(root.filePath(QStringLiteral("CMakeLists.txt"))).isFile() &&
         QFileInfo(
             root.filePath(QStringLiteral("dpsim/examples/cxx/CMakeLists.txt")))
             .isFile();
}

QString currentPlatformBuildName() {
#ifdef Q_OS_WIN
  return QStringLiteral("windows");
#elif defined(Q_OS_MACOS)
  return QStringLiteral("macos");
#elif defined(Q_OS_LINUX)
  return QStringLiteral("linux");
#else
  return {};
#endif
}

QStringList graphvizPluginCandidates(const QString &applicationDirectory,
                                     const QString &platform) {
  const QDir application(applicationDirectory);
  QStringList candidates{application.filePath(QStringLiteral("graphviz"))};
  if (platform == QStringLiteral("macos")) {
    candidates.push_back(
        application.filePath(QStringLiteral("../PlugIns/graphviz")));
  } else if (platform == QStringLiteral("windows")) {
    candidates.push_back(
        application.filePath(QStringLiteral("../plugins/graphviz")));
    candidates.push_back(
        application.filePath(QStringLiteral("../lib/graphviz")));
    candidates.push_back(
        application.filePath(QStringLiteral("../bin/graphviz")));
  } else {
    candidates.push_back(
        application.filePath(QStringLiteral("../lib/graphviz")));
    candidates.push_back(
        application.filePath(QStringLiteral("../lib64/graphviz")));
  }
  candidates.removeDuplicates();
  return candidates;
}

QString resolveGraphvizPluginDirectory(const QString &applicationDirectory,
                                       const QString &buildPluginDirectory,
                                       bool preferBuildPluginDirectory,
                                       const QString &platform) {
  QStringList candidates =
      graphvizPluginCandidates(applicationDirectory, platform);
  if (!buildPluginDirectory.isEmpty()) {
    if (preferBuildPluginDirectory)
      candidates.prepend(buildPluginDirectory);
    else
      candidates.push_back(buildPluginDirectory);
  }

  for (const QString &candidate : candidates) {
    const QDir directory(candidate);
    const QStringList files = directory.entryList(QDir::Files | QDir::Readable);
    const bool hasConfig =
        std::any_of(files.cbegin(), files.cend(), [](const QString &fileName) {
          static const QRegularExpression configName(
              QStringLiteral("^config[0-9]+$"));
          return configName.match(fileName).hasMatch();
        });
    if (hasConfig)
      return QFileInfo(candidate).canonicalFilePath();
  }
  return {};
}

bool isForeignPlatformBuildDirectory(const QString &directoryName,
                                     const QString &platform) {
  static const QRegularExpression expression(
      QStringLiteral("^build-(macos|linux|windows)(?:-|$)"),
      QRegularExpression::CaseInsensitiveOption);
  const QRegularExpressionMatch match = expression.match(directoryName);
  return match.hasMatch() && !platform.isEmpty() &&
         match.captured(1).compare(platform, Qt::CaseInsensitive) != 0;
}

QString findDpsimBuildDirectory(const QString &sourceRootPath,
                                const QString &platform) {
  const QString canonicalRoot = QFileInfo(sourceRootPath).canonicalFilePath();
  if (canonicalRoot.isEmpty())
    return {};
  QStringList candidates;
  const QString compiledBuild = QStringLiteral(DPSIM_GUI_BUILD_DIR);
  if (QFileInfo(QDir(compiledBuild).filePath(QStringLiteral("CMakeCache.txt")))
          .isFile())
    candidates.push_back(compiledBuild);
  const QDir root(canonicalRoot);
  for (const QString &directoryName : root.entryList(
           QStringList{QStringLiteral("build*")}, QDir::Dirs, QDir::Name)) {
    if (isForeignPlatformBuildDirectory(directoryName, platform))
      continue;
    candidates.push_back(root.filePath(directoryName));
  }
  candidates.removeDuplicates();
  const QString preferredDirectoryPrefix =
      platform.isEmpty() ? QString{} : QStringLiteral("build-%1").arg(platform);
  std::stable_sort(
      candidates.begin(), candidates.end(),
      [&preferredDirectoryPrefix](const QString &left, const QString &right) {
        const bool leftPreferred =
            !preferredDirectoryPrefix.isEmpty() &&
            QFileInfo(left).fileName().startsWith(preferredDirectoryPrefix,
                                                  Qt::CaseInsensitive);
        const bool rightPreferred =
            !preferredDirectoryPrefix.isEmpty() &&
            QFileInfo(right).fileName().startsWith(preferredDirectoryPrefix,
                                                   Qt::CaseInsensitive);
        return leftPreferred && !rightPreferred;
      });
  const QRegularExpression sourceDirectoryExpression(
      QStringLiteral("CMAKE_HOME_DIRECTORY:[^=]*=(.+)"));
  const QRegularExpression examplesEnabledExpression(
      QStringLiteral("DPSIM_BUILD_EXAMPLES:(BOOL|UNINITIALIZED)=ON"));
  for (const QString &candidate : candidates) {
    QFile cache(QDir(candidate).filePath(QStringLiteral("CMakeCache.txt")));
    if (!cache.open(QIODevice::ReadOnly | QIODevice::Text))
      continue;
    const QByteArray contents = cache.readAll();
    const QString cacheText = QString::fromUtf8(contents);
    const QRegularExpressionMatch sourceMatch =
        sourceDirectoryExpression.match(cacheText);
    if (!sourceMatch.hasMatch() ||
        !pathsEqualForPlatform(
            QFileInfo(sourceMatch.captured(1).trimmed()).canonicalFilePath(),
            canonicalRoot, platform) ||
        !examplesEnabledExpression.match(cacheText).hasMatch())
      continue;
    return QFileInfo(candidate).canonicalFilePath();
  }
  return {};
}

QString findDpsimBuildDirectory(const QString &sourceRootPath) {
  return findDpsimBuildDirectory(sourceRootPath, currentPlatformBuildName());
}
} // namespace GuiPaths
