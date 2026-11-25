// SPDX-License-Identifier: MPL-2.0

#include "DpsimNetworkRunner.h"
#include "GfmParameterScaling.h"
#include "SimulationAdapter.h"

#include <DPsim.h>
#include <dpsim-models/DP/DP_Ph1_Capacitor.h>
#include <dpsim-models/DP/DP_Ph1_ControlledCurrentSource.h>
#include <dpsim-models/DP/DP_Ph1_CurrentSource.h>
#include <dpsim-models/DP/DP_Ph1_Inductor.h>
#include <dpsim-models/DP/DP_Ph1_PQLoadCS.h>
#include <dpsim-models/DP/DP_Ph1_Resistor.h>
#include <dpsim-models/DP/DP_Ph1_Shunt.h>
#include <dpsim-models/DP/DP_Ph1_Switch.h>
#include <dpsim-models/DP/DP_Ph1_SynchronGeneratorIdeal.h>
#include <dpsim-models/DP/DP_Ph1_Transformer.h>
#include <dpsim-models/EMT/EMT_Ph3_Capacitor.h>
#include <dpsim-models/EMT/EMT_Ph3_ControlledCurrentSource.h>
#include <dpsim-models/EMT/EMT_Ph3_ControlledVoltageSource.h>
#include <dpsim-models/EMT/EMT_Ph3_CurrentSource.h>
#include <dpsim-models/EMT/EMT_Ph3_Inductor.h>
#include <dpsim-models/EMT/EMT_Ph3_PQLoad.h>
#include <dpsim-models/EMT/EMT_Ph3_Resistor.h>
#include <dpsim-models/EMT/EMT_Ph3_SSN_GFM.h>
#include <dpsim-models/EMT/EMT_Ph3_Shunt.h>
#include <dpsim-models/EMT/EMT_Ph3_Switch.h>
#include <dpsim-models/EMT/EMT_Ph3_SynchronGeneratorIdeal.h>
#include <dpsim-models/EMT/EMT_Ph3_Transformer.h>
#include <dpsim-models/EMT/EMT_Ph3_VoltageSource.h>
#include <dpsim-models/EMT/EMT_Ph3_VoltageSourceNorton.h>
#include <dpsim-models/SP/SP_Ph1_Resistor.h>
#include <dpsim-models/SP/SP_Ph1_Shunt.h>
#include <dpsim-models/SP/SP_Ph1_SynchronGenerator.h>
#include <dpsim-models/SP/SP_Ph1_Transformer.h>
#include <dpsim/Event.h>
#include <dpsim/PFSolver.h>

#include <QDir>
#include <QSet>
#include <QStandardPaths>
#include <QUuid>

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <functional>
#include <limits>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using namespace DPsim;
using namespace CPS;

constexpr Real kFrequency = 50.0;
constexpr Real kInductance = 0.1;
constexpr Real kCapacitance = 0.1e-6;
constexpr Real kDuration = 0.1;

struct BusSpec {
  QString id, name;
  double x = 0.5, y = 0.5;
  Real nominalVoltage = 0.0;
};
struct LineSpec {
  QString id, from, to;
  Real resistance = 0.05;
  Real inductance = kInductance;
  Real capacitance = kCapacitance;
};
struct LoadSpec {
  QString id, bus;
  Real activePower = 100e3;
  Real reactivePower = 50e3;
  QString modelKind;
};
struct CurrentSourceSpec {
  QString id, bus;
  Real activePower = 10e3;
  Real reactivePower = 5e3;
  bool controlled = false;
};
struct GeneratorSpec {
  QString id, bus;
  Real ratedPower = 100e3;
  Real activePower = 30e3;
  Real reactivePower = 0.0;
  Real voltage = 400.0;
  QString modelKind;
  QVariantMap modelParameters;
};
struct TransformerSpec {
  QString id, from, to;
  Real primaryVoltage = 20e3;
  Real secondaryVoltage = 20e3;
  Real ratedPower = 100e6;
  Real ratio = 1.0;
  Real phase = 0.0;
  Real resistance = 0.01;
  Real inductance = 1e-3;
  Real noLoadCurrent = 0.01;
  Real noLoadLoss = 1e-3;
};
struct ResistorSpec {
  QString id, from, to;
  Real resistance = 10.0;
};
struct PassiveSpec {
  QString id, kind, bus;
  Real value = 0.0;
};
struct ShuntSpec {
  QString id, bus;
  Real conductance = 0.0, susceptance = 0.0;
};
struct SwitchSpec {
  QString id, from, to;
  Real openResistance = 1e6, closedResistance = 1e-3;
  bool closed = true;
};
struct EventSpec {
  QString type, target, parameter;
  Real time = 0.0, value = 0.0;
  bool state = false;
};
class CallbackEvent final : public DPsim::Event {
public:
  CallbackEvent(Real time, std::function<void()> callback)
      : Event(time), mCallback(std::move(callback)) {}

  void execute() override { mCallback(); }

private:
  std::function<void()> mCallback;
};
struct CaseSpec {
  std::vector<BusSpec> buses;
  std::vector<LineSpec> lines;
  std::vector<TransformerSpec> transformers;
  std::vector<ResistorSpec> resistors;
  std::vector<PassiveSpec> passives;
  std::vector<ShuntSpec> shunts;
  std::vector<SwitchSpec> switches;
  std::vector<LoadSpec> loads;
  std::vector<CurrentSourceSpec> currentSources;
  std::vector<GeneratorSpec> generators;
  std::vector<EventSpec> events;
  QString sourceBus;
  QString sourceId = QStringLiteral("Slack");
  QString sourceKind = QStringLiteral("network-injection");
  QString plotBus;
  QString plotLine;
  Real voltage = 20e3;
  Real activePower = 100e3;
  Real reactivePower = 50e3;
  Real resistance = 0.05;
  Real frequency = kFrequency;
  Real sourceResistance = 0.1;
  Real timeStep = 0.0;
  Real duration = kDuration;
};

using PowerFlowGeneratorMap =
    std::map<std::string, std::shared_ptr<SP::Ph1::SynchronGenerator>>;

QString safeName(const QString &value) {
  QString result;
  for (const QChar ch : value)
    result += ch.isLetterOrNumber() ? ch : QLatin1Char('_');
  return result;
}

