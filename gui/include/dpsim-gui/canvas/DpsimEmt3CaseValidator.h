// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "DpsimEmt3CaseModel.h"

#include <QVariantMap>

namespace DpsimEmt3CaseValidator {

DpsimEmt3CaseModel::PreparedCase prepare(const QVariantMap &configuration);

} // namespace DpsimEmt3CaseValidator
