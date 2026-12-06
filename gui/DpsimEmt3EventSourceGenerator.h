// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "DpsimEmt3CaseModel.h"

#include <QStringList>
#include <QVariantList>

#include <vector>

namespace DpsimEmt3EventSourceGenerator {

struct Result {
  QString source;
  QStringList errors;
};

Result generate(const QVariantList &events, double duration,
                const DpsimEmt3CaseModel::Network &network);

} // namespace DpsimEmt3EventSourceGenerator
