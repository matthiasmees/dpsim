// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "DpsimNetworkCallbackEvent.h"
#include "DpsimNetworkCaseSpec.h"

#include <algorithm>
#include <memory>

namespace GuiNetworkSimulation {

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
