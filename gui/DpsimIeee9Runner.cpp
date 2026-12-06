// SPDX-License-Identifier: MPL-2.0

#include "DpsimIeee9Runner.h"

#include <stdexcept>

QVariantMap
DpsimIeee9Runner::run(const QString &mode, const QVariantMap &configuration,
                      const std::shared_ptr<std::atomic_bool> &stopRequested,
                      const std::function<void(double)> &progress) const {
  Q_UNUSED(configuration);
  Q_UNUSED(stopRequested);
  Q_UNUSED(progress);
  if (mode == QStringLiteral("DP") || mode == QStringLiteral("EMT"))
    throw std::invalid_argument(
        "The built-in IEEE 9-bus dynamic model still uses conventional "
        "components. Dynamic simulation is unavailable until it is migrated "
        "to registered three-phase SSN models.");
  throw std::invalid_argument("Unknown IEEE 9-bus dynamic mode.");
}
