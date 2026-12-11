// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "DpsimNetworkCaseSpec.h"

#include <QVariantMap>

namespace GuiNetworkRunPolicy {

bool isRunnableTopology(const QString &templateId,
                        const QVariantMap &configuration,
                        bool genericCxxExample);

void validateDynamicModelSupport(const GuiNetworkCase::CaseSpec &spec,
                                 const QString &domain);
void validateRunEvents(const GuiNetworkCase::CaseSpec &spec,
                       const QString &mode);

} // namespace GuiNetworkRunPolicy
