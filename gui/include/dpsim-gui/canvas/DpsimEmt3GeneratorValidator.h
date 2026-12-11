// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "DpsimEmt3CaseModel.h"

#include <QStringList>

#include <cstddef>
#include <map>
#include <vector>

namespace DpsimEmt3GeneratorValidator {

bool validate(const DpsimEmt3CaseModel::Component &component,
              const std::map<QString, std::size_t> &busIndex,
              double nominalVoltage, QStringList &errors, QStringList &warnings,
              std::vector<DpsimEmt3CaseModel::Component> &pvGenerators);

} // namespace DpsimEmt3GeneratorValidator
