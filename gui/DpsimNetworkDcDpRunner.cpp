// SPDX-License-Identifier: MPL-2.0

#include "DpsimNetworkDcDpRunner.h"

#include "ComponentModelRegistry.h"
#include "DpsimNetworkResultReader.h"
#include "GuiPaths.h"

#include <DPsim.h>
#include <dpsim-models/DP/DP_DC_SSN_Capacitor.h>
#include <dpsim-models/DP/DP_DC_SSN_ConstantPowerLoad.h>
#include <dpsim-models/DP/DP_DC_SSN_CurrentSource.h>
#include <dpsim-models/DP/DP_DC_SSN_Inductor.h>
#include <dpsim-models/DP/DP_DC_SSN_PiLine.h>
#include <dpsim-models/DP/DP_DC_SSN_Resistor.h>
#include <dpsim-models/DP/DP_DC_SSN_Switch.h>
#include <dpsim-models/DP/DP_DC_SSN_TheveninSource.h>
#include <dpsim-models/DP/DP_DC_SSN_Transformer.h>

#include <QDir>

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace GuiNetworkDcDpRunner {
namespace {
using namespace CPS;
using namespace DPsim;
using namespace GuiNetworkCase;

class CurrentSourcePowerEvent final : public DPsim::Event {
public:
  CurrentSourcePowerEvent(Real time,
                          std::shared_ptr<DP::DC::SSN::CurrentSource> source,
                          Real nominalVoltage, Real activePower)
      : Event(time), mSource(std::move(source)),
        mNominalVoltage(nominalVoltage), mActivePower(activePower) {}

  void execute() override {
    mSource->setParameters(mActivePower / mNominalVoltage);
  }

private:
  std::shared_ptr<DP::DC::SSN::CurrentSource> mSource;
  Real mNominalVoltage;
  Real mActivePower;
};

class LoadPowerEvent final : public DPsim::Event {
public:
  LoadPowerEvent(Real time,
                 std::shared_ptr<DP::DC::SSN::ConstantPowerLoad> load,
                 Real nominalVoltage, Real activePower)
      : Event(time), mLoad(std::move(load)), mNominalVoltage(nominalVoltage),
        mActivePower(activePower) {}

  void execute() override {
    mLoad->setParameters(mActivePower, mNominalVoltage);
  }

private:
  std::shared_ptr<DP::DC::SSN::ConstantPowerLoad> mLoad;
  Real mNominalVoltage;
  Real mActivePower;
};

class TheveninVoltageEvent final : public DPsim::Event {
public:
  TheveninVoltageEvent(Real time,
                       std::shared_ptr<DP::DC::SSN::TheveninSource> source,
                       Real voltage)
      : Event(time), mSource(std::move(source)), mVoltage(voltage) {}

  void execute() override { mSource->setVoltageReference(mVoltage); }

private:
  std::shared_ptr<DP::DC::SSN::TheveninSource> mSource;
  Real mVoltage;
};

void validate(const CaseSpec &spec) {
  if (componentModelForDomain(spec.sourceKind, QStringLiteral("DP-DC")) !=
      QStringLiteral("DP::DC::SSN::TheveninSource"))
    throw std::invalid_argument(
        "DP DC requires a source registered to the SSN Thevenin model.");
  if (!spec.generators.empty() ||
      std::any_of(
          spec.events.cbegin(), spec.events.cend(),
          [&spec](const EventSpec &event) {
            if (event.type == QStringLiteral("switch"))
              return false;
            if (event.type == QStringLiteral("load-step"))
              return event.parameter != QStringLiteral("activePowerW") ||
                     std::none_of(spec.loads.cbegin(), spec.loads.cend(),
                                  [&event](const LoadSpec &load) {
                                    return load.id == event.target &&
                                           load.modelKind ==
                                               QStringLiteral("pq-load");
                                  });
            if (event.type != QStringLiteral("setpoint"))
              return true;
            if (event.target == spec.sourceId &&
                event.parameter == QStringLiteral("voltageV"))
              return false;
            if (event.parameter != QStringLiteral("activePowerW"))
              return true;
            return std::none_of(
                spec.currentSources.cbegin(), spec.currentSources.cend(),
                [&event](const CurrentSourceSpec &source) {
                  return source.id == event.target && source.controlled;
                });
          }))
    throw std::invalid_argument(
        "DP DC currently supports a Thevenin source, PiLines, PQ loads, "
        "current sources, PQ-load steps, resistors, capacitors, inductors, "
        "switches, and "
        "conductance shunts, and two-winding DC transformers; generators "
        "and unsupported events are not available yet.");
  for (const auto &load : spec.loads)
    if (load.modelKind != QStringLiteral("pq-load"))
      throw std::invalid_argument(
          "DP DC currently supports constant-power PQ loads only.");
  for (const auto &line : spec.lines)
    if (line.modelKind != QStringLiteral("pi-line") &&
        line.modelKind != QStringLiteral("rx-line") &&
        line.modelKind != QStringLiteral("ssn-pi-line"))
      throw std::invalid_argument("DP DC currently supports PiLines only.");
  for (const auto &passive : spec.passives)
    if (passive.kind != QStringLiteral("capacitor") &&
        passive.kind != QStringLiteral("inductor"))
      throw std::invalid_argument(
          "DP DC currently supports capacitors and inductors only.");
}
} // namespace

QVariantMap run(const CaseSpec &spec, const QString &logDir,
                const QString &name,
                const std::shared_ptr<std::atomic_bool> &stopRequested,
                const std::function<void(double)> &progress) {
  validate(spec);
  const Real step = spec.timeStep > 0.0 ? spec.timeStep : 0.001;
  const Real duration = spec.duration;
  const Real requestedSteps = std::ceil(duration / step);
  constexpr Real maximumSteps = 10'000'000.0;
  if (!std::isfinite(requestedSteps) || requestedSteps < 1.0 ||
      requestedSteps > maximumSteps)
    throw std::invalid_argument(
        "DP DC run requests too many steps. Increase the timestep or reduce "
        "the duration (maximum 10 million steps).");
  const int stepCount = static_cast<int>(requestedSteps);

  std::vector<DP::SimNode::Ptr> nodes;
  nodes.reserve(spec.buses.size() + spec.lines.size());
  for (const auto &bus : spec.buses)
    nodes.push_back(DP::SimNode::make(bus.id.toStdString(), PhaseType::DC));
  const auto nodeAt = [&spec, &nodes](const QString &id) {
    return nodes.at(busIndex(spec, id));
  };

  SystemComponentList components;
  auto source = DP::DC::SSN::TheveninSource::make(spec.sourceId.toStdString(),
                                                  Logger::Level::off);
  source->setParameters(spec.voltage, spec.sourceResistance);
  source->connect({DP::SimNode::GND, nodeAt(spec.sourceBus)});
  components.push_back(source);

  std::vector<SimPowerComp<Complex>::Ptr> lineParts;
  std::vector<std::shared_ptr<DP::DC::SSN::Transformer>> transformers;
  std::vector<SimPowerComp<Complex>::Ptr> resistors;
  std::vector<std::shared_ptr<DP::DC::SSN::ConstantPowerLoad>> loads;
  std::vector<std::shared_ptr<DP::DC::SSN::CurrentSource>> currentSources;
  std::vector<std::shared_ptr<DP::DC::SSN::Capacitor>> capacitors;
  std::vector<std::shared_ptr<DP::DC::SSN::Inductor>> inductors;
  std::vector<std::shared_ptr<DP::DC::SSN::Switch>> switches;

  for (const auto &line : spec.lines) {
    auto item =
        DP::DC::SSN::PiLine::make(line.id.toStdString(), Logger::Level::off);
    item->setParameters(line.resistance, line.inductance, line.capacitance,
                        line.conductance);
    item->connect({nodeAt(line.from), nodeAt(line.to)});
    components.push_back(item);
    lineParts.push_back(item);
  }
  for (const auto &transformer : spec.transformers) {
    auto item = DP::DC::SSN::Transformer::make(transformer.id.toStdString(),
                                               Logger::Level::off);
    // The network format stores Vprimary/Vsecondary; this DC port takes
    // Vsecondary/Vprimary for its ideal voltage ratio.
    item->setParameters(1.0 / transformer.ratio, transformer.resistance,
                        transformer.inductance);
    item->connect({nodeAt(transformer.from), nodeAt(transformer.to)});
    components.push_back(item);
    transformers.push_back(item);
  }
  for (const auto &resistor : spec.resistors) {
    auto item = DP::DC::SSN::Resistor::make(resistor.id.toStdString(),
                                            Logger::Level::off);
    item->setParameters(resistor.resistance);
    const auto from =
        resistor.from.isEmpty() ? DP::SimNode::GND : nodeAt(resistor.from);
    const auto to =
        resistor.to.isEmpty() ? DP::SimNode::GND : nodeAt(resistor.to);
    if (from == DP::SimNode::GND && to == DP::SimNode::GND)
      throw std::invalid_argument("A DP DC resistor must connect to a bus.");
    item->connect({from, to});
    components.push_back(item);
    resistors.push_back(item);
  }
  for (const auto &switchSpec : spec.switches) {
    auto item = DP::DC::SSN::Switch::make(switchSpec.id.toStdString(),
                                          Logger::Level::off);
    item->setParameters(switchSpec.openResistance, switchSpec.closedResistance,
                        switchSpec.closed);
    const auto from =
        switchSpec.from.isEmpty() ? DP::SimNode::GND : nodeAt(switchSpec.from);
    const auto to =
        switchSpec.to.isEmpty() ? DP::SimNode::GND : nodeAt(switchSpec.to);
    if (from == DP::SimNode::GND && to == DP::SimNode::GND)
      throw std::invalid_argument("A DP DC switch must connect to a bus.");
    item->connect({from, to});
    components.push_back(item);
    switches.push_back(item);
  }
  for (const auto &currentSourceSpec : spec.currentSources) {
    const std::size_t index = busIndex(spec, currentSourceSpec.bus);
    const Real nominalVoltage = spec.buses[index].nominalVoltage > 0.0
                                    ? spec.buses[index].nominalVoltage
                                    : spec.voltage;
    if (!std::isfinite(nominalVoltage) || nominalVoltage <= 0.0)
      throw std::invalid_argument(
          "A DP DC current source needs a positive nominal bus voltage to "
          "convert its active-power setpoint to current.");
    auto item = DP::DC::SSN::CurrentSource::make(
        currentSourceSpec.id.toStdString(), Logger::Level::off);
    item->setParameters(currentSourceSpec.activePower / nominalVoltage);
    item->connect({DP::SimNode::GND, nodes[index]});
    components.push_back(item);
    currentSources.push_back(item);
  }
  for (const auto &load : spec.loads) {
    const std::size_t index = busIndex(spec, load.bus);
    const Real nominalVoltage = spec.buses[index].nominalVoltage > 0.0
                                    ? spec.buses[index].nominalVoltage
                                    : spec.voltage;
    auto item = DP::DC::SSN::ConstantPowerLoad::make(load.id.toStdString(),
                                                     Logger::Level::off);
    item->setParameters(load.activePower, nominalVoltage);
    item->connect({DP::SimNode::GND, nodes[index]});
    components.push_back(item);
    loads.push_back(item);
  }
  for (const auto &passive : spec.passives) {
    if (passive.kind == QStringLiteral("capacitor")) {
      auto item = DP::DC::SSN::Capacitor::make(passive.id.toStdString(),
                                               Logger::Level::off);
      item->setParameters(passive.value);
      item->connect({DP::SimNode::GND, nodeAt(passive.bus)});
      components.push_back(item);
      capacitors.push_back(item);
    } else {
      auto item = DP::DC::SSN::Inductor::make(passive.id.toStdString(),
                                              Logger::Level::off);
      item->setParameters(passive.value);
      item->connect({DP::SimNode::GND, nodeAt(passive.bus)});
      components.push_back(item);
      inductors.push_back(item);
    }
  }
  for (const auto &shunt : spec.shunts) {
    if (shunt.conductance <= 0.0)
      continue;
    auto item = DP::DC::SSN::Resistor::make(
        (shunt.id + QStringLiteral("_G")).toStdString(), Logger::Level::off);
    item->setParameters(1.0 / shunt.conductance);
    item->connect({DP::SimNode::GND, nodeAt(shunt.bus)});
    components.push_back(item);
    resistors.push_back(item);
  }

  SystemTopology system(0.0, SystemNodeList(nodes.begin(), nodes.end()),
                        components);
  Logger::setLogDirPath(GuiPaths::nativePath(logDir));
  auto logger = DataLogger::make(name.toStdString());
  const std::size_t plotIndex = busIndex(spec, spec.plotBus);
  if (spec.logBusVoltages) {
    logger->logAttribute("voltage", nodes[plotIndex]->attribute("v"));
    for (std::size_t i = 0; i < spec.buses.size(); ++i)
      logger->logAttribute("v_" + spec.buses[i].id.toStdString(),
                           nodes[i]->attribute("v"));
  }
  if (spec.logComponentCurrents) {
    for (const auto &component : components)
      logger->logAttribute("i_" + component->name(),
                           component->attribute("i_intf"));
    for (std::size_t i = 0; i < transformers.size(); ++i)
      logger->logAttribute("i_" + spec.transformers[i].id.toStdString() +
                               "_secondary",
                           transformers[i]->mSecondaryCurrent);
    if (!lineParts.empty())
      logger->logAttribute("current", lineParts.front()->attribute("i_intf"));
    else if (!resistors.empty())
      logger->logAttribute("current", resistors.front()->attribute("i_intf"));
    else if (!transformers.empty())
      logger->logAttribute("current",
                           transformers.front()->attribute("i_intf"));
  }
  if (spec.logPower && spec.logPowerSetpoints)
    for (std::size_t i = 0; i < loads.size(); ++i) {
      logger->logAttribute("p_load" + std::to_string(i + 1),
                           loads[i]->attribute("P_ref"));
      logger->logAttribute("q_load" + std::to_string(i + 1),
                           loads[i]->mReactivePower);
    }
  if (spec.logPower && spec.logPowerMeasurements)
    for (std::size_t i = 0; i < loads.size(); ++i)
      logger->logAttribute("active_power_load" + std::to_string(i + 1),
                           loads[i]->mMeasuredPower);

  Simulation simulation(name.toStdString(), Logger::Level::off);
  simulation.setSystem(system);
  simulation.setDomain(Domain::DP);
  simulation.setSolverType(Solver::Type::MNA);
  simulation.setTimeStep(step);
  simulation.setFinalTime(duration);
  simulation.addLogger(logger);
  for (const auto &event : spec.events) {
    if (event.type == QStringLiteral("load-step")) {
      const auto it =
          std::find_if(spec.loads.cbegin(), spec.loads.cend(),
                       [&event](const LoadSpec &load) {
                         return load.id == event.target &&
                                load.modelKind == QStringLiteral("pq-load");
                       });
      if (it == spec.loads.cend() ||
          event.parameter != QStringLiteral("activePowerW"))
        throw std::invalid_argument(
            "DP DC load steps require a PQ load and activePowerW field.");
      const auto index =
          static_cast<std::size_t>(std::distance(spec.loads.cbegin(), it));
      const auto bus = busIndex(spec, it->bus);
      const Real nominalVoltage = spec.buses[bus].nominalVoltage > 0.0
                                      ? spec.buses[bus].nominalVoltage
                                      : spec.voltage;
      if (index >= loads.size() || !loads[index])
        throw std::logic_error(
            "Validated DP DC load step has no assembled PQ load.");
      simulation.addEvent(std::make_shared<LoadPowerEvent>(
          event.time, loads[index], nominalVoltage, event.value));
      continue;
    }
    if (event.type == QStringLiteral("setpoint")) {
      if (event.target == spec.sourceId &&
          event.parameter == QStringLiteral("voltageV")) {
        simulation.addEvent(std::make_shared<TheveninVoltageEvent>(
            event.time, source, event.value));
        continue;
      }
      const auto it =
          std::find_if(spec.currentSources.cbegin(), spec.currentSources.cend(),
                       [&event](const CurrentSourceSpec &source) {
                         return source.id == event.target && source.controlled;
                       });
      if (it == spec.currentSources.cend() ||
          event.parameter != QStringLiteral("activePowerW"))
        throw std::invalid_argument(
            "DP DC setpoint events require a controlled current source and "
            "the activePowerW field.");
      const auto index = static_cast<std::size_t>(
          std::distance(spec.currentSources.cbegin(), it));
      const auto bus = busIndex(spec, it->bus);
      const Real nominalVoltage = spec.buses[bus].nominalVoltage > 0.0
                                      ? spec.buses[bus].nominalVoltage
                                      : spec.voltage;
      if (index >= currentSources.size() || !currentSources[index])
        throw std::logic_error(
            "Validated DP DC setpoint has no assembled SSN current source.");
      simulation.addEvent(std::make_shared<CurrentSourcePowerEvent>(
          event.time, currentSources[index], nominalVoltage, event.value));
      continue;
    }
    const auto it = std::find_if(
        spec.switches.cbegin(), spec.switches.cend(),
        [&event](const SwitchSpec &item) { return item.id == event.target; });
    if (it == spec.switches.cend())
      throw std::invalid_argument("DP DC switch event target does not exist.");
    const auto index =
        static_cast<std::size_t>(std::distance(spec.switches.cbegin(), it));
    if (index >= switches.size() || !switches[index])
      throw std::logic_error(
          "Validated DP DC switch event has no assembled SSN switch.");
    simulation.addEvent(
        DPsim::SwitchEvent::make(event.time, switches[index], event.state));
  }
  simulation.start();
  const int progressStride = std::max(1, stepCount / 100);
  for (int i = 0; i < stepCount && !(stopRequested && stopRequested->load());
       ++i) {
    try {
      simulation.next();
    } catch (const std::exception &error) {
      throw std::runtime_error("DP DC step " + std::to_string(i) +
                               " failed: " + error.what());
    }
    if (progress && ((i + 1) % progressStride == 0 || i + 1 == stepCount))
      progress(std::min(1.0, static_cast<double>(i + 1) / stepCount));
  }
  simulation.stop();

  const QString resultPath =
      QDir(logDir).filePath(name + QStringLiteral(".csv"));
  const auto samples =
      GuiNetworkResults::read(resultPath, spec, QStringLiteral("DP-DC"), step);
  return {
      {QStringLiteral("mode"), QStringLiteral("DP-DC")},
      {QStringLiteral("caseName"), QStringLiteral("Editable DC SSN network")},
      {QStringLiteral("xAxisLabel"), QStringLiteral("Time")},
      {QStringLiteral("xAxisUnit"), QStringLiteral("s")},
      {QStringLiteral("time"), samples.time},
      {QStringLiteral("plotSeries"), samples.plotSeries},
      {QStringLiteral("voltage"), samples.voltage},
      {QStringLiteral("current"), samples.current},
      {QStringLiteral("activePower"), samples.activePower},
      {QStringLiteral("reactivePower"), samples.reactivePower},
      {QStringLiteral("rawDataSources"),
       QVariantList{
           QVariantMap{{QStringLiteral("path"), resultPath},
                       {QStringLiteral("sampleCount"), samples.sampleCount}}}},
      {QStringLiteral("rawSampleCount"), samples.sampleCount},
      {QStringLiteral("frequency"), samples.frequency},
      {QStringLiteral("sampleCount"), samples.sampleCount},
      {QStringLiteral("plotBusName"), spec.buses[plotIndex].name},
      {QStringLiteral("plotLineName"), spec.plotLine},
      {QStringLiteral("cancelled"), stopRequested && stopRequested->load()}};
}

} // namespace GuiNetworkDcDpRunner
