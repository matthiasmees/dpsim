// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QString>
#include <QStringList>

#include <algorithm>

namespace GuiPaths {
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

inline QString findDpsimBuildDirectory(const QString &sourceRootPath) {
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
           QStringList{QStringLiteral("build*")}, QDir::Dirs, QDir::Name))
    candidates.push_back(root.filePath(directoryName));
  candidates.removeDuplicates();
  std::stable_sort(candidates.begin(), candidates.end(),
                   [](const QString &left, const QString &right) {
                     const bool leftPreferred =
                         left.endsWith(QStringLiteral("build-macos-gui"));
                     const bool rightPreferred =
                         right.endsWith(QStringLiteral("build-macos-gui"));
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
} // namespace GuiPaths
