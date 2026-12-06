// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "DpsimNetworkCaseSpec.h"

#include <QString>

namespace GuiNetworkResults {

QString componentDisplayName(const GuiNetworkCase::CaseSpec &spec,
                             const QString &id);
QString humanReadableSignalName(const QString &rawName,
                                const GuiNetworkCase::CaseSpec &spec,
                                bool magnitude);

} // namespace GuiNetworkResults
