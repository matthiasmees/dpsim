// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "DpsimEmt3CaseModel.h"

#include <QStringList>

#include <cstddef>
#include <map>
#include <vector>

namespace DpsimEmt3PassiveLoadValidator {

bool validate(const DpsimEmt3CaseModel::Component &component,
              const std::map<QString, std::size_t> &busIndex,
              QStringList &errors, QStringList &warnings,
              std::vector<DpsimEmt3CaseModel::Component> &shunts,
              std::vector<DpsimEmt3CaseModel::Component> &ssnPassives,
              std::vector<DpsimEmt3CaseModel::Component> &piecewiseInductors,
              std::vector<DpsimEmt3CaseModel::Component> &loads);

} // namespace DpsimEmt3PassiveLoadValidator
