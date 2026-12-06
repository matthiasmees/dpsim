// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "DpsimEmt3CaseModel.h"

#include <QStringList>

#include <cstddef>
#include <vector>

namespace DpsimEmt3TopologyValidator {

struct Result {
  QStringList errors;
  QStringList warnings;
  QString slackGeneratorId;
  double sourceVoltage = 0.0;
};

Result validate(DpsimEmt3CaseModel::Network &network,
                const std::vector<std::vector<std::size_t>> &graph,
                double nominalVoltage);

} // namespace DpsimEmt3TopologyValidator
