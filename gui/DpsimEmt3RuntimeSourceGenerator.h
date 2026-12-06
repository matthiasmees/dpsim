// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "DpsimEmt3CaseModel.h"

#include <QStringList>
#include <QVariantList>

namespace DpsimEmt3RuntimeSourceGenerator {

struct Result {
  QString source;
  QStringList errors;
};

Result generate(const DpsimEmt3CaseModel::Network &network,
                const QVariantList &events, double duration, double timeStep);

} // namespace DpsimEmt3RuntimeSourceGenerator
