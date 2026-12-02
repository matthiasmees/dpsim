// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QString>
#include <QStringList>

namespace GuiPaths {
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
} // namespace GuiPaths
