#pragma once

#include <QString>
#include <QVariantMap>

namespace DpsimCimExporter {

struct Result {
  bool success = false;
  QString title;
  QString message;
  QString guidance;
};

Result exportNetwork(const QString &templateId,
                     const QVariantMap &configuration, const QString &path);

} // namespace DpsimCimExporter
