// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <dpsim/Event.h>

#include <functional>
#include <utility>

namespace GuiNetworkSimulation {

class CallbackEvent final : public DPsim::Event {
public:
  CallbackEvent(CPS::Real time, std::function<void()> callback)
      : Event(time), mCallback(std::move(callback)) {}

  void execute() override { mCallback(); }

private:
  std::function<void()> mCallback;
};

} // namespace GuiNetworkSimulation
