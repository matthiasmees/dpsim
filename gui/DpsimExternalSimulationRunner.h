// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <QVariantList>
#include <QVariantMap>

#include <atomic>
#include <functional>
#include <memory>

namespace DpsimExternalSimulationRunner {

// These routines wait for external build/run processes. GUI callers must invoke
// them from a worker; command-line verification may call them synchronously.
QVariantMap
runGeneratedEmtCase(const QString &source, const QVariantMap &configuration,
                    const std::shared_ptr<std::atomic_bool> &stopRequested,
                    const std::function<void(double)> &progress);

QVariantMap
runCppExample(const QVariantList &availableTemplates, const QString &templateId,
              const QVariantMap &configuration,
              const std::shared_ptr<std::atomic_bool> &stopRequested);

} // namespace DpsimExternalSimulationRunner
