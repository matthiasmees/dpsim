// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "DpsimNetworkCaseSpec.h"

#include <DPsim.h>
#include <dpsim-models/SP/SP_Ph1_NetworkInjection.h>
#include <dpsim-models/SP/SP_Ph1_SynchronGenerator.h>

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace GuiNetworkPowerFlow {

using GeneratorMap =
    std::map<std::string, std::shared_ptr<CPS::SP::Ph1::SynchronGenerator>>;

struct Model {
  DPsim::SystemTopology system;
  std::vector<CPS::SP::SimNode::Ptr> nodes;
  GeneratorMap generators;
  std::shared_ptr<CPS::SP::Ph1::NetworkInjection> networkInjection;
};

Model build(const GuiNetworkCase::CaseSpec &spec);
QVariantMap run(const GuiNetworkCase::CaseSpec &spec, const QString &logDir,
                const QString &name);

} // namespace GuiNetworkPowerFlow
