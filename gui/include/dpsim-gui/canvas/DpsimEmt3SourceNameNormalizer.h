// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "DpsimEmt3CaseModel.h"

#include <QString>

#include <map>

namespace DpsimEmt3SourceNameNormalizer {

void normalize(QString &source, const DpsimEmt3CaseModel::Network &network,
               const std::map<QString, QString> &generatedComponentNames);

} // namespace DpsimEmt3SourceNameNormalizer
