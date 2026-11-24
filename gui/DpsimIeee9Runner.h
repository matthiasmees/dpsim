#pragma once

#include <QString>
#include <QVariantMap>

#include <atomic>
#include <memory>

class DpsimIeee9Runner {
public:
  QVariantMap
  run(const QString &mode, const QVariantMap &configuration,
      const std::shared_ptr<std::atomic_bool> &stopRequested = {}) const;
};
