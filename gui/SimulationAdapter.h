#pragma once

#include <QVariantList>
#include <QVariantMap>

#include <QString>

#include <atomic>
#include <functional>
#include <memory>

// The GUI only sees Qt data types. DPsim objects and solver APIs stay behind
// this narrow adapter boundary.
class SimulationAdapter {
public:
  using ProgressCallback = std::function<void(double)>;
  virtual ~SimulationAdapter() = default;
  virtual QVariantList templates() const = 0;
  virtual QVariantMap
  run(const QString &mode, const QString &templateId,
      const QVariantMap &configuration = {},
      const std::shared_ptr<std::atomic_bool> &stopRequested = {},
      const ProgressCallback &progress = {}) = 0;
};

class DpsimSimulationAdapter final : public SimulationAdapter {
public:
  QVariantList templates() const override;
  QVariantMap run(const QString &mode, const QString &templateId,
                  const QVariantMap &configuration = {},
                  const std::shared_ptr<std::atomic_bool> &stopRequested = {},
                  const ProgressCallback &progress = {}) override;
};
