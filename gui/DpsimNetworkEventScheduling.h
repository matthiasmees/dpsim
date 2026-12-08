// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "DpsimNetworkCallbackEvent.h"
#include "DpsimNetworkCaseSpec.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>

namespace GuiNetworkSimulation {

/// Mutable P/Q setpoint adapter for a controlled SSN current source.
/// The network runner supplies the solved phase voltage and source frequency;
/// the same conversion is used for DP and EMT positive-sequence sources.
template <typename Component> class CurrentSourcePowerReferences {
public:
  CurrentSourcePowerReferences(std::string name, CPS::Complex busVoltage,
                               CPS::Real frequency, CPS::Real activePower,
                               CPS::Real reactivePower,
                               std::shared_ptr<Component> component)
      : mName(std::move(name)), mBusVoltage(busVoltage), mFrequency(frequency),
        mActivePower(activePower), mReactivePower(reactivePower),
        mComponent(std::move(component)) {}

  std::string name() const { return mName; }

  void setActivePowerReference(CPS::Real value) {
    mActivePower = value;
    update();
  }

  void setReactivePowerReference(CPS::Real value) {
    mReactivePower = value;
    update();
  }

private:
  void update() {
    const CPS::Complex apparentPower(mActivePower, mReactivePower);
    const CPS::Complex phaseACurrentPeak =
        -std::sqrt(2.0) *
        std::conj(apparentPower / (std::sqrt(3.0) * mBusVoltage));
    mComponent->setParameters(phaseACurrentPeak, mFrequency);
  }

  std::string mName;
  CPS::Complex mBusVoltage;
  CPS::Real mFrequency;
  CPS::Real mActivePower;
  CPS::Real mReactivePower;
  std::shared_ptr<Component> mComponent;
};

template <typename Range, typename NameOf>
auto findNamedTarget(const Range &items, const QString &target, NameOf nameOf) {
  return std::find_if(
      items.cbegin(), items.cend(),
      [&target, &nameOf](const auto &item) { return nameOf(item) == target; });
}

/// Add a named component-reference event to either DP or EMT simulation.
/// The caller supplies only the model-specific reference setter; target
/// lookup, event timing, value capture, and callback scheduling stay shared.
template <typename Simulation, typename ComponentRange, typename Setter>
bool addNamedSetpointEvent(Simulation &simulation,
                           const GuiNetworkCase::EventSpec &event,
                           const ComponentRange &components, Setter setter) {
  if (event.type != QStringLiteral("setpoint"))
    return false;
  const auto component =
      findNamedTarget(components, event.target, [](const auto &candidate) {
        return QString::fromStdString(candidate->name());
      });
  if (component == components.cend())
    return false;

  const auto target = *component;
  const CPS::Real value = event.value;
  simulation.addEvent(std::make_shared<CallbackEvent>(
      event.time, [target, value, setter]() { setter(target, value); }));
  return true;
}

} // namespace GuiNetworkSimulation
