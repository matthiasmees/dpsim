// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <QString>
#include <QVariantMap>

#include <atomic>
#include <memory>

namespace DpsimCppExamplePreviewRunner {

QVariantMap run(const QVariantMap &entry, const QString &target,
                const QString &executable, const QString &symbolDirectory,
                const QString &buildDirectory, bool useBuildExecutable,
                const std::shared_ptr<std::atomic_bool> &stopRequested);

} // namespace DpsimCppExamplePreviewRunner
