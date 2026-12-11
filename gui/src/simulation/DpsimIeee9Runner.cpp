// SPDX-License-Identifier: MPL-2.0

#include "DpsimIeee9Runner.h"

#include "DpsimIeee9NetworkAdapter.h"
#include "DpsimNetworkRunner.h"

#include <stdexcept>

QVariantMap
DpsimIeee9Runner::run(const QString &mode, const QVariantMap &configuration,
                      const std::shared_ptr<std::atomic_bool> &stopRequested,
                      const std::function<void(double)> &progress) const {
  if (mode != QStringLiteral("DP") && mode != QStringLiteral("EMT"))
    throw std::invalid_argument("IEEE9 dynamic runner supports DP and EMT.");

  const QVariantMap network =
      DpsimIeee9NetworkAdapter::dynamicNetworkInput(configuration);
  return DpsimNetworkRunner{}.run(mode, network, stopRequested, progress);
}
