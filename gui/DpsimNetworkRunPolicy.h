// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "DpsimNetworkCaseSpec.h"

namespace GuiNetworkRunPolicy {

void validateDynamicModelSupport(const GuiNetworkCase::CaseSpec &spec,
                                 const QString &domain);
void validateRunEvents(const GuiNetworkCase::CaseSpec &spec,
                       const QString &mode);

} // namespace GuiNetworkRunPolicy
