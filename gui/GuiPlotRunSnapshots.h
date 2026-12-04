#pragma once

#include <QString>
#include <QVariantMap>

namespace GuiPlotRunSnapshots {

struct ReadResult {
  QVariantMap snapshot;
  QString error;
  QString warning;
};

QString archive(const QString &dataDirectory, const QString &runId,
                const QVariantMap &result, QString *error);
ReadResult read(const QString &filePath);

} // namespace GuiPlotRunSnapshots
