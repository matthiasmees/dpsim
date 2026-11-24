#pragma once

#include <QVariantMap>

#include <atomic>
#include <memory>

class QString;

class DpsimNetworkRunner {
public:
  QVariantMap
  run(const QString &mode, const QVariantMap &configuration,
      const std::shared_ptr<std::atomic_bool> &stopRequested = {}) const;
};
