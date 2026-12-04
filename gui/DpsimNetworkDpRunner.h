// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "DpsimNetworkPowerFlow.h"

#include <QVariantMap>

#include <atomic>
#include <functional>
#include <memory>

namespace GuiNetworkDpRunner {

QVariantMap run(const GuiNetworkCase::CaseSpec &spec, const QString &logDir,
                const QString &name,
                const std::shared_ptr<std::atomic_bool> &stopRequested,
                const std::function<void(double)> &progress, DPsim::Real step,
                DPsim::Real duration, int stepCount,
                const GuiNetworkPowerFlow::Model &powerFlowModel,
                const QVariantMap &powerFlowInitialization);

} // namespace GuiNetworkDpRunner
