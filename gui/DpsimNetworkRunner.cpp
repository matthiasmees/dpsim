// SPDX-License-Identifier: MPL-2.0

#include "DpsimNetworkRunner.h"
#include "ComponentModelRegistry.h"
#include "GfmParameterScaling.h"
#include "SimulationAdapter.h"

#include <DPsim.h>
#include <dpsim-models/DP/DP_Ph3_AvVoltSourceInverterStateSpace.h>
#include <dpsim-models/DP/DP_Ph3_Capacitor.h>
#include <dpsim-models/DP/DP_Ph3_Inductor.h>
#include <dpsim-models/DP/DP_Ph3_NetworkInjection.h>
#include <dpsim-models/DP/DP_Ph3_PiLine.h>
#include <dpsim-models/DP/DP_Ph3_Resistor.h>
#include <dpsim-models/DP/DP_Ph3_SSN_Capacitor.h>
#include <dpsim-models/DP/DP_Ph3_SSN_Full_Serial_RLC.h>
#include <dpsim-models/DP/DP_Ph3_SSN_GridFormingInverter.h>
#include <dpsim-models/DP/DP_Ph3_SSN_ImpedanceLoad.h>
#include <dpsim-models/DP/DP_Ph3_SSN_InductionMotor.h>
#include <dpsim-models/DP/DP_Ph3_SSN_Inductor.h>
#include <dpsim-models/DP/DP_Ph3_SSN_PiLine.h>
#include <dpsim-models/DP/DP_Ph3_SSN_PiecewiseLinearInductor.h>
#include <dpsim-models/DP/DP_Ph3_SSN_Resistor.h>
#include <dpsim-models/DP/DP_Ph3_SSN_Switch.h>
#include <dpsim-models/DP/DP_Ph3_SSN_SynchronGenerator4Order.h>
#include <dpsim-models/DP/DP_Ph3_SSN_TheveninSource.h>
#include <dpsim-models/DP/DP_Ph3_SSN_Transformer.h>
#include <dpsim-models/DP/DP_Ph3_Switch.h>
#include <dpsim-models/DP/DP_Ph3_Transformer.h>
#include <dpsim-models/EMT/EMT_Ph3_AvVoltSourceInverterStateSpace.h>
#include <dpsim-models/EMT/EMT_Ph3_Capacitor.h>
#include <dpsim-models/EMT/EMT_Ph3_ControlledCurrentSource.h>
#include <dpsim-models/EMT/EMT_Ph3_ControlledVoltageSource.h>
#include <dpsim-models/EMT/EMT_Ph3_CurrentSource.h>
#include <dpsim-models/EMT/EMT_Ph3_Inductor.h>
#include <dpsim-models/EMT/EMT_Ph3_PQLoad.h>
#include <dpsim-models/EMT/EMT_Ph3_PiecewiseLinearInductor.h>
#include <dpsim-models/EMT/EMT_Ph3_Resistor.h>
#include <dpsim-models/EMT/EMT_Ph3_SSN_Capacitor.h>
#include <dpsim-models/EMT/EMT_Ph3_SSN_Full_Serial_RLC.h>
#include <dpsim-models/EMT/EMT_Ph3_SSN_GFL.h>
#include <dpsim-models/EMT/EMT_Ph3_SSN_GFL_Split.h>
#include <dpsim-models/EMT/EMT_Ph3_SSN_GFM.h>
#include <dpsim-models/EMT/EMT_Ph3_SSN_ImpedanceLoad.h>
#include <dpsim-models/EMT/EMT_Ph3_SSN_InductionMotor.h>
#include <dpsim-models/EMT/EMT_Ph3_SSN_Inductor.h>
#include <dpsim-models/EMT/EMT_Ph3_SSN_PiLine.h>
#include <dpsim-models/EMT/EMT_Ph3_SSN_Resistor.h>
#include <dpsim-models/EMT/EMT_Ph3_SSN_Switch.h>
#include <dpsim-models/EMT/EMT_Ph3_SSN_SynchronGenerator4Order.h>
#include <dpsim-models/EMT/EMT_Ph3_SSN_TheveninSource.h>
#include <dpsim-models/EMT/EMT_Ph3_SSN_Transformer.h>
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
#include <cctype>
#include <cmath>
#include <fstream>
#include <functional>
#include <limits>
#include <locale>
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
  QString modelKind;
  QString name;
};
struct LoadSpec {
  QString id, bus;
  Real activePower = 100e3;
  Real reactivePower = 50e3;
  QString modelKind;
  QVariantMap modelParameters;
  QString name;
};
struct CurrentSourceSpec {
  QString id, bus;
  Real activePower = 10e3;
  Real reactivePower = 5e3;
  bool controlled = false;
  QString name;
};
struct GeneratorSpec {
  QString id, bus;
  Real ratedPower = 100e3;
  Real activePower = 30e3;
  Real reactivePower = 0.0;
  Real voltage = 400.0;
  QString modelKind;
  QVariantMap modelParameters;
  QString name;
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
  QString modelKind;
  QString name;
};
struct ResistorSpec {
  QString id, from, to;
  Real resistance = 10.0;
  QString name;
};
struct PassiveSpec {
  QString id, kind, bus;
  Real value = 0.0;
  QVariantMap modelParameters;
  QString name;
};
struct ShuntSpec {
  QString id, bus;
  Real conductance = 0.0, susceptance = 0.0;
  QString name;
};
struct SwitchSpec {
  QString id, from, to;
  Real openResistance = 1e6, closedResistance = 1e-3;
  bool closed = true;
  QString name;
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
  QString sourceName;
  QString sourceKind = QStringLiteral("network-injection");
  QString plotBus;
  QString plotLine;
  Real voltage = 20e3;
  Real activePower = 100e3;
  Real reactivePower = 50e3;
  Real resistance = 0.05;
  Real frequency = kFrequency;
  Real sourceResistance = 0.001;
  Real timeStep = 0.0;
  Real duration = kDuration;
  bool logBusVoltages = true;
  bool logComponentCurrents = true;
  bool logPower = true;
  bool logDeviceState = true;
  bool logControllerStates = false;
  bool logVoltageRms = true;
  bool logVoltagePhases = true;
  bool logCurrentRms = false;
  bool logCurrentPhases = true;
};

struct PowerFlowBranchReference {
  std::size_t fromBus = 0;
  std::size_t toBus = 0;
  Attribute<Matrix>::Ptr activePower;
  Attribute<Matrix>::Ptr reactivePower;
};

using PowerFlowGeneratorMap =
    std::map<std::string, std::shared_ptr<SP::Ph1::SynchronGenerator>>;

QString safeName(const QString &value) {
  QString result;
  for (const QChar ch : value)
    result += ch.isLetterOrNumber() ? ch : QLatin1Char('_');
  return result;
}

QString configuredDisplayName(const QVariantMap &component) {
  const QString displayName =
      component.value(QStringLiteral("displayName")).toString().trimmed();
  return displayName.isEmpty()
             ? component.value(QStringLiteral("name")).toString().trimmed()
             : displayName;
}

CaseSpec parseCase(const QVariantMap &config) {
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
                   componentModelForDomain(entry.modelKind,
                                           QStringLiteral("DP")) ==
                       QStringLiteral("DP::Ph3::SSN::SynchronGenerator4Order");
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
  bool angleDegrees = false;
  bool finite = true;
  CsvDisplaySeries display;
};

