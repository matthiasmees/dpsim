// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "DpsimNetworkCaseSpec.h"

#include <QVariantMap>

#include <atomic>
#include <functional>
#include <memory>

namespace GuiNetworkDcEmtRunner {

QVariantMap run(const GuiNetworkCase::CaseSpec &spec, const QString &logDir,
                const QString &name,
                const std::shared_ptr<std::atomic_bool> &stopRequested,
                const std::function<void(double)> &progress);

} // namespace GuiNetworkDcEmtRunner
