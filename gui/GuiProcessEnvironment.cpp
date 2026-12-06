// SPDX-License-Identifier: MPL-2.0

#include "GuiProcessEnvironment.h"

#include <QDir>
#include <QStringList>

namespace GuiProcessEnvironment {
namespace {

QString normalizedWindowsPath(QString path) {
  path.replace(QLatin1Char('\\'), QLatin1Char('/'));
  return QDir::cleanPath(path);
}

QString prependWindowsPathEntry(const QString &path, const QString &directory) {
  if (directory.isEmpty())
    return path;

  const QStringList entries = path.split(QLatin1Char(';'), Qt::SkipEmptyParts);
  for (const QString &entry : entries) {
    if (normalizedWindowsPath(entry).compare(normalizedWindowsPath(directory),
                                             Qt::CaseInsensitive) == 0)
      return path;
  }
  return path.isEmpty() ? directory : directory + QLatin1Char(';') + path;
}

} // namespace

void prepareForExecutable(QProcessEnvironment &environment,
                          const QString &applicationDirectory,
                          const QString &platform) {
  if (platform.compare(QStringLiteral("windows"), Qt::CaseInsensitive) != 0)
    return;

  const QString pathKey = QStringLiteral("PATH");
  environment.insert(pathKey,
                     prependWindowsPathEntry(environment.value(pathKey),
                                             applicationDirectory));
}

} // namespace GuiProcessEnvironment
