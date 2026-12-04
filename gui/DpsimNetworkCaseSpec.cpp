// SPDX-License-Identifier: MPL-2.0

#include "DpsimNetworkCaseSpec.h"

#include "SimulationEventSupport.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <stdexcept>

namespace GuiNetworkCase {
namespace {
QString configuredDisplayName(const QVariantMap &component) {
  const QString displayName =
      component.value(QStringLiteral("displayName")).toString().trimmed();
  return displayName.isEmpty()
             ? component.value(QStringLiteral("name")).toString().trimmed()
             : displayName;
}

} // namespace

std::size_t busIndex(const CaseSpec &spec, const QString &id) {
  for (std::size_t i = 0; i < spec.buses.size(); ++i)
    if (spec.buses[i].id == id)
      return i;
  throw std::logic_error("Validated case contains an unknown bus ID.");
}

Real nominalVoltageForBus(const CaseSpec &spec, const QString &id) {
  return spec.buses[busIndex(spec, id)].nominalVoltage;
}

CaseSpec parse(const QVariantMap &config) {
  CaseSpec spec;
  const QVariantMap loggingOptions =
      config.value(QStringLiteral("guiLoggingOptions")).toMap();
  spec.logBusVoltages =
      loggingOptions.value(QStringLiteral("busVoltages"), true).toBool();
  spec.logComponentCurrents =
      loggingOptions.value(QStringLiteral("componentCurrents"), true).toBool();
  spec.logPower = loggingOptions.value(QStringLiteral("power"), true).toBool();
  spec.logDeviceState =
      loggingOptions.value(QStringLiteral("deviceState"), true).toBool();
  spec.logControllerStates =
      loggingOptions.value(QStringLiteral("controllerStates"), false).toBool();
  spec.logVoltageRms =
      loggingOptions.value(QStringLiteral("voltageRms"), true).toBool();
  spec.logVoltagePhases =
      loggingOptions.value(QStringLiteral("voltagePhases"), true).toBool();
  spec.logCurrentRms =
      loggingOptions.value(QStringLiteral("currentRms"), false).toBool();
  spec.logCurrentPhases =
      loggingOptions.value(QStringLiteral("currentPhases"), true).toBool();
  spec.voltage =
      config.value(QStringLiteral("sourceVoltageKv"), 20.0).toDouble() * 1000.0;
  spec.activePower =
      config.value(QStringLiteral("loadActiveKw"), 100.0).toDouble() * 1000.0;
  spec.reactivePower =
      config.value(QStringLiteral("loadReactiveKvar"), 50.0).toDouble() *
      1000.0;
  spec.resistance =
      config.value(QStringLiteral("lineResistance"), 0.05).toDouble();
  spec.frequency =
      config.value(QStringLiteral("frequencyHz"), kFrequency).toDouble();
  spec.timeStep =
      config.value(QStringLiteral("timeStepSeconds"), 0.0).toDouble();
  spec.duration =
      config.value(QStringLiteral("simulationTimeSeconds"), kDuration)
          .toDouble();
  spec.sourceBus =
      config.value(QStringLiteral("sourceBus"), QStringLiteral("bus1"))
          .toString();
  spec.sourceId =
      config.value(QStringLiteral("sourceId"), QStringLiteral("Slack"))
          .toString();
  spec.sourceName =
      configuredDisplayName(config.value(QStringLiteral("source")).toMap());
  if (spec.sourceName.isEmpty())
    spec.sourceName = config.value(QStringLiteral("sourceName")).toString();
  spec.sourceKind = config
                        .value(QStringLiteral("sourceKind"),
                               QStringLiteral("network-injection"))
                        .toString();
  spec.sourceResistance =
      config.value(QStringLiteral("sourceResistanceOhm"), 0.001).toDouble();
  spec.plotBus = config.value(QStringLiteral("plotBus"), QString{}).toString();
  spec.plotLine =
      config.value(QStringLiteral("plotLine"), QString{}).toString();

  const QVariantList inputBuses =
      config.value(QStringLiteral("buses")).toList();
  if (inputBuses.isEmpty()) {
    const int busCount =
        std::clamp(config.value(QStringLiteral("busCount"), 2).toInt(), 2, 20);
    for (int i = 0; i < busCount; ++i) {
      BusSpec bus;
      bus.id = QStringLiteral("bus%1").arg(i + 1);
      bus.name = QStringLiteral("Bus %1").arg(i + 1);
      bus.x = busCount == 1 ? 0.5 : 0.15 + 0.7 * i / (busCount - 1);
      bus.y = 0.5;
      spec.buses.push_back(bus);
    }
    for (int i = 1; i < busCount; ++i)
      spec.lines.push_back({QStringLiteral("line%1").arg(i),
                            spec.buses[i - 1].id, spec.buses[i].id,
                            spec.resistance, kInductance, kCapacitance,
                            QStringLiteral("rx-line")});
    const int lineCount = std::clamp(
        config.value(QStringLiteral("lineCount"), busCount - 1).toInt(),
        busCount - 1, 32);
    for (int i = busCount - 1; i < lineCount; ++i)
      spec.lines.push_back({QStringLiteral("line%1").arg(i + 1),
                            spec.buses.front().id, spec.buses.back().id,
                            spec.resistance, kInductance, kCapacitance,
                            QStringLiteral("rx-line")});
    const int loadCount =
        std::clamp(config.value(QStringLiteral("loadCount"), 1).toInt(), 0, 32);
    for (int i = 0; i < loadCount; ++i)
      spec.loads.push_back({QStringLiteral("load%1").arg(i + 1),
                            spec.buses.back().id, spec.activePower,
                            spec.reactivePower, QStringLiteral("pq-load")});
  } else {
    for (const QVariant &value : inputBuses) {
      const QVariantMap map = value.toMap();
      spec.buses.push_back(
          {map.value(QStringLiteral("id")).toString(),
           map.value(QStringLiteral("name")).toString(),
           map.value(QStringLiteral("x"), 0.5).toDouble(),
           map.value(QStringLiteral("y"), 0.5).toDouble(),
           map.value(QStringLiteral("nominalVoltageV"), 0.0).toDouble()});
    }
    for (const QVariant &value :
         config.value(QStringLiteral("lines")).toList()) {
      const QVariantMap map = value.toMap();
      spec.lines.push_back(
          {map.value(QStringLiteral("id")).toString(),
           map.value(QStringLiteral("from")).toString(),
           map.value(QStringLiteral("to")).toString(),
           map.value(QStringLiteral("resistanceOhm"), spec.resistance)
               .toDouble(),
           map.value(QStringLiteral("inductanceH"), kInductance).toDouble(),
           map.value(QStringLiteral("capacitanceF"), kCapacitance).toDouble(),
           map.value(QStringLiteral("modelKind"), QStringLiteral("rx-line"))
               .toString(),
           configuredDisplayName(map)});
    }
    for (const QVariant &value :
         config.value(QStringLiteral("loads")).toList()) {
      const QVariantMap map = value.toMap();
      spec.loads.push_back(
          {map.value(QStringLiteral("id")).toString(),
           map.value(QStringLiteral("bus")).toString(),
           map.value(QStringLiteral("activePowerKw"), spec.activePower / 1000.0)
                   .toDouble() *
               1000.0,
           map.value(QStringLiteral("reactivePowerKvar"),
                     spec.reactivePower / 1000.0)
                   .toDouble() *
               1000.0,
           map.value(QStringLiteral("modelKind"), QStringLiteral("pq-load"))
               .toString(),
           map.value(QStringLiteral("modelParameters"),
                     map.value(QStringLiteral("parameters")))
               .toMap(),
           configuredDisplayName(map)});
    }
    for (const QVariant &value :
         config.value(QStringLiteral("currentSources")).toList()) {
      const QVariantMap map = value.toMap();
      spec.currentSources.push_back(
          {map.value(QStringLiteral("id")).toString(),
           map.value(QStringLiteral("bus")).toString(),
           map.value(QStringLiteral("activePowerKw"), 10.0).toDouble() * 1000.0,
           map.value(QStringLiteral("reactivePowerKvar"), 5.0).toDouble() *
               1000.0,
           map.value(QStringLiteral("controlled"), false).toBool(),
           configuredDisplayName(map)});
    }
    for (const QVariant &value :
         config.value(QStringLiteral("generators")).toList()) {
      const QVariantMap map = value.toMap();
      spec.generators.push_back(
          {map.value(QStringLiteral("id")).toString(),
           map.value(QStringLiteral("bus")).toString(),
           map.value(
                  QStringLiteral("ratedPowerVA"),
                  map.value(QStringLiteral("ratedPowerKVA"), 100.0).toDouble() *
                      1000.0)
               .toDouble(),
           map.value(
                  QStringLiteral("activePowerW"),
                  map.value(QStringLiteral("activePowerKw"), 30.0).toDouble() *
                      1000.0)
               .toDouble(),
           map.value(QStringLiteral("reactivePowerVar"),
                     map.value(QStringLiteral("reactivePowerKvar"), 0.0)
                             .toDouble() *
                         1000.0)
               .toDouble(),
           map.value(QStringLiteral("voltageV"), spec.voltage).toDouble(),
           map.value(QStringLiteral("modelKind"),
                     QStringLiteral("synchronous-generator-ideal"))
               .toString(),
           map.value(QStringLiteral("modelParameters")).toMap(),
           configuredDisplayName(map)});
    }
    for (const QVariant &value :
         config.value(QStringLiteral("transformers")).toList()) {
      const QVariantMap map = value.toMap();
      spec.transformers.push_back(
          {map.value(QStringLiteral("id")).toString(),
           map.value(QStringLiteral("from")).toString(),
           map.value(QStringLiteral("to")).toString(),
           map.value(QStringLiteral("nominalVoltagePrimaryV"), spec.voltage)
               .toDouble(),
           map.value(QStringLiteral("nominalVoltageSecondaryV"), spec.voltage)
               .toDouble(),
           map.value(QStringLiteral("ratedPowerVA"), 100e3).toDouble(),
           map.value(QStringLiteral("ratioAbs"), 1.0).toDouble(),
           map.value(QStringLiteral("phaseShiftRad"), 0.0).toDouble(),
           map.value(QStringLiteral("resistanceOhm"), 0.01).toDouble(),
           map.value(QStringLiteral("inductanceH"), 1e-3).toDouble(),
           map.value(QStringLiteral("noLoadCurrentPu"), 0.01).toDouble(),
           map.value(QStringLiteral("noLoadLossPu"), 1e-3).toDouble(),
           map.value(QStringLiteral("modelKind"),
                     QStringLiteral("ssn-transformer"))
               .toString(),
           configuredDisplayName(map)});
    }
    for (const QVariant &value :
         config.value(QStringLiteral("resistors")).toList()) {
      const QVariantMap map = value.toMap();
      spec.resistors.push_back(
          {map.value(QStringLiteral("id")).toString(),
           map.value(QStringLiteral("from")).toString(),
           map.value(QStringLiteral("to")).toString(),
           map.value(QStringLiteral("resistanceOhm"), 10.0).toDouble(),
           configuredDisplayName(map)});
    }
    for (const QVariant &value :
         config.value(QStringLiteral("passives")).toList()) {
      const QVariantMap map = value.toMap();
      spec.passives.push_back(
          {map.value(QStringLiteral("id")).toString(),
           map.value(QStringLiteral("kind")).toString(),
           map.value(QStringLiteral("bus")).toString(),
           map.value(QStringLiteral("value"), 0.0).toDouble(),
           map.value(QStringLiteral("modelParameters")).toMap(),
           configuredDisplayName(map)});
    }
    for (const QVariant &value :
         config.value(QStringLiteral("shunts")).toList()) {
      const QVariantMap map = value.toMap();
      spec.shunts.push_back(
          {map.value(QStringLiteral("id")).toString(),
           map.value(QStringLiteral("bus")).toString(),
           map.value(QStringLiteral("conductanceS"), 1e-6).toDouble(),
           map.value(QStringLiteral("susceptanceS"), 0.0).toDouble(),
           configuredDisplayName(map)});
    }
    for (const QVariant &value :
         config.value(QStringLiteral("switches")).toList()) {
      const QVariantMap map = value.toMap();
      spec.switches.push_back(
          {map.value(QStringLiteral("id")).toString(),
           map.value(QStringLiteral("from")).toString(),
           map.value(QStringLiteral("to")).toString(),
           map.value(QStringLiteral("openResistanceOhm"), 1e6).toDouble(),
           map.value(QStringLiteral("closedResistanceOhm"), 1e-3).toDouble(),
           map.value(QStringLiteral("closed"), true).toBool(),
           configuredDisplayName(map)});
    }
  }
  for (const QVariant &value :
       config.value(QStringLiteral("events")).toList()) {
    const QVariantMap map = value.toMap();
    const QString type = map.value(QStringLiteral("type")).toString();
    const QString parameter = map.value(QStringLiteral("parameter")).toString();
    EventSpec event{type,
                    map.value(QStringLiteral("target")).toString(),
                    parameter,
                    map.value(QStringLiteral("timeSeconds")).toDouble(),
                    map.value(QStringLiteral("value")).toDouble(),
                    map.value(QStringLiteral("value")).toBool()};
    spec.events.push_back(event);
  }

  const std::size_t branchCount =
      spec.lines.size() + spec.transformers.size() + spec.resistors.size();
  const std::size_t equipmentCount =
      spec.loads.size() + spec.currentSources.size() + spec.generators.size() +
      spec.switches.size() + spec.passives.size() + spec.shunts.size();
  if (spec.buses.size() < 2 || spec.buses.size() > 200 || branchCount == 0 ||
      branchCount > 500 || equipmentCount > 500 ||
      spec.loads.size() + spec.currentSources.size() + spec.generators.size() >
          500)
    throw std::invalid_argument(
        "A runnable case supports up to 200 buses and 500 branches or devices; "
        "it also needs at least one connected branch.");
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
  if (!busIndex.count(spec.sourceBus) || spec.sourceId.isEmpty() ||
      (spec.sourceKind != QStringLiteral("network-injection") &&
       spec.sourceKind != QStringLiteral("voltage-source") &&
       spec.sourceKind != QStringLiteral("controlled-voltage-source") &&
       spec.sourceKind != QStringLiteral("voltage-source-norton")))
    throw std::invalid_argument(
        "The slack source must be connected to an existing bus.");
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
        !std::isfinite(line.inductance) || line.inductance <= 0 ||
        line.inductance > 1000 || !std::isfinite(line.capacitance) ||
        line.capacitance < 0 || line.capacitance > 1)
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
        !std::isfinite(transformer.inductance) || transformer.inductance < 0 ||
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
        shunt.conductance < 0 || !std::isfinite(shunt.susceptance))
      throw std::invalid_argument("Every shunt needs a unique ID, an existing "
                                  "bus, and finite admittance values.");
    componentIds.insert(shunt.id);
  }
  for (const auto &sw : spec.switches) {
    if (sw.id.isEmpty() || componentIds.count(sw.id) ||
        !busIndex.count(sw.from) || !busIndex.count(sw.to) ||
        sw.from == sw.to || !std::isfinite(sw.openResistance) ||
        sw.openResistance <= 0 || !std::isfinite(sw.closedResistance) ||
        sw.closedResistance <= 0)
      throw std::invalid_argument(
          "Every switch needs a unique ID, two different existing buses, and "
          "positive finite open/closed resistances.");
    componentIds.insert(sw.id);
    if (sw.closed) {
      const auto from = busIndex.at(sw.from), to = busIndex.at(sw.to);
      graph[from].push_back(to);
      graph[to].push_back(from);
    }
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
    if (generator.id.isEmpty() || componentIds.count(generator.id) ||
        !busIndex.count(generator.bus) ||
        !std::isfinite(generator.ratedPower) || generator.ratedPower <= 0 ||
        !std::isfinite(generator.activePower) || generator.activePower < 0 ||
        generator.activePower > generator.ratedPower ||
        !std::isfinite(generator.reactivePower) ||
        std::abs(generator.reactivePower) > 1e9 ||
        !std::isfinite(generator.voltage) || generator.voltage <= 0)
      throw std::invalid_argument(
          QStringLiteral("PV generator '%1' is invalid (bus='%2', bus exists="
                         "%3, duplicate ID=%4, rating=%5 VA, active=%6 W, "
                         "reactive=%7 var, voltage=%8 V). Check its CIM "
                         "machine rating, setpoints, and terminal mapping.")
              .arg(generator.id, generator.bus)
              .arg(busIndex.count(generator.bus) > 0)
              .arg(componentIds.count(generator.id) > 0)
              .arg(generator.ratedPower)
              .arg(generator.activePower)
              .arg(generator.reactivePower)
              .arg(generator.voltage)
              .toStdString());
    if (generator.bus == spec.sourceBus)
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
                   (entry.modelKind == QStringLiteral("ssn-gfm") ||
                    entry.modelKind == QStringLiteral("ssn-gfl") ||
                    entry.modelKind == QStringLiteral("ssn-gfl-split"));
          });
      const bool gfmParameter =
          event.type == QStringLiteral("setpoint") &&
          (event.parameter == QStringLiteral("activePowerW") ||
           event.parameter == QStringLiteral("reactivePowerVar"));
      const bool validGfmEvent =
          generator != spec.generators.cend() && gfmParameter &&
          std::isfinite(event.value) &&
          (event.parameter != QStringLiteral("activePowerW") ||
           (event.value >= 0.0 && (generator->ratedPower <= 0.0 ||
                                   event.value <= generator->ratedPower)));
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
      if ((!loadExists || !loadParameter || !std::isfinite(event.value) ||
           (event.parameter == QStringLiteral("activePowerW") &&
            event.value < 0.0)) &&
          !validGfmEvent && !validMechanicalPowerEvent)
        throw std::invalid_argument(
            QStringLiteral("Setpoint event '%1' needs an existing load or "
                           "supported SSN converter or synchronous-generator "
                           "target, a supported field, and a finite setpoint "
                           "within its rated power.")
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
  return spec;
}

} // namespace GuiNetworkCase