CaseSpec parseCase(const QVariantMap &config) {
  CaseSpec spec;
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
  spec.sourceKind = config
                        .value(QStringLiteral("sourceKind"),
                               QStringLiteral("network-injection"))
                        .toString();
  spec.sourceResistance =
      config.value(QStringLiteral("sourceResistanceOhm"), 0.1).toDouble();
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
                            spec.resistance, kInductance, kCapacitance});
    const int lineCount = std::clamp(
        config.value(QStringLiteral("lineCount"), busCount - 1).toInt(),
        busCount - 1, 32);
    for (int i = busCount - 1; i < lineCount; ++i)
      spec.lines.push_back({QStringLiteral("line%1").arg(i + 1),
                            spec.buses.front().id, spec.buses.back().id,
                            spec.resistance, kInductance, kCapacitance});
    const int loadCount =
        std::clamp(config.value(QStringLiteral("loadCount"), 1).toInt(), 0, 32);
    for (int i = 0; i < loadCount; ++i)
      spec.loads.push_back({QStringLiteral("load%1").arg(i + 1),
                            spec.buses.back().id, spec.activePower,
                            spec.reactivePower});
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
           map.value(QStringLiteral("capacitanceF"), kCapacitance).toDouble()});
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
           map.value(QStringLiteral("modelKind")).toString()});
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
           map.value(QStringLiteral("controlled"), false).toBool()});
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
           map.value(QStringLiteral("modelParameters")).toMap()});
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
           map.value(QStringLiteral("noLoadLossPu"), 1e-3).toDouble()});
    }
    for (const QVariant &value :
         config.value(QStringLiteral("resistors")).toList()) {
      const QVariantMap map = value.toMap();
      spec.resistors.push_back(
          {map.value(QStringLiteral("id")).toString(),
           map.value(QStringLiteral("from")).toString(),
           map.value(QStringLiteral("to")).toString(),
           map.value(QStringLiteral("resistanceOhm"), 10.0).toDouble()});
    }
    for (const QVariant &value :
         config.value(QStringLiteral("passives")).toList()) {
      const QVariantMap map = value.toMap();
      spec.passives.push_back(
          {map.value(QStringLiteral("id")).toString(),
           map.value(QStringLiteral("kind")).toString(),
           map.value(QStringLiteral("bus")).toString(),
           map.value(QStringLiteral("value"), 0.0).toDouble()});
    }
    for (const QVariant &value :
         config.value(QStringLiteral("shunts")).toList()) {
      const QVariantMap map = value.toMap();
      spec.shunts.push_back(
          {map.value(QStringLiteral("id")).toString(),
           map.value(QStringLiteral("bus")).toString(),
           map.value(QStringLiteral("conductanceS"), 1e-6).toDouble(),
           map.value(QStringLiteral("susceptanceS"), 0.0).toDouble()});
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
           map.value(QStringLiteral("closed"), true).toBool()});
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
    const bool inductor = passive.kind == QStringLiteral("inductor") ||
                          passive.kind == QStringLiteral("ssn-inductor");
    if (passive.id.isEmpty() || componentIds.count(passive.id) ||
        !busIndex.count(passive.bus) || (!capacitor && !inductor) ||
        !std::isfinite(passive.value) || passive.value <= 0 ||
        passive.value > 1e6)
      throw std::invalid_argument(
          "Every capacitor or inductor needs a unique ID, an existing bus "
          "connection, and a positive finite value.");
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
      const bool loadParameter =
          event.parameter == QStringLiteral("activePowerW") ||
          event.parameter == QStringLiteral("reactivePowerVar");
      const auto generator =
          std::find_if(spec.generators.cbegin(), spec.generators.cend(),
                       [&event](const GeneratorSpec &entry) {
                         return entry.id == event.target &&
                                entry.modelKind == QStringLiteral("ssn-gfm");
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
      if ((!loadExists || !loadParameter || !std::isfinite(event.value) ||
           (event.parameter == QStringLiteral("activePowerW") &&
            event.value < 0.0)) &&
          !validGfmEvent)
        throw std::invalid_argument(
            QStringLiteral("Setpoint event '%1' needs an existing load or "
                           "SSN GFM target, a supported P/Q field, and a "
                           "finite setpoint (active power must be between "
                           "zero and the rated power).")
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

struct DisplayExtreme {
  qsizetype index = -1;
  double time = 0.0;
  double value = 0.0;
};

class CsvDisplaySeries {
public:
  explicit CsvDisplaySeries(qsizetype sampleCount = 0)
      : m_sampleCount(sampleCount),
        m_bucketCount(sampleCount > 2000 ? 999 : sampleCount) {
    if (sampleCount > 0 && sampleCount <= 2000)
      m_all.reserve(sampleCount);
    else
      m_buckets.resize(m_bucketCount);
  }

  void add(qsizetype index, double time, double value) {
    if (!std::isfinite(value)) {
      m_finite = false;
      return;
    }
    const DisplayExtreme point{index, time, value};
    if (index == 0)
      m_first = point;
    if (index == m_sampleCount - 1)
      m_last = point;
    if (m_sampleCount <= 2000) {
      m_all.push_back(point);
      return;
    }
    const qsizetype bucket =
        std::min(m_bucketCount - 1, index * m_bucketCount / m_sampleCount);
    auto &range = m_buckets[static_cast<std::size_t>(bucket)];
    if (!range.hasValue) {
      range.minimum = range.maximum = point;
      range.hasValue = true;
      return;
    }
    if (value < range.minimum.value)
      range.minimum = point;
    if (value > range.maximum.value)
      range.maximum = point;
  }

  bool finite() const { return m_finite; }

  QVariantMap toVariantMap(qsizetype rawSampleCount) const {
    std::vector<DisplayExtreme> points;
    if (m_sampleCount <= 2000) {
      points = m_all;
    } else {
      points.reserve(static_cast<std::size_t>(m_bucketCount * 2 + 2));
      points.push_back(m_first);
      for (const auto &range : m_buckets) {
        if (!range.hasValue)
          continue;
        points.push_back(range.minimum);
        if (range.maximum.index != range.minimum.index)
          points.push_back(range.maximum);
      }
      points.push_back(m_last);
      std::sort(points.begin(), points.end(),
                [](const DisplayExtreme &a, const DisplayExtreme &b) {
                  return a.index < b.index;
                });
      points.erase(
          std::unique(points.begin(), points.end(),
                      [](const DisplayExtreme &a, const DisplayExtreme &b) {
                        return a.index == b.index;
                      }),
          points.end());
    }
    QVariantList times;
    QVariantList values;
    times.reserve(static_cast<qsizetype>(points.size()));
    values.reserve(static_cast<qsizetype>(points.size()));
    for (const auto &point : points) {
      times.push_back(point.time);
      values.push_back(point.value);
    }
    return {{QStringLiteral("times"), times},
            {QStringLiteral("values"), values},
            {QStringLiteral("rawSampleCount"), rawSampleCount}};
  }

private:
  struct BucketRange {
    DisplayExtreme minimum;
    DisplayExtreme maximum;
    bool hasValue = false;
  };
  qsizetype m_sampleCount = 0;
  qsizetype m_bucketCount = 0;
  bool m_finite = true;
  DisplayExtreme m_first;
  DisplayExtreme m_last;
  std::vector<DisplayExtreme> m_all;
  std::vector<BucketRange> m_buckets;
};

struct LoggedSignal {
  QString name;
  QString unit;
  std::size_t column = 0;
  std::size_t otherColumn = 0;
  bool magnitude = false;
  bool finite = true;
  CsvDisplaySeries display;
};

struct RmsSignal {
  QString name;
  double nominalVoltage = 0.0;
  std::array<std::size_t, 3> columns{};
  std::vector<std::array<double, 3>> window;
  std::size_t windowSize = 0;
  double squaredSum = 0.0;
  std::size_t outputCount = 0;
  bool finite = true;
  CsvDisplaySeries display;
};

struct NetworkCsvResults {
  qsizetype sampleCount = 0;
  QVariantList time;
  QVariantList voltage;
  QVariantList current;
  QVariantList activePower;
  QVariantList reactivePower;
  QVariantList frequency;
  QVariantList plotSeries;
};

NetworkCsvResults readCsv(const QString &path, const CaseSpec &spec,
                          const QString &mode, Real step) {
  auto split = [](const std::string &row) {
    std::vector<std::string> cells;
    std::stringstream stream(row);
    std::string cell;
    while (std::getline(stream, cell, ',')) {
      const auto first = cell.find_first_not_of(" \t\r\n"),
                 last = cell.find_last_not_of(" \t\r\n");
      cells.push_back(first == std::string::npos
                          ? std::string{}
                          : cell.substr(first, last - first + 1));
    }
    return cells;
  };
  const auto number = [](const std::string &cell) {
    try {
      return std::stod(cell);
    } catch (...) {
      return std::numeric_limits<double>::quiet_NaN();
    }
  };
  std::ifstream input(path.toStdString());
  if (!input)
    throw std::runtime_error("DPsim did not create its result CSV.");
  std::string line;
  if (!std::getline(input, line))
    throw std::runtime_error("DPsim result CSV is empty.");
  const std::vector<std::string> headers = split(line);
  const auto columnIndex = [&headers](const QString &name) {
    const auto it =
        std::find(headers.begin(), headers.end(), name.toStdString());
    return it == headers.end()
               ? headers.size()
               : static_cast<std::size_t>(std::distance(headers.begin(), it));
  };
  const std::size_t timeIndex = columnIndex(QStringLiteral("time"));
  const std::size_t voltageIndex =
      columnIndex(QStringLiteral("voltage_0")) < headers.size()
          ? columnIndex(QStringLiteral("voltage_0"))
          : columnIndex(QStringLiteral("voltage.re"));
  const std::size_t currentIndex =
      columnIndex(QStringLiteral("current_0")) < headers.size()
          ? columnIndex(QStringLiteral("current_0"))
          : columnIndex(QStringLiteral("current.re"));
  if (timeIndex >= headers.size() || voltageIndex >= headers.size() ||
      currentIndex >= headers.size())
    throw std::runtime_error("DPsim result CSV is missing the time, bus "
                             "voltage, or current signal.");

  qsizetype rowCount = 0;
  while (std::getline(input, line)) {
    const auto cells = split(line);
    if (cells.size() == headers.size() &&
        std::isfinite(number(cells[timeIndex])) &&
        std::isfinite(number(cells[voltageIndex])) &&
        std::isfinite(number(cells[currentIndex])))
      ++rowCount;
  }
  if (rowCount == 0)
    throw std::runtime_error("DPsim completed without finite result samples.");

  std::vector<LoggedSignal> loggedSignals;
  QSet<QString> consumed;
  for (std::size_t column = 0; column < headers.size(); ++column) {
    if (column == timeIndex)
      continue;
    const QString name = QString::fromStdString(headers[column]);
    if (consumed.contains(name))
      continue;
    QString label = name;
    QString unit;
    bool magnitude = false;
    std::size_t otherColumn = column;
    if (name.endsWith(QStringLiteral(".re"))) {
      const QString otherName =
          name.left(name.size() - 3) + QStringLiteral(".im");
      const auto found =
          std::find(headers.begin(), headers.end(), otherName.toStdString());
      if (found != headers.end()) {
        magnitude = true;
        otherColumn = static_cast<std::size_t>(found - headers.begin());
        consumed.insert(otherName);
        label = name.left(name.size() - 3) + QStringLiteral(" magnitude");
      }
    } else if (name.endsWith(QStringLiteral(".im")) &&
               std::find(headers.begin(), headers.end(),
                         (name.left(name.size() - 3) + QStringLiteral(".re"))
                             .toStdString()) != headers.end()) {
      continue;
    }
    if (name.startsWith(QStringLiteral("v_")) ||
        name.startsWith(QStringLiteral("voltage")))
      unit = QStringLiteral("V");
    else if (name.startsWith(QStringLiteral("i_")) ||
             name.startsWith(QStringLiteral("current")))
      unit = QStringLiteral("A");
    else if (name.startsWith(QStringLiteral("p_")))
      unit = QStringLiteral("W");
    else if (name.startsWith(QStringLiteral("q_")))
      unit = QStringLiteral("var");
    LoggedSignal signal;
    signal.name = label;
    signal.unit = unit;
    signal.column = column;
    signal.otherColumn = otherColumn;
    signal.magnitude = magnitude;
    signal.display = CsvDisplaySeries(rowCount);
    loggedSignals.push_back(std::move(signal));
    consumed.insert(name);
  }

  QStringList pColumns, qColumns;
  for (std::size_t i = 0; i < spec.loads.size(); ++i) {
    const QString suffix = QString::number(i + 1);
    const bool eventMakesPq =
        spec.loads[i].modelKind.isEmpty() &&
        std::any_of(spec.events.cbegin(), spec.events.cend(),
                    [&spec, i](const EventSpec &event) {
                      return event.target == spec.loads[i].id &&
                             event.type != QStringLiteral("switch");
                    });
    const bool isPqLoad =
        spec.loads[i].modelKind == QStringLiteral("pq-load") || eventMakesPq;
    const bool matrixLoad = mode == QStringLiteral("EMT") && !isPqLoad;
    if (matrixLoad) {
      for (int phase = 0; phase < 3; ++phase) {
        const auto diagonal = QStringLiteral("_%1_%1").arg(phase);
        pColumns.push_back("p_load" + suffix + diagonal);
        qColumns.push_back("q_load" + suffix + diagonal);
      }
    } else {
      pColumns.push_back("p_load" + suffix);
      qColumns.push_back("q_load" + suffix);
    }
  }
  const auto columnIndices = [&columnIndex,
                              &headers](const QStringList &names) {
    std::vector<std::size_t> indices;
    indices.reserve(static_cast<std::size_t>(names.size()));
    for (const auto &name : names) {
      const std::size_t index = columnIndex(name);
      if (index >= headers.size())
        throw std::runtime_error(
            ("DPsim output is missing " + name).toStdString());
      indices.push_back(index);
    }
    return indices;
  };
  const auto sumColumns = [](const std::vector<double> &row,
                             const std::vector<std::size_t> &indices) {
    double total = 0.0;
    for (const std::size_t index : indices)
      total += row[index];
    return total;
  };
  const auto pIndices = columnIndices(pColumns);
  const auto qIndices = columnIndices(qColumns);
  const std::size_t voltageImaginaryIndex =
      columnIndex(QStringLiteral("voltage.im"));
  const std::size_t currentImaginaryIndex =
      columnIndex(QStringLiteral("current.im"));
  const std::size_t frequencyIndex = columnIndex(QStringLiteral("frequency"));

  std::vector<RmsSignal> rmsSignals;
  if (mode == QStringLiteral("EMT") && step > 0.0 && spec.frequency > 0.0) {
    const std::size_t windowSize = static_cast<std::size_t>(
        std::llround(1.0 / (static_cast<double>(spec.frequency) * step)));
    if (windowSize >= 2 && static_cast<qsizetype>(windowSize) <= rowCount) {
      for (const auto &bus : spec.buses) {
        if (bus.nominalVoltage <= 0.0)
          continue;
        RmsSignal signal;
        signal.name = QStringLiteral("Voltage RMS · pu · %1").arg(bus.name);
        signal.nominalVoltage = bus.nominalVoltage;
        signal.windowSize = windowSize;
        signal.window.resize(windowSize);
        signal.display =
            CsvDisplaySeries(rowCount - static_cast<qsizetype>(windowSize) + 1);
        bool valid = true;
        for (int phase = 0; phase < 3; ++phase) {
          const QString flat = QStringLiteral("v_%1_%2").arg(bus.id).arg(phase);
          std::size_t index = columnIndex(flat);
          if (index >= headers.size())
            index =
                columnIndex(flat + QLatin1Char('_') + QString::number(phase));
          signal.columns[static_cast<std::size_t>(phase)] = index;
          valid = valid && index < headers.size();
        }
        if (valid)
          rmsSignals.push_back(std::move(signal));
      }
    }
  }

  NetworkCsvResults result;
  result.sampleCount = rowCount;
  result.time.reserve(rowCount);
  result.voltage.reserve(rowCount);
  result.current.reserve(rowCount);
  result.activePower.reserve(rowCount);
  result.reactivePower.reserve(rowCount);
  result.frequency.reserve(rowCount);
  input.clear();
  input.seekg(0);
  if (!std::getline(input, line))
    throw std::runtime_error("DPsim result CSV could not be rewound.");
  std::vector<double> row(headers.size());
  qsizetype sampleIndex = 0;
  while (std::getline(input, line)) {
    const auto cells = split(line);
    if (cells.size() != headers.size())
      continue;
    for (std::size_t column = 0; column < cells.size(); ++column)
      row[column] = number(cells[column]);
    const double time = row[timeIndex];
    if (!std::isfinite(time) || !std::isfinite(row[voltageIndex]) ||
        !std::isfinite(row[currentIndex]))
      continue;

    result.time.push_back(time);
    double voltage = row[voltageIndex];
    double current = row[currentIndex];
    if (mode == QStringLiteral("DP")) {
      if (voltageImaginaryIndex < headers.size())
        voltage = std::hypot(voltage, row[voltageImaginaryIndex]);
      if (currentImaginaryIndex < headers.size())
        current = std::hypot(current, row[currentImaginaryIndex]);
    }
    result.voltage.push_back(voltage);
    result.current.push_back(current);
    if (!pIndices.empty())
      result.activePower.push_back(sumColumns(row, pIndices) / 1e6);
    if (!qIndices.empty())
      result.reactivePower.push_back(sumColumns(row, qIndices) / 1e6);
    result.frequency.push_back(frequencyIndex < headers.size()
                                   ? row[frequencyIndex]
                                   : static_cast<double>(spec.frequency));

    for (auto &signal : loggedSignals) {
      const double value =
          signal.magnitude
              ? std::hypot(row[signal.column], row[signal.otherColumn])
              : row[signal.column];
      if (!std::isfinite(value)) {
        signal.finite = false;
        continue;
      }
      signal.display.add(sampleIndex, time, value);
    }

    for (auto &signal : rmsSignals) {
      double sampleSquaredSum = 0.0;
      for (std::size_t phase = 0; phase < 3; ++phase) {
        const double value = row[signal.columns[phase]];
        sampleSquaredSum += value * value;
      }
      const std::size_t windowIndex =
          static_cast<std::size_t>(sampleIndex) % signal.windowSize;
      auto &sampleValues = signal.window[windowIndex];
      if (sampleIndex >= static_cast<qsizetype>(signal.windowSize))
        for (const double value : sampleValues)
          signal.squaredSum -= value * value;
      for (std::size_t phase = 0; phase < 3; ++phase)
        sampleValues[phase] = row[signal.columns[phase]];
      signal.squaredSum += sampleSquaredSum;
      if (sampleIndex + 1 >= static_cast<qsizetype>(signal.windowSize)) {
        const double phaseRms = std::sqrt(
            std::max(0.0, signal.squaredSum /
                              (3.0 * static_cast<double>(signal.windowSize))));
        const double nominalPhaseVoltage =
            signal.nominalVoltage / std::sqrt(3.0);
        const double rmsPu = phaseRms / nominalPhaseVoltage;
        if (!std::isfinite(rmsPu))
          signal.finite = false;
        else
          signal.display.add(signal.outputCount, time, rmsPu);
        ++signal.outputCount;
      }
    }
    ++sampleIndex;
  }
  if (sampleIndex != rowCount)
    throw std::runtime_error(
        "DPsim result CSV changed while it was being read.");

  QVariantList plotSeries;
  for (const auto &signal : loggedSignals) {
    if (!signal.finite || !signal.display.finite())
      continue;
    QVariantMap entry = signal.display.toVariantMap(rowCount);
    entry.insert(QStringLiteral("name"), signal.name);
    entry.insert(QStringLiteral("unit"), signal.unit);
    plotSeries.push_back(entry);
  }
  for (std::size_t i = 0; i < rmsSignals.size(); ++i) {
    const auto &signal = rmsSignals[i];
    if (!signal.finite || !signal.display.finite())
      continue;
    QVariantMap entry =
        signal.display.toVariantMap(static_cast<qsizetype>(signal.outputCount));
    entry.insert(QStringLiteral("name"), signal.name);
    entry.insert(QStringLiteral("unit"), QStringLiteral("pu"));
    plotSeries.push_back(entry);
  }
  result.plotSeries = plotSeries;
  return result;
}

std::size_t indexFor(const CaseSpec &spec, const QString &id) {
  for (std::size_t i = 0; i < spec.buses.size(); ++i)
    if (spec.buses[i].id == id)
      return i;
  throw std::logic_error("Validated case contains an unknown bus ID.");
}

Real voltageForBus(const CaseSpec &spec, const QString &id) {
  return spec.buses[indexFor(spec, id)].nominalVoltage;
}

SystemTopology makePowerFlow(const CaseSpec &spec,
                             std::vector<SP::SimNode::Ptr> &nodes,
                             PowerFlowGeneratorMap *generatorModels = nullptr) {
  for (const auto &bus : spec.buses)
    nodes.push_back(SP::SimNode::make(bus.id.toStdString(), PhaseType::Single));
  auto source = SP::Ph1::NetworkInjection::make("Slack", Logger::Level::off);
  source->setParameters(spec.voltage);
  source->setBaseVoltage(voltageForBus(spec, spec.sourceBus));
  source->modifyPowerFlowBusType(PowerflowBusType::VD);
  source->connect({nodes[indexFor(spec, spec.sourceBus)]});
  SystemComponentList components{source};
  for (const auto &lineSpec : spec.lines) {
    auto line =
        SP::Ph1::PiLine::make(lineSpec.id.toStdString(), Logger::Level::off);
    line->setParameters(lineSpec.resistance, lineSpec.inductance,
                        lineSpec.capacitance, 1e-6);
    line->setBaseVoltage(voltageForBus(spec, lineSpec.from));
    line->connect({nodes[indexFor(spec, lineSpec.from)],
                   nodes[indexFor(spec, lineSpec.to)]});
    components.push_back(line);
  }
  for (const auto &transformerSpec : spec.transformers) {
    auto transformer = SP::Ph1::Transformer::make(
        transformerSpec.id.toStdString(), Logger::Level::off);
    transformer->setParameters(
        transformerSpec.primaryVoltage, transformerSpec.secondaryVoltage,
        transformerSpec.ratedPower, transformerSpec.ratio,
        transformerSpec.phase, transformerSpec.resistance,
        transformerSpec.inductance);
    transformer->setBaseVoltage(transformerSpec.primaryVoltage);
    transformer->setMagnetizingBranch(transformerSpec.noLoadCurrent,
                                      transformerSpec.noLoadLoss);
    transformer->connect({nodes[indexFor(spec, transformerSpec.from)],
                          nodes[indexFor(spec, transformerSpec.to)]});
    components.push_back(transformer);
  }
  for (const auto &resistorSpec : spec.resistors) {
    if (!resistorSpec.from.isEmpty() && !resistorSpec.to.isEmpty()) {
      auto branch = SP::Ph1::PiLine::make(resistorSpec.id.toStdString(),
                                          Logger::Level::off);
      branch->setParameters(resistorSpec.resistance, 1e-12, 1e-12, 1e-6);
      branch->setBaseVoltage(voltageForBus(spec, resistorSpec.from));
      branch->connect({nodes[indexFor(spec, resistorSpec.from)],
                       nodes[indexFor(spec, resistorSpec.to)]});
      components.push_back(branch);
    } else {
      const QString bus =
          resistorSpec.from.isEmpty() ? resistorSpec.to : resistorSpec.from;
      auto resistor = SP::Ph1::Shunt::make(resistorSpec.id.toStdString(),
                                           Logger::Level::off);
      resistor->setParameters(1.0 / resistorSpec.resistance, 0.0);
      resistor->setBaseVoltage(voltageForBus(spec, bus));
      resistor->connect({nodes[indexFor(spec, bus)]});
      components.push_back(resistor);
    }
  }
  for (const auto &passive : spec.passives) {
    const bool capacitor = passive.kind == QStringLiteral("capacitor") ||
                           passive.kind == QStringLiteral("ssn-capacitor");
    const Real omega = 2.0 * std::acos(-1.0) * spec.frequency;
    const Real susceptance =
        capacitor ? omega * passive.value : -1.0 / (omega * passive.value);
    auto shunt =
        SP::Ph1::Shunt::make(passive.id.toStdString(), Logger::Level::off);
    shunt->setParameters(0.0, susceptance);
    shunt->setBaseVoltage(voltageForBus(spec, passive.bus));
    shunt->connect({nodes[indexFor(spec, passive.bus)]});
    components.push_back(shunt);
  }
  for (const auto &shuntSpec : spec.shunts) {
    auto shunt =
        SP::Ph1::Shunt::make(shuntSpec.id.toStdString(), Logger::Level::off);
    shunt->setParameters(shuntSpec.conductance, shuntSpec.susceptance);
    shunt->setBaseVoltage(voltageForBus(spec, shuntSpec.bus));
    shunt->connect({nodes[indexFor(spec, shuntSpec.bus)]});
    components.push_back(shunt);
  }
  for (const auto &sw : spec.switches) {
    if (!sw.closed)
      continue;
    auto branch =
        SP::Ph1::PiLine::make(sw.id.toStdString(), Logger::Level::off);
    // A milliohm switch equivalent can make the Newton power-flow Jacobian
    // ill-conditioned. Keep the PF approximation numerically resolvable; DP
    // and EMT still use the exact configured switch model below.
    branch->setParameters(std::max(sw.closedResistance, 0.01), 1e-9, 1e-12,
                          1e-6);
    branch->setBaseVoltage(voltageForBus(spec, sw.from));
    branch->connect(
        {nodes[indexFor(spec, sw.from)], nodes[indexFor(spec, sw.to)]});
    components.push_back(branch);
  }
  for (const auto &generator : spec.generators) {
    const Real baseVoltage = voltageForBus(spec, generator.bus);
    if (generator.voltage / baseVoltage < 0.5 ||
        generator.voltage / baseVoltage > 1.5)
      throw std::invalid_argument(
          "A PV generator voltage setpoint must be between 0.5 and 1.5 per "
          "unit of its bus base.");
    auto component = SP::Ph1::SynchronGenerator::make(
        generator.id.toStdString(), Logger::Level::off);
    component->setParameters(generator.ratedPower, baseVoltage,
                             generator.activePower, generator.voltage,
                             PowerflowBusType::PV, generator.reactivePower);
    component->setBaseVoltage(baseVoltage);
    component->modifyPowerFlowBusType(PowerflowBusType::PV);
    component->connect({nodes[indexFor(spec, generator.bus)]});
    components.push_back(component);
    if (generatorModels)
      generatorModels->insert_or_assign(generator.id.toStdString(), component);
  }
  for (const auto &loadSpec : spec.loads) {
    auto load =
        SP::Ph1::Load::make(loadSpec.id.toStdString(), Logger::Level::off);
    load->setParameters(loadSpec.activePower, loadSpec.reactivePower,
                        voltageForBus(spec, loadSpec.bus));
    load->modifyPowerFlowBusType(PowerflowBusType::PQ);
    load->connect({nodes[indexFor(spec, loadSpec.bus)]});
    components.push_back(load);
  }
  for (const auto &currentSource : spec.currentSources) {
    auto load =
        SP::Ph1::Load::make(currentSource.id.toStdString(), Logger::Level::off);
    load->setParameters(currentSource.activePower, currentSource.reactivePower,
                        voltageForBus(spec, currentSource.bus));
    load->modifyPowerFlowBusType(PowerflowBusType::PQ);
    load->connect({nodes[indexFor(spec, currentSource.bus)]});
    components.push_back(load);
  }
  for (const auto &currentSource : spec.currentSources) {
    auto load =
        SP::Ph1::Load::make(currentSource.id.toStdString(), Logger::Level::off);
    load->setParameters(currentSource.activePower, currentSource.reactivePower,
                        voltageForBus(spec, currentSource.bus));
    load->modifyPowerFlowBusType(PowerflowBusType::PQ);
    load->connect({nodes[indexFor(spec, currentSource.bus)]});
    components.push_back(load);
  }
  return SystemTopology(spec.frequency,
                        SystemNodeList(nodes.begin(), nodes.end()), components);
}

QVariantMap runPF(const CaseSpec &spec, const QString &logDir,
                  const QString &name) {
  std::vector<SP::SimNode::Ptr> nodes;
  SystemTopology system = makePowerFlow(spec, nodes);
  Logger::setLogDir(logDir.toStdString());
  Simulation simulation(name.toStdString(), Logger::Level::off);
  simulation.setSystem(system);
  simulation.setTimeStep(0.01);
  simulation.setFinalTime(0.01);
  simulation.setDomain(Domain::SP);
  simulation.setSolverType(Solver::Type::NRP);
  simulation.run();
  bool hasPowerFlowSolver = false;
  bool powerFlowConverged = true;
  for (const auto &solver : simulation.solvers()) {
    const auto powerFlowSolver = std::dynamic_pointer_cast<PFSolver>(solver);
    if (!powerFlowSolver)
      continue;
    hasPowerFlowSolver = true;
    powerFlowConverged = powerFlowConverged && powerFlowSolver->converged();
  }
  QVariantList voltage, active, reactive, loadConsumption, labels;
  std::vector<double> loadByBus(spec.buses.size(), 0.0);
  for (const auto &load : spec.loads)
    loadByBus[indexFor(spec, load.bus)] += load.activePower;
  for (std::size_t i = 0; i < nodes.size(); ++i) {
    const double v =
        std::abs(nodes[i]->singleVoltage()) / spec.buses[i].nominalVoltage;
    const Complex power = (**nodes[i]->mApparentPower)(0, 0);
    if (!std::isfinite(v) || v <= 0 || !std::isfinite(power.real()) ||
        !std::isfinite(power.imag()))
      throw std::runtime_error("PF returned invalid bus results.");
    voltage.push_back(v);
    active.push_back(power.real() / 1e6);
    reactive.push_back(power.imag() / 1e6);
    loadConsumption.push_back(-loadByBus[i] / 1e6);
    labels.push_back(spec.buses[i].name);
  }
  return {{"mode", "PF"},
          {"caseName", "Editable DPsim network"},
          {"xAxisLabel", "Bus number"},
          {"labels", labels},
          {"voltagePu", voltage},
          {"activePowerMw", active},
          {"reactivePowerMvar", reactive},
          {"loadConsumptionMw", loadConsumption},
          {"converged", hasPowerFlowSolver && powerFlowConverged}};
}

QVariantMap runDynamic(const QString &mode, const CaseSpec &spec,
                       const QString &logDir, const QString &name,
                       const std::shared_ptr<std::atomic_bool> &stopRequested,
                       const std::function<void(double)> &progress) {
  std::vector<SP::SimNode::Ptr> pfNodes;
  PowerFlowGeneratorMap powerFlowGenerators;
  SystemTopology pfSystem = makePowerFlow(spec, pfNodes, &powerFlowGenerators);
  Logger::setLogDir(logDir.toStdString());
  Simulation pf(name.toStdString() + "_PF", Logger::Level::off);
  pf.setSystem(pfSystem);
  pf.setTimeStep(0.01);
  pf.setFinalTime(0.01);
  pf.setDomain(Domain::SP);
  pf.setSolverType(Solver::Type::NRP);
  pf.run();
  const Real duration = spec.duration;
  const Real step = spec.timeStep > 0.0
                        ? spec.timeStep
                        : (mode == QStringLiteral("DP") ? 0.001 : 0.0001);
  const Real requestedSteps = std::ceil(duration / step);
  constexpr Real maximumSteps = 10'000'000.0;
  if (!std::isfinite(requestedSteps) || requestedSteps < 1.0 ||
      requestedSteps > maximumSteps)
    throw std::invalid_argument(
        "Simulation requests too many steps. Increase the timestep or reduce "
        "the duration (maximum 10 million steps).");
  const int stepCount = static_cast<int>(requestedSteps);
  QString resultPath;
  int initializedCurrentSources = 0;
  if (mode == QStringLiteral("DP")) {
    std::vector<DP::SimNode::Ptr> nodes;
    for (const auto &bus : spec.buses)
      nodes.push_back(
          DP::SimNode::make(bus.id.toStdString(), PhaseType::Single));
    auto source = DP::Ph1::NetworkInjection::make("Slack", Logger::Level::off);
    source->setParameters(Complex(spec.voltage, 0), spec.frequency);
    source->connect({nodes[indexFor(spec, spec.sourceBus)]});
    SystemComponentList components{source};
    std::vector<std::shared_ptr<DP::Ph1::PiLine>> lines;
    std::vector<std::shared_ptr<DP::Ph1::Transformer>> transformers;
    std::vector<std::shared_ptr<DP::Ph1::Resistor>> resistors;
    std::vector<std::shared_ptr<DP::Ph1::RXLoad>> rxLoads;
    std::vector<std::shared_ptr<DP::Ph1::PQLoadCS>> pqLoads;
    std::vector<std::shared_ptr<DP::Ph1::Switch>> switchComponents;
    std::vector<std::function<bool()>> currentSourceInitializers;
    for (const auto &ls : spec.lines) {
      auto line =
          DP::Ph1::PiLine::make(ls.id.toStdString(), Logger::Level::off);
      line->setParameters(ls.resistance, ls.inductance, ls.capacitance, 1e-6);
      line->connect(
          {nodes[indexFor(spec, ls.from)], nodes[indexFor(spec, ls.to)]});
      components.push_back(line);
      lines.push_back(line);
    }
    for (const auto &ts : spec.transformers) {
      auto transformer =
          DP::Ph1::Transformer::make(ts.id.toStdString(), Logger::Level::off);
      transformer->setParameters(ts.primaryVoltage, ts.secondaryVoltage,
                                 ts.ratedPower, ts.ratio, ts.phase,
                                 ts.resistance, ts.inductance);
      transformer->setMagnetizingBranch(ts.noLoadCurrent, ts.noLoadLoss);
      transformer->connect(
          {nodes[indexFor(spec, ts.from)], nodes[indexFor(spec, ts.to)]});
      components.push_back(transformer);
      transformers.push_back(transformer);
    }
    for (const auto &rs : spec.resistors) {
      auto resistor =
          DP::Ph1::Resistor::make(rs.id.toStdString(), Logger::Level::off);
      resistor->setParameters(rs.resistance);
      resistor->connect(
          {rs.from.isEmpty() ? DP::SimNode::GND
                             : nodes[indexFor(spec, rs.from)],
           rs.to.isEmpty() ? DP::SimNode::GND : nodes[indexFor(spec, rs.to)]});
      components.push_back(resistor);
      resistors.push_back(resistor);
    }
    for (const auto &passive : spec.passives) {
      const bool capacitor = passive.kind == QStringLiteral("capacitor") ||
                             passive.kind == QStringLiteral("ssn-capacitor");
      if (capacitor) {
        auto component = DP::Ph1::Capacitor::make(passive.id.toStdString(),
                                                  Logger::Level::off);
        component->setParameters(passive.value);
        component->connect(
            {DP::SimNode::GND, nodes[indexFor(spec, passive.bus)]});
        components.push_back(component);
      } else {
        auto component = DP::Ph1::Inductor::make(passive.id.toStdString(),
                                                 Logger::Level::off);
        component->setParameters(passive.value);
        component->connect(
            {DP::SimNode::GND, nodes[indexFor(spec, passive.bus)]});
        components.push_back(component);
      }
    }
    for (const auto &shuntSpec : spec.shunts) {
      auto shunt =
          DP::Ph1::Shunt::make(shuntSpec.id.toStdString(), Logger::Level::off);
      shunt->setParameters(shuntSpec.conductance, shuntSpec.susceptance);
      shunt->connect({nodes[indexFor(spec, shuntSpec.bus)]});
      components.push_back(shunt);
    }
    for (const auto &sw : spec.switches) {
      auto component =
          DP::Ph1::Switch::make(sw.id.toStdString(), Logger::Level::off);
      component->setParameters(sw.openResistance, sw.closedResistance,
                               sw.closed);
      component->connect(
          {nodes[indexFor(spec, sw.from)], nodes[indexFor(spec, sw.to)]});
      components.push_back(component);
      switchComponents.push_back(component);
    }
    for (const auto &ls : spec.loads) {
      const bool hasSetpointEvent =
          std::any_of(spec.events.begin(), spec.events.end(),
                      [&ls](const EventSpec &event) {
                        return event.target == ls.id &&
                               (event.type == QStringLiteral("load-step") ||
                                event.type == QStringLiteral("setpoint"));
                      });
      if (hasSetpointEvent) {
        // RX loads stamp their R/X at initialization. Use a live P/Q load for
        // a scheduled reference step so the event changes the network solve.
        auto load =
            DP::Ph1::PQLoadCS::make(ls.id.toStdString(), Logger::Level::off);
        load->setParameters(ls.activePower, ls.reactivePower,
                            voltageForBus(spec, ls.bus));
        load->connect({nodes[indexFor(spec, ls.bus)]});
        components.push_back(load);
        pqLoads.push_back(load);
        rxLoads.push_back(nullptr);
      } else {
        auto load =
            DP::Ph1::RXLoad::make(ls.id.toStdString(), Logger::Level::off);
        load->setParameters(ls.activePower, ls.reactivePower,
                            voltageForBus(spec, ls.bus));
        load->connect({nodes[indexFor(spec, ls.bus)]});
        components.push_back(load);
        rxLoads.push_back(load);
        pqLoads.push_back(nullptr);
      }
    }
    for (const auto &currentSource : spec.currentSources) {
      if (currentSource.controlled) {
        auto component = DP::Ph1::ControlledCurrentSource::make(
            currentSource.id.toStdString(), Logger::Level::off);
        const Complex voltage =
            pfNodes[indexFor(spec, currentSource.bus)]->singleVoltage();
        if (std::abs(voltage) <= std::numeric_limits<Real>::epsilon())
          throw std::runtime_error("Controlled current source cannot "
                                   "initialize at zero bus voltage.");
        component->setParameters(std::conj(
            Complex(currentSource.activePower, currentSource.reactivePower) /
            voltage));
        component->connect(
            {DP::SimNode::GND, nodes[indexFor(spec, currentSource.bus)]});
        currentSourceInitializers.push_back([component]() {
          return std::abs(**component->mCurrentRef) > 1e-9;
        });
        components.push_back(component);
      } else {
        auto component = DP::Ph1::CurrentSource::make(
            currentSource.id.toStdString(), Logger::Level::off);
        const Complex voltage =
            pfNodes[indexFor(spec, currentSource.bus)]->singleVoltage();
        if (std::abs(voltage) <= std::numeric_limits<Real>::epsilon())
          throw std::runtime_error(
              "Current source cannot initialize at zero bus voltage.");
        component->setParameters(std::conj(
            Complex(currentSource.activePower, currentSource.reactivePower) /
            voltage));
        component->connect(
            {DP::SimNode::GND, nodes[indexFor(spec, currentSource.bus)]});
        currentSourceInitializers.push_back([component]() {
          return std::abs(**component->mCurrentRef) > 1e-9;
        });
        components.push_back(component);
      }
    }
    for (const auto &generator : spec.generators) {
      auto component = DP::Ph1::SynchronGeneratorIdeal::make(
          generator.id.toStdString(), Logger::Level::off);
      component->connect({nodes[indexFor(spec, generator.bus)]});
      components.push_back(component);
    }
    SystemTopology system(
        spec.frequency, SystemNodeList(nodes.begin(), nodes.end()), components);
    system.initWithPowerflow(pfSystem, Domain::DP);
    for (const auto &initialized : currentSourceInitializers)
      if (initialized())
        ++initializedCurrentSources;
    auto logger = DataLogger::make(name.toStdString());
    const auto plotIndex = indexFor(spec, spec.plotBus);
    logger->logAttribute("voltage", nodes[plotIndex]->attribute("v"));
    for (std::size_t i = 0; i < nodes.size(); ++i)
      logger->logAttribute("v_" + spec.buses[i].id.toStdString(),
                           nodes[i]->attribute("v"));
    for (const auto &component : components)
      logger->logAttribute("i_" + component->name(),
                           component->attribute("i_intf"));
    if (!spec.plotLine.isEmpty()) {
      const auto plotLineIndex = static_cast<std::size_t>(std::distance(
          spec.lines.begin(), std::find_if(spec.lines.begin(), spec.lines.end(),
                                           [&](const LineSpec &line) {
                                             return line.id == spec.plotLine;
                                           })));
      if (plotLineIndex < lines.size())
        logger->logAttribute("current",
                             lines[plotLineIndex]->attribute("i_intf"));
    }
    if (spec.lines.empty()) {
      if (!transformers.empty())
        logger->logAttribute("current",
                             transformers.front()->attribute("i_intf"));
      else if (!resistors.empty())
        logger->logAttribute("current", resistors.front()->attribute("i_intf"));
    }
    for (std::size_t i = 0; i < spec.loads.size(); ++i) {
      const auto suffix = std::to_string(i + 1);
      logger->logAttribute("p_load" + suffix, pqLoads[i]
                                                  ? pqLoads[i]->mActivePower
                                                  : rxLoads[i]->mActivePower);
      logger->logAttribute("q_load" + suffix, pqLoads[i]
                                                  ? pqLoads[i]->mReactivePower
                                                  : rxLoads[i]->mReactivePower);
    }
    logger->logAttribute("frequency", source->attribute("f_src"));
    Simulation simulation(name.toStdString(), Logger::Level::off);
    simulation.setSystem(system);
    simulation.setDomain(Domain::DP);
    simulation.setSolverType(Solver::Type::MNA);
    simulation.setTimeStep(step);
    simulation.setFinalTime(duration);
    simulation.addLogger(logger);
    for (const auto &event : spec.events) {
      if (event.type == QStringLiteral("switch")) {
        const auto it = std::find_if(
            spec.switches.begin(), spec.switches.end(),
            [&event](const SwitchSpec &sw) { return sw.id == event.target; });
        const auto index =
            static_cast<std::size_t>(std::distance(spec.switches.begin(), it));
        simulation.addEvent(DPsim::SwitchEvent::make(
            event.time, switchComponents[index], event.state));
        continue;
      }
      const auto it = std::find_if(
          spec.loads.begin(), spec.loads.end(),
          [&event](const LoadSpec &load) { return load.id == event.target; });
      const auto index =
          static_cast<std::size_t>(std::distance(spec.loads.begin(), it));
      const auto &attribute = event.parameter == QStringLiteral("activePowerW")
                                  ? pqLoads[index]->mActivePower
                                  : pqLoads[index]->mReactivePower;
      simulation.addEvent(DPsim::AttributeEvent<Real>::make(
          event.time, attribute, event.value));
    }
    simulation.start();
    const int progressStride = std::max(1, stepCount / 100);
    for (int i = 0; i < stepCount && !(stopRequested && stopRequested->load());
         ++i) {
      simulation.next();
      if (progress && ((i + 1) % progressStride == 0 || i + 1 == stepCount))
        progress(std::min(1.0, static_cast<double>(i + 1) / stepCount));
    }
    simulation.stop();
    resultPath = logDir + "/" + name + ".csv";
  } else {
    std::vector<EMT::SimNode::Ptr> nodes;
    for (const auto &bus : spec.buses)
      nodes.push_back(EMT::SimNode::make(bus.id.toStdString(), PhaseType::ABC));
    std::shared_ptr<EMT::Ph3::NetworkInjection> networkSource;
    std::shared_ptr<EMT::Ph3::VoltageSource> idealVoltageSource;
    std::shared_ptr<EMT::Ph3::ControlledVoltageSource> controlledVoltageSource;
    std::shared_ptr<EMT::Ph3::VoltageSourceNorton> nortonVoltageSource;
    if (spec.sourceKind == QStringLiteral("voltage-source")) {
      idealVoltageSource = EMT::Ph3::VoltageSource::make(
          spec.sourceId.toStdString(), Logger::Level::off);
      idealVoltageSource->setParameters(
          (RMS3PH_TO_PEAK1PH *
           Math::singlePhaseVariableToThreePhase(Complex(spec.voltage, 0.0)))
              .real());
      idealVoltageSource->connect(
          {EMT::SimNode::GND, nodes[indexFor(spec, spec.sourceBus)]});
    } else if (spec.sourceKind == QStringLiteral("controlled-voltage-source")) {
      controlledVoltageSource = EMT::Ph3::ControlledVoltageSource::make(
          spec.sourceId.toStdString(), Logger::Level::off);
      controlledVoltageSource->setParameters(
          (RMS3PH_TO_PEAK1PH *
           Math::singlePhaseVariableToThreePhase(Complex(spec.voltage, 0.0)))
              .real());
      controlledVoltageSource->connect(
          {EMT::SimNode::GND, nodes[indexFor(spec, spec.sourceBus)]});
    } else if (spec.sourceKind == QStringLiteral("voltage-source-norton")) {
      nortonVoltageSource = EMT::Ph3::VoltageSourceNorton::make(
          spec.sourceId.toStdString(), Logger::Level::off);
      nortonVoltageSource->setParameters(
          Complex(RMS3PH_TO_PEAK1PH * spec.voltage, 0.0), spec.frequency,
          spec.sourceResistance);
      nortonVoltageSource->connect(
          {EMT::SimNode::GND, nodes[indexFor(spec, spec.sourceBus)]});
    } else {
      networkSource = EMT::Ph3::NetworkInjection::make(
          spec.sourceId.toStdString(), Logger::Level::off);
      networkSource->setParameters(
          Math::singlePhaseVariableToThreePhase(spec.voltage), spec.frequency);
      networkSource->connect({nodes[indexFor(spec, spec.sourceBus)]});
    }
    SystemComponentList components;
    if (networkSource)
      components.push_back(networkSource);
    else if (idealVoltageSource)
      components.push_back(idealVoltageSource);
    else if (controlledVoltageSource)
      components.push_back(controlledVoltageSource);
    else
      components.push_back(nortonVoltageSource);
    std::vector<std::shared_ptr<EMT::Ph3::PiLine>> lines;
    std::vector<std::shared_ptr<EMT::Ph3::Transformer>> transformers;
    std::vector<std::shared_ptr<EMT::Ph3::Resistor>> resistors;
    std::vector<std::shared_ptr<EMT::Ph3::SSN_GFM>> gridFormingConverters;
    std::vector<std::shared_ptr<EMT::Ph3::RXLoad>> rxLoads;
    std::vector<std::shared_ptr<EMT::Ph3::PQLoad>> pqLoads;
    std::vector<std::shared_ptr<EMT::Ph3::Switch>> switchComponents;
    std::vector<std::function<bool()>> currentSourceInitializers;
    for (const auto &ls : spec.lines) {
      auto line =
          EMT::Ph3::PiLine::make(ls.id.toStdString(), Logger::Level::off);
      line->setParameters(
          Math::singlePhaseParameterToThreePhase(ls.resistance),
          Math::singlePhaseParameterToThreePhase(ls.inductance),
          Math::singlePhaseParameterToThreePhase(ls.capacitance));
      line->connect(
          {nodes[indexFor(spec, ls.from)], nodes[indexFor(spec, ls.to)]});
      components.push_back(line);
      lines.push_back(line);
    }
    for (const auto &ts : spec.transformers) {
      auto transformer =
          EMT::Ph3::Transformer::make(ts.id.toStdString(), Logger::Level::off);
      transformer->setParameters(
          ts.primaryVoltage, ts.secondaryVoltage, ts.ratedPower, ts.ratio,
          ts.phase, Math::singlePhaseParameterToThreePhase(ts.resistance),
          Math::singlePhaseParameterToThreePhase(ts.inductance));
      transformer->setMagnetizingBranch(ts.noLoadCurrent, ts.noLoadLoss);
      transformer->connect(
          {nodes[indexFor(spec, ts.from)], nodes[indexFor(spec, ts.to)]});
      components.push_back(transformer);
      transformers.push_back(transformer);
    }
    for (const auto &rs : spec.resistors) {
      auto resistor =
          EMT::Ph3::Resistor::make(rs.id.toStdString(), Logger::Level::off);
      resistor->setParameters(
          Math::singlePhaseParameterToThreePhase(rs.resistance));
      resistor->connect(
          {rs.from.isEmpty() ? EMT::SimNode::GND
                             : nodes[indexFor(spec, rs.from)],
           rs.to.isEmpty() ? EMT::SimNode::GND : nodes[indexFor(spec, rs.to)]});
      components.push_back(resistor);
      resistors.push_back(resistor);
    }
    for (const auto &passive : spec.passives) {
      const bool capacitor = passive.kind == QStringLiteral("capacitor") ||
                             passive.kind == QStringLiteral("ssn-capacitor");
      if (capacitor) {
        auto component = EMT::Ph3::Capacitor::make(passive.id.toStdString(),
                                                   Logger::Level::off);
        component->setParameters(
            Math::singlePhaseParameterToThreePhase(passive.value));
        component->connect(
            {EMT::SimNode::GND, nodes[indexFor(spec, passive.bus)]});
        components.push_back(component);
      } else {
        auto component = EMT::Ph3::Inductor::make(passive.id.toStdString(),
                                                  Logger::Level::off);
        component->setParameters(
            Math::singlePhaseParameterToThreePhase(passive.value));
        component->connect(
            {EMT::SimNode::GND, nodes[indexFor(spec, passive.bus)]});
        components.push_back(component);
      }
    }
    for (const auto &shuntSpec : spec.shunts) {
      auto shunt =
          EMT::Ph3::Shunt::make(shuntSpec.id.toStdString(), Logger::Level::off);
      shunt->setParameters(
          Math::singlePhaseParameterToThreePhase(shuntSpec.conductance),
          Math::singlePhaseParameterToThreePhase(shuntSpec.susceptance));
      shunt->connect({nodes[indexFor(spec, shuntSpec.bus)]});
      components.push_back(shunt);
    }
    for (const auto &sw : spec.switches) {
      auto component =
          EMT::Ph3::Switch::make(sw.id.toStdString(), Logger::Level::off);
      component->setParameters(Matrix::Identity(3, 3) * sw.openResistance,
                               Matrix::Identity(3, 3) * sw.closedResistance,
                               sw.closed);
      component->setSwitchingMode(EMT::Ph3::Switch::SwitchingMode::Ideal);
      component->connect(
          {nodes[indexFor(spec, sw.from)], nodes[indexFor(spec, sw.to)]});
      components.push_back(component);
      switchComponents.push_back(component);
    }
    for (const auto &ls : spec.loads) {
      const bool hasSetpointEvent =
          std::any_of(spec.events.begin(), spec.events.end(),
                      [&ls](const EventSpec &event) {
                        return event.target == ls.id &&
                               (event.type == QStringLiteral("load-step") ||
                                event.type == QStringLiteral("setpoint"));
                      });
      const bool usePqLoad = ls.modelKind == QStringLiteral("pq-load") ||
                             (ls.modelKind.isEmpty() && hasSetpointEvent);
      if (usePqLoad) {
        auto load =
            EMT::Ph3::PQLoad::make(ls.id.toStdString(), Logger::Level::off);
        load->setParameters(ls.activePower, ls.reactivePower,
                            voltageForBus(spec, ls.bus));
        load->connect({nodes[indexFor(spec, ls.bus)]});
        components.push_back(load);
        pqLoads.push_back(load);
        rxLoads.push_back(nullptr);
      } else {
        auto load =
            EMT::Ph3::RXLoad::make(ls.id.toStdString(), Logger::Level::off);
        load->setParameters(
            Math::singlePhasePowerToThreePhase(ls.activePower),
            Math::singlePhasePowerToThreePhase(ls.reactivePower),
            voltageForBus(spec, ls.bus));
        load->connect({nodes[indexFor(spec, ls.bus)]});
        components.push_back(load);
        rxLoads.push_back(load);
        pqLoads.push_back(nullptr);
      }
    }
    for (const auto &currentSource : spec.currentSources) {
      if (currentSource.controlled) {
        auto component = EMT::Ph3::ControlledCurrentSource::make(
            currentSource.id.toStdString(), Logger::Level::off);
        component->connect(
            {EMT::SimNode::GND, nodes[indexFor(spec, currentSource.bus)]});
        currentSourceInitializers.push_back(
            [component]() { return (**component->mCurrentRef).norm() > 1e-9; });
        components.push_back(component);
      } else {
        auto component = EMT::Ph3::CurrentSource::make(
            currentSource.id.toStdString(), Logger::Level::off);
        component->connect(
            {EMT::SimNode::GND, nodes[indexFor(spec, currentSource.bus)]});
        currentSourceInitializers.push_back(
            [component]() { return (**component->mCurrentRef).norm() > 1e-9; });
        components.push_back(component);
      }
    }
    for (const auto &generator : spec.generators) {
      const auto bus = nodes[indexFor(spec, generator.bus)];
      if (generator.modelKind == QStringLiteral("ssn-gfm")) {
        const auto pfGenerator =
            powerFlowGenerators.find(generator.id.toStdString());
        if (pfGenerator == powerFlowGenerators.end())
          throw std::runtime_error(
              "Power-flow initialization did not create a solved model for " +
              generator.id.toStdString() + ".");
        const QVariantMap &parameters = generator.modelParameters;
        const Real nominalPeakPhaseVoltage =
            std::sqrt(2.0 / 3.0) * generator.voltage;
        const GfmPhysicalParameters gfmParameters =
            scaleGfmParameters(parameters, generator.voltage,
                               generator.ratedPower, spec.frequency);
        const Real lf = gfmParameters.filterInductanceH;
        const Real cf = gfmParameters.filterCapacitanceF;
        const Real rf = gfmParameters.filterResistanceOhm;
        const Real rc = gfmParameters.converterResistanceOhm;
        const Real voltageBandwidth =
            parameters.value(QStringLiteral("voltageBandwidthHz"), 200.0)
                .toDouble();
        const Real currentBandwidth =
            parameters.value(QStringLiteral("currentBandwidthHz"), 1683.0)
                .toDouble();
        const Real damping = parameters
                                 .value(QStringLiteral("controllerDamping"),
                                        1.0 / std::sqrt(2.0))
                                 .toDouble();
        const Real omega = 2.0 * std::acos(-1.0) * spec.frequency;
        const Real reactivePowerFromPowerFlow =
            pfGenerator->second->getApparentPower().imag();
        auto component = EMT::Ph3::SSN_GFM::make(generator.id.toStdString(),
                                                 Logger::Level::off);
        component->setNumericalLinearizationParameters(1e-6, 1e-8);
        component->setParameters(
            lf, cf, rf, rc, nominalPeakPhaseVoltage, omega,
            generator.activePower, reactivePowerFromPowerFlow,
            gfmParameters.virtualInertiaKgM2, gfmParameters.dampingCoefficient,
            parameters.value(QStringLiteral("voltageDroopGain"), 1.0 / 15.0)
                .toDouble(),
            parameters.value(QStringLiteral("reactiveIntegralGain"), 0.3)
                .toDouble(),
            2.0 * damping * voltageBandwidth * cf,
            voltageBandwidth * voltageBandwidth * cf, currentBandwidth * lf,
            currentBandwidth * rf, 15.0, 100.0,
            2.0 * std::acos(-1.0) * 20e3 / 1.5);
        component->setGridCurrentFeedforward(0.0);
        component->setVirtualImpedance(
            parameters.value(QStringLiteral("virtualResistanceOhm"), 0.0)
                .toDouble(),
            parameters.value(QStringLiteral("virtualReactanceOhm"), 0.0)
                .toDouble());
        component->setReactivePowerDroop(
            gfmParameters.reactivePowerDroopVoltsPerVar,
            2.0 * std::acos(-1.0) *
                parameters.value(QStringLiteral("reactiveDroopCutoffHz"), 10.0)
                    .toDouble());
        component->connect({EMT::SimNode::GND, bus});
        components.push_back(component);
        gridFormingConverters.push_back(component);
      } else {
        auto component = EMT::Ph3::SynchronGeneratorIdeal::make(
            generator.id.toStdString(), Logger::Level::off);
        component->connect({bus});
        components.push_back(component);
      }
    }
    SystemTopology system(
        spec.frequency, SystemNodeList(nodes.begin(), nodes.end()), components);
    system.initWithPowerflow(pfSystem, Domain::EMT);
    auto logger = DataLogger::make(name.toStdString());
    const auto plotIndex = indexFor(spec, spec.plotBus);
    logger->logAttribute("voltage", nodes[plotIndex]->attribute("v"));
    for (std::size_t i = 0; i < nodes.size(); ++i)
      logger->logAttribute("v_" + spec.buses[i].id.toStdString(),
                           nodes[i]->attribute("v"));
    for (const auto &component : components)
      logger->logAttribute("i_" + component->name(),
                           component->attribute("i_intf"));
    for (const auto &gfm : gridFormingConverters) {
      logger->logAttribute("i_" + gfm->name() + "_grid_d",
                           gfm->attribute("i_grid_d"));
      logger->logAttribute("i_" + gfm->name() + "_grid_q",
                           gfm->attribute("i_grid_q"));
      logger->logAttribute("p_" + gfm->name() + "_inst",
                           gfm->attribute("p_inst"));
      logger->logAttribute("q_" + gfm->name() + "_inst",
                           gfm->attribute("q_inst"));
    }
    if (!spec.plotLine.isEmpty()) {
      const auto plotLineIndex = static_cast<std::size_t>(std::distance(
          spec.lines.begin(), std::find_if(spec.lines.begin(), spec.lines.end(),
                                           [&](const LineSpec &line) {
                                             return line.id == spec.plotLine;
                                           })));
      if (plotLineIndex < lines.size())
        logger->logAttribute("current",
                             lines[plotLineIndex]->attribute("i_intf"));
    }
    if (spec.lines.empty()) {
      if (!transformers.empty())
        logger->logAttribute("current",
                             transformers.front()->attribute("i_intf"));
      else if (!resistors.empty())
        logger->logAttribute("current", resistors.front()->attribute("i_intf"));
    }
    for (std::size_t i = 0; i < spec.loads.size(); ++i) {
      const auto suffix = std::to_string(i + 1);
      if (pqLoads[i]) {
        logger->logAttribute("p_load" + suffix,
                             pqLoads[i]->mMeasuredActivePower);
        logger->logAttribute("q_load" + suffix,
                             pqLoads[i]->mMeasuredReactivePower);
      } else {
        logger->logAttribute("p_load" + suffix, rxLoads[i]->mActivePower);
        logger->logAttribute("q_load" + suffix, rxLoads[i]->mReactivePower);
      }
    }
    if (networkSource)
      logger->logAttribute("frequency", networkSource->attribute("f_src"));
    else if (idealVoltageSource)
      logger->logAttribute("frequency", idealVoltageSource->attribute("f_src"));
    Simulation simulation(name.toStdString(), Logger::Level::off);
    simulation.setSystem(system);
    simulation.setDomain(Domain::EMT);
    simulation.setSolverType(Solver::Type::MNA);
    simulation.setTimeStep(step);
    simulation.setFinalTime(duration);
    simulation.addLogger(logger);
    for (const auto &event : spec.events) {
      if (event.type == QStringLiteral("setpoint") &&
          (event.parameter == QStringLiteral("activePowerW") ||
           event.parameter == QStringLiteral("reactivePowerVar"))) {
        const auto gfm = std::find_if(
            gridFormingConverters.cbegin(), gridFormingConverters.cend(),
            [&event](const auto &component) {
              return QString::fromStdString(component->name()) == event.target;
            });
        if (gfm != gridFormingConverters.cend()) {
          const Real setpoint = event.value;
          if (event.parameter == QStringLiteral("activePowerW"))
            simulation.addEvent(std::make_shared<CallbackEvent>(
                event.time, [component = *gfm, setpoint]() {
                  component->setActivePowerReference(setpoint);
                }));
          else
            simulation.addEvent(std::make_shared<CallbackEvent>(
                event.time, [component = *gfm, setpoint]() {
                  component->setReactivePowerReference(setpoint);
                }));
          continue;
        }
      }
      if (event.type == QStringLiteral("switch")) {
        const auto it = std::find_if(
            spec.switches.begin(), spec.switches.end(),
            [&event](const SwitchSpec &sw) { return sw.id == event.target; });
        const auto index =
            static_cast<std::size_t>(std::distance(spec.switches.begin(), it));
        simulation.addEvent(DPsim::SwitchEvent3Ph::make(
            event.time, switchComponents[index], event.state));
        continue;
      }
      const auto it = std::find_if(
          spec.loads.begin(), spec.loads.end(),
          [&event](const LoadSpec &load) { return load.id == event.target; });
      const auto index =
          static_cast<std::size_t>(std::distance(spec.loads.begin(), it));
      if (pqLoads[index]) {
        const auto &attribute =
            event.parameter == QStringLiteral("activePowerW")
                ? pqLoads[index]->mActivePower
                : pqLoads[index]->mReactivePower;
        simulation.addEvent(DPsim::AttributeEvent<Real>::make(
            event.time, attribute, event.value));
      } else {
        const auto &attribute =
            event.parameter == QStringLiteral("activePowerW")
                ? rxLoads[index]->mActivePower
                : rxLoads[index]->mReactivePower;
        simulation.addEvent(DPsim::AttributeEvent<Matrix>::make(
            event.time, attribute,
            Matrix::Identity(3, 3) * (event.value / 3.0)));
      }
    }
    simulation.start();
    for (const auto &initialized : currentSourceInitializers)
      if (initialized())
        ++initializedCurrentSources;
    const int progressStride = std::max(1, stepCount / 100);
    for (int i = 0; i < stepCount && !(stopRequested && stopRequested->load());
         ++i) {
      simulation.next();
      if (progress && ((i + 1) % progressStride == 0 || i + 1 == stepCount))
        progress(std::min(1.0, static_cast<double>(i + 1) / stepCount));
    }
    simulation.stop();
    resultPath = logDir + "/" + name + ".csv";
  }

  const NetworkCsvResults samples = readCsv(resultPath, spec, mode, step);
  const auto plotBus = spec.buses[indexFor(spec, spec.plotBus)].name;
  return {{"mode", mode},
          {"caseName", "Editable DPsim network"},
          {"time", samples.time},
          {"plotSeries", samples.plotSeries},
          {"voltage", samples.voltage},
          {"current", samples.current},
          {"activePower", samples.activePower},
          {"reactivePower", samples.reactivePower},
          {"rawDataSources",
           QVariantList{QVariantMap{
               {"path", resultPath},
               {"sampleCount", samples.sampleCount}}}},
          {"rawSampleCount", samples.sampleCount},
          {"initializedCurrentSources", initializedCurrentSources},
          {"frequency", samples.frequency},
          {"sampleCount", samples.sampleCount},
          {"plotBusName", plotBus},
          {"plotLineName", spec.plotLine},
          {"cancelled", stopRequested && stopRequested->load()}};
}
} // namespace

QVariantMap
DpsimNetworkRunner::run(const QString &mode, const QVariantMap &configuration,
                        const std::shared_ptr<std::atomic_bool> &stopRequested,
                        const std::function<void(double)> &progress) const {
  const CaseSpec spec = parseCase(configuration);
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
    if (generator != spec.generators.cend() && mode != QStringLiteral("EMT"))
      throw std::invalid_argument(
          "SSN GFM P/Q setpoint events are supported only in EMT mode.");
  }
  const QString logDir =
      QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) +
      QStringLiteral("/results");
  if (!QDir().mkpath(logDir))
    throw std::runtime_error("Could not create the DPsim results folder.");
  const QString name =
      QStringLiteral("DPsimGUI_Editable_%1_%2")
          .arg(safeName(mode),
               QUuid::createUuid().toString(QUuid::WithoutBraces));
  if (mode == QStringLiteral("PF"))
    return runPF(spec, logDir, name);
  if (mode == QStringLiteral("DP") || mode == QStringLiteral("EMT"))
    return runDynamic(mode, spec, logDir, name, stopRequested, progress);
  throw std::invalid_argument("Unknown simulation mode.");
}
