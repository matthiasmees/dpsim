// SPDX-License-Identifier: MPL-2.0

#include "DpsimNetworkRunPolicy.h"

#include "ComponentModelRegistry.h"
#include "SimulationEventSupport.h"

#include <algorithm>
#include <stdexcept>

namespace GuiNetworkRunPolicy {
using namespace GuiNetworkCase;

void validateDynamicModelSupport(const CaseSpec &spec, const QString &domain) {
  const auto require = [&domain](const QString &kind,
                                 const QString &physicalType,
                                 const QString &componentId) {
    const QString model = componentModelForDomain(kind, domain);
    const bool isSsnModel = componentModelSupportsThreePhaseSsn(kind, domain);
    if (!isSsnModel)
      throw std::invalid_argument(
          ("No three-phase " + domain.toStdString() +
           " SSN model is registered for " + physicalType.toStdString() + " '" +
           componentId.toStdString() + "' (kind '" + kind.toStdString() +
           "', registry model '" + model.toStdString() +
           "'). Dynamic runs use SSN models only; no conventional fallback or "
           "approximation is applied. Choose a registered SSN configuration "
           "or add its SSN counterpart.")
              .c_str());
  };
  for (const auto &line : spec.lines)
    require(line.modelKind, "AC line", line.id);
  for (const auto &transformer : spec.transformers)
    require(transformer.modelKind, "transformer", transformer.id);
  for (const auto &load : spec.loads)
    require(load.modelKind, "load", load.id);
  for (const auto &generator : spec.generators)
    require(generator.modelKind, "generator/converter", generator.id);
  for (const auto &passive : spec.passives)
    require(passive.kind, "passive component", passive.id);
  for (const auto &resistor : spec.resistors)
    require(QStringLiteral("resistor"), "resistor", resistor.id);
  for (const auto &sw : spec.switches)
    require(QStringLiteral("switch"), "switch", sw.id);
  for (const auto &currentSource : spec.currentSources)
    require(QStringLiteral("current-source"), "current source",
            currentSource.id);
  for (const auto &shunt : spec.shunts)
    require(QStringLiteral("shunt"), "shunt", shunt.id);
  require(QStringLiteral("network-injection"), "grid source", spec.sourceId);
  if (spec.sourceKind != QStringLiteral("network-injection"))
    throw std::invalid_argument(
        ("The selected " + domain.toStdString() +
         " source is not an SSN model. Dynamic runs use SSN components only; "
         "select the registered SSN grid-source model.")
            .c_str());
  if (domain == QStringLiteral("EMT")) {
    for (const auto &event : spec.events) {
      if (event.type == QStringLiteral("switch")) {
        const auto target = std::find_if(
            spec.switches.cbegin(), spec.switches.cend(),
            [&event](const SwitchSpec &sw) { return sw.id == event.target; });
        if (target == spec.switches.cend())
          throw std::invalid_argument(
              "Switch event target is not a switch in this network.");
        continue;
      }
      const auto load = std::find_if(
          spec.loads.cbegin(), spec.loads.cend(),
          [&event](const LoadSpec &item) { return item.id == event.target; });
      const bool supportedLoadEvent =
          load != spec.loads.cend() &&
          (event.type == QStringLiteral("load-step") ||
           event.type == QStringLiteral("setpoint")) &&
          (event.parameter == QStringLiteral("activePowerW") ||
           event.parameter == QStringLiteral("reactivePowerVar")) &&
          componentModelForDomain(load->modelKind, QStringLiteral("EMT")) ==
              QStringLiteral("EMT::Ph3::SSN::ImpedanceLoad");
      if (supportedLoadEvent)
        continue;
      const auto generator = std::find_if(
          spec.generators.cbegin(), spec.generators.cend(),
          [&event](const GeneratorSpec &item) {
            return item.id == event.target &&
                   (item.modelKind == QStringLiteral("ssn-gfm") ||
                    item.modelKind.startsWith(QStringLiteral("ssn-gfl")));
          });
      if (event.type == QStringLiteral("setpoint") &&
          generator != spec.generators.cend() &&
          (event.parameter == QStringLiteral("activePowerW") ||
           event.parameter == QStringLiteral("reactivePowerVar")))
        continue;
      const auto synchronousGenerator = std::find_if(
          spec.generators.cbegin(), spec.generators.cend(),
          [&event](const GeneratorSpec &item) {
            return item.id == event.target &&
                   SimulationEventSupport::supportsMechanicalPowerSetpoint(
                       item.modelKind, QStringLiteral("EMT"));
          });
      if (event.type == QStringLiteral("setpoint") &&
          event.parameter == QStringLiteral("activePowerW") &&
          synchronousGenerator != spec.generators.cend())
        continue;
      throw std::invalid_argument(
          "This EMT event is not supported by the registered SSN models. "
          "Use a switch event or an active/reactive power setpoint event on "
          "an SSN converter, or a mechanical-power setpoint on an SSN "
          "synchronous generator.");
    }
  }
}

void validateRunEvents(const CaseSpec &spec, const QString &mode) {
  if (mode == QStringLiteral("PF") && !spec.events.empty())
    throw std::invalid_argument(
        "Scheduled events require DP or EMT because power flow has no time "
        "axis.");
  for (const auto &event : spec.events) {
    if (event.type != QStringLiteral("setpoint"))
      continue;
    const auto generator =
        std::find_if(spec.generators.cbegin(), spec.generators.cend(),
                     [&event](const GeneratorSpec &entry) {
                       return entry.id == event.target &&
                              entry.modelKind == QStringLiteral("ssn-gfm");
                     });
    if (generator != spec.generators.cend() && mode != QStringLiteral("EMT") &&
        mode != QStringLiteral("DP"))
      throw std::invalid_argument(
          "SSN GFM P/Q setpoint events require a DP or EMT time simulation.");
  }
}

} // namespace GuiNetworkRunPolicy
