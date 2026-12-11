// SPDX-License-Identifier: MPL-2.0

#include "DpsimNetworkRunPolicy.h"

#include "ComponentModelRegistry.h"
#include "SimulationEventSupport.h"

#include <QSet>
#include <QStringList>
#include <algorithm>
#include <stdexcept>

namespace GuiNetworkRunPolicy {
using namespace GuiNetworkCase;

namespace {

bool isRunnableHvdcTopology(const QVariantMap &configuration) {
  QStringList buses;
  for (const QVariant &entry :
       configuration.value(QStringLiteral("buses")).toList()) {
    const QString id = entry.toMap().value(QStringLiteral("id")).toString();
    if (id.isEmpty())
      return false;
    buses.push_back(id);
  }
  for (const QVariant &entry :
       configuration.value(QStringLiteral("dcBuses")).toList()) {
    const QString id = entry.toMap().value(QStringLiteral("id")).toString();
    if (id.isEmpty())
      return false;
    buses.push_back(id);
  }
  if (buses.isEmpty())
    return false;

  QStringList edgeFrom;
  QStringList edgeTo;
  const auto appendEdges = [&edgeFrom, &edgeTo](const QVariantList &branches) {
    for (const QVariant &entry : branches) {
      const QVariantMap branch = entry.toMap();
      const QString from = branch.value(QStringLiteral("from")).toString();
      const QString to = branch.value(QStringLiteral("to")).toString();
      if (from.isEmpty() || to.isEmpty())
        return false;
      edgeFrom.push_back(from);
      edgeTo.push_back(to);
    }
    return true;
  };
  if (!appendEdges(configuration.value(QStringLiteral("lines")).toList()) ||
      !appendEdges(
          configuration.value(QStringLiteral("transformers")).toList()) ||
      !appendEdges(configuration.value(QStringLiteral("dcLines")).toList()))
    return false;

  const QSet<QString> busSet(buses.cbegin(), buses.cend());
  for (const QVariant &entry :
       configuration.value(QStringLiteral("hvdcConverters")).toList()) {
    const QVariantMap converter = entry.toMap();
    const QString acBus = converter.value(QStringLiteral("acBus")).toString();
    const QVariantList terminals =
        converter.value(QStringLiteral("dcTerminals")).toList();
    if (!busSet.contains(acBus) || terminals.isEmpty())
      return false;
    for (const QVariant &terminal : terminals) {
      const QString dcBus =
          terminal.toMap().value(QStringLiteral("bus")).toString();
      if (!busSet.contains(dcBus))
        return false;
      edgeFrom.push_back(acBus);
      edgeTo.push_back(dcBus);
    }
  }

  const QString sourceBus =
      configuration.value(QStringLiteral("sourceBus")).toString();
  if (sourceBus.isEmpty() || !busSet.contains(sourceBus))
    return false;
  QSet<QString> connected;
  QStringList pending{sourceBus};
  while (!pending.isEmpty()) {
    const QString current = pending.takeLast();
    if (connected.contains(current))
      continue;
    connected.insert(current);
    for (qsizetype i = 0; i < edgeFrom.size(); ++i) {
      if (edgeFrom.at(i) == current && !connected.contains(edgeTo.at(i)))
        pending.push_back(edgeTo.at(i));
      if (edgeTo.at(i) == current && !connected.contains(edgeFrom.at(i)))
        pending.push_back(edgeFrom.at(i));
    }
  }
  for (const QString &bus : buses)
    if (!connected.contains(bus))
      return false;

  for (const QVariant &entry :
       configuration.value(QStringLiteral("loads")).toList()) {
    const QString bus = entry.toMap().value(QStringLiteral("bus")).toString();
    if (bus.isEmpty() || !connected.contains(bus))
      return false;
  }
  return true;
}

} // namespace

bool isRunnableTopology(const QString &templateId,
                        const QVariantMap &configuration,
                        bool genericCxxExample) {
  if (templateId == QStringLiteral("cpp-readonly"))
    return false;
  if (genericCxxExample)
    return true;
  if (templateId == QStringLiteral("emt3-canvas"))
    return !configuration.value(QStringLiteral("buses")).toList().isEmpty() &&
           !configuration.value(QStringLiteral("emt3Components"))
                .toList()
                .isEmpty();
  if (templateId == QStringLiteral("ieee39") ||
      templateId == QStringLiteral("ieee118") ||
      templateId == QStringLiteral("cim-import"))
    return true;
  if (templateId == QStringLiteral("hvdc-transmission"))
    return isRunnableHvdcTopology(configuration);

  const bool ieee9 = templateId == QStringLiteral("ieee9-pf");
  const QVariantList loads =
      configuration
          .value(ieee9 ? QStringLiteral("extraLoads") : QStringLiteral("loads"))
          .toList();
  const QVariantList lines =
      configuration
          .value(ieee9 ? QStringLiteral("extraLines") : QStringLiteral("lines"))
          .toList();
  const QVariantList transformers =
      ieee9 ? configuration.value(QStringLiteral("extraTransformers")).toList()
            : QVariantList{};
  for (const QVariant &entry : loads)
    if (entry.toMap().value(QStringLiteral("bus")).toString().isEmpty())
      return false;
  for (const QVariant &entry : lines) {
    const QVariantMap line = entry.toMap();
    if (line.value(QStringLiteral("from")).toString().isEmpty() ||
        line.value(QStringLiteral("to")).toString().isEmpty())
      return false;
  }
  for (const QVariant &entry : transformers) {
    const QVariantMap transformer = entry.toMap();
    if (transformer.value(QStringLiteral("from")).toString().isEmpty() ||
        transformer.value(QStringLiteral("to")).toString().isEmpty())
      return false;
  }

  QStringList buses;
  QStringList edgeFrom;
  QStringList edgeTo;
  if (ieee9) {
    for (const QVariant &entry :
         configuration.value(QStringLiteral("layoutBuses")).toList())
      buses.push_back(entry.toMap().value(QStringLiteral("id")).toString());
    edgeFrom = {
        QStringLiteral("BUS5"), QStringLiteral("BUS6"), QStringLiteral("BUS7"),
        QStringLiteral("BUS9"), QStringLiteral("BUS7"), QStringLiteral("BUS8"),
        QStringLiteral("BUS1"), QStringLiteral("BUS2"), QStringLiteral("BUS3")};
    edgeTo = {
        QStringLiteral("BUS4"), QStringLiteral("BUS4"), QStringLiteral("BUS5"),
        QStringLiteral("BUS6"), QStringLiteral("BUS8"), QStringLiteral("BUS9"),
        QStringLiteral("BUS4"), QStringLiteral("BUS7"), QStringLiteral("BUS9")};
    for (const QVariant &entry : lines + transformers) {
      const QVariantMap branch = entry.toMap();
      edgeFrom.push_back(branch.value(QStringLiteral("from")).toString());
      edgeTo.push_back(branch.value(QStringLiteral("to")).toString());
    }
  } else {
    for (const QVariant &entry :
         configuration.value(QStringLiteral("buses")).toList())
      buses.push_back(entry.toMap().value(QStringLiteral("id")).toString());
    for (const QVariant &entry : lines) {
      const QVariantMap branch = entry.toMap();
      edgeFrom.push_back(branch.value(QStringLiteral("from")).toString());
      edgeTo.push_back(branch.value(QStringLiteral("to")).toString());
    }
  }

  QSet<QString> connected;
  QStringList pending{
      ieee9 ? QStringLiteral("BUS1")
            : configuration.value(QStringLiteral("sourceBus")).toString()};
  while (!pending.isEmpty()) {
    const QString current = pending.takeLast();
    if (connected.contains(current))
      continue;
    connected.insert(current);
    for (qsizetype i = 0; i < edgeFrom.size(); ++i) {
      if (edgeFrom.at(i) == current && !connected.contains(edgeTo.at(i)))
        pending.push_back(edgeTo.at(i));
      if (edgeTo.at(i) == current && !connected.contains(edgeFrom.at(i)))
        pending.push_back(edgeFrom.at(i));
    }
  }
  for (const QString &bus : buses)
    if (!connected.contains(bus))
      return false;
  return true;
}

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
  const QString sourceModel = componentModelForDomain(spec.sourceKind, domain);
  const QString theveninModel =
      domain == QStringLiteral("EMT")
          ? QStringLiteral("EMT::Ph3::SSN::TheveninSource")
          : QStringLiteral("DP::Ph3::SSN::TheveninSource");
  if (sourceModel == theveninModel) {
    require(spec.sourceKind, "network source", spec.sourceId);
  } else {
    const auto referenceGenerator =
        std::find_if(spec.generators.cbegin(), spec.generators.cend(),
                     [&spec](const GeneratorSpec &generator) {
                       return generator.id == spec.sourceId &&
                              generator.bus == spec.sourceBus &&
                              generator.modelKind == spec.sourceKind;
                     });
    if (referenceGenerator == spec.generators.cend() ||
        !componentModelSupportsThreePhaseSsn(spec.sourceKind, domain))
      throw std::invalid_argument(
          ("The selected " + domain.toStdString() +
           " source is not a registered SSN grid source or voltage-forming "
           "generator. Dynamic runs use SSN components only.")
              .c_str());
  }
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
                   SimulationEventSupport::supportsConverterPowerSetpoint(
                       item.modelKind, QStringLiteral("EMT"));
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
      const auto controlledCurrentSource =
          std::find_if(spec.currentSources.cbegin(), spec.currentSources.cend(),
                       [&event](const CurrentSourceSpec &item) {
                         return item.id == event.target && item.controlled;
                       });
      if (event.type == QStringLiteral("setpoint") &&
          controlledCurrentSource != spec.currentSources.cend() &&
          (event.parameter == QStringLiteral("activePowerW") ||
           event.parameter == QStringLiteral("reactivePowerVar")))
        continue;
      throw std::invalid_argument(
          "This EMT event is not supported by the registered SSN models. "
          "Use a switch event or active/reactive power setpoints on a "
          "supported converter or controlled current source, or a "
          "mechanical-power setpoint on an SSN synchronous generator.");
    }
  }
}

void validateRunEvents(const CaseSpec &spec, const QString &mode) {
  // PF solves the pre-event steady-state operating point. Events have no time
  // axis here, so leave them stored for DP/EMT without blocking a PF run.
  if (mode == QStringLiteral("PF"))
    return;
  if (mode == QStringLiteral("SP") && !spec.events.empty())
    throw std::invalid_argument(
        "Scheduled events are not supported in the single-phase steady-state "
        "SP domain.");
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
