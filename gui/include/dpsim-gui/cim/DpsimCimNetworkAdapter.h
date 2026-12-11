#pragma once

#include "DpsimCimRdfReader.h"

#include <QStringList>
#include <QVariantMap>

namespace DpsimCimNetworkAdapter {

struct Result {
  QVariantMap configuration;
  QStringList messages;
  QString errorTitle;
  QString errorMessage;
  QString errorGuidance;
};

Result convert(const QMap<QString, DpsimCimRdfReader::Object> &objects,
               const QStringList &observedSchemas, qsizetype profileCount);

} // namespace DpsimCimNetworkAdapter
