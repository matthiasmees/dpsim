#pragma once

#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QVariantMap>

#include <functional>

namespace GuiProjectStore {

inline constexpr qint64 MaximumFileBytes = 512ll * 1024ll * 1024ll;

struct Error {
  QString title;
  QString message;
  QString guidance;
};

using ArchiveSnapshot =
    std::function<QString(const QString &, const QVariantMap &)>;

struct LoadedProject {
  QString templateId;
  QString mode;
  QJsonObject configuration;
  QVariantMap workspace;
  QString symbolStyle;
  bool hasRunResults = false;
  int upgradedFrom = 0;
};

bool save(const QString &path, const QString &templateId, const QString &mode,
          const QVariantMap &configuration, const QVariantMap &workspace,
          const QString &symbolStyle, Error *error,
          bool includeRunResults = true);
bool load(const QString &path, const QStringList &availableTemplateIds,
          const QString &dataDirectory, const ArchiveSnapshot &archiveSnapshot,
          LoadedProject *project, Error *error);

} // namespace GuiProjectStore
