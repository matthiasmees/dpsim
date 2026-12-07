// SPDX-License-Identifier: MPL-2.0
#pragma once

#include "DpsimNetworkCaseSpec.h"

#include <QVariantMap>

namespace GuiNetworkSp {

QVariantMap run(const GuiNetworkCase::CaseSpec &spec, const QString &logDir,
                const QString &name);

} // namespace GuiNetworkSp
