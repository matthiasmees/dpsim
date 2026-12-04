// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <QByteArray>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QString>
#include <QStringList>

#include <algorithm>
#include <filesystem>

namespace GuiPaths {
inline std::filesystem::path nativePath(const QString &path) {
#ifdef Q_OS_WIN
  return std::filesystem::path(path.toStdWString());
#else
  const QByteArray utf8 = path.toUtf8();
  return std::filesystem::path(utf8.constData());
#endif
}

inline bool runningFromBuildTree(const QString &applicationDirectory,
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

inline bool runningFromBuildTree() {
  return runningFromBuildTree(QCoreApplication::applicationDirPath(),
                              QDir(QStringLiteral(DPSIM_GUI_BUILD_DIR))
                                  .filePath(QStringLiteral("gui")));
}

inline QString preferredPath(const QString &buildPath,
                             const QString &installedPath,
                             bool preferBuildPath) {
  const QStringList candidates = preferBuildPath
                                     ? QStringList{buildPath, installedPath}
                                     : QStringList{installedPath, buildPath};
  for (const QString &candidate : candidates)
    if (!candidate.isEmpty() && QFileInfo::exists(candidate))
      return candidate;
  return candidates.first();
}

inline QString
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

inline QString installedExamplesManifestPath() {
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

inline QString installedCppExecutablePath(
    const QString &relativePath, const QString &applicationDirectory,
    const QString &installPrefixFromBindir, bool bundledApplication) {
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

inline QString installedCppExecutablePath(const QString &relativePath) {
#ifdef Q_OS_MACOS
  constexpr bool bundledApplication = true;
#else
  constexpr bool bundledApplication = false;
#endif
  return installedCppExecutablePath(
      relativePath, QCoreApplication::applicationDirPath(),
      QStringLiteral(DPSIM_GUI_INSTALL_PREFIX_FROM_BINDIR), bundledApplication);
}

inline QString symbolDirectory(const QString &buildDirectory,
                               const QString &applicationDirectory,
                               const QString &installDataDirectoryFromBindir) {
  if (QFileInfo::exists(buildDirectory))
    return buildDirectory;
  const QString installedDirectory =
      QDir::cleanPath(QDir(applicationDirectory)
                          .filePath(installDataDirectoryFromBindir +
                                    QStringLiteral("/Visuals")));
  return QFileInfo::exists(installedDirectory) ? installedDirectory
                                               : buildDirectory;
}

inline QString symbolDirectory() {
  return symbolDirectory(QStringLiteral(DPSIM_GUI_SYMBOL_DIR),
                         QCoreApplication::applicationDirPath(),
                         QStringLiteral(DPSIM_GUI_INSTALL_DATADIR_FROM_BINDIR));
}

inline QString appDataDirectoryFromLocations(
    const QString &appDataLocation, const QString &appLocalDataLocation,
    const QString &homeLocation, const QString &tempLocation) {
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

inline QString appDataDirectory() {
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

inline QString dataDirectory() {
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
      applicationDirectory == buildGuiDirectory
          ? QStringList{sourceDirectory} + installedCandidates
          : installedCandidates + QStringList{sourceDirectory};
  for (const QString &candidate : candidates)
    if (QFileInfo(candidate).isDir())
      return QDir::cleanPath(candidate);
  return candidates.first();
}

inline QString dataFile(const QString &fileName) {
  return QDir(dataDirectory()).filePath(fileName);
}

inline QString cppExampleSourceFile(const QString &relativeSource) {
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

inline bool isDpsimSourceRoot(const QString &path) {
  const QDir root(path);
  return QFileInfo(root.filePath(QStringLiteral("CMakeLists.txt"))).isFile() &&
         QFileInfo(
             root.filePath(QStringLiteral("dpsim/examples/cxx/CMakeLists.txt")))
             .isFile();
}

inline QString currentPlatformBuildName() {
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

inline bool isForeignPlatformBuildDirectory(const QString &directoryName,
                                            const QString &platform) {
  static const QRegularExpression expression(
      QStringLiteral("^build-(macos|linux|windows)(?:-|$)"));
  const QRegularExpressionMatch match = expression.match(directoryName);
  return match.hasMatch() && !platform.isEmpty() &&
         match.captured(1) != platform;
}

inline QString findDpsimBuildDirectory(const QString &sourceRootPath,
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
            QFileInfo(left).fileName().startsWith(preferredDirectoryPrefix);
        const bool rightPreferred =
            !preferredDirectoryPrefix.isEmpty() &&
            QFileInfo(right).fileName().startsWith(preferredDirectoryPrefix);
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
        QFileInfo(sourceMatch.captured(1).trimmed()).canonicalFilePath() !=
            canonicalRoot ||
        !examplesEnabledExpression.match(cacheText).hasMatch())
      continue;
    return QFileInfo(candidate).canonicalFilePath();
  }
  return {};
}

inline QString findDpsimBuildDirectory(const QString &sourceRootPath) {
  return findDpsimBuildDirectory(sourceRootPath, currentPlatformBuildName());
}
} // namespace GuiPaths
