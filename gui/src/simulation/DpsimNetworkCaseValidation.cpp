// SPDX-License-Identifier: MPL-2.0

#include "DpsimNetworkCaseSpec.h"

#include "ComponentModelRegistry.h"
#include "DpsimCanvasCaseSupport.h"
#include "SimulationEventSupport.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <stdexcept>

namespace GuiNetworkCase {

void validate(CaseSpec &spec) {
  // Keep the accepted size above the supplied ENTSO-E RealGrid case while
  // retaining a finite safety ceiling for GUI-originated imports. The native
  // PF/DP/EMT backends assemble sparse systems; these bounds reject malformed
  // or unbounded projects without excluding real-world CIM networks.
  constexpr std::size_t maximumBuses = 10000;
  constexpr std::size_t maximumBranches = 30000;
  constexpr std::size_t maximumDevices = 30000;
  const std::size_t branchCount =
      spec.lines.size() + spec.transformers.size() + spec.resistors.size();
  const std::size_t equipmentCount =
      spec.loads.size() + spec.currentSources.size() + spec.generators.size() +
      spec.switches.size() + spec.passives.size() + spec.shunts.size();
  if (spec.buses.size() < 2 || spec.buses.size() > maximumBuses ||
      branchCount == 0 || branchCount > maximumBranches ||
      equipmentCount > maximumDevices ||
      spec.loads.size() + spec.currentSources.size() + spec.generators.size() >
          maximumDevices)
    throw std::invalid_argument(
        "A runnable case exceeds the GUI's safe limit of 10000 buses or 30000 "
        "branches/devices; it also needs at least one connected branch.");
  if (!std::isfinite(spec.voltage) || spec.voltage <= 0 || spec.voltage > 1e6 ||
      !std::isfinite(spec.sourceResistance) || spec.sourceResistance <= 0 ||
      !std::isfinite(spec.frequency) || spec.frequency <= 0 ||
      !std::isfinite(spec.duration) || spec.duration <= 0 ||
      !std::isfinite(spec.timeStep) || spec.timeStep < 0 ||
      !std::isfinite(spec.activePower) || spec.activePower < 0 ||
      spec.activePower > 1e9 || !std::isfinite(spec.reactivePower) ||
      spec.reactivePower < 0 || spec.reactivePower > 1e9 ||
      !std::isfinite(spec.resistance) || spec.resistance <= 0 ||
      spec.resistance > 1000)
    throw std::invalid_argument(
        "Electrical parameters are outside the supported range.");

  std::map<QString, std::size_t> busIndex;
  for (std::size_t i = 0; i < spec.buses.size(); ++i) {
    const auto &bus = spec.buses[i];
    if (bus.id.isEmpty() || bus.name.isEmpty() || busIndex.count(bus.id))
      throw std::invalid_argument(
          "Bus identifiers and names must be non-empty and unique.");
    busIndex[bus.id] = i;
  }
  const QString pfSourceModel =
      componentModelForDomain(spec.sourceKind, QStringLiteral("PF"));
  const bool registeredNetworkSource =
      pfSourceModel == QStringLiteral("SP::Ph1::NetworkInjection");
  const bool registeredGeneratorSource =
      pfSourceModel == QStringLiteral("SP::Ph1::SynchronGenerator") &&
      std::any_of(spec.generators.cbegin(), spec.generators.cend(),
                  [&spec](const GeneratorSpec &generator) {
                    return generator.id == spec.sourceId &&
                           generator.bus == spec.sourceBus &&
                           generator.modelKind == spec.sourceKind;
                  });
  if (!busIndex.count(spec.sourceBus) || spec.sourceId.isEmpty() ||
      (!registeredNetworkSource && !registeredGeneratorSource))
    throw std::invalid_argument(
        "Connect a registered network source or voltage-forming generator to "
        "an existing slack bus.");
  if (spec.plotBus.isEmpty() || !busIndex.count(spec.plotBus))
    spec.plotBus = spec.buses.back().id;
  if (spec.plotLine.isEmpty() && !spec.lines.empty())
    spec.plotLine = spec.lines.front().id;
  std::set<QString> componentIds;
  std::vector<std::vector<std::size_t>> graph(spec.buses.size());
  for (const auto &line : spec.lines) {
    if (line.id.isEmpty() || componentIds.count(line.id) ||
        !busIndex.count(line.from) || !busIndex.count(line.to) ||
        line.from == line.to || !std::isfinite(line.resistance) ||
        line.resistance <= 0 || line.resistance > 1000 ||
        !std::isfinite(line.inductance) || line.inductance < 0 ||
        line.inductance > 1000 || !std::isfinite(line.capacitance) ||
        line.capacitance < 0 || line.capacitance > 1 ||
        !std::isfinite(line.conductance) || line.conductance < 0 ||
        line.conductance > 1e3)
      throw std::invalid_argument("Every line must have a unique ID and "
                                  "connect two different existing buses.");
    if (line.modelKind == QStringLiteral("ssn-rlc") && line.capacitance <= 0.0)
      throw std::invalid_argument(
          "A Series RLC component needs positive finite series capacitance.");
    componentIds.insert(line.id);
    const auto from = busIndex.at(line.from), to = busIndex.at(line.to);
    graph[from].push_back(to);
    graph[to].push_back(from);
  }
  for (const auto &transformer : spec.transformers) {
    if (transformer.id.isEmpty() || componentIds.count(transformer.id) ||
        !busIndex.count(transformer.from) || !busIndex.count(transformer.to) ||
        transformer.from == transformer.to ||
        !std::isfinite(transformer.primaryVoltage) ||
        transformer.primaryVoltage <= 0 ||
        !std::isfinite(transformer.secondaryVoltage) ||
        transformer.secondaryVoltage <= 0 ||
        !std::isfinite(transformer.ratedPower) || transformer.ratedPower <= 0 ||
        !std::isfinite(transformer.ratio) || transformer.ratio <= 0 ||
        !std::isfinite(transformer.phase) ||
        !std::isfinite(transformer.resistance) || transformer.resistance < 0 ||
        // CIM short-circuit data can encode a signed series reactance. Keep
        // its sign when constructing PF/DP/EMT equivalents instead of
        // rejecting the whole imported model; the zero-impedance check below
        // still rejects a transformer with no series behavior at all.
        !std::isfinite(transformer.inductance) ||
        (transformer.resistance == 0 && transformer.inductance == 0) ||
        !std::isfinite(transformer.noLoadCurrent) ||
        !std::isfinite(transformer.noLoadLoss) || transformer.noLoadLoss <= 0 ||
        transformer.noLoadCurrent <= transformer.noLoadLoss)
      throw std::invalid_argument(
          QStringLiteral("Transformer '%1' is invalid (from='%2', to='%3', "
                         "primary=%4 V, secondary=%5 V, rating=%6 VA, "
                         "ratio=%7, R=%8 ohm, L=%9 H, magnetizing current=%10, "
                         "loss=%11). Check its CIM PowerTransformerEnd data "
                         "and bus connections.")
              .arg(transformer.id, transformer.from, transformer.to)
              .arg(transformer.primaryVoltage)
              .arg(transformer.secondaryVoltage)
              .arg(transformer.ratedPower)
              .arg(transformer.ratio)
              .arg(transformer.resistance)
              .arg(transformer.inductance)
              .arg(transformer.noLoadCurrent)
              .arg(transformer.noLoadLoss)
              .toStdString());
    componentIds.insert(transformer.id);
    const auto from = busIndex.at(transformer.from),
               to = busIndex.at(transformer.to);
    auto assignVoltage = [&](std::size_t index, Real value) {
      auto &nominal = spec.buses[index].nominalVoltage;
      if (nominal > 0 &&
          std::abs(nominal - value) > std::max(1e-6, value * 1e-6))
        throw std::invalid_argument(
            QStringLiteral("Transformer '%1' specifies %2 V at bus '%3', "
                           "but that bus is configured for %4 V. Check "
                           "CIM transformer winding-to-terminal mappings.")
                .arg(transformer.id)
                .arg(value)
                .arg(spec.buses[index].id)
                .arg(nominal)
                .toStdString());
      nominal = value;
    };
    assignVoltage(from, transformer.primaryVoltage);
    assignVoltage(to, transformer.secondaryVoltage);
    graph[from].push_back(to);
    graph[to].push_back(from);
  }
  for (const auto &resistor : spec.resistors) {
    const bool fromBus =
        !resistor.from.isEmpty() && busIndex.count(resistor.from);
    const bool toBus = !resistor.to.isEmpty() && busIndex.count(resistor.to);
    if (resistor.id.isEmpty() || componentIds.count(resistor.id) ||
        (!resistor.from.isEmpty() && !fromBus) ||
        (!resistor.to.isEmpty() && !toBus) || (!fromBus && !toBus) ||
        (fromBus && toBus && resistor.from == resistor.to) ||
        !std::isfinite(resistor.resistance) || resistor.resistance <= 0 ||
        resistor.resistance > 1e9)
      throw std::invalid_argument(
          "Every resistor must connect at least one existing bus, have "
          "distinct bus terminals, and use positive finite resistance.");
    componentIds.insert(resistor.id);
    if (fromBus && toBus) {
      const auto from = busIndex.at(resistor.from),
                 to = busIndex.at(resistor.to);
      graph[from].push_back(to);
      graph[to].push_back(from);
    }
  }
  for (const auto &passive : spec.passives) {
    const bool capacitor = passive.kind == QStringLiteral("capacitor") ||
                           passive.kind == QStringLiteral("ssn-capacitor");
    const bool inductor =
        passive.kind == QStringLiteral("inductor") ||
        passive.kind == QStringLiteral("ssn-inductor") ||
        passive.kind == QStringLiteral("piecewise-linear-inductor");
    if (passive.id.isEmpty() || componentIds.count(passive.id) ||
        !busIndex.count(passive.bus) || (!capacitor && !inductor) ||
        !std::isfinite(passive.value) || passive.value <= 0 ||
        passive.value > 1e6)
      throw std::invalid_argument(
          "Every capacitor or inductor needs a unique ID, an existing bus "
          "connection, and a positive finite value.");
    if (passive.kind == QStringLiteral("piecewise-linear-inductor")) {
      const QVariantMap &p = passive.modelParameters;
      const Real inductance =
          p.value(QStringLiteral("inductanceH"), passive.value).toDouble();
      const Real knee =
          p.value(QStringLiteral("kneeCurrentA"), 100.0).toDouble();
      const Real saturation =
          p.value(QStringLiteral("saturationCurrentA"), 200.0).toDouble();
      const Real saturatedInductance =
          p.value(QStringLiteral("saturationInductanceH"), 0.001).toDouble();
      if (!std::isfinite(inductance) || inductance <= 0.0 ||
          !std::isfinite(knee) || knee <= 0.0 || !std::isfinite(saturation) ||
          saturation <= knee || !std::isfinite(saturatedInductance) ||
          saturatedInductance <= 0.0 || saturatedInductance > inductance)
        throw std::invalid_argument(
            "Every piecewise-linear inductor needs valid unsaturated and "
            "saturated values with saturation current above its knee.");
    }
    componentIds.insert(passive.id);
  }
  for (const auto &shunt : spec.shunts) {
    if (shunt.id.isEmpty() || componentIds.count(shunt.id) ||
        !busIndex.count(shunt.bus) || !std::isfinite(shunt.conductance) ||
        !std::isfinite(shunt.susceptance))
      throw std::invalid_argument(
          QStringLiteral("Shunt '%1' is invalid (bus='%2', G=%3 S, B=%4 S, "
                         "duplicate ID=%5, existing bus=%6).")
              .arg(shunt.id, shunt.bus)
              .arg(shunt.conductance)
              .arg(shunt.susceptance)
              .arg(componentIds.count(shunt.id) ? QStringLiteral("yes")
                                                : QStringLiteral("no"))
              .arg(busIndex.count(shunt.bus) ? QStringLiteral("yes")
                                             : QStringLiteral("no"))
              .toStdString());
    componentIds.insert(shunt.id);
  }
  for (const auto &sw : spec.switches) {
    const bool fromGround = sw.from.isEmpty();
    const bool toGround = sw.to.isEmpty();
    if (sw.id.isEmpty() || componentIds.count(sw.id) ||
        (fromGround && toGround) || (!fromGround && !busIndex.count(sw.from)) ||
        (!toGround && !busIndex.count(sw.to)) ||
        (!fromGround && !toGround && sw.from == sw.to) ||
        !std::isfinite(sw.openResistance) || sw.openResistance <= 0 ||
        !std::isfinite(sw.closedResistance) || sw.closedResistance <= 0)
      throw std::invalid_argument(
          "Every switch needs a unique ID, two different buses or one bus "
          "connected to ground, and positive finite open/closed resistances.");
    componentIds.insert(sw.id);
    if (sw.closed && !fromGround && !toGround) {
      const auto from = busIndex.at(sw.from), to = busIndex.at(sw.to);
      graph[from].push_back(to);
      graph[to].push_back(from);
    }
  }
  std::set<QString> dcBusIds;
  for (const auto &bus : spec.dcBuses) {
    if (bus.id.isEmpty() || !dcBusIds.insert(bus.id).second ||
        !std::isfinite(bus.initialVoltage) || bus.initialVoltage < 0.0)
      throw std::invalid_argument(
          "Every imported DC bus needs a unique ID and a finite nonnegative "
          "initial voltage.");
  }
  std::set<QString> dcEquipmentIds;
  for (const auto &line : spec.dcLines) {
    if (line.id.isEmpty() || !dcEquipmentIds.insert(line.id).second ||
        !dcBusIds.count(line.from) || !dcBusIds.count(line.to) ||
        line.from == line.to || !std::isfinite(line.resistance) ||
        line.resistance <= 0.0 || !std::isfinite(line.inductance) ||
        line.inductance < 0.0 || !std::isfinite(line.capacitance) ||
        line.capacitance < 0.0 || !std::isfinite(line.conductance) ||
        line.conductance < 0.0 || !std::isfinite(line.initialCurrent))
      throw std::invalid_argument(
          "Every imported DC line needs unique identity, two distinct DC bus "
          "terminals, positive finite resistance, and finite nonnegative "
          "cable L/C/G values.");
  }
  for (const auto &converter : spec.hvdcConverters) {
    if (converter.id.isEmpty() || !dcEquipmentIds.insert(converter.id).second ||
        converter.acBus.isEmpty() || !dcBusIds.count(converter.positiveDcBus) ||
        !dcBusIds.count(converter.negativeDcBus) ||
        converter.positiveDcBus == converter.negativeDcBus ||
        !std::isfinite(converter.ratedPower) || converter.ratedPower < 0.0 ||
        !std::isfinite(converter.ratedDcVoltage) ||
        converter.ratedDcVoltage < 0.0 ||
        !std::isfinite(converter.activePower) ||
        !std::isfinite(converter.reactivePower))
      throw std::invalid_argument(
          QStringLiteral("Imported HVDC converter '%1' has invalid terminal "
                         "mapping (AC bus '%2', positive DC bus '%3', "
                         "negative DC bus '%4').")
              .arg(converter.id, converter.acBus, converter.positiveDcBus,
                   converter.negativeDcBus)
              .toStdString());
  }
  const Real slackBaseVoltage =
      spec.buses[busIndex.at(spec.sourceBus)].nominalVoltage;
  if (slackBaseVoltage > 0 && (spec.voltage / slackBaseVoltage < 0.5 ||
                               spec.voltage / slackBaseVoltage > 1.5))
    throw std::invalid_argument(
        "Slack source voltage is outside 0.5–1.5 per unit of its bus base.");
  for (auto &bus : spec.buses) {
    if (bus.nominalVoltage <= 0)
      bus.nominalVoltage = spec.voltage;
    if (!std::isfinite(bus.nominalVoltage) || bus.nominalVoltage <= 0)
      throw std::invalid_argument(
          "Every bus needs a positive finite nominal voltage.");
  }
  for (const auto &line : spec.lines) {
    const Real fromVoltage = spec.buses[busIndex.at(line.from)].nominalVoltage;
    const Real toVoltage = spec.buses[busIndex.at(line.to)].nominalVoltage;
    // CGMES boundary tie lines can connect adjacent systems with slightly
    // different nominal labels (for example 220 kV and 225 kV).  The line
    // model uses the from-side base voltage, so permit that small interface
    // mismatch while still rejecting genuine transformer-level differences.
    if (std::abs(fromVoltage - toVoltage) >
        std::max(1e-6, std::max(fromVoltage, toVoltage) * 0.05))
      throw std::invalid_argument(
          "A PiLine cannot connect buses with different nominal voltage "
          "levels; use a transformer between them.");
  }
  for (const auto &resistor : spec.resistors) {
    if (resistor.from.isEmpty() || resistor.to.isEmpty())
      continue;
    const Real fromVoltage =
        spec.buses[busIndex.at(resistor.from)].nominalVoltage;
    const Real toVoltage = spec.buses[busIndex.at(resistor.to)].nominalVoltage;
    if (std::abs(fromVoltage - toVoltage) > std::max(1e-6, fromVoltage * 1e-6))
      throw std::invalid_argument(
          "A bus-to-bus resistor cannot connect different nominal voltage "
          "levels; use a transformer between them.");
  }
  for (const auto &sw : spec.switches) {
    if (sw.from.isEmpty() || sw.to.isEmpty())
      continue;
    const Real fromVoltage = spec.buses[busIndex.at(sw.from)].nominalVoltage;
    const Real toVoltage = spec.buses[busIndex.at(sw.to)].nominalVoltage;
    if (std::abs(fromVoltage - toVoltage) > std::max(1e-6, fromVoltage * 1e-6))
      throw std::invalid_argument(
          "A switch cannot connect buses with different nominal voltage "
          "levels; use a transformer between them.");
  }
  if (spec.lines.empty()) {
    // Transformer-only and resistor-only cases are valid. They have no PiLine
    // to use for the optional single-line current plot.
    spec.plotLine.clear();
  } else if (std::none_of(spec.lines.begin(), spec.lines.end(),
                          [&](const LineSpec &line) {
                            return line.id == spec.plotLine;
                          })) {
    spec.plotLine = spec.lines.front().id;
  }
  for (const auto &load : spec.loads) {
    if (load.id.isEmpty() || componentIds.count(load.id) ||
        !busIndex.count(load.bus) || !std::isfinite(load.activePower) ||
        std::abs(load.activePower) > 1e10 ||
        !std::isfinite(load.reactivePower) ||
        std::abs(load.reactivePower) > 1e10)
      throw std::invalid_argument(
          QStringLiteral("Load/injection '%1' needs a unique ID, an existing "
                         "bus, and finite P/Q within range.")
              .arg(load.id)
              .toStdString());
    componentIds.insert(load.id);
  }
  for (const auto &currentSource : spec.currentSources) {
    if (currentSource.id.isEmpty() || componentIds.count(currentSource.id) ||
        !busIndex.count(currentSource.bus) ||
        !std::isfinite(currentSource.activePower) ||
        currentSource.activePower < 0 || currentSource.activePower > 1e9 ||
        !std::isfinite(currentSource.reactivePower) ||
        std::abs(currentSource.reactivePower) > 1e9)
      throw std::invalid_argument(
          "Every current source needs a unique ID, an existing bus, and finite "
          "P/Q values within range.");
    componentIds.insert(currentSource.id);
  }
  for (const auto &generator : spec.generators) {
    const QString defaultRole =
        (generator.modelKind == QStringLiteral("ssn-mmc") ||
         generator.modelKind.startsWith(QStringLiteral("ssn-gfl")) ||
         generator.modelKind == QStringLiteral("gfl") ||
         generator.modelKind == QStringLiteral("gfl-inverter"))
            ? QStringLiteral("PQ")
            : QStringLiteral("PV");
    const bool pqGenerator =
        generator.modelParameters
            .value(QStringLiteral("powerFlowRole"), defaultRole)
            .toString() == QStringLiteral("PQ");
    const bool activePowerValid =
        pqGenerator ? std::abs(generator.activePower) <= generator.ratedPower
                    : generator.activePower >= 0.0 &&
                          generator.activePower <= generator.ratedPower;
    if (generator.id.isEmpty() || componentIds.count(generator.id) ||
        !busIndex.count(generator.bus) ||
        !std::isfinite(generator.ratedPower) || generator.ratedPower <= 0 ||
        !std::isfinite(generator.activePower) || !activePowerValid ||
        !std::isfinite(generator.reactivePower) ||
        std::abs(generator.reactivePower) > 1e9 ||
        !std::isfinite(generator.voltage) || generator.voltage <= 0)
      throw std::invalid_argument(
          QStringLiteral("%1 generator '%2' is invalid (bus='%3', bus exists="
                         "%4, duplicate ID=%5, rating=%6 VA, active=%7 W, "
                         "reactive=%8 var, voltage=%9 V). Check its CIM "
                         "machine rating, setpoints, and terminal mapping.")
              .arg(pqGenerator ? QStringLiteral("PQ") : QStringLiteral("PV"),
                   generator.id, generator.bus)
              .arg(busIndex.count(generator.bus) > 0)
              .arg(componentIds.count(generator.id) > 0)
              .arg(generator.ratedPower)
              .arg(generator.activePower)
              .arg(generator.reactivePower)
              .arg(generator.voltage)
              .toStdString());
    const bool isSelectedReferenceGenerator =
        generator.id == spec.sourceId &&
        generator.modelKind == spec.sourceKind &&
        spec.sourceKind != QStringLiteral("network-injection");
    if (generator.bus == spec.sourceBus && !isSelectedReferenceGenerator)
      throw std::invalid_argument(
          "A PV generator cannot share the slack source bus.");
    componentIds.insert(generator.id);
  }
  for (const auto &event : spec.events) {
    if (!std::isfinite(event.time) || event.time <= 0.0 ||
        event.time >= spec.duration)
      throw std::invalid_argument(
          QStringLiteral("Event '%1' must occur after 0 and before the %2 s "
                         "simulation ends.")
              .arg(event.target)
              .arg(spec.duration)
              .toStdString());
    if (event.type == QStringLiteral("load-step") ||
        event.type == QStringLiteral("setpoint")) {
      const bool loadExists = std::any_of(
          spec.loads.begin(), spec.loads.end(),
          [&event](const LoadSpec &load) { return load.id == event.target; });
      const auto targetLoad = std::find_if(
          spec.loads.cbegin(), spec.loads.cend(),
          [&event](const LoadSpec &load) { return load.id == event.target; });
      if (targetLoad != spec.loads.cend() && !targetLoad->modelKind.isEmpty() &&
          targetLoad->modelKind != QStringLiteral("pq-load") &&
          targetLoad->modelKind != QStringLiteral("rx-load") &&
          targetLoad->modelKind != QStringLiteral("ssn-impedance-load"))
        throw std::invalid_argument(
            "Load setpoint events require a variable SSN impedance load or a "
            "legacy load with a registered SSN mapping.");
      const bool loadParameter =
          event.parameter == QStringLiteral("activePowerW") ||
          event.parameter == QStringLiteral("reactivePowerVar");
      const auto generator = std::find_if(
          spec.generators.cbegin(), spec.generators.cend(),
          [&event](const GeneratorSpec &entry) {
            return entry.id == event.target &&
                   SimulationEventSupport::supportsConverterPowerSetpoint(
                       entry.modelKind, QStringLiteral("DP"));
          });
      const bool converterParameter =
          event.type == QStringLiteral("setpoint") &&
          (event.parameter == QStringLiteral("activePowerW") ||
           event.parameter == QStringLiteral("reactivePowerVar"));
      const bool validConverterEvent =
          generator != spec.generators.cend() && converterParameter &&
          std::isfinite(event.value) &&
          (generator->ratedPower <= 0.0 ||
           std::abs(event.value) <= generator->ratedPower);
      const auto synchronousGenerator = std::find_if(
          spec.generators.cbegin(), spec.generators.cend(),
          [&event](const GeneratorSpec &entry) {
            return entry.id == event.target &&
                   SimulationEventSupport::supportsMechanicalPowerSetpoint(
                       entry.modelKind, QStringLiteral("DP"));
          });
      const bool validMechanicalPowerEvent =
          event.type == QStringLiteral("setpoint") &&
          event.parameter == QStringLiteral("activePowerW") &&
          synchronousGenerator != spec.generators.cend() &&
          std::isfinite(event.value) && event.value >= 0.0 &&
          event.value <= synchronousGenerator->ratedPower;
      const auto currentSource =
          std::find_if(spec.currentSources.cbegin(), spec.currentSources.cend(),
                       [&event](const CurrentSourceSpec &entry) {
                         return entry.id == event.target && entry.controlled;
                       });
      const bool validControlledCurrentSourceEvent =
          event.type == QStringLiteral("setpoint") &&
          (event.parameter == QStringLiteral("activePowerW") ||
           event.parameter == QStringLiteral("reactivePowerVar")) &&
          currentSource != spec.currentSources.cend() &&
          std::isfinite(event.value) &&
          (event.parameter != QStringLiteral("activePowerW") ||
           std::abs(event.value) <= 1e9) &&
          (event.parameter != QStringLiteral("reactivePowerVar") ||
           std::abs(event.value) <= 1e9);
      const bool validTheveninVoltageEvent =
          event.type == QStringLiteral("setpoint") &&
          event.target == spec.sourceId &&
          (spec.sourceKind == QStringLiteral("network-injection") ||
           spec.sourceKind == QStringLiteral("voltage-source")) &&
          event.parameter == QStringLiteral("voltageV") &&
          std::isfinite(event.value) && event.value > 0.0 && event.value <= 1e9;
      if ((!loadExists || !loadParameter || !std::isfinite(event.value) ||
           (event.parameter == QStringLiteral("activePowerW") &&
            event.value < 0.0)) &&
          !validConverterEvent && !validMechanicalPowerEvent &&
          !validControlledCurrentSourceEvent && !validTheveninVoltageEvent)
        throw std::invalid_argument(
            QStringLiteral("Setpoint event '%1' needs an existing load, "
                           "supported SSN converter, synchronous generator, "
                           "controlled current source, or network Thevenin "
                           "source target, a supported field, and a finite "
                           "setpoint within its valid range.")
                .arg(event.target)
                .toStdString());
    } else if (event.type == QStringLiteral("switch")) {
      const bool switchExists = std::any_of(
          spec.switches.begin(), spec.switches.end(),
          [&event](const SwitchSpec &sw) { return sw.id == event.target; });
      if (!switchExists || event.parameter != QStringLiteral("closed"))
        throw std::invalid_argument(
            QStringLiteral("Switch event '%1' needs an existing switch target.")
                .arg(event.target)
                .toStdString());
    } else {
      throw std::invalid_argument("Unknown scheduled event type.");
    }
  }
  std::vector<bool> visited(spec.buses.size(), false);
  std::vector<std::size_t> stack{busIndex.at(spec.sourceBus)};
  for (const auto &generator : spec.generators) {
    if (DpsimCanvasCaseSupport::powerFlowRoleForModel(
            generator.modelKind, generator.modelParameters) !=
        QStringLiteral("Slack"))
      continue;
    const auto bus = busIndex.find(generator.bus);
    if (bus != busIndex.end())
      stack.push_back(bus->second);
  }
  while (!stack.empty()) {
    const auto i = stack.back();
    stack.pop_back();
    if (visited[i])
      continue;
    visited[i] = true;
    for (auto j : graph[i])
      if (!visited[j])
        stack.push_back(j);
  }
  if (std::find(visited.begin(), visited.end(), false) != visited.end())
    throw std::invalid_argument(
        "Every bus must be connected to the slack source by a line.");
}

} // namespace GuiNetworkCase
