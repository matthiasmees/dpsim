// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "DpsimEmt3CaseModel.h"

#include <QStringList>

#include <cstddef>
#include <map>
#include <vector>

namespace DpsimEmt3BranchValidator {

bool validate(const DpsimEmt3CaseModel::Component &component,
              const std::map<QString, std::size_t> &busIndex, double frequency,
              double timeStep, double nominalVoltage, QStringList &errors,
              QStringList &warnings,
              std::vector<DpsimEmt3CaseModel::Component> &lines,
              std::vector<std::vector<std::size_t>> &graph);

} // namespace DpsimEmt3BranchValidator