struct RmsSignal {
  QString name;
  QString unit;
  double scale = 1.0;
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

QString busDisplayName(const CaseSpec &spec, const QString &id) {
  const auto bus =
      std::find_if(spec.buses.cbegin(), spec.buses.cend(),
                   [&id](const BusSpec &entry) { return entry.id == id; });
  return bus == spec.buses.cend()
             ? id
             : (bus->name.isEmpty() ? QStringLiteral("Bus") : bus->name);
}

QString componentDisplayName(const CaseSpec &spec, const QString &id) {
  if (id == spec.sourceId)
    return spec.sourceName.isEmpty() ? QStringLiteral("Grid source")
                                     : spec.sourceName;
  for (std::size_t i = 0; i < spec.lines.size(); ++i) {
    const auto &line = spec.lines[i];
    if (line.id == id)
      return line.name.isEmpty() ? QStringLiteral("Line %1–%2")
                                       .arg(busDisplayName(spec, line.from),
                                            busDisplayName(spec, line.to))
                                 : line.name;
  }
  for (std::size_t i = 0; i < spec.transformers.size(); ++i) {
    const auto &transformer = spec.transformers[i];
    if (transformer.id == id)
      return transformer.name.isEmpty()
                 ? QStringLiteral("Transformer %1–%2")
                       .arg(busDisplayName(spec, transformer.from),
                            busDisplayName(spec, transformer.to))
                 : transformer.name;
  }
  for (std::size_t i = 0; i < spec.loads.size(); ++i) {
    const auto &load = spec.loads[i];
    if (load.id == id)
      return load.name.isEmpty() ? QStringLiteral("Load %1 at %2")
                                       .arg(i + 1)
                                       .arg(busDisplayName(spec, load.bus))
                                 : load.name;
  }
  for (std::size_t i = 0; i < spec.generators.size(); ++i) {
    const auto &generator = spec.generators[i];
    if (generator.id == id)
      return generator.name.isEmpty()
                 ? QStringLiteral("Generator %1 at %2")
                       .arg(i + 1)
                       .arg(busDisplayName(spec, generator.bus))
                 : generator.name;
  }
  for (const auto &source : spec.currentSources)
    if (source.id == id)
      return source.name.isEmpty() ? QStringLiteral("Current source at %1")
                                         .arg(busDisplayName(spec, source.bus))
                                   : source.name;
  for (const auto &sw : spec.switches)
    if (sw.id == id)
      return sw.name.isEmpty() ? QStringLiteral("Switch %1–%2")
                                     .arg(busDisplayName(spec, sw.from),
                                          busDisplayName(spec, sw.to))
                               : sw.name;
  for (const auto &resistor : spec.resistors)
    if (resistor.id == id)
      return !resistor.name.isEmpty()
                 ? resistor.name
                 : (resistor.from.isEmpty()
                        ? QStringLiteral("Resistor at %1")
                              .arg(busDisplayName(spec, resistor.to))
                        : QStringLiteral("Resistor %1–%2")
                              .arg(busDisplayName(spec, resistor.from),
                                   busDisplayName(spec, resistor.to)));
  for (const auto &passive : spec.passives)
    if (passive.id == id)
      return passive.name.isEmpty()
                 ? QStringLiteral("%1 at %2")
                       .arg(passive.kind.contains(QStringLiteral("capacitor"),
                                                  Qt::CaseInsensitive)
                                ? QStringLiteral("Capacitor")
                                : QStringLiteral("Inductor"),
                            busDisplayName(spec, passive.bus))
                 : passive.name;
  for (const auto &shunt : spec.shunts)
    if (shunt.id == id)
      return shunt.name.isEmpty() ? QStringLiteral("Shunt at %1")
                                        .arg(busDisplayName(spec, shunt.bus))
                                  : shunt.name;
  return id;
}

QString humanReadableSignalName(const QString &rawName, const CaseSpec &spec,
                                bool magnitude) {
  QString name = rawName;
  if (name.endsWith(QStringLiteral(".re")) ||
      name.endsWith(QStringLiteral(".im")))
    name.chop(3);
  static const QStringList phases{QStringLiteral("A"), QStringLiteral("B"),
                                  QStringLiteral("C")};
  for (int phase = 0; phase < phases.size(); ++phase) {
    const QString suffix = QStringLiteral("_%1").arg(phase);
    if (name == QStringLiteral("i_") + spec.sourceId + suffix)
      return QStringLiteral("Current from Grid source · phase %1%2")
          .arg(phases[phase],
               magnitude ? QStringLiteral(" magnitude") : QString{});
    if (name == QStringLiteral("voltage") + suffix ||
        name == QStringLiteral("voltage") + suffix + QStringLiteral("_re") ||
        name == QStringLiteral("voltage") + suffix + QStringLiteral("_im"))
      return QStringLiteral("Voltage at %1 · phase %2%3")
          .arg(busDisplayName(spec, spec.plotBus), phases[phase],
               magnitude ? QStringLiteral(" magnitude") : QString{});
    if (name == QStringLiteral("current") + suffix ||
        name == QStringLiteral("current") + suffix + QStringLiteral("_re") ||
        name == QStringLiteral("current") + suffix + QStringLiteral("_im")) {
      const auto line = std::find_if(
          spec.lines.cbegin(), spec.lines.cend(),
          [&spec](const LineSpec &entry) { return entry.id == spec.plotLine; });
      const QString branch = line == spec.lines.cend()
                                 ? QStringLiteral("selected branch")
                                 : componentDisplayName(spec, line->id);
      return QStringLiteral("Current in %1 · phase %2%3")
          .arg(branch, phases[phase],
               magnitude ? QStringLiteral(" magnitude") : QString{});
    }
    for (const auto &bus : spec.buses) {
      const QString stem = QStringLiteral("v_") + bus.id + suffix;
      if (name == stem || name.startsWith(stem + QStringLiteral("_")))
        return QStringLiteral("Voltage at %1 · phase %2%3")
            .arg(busDisplayName(spec, bus.id), phases[phase],
                 magnitude ? QStringLiteral(" magnitude") : QString{});
    }
    const QString currentSuffix = suffix;
    for (const auto &line : spec.lines) {
      const QString stem = QStringLiteral("i_") + line.id + currentSuffix;
      if (name == stem || name.startsWith(stem + QStringLiteral("_")))
        return QStringLiteral("Current in %1 · phase %2%3")
            .arg(componentDisplayName(spec, line.id), phases[phase],
                 magnitude ? QStringLiteral(" magnitude") : QString{});
    }
    for (const auto &transformer : spec.transformers) {
      const QString stem =
          QStringLiteral("i_") + transformer.id + currentSuffix;
      if (name == stem || name.startsWith(stem + QStringLiteral("_")))
        return QStringLiteral("Current in %1 · phase %2%3")
            .arg(componentDisplayName(spec, transformer.id), phases[phase],
                 magnitude ? QStringLiteral(" magnitude") : QString{});
    }
    for (const auto &passive : spec.passives) {
      const QString stem = QStringLiteral("i_") + passive.id + suffix;
      if (name == stem || name.startsWith(stem + QStringLiteral("_")))
        return QStringLiteral("Current through %1 · phase %2%3")
            .arg(componentDisplayName(spec, passive.id), phases[phase],
                 magnitude ? QStringLiteral(" magnitude") : QString{});
    }
    for (const auto &resistor : spec.resistors) {
      const QString stem = QStringLiteral("i_") + resistor.id + suffix;
      if (name == stem || name.startsWith(stem + QStringLiteral("_")))
        return QStringLiteral("Current through %1 · phase %2%3")
            .arg(componentDisplayName(spec, resistor.id), phases[phase],
                 magnitude ? QStringLiteral(" magnitude") : QString{});
    }
    for (const auto &sw : spec.switches) {
      const QString stem = QStringLiteral("i_") + sw.id + suffix;
      if (name == stem || name.startsWith(stem + QStringLiteral("_")))
        return QStringLiteral("Current through %1 · phase %2%3")
            .arg(componentDisplayName(spec, sw.id), phases[phase],
                 magnitude ? QStringLiteral(" magnitude") : QString{});
    }
    for (const auto &shunt : spec.shunts) {
      const QString stem = QStringLiteral("i_") + shunt.id;
      if (name.startsWith(stem) && name.endsWith(suffix))
        return QStringLiteral("Current through %1 · phase %2%3")
            .arg(componentDisplayName(spec, shunt.id), phases[phase],
                 magnitude ? QStringLiteral(" magnitude") : QString{});
    }
    for (const auto &bus : spec.buses) {
      const QString stem = QStringLiteral("i_") + bus.id + currentSuffix;
      if (name == stem || name.startsWith(stem + QStringLiteral("_")))
        return QStringLiteral("Current at %1 · phase %2%3")
            .arg(busDisplayName(spec, bus.id), phases[phase],
                 magnitude ? QStringLiteral(" magnitude") : QString{});
    }
  }
  for (std::size_t i = 0; i < spec.loads.size(); ++i) {
    const auto &load = spec.loads[i];
    const QString suffix = QString::number(i + 1);
    const QString displayName = componentDisplayName(spec, load.id);
    if (name == QStringLiteral("p_load") + suffix)
      return QStringLiteral("Active power · %1").arg(displayName);
    if (name == QStringLiteral("q_load") + suffix)
      return QStringLiteral("Reactive power · %1").arg(displayName);
  }
  for (const auto &bus : spec.buses)
    if (name == QStringLiteral("v_") + bus.id)
      return QStringLiteral("Voltage at %1").arg(busDisplayName(spec, bus.id));
  for (const auto &load : spec.loads) {
    if (name == QStringLiteral("v_") + load.id ||
        name.startsWith(QStringLiteral("v_") + load.id + QLatin1Char('_')))
      return QStringLiteral("Voltage at %1 · %2")
          .arg(componentDisplayName(spec, load.id),
               busDisplayName(spec, load.bus));
  }
  for (const auto &load : spec.loads)
    if (name == QStringLiteral("i_") + load.id ||
        name.startsWith(QStringLiteral("i_") + load.id + QLatin1Char('_')))
      return QStringLiteral("Current in %1")
          .arg(componentDisplayName(spec, load.id));
  for (const auto &line : spec.lines)
    if (name == QStringLiteral("i_") + line.id ||
        name.startsWith(QStringLiteral("i_") + line.id + QLatin1Char('_')))
      return QStringLiteral("Current in %1")
          .arg(componentDisplayName(spec, line.id));
  for (const auto &transformer : spec.transformers)
    if (name == QStringLiteral("i_") + transformer.id ||
        name.startsWith(QStringLiteral("i_") + transformer.id +
                        QLatin1Char('_')))
      return QStringLiteral("Current in %1")
          .arg(componentDisplayName(spec, transformer.id));
  for (const auto &passive : spec.passives)
    if (name == QStringLiteral("i_") + passive.id ||
        name.startsWith(QStringLiteral("i_") + passive.id + QLatin1Char('_')))
      return QStringLiteral("Current through %1")
          .arg(componentDisplayName(spec, passive.id));
  for (const auto &resistor : spec.resistors)
    if (name == QStringLiteral("i_") + resistor.id ||
        name.startsWith(QStringLiteral("i_") + resistor.id + QLatin1Char('_')))
      return QStringLiteral("Current through %1")
          .arg(componentDisplayName(spec, resistor.id));
  for (const auto &sw : spec.switches)
    if (name == QStringLiteral("i_") + sw.id ||
        name.startsWith(QStringLiteral("i_") + sw.id + QLatin1Char('_')))
      return QStringLiteral("Current through %1")
          .arg(componentDisplayName(spec, sw.id));
  for (const auto &shunt : spec.shunts)
    if (name.startsWith(QStringLiteral("i_") + shunt.id))
      return QStringLiteral("Current through %1")
          .arg(componentDisplayName(spec, shunt.id));
  for (const auto &source : spec.currentSources)
    if (name == QStringLiteral("i_") + source.id ||
        name.startsWith(QStringLiteral("i_") + source.id + QLatin1Char('_')))
      return QStringLiteral("Current from %1")
          .arg(componentDisplayName(spec, source.id));
  for (const auto &load : spec.loads) {
    if (name == QStringLiteral("mechanical_speed_") + load.id)
      return QStringLiteral("Mechanical speed · %1")
          .arg(componentDisplayName(spec, load.id));
    if (name == QStringLiteral("slip_") + load.id)
      return QStringLiteral("Slip · %1")
          .arg(componentDisplayName(spec, load.id));
  }
  for (const auto &generator : spec.generators) {
    const QString displayName = componentDisplayName(spec, generator.id);
    for (int phase = 0; phase < phases.size(); ++phase) {
      const QString stem = QStringLiteral("i_") + generator.id +
                           QStringLiteral("_%1").arg(phase);
      if (name == stem || name.startsWith(stem + QLatin1Char('_')))
        return QStringLiteral("Current from %1 · phase %2%3")
            .arg(displayName, phases[phase],
                 magnitude ? QStringLiteral(" magnitude") : QString{});
    }
    if (name.startsWith(QStringLiteral("i_") + generator.id))
      return QStringLiteral("Current from %1").arg(displayName);
    if (name == QStringLiteral("p_") + generator.id + QStringLiteral("_inst") ||
        name == QStringLiteral("p_") + generator.id)
      return QStringLiteral("Active power · %1").arg(displayName);
    if (name == QStringLiteral("q_") + generator.id + QStringLiteral("_inst") ||
        name == QStringLiteral("q_") + generator.id)
      return QStringLiteral("Reactive power · %1").arg(displayName);
    if (name == QStringLiteral("frequency_") + generator.id)
      return QStringLiteral("Frequency · %1").arg(displayName);
    if (name == QStringLiteral("rotor_speed_pu_") + generator.id)
      return QStringLiteral("Rotor speed · %1").arg(displayName);
    if (name == QStringLiteral("omega_") + generator.id)
      return QStringLiteral("PLL angular speed · %1").arg(displayName);
  }
  for (const auto &bus : spec.buses)
    if (name == QStringLiteral("v_") + bus.id)
      return QStringLiteral("Voltage at %1").arg(busDisplayName(spec, bus.id));
  return rawName;
}

NetworkCsvResults readCsv(const QString &path, const CaseSpec &spec,
                          const QString &mode, Real step) {
  auto split = [](const std::string &row) {
    std::vector<std::string> cells;
    // DPsim's CSV writer uses a comma followed by padding spaces between
    // columns, while the active de_DE locale also uses a comma inside numeric
    // values. Split only on the padded column delimiter so decimal commas do
    // not turn every data row into twice as many cells as its header.
    std::size_t start = 0;
    while (start < row.size()) {
      std::size_t delimiter = row.find(',', start);
      while (delimiter != std::string::npos && delimiter + 1 < row.size() &&
             !std::isspace(static_cast<unsigned char>(row[delimiter + 1])))
        delimiter = row.find(',', delimiter + 1);
      std::string cell =
          row.substr(start, delimiter == std::string::npos ? std::string::npos
                                                           : delimiter - start);
      const auto first = cell.find_first_not_of(" \t\r\n"),
                 last = cell.find_last_not_of(" \t\r\n");
      if (first == std::string::npos) {
        cells.emplace_back();
      } else {
        cell = cell.substr(first, last - first + 1);
        std::replace(cell.begin(), cell.end(), ',', '.');
        cells.push_back(std::move(cell));
      }
      if (delimiter == std::string::npos)
        break;
      start = delimiter + 1;
      while (start < row.size() &&
             std::isspace(static_cast<unsigned char>(row[start])))
        ++start;
    }
    return cells;
  };
  const auto number = [](const std::string &cell) {
    std::istringstream input(cell);
    input.imbue(std::locale::classic());
    double value = std::numeric_limits<double>::quiet_NaN();
    input >> value;
    if (!input || input.peek() != std::char_traits<char>::eof())
      return std::numeric_limits<double>::quiet_NaN();
    return value;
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
      columnIndex(QStringLiteral("voltage_0.re")) < headers.size()
          ? columnIndex(QStringLiteral("voltage_0.re"))
          : (columnIndex(QStringLiteral("voltage_0")) < headers.size()
                 ? columnIndex(QStringLiteral("voltage_0"))
                 : columnIndex(QStringLiteral("voltage.re")));
  const std::size_t currentIndex =
      columnIndex(QStringLiteral("current_0.re")) < headers.size()
          ? columnIndex(QStringLiteral("current_0.re"))
          : (columnIndex(QStringLiteral("current_0")) < headers.size()
                 ? columnIndex(QStringLiteral("current_0"))
                 : columnIndex(QStringLiteral("current.re")));
  if (timeIndex >= headers.size())
    throw std::runtime_error("DPsim result CSV is missing the time signal.");

  qsizetype rowCount = 0;
  while (std::getline(input, line)) {
    const auto cells = split(line);
    if (cells.size() == headers.size() &&
        std::isfinite(number(cells[timeIndex])) &&
        (voltageIndex >= headers.size() ||
         std::isfinite(number(cells[voltageIndex]))) &&
        (currentIndex >= headers.size() ||
         std::isfinite(number(cells[currentIndex]))))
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
    const bool voltageValue = name.startsWith(QStringLiteral("v_")) ||
                              name.startsWith(QStringLiteral("voltage"));
    const bool currentValue = name.startsWith(QStringLiteral("i_")) ||
                              name.startsWith(QStringLiteral("current"));
    if ((voltageValue && !spec.logBusVoltages) ||
        (currentValue && !spec.logComponentCurrents))
      continue;
    QString phaseStem = name;
    if (phaseStem.endsWith(QStringLiteral(".re")) ||
        phaseStem.endsWith(QStringLiteral(".im")))
      phaseStem.chop(3);
    const bool phaseValue = phaseStem.endsWith(QStringLiteral("_0")) ||
                            phaseStem.endsWith(QStringLiteral("_1")) ||
                            phaseStem.endsWith(QStringLiteral("_2"));
    const bool voltagePhaseValue =
        phaseValue && (name.startsWith(QStringLiteral("v_")) ||
                       name.startsWith(QStringLiteral("voltage_")));
    const bool currentPhaseValue =
        phaseValue && (name.startsWith(QStringLiteral("i_")) ||
                       name.startsWith(QStringLiteral("current_")));
    if (phaseValue && ((voltagePhaseValue && !spec.logVoltagePhases) ||
                       (currentPhaseValue && !spec.logCurrentPhases)))
      continue;
    const bool powerValue = name.startsWith(QStringLiteral("p_")) ||
                            name.startsWith(QStringLiteral("q_")) ||
                            name.startsWith(QStringLiteral("active_power")) ||
                            name.startsWith(QStringLiteral("reactive_power"));
    if (powerValue && !spec.logPower)
      continue;
    const bool controllerStateValue =
        name.startsWith(QStringLiteral("controller_")) ||
        name.startsWith(QStringLiteral("state_"));
    if (controllerStateValue && !spec.logControllerStates)
      continue;
    const bool deviceStateValue =
        name.startsWith(QStringLiteral("frequency_")) ||
        name.startsWith(QStringLiteral("rotor_")) ||
        name.startsWith(QStringLiteral("mechanical_speed_")) ||
        name.startsWith(QStringLiteral("slip_")) ||
        name.startsWith(QStringLiteral("omega_")) ||
        name.startsWith(QStringLiteral("angle_")) ||
        name.startsWith(QStringLiteral("voltage_magnitude_"));
    if (deviceStateValue && !spec.logDeviceState)
      continue;
    QString label = name;
    QString unit;
    bool magnitude = false;
    bool addPhaseAngle = false;
    std::size_t otherColumn = column;
    if (name.endsWith(QStringLiteral(".re"))) {
      const QString otherName =
          name.left(name.size() - 3) + QStringLiteral(".im");
      const auto found =
          std::find(headers.begin(), headers.end(), otherName.toStdString());
      if (found != headers.end()) {
        magnitude = true;
        addPhaseAngle = mode == QStringLiteral("DP") &&
                        (name.startsWith(QStringLiteral("v_")) ||
                         name.startsWith(QStringLiteral("voltage")));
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
    else if (name.startsWith(QStringLiteral("mechanical_speed_")))
      unit = QStringLiteral("rad/s");
    else if (name.startsWith(QStringLiteral("omega_")))
      unit = QStringLiteral("rad/s");
    else if (name.startsWith(QStringLiteral("rotor_speed_pu_")) ||
             name.startsWith(QStringLiteral("slip_")))
      unit = QStringLiteral("pu");
    else if (name.startsWith(QStringLiteral("frequency_")))
      unit = QStringLiteral("Hz");
    label = humanReadableSignalName(name, spec, magnitude);
    LoggedSignal signal;
    signal.name = label;
    signal.unit = unit;
    signal.column = column;
    signal.otherColumn = otherColumn;
    signal.magnitude = magnitude;
    signal.display = CsvDisplaySeries(rowCount);
    loggedSignals.push_back(std::move(signal));
    if (addPhaseAngle) {
      LoggedSignal angleSignal;
      angleSignal.name = humanReadableSignalName(name, spec, true);
      const QString magnitudeSuffix = QStringLiteral(" magnitude");
      if (angleSignal.name.endsWith(magnitudeSuffix))
        angleSignal.name.chop(magnitudeSuffix.size());
      angleSignal.name += QStringLiteral(" angle");
      angleSignal.unit = QStringLiteral("deg");
      angleSignal.column = column;
      angleSignal.otherColumn = otherColumn;
      angleSignal.angleDegrees = true;
      angleSignal.display = CsvDisplaySeries(rowCount);
      loggedSignals.push_back(std::move(angleSignal));
    }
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
        spec.loads[i].modelKind == QStringLiteral("pq-load") ||
        spec.loads[i].modelKind == QStringLiteral("rx-load") ||
        spec.loads[i].modelKind == QStringLiteral("ssn-impedance-load") ||
        spec.loads[i].modelKind == QStringLiteral("ssn-induction-motor") ||
        eventMakesPq;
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
  const auto pIndices =
      spec.logPower ? columnIndices(pColumns) : std::vector<std::size_t>{};
  const auto qIndices =
      spec.logPower ? columnIndices(qColumns) : std::vector<std::size_t>{};
  const std::size_t voltageImaginaryIndex =
      columnIndex(QStringLiteral("voltage_0.im")) < headers.size()
          ? columnIndex(QStringLiteral("voltage_0.im"))
          : columnIndex(QStringLiteral("voltage.im"));
  const std::size_t currentImaginaryIndex =
      columnIndex(QStringLiteral("current_0.im")) < headers.size()
          ? columnIndex(QStringLiteral("current_0.im"))
          : columnIndex(QStringLiteral("current.im"));
  // The GUI's Frequency result is a measured dynamic quantity. Choose the
  // first generator whose SSN model logs frequency in Hz; nominal system
  // frequency is configuration, not a measurement.
  std::size_t frequencyIndex = headers.size();
  for (const auto &generator : spec.generators) {
    const std::size_t candidate =
        columnIndex(QStringLiteral("frequency_%1").arg(generator.id));
    if (candidate < headers.size()) {
      frequencyIndex = candidate;
      break;
    }
  }

  std::vector<RmsSignal> rmsSignals;
  if (mode == QStringLiteral("EMT") && step > 0.0 && spec.frequency > 0.0 &&
      ((spec.logBusVoltages && spec.logVoltageRms) ||
       (spec.logComponentCurrents && spec.logCurrentRms))) {
    const std::size_t windowSize = static_cast<std::size_t>(
        std::llround(1.0 / (static_cast<double>(spec.frequency) * step)));
    if (windowSize >= 2 && static_cast<qsizetype>(windowSize) <= rowCount) {
      const auto appendRms = [&](const QString &base, const QString &label,
                                 const QString &unit, double scale) {
        RmsSignal signal;
        signal.name = label;
        signal.unit = unit;
        signal.scale = scale;
        signal.windowSize = windowSize;
        signal.window.resize(windowSize);
        signal.display =
            CsvDisplaySeries(rowCount - static_cast<qsizetype>(windowSize) + 1);
        for (std::size_t phase = 0; phase < 3; ++phase) {
          const std::size_t index =
              columnIndex(base + QLatin1Char('_') + QString::number(phase));
          signal.columns[phase] = index;
          if (index >= headers.size())
            return;
        }
        rmsSignals.push_back(std::move(signal));
      };
      if (spec.logBusVoltages && spec.logVoltageRms) {
        for (const auto &bus : spec.buses) {
          if (bus.nominalVoltage <= 0.0)
            continue;
          const auto trailingNumber = [](const QString &text) {
            qsizetype start = text.size();
            while (start > 0 && text.at(start - 1).isDigit())
              --start;
            bool ok = false;
            const int value = text.mid(start).toInt(&ok);
            return ok ? value : 0;
          };
          const int nodeNumber =
              trailingNumber(bus.id) > 0
                  ? trailingNumber(bus.id)
                  : static_cast<int>(&bus - spec.buses.data()) + 1;
          const QString base = QStringLiteral("v_%1").arg(bus.id);
          appendRms(
              base,
              QStringLiteral("Voltage RMS · pu · Node %1").arg(nodeNumber),
              QStringLiteral("pu"), bus.nominalVoltage / std::sqrt(3.0));
        }
      }
      if (spec.logComponentCurrents && spec.logCurrentRms) {
        for (std::size_t column = 0; column < headers.size(); ++column) {
          const QString header = QString::fromStdString(headers[column]);
          if (!header.startsWith(QStringLiteral("i_")) ||
              !header.endsWith(QStringLiteral("_0")))
            continue;
          const QString base = header.left(header.size() - 2);
          appendRms(base,
                    QStringLiteral("Current RMS · A · %1")
                        .arg(humanReadableSignalName(header, spec, false)),
                    QStringLiteral("A"), 1.0);
        }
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
    if (!std::isfinite(time) ||
        (voltageIndex < headers.size() &&
         !std::isfinite(row[voltageIndex])) ||
        (currentIndex < headers.size() && !std::isfinite(row[currentIndex])))
      continue;

    result.time.push_back(time);
    double voltage = voltageIndex < headers.size() ? row[voltageIndex] : 0.0;
    double current = currentIndex < headers.size() ? row[currentIndex] : 0.0;
    if (mode == QStringLiteral("DP")) {
      if (voltageIndex < headers.size() && voltageImaginaryIndex < headers.size())
        voltage = std::hypot(voltage, row[voltageImaginaryIndex]);
      if (currentIndex < headers.size() &&
          currentImaginaryIndex < headers.size())
        current = std::hypot(current, row[currentImaginaryIndex]);
    }
    if (voltageIndex < headers.size())
      result.voltage.push_back(voltage);
    if (currentIndex < headers.size())
      result.current.push_back(current);
    if (!pIndices.empty())
      result.activePower.push_back(sumColumns(row, pIndices) / 1e6);
    if (!qIndices.empty())
      result.reactivePower.push_back(sumColumns(row, qIndices) / 1e6);
    if (spec.logDeviceState && frequencyIndex < headers.size())
      result.frequency.push_back(row[frequencyIndex]);

    for (auto &signal : loggedSignals) {
      const double value =
          signal.angleDegrees
              ? std::atan2(row[signal.otherColumn], row[signal.column]) *
                    180.0 / std::acos(-1.0)
              : (signal.magnitude
                     ? std::hypot(row[signal.column], row[signal.otherColumn])
                     : row[signal.column]);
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
        const double scaledRms = phaseRms / signal.scale;
        if (!std::isfinite(scaledRms))
          signal.finite = false;
        else
          signal.display.add(signal.outputCount, time, scaledRms);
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
    entry.insert(QStringLiteral("unit"), signal.unit);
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

SystemTopology makePowerFlow(
    const CaseSpec &spec, std::vector<SP::SimNode::Ptr> &nodes,
    PowerFlowGeneratorMap *generatorModels = nullptr,
    std::vector<PowerFlowBranchReference> *branchReferences = nullptr) {
  const auto requirePfModel = [](const QString &kind,
                                 const QString &expectedModel,
                                 const QString &componentId) {
    const QString registeredModel =
        componentModelForDomain(kind, QStringLiteral("PF"));
    if (registeredModel != expectedModel)
      throw std::invalid_argument("The PF builder for '" +
                                  componentId.toStdString() + "' expects '" +
                                  expectedModel.toStdString() +
                                  "', but the component registry selects '" +
                                  registeredModel.toStdString() + "'.");
  };
  for (const auto &bus : spec.buses)
    nodes.push_back(SP::SimNode::make(bus.id.toStdString(), PhaseType::Single));
  requirePfModel(spec.sourceKind, QStringLiteral("SP::Ph1::NetworkInjection"),
                 spec.sourceId);
  auto source = SP::Ph1::NetworkInjection::make("Slack", Logger::Level::off);
  source->setParameters(spec.voltage);
  source->setBaseVoltage(voltageForBus(spec, spec.sourceBus));
  source->modifyPowerFlowBusType(PowerflowBusType::VD);
  source->connect({nodes[indexFor(spec, spec.sourceBus)]});
  SystemComponentList components{source};
  for (const auto &lineSpec : spec.lines) {
    requirePfModel(lineSpec.modelKind, QStringLiteral("SP::Ph1::PiLine"),
                   lineSpec.id);
    auto line =
        SP::Ph1::PiLine::make(lineSpec.id.toStdString(), Logger::Level::off);
    Real seriesInductance = lineSpec.inductance;
    Real shuntCapacitance = lineSpec.capacitance;
    if (lineSpec.modelKind == QStringLiteral("ssn-rlc")) {
      const Real omega = 2.0 * std::acos(-1.0) * spec.frequency;
      const Real seriesReactance =
          omega * lineSpec.inductance - 1.0 / (omega * lineSpec.capacitance);
      seriesInductance = seriesReactance / omega;
      // At series resonance the PF equivalent is purely resistive. Keep a
      // signed near-zero inductance so SP::Ph1::Inductor has a finite value
      // while its reactance remains negligible relative to the resistance.
      if (std::abs(seriesInductance) < 1e-12)
        seriesInductance = std::copysign(1e-12, seriesInductance);
      shuntCapacitance = 0.0;
    }
    line->setParameters(lineSpec.resistance, seriesInductance, shuntCapacitance,
                        1e-6);
    line->setBaseVoltage(voltageForBus(spec, lineSpec.from));
    line->connect({nodes[indexFor(spec, lineSpec.from)],
                   nodes[indexFor(spec, lineSpec.to)]});
    if (branchReferences)
      branchReferences->push_back(
          {indexFor(spec, lineSpec.from), indexFor(spec, lineSpec.to),
           line->mActivePowerBranch, line->mReactivePowerBranch});
    components.push_back(line);
  }
  for (const auto &transformerSpec : spec.transformers) {
    requirePfModel(transformerSpec.modelKind,
                   QStringLiteral("SP::Ph1::Transformer"), transformerSpec.id);
    auto transformer = SP::Ph1::Transformer::make(
        transformerSpec.id.toStdString(), transformerSpec.id.toStdString(),
        Logger::Level::off, true);
    transformer->setParameters(
        transformerSpec.primaryVoltage, transformerSpec.secondaryVoltage,
        transformerSpec.ratedPower, transformerSpec.ratio,
        transformerSpec.phase, transformerSpec.resistance,
        transformerSpec.inductance);
    // SP::Ph1::Transformer defaults to its higher-voltage winding as the
    // reference side; use that same base here so imported tap-changing
    // transformers do not start with a lower-side base that Core has to
    // replace during per-unit initialization.
    transformer->setBaseVoltage(std::max(transformerSpec.primaryVoltage,
                                         transformerSpec.secondaryVoltage));
    transformer->setMagnetizingBranch(transformerSpec.noLoadCurrent,
                                      transformerSpec.noLoadLoss);
    transformer->connect({nodes[indexFor(spec, transformerSpec.from)],
                          nodes[indexFor(spec, transformerSpec.to)]});
    if (branchReferences)
      branchReferences->push_back({indexFor(spec, transformerSpec.from),
                                   indexFor(spec, transformerSpec.to),
                                   transformer->mActivePowerBranch,
                                   transformer->mReactivePowerBranch});
    components.push_back(transformer);
  }
  for (const auto &resistorSpec : spec.resistors) {
    if (!resistorSpec.from.isEmpty() && !resistorSpec.to.isEmpty()) {
      requirePfModel(QStringLiteral("resistive-branch"),
                     QStringLiteral("SP::Ph1::PiLine"), resistorSpec.id);
      auto branch = SP::Ph1::PiLine::make(resistorSpec.id.toStdString(),
                                          Logger::Level::off);
      branch->setParameters(resistorSpec.resistance, 1e-12, 1e-12, 1e-6);
      branch->setBaseVoltage(voltageForBus(spec, resistorSpec.from));
      branch->connect({nodes[indexFor(spec, resistorSpec.from)],
                       nodes[indexFor(spec, resistorSpec.to)]});
      components.push_back(branch);
    } else {
      requirePfModel(QStringLiteral("resistor"),
                     QStringLiteral("SP::Ph1::Shunt"), resistorSpec.id);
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
    requirePfModel(passive.kind, QStringLiteral("SP::Ph1::Shunt"), passive.id);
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
    requirePfModel(QStringLiteral("shunt"), QStringLiteral("SP::Ph1::Shunt"),
                   shuntSpec.id);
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
    requirePfModel(QStringLiteral("switch"), QStringLiteral("SP::Ph1::PiLine"),
                   sw.id);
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
    requirePfModel(generator.modelKind,
                   QStringLiteral("SP::Ph1::SynchronGenerator"), generator.id);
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
    requirePfModel(loadSpec.modelKind, QStringLiteral("SP::Ph1::Load"),
                   loadSpec.id);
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
  std::vector<PowerFlowBranchReference> branchReferences;
  SystemTopology system =
      makePowerFlow(spec, nodes, nullptr, &branchReferences);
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
  double maximumPowerMismatchPu = 0.0;
  double powerMismatchTolerancePu = 0.0;
  for (const auto &solver : simulation.solvers()) {
    const auto powerFlowSolver = std::dynamic_pointer_cast<PFSolver>(solver);
    if (!powerFlowSolver)
      continue;
    hasPowerFlowSolver = true;
    powerFlowConverged = powerFlowConverged && powerFlowSolver->converged();
    maximumPowerMismatchPu = std::max(
        maximumPowerMismatchPu, powerFlowSolver->maximumPowerMismatchPu());
    powerMismatchTolerancePu = std::max(
        powerMismatchTolerancePu, powerFlowSolver->powerMismatchTolerancePu());
  }
  QVariantList voltage, voltageAngleDeg, active, reactive, loadConsumption,
      labels, branchFlows;
  std::vector<double> loadByBus(spec.buses.size(), 0.0);
  for (const auto &load : spec.loads)
    loadByBus[indexFor(spec, load.bus)] += load.activePower;
  for (std::size_t i = 0; i < nodes.size(); ++i) {
    const double v =
        std::abs(nodes[i]->singleVoltage()) / spec.buses[i].nominalVoltage;
    const double angleDeg =
        std::arg(nodes[i]->singleVoltage()) * 180.0 / std::acos(-1.0);
    const Complex power = (**nodes[i]->mApparentPower)(0, 0);
    if (!std::isfinite(v) || v <= 0 || !std::isfinite(angleDeg) ||
        !std::isfinite(power.real()) || !std::isfinite(power.imag()))
      throw std::runtime_error("PF returned invalid bus results.");
    voltage.push_back(v);
    voltageAngleDeg.push_back(angleDeg);
    active.push_back(power.real() / 1e6);
    reactive.push_back(power.imag() / 1e6);
    loadConsumption.push_back(-loadByBus[i] / 1e6);
    labels.push_back(spec.buses[i].name);
  }
  using BranchKey = std::pair<int, int>;
  using BranchFlow = std::array<double, 4>;
  std::map<BranchKey, BranchFlow> branchFlowsByEndpoint;
  const auto busNumber = [](const QString &label) {
    qsizetype firstDigit = label.size();
    while (firstDigit > 0 && label.at(firstDigit - 1).isDigit())
      --firstDigit;
    bool ok = false;
    const int value = label.mid(firstDigit).toInt(&ok);
    return ok ? value : 0;
  };
  for (const auto &branch : branchReferences) {
    if (branch.activePower.isNull() || branch.reactivePower.isNull())
      throw std::runtime_error("PF omitted branch-flow attributes.");
    const int fromNumber = busNumber(spec.buses.at(branch.fromBus).name);
    const int toNumber = busNumber(spec.buses.at(branch.toBus).name);
    if (fromNumber <= 0 || toNumber <= 0 || fromNumber == toNumber)
      continue;
    const bool forward = fromNumber < toNumber;
    const BranchKey key{std::min(fromNumber, toNumber),
                        std::max(fromNumber, toNumber)};
    auto &flow = branchFlowsByEndpoint[key];
    const Matrix &activeFlow = **branch.activePower;
    const Matrix &reactiveFlow = **branch.reactivePower;
    const Eigen::Index fromTerminal = forward ? 0 : 1;
    const Eigen::Index toTerminal = forward ? 1 : 0;
    flow[0] += activeFlow.coeff(fromTerminal, 0) / 1e6;
    flow[1] += reactiveFlow.coeff(fromTerminal, 0) / 1e6;
    flow[2] += activeFlow.coeff(toTerminal, 0) / 1e6;
    flow[3] += reactiveFlow.coeff(toTerminal, 0) / 1e6;
  }
  for (const auto &[endpoints, flow] : branchFlowsByEndpoint)
    branchFlows.push_back(
        QVariantMap{{QStringLiteral("fromBusNumber"), endpoints.first},
                    {QStringLiteral("toBusNumber"), endpoints.second},
                    {QStringLiteral("pFromMw"), flow[0]},
                    {QStringLiteral("qFromMvar"), flow[1]},
                    {QStringLiteral("pToMw"), flow[2]},
                    {QStringLiteral("qToMvar"), flow[3]}});
  return {{"mode", "PF"},
          {"caseName", "Editable DPsim network"},
          {"xAxisLabel", "Bus number"},
          {"labels", labels},
          {"voltagePu", voltage},
          {"voltageAngleDeg", voltageAngleDeg},
          {"activePowerMw", active},
          {"reactivePowerMvar", reactive},
          {"branchFlows", branchFlows},
          {"loadConsumptionMw", loadConsumption},
          {"powerFlowMismatchPu", maximumPowerMismatchPu},
          {"powerFlowMismatchTolerancePu", powerMismatchTolerancePu},
          {"converged", hasPowerFlowSolver && powerFlowConverged}};
}

void validateDynamicSsnMappings(const CaseSpec &spec, const QString &domain) {
  const auto require = [&domain](const QString &kind,
                                 const QString &physicalType,
                                 const QString &componentId) {
    const QString model = componentModelForDomain(kind, domain);
    const bool isStateSpaceVsi =
        kind == QStringLiteral("vsi-state-space") &&
        ((domain == QStringLiteral("DP") &&
          model == QStringLiteral("DP::Ph3::AvVoltSourceInverterStateSpace")) ||
         (domain == QStringLiteral("EMT") &&
          model == QStringLiteral("EMT::Ph3::AvVoltSourceInverterStateSpace")));
    const bool isPiecewiseSsnInductor =
        kind == QStringLiteral("piecewise-linear-inductor") &&
        ((domain == QStringLiteral("DP") &&
          model == QStringLiteral("DP::Ph3::SSN::PiecewiseLinearInductor")) ||
         (domain == QStringLiteral("EMT") &&
          model == QStringLiteral("EMT::Ph3::PiecewiseLinearInductor")));
    const bool isSsnModel =
        isStateSpaceVsi || isPiecewiseSsnInductor ||
        (domain == QStringLiteral("DP")
             ? model.startsWith(QStringLiteral("DP::Ph3::SSN::"))
             : model.startsWith(QStringLiteral("EMT::Ph3::SSN")));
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
                   componentModelForDomain(item.modelKind,
                                           QStringLiteral("EMT")) ==
                       QStringLiteral("EMT::Ph3::SSN::SynchronGenerator4Order");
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

QVariantMap
runDynamicDpPh3(const CaseSpec &spec, const QString &logDir,
                const QString &name,
                const std::shared_ptr<std::atomic_bool> &stopRequested,
                const std::function<void(double)> &progress, Real step,
                Real duration, int stepCount, SystemTopology &pfSystem,
                const std::vector<SP::SimNode::Ptr> &pfNodes,
                const PowerFlowGeneratorMap &powerFlowGenerators,
                const QVariantMap &powerFlowInitialization) {
  if (spec.sourceKind != QStringLiteral("network-injection"))
    throw std::invalid_argument("Three-phase DP SSN runs require the "
                                "registered SSN grid-source model.");
  for (const auto &event : spec.events) {
    if (event.type == QStringLiteral("switch"))
      continue;
    const auto load = std::find_if(
        spec.loads.cbegin(), spec.loads.cend(),
        [&event](const LoadSpec &item) { return item.id == event.target; });
    const bool supportedLoadEvent =
        (event.type == QStringLiteral("load-step") ||
         event.type == QStringLiteral("setpoint")) &&
        load != spec.loads.cend() &&
        (event.parameter == QStringLiteral("activePowerW") ||
         event.parameter == QStringLiteral("reactivePowerVar")) &&
        componentModelForDomain(load->modelKind, QStringLiteral("DP")) ==
            QStringLiteral("DP::Ph3::SSN::ImpedanceLoad");
    if (supportedLoadEvent)
      continue;
    const bool supportedGfmSetpoint =
        event.type == QStringLiteral("setpoint") &&
        (event.parameter == QStringLiteral("activePowerW") ||
         event.parameter == QStringLiteral("reactivePowerVar")) &&
        std::any_of(spec.generators.cbegin(), spec.generators.cend(),
                    [&event](const GeneratorSpec &generator) {
                      return generator.id == event.target &&
                             generator.modelKind == QStringLiteral("ssn-gfm");
                    });
    const bool supportedGflSetpoint =
        event.type == QStringLiteral("setpoint") &&
        (event.parameter == QStringLiteral("activePowerW") ||
         event.parameter == QStringLiteral("reactivePowerVar")) &&
        std::any_of(spec.generators.cbegin(), spec.generators.cend(),
                    [&event](const GeneratorSpec &generator) {
                      return generator.id == event.target &&
                             generator.modelKind.startsWith(
                                 QStringLiteral("ssn-gfl"));
                    });
    const bool supportedSynchronousGeneratorSetpoint =
        event.type == QStringLiteral("setpoint") &&
        event.parameter == QStringLiteral("activePowerW") &&
        std::any_of(spec.generators.cbegin(), spec.generators.cend(),
                    [&event](const GeneratorSpec &generator) {
                      return generator.id == event.target &&
                             componentModelForDomain(generator.modelKind,
                                                     QStringLiteral("DP")) ==
                                 QStringLiteral(
                                     "DP::Ph3::SSN::SynchronGenerator4Order");
                    });
    if (!supportedGfmSetpoint && !supportedGflSetpoint &&
        !supportedSynchronousGeneratorSetpoint)
      throw std::invalid_argument(
          "Three-phase DP SSN supports switch, impedance-load P/Q, converter "
          "P/Q, and synchronous-generator mechanical-power events.");
  }

  std::vector<DP::SimNode::Ptr> nodes;
  for (const auto &bus : spec.buses)
    nodes.push_back(DP::SimNode::make(bus.id.toStdString(), PhaseType::ABC));

  if (componentModelForDomain(spec.sourceKind, QStringLiteral("DP")) !=
      QStringLiteral("DP::Ph3::SSN::TheveninSource"))
    throw std::invalid_argument(
        "The DP builder has no implementation for the registered grid-source "
        "model.");
  auto source = DP::Ph3::SSN::TheveninSource::make(spec.sourceId.toStdString(),
                                                   Logger::Level::off);
  const Complex sourceBusVoltage =
      pfNodes[indexFor(spec, spec.sourceBus)]->singleVoltage();
  const Complex sourceVoltage = RMS3PH_TO_PEAK1PH * sourceBusVoltage;
  source->setParameters(sourceVoltage, spec.frequency, spec.sourceResistance);
  source->connect({DP::SimNode::GND, nodes[indexFor(spec, spec.sourceBus)]});

  SystemComponentList components{source};
  std::vector<SimPowerComp<Complex>::Ptr> lines;
  std::vector<SimPowerComp<Complex>::Ptr> resistors;
  std::vector<std::shared_ptr<DP::Ph3::SSN::ImpedanceLoad>> loads;
  std::vector<std::shared_ptr<DP::Ph3::SSN::InductionMotor>> inductionMotors;
  std::vector<std::shared_ptr<DP::Ph3::SSN::GridFormingInverter>>
      gridFormingConverters;
  std::vector<std::shared_ptr<DP::Ph3::SSN::GridFollowingInverter>>
      gridFollowingConverters;
  std::vector<std::shared_ptr<DP::Ph3::AvVoltSourceInverterStateSpace>>
      stateSpaceGridFollowingConverters;
  std::vector<std::shared_ptr<DP::Ph3::SSN::SynchronGenerator4Order>>
      generators;
  std::vector<std::shared_ptr<DP::Ph3::SSN::Switch>> switches;
  std::vector<SimPowerComp<Complex>::Ptr> transformers;

  for (const auto &lineSpec : spec.lines) {
    const QString model =
        componentModelForDomain(lineSpec.modelKind, QStringLiteral("DP"));
    const Matrix r = lineSpec.resistance * Matrix::Identity(3, 3);
    const Matrix l = lineSpec.inductance * Matrix::Identity(3, 3);
    const Matrix c = lineSpec.capacitance * Matrix::Identity(3, 3);
    SimPowerComp<Complex>::Ptr line;
    if (model == QStringLiteral("DP::Ph3::SSN::Full_Serial_RLC")) {
      auto ssnLine = DP::Ph3::SSN::Full_Serial_RLC::make(
          lineSpec.id.toStdString(), Logger::Level::off);
      ssnLine->setParameters(r, l, c);
      line = ssnLine;
    } else if (model == QStringLiteral("DP::Ph3::SSN::PiLine")) {
      auto ssnLine = DP::Ph3::SSN::PiLine::make(lineSpec.id.toStdString(),
                                                Logger::Level::off);
      ssnLine->setParameters(r, l, c, 1e-6 * Matrix::Identity(3, 3));
      line = ssnLine;
    } else {
      throw std::invalid_argument(
          "No registered three-phase DP SSN line model for " +
          lineSpec.id.toStdString() + ".");
    }
    line->connect({nodes[indexFor(spec, lineSpec.from)],
                   nodes[indexFor(spec, lineSpec.to)]});
    components.push_back(line);
    lines.push_back(line);
  }

  for (const auto &transformerSpec : spec.transformers) {
    const QString model = componentModelForDomain(transformerSpec.modelKind,
                                                  QStringLiteral("DP"));
    SimPowerComp<Complex>::Ptr transformer;
    if (model == QStringLiteral("DP::Ph3::SSN::Transformer")) {
      auto ssnTransformer = DP::Ph3::SSN::Transformer::make(
          transformerSpec.id.toStdString(), transformerSpec.id.toStdString(),
          Logger::Level::off, true);
      ssnTransformer->setParameters(
          transformerSpec.primaryVoltage, transformerSpec.secondaryVoltage,
          transformerSpec.ratedPower, transformerSpec.ratio,
          transformerSpec.phase,
          transformerSpec.resistance * Matrix::Identity(3, 3),
          transformerSpec.inductance * Matrix::Identity(3, 3));
      ssnTransformer->setMagnetizingBranch(transformerSpec.noLoadCurrent,
                                           transformerSpec.noLoadLoss);
      transformer = ssnTransformer;
    } else {
      throw std::invalid_argument(
          "No registered three-phase DP SSN transformer model for " +
          transformerSpec.id.toStdString() + ".");
    }
    transformer->connect({nodes[indexFor(spec, transformerSpec.from)],
                          nodes[indexFor(spec, transformerSpec.to)]});
    components.push_back(transformer);
    transformers.push_back(transformer);
  }

  for (const auto &resistorSpec : spec.resistors) {
    if (componentModelForDomain(QStringLiteral("resistor"),
                                QStringLiteral("DP")) !=
        QStringLiteral("DP::Ph3::SSN::Resistor"))
      throw std::invalid_argument(
          "The DP builder has no implementation for the registered resistor "
          "model.");
    auto resistor = DP::Ph3::SSN::Resistor::make(resistorSpec.id.toStdString(),
                                                 Logger::Level::off);
    resistor->setParameters(resistorSpec.resistance * Matrix::Identity(3, 3));
    resistor->connect(
        {resistorSpec.from.isEmpty() ? DP::SimNode::GND
                                     : nodes[indexFor(spec, resistorSpec.from)],
         resistorSpec.to.isEmpty() ? DP::SimNode::GND
                                   : nodes[indexFor(spec, resistorSpec.to)]});
    components.push_back(resistor);
    resistors.push_back(resistor);
  }

  for (const auto &passive : spec.passives) {
    const QString model =
        componentModelForDomain(passive.kind, QStringLiteral("DP"));
    const bool capacitor =
        passive.kind.contains(QStringLiteral("capacitor"), Qt::CaseInsensitive);
    if (capacitor && model == QStringLiteral("DP::Ph3::SSN::Capacitor")) {
      auto component = DP::Ph3::SSN::Capacitor::make(passive.id.toStdString(),
                                                     Logger::Level::off);
      component->setParameters(passive.value * Matrix::Identity(3, 3));
      component->connect(
          {nodes[indexFor(spec, passive.bus)], DP::SimNode::GND});
      components.push_back(component);
    } else if (capacitor) {
      throw std::invalid_argument(
          "No registered three-phase DP SSN capacitor model for " +
          passive.id.toStdString() + ".");
    } else if (model ==
               QStringLiteral("DP::Ph3::SSN::PiecewiseLinearInductor")) {
      const QVariantMap &p = passive.modelParameters;
      const Real inductance =
          p.value(QStringLiteral("inductanceH"), 0.01).toDouble();
      const Real kneeCurrent =
          p.value(QStringLiteral("kneeCurrentA"), 100.0).toDouble();
      const Real saturationCurrent =
          p.value(QStringLiteral("saturationCurrentA"), 200.0).toDouble();
      const Real saturationInductance =
          p.value(QStringLiteral("saturationInductanceH"), 0.001).toDouble();
      const Real kneeFlux = inductance * kneeCurrent;
      const Real saturationFlux =
          kneeFlux + saturationInductance * (saturationCurrent - kneeCurrent);
      auto component = DP::Ph3::SSN::PiecewiseLinearInductor::make(
          passive.id.toStdString(), Logger::Level::off);
      component->setParameters(spec.frequency, {0.0, kneeFlux, saturationFlux},
                               {0.0, kneeCurrent, saturationCurrent});
      component->connect(
          {nodes[indexFor(spec, passive.bus)], DP::SimNode::GND});
      components.push_back(component);
    } else if (model == QStringLiteral("DP::Ph3::SSN::Inductor")) {
      auto component = DP::Ph3::SSN::Inductor::make(passive.id.toStdString(),
                                                    Logger::Level::off);
      component->setParameters(passive.value * Matrix::Identity(3, 3));
      component->connect(
          {nodes[indexFor(spec, passive.bus)], DP::SimNode::GND});
      components.push_back(component);
    } else {
      throw std::invalid_argument(
          "No registered three-phase DP SSN inductor model for " +
          passive.id.toStdString() + ".");
    }
  }

  for (const auto &loadSpec : spec.loads) {
    const QString dpSsnModel =
        componentModelForDomain(loadSpec.modelKind, QStringLiteral("DP"));
    if (dpSsnModel == QStringLiteral("DP::Ph3::SSN::InductionMotor")) {
      const QVariantMap &p = loadSpec.modelParameters;
      auto motor = DP::Ph3::SSN::InductionMotor::make(loadSpec.id.toStdString(),
                                                      Logger::Level::off);
      motor->setParameters(
          spec.frequency, p.value(QStringLiteral("polePairs"), 2).toInt(),
          p.value(QStringLiteral("statorResistanceOhm"), 2.0).toDouble(),
          p.value(QStringLiteral("rotorResistanceOhm"), 1.5).toDouble(),
          p.value(QStringLiteral("statorInductanceH"), 0.16).toDouble(),
          p.value(QStringLiteral("rotorInductanceH"), 0.16).toDouble(),
          p.value(QStringLiteral("mutualInductanceH"), 0.15).toDouble(),
          p.value(QStringLiteral("rotorInertiaKgM2"), 0.05).toDouble(),
          p.value(QStringLiteral("mechanicalDampingNmS"), 0.003).toDouble());
      motor->connect({DP::SimNode::GND, nodes[indexFor(spec, loadSpec.bus)]});
      components.push_back(motor);
      inductionMotors.push_back(motor);
      loads.push_back(nullptr);
    } else if (dpSsnModel == QStringLiteral("DP::Ph3::SSN::ImpedanceLoad")) {
      auto load = DP::Ph3::SSN::ImpedanceLoad::make(loadSpec.id.toStdString(),
                                                    Logger::Level::off);
      load->setParameters(loadSpec.activePower, loadSpec.reactivePower,
                          voltageForBus(spec, loadSpec.bus));
      load->connect({nodes[indexFor(spec, loadSpec.bus)]});
      components.push_back(load);
      loads.push_back(load);
      inductionMotors.push_back(nullptr);
    } else {
      throw std::invalid_argument(
          "No registered three-phase DP SSN load model for " +
          loadSpec.id.toStdString() + ".");
    }
  }

  for (const auto &generatorSpec : spec.generators) {
    const auto pfGenerator =
        powerFlowGenerators.find(generatorSpec.id.toStdString());
    if (pfGenerator == powerFlowGenerators.end())
      throw std::runtime_error(
          "Power-flow initialization did not create a solved model for " +
          generatorSpec.id.toStdString() + ".");
    const QVariantMap &parameters = generatorSpec.modelParameters;
    const QString dpSsnModel =
        componentModelForDomain(generatorSpec.modelKind, QStringLiteral("DP"));
    if (dpSsnModel == QStringLiteral("DP::Ph3::SSN::GridFormingInverter")) {
      const Real nominalPeakPhaseVoltage =
          std::sqrt(2.0 / 3.0) * generatorSpec.voltage;
      const GfmPhysicalParameters gfm =
          scaleGfmParameters(parameters, generatorSpec.voltage,
                             generatorSpec.ratedPower, spec.frequency);
      const Real bandwidthConversion = 2.0 * std::acos(-1.0);
      const Real voltageBandwidthRadPerSecond =
          bandwidthConversion * parameters
                                    .value(QStringLiteral("voltageBandwidthHz"),
                                           200.0 / bandwidthConversion)
                                    .toDouble();
      const Real currentBandwidthRadPerSecond =
          bandwidthConversion * parameters
                                    .value(QStringLiteral("currentBandwidthHz"),
                                           1683.0 / bandwidthConversion)
                                    .toDouble();
      const Real controllerDamping =
          parameters
              .value(QStringLiteral("controllerDamping"), 1.0 / std::sqrt(2.0))
              .toDouble();
      auto converter = DP::Ph3::SSN::GridFormingInverter::make(
          generatorSpec.id.toStdString(), Logger::Level::off);
      converter->setParameters(
          gfm.filterInductanceH, gfm.filterCapacitanceF,
          gfm.filterResistanceOhm, gfm.converterResistanceOhm,
          nominalPeakPhaseVoltage, spec.frequency, generatorSpec.activePower,
          pfGenerator->second->getApparentPower().imag(),
          gfm.virtualInertiaKgM2, gfm.dampingCoefficient,
          parameters.value(QStringLiteral("voltageDroopGain"), 1.0 / 15.0)
              .toDouble(),
          parameters.value(QStringLiteral("reactiveIntegralGain"), 0.3)
              .toDouble(),
          2.0 * controllerDamping * voltageBandwidthRadPerSecond *
              gfm.filterCapacitanceF,
          voltageBandwidthRadPerSecond * voltageBandwidthRadPerSecond *
              gfm.filterCapacitanceF,
          currentBandwidthRadPerSecond * gfm.filterInductanceH,
          currentBandwidthRadPerSecond * gfm.filterResistanceOhm, 15.0, 100.0,
          2.0 * std::acos(-1.0) * 20e3 / 1.5);
      converter->setGridCurrentFeedforward(
          parameters.value(QStringLiteral("gridCurrentFeedforward"), 0.0)
              .toDouble());
      converter->setVirtualImpedance(
          parameters.value(QStringLiteral("virtualResistanceOhm"), 0.0)
              .toDouble(),
          parameters.value(QStringLiteral("virtualReactanceOhm"), 0.0)
              .toDouble());
      converter->setReactivePowerDroop(
          gfm.reactivePowerDroopVoltsPerVar,
          2.0 * std::acos(-1.0) *
              parameters.value(QStringLiteral("reactiveDroopCutoffHz"), 10.0)
                  .toDouble());
      converter->connect(
          {DP::SimNode::GND, nodes[indexFor(spec, generatorSpec.bus)]});
      components.push_back(converter);
      gridFormingConverters.push_back(converter);
      continue;
    }
    if (dpSsnModel == QStringLiteral("DP::Ph3::SSN::GridFollowingInverter")) {
      const auto value = [&parameters](const QString &key, Real fallback) {
        return parameters.value(key, fallback).toDouble();
      };
      auto converter = DP::Ph3::SSN::GridFollowingInverter::make(
          generatorSpec.id.toStdString(), Logger::Level::off);
      converter->setParameters(
          value(QStringLiteral("filterInductanceH"), 2e-3),
          value(QStringLiteral("filterCapacitanceF"), 10e-6),
          value(QStringLiteral("filterResistanceOhm"), 0.2),
          value(QStringLiteral("couplingResistanceOhm"), 0.2), spec.frequency,
          value(QStringLiteral("pllKp"), 0.1),
          value(QStringLiteral("pllKi"), 10.0),
          value(QStringLiteral("powerFilterCutoffHz"), 20.0) * 2.0 *
              std::acos(-1.0),
          generatorSpec.activePower,
          pfGenerator->second->getApparentPower().imag(),
          value(QStringLiteral("powerKp"), 1e-3),
          value(QStringLiteral("powerKi"), 0.1),
          value(QStringLiteral("currentKp"), 0.2),
          value(QStringLiteral("currentKi"), 100.0));
      converter->connect(
          {DP::SimNode::GND, nodes[indexFor(spec, generatorSpec.bus)]});
      components.push_back(converter);
      gridFollowingConverters.push_back(converter);
      continue;
    }
    if (dpSsnModel ==
        QStringLiteral("DP::Ph3::AvVoltSourceInverterStateSpace")) {
      const auto value = [&parameters](const QString &key, Real fallback) {
        return parameters.value(key, fallback).toDouble();
      };
      auto converter = DP::Ph3::AvVoltSourceInverterStateSpace::make(
          generatorSpec.id.toStdString(), Logger::Level::off);
      converter->setParameters(
          value(QStringLiteral("filterInductanceH"), 2e-3),
          value(QStringLiteral("filterCapacitanceF"), 10e-6),
          value(QStringLiteral("filterResistanceOhm"), 0.2),
          value(QStringLiteral("couplingResistanceOhm"), 0.2),
          2.0 * std::acos(-1.0) * spec.frequency,
          value(QStringLiteral("pllKp"), 0.25),
          value(QStringLiteral("pllKi"), 0.2),
          value(QStringLiteral("powerFilterCutoffHz"), spec.frequency) * 2.0 *
              std::acos(-1.0),
          generatorSpec.activePower,
          pfGenerator->second->getApparentPower().imag(),
          value(QStringLiteral("powerKp"), 0.05),
          value(QStringLiteral("powerKi"), 0.2),
          value(QStringLiteral("currentKp"), 0.25),
          value(QStringLiteral("currentKi"), 1.0));
      converter->connect(
          {DP::SimNode::GND, nodes[indexFor(spec, generatorSpec.bus)]});
      components.push_back(converter);
      stateSpaceGridFollowingConverters.push_back(converter);
      continue;
    }
    if (dpSsnModel != QStringLiteral("DP::Ph3::SSN::SynchronGenerator4Order"))
      throw std::invalid_argument(
          "No registered three-phase DP SSN generator model for " +
          generatorSpec.id.toStdString() + ".");
    const Real nominalPower = generatorSpec.ratedPower;
    const Real nominalVoltage = generatorSpec.voltage;
    const Real inertia =
        parameters.value(QStringLiteral("inertiaSeconds"), 3.5).toDouble();
    const Real resistance =
        parameters.value(QStringLiteral("resistancePu"), 0.003).toDouble();
    const Real xdTransient =
        parameters.value(QStringLiteral("xdTransientPu"), 0.3).toDouble();
    const Real xqTransient =
        parameters.value(QStringLiteral("xqTransientPu"), 0.55).toDouble();
    const Real xd = parameters.value(QStringLiteral("xdPu"), 1.8).toDouble();
    const Real xq = parameters.value(QStringLiteral("xqPu"), 1.7).toDouble();
    const Real td0Transient =
        parameters.value(QStringLiteral("td0TransientSeconds"), 8.0).toDouble();
    const Real tq0Transient =
        parameters.value(QStringLiteral("tq0TransientSeconds"), 0.4).toDouble();
    const Real damping =
        parameters.value(QStringLiteral("dampingPu"), 1.0).toDouble();
    auto generator = DP::Ph3::SSN::SynchronGenerator4Order::make(
        generatorSpec.id.toStdString(), Logger::Level::off);
    generator->setParametersOperationalPerUnit(
        nominalPower, nominalVoltage, spec.frequency, inertia, resistance,
        xdTransient, xqTransient, xd, xq, td0Transient, tq0Transient, damping);
    const Complex pfVoltage =
        pfNodes[indexFor(spec, generatorSpec.bus)]->singleVoltage();
    const Complex pfPower = pfGenerator->second->getApparentPower();
    const Real basePhasePeakVoltage = nominalVoltage * std::sqrt(2.0 / 3.0);
    generator->setPowerflowInitialValues(
        pfPower.real() / nominalPower, pfPower.imag() / nominalPower,
        std::abs(pfVoltage) * RMS3PH_TO_PEAK1PH / basePhasePeakVoltage,
        std::arg(pfVoltage));
    generator->connect(
        {DP::SimNode::GND, nodes[indexFor(spec, generatorSpec.bus)]});
    components.push_back(generator);
    generators.push_back(generator);
  }

  for (const auto &switchSpec : spec.switches) {
    if (componentModelForDomain(QStringLiteral("switch"),
                                QStringLiteral("DP")) !=
        QStringLiteral("DP::Ph3::SSN::Switch"))
      throw std::invalid_argument(
          "The DP builder has no implementation for the registered switch "
          "model.");
    auto component = DP::Ph3::SSN::Switch::make(switchSpec.id.toStdString(),
                                                Logger::Level::off);
    component->setParameters(switchSpec.openResistance * Matrix::Identity(3, 3),
                             switchSpec.closedResistance *
                                 Matrix::Identity(3, 3),
                             switchSpec.closed);
    component->connect({nodes[indexFor(spec, switchSpec.from)],
                        nodes[indexFor(spec, switchSpec.to)]});
    components.push_back(component);
    switches.push_back(component);
  }

  const Real omega = 2.0 * std::acos(-1.0) * spec.frequency;
  for (const auto &shuntSpec : spec.shunts) {
    if (shuntSpec.conductance > 0.0) {
      auto resistor = DP::Ph3::SSN::Resistor::make(
          shuntSpec.id.toStdString() + "_G", Logger::Level::off);
      resistor->setParameters(Matrix::Identity(3, 3) / shuntSpec.conductance);
      resistor->connect(
          {nodes[indexFor(spec, shuntSpec.bus)], DP::SimNode::GND});
      components.push_back(resistor);
      resistors.push_back(resistor);
    }
    if (shuntSpec.susceptance > 0.0) {
      auto capacitor = DP::Ph3::SSN::Capacitor::make(
          shuntSpec.id.toStdString() + "_B", Logger::Level::off);
      capacitor->setParameters(Matrix::Identity(3, 3) *
                               (shuntSpec.susceptance / omega));
      capacitor->connect(
          {nodes[indexFor(spec, shuntSpec.bus)], DP::SimNode::GND});
      components.push_back(capacitor);
    } else if (shuntSpec.susceptance < 0.0) {
      auto inductor = DP::Ph3::SSN::Inductor::make(
          shuntSpec.id.toStdString() + "_B", Logger::Level::off);
      inductor->setParameters(Matrix::Identity(3, 3) *
                              (-1.0 / (omega * shuntSpec.susceptance)));
      inductor->connect(
          {nodes[indexFor(spec, shuntSpec.bus)], DP::SimNode::GND});
      components.push_back(inductor);
    }
  }

  SystemTopology system(spec.frequency,
                        SystemNodeList(nodes.begin(), nodes.end()), components);
  system.initWithPowerflow(pfSystem, Domain::DP);
  auto logger = DataLogger::make(name.toStdString());
  const std::size_t plotIndex = indexFor(spec, spec.plotBus);
  if (spec.logBusVoltages)
    logger->logAttribute("voltage", nodes[plotIndex]->attribute("v"));
  if (spec.logBusVoltages)
    for (std::size_t i = 0; i < nodes.size(); ++i)
      logger->logAttribute("v_" + spec.buses[i].id.toStdString(),
                           nodes[i]->attribute("v"));
  if (spec.logComponentCurrents)
    for (const auto &component : components)
      logger->logAttribute("i_" + component->name(),
                           component->attribute("i_intf"));
  if (spec.logComponentCurrents && !spec.plotLine.isEmpty()) {
    const auto lineIndex = static_cast<std::size_t>(std::distance(
        spec.lines.begin(), std::find_if(spec.lines.begin(), spec.lines.end(),
                                         [&spec](const LineSpec &item) {
                                           return item.id == spec.plotLine;
                                         })));
    if (lineIndex < lines.size())
      logger->logAttribute("current", lines[lineIndex]->attribute("i_intf"));
  } else if (spec.logComponentCurrents && !lines.empty()) {
    logger->logAttribute("current", lines.front()->attribute("i_intf"));
  } else if (spec.logComponentCurrents && !transformers.empty()) {
    logger->logAttribute("current", transformers.front()->attribute("i_intf"));
  } else if (spec.logComponentCurrents && !resistors.empty()) {
    logger->logAttribute("current", resistors.front()->attribute("i_intf"));
  }
  for (std::size_t i = 0; i < loads.size(); ++i) {
    const auto suffix = std::to_string(i + 1);
    if (inductionMotors[i]) {
      if (spec.logPower) {
        logger->logAttribute("p_load" + suffix,
                             inductionMotors[i]->attribute("active_power"));
        logger->logAttribute("q_load" + suffix,
                             inductionMotors[i]->attribute("reactive_power"));
      }
      if (spec.logDeviceState) {
        logger->logAttribute("mechanical_speed_" + inductionMotors[i]->name(),
                             inductionMotors[i]->attribute("mechanical_speed"));
        logger->logAttribute("slip_" + inductionMotors[i]->name(),
                             inductionMotors[i]->attribute("slip"));
      }
      continue;
    }
    if (!loads[i])
      continue;
    if (spec.logPower) {
      logger->logAttribute("p_load" + suffix, loads[i]->mActivePowerAttribute);
      logger->logAttribute("q_load" + suffix,
                           loads[i]->mReactivePowerAttribute);
    }
    if (spec.logComponentCurrents)
      logger->logAttribute("i_" + loads[i]->name(),
                           loads[i]->attribute("i_intf"));
    if (spec.logBusVoltages)
      logger->logAttribute("v_" + loads[i]->name(),
                           loads[i]->attribute("v_intf"));
  }
  for (const auto &converter : gridFormingConverters) {
    if (spec.logControllerStates) {
      for (const std::string &state :
           {"p_filtered_W", "q_filtered_var", "omega_rad_per_s", "theta_rad",
            "voltage_magnitude_V", "voltage_integrator_d_Vs",
            "voltage_integrator_q_Vs", "current_integrator_d_As",
            "current_integrator_q_As", "delay_voltage_d_V",
            "delay_voltage_q_V"})
        logger->logAttribute("controller_" + converter->name() + "_" + state,
                             converter->attribute("state_" + state));
    }
    if (spec.logPower) {
      logger->logAttribute("p_" + converter->name() + "_inst",
                           converter->attribute("active_power"));
      logger->logAttribute("q_" + converter->name() + "_inst",
                           converter->attribute("reactive_power"));
      logger->logAttribute("p_filtered_" + converter->name(),
                           converter->attribute("active_power_filtered"));
      logger->logAttribute("q_filtered_" + converter->name(),
                           converter->attribute("reactive_power_filtered"));
    }
    if (spec.logDeviceState) {
      logger->logAttribute("frequency_" + converter->name(),
                           converter->attribute("grid_frequency"));
      logger->logAttribute("angle_" + converter->name(),
                           converter->attribute("angle_deviation"));
      logger->logAttribute("voltage_magnitude_" + converter->name(),
                           converter->attribute("voltage_magnitude"));
    }
  }
  for (const auto &converter : gridFollowingConverters) {
    if (spec.logControllerStates) {
      for (const std::string &state :
           {"theta_pll_rad", "pll_integrator", "p_filtered_W", "q_filtered_var",
            "active_power_integrator", "reactive_power_integrator",
            "current_d_integrator", "current_q_integrator"})
        logger->logAttribute("controller_" + converter->name() + "_" + state,
                             converter->attribute("state_" + state));
    }
    if (spec.logPower) {
      logger->logAttribute("p_" + converter->name() + "_inst",
                           converter->attribute("active_power"));
      logger->logAttribute("q_" + converter->name() + "_inst",
                           converter->attribute("reactive_power"));
    }
    if (spec.logDeviceState)
      logger->logAttribute("frequency_" + converter->name(),
                           converter->attribute("grid_frequency"));
  }
  for (const auto &converter : stateSpaceGridFollowingConverters) {
    if (spec.logPower) {
      logger->logAttribute("p_" + converter->name() + "_inst",
                           converter->attribute("p_inst"));
      logger->logAttribute("q_" + converter->name() + "_inst",
                           converter->attribute("q_inst"));
    }
    if (spec.logDeviceState)
      logger->logAttribute("omega_" + converter->name(),
                           converter->attribute("omega_pll"));
  }
  for (const auto &generator : generators) {
    if (spec.logDeviceState) {
      logger->logAttribute("frequency_" + generator->name(),
                           generator->attribute("rotor_frequency_hz"));
      logger->logAttribute("rotor_speed_pu_" + generator->name(),
                           generator->attribute("rotor_speed_pu"));
    }
  }
  Simulation simulation(name.toStdString(), Logger::Level::off);
  simulation.setSystem(system);
  simulation.setDomain(Domain::DP);
  simulation.setSolverType(Solver::Type::MNA);
  simulation.setTimeStep(step);
  simulation.setFinalTime(duration);
  simulation.addLogger(logger);
  for (const auto &event : spec.events) {
    if (event.type == QStringLiteral("setpoint")) {
      const auto converter = std::find_if(
          gridFormingConverters.cbegin(), gridFormingConverters.cend(),
          [&event](const auto &component) {
            return QString::fromStdString(component->name()) == event.target;
          });
      if (converter != gridFormingConverters.cend() &&
          event.parameter == QStringLiteral("activePowerW")) {
        const Real setpoint = event.value;
        simulation.addEvent(std::make_shared<CallbackEvent>(
            event.time, [component = *converter, setpoint]() {
              component->setActivePowerReference(setpoint);
            }));
        continue;
      }
      if (converter != gridFormingConverters.cend()) {
        const Real setpoint = event.value;
        simulation.addEvent(std::make_shared<CallbackEvent>(
            event.time, [component = *converter, setpoint]() {
              component->setReactivePowerReference(setpoint);
            }));
        continue;
      }
      const auto gfl = std::find_if(
          gridFollowingConverters.cbegin(), gridFollowingConverters.cend(),
          [&event](const auto &component) {
            return QString::fromStdString(component->name()) == event.target;
          });
      if (gfl != gridFollowingConverters.cend() &&
          event.parameter == QStringLiteral("activePowerW")) {
        const Real setpoint = event.value;
        simulation.addEvent(std::make_shared<CallbackEvent>(
            event.time, [component = *gfl, setpoint]() {
              component->setActivePowerReference(setpoint);
            }));
        continue;
      }
      if (gfl != gridFollowingConverters.cend()) {
        const Real setpoint = event.value;
        simulation.addEvent(std::make_shared<CallbackEvent>(
            event.time, [component = *gfl, setpoint]() {
              component->setReactivePowerReference(setpoint);
            }));
        continue;
      }
      if (event.parameter == QStringLiteral("activePowerW")) {
        const auto generator = std::find_if(
            generators.cbegin(), generators.cend(), [&event](const auto &item) {
              return QString::fromStdString(item->name()) == event.target;
            });
        if (generator != generators.cend()) {
          const Real setpoint = event.value;
          simulation.addEvent(std::make_shared<CallbackEvent>(
              event.time, [component = *generator, setpoint]() {
                component->setMechanicalPowerReferenceW(setpoint);
              }));
          continue;
        }
      }
    }
    if (event.type == QStringLiteral("load-step") ||
        event.type == QStringLiteral("setpoint")) {
      const auto load = std::find_if(
          spec.loads.cbegin(), spec.loads.cend(),
          [&event](const LoadSpec &item) { return item.id == event.target; });
      if (load != spec.loads.cend()) {
        const auto index =
            static_cast<std::size_t>(std::distance(spec.loads.cbegin(), load));
        if (index >= loads.size() || !loads[index])
          throw std::logic_error(
              "Validated SSN load event has no assembled DP load.");
        const auto &attribute =
            event.parameter == QStringLiteral("activePowerW")
                ? loads[index]->mActivePowerAttribute
                : loads[index]->mReactivePowerAttribute;
        simulation.addEvent(DPsim::AttributeEvent<Real>::make(
            event.time, attribute, event.value));
        continue;
      }
    }
    if (event.type != QStringLiteral("switch"))
      continue;
    const auto it = std::find_if(
        spec.switches.begin(), spec.switches.end(),
        [&event](const SwitchSpec &item) { return item.id == event.target; });
    if (it == spec.switches.end())
      throw std::invalid_argument("Switch event target does not exist.");
    const auto index = static_cast<std::size_t>(it - spec.switches.begin());
    simulation.addEvent(
        DPsim::SwitchEvent3Ph::make(event.time, switches[index], event.state));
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

  const QString resultPath = logDir + "/" + name + ".csv";
  const NetworkCsvResults samples = readCsv(resultPath, spec, "DP", step);
  const auto plotBus = spec.buses[plotIndex].name;
  return {{"mode", "DP"},
          {"caseName", "Editable DPsim network"},
          {"powerFlowInitialization", powerFlowInitialization},
          {"time", samples.time},
          {"plotSeries", samples.plotSeries},
          {"voltage", samples.voltage},
          {"current", samples.current},
          {"activePower", samples.activePower},
          {"reactivePower", samples.reactivePower},
          {"rawDataSources",
           QVariantList{QVariantMap{{"path", resultPath},
                                    {"sampleCount", samples.sampleCount}}}},
          {"rawSampleCount", samples.sampleCount},
          {"initializedCurrentSources", 0},
          {"frequency", samples.frequency},
          {"sampleCount", samples.sampleCount},
          {"plotBusName", plotBus},
          {"plotLineName", spec.plotLine},
          {"cancelled", stopRequested && stopRequested->load()}};
}

QVariantMap runDynamic(const QString &mode, const CaseSpec &spec,
                       const QString &logDir, const QString &name,
                       const std::shared_ptr<std::atomic_bool> &stopRequested,
                       const std::function<void(double)> &progress) {
  if (mode == QStringLiteral("DP") || mode == QStringLiteral("EMT"))
    validateDynamicSsnMappings(spec, mode);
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
  QVariantList pfLabels, pfVoltage, pfActive, pfReactive;
  bool pfConverged = true;
  bool hasPfSolver = false;
  double pfMismatchPu = 0.0;
  double pfMismatchTolerancePu = 0.0;
  for (const auto &solver : pf.solvers()) {
    const auto pfSolver = std::dynamic_pointer_cast<PFSolver>(solver);
    if (!pfSolver)
      continue;
    hasPfSolver = true;
    pfConverged = pfConverged && pfSolver->converged();
    pfMismatchPu = std::max(pfMismatchPu, pfSolver->maximumPowerMismatchPu());
    pfMismatchTolerancePu =
        std::max(pfMismatchTolerancePu, pfSolver->powerMismatchTolerancePu());
  }
  for (std::size_t i = 0; i < pfNodes.size(); ++i) {
    const Complex voltage = pfNodes[i]->singleVoltage();
    const Complex power = (**pfNodes[i]->mApparentPower)(0, 0);
    pfLabels.push_back(spec.buses[i].name);
    pfVoltage.push_back(std::abs(voltage) / spec.buses[i].nominalVoltage);
    pfActive.push_back(power.real() / 1e6);
    pfReactive.push_back(power.imag() / 1e6);
  }
  const QVariantMap powerFlowInitialization{
      {"mode", "PF"},
      {"caseName", "Editable DPsim network"},
      {"xAxisLabel", "Bus number"},
      {"labels", pfLabels},
      {"voltagePu", pfVoltage},
      {"activePowerMw", pfActive},
      {"reactivePowerMvar", pfReactive},
      {"powerFlowMismatchPu", pfMismatchPu},
      {"powerFlowMismatchTolerancePu", pfMismatchTolerancePu},
      {"converged", hasPfSolver && pfConverged}};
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
  // DP simulations in the GUI are always three-phase. Never choose the legacy
  // Ph1 assembly based on whether the canvas happens to contain an SSN part.
  if (mode == QStringLiteral("DP"))
    return runDynamicDpPh3(spec, logDir, name, stopRequested, progress, step,
                           duration, stepCount, pfSystem, pfNodes,
                           powerFlowGenerators, powerFlowInitialization);

  if (mode == QStringLiteral("EMT")) {
    std::vector<EMT::SimNode::Ptr> nodes;
    for (const auto &bus : spec.buses)
      nodes.push_back(EMT::SimNode::make(bus.id.toStdString(), PhaseType::ABC));
    if (componentModelForDomain(spec.sourceKind, QStringLiteral("EMT")) !=
        QStringLiteral("EMT::Ph3::SSN::TheveninSource"))
      throw std::invalid_argument(
          "The EMT builder has no implementation for the registered "
          "grid-source model.");
    auto ssnNetworkSource = EMT::Ph3::SSN::TheveninSource::make(
        spec.sourceId.toStdString(), Logger::Level::off);
    const Complex sourceBusVoltage =
        pfNodes[indexFor(spec, spec.sourceBus)]->singleVoltage();
    ssnNetworkSource->setParameters(RMS3PH_TO_PEAK1PH * sourceBusVoltage,
                                    spec.frequency, spec.sourceResistance);
    ssnNetworkSource->connect(
        {EMT::SimNode::GND, nodes[indexFor(spec, spec.sourceBus)]});
    SystemComponentList components;
    components.push_back(ssnNetworkSource);
    std::vector<SimPowerComp<Real>::Ptr> lines;
    std::vector<SimPowerComp<Real>::Ptr> transformers;
    std::vector<SimPowerComp<Real>::Ptr> resistors;
    std::vector<std::shared_ptr<EMT::Ph3::SSN_GFM>> gridFormingConverters;
    std::vector<std::shared_ptr<EMT::Ph3::SSN_GFL>> gridFollowingConverters;
    std::vector<std::shared_ptr<EMT::Ph3::SSN_GFL_Split>>
        splitGridFollowingConverters;
    std::vector<std::shared_ptr<EMT::Ph3::AvVoltSourceInverterStateSpace>>
        stateSpaceGridFollowingConverters;
    std::vector<std::shared_ptr<EMT::Ph3::SSN::SynchronGenerator4Order>>
        synchronousGenerators;
    std::vector<std::shared_ptr<EMT::Ph3::SSN::ImpedanceLoad>> ssnLoads;
    std::vector<std::shared_ptr<EMT::Ph3::SSN_InductionMotor>> inductionMotors;
    std::vector<std::shared_ptr<EMT::Ph3::SSN::Switch>> switchComponents;
    for (const auto &ls : spec.lines) {
      const QString emtSsnModel =
          componentModelForDomain(ls.modelKind, QStringLiteral("EMT"));
      SimPowerComp<Real>::Ptr line;
      if (emtSsnModel == QStringLiteral("EMT::Ph3::SSN::Full_Serial_RLC")) {
        auto ssnRlc = EMT::Ph3::SSN::Full_Serial_RLC::make(ls.id.toStdString(),
                                                           Logger::Level::off);
        ssnRlc->setParameters(
            Math::singlePhaseParameterToThreePhase(ls.resistance),
            Math::singlePhaseParameterToThreePhase(ls.inductance),
            Math::singlePhaseParameterToThreePhase(ls.capacitance));
        line = ssnRlc;
      } else if (emtSsnModel == QStringLiteral("EMT::Ph3::SSN::PiLine")) {
        auto ssnLine = EMT::Ph3::SSN::PiLine::make(ls.id.toStdString(),
                                                   Logger::Level::off);
        ssnLine->setParameters(
            Math::singlePhaseParameterToThreePhase(ls.resistance),
            Math::singlePhaseParameterToThreePhase(ls.inductance),
            Math::singlePhaseParameterToThreePhase(ls.capacitance),
            Matrix::Identity(3, 3) * 1e-6);
        line = ssnLine;
      } else {
        throw std::invalid_argument(
            "No registered three-phase EMT SSN line model for " +
            ls.id.toStdString() + ".");
      }
      line->connect(
          {nodes[indexFor(spec, ls.from)], nodes[indexFor(spec, ls.to)]});
      components.push_back(line);
      lines.push_back(line);
    }
    for (const auto &ts : spec.transformers) {
      const QString model =
          componentModelForDomain(ts.modelKind, QStringLiteral("EMT"));
      if (model != QStringLiteral("EMT::Ph3::SSN::Transformer"))
        throw std::invalid_argument(
            "No registered three-phase EMT SSN transformer model for " +
            ts.id.toStdString() + ".");
      auto transformer = EMT::Ph3::SSN::Transformer::make(
          ts.id.toStdString(), ts.id.toStdString(), Logger::Level::off, true);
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
      if (componentModelForDomain(QStringLiteral("resistor"),
                                  QStringLiteral("EMT")) !=
          QStringLiteral("EMT::Ph3::SSN::Resistor"))
        throw std::invalid_argument(
            "The EMT builder has no implementation for the registered "
            "resistor model.");
      auto resistor = EMT::Ph3::SSN::Resistor::make(rs.id.toStdString(),
                                                    Logger::Level::off);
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
      const QString emtSsnModel =
          componentModelForDomain(passive.kind, QStringLiteral("EMT"));
      const bool capacitor = passive.kind == QStringLiteral("capacitor") ||
                             passive.kind == QStringLiteral("ssn-capacitor");
      if (capacitor) {
        if (emtSsnModel == QStringLiteral("EMT::Ph3::SSN::Capacitor")) {
          auto component = EMT::Ph3::SSN::Capacitor::make(
              passive.id.toStdString(), Logger::Level::off);
          component->setParameters(
              Math::singlePhaseParameterToThreePhase(passive.value));
          component->connect(
              {nodes[indexFor(spec, passive.bus)], EMT::SimNode::GND});
          components.push_back(component);
          continue;
        }
        throw std::invalid_argument(
            "No registered three-phase EMT SSN capacitor model for " +
            passive.id.toStdString() + ".");
      } else {
        if (emtSsnModel == QStringLiteral("EMT::Ph3::SSN::Inductor")) {
          auto component = EMT::Ph3::SSN::Inductor::make(
              passive.id.toStdString(), Logger::Level::off);
          component->setParameters(
              Math::singlePhaseParameterToThreePhase(passive.value));
          component->connect(
              {nodes[indexFor(spec, passive.bus)], EMT::SimNode::GND});
          components.push_back(component);
          continue;
        }
        if (passive.kind == QStringLiteral("piecewise-linear-inductor") &&
            emtSsnModel ==
                QStringLiteral("EMT::Ph3::PiecewiseLinearInductor")) {
          const QVariantMap &p = passive.modelParameters;
          const Real inductance =
              p.value(QStringLiteral("inductanceH"), passive.value).toDouble();
          const Real kneeCurrent =
              p.value(QStringLiteral("kneeCurrentA"), 100.0).toDouble();
          const Real saturationCurrent =
              p.value(QStringLiteral("saturationCurrentA"), 200.0).toDouble();
          const Real saturationInductance =
              p.value(QStringLiteral("saturationInductanceH"), 0.001)
                  .toDouble();
          const Real kneeFlux = inductance * kneeCurrent;
          const Real saturationFlux =
              kneeFlux +
              saturationInductance * (saturationCurrent - kneeCurrent);
          auto component = EMT::Ph3::PiecewiseLinearInductor::make(
              passive.id.toStdString(), Logger::Level::off);
          component->setParameters({0.0, kneeFlux, saturationFlux},
                                   {0.0, kneeCurrent, saturationCurrent});
          component->connect(
              {EMT::SimNode::GND, nodes[indexFor(spec, passive.bus)]});
          components.push_back(component);
          continue;
        }
        throw std::invalid_argument(
            "No registered three-phase EMT SSN inductor model for " +
            passive.id.toStdString() + ".");
      }
    }
    for (const auto &shuntSpec : spec.shunts) {
      const Real omega = 2.0 * std::acos(-1.0) * spec.frequency;
      if (shuntSpec.conductance > 0.0) {
        auto resistor = EMT::Ph3::SSN::Resistor::make(
            shuntSpec.id.toStdString() + "_G", Logger::Level::off);
        resistor->setParameters(Matrix::Identity(3, 3) / shuntSpec.conductance);
        resistor->connect(
            {nodes[indexFor(spec, shuntSpec.bus)], EMT::SimNode::GND});
        components.push_back(resistor);
      }
      if (shuntSpec.susceptance > 0.0) {
        auto capacitor = EMT::Ph3::SSN::Capacitor::make(
            shuntSpec.id.toStdString() + "_B", Logger::Level::off);
        capacitor->setParameters(Matrix::Identity(3, 3) *
                                 (shuntSpec.susceptance / omega));
        capacitor->connect(
            {nodes[indexFor(spec, shuntSpec.bus)], EMT::SimNode::GND});
        components.push_back(capacitor);
      } else if (shuntSpec.susceptance < 0.0) {
        auto inductor = EMT::Ph3::SSN::Inductor::make(
            shuntSpec.id.toStdString() + "_B", Logger::Level::off);
        inductor->setParameters(Matrix::Identity(3, 3) *
                                (-1.0 / (omega * shuntSpec.susceptance)));
        inductor->connect(
            {nodes[indexFor(spec, shuntSpec.bus)], EMT::SimNode::GND});
        components.push_back(inductor);
      }
    }
    for (const auto &sw : spec.switches) {
      if (componentModelForDomain(QStringLiteral("switch"),
                                  QStringLiteral("EMT")) !=
          QStringLiteral("EMT::Ph3::SSN::Switch"))
        throw std::invalid_argument(
            "The EMT builder has no implementation for the registered "
            "switch model.");
      auto component =
          EMT::Ph3::SSN::Switch::make(sw.id.toStdString(), Logger::Level::off);
      component->setParameters(Matrix::Identity(3, 3) * sw.openResistance,
                               Matrix::Identity(3, 3) * sw.closedResistance,
                               sw.closed);
      component->connect(
          {nodes[indexFor(spec, sw.from)], nodes[indexFor(spec, sw.to)]});
      components.push_back(component);
      switchComponents.push_back(component);
    }
    for (const auto &ls : spec.loads) {
      const QString emtSsnModel =
          componentModelForDomain(ls.modelKind, QStringLiteral("EMT"));
      if (emtSsnModel == QStringLiteral("EMT::Ph3::SSN::ImpedanceLoad")) {
        auto load = EMT::Ph3::SSN::ImpedanceLoad::make(ls.id.toStdString(),
                                                       Logger::Level::off);
        load->setParameters(ls.activePower, ls.reactivePower,
                            voltageForBus(spec, ls.bus));
        load->connect({nodes[indexFor(spec, ls.bus)]});
        components.push_back(load);
        ssnLoads.push_back(load);
        inductionMotors.push_back(nullptr);
      } else if (ls.modelKind == QStringLiteral("ssn-induction-motor")) {
        const QVariantMap &p = ls.modelParameters;
        auto motor = EMT::Ph3::SSN_InductionMotor::make(ls.id.toStdString(),
                                                        Logger::Level::off);
        motor->setParameters(
            spec.frequency, p.value(QStringLiteral("polePairs"), 2).toInt(),
            p.value(QStringLiteral("statorResistanceOhm"), 2.0).toDouble(),
            p.value(QStringLiteral("rotorResistanceOhm"), 1.5).toDouble(),
            p.value(QStringLiteral("statorInductanceH"), 0.16).toDouble(),
            p.value(QStringLiteral("rotorInductanceH"), 0.16).toDouble(),
            p.value(QStringLiteral("mutualInductanceH"), 0.15).toDouble(),
            p.value(QStringLiteral("rotorInertiaKgM2"), 0.05).toDouble(),
            p.value(QStringLiteral("mechanicalDampingNmS"), 0.003).toDouble(),
            p.value(QStringLiteral("mechanicalTorqueNm"), 0.0).toDouble());
        motor->connect({EMT::SimNode::GND, nodes[indexFor(spec, ls.bus)]});
        components.push_back(motor);
        inductionMotors.push_back(motor);
        ssnLoads.push_back(nullptr);
      } else {
        throw std::invalid_argument(
            "The selected EMT load has no supported SSN assembly.");
      }
    }

    for (const auto &generator : spec.generators) {
      const auto bus = nodes[indexFor(spec, generator.bus)];
      const QString emtSsnModel =
          componentModelForDomain(generator.modelKind, QStringLiteral("EMT"));
      if (emtSsnModel == QStringLiteral("EMT::Ph3::SSN_GFM")) {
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
        const Real bandwidthConversion = 2.0 * std::acos(-1.0);
        const Real voltageBandwidthRadPerSecond =
            bandwidthConversion *
            parameters
                .value(QStringLiteral("voltageBandwidthHz"),
                       200.0 / bandwidthConversion)
                .toDouble();
        const Real currentBandwidthRadPerSecond =
            bandwidthConversion *
            parameters
                .value(QStringLiteral("currentBandwidthHz"),
                       1683.0 / bandwidthConversion)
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
            2.0 * damping * voltageBandwidthRadPerSecond * cf,
            voltageBandwidthRadPerSecond * voltageBandwidthRadPerSecond * cf,
            currentBandwidthRadPerSecond * lf,
            currentBandwidthRadPerSecond * rf, 15.0, 100.0,
            2.0 * std::acos(-1.0) * 20e3 / 1.5);
        component->setGridCurrentFeedforward(
            parameters.value(QStringLiteral("gridCurrentFeedforward"), 0.0)
                .toDouble());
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
      } else if (emtSsnModel == QStringLiteral("EMT::Ph3::SSN_GFL") ||
                 emtSsnModel == QStringLiteral("EMT::Ph3::SSN_GFL_Split")) {
        const QVariantMap &parameters = generator.modelParameters;
        const auto value = [&parameters](const QString &key, Real fallback) {
          return parameters.value(key, fallback).toDouble();
        };
        const auto pfGenerator =
            powerFlowGenerators.find(generator.id.toStdString());
        if (pfGenerator == powerFlowGenerators.end())
          throw std::runtime_error(
              "Power-flow initialization did not create a solved model for " +
              generator.id.toStdString() + ".");
        const auto configure = [&](auto &component) {
          component->setParameters(
              value(QStringLiteral("filterInductanceH"), 2e-3),
              value(QStringLiteral("filterCapacitanceF"), 10e-6),
              value(QStringLiteral("filterResistanceOhm"), 0.2),
              value(QStringLiteral("couplingResistanceOhm"), 0.2),
              2.0 * std::acos(-1.0) * spec.frequency,
              value(QStringLiteral("pllKp"), 0.1),
              value(QStringLiteral("pllKi"), 10.0),
              value(QStringLiteral("powerFilterCutoffHz"), 20.0) * 2.0 *
                  std::acos(-1.0),
              generator.activePower,
              pfGenerator->second->getApparentPower().imag(),
              value(QStringLiteral("powerKp"), 1e-3),
              value(QStringLiteral("powerKi"), 0.1),
              value(QStringLiteral("currentKp"), 0.2),
              value(QStringLiteral("currentKi"), 100.0));
          component->connect({EMT::SimNode::GND, bus});
          components.push_back(component);
        };
        if (emtSsnModel == QStringLiteral("EMT::Ph3::SSN_GFL_Split")) {
          auto component = EMT::Ph3::SSN_GFL_Split::make(
              generator.id.toStdString(), Logger::Level::off);
          configure(component);
          splitGridFollowingConverters.push_back(component);
        } else {
          auto component = EMT::Ph3::SSN_GFL::make(generator.id.toStdString(),
                                                   Logger::Level::off);
          configure(component);
          gridFollowingConverters.push_back(component);
        }
      } else if (emtSsnModel ==
                 QStringLiteral("EMT::Ph3::AvVoltSourceInverterStateSpace")) {
        const QVariantMap &parameters = generator.modelParameters;
        const auto value = [&parameters](const QString &key, Real fallback) {
          return parameters.value(key, fallback).toDouble();
        };
        const auto pfGenerator =
            powerFlowGenerators.find(generator.id.toStdString());
        if (pfGenerator == powerFlowGenerators.end())
          throw std::runtime_error(
              "Power-flow initialization did not create a solved model for " +
              generator.id.toStdString() + ".");
        auto component = EMT::Ph3::AvVoltSourceInverterStateSpace::make(
            generator.id.toStdString(), Logger::Level::off);
        component->setParameters(
            value(QStringLiteral("filterInductanceH"), 2e-3),
            value(QStringLiteral("filterCapacitanceF"), 10e-6),
            value(QStringLiteral("filterResistanceOhm"), 0.2),
            value(QStringLiteral("couplingResistanceOhm"), 0.2),
            2.0 * std::acos(-1.0) * spec.frequency,
            value(QStringLiteral("pllKp"), 0.25),
            value(QStringLiteral("pllKi"), 0.2),
            value(QStringLiteral("powerFilterCutoffHz"), spec.frequency) * 2.0 *
                std::acos(-1.0),
            generator.activePower,
            pfGenerator->second->getApparentPower().imag(),
            value(QStringLiteral("powerKp"), 0.05),
            value(QStringLiteral("powerKi"), 0.2),
            value(QStringLiteral("currentKp"), 0.25),
            value(QStringLiteral("currentKi"), 1.0));
        component->connect({EMT::SimNode::GND, bus});
        components.push_back(component);
        stateSpaceGridFollowingConverters.push_back(component);
      } else {
        const QString model =
            componentModelForDomain(generator.modelKind, QStringLiteral("EMT"));
        if (model != QStringLiteral("EMT::Ph3::SSN::SynchronGenerator4Order"))
          throw std::invalid_argument(
              "No registered three-phase EMT SSN generator model for " +
              generator.id.toStdString() + ".");
        const QVariantMap &parameters = generator.modelParameters;
        auto component = EMT::Ph3::SSN::SynchronGenerator4Order::make(
            generator.id.toStdString(), Logger::Level::off);
        component->setParametersOperationalPerUnit(
            generator.ratedPower, generator.voltage, spec.frequency,
            parameters.value(QStringLiteral("inertiaSeconds"), 3.5).toDouble(),
            parameters.value(QStringLiteral("resistancePu"), 0.003).toDouble(),
            parameters.value(QStringLiteral("xdTransientPu"), 0.3).toDouble(),
            parameters.value(QStringLiteral("xqTransientPu"), 0.55).toDouble(),
            parameters.value(QStringLiteral("xdPu"), 1.8).toDouble(),
            parameters.value(QStringLiteral("xqPu"), 1.7).toDouble(),
            parameters.value(QStringLiteral("td0TransientSeconds"), 8.0)
                .toDouble(),
            parameters.value(QStringLiteral("tq0TransientSeconds"), 0.4)
                .toDouble(),
            parameters.value(QStringLiteral("dampingPu"), 1.0).toDouble());
        const auto pfGenerator =
            powerFlowGenerators.find(generator.id.toStdString());
        if (pfGenerator == powerFlowGenerators.end())
          throw std::runtime_error(
              "Power-flow initialization did not create a solved model for " +
              generator.id.toStdString() + ".");
        const Complex pfVoltage =
            pfNodes[indexFor(spec, generator.bus)]->singleVoltage();
        const Complex pfPower = pfGenerator->second->getApparentPower();
        component->setPowerflowInitialValues(
            pfPower.real() / generator.ratedPower,
            pfPower.imag() / generator.ratedPower,
            std::abs(pfVoltage) / generator.voltage, std::arg(pfVoltage));
        component->connect({EMT::SimNode::GND, bus});
        components.push_back(component);
        synchronousGenerators.push_back(component);
      }
    }
    SystemTopology system(
        spec.frequency, SystemNodeList(nodes.begin(), nodes.end()), components);
    system.initWithPowerflow(pfSystem, Domain::EMT);
    auto logger = DataLogger::make(name.toStdString());
    const auto plotIndex = indexFor(spec, spec.plotBus);
    if (spec.logBusVoltages)
      logger->logAttribute("voltage", nodes[plotIndex]->attribute("v"));
    if (spec.logBusVoltages)
      for (std::size_t i = 0; i < nodes.size(); ++i)
        logger->logAttribute("v_" + spec.buses[i].id.toStdString(),
                             nodes[i]->attribute("v"));
    if (spec.logComponentCurrents)
      for (const auto &component : components)
        logger->logAttribute("i_" + component->name(),
                             component->attribute("i_intf"));
    for (const auto &gfm : gridFormingConverters) {
      if (spec.logControllerStates) {
        for (const std::string &state :
             {"p_filtered_W", "q_filtered_var", "omega_rad_per_s", "theta_rad",
              "voltage_magnitude_V", "voltage_integrator_d_Vs",
              "voltage_integrator_q_Vs", "current_integrator_d_As",
              "current_integrator_q_As", "delay_voltage_d_V",
              "delay_voltage_q_V", "capacitor_voltage_a_V",
              "capacitor_voltage_b_V", "capacitor_voltage_c_V",
              "filter_current_a_A", "filter_current_b_A", "filter_current_c_A"})
          logger->logAttribute("controller_" + gfm->name() + "_" + state,
                               gfm->attribute("state_" + state));
      }
      if (spec.logComponentCurrents) {
        logger->logAttribute("i_" + gfm->name() + "_grid_d",
                             gfm->attribute("i_grid_d"));
        logger->logAttribute("i_" + gfm->name() + "_grid_q",
                             gfm->attribute("i_grid_q"));
      }
      if (spec.logPower) {
        logger->logAttribute("p_" + gfm->name() + "_inst",
                             gfm->attribute("p_inst"));
        logger->logAttribute("q_" + gfm->name() + "_inst",
                             gfm->attribute("q_inst"));
      }
      if (spec.logDeviceState)
        logger->logAttribute("frequency_" + gfm->name(),
                             gfm->attribute("frequency_gfm"));
    }
    for (const auto &gfl : gridFollowingConverters) {
      if (spec.logControllerStates) {
        for (const std::string &state :
             {"theta_pll_rad", "pll_integrator", "p_filtered_W",
              "q_filtered_var", "active_power_integrator",
              "reactive_power_integrator", "voltage_d_integrator",
              "voltage_q_integrator"})
          logger->logAttribute("controller_" + gfl->name() + "_" + state,
                               gfl->attribute("state_" + state));
      }
      if (spec.logPower) {
        logger->logAttribute("p_" + gfl->name() + "_inst",
                             gfl->attribute("p_inst"));
        logger->logAttribute("q_" + gfl->name() + "_inst",
                             gfl->attribute("q_inst"));
      }
      if (spec.logDeviceState) {
        logger->logAttribute("omega_" + gfl->name(),
                             gfl->attribute("omega_pll"));
        logger->logAttribute("frequency_" + gfl->name(),
                             gfl->attribute("frequency_hz"));
      }
    }
    for (const auto &gfl : splitGridFollowingConverters) {
      if (spec.logControllerStates) {
        for (const std::string &state :
             {"theta_pll_rad", "pll_integrator", "p_filtered_W",
              "q_filtered_var", "active_power_integrator",
              "reactive_power_integrator", "voltage_d_integrator",
              "voltage_q_integrator"})
          logger->logAttribute("controller_" + gfl->name() + "_" + state,
                               gfl->attribute("state_" + state));
      }
      if (spec.logPower) {
        logger->logAttribute("p_" + gfl->name() + "_inst",
                             gfl->attribute("p_inst"));
        logger->logAttribute("q_" + gfl->name() + "_inst",
                             gfl->attribute("q_inst"));
      }
      if (spec.logDeviceState) {
        logger->logAttribute("omega_" + gfl->name(),
                             gfl->attribute("omega_pll"));
        logger->logAttribute("frequency_" + gfl->name(),
                             gfl->attribute("frequency_hz"));
      }
    }
    for (const auto &converter : stateSpaceGridFollowingConverters) {
      if (spec.logPower) {
        logger->logAttribute("p_" + converter->name() + "_inst",
                             converter->attribute("p_inst"));
        logger->logAttribute("q_" + converter->name() + "_inst",
                             converter->attribute("q_inst"));
      }
      if (spec.logDeviceState)
        logger->logAttribute("omega_" + converter->name(),
                             converter->attribute("omega_pll"));
    }
    for (const auto &generator : synchronousGenerators) {
      if (spec.logDeviceState) {
        logger->logAttribute("frequency_" + generator->name(),
                             generator->attribute("rotor_frequency_hz"));
        logger->logAttribute("rotor_speed_pu_" + generator->name(),
                             generator->attribute("rotor_speed_pu"));
      }
    }
    if (spec.logComponentCurrents && !spec.plotLine.isEmpty()) {
      const auto plotLineIndex = static_cast<std::size_t>(std::distance(
          spec.lines.begin(), std::find_if(spec.lines.begin(), spec.lines.end(),
                                           [&](const LineSpec &line) {
                                             return line.id == spec.plotLine;
                                           })));
      if (plotLineIndex < lines.size())
        logger->logAttribute("current",
                             lines[plotLineIndex]->attribute("i_intf"));
    }
    if (spec.logComponentCurrents && spec.lines.empty()) {
      if (!transformers.empty())
        logger->logAttribute("current",
                             transformers.front()->attribute("i_intf"));
      else if (!resistors.empty())
        logger->logAttribute("current", resistors.front()->attribute("i_intf"));
    }
    for (std::size_t i = 0; i < spec.loads.size(); ++i) {
      const auto suffix = std::to_string(i + 1);
      if (ssnLoads[i]) {
        if (spec.logPower) {
          logger->logAttribute("p_load" + suffix,
                               ssnLoads[i]->mActivePowerAttribute);
          logger->logAttribute("q_load" + suffix,
                               ssnLoads[i]->mReactivePowerAttribute);
        }
        if (spec.logComponentCurrents)
          logger->logAttribute("i_" + ssnLoads[i]->name(),
                               ssnLoads[i]->attribute("i_intf"));
        if (spec.logBusVoltages)
          logger->logAttribute("v_" + ssnLoads[i]->name(),
                               ssnLoads[i]->attribute("v_intf"));
      } else if (inductionMotors[i]) {
        if (spec.logPower) {
          logger->logAttribute("p_load" + suffix, inductionMotors[i]->attribute(
                                                      "electrical_power"));
          logger->logAttribute("q_load" + suffix,
                               inductionMotors[i]->attribute("reactive_power"));
        }
        if (spec.logDeviceState) {
          logger->logAttribute(
              "mechanical_speed_" + inductionMotors[i]->name(),
              inductionMotors[i]->attribute("mechanical_speed"));
          logger->logAttribute("slip_" + inductionMotors[i]->name(),
                               inductionMotors[i]->attribute("slip"));
        }
      }
    }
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
        const auto gfl = std::find_if(
            gridFollowingConverters.cbegin(), gridFollowingConverters.cend(),
            [&event](const auto &component) {
              return QString::fromStdString(component->name()) == event.target;
            });
        if (gfl != gridFollowingConverters.cend()) {
          const Real setpoint = event.value;
          if (event.parameter == QStringLiteral("activePowerW"))
            simulation.addEvent(std::make_shared<CallbackEvent>(
                event.time, [component = *gfl, setpoint]() {
                  component->setActivePowerReference(setpoint);
                }));
          else
            simulation.addEvent(std::make_shared<CallbackEvent>(
                event.time, [component = *gfl, setpoint]() {
                  component->setReactivePowerReference(setpoint);
                }));
          continue;
        }
        const auto splitGfl = std::find_if(
            splitGridFollowingConverters.cbegin(),
            splitGridFollowingConverters.cend(),
            [&event](const auto &component) {
              return QString::fromStdString(component->name()) == event.target;
            });
        if (splitGfl != splitGridFollowingConverters.cend()) {
          const Real setpoint = event.value;
          if (event.parameter == QStringLiteral("activePowerW"))
            simulation.addEvent(std::make_shared<CallbackEvent>(
                event.time, [component = *splitGfl, setpoint]() {
                  component->setActivePowerReference(setpoint);
                }));
          else
            simulation.addEvent(std::make_shared<CallbackEvent>(
                event.time, [component = *splitGfl, setpoint]() {
                  component->setReactivePowerReference(setpoint);
                }));
          continue;
        }
        if (event.parameter == QStringLiteral("activePowerW")) {
          const auto generator = std::find_if(
              synchronousGenerators.cbegin(), synchronousGenerators.cend(),
              [&event](const auto &component) {
                return QString::fromStdString(component->name()) ==
                       event.target;
              });
          if (generator != synchronousGenerators.cend()) {
            const Real setpoint = event.value;
            simulation.addEvent(std::make_shared<CallbackEvent>(
                event.time, [component = *generator, setpoint]() {
                  component->setMechanicalPowerReferenceW(setpoint);
                }));
            continue;
          }
        }
      }
      if (event.type == QStringLiteral("load-step") ||
          event.type == QStringLiteral("setpoint")) {
        const auto load = std::find_if(
            spec.loads.cbegin(), spec.loads.cend(),
            [&event](const LoadSpec &item) { return item.id == event.target; });
        if (load != spec.loads.cend()) {
          const auto index = static_cast<std::size_t>(
              std::distance(spec.loads.cbegin(), load));
          if (index >= ssnLoads.size() || !ssnLoads[index])
            throw std::logic_error(
                "Validated SSN load event has no assembled EMT load.");
          const auto &attribute =
              event.parameter == QStringLiteral("activePowerW")
                  ? ssnLoads[index]->mActivePowerAttribute
                  : ssnLoads[index]->mReactivePowerAttribute;
          simulation.addEvent(DPsim::AttributeEvent<Real>::make(
              event.time, attribute, event.value));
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
  }

  const NetworkCsvResults samples = readCsv(resultPath, spec, mode, step);
  const auto plotBus = spec.buses[indexFor(spec, spec.plotBus)].name;
  return {{"mode", mode},
          {"caseName", "Editable DPsim network"},
          {"powerFlowInitialization", powerFlowInitialization},
          {"time", samples.time},
          {"plotSeries", samples.plotSeries},
          {"voltage", samples.voltage},
          {"current", samples.current},
          {"activePower", samples.activePower},
          {"reactivePower", samples.reactivePower},
          {"rawDataSources",
           QVariantList{QVariantMap{{"path", resultPath},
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
    if (generator != spec.generators.cend() && mode != QStringLiteral("EMT") &&
        mode != QStringLiteral("DP"))
      throw std::invalid_argument(
          "SSN GFM P/Q setpoint events require a DP or EMT time simulation.");
  }
  const QString logDir =
      QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) +
      QStringLiteral("/results");
  if (!QDir().mkpath(logDir))
    throw std::runtime_error("Could not create the DPsim results folder.");
  // DPsim creates component loggers while the model is being assembled, so
  // choose a writable destination before constructing any components.
  Logger::setLogDir(logDir.toStdString());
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
