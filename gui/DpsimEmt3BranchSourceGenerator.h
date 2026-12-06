// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "DpsimEmt3CaseModel.h"

#include <QString>

#include <map>
#include <vector>

namespace DpsimEmt3BranchSourceGenerator {

QString generate(const DpsimEmt3CaseModel::Network &network,
                 double nominalVoltage);

} // namespace DpsimEmt3BranchSourceGenerator
