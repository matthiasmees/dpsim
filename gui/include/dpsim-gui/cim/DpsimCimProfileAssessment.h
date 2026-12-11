// SPDX-License-Identifier: MPL-2.0
#pragma once

#include "DpsimCimRdfReader.h"

#include <QStringList>

namespace DpsimCimProfileAssessment {

struct Assessment {
  qsizetype fullModelCount = 0;
  QStringList profileUris;
  QStringList releases;
  QStringList warnings;

  QString status() const;
};

Assessment inspect(const QMap<QString, DpsimCimRdfReader::Object> &objects,
                   const QStringList &observedSchemas);

} // namespace DpsimCimProfileAssessment
