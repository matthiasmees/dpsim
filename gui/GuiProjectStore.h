#pragma once

#include <QJsonObject>
#include <QString>
#include <QVariantMap>

namespace GuiProjectStore {

inline constexpr qint64 MaximumFileBytes = 512ll * 1024ll * 1024ll;

struct SaveError {
  QString title;
  QString message;
  QString guidance;
};

bool save(const QString &path, const QString &templateId, const QString &mode,
          const QVariantMap &configuration, const QVariantMap &workspace,
          const QString &symbolStyle, SaveError *error);

} // namespace GuiProjectStore
