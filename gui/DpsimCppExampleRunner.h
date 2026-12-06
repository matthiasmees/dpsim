// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <QVariantList>
#include <QVariantMap>

#include <atomic>
#include <memory>

namespace DpsimCppExampleRunner {

// Runs registered C++ examples and their topology-preview workflow. GUI callers
// must invoke this blocking process work from a worker thread.
QVariantMap run(const QVariantList &availableTemplates,
                const QString &templateId, const QVariantMap &configuration,
                const std::shared_ptr<std::atomic_bool> &stopRequested);

} // namespace DpsimCppExampleRunner
