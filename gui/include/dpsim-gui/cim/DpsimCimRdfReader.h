#pragma once

#include <QMap>
#include <QStringList>
#include <QVariantMap>

namespace DpsimCimRdfReader {

struct Object {
  QString type;
  QVariantMap fields;
};

struct Result {
  QMap<QString, Object> objects;
  QStringList observedSchemas;
  QString errorTitle;
  QString errorMessage;
  QString errorGuidance;
};

Result readFiles(const QStringList &paths);
QString cleanReference(QString value);

} // namespace DpsimCimRdfReader
