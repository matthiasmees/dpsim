// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <QString>
#include <QStringList>

#include <filesystem>

namespace GuiPaths {
QString normalizedPathForPlatform(QString path, const QString &platform);
bool pathsEqualForPlatform(const QString &left, const QString &right,
                           const QString &platform);
std::filesystem::path nativePath(const QString &path);
bool runningFromBuildTree(const QString &applicationDirectory,
                          const QString &buildGuiDirectory);
bool runningFromBuildTree();
QString preferredPath(const QString &buildPath, const QString &installedPath,
                      bool preferBuildPath);
QString
installedExamplesManifestPath(const QString &applicationDirectory,
                              const QString &installDataDirectoryFromBindir,
                              bool bundledApplication);
QString installedExamplesManifestPath();
QString installedCppExecutablePath(const QString &relativePath,
                                   const QString &applicationDirectory,
                                   const QString &installPrefixFromBindir,
                                   bool bundledApplication);
QString installedCppExecutablePath(const QString &relativePath);
QString symbolDirectory(const QString &buildDirectory,
                        const QString &applicationDirectory,
                        const QString &installDataDirectoryFromBindir,
                        bool bundledApplication = false,
                        const QString &sourceDataDirectory = {});
QString symbolDirectory();
QString appDataDirectoryFromLocations(const QString &appDataLocation,
                                      const QString &appLocalDataLocation,
                                      const QString &homeLocation,
                                      const QString &tempLocation);
QString runtimeDirectoryFromLocations(const QString &runtimeLocation,
                                      const QString &appLocalDataLocation,
                                      const QString &homeLocation,
                                      const QString &tempLocation);
QString localDataDirectoryFromLocations(const QString &appLocalDataLocation,
                                        const QString &appDataLocation,
                                        const QString &homeLocation,
                                        const QString &tempLocation);
QString singleInstanceIdentityRootFromLocations(
    const QString &appDataLocation, const QString &appLocalDataLocation,
    const QString &homeLocation, const QString &tempLocation);
QString appDataDirectory();
QString localDataDirectory();
QString resultsDirectoryFromLocalData(const QString &localDataDirectory);
QString resultsDirectory();
QString dataDirectory();
QString dataFile(const QString &fileName);
QString cppExampleSourceFile(const QString &relativeSource);
bool isDpsimSourceRoot(const QString &path);
QString currentPlatformBuildName();
QStringList graphvizPluginCandidates(const QString &applicationDirectory,
                                     const QString &platform);
QString resolveGraphvizPluginDirectory(const QString &applicationDirectory,
                                       const QString &buildPluginDirectory,
                                       bool preferBuildPluginDirectory,
                                       const QString &platform);
bool isForeignPlatformBuildDirectory(const QString &directoryName,
                                     const QString &platform);
QString findDpsimBuildDirectory(const QString &sourceRootPath,
                                const QString &platform);
QString findDpsimBuildDirectory(const QString &sourceRootPath);
} // namespace GuiPaths
