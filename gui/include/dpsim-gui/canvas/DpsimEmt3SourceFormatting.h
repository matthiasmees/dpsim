// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <QJsonArray>
#include <QJsonDocument>
#include <QString>

namespace DpsimEmt3SourceFormatting {

inline QString cppString(const QString &value) {
  const QByteArray json =
      QJsonDocument(QJsonArray{value}).toJson(QJsonDocument::Compact);
  return QString::fromUtf8(json.mid(1, json.size() - 2));
}

inline QString safeId(QString id) {
  for (qsizetype i = 0; i < id.size(); ++i) {
    const QChar ch = id[i];
    if (!ch.isLetterOrNumber() && ch != QLatin1Char('_'))
      id[i] = QLatin1Char('_');
  }
  if (id.isEmpty() || id.front().isDigit())
    id.prepend(QStringLiteral("n_"));
  return id;
}

inline QString number(double value) { return QString::number(value, 'g', 17); }

} // namespace DpsimEmt3SourceFormatting
