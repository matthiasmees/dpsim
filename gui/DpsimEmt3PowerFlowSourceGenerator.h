// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "DpsimEmt3CaseModel.h"

#include <QString>

#include <map>
#include <vector>

namespace DpsimEmt3PowerFlowSourceGenerator {

QString generate(const DpsimEmt3CaseModel::Network &network, double frequency,
                 double timeStep, double nominalVoltage, double sourceVoltage,
                 const QString &slackGeneratorId);

} // namespace DpsimEmt3PowerFlowSourceGenerator
