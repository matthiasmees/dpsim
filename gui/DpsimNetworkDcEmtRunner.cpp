// SPDX-License-Identifier: MPL-2.0

#include "DpsimNetworkDcEmtRunner.h"

#include "ComponentModelRegistry.h"
#include "DpsimNetworkResultReader.h"
#include "GuiPaths.h"

#include <DPsim.h>
#include <dpsim-models/EMT/EMT_DC_SSN_Capacitor.h>
#include <dpsim-models/EMT/EMT_DC_SSN_ConstantPowerLoad.h>
#include <dpsim-models/EMT/EMT_DC_SSN_CurrentSource.h>
#include <dpsim-models/EMT/EMT_DC_SSN_Inductor.h>
#include <dpsim-models/EMT/EMT_DC_SSN_PiLine.h>
#include <dpsim-models/EMT/EMT_DC_SSN_Resistor.h>
#include <dpsim-models/EMT/EMT_DC_SSN_Switch.h>
#include <dpsim-models/EMT/EMT_DC_SSN_TheveninSource.h>
#include <dpsim-models/EMT/EMT_DC_SSN_Transformer.h>

#include <QDir>

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace GuiNetworkDcEmtRunner {
namespace {
using namespace CPS;
using namespace DPsim;
using namespace GuiNetworkCase;

class CurrentSourcePowerEvent final : public DPsim::Event {
public:
  CurrentSourcePowerEvent(Real time,
                          std::shared_ptr<EMT::DC::SSN::CurrentSource> source,
                          Real nominalVoltage, Real activePower)
      : Event(time), mSource(std::move(source)),
        mNominalVoltage(nominalVoltage), mActivePower(activePower) {}

  void execute() override {
    mSource->setParameters(mActivePower / mNominalVoltage);
  }

private:
  std::shared_ptr<EMT::DC::SSN::CurrentSource> mSource;
  Real mNominalVoltage;
  Real mActivePower;
};

class LoadPowerEvent final : public DPsim::Event {
public:
  LoadPowerEvent(Real time,
                 std::shared_ptr<EMT::DC::SSN::ConstantPowerLoad> load,
                 Real nominalVoltage, Real activePower)
      : Event(time), mLoad(std::move(load)), mNominalVoltage(nominalVoltage),
        mActivePower(activePower) {}

  void execute() override {
    mLoad->setParameters(mActivePower, mNominalVoltage);
  }

private:
  std::shared_ptr<EMT::DC::SSN::ConstantPowerLoad> mLoad;
  Real mNominalVoltage;
  Real mActivePower;
};

class TheveninVoltageEvent final : public DPsim::Event {
public:
  TheveninVoltageEvent(Real time,
                       std::shared_ptr<EMT::DC::SSN::TheveninSource> source,
                       Real voltage, Real resistance)
      : Event(time), mSource(std::move(source)), mVoltage(voltage),
        mResistance(resistance) {}

  void execute() override { mSource->setParameters(mVoltage, mResistance); }

private:
  std::shared_ptr<EMT::DC::SSN::TheveninSource> mSource;
  Real mVoltage;
  Real mResistance;
};

void requireDcOnlyCase(const CaseSpec &spec) {
  if (componentModelForDomain(spec.sourceKind, QStringLiteral("EMT-DC")) !=
      QStringLiteral("EMT::DC::SSN::TheveninSource"))
    throw std::invalid_argument(
        "DC EMT requires a source registered to the SSN Thevenin model.");
  if (!spec.generators.empty())
    throw std::invalid_argument(
        "This DC EMT path currently supports a Thevenin source, PiLines, "
        "PQ loads, current sources, resistors, capacitors, inductors, "
        "conductance shunts, switches, and two-winding transformers.");
  for (const auto &load : spec.loads)
    if (load.modelKind != QStringLiteral("pq-load"))
      throw std::invalid_argument(
          "DC EMT currently supports constant-power PQ loads only.");
  for (const auto &line : spec.lines)
    if (line.modelKind != QStringLiteral("pi-line") &&
        line.modelKind != QStringLiteral("rx-line") &&
        line.modelKind != QStringLiteral("ssn-pi-line"))
      throw std::invalid_argument(
          "DC EMT currently supports only lumped SSN PiLines.");
  for (const auto &passive : spec.passives)
    if (passive.kind != QStringLiteral("capacitor") &&
        passive.kind != QStringLiteral("inductor"))
      throw std::invalid_argument(
          "DC EMT supports SSN capacitors and inductors only.");
  for (const auto &event : spec.events)
    if (event.type != QStringLiteral("switch") &&
        !(event.type == QStringLiteral("load-step") &&
          event.parameter == QStringLiteral("activePowerW") &&
          std::any_of(spec.loads.cbegin(), spec.loads.cend(),
                      [&event](const LoadSpec &load) {
                        return load.id == event.target &&
                               load.modelKind == QStringLiteral("pq-load");
                      })) &&
        !(event.type == QStringLiteral("setpoint") &&
          ((event.parameter == QStringLiteral("activePowerW")) ||
           (event.target == spec.sourceId &&
            event.parameter == QStringLiteral("voltageV")))))
      throw std::invalid_argument(
          "DC EMT supports switch events, PQ-load active-power steps, "
          "controlled current-source power setpoints, and source-voltage "
          "steps.");
}
} // namespace

QVariantMap run(const CaseSpec &spec, const QString &logDir,
                const QString &name,
                const std::shared_ptr<std::atomic_bool> &stopRequested,
                const std::function<void(double)> &progress) {
  requireDcOnlyCase(spec);
  const Real step = spec.timeStep > 0.0 ? spec.timeStep : 50e-6;
  const Real duration = spec.duration;
  const Real requestedSteps = std::ceil(duration / step);
  constexpr Real maximumSteps = 10'000'000.0;
  if (!std::isfinite(requestedSteps) || requestedSteps < 1.0 ||
      requestedSteps > maximumSteps)
    throw std::invalid_argument(
        "DC EMT run requests too many steps. Increase the timestep or reduce "
        "the duration (maximum 10 million steps).");
  const int stepCount = static_cast<int>(requestedSteps);

  std::vector<EMT::SimNode::Ptr> nodes;
  nodes.reserve(spec.buses.size());
  for (const auto &bus : spec.buses)
    nodes.push_back(EMT::SimNode::make(bus.id.toStdString(), PhaseType::DC));
  const auto nodeAt = [&spec, &nodes](const QString &id) {
    return nodes.at(busIndex(spec, id));
  };

  SystemComponentList components;
  auto source = EMT::DC::SSN::TheveninSource::make(spec.sourceId.toStdString(),
                                                   Logger::Level::off);
  source->setParameters(spec.voltage, spec.sourceResistance);
  source->connect({EMT::SimNode::GND, nodeAt(spec.sourceBus)});
  components.push_back(source);

  std::vector<SimPowerComp<Real>::Ptr> lines;
  std::vector<std::shared_ptr<EMT::DC::SSN::Transformer>> transformers;
  std::vector<SimPowerComp<Real>::Ptr> resistors;
  std::vector<std::shared_ptr<EMT::DC::SSN::ConstantPowerLoad>> loads;
  std::vector<std::shared_ptr<EMT::DC::SSN::Switch>> switches;
  std::vector<std::shared_ptr<EMT::DC::SSN::CurrentSource>> currentSources;
  for (const auto &line : spec.lines) {
    auto item =
        EMT::DC::SSN::PiLine::make(line.id.toStdString(), Logger::Level::off);
    item->setParameters(line.resistance, line.inductance, line.capacitance,
                        line.conductance);
    item->connect({nodeAt(line.from), nodeAt(line.to)});
    components.push_back(item);
    lines.push_back(item);
  }
  for (const auto &transformer : spec.transformers) {
    auto item = EMT::DC::SSN::Transformer::make(transformer.id.toStdString(),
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
    auto item = EMT::DC::SSN::Resistor::make(resistor.id.toStdString(),
                                             Logger::Level::off);
    item->setParameters(resistor.resistance);
    const auto from =
        resistor.from.isEmpty() ? EMT::SimNode::GND : nodeAt(resistor.from);
    const auto to =
        resistor.to.isEmpty() ? EMT::SimNode::GND : nodeAt(resistor.to);
    if (from == EMT::SimNode::GND && to == EMT::SimNode::GND)
      throw std::invalid_argument("A DC resistor must connect to a bus.");
    item->connect({from, to});
    components.push_back(item);
    resistors.push_back(item);
  }
  for (const auto &currentSource : spec.currentSources) {
    const auto index = busIndex(spec, currentSource.bus);
    const Real nominalVoltage = spec.buses[index].nominalVoltage > 0.0
                                    ? spec.buses[index].nominalVoltage
                                    : spec.voltage;
    if (!std::isfinite(nominalVoltage) || nominalVoltage <= 0.0)
      throw std::invalid_argument(
          "A DC current source needs a positive nominal bus voltage to "
          "convert its active-power setpoint to current.");
    auto item = EMT::DC::SSN::CurrentSource::make(
        currentSource.id.toStdString(), Logger::Level::off);
    item->setParameters(currentSource.activePower / nominalVoltage);
    item->connect({EMT::SimNode::GND, nodes[index]});
    components.push_back(item);
    currentSources.push_back(item);
  }
  for (const auto &load : spec.loads) {
    const auto index = busIndex(spec, load.bus);
    const Real nominalVoltage = spec.buses[index].nominalVoltage > 0.0
                                    ? spec.buses[index].nominalVoltage
                                    : spec.voltage;
    auto item = EMT::DC::SSN::ConstantPowerLoad::make(load.id.toStdString(),
                                                      Logger::Level::off);
    item->setParameters(load.activePower, nominalVoltage);
    item->connect({EMT::SimNode::GND, nodes[index]});
    components.push_back(item);
    loads.push_back(item);
  }
  for (const auto &passive : spec.passives) {
    if (passive.kind == QStringLiteral("capacitor")) {
      auto item = EMT::DC::SSN::Capacitor::make(passive.id.toStdString(),
                                                Logger::Level::off);
      item->setParameters(passive.value);
      item->connect({EMT::SimNode::GND, nodeAt(passive.bus)});
      components.push_back(item);
    } else {
      auto item = EMT::DC::SSN::Inductor::make(passive.id.toStdString(),
                                               Logger::Level::off);
      item->setParameters(passive.value);
      item->connect({EMT::SimNode::GND, nodeAt(passive.bus)});
      components.push_back(item);
    }
  }
  for (const auto &shunt : spec.shunts) {
    if (shunt.conductance <= 0.0)
      continue;
    auto item = EMT::DC::SSN::Resistor::make(
        (shunt.id + QStringLiteral("_G")).toStdString(), Logger::Level::off);
    item->setParameters(1.0 / shunt.conductance);
    item->connect({EMT::SimNode::GND, nodeAt(shunt.bus)});
    components.push_back(item);
  }
  for (const auto &sw : spec.switches) {
    auto item =
        EMT::DC::SSN::Switch::make(sw.id.toStdString(), Logger::Level::off);
    item->setParameters(sw.openResistance, sw.closedResistance, sw.closed);
    item->connect({nodeAt(sw.from), nodeAt(sw.to)});
    components.push_back(item);
    switches.push_back(item);
  }

  SystemTopology system(spec.frequency,
                        SystemNodeList(nodes.begin(), nodes.end()), components);
  Logger::setLogDirPath(GuiPaths::nativePath(logDir));
  auto logger = DataLogger::make(name.toStdString());
  const auto plotIndex = busIndex(spec, spec.plotBus);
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
  if (spec.logComponentCurrents)
    for (std::size_t i = 0; i < transformers.size(); ++i)
      logger->logAttribute("i_" + spec.transformers[i].id.toStdString() +
                               "_secondary",
                           transformers[i]->mSecondaryCurrent);
  if (spec.logComponentCurrents && !lines.empty())
    logger->logAttribute("current", lines.front()->attribute("i_intf"));
  else if (spec.logComponentCurrents && !resistors.empty())
    logger->logAttribute("current", resistors.front()->attribute("i_intf"));
  else if (spec.logComponentCurrents && !transformers.empty())
    logger->logAttribute("current", transformers.front()->attribute("i_intf"));
  if (spec.logPower && spec.logPowerSetpoints)
    for (std::size_t i = 0; i < loads.size(); ++i) {
      logger->logAttribute("p_load" + std::to_string(i + 1),
                           loads[i]->attribute("P_ref"));
      logger->logAttribute("q_load" + std::to_string(i + 1),
                           loads[i]->attribute("Q_ref"));
    }
  if (spec.logPower && spec.logPowerMeasurements)
    for (std::size_t i = 0; i < loads.size(); ++i) {
      const auto suffix = std::to_string(i + 1);
      logger->logAttribute("measure_v_load" + suffix,
                           loads[i]->attribute("v_intf"));
      logger->logAttribute("measure_i_load" + suffix,
                           loads[i]->attribute("i_intf"));
    }

  Simulation simulation(name.toStdString(), Logger::Level::off);
  simulation.setSystem(system);
  simulation.setDomain(Domain::EMT);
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
            "DC EMT load steps require a PQ load and activePowerW field.");
      const auto index =
          static_cast<std::size_t>(std::distance(spec.loads.cbegin(), it));
      const auto bus = busIndex(spec, it->bus);
      const Real nominalVoltage = spec.buses[bus].nominalVoltage > 0.0
                                      ? spec.buses[bus].nominalVoltage
                                      : spec.voltage;
      if (index >= loads.size() || !loads[index])
        throw std::logic_error(
            "Validated DC EMT load step has no assembled PQ load.");
      simulation.addEvent(std::make_shared<LoadPowerEvent>(
          event.time, loads[index], nominalVoltage, event.value));
      continue;
    }
    if (event.type == QStringLiteral("setpoint")) {
      if (event.target == spec.sourceId &&
          event.parameter == QStringLiteral("voltageV")) {
        simulation.addEvent(std::make_shared<TheveninVoltageEvent>(
            event.time, source, event.value, spec.sourceResistance));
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
            "DC EMT setpoint events require a controlled current source and "
            "the activePowerW field.");
      const auto index = static_cast<std::size_t>(
          std::distance(spec.currentSources.cbegin(), it));
      const auto busIndexValue = busIndex(spec, it->bus);
      const Real nominalVoltage = spec.buses[busIndexValue].nominalVoltage > 0.0
                                      ? spec.buses[busIndexValue].nominalVoltage
                                      : spec.voltage;
      if (index >= currentSources.size() || !currentSources[index])
        throw std::logic_error(
            "Validated DC EMT setpoint has no assembled SSN current source.");
      simulation.addEvent(std::make_shared<CurrentSourcePowerEvent>(
          event.time, currentSources[index], nominalVoltage, event.value));
      continue;
    }
    const auto it = std::find_if(
        spec.switches.cbegin(), spec.switches.cend(),
        [&event](const SwitchSpec &sw) { return sw.id == event.target; });
    if (it == spec.switches.cend())
      throw std::invalid_argument("DC EMT switch event target does not exist.");
    const auto index =
        static_cast<std::size_t>(std::distance(spec.switches.cbegin(), it));
    if (index >= switches.size() || !switches[index])
      throw std::logic_error(
          "Validated DC EMT switch event has no assembled SSN switch.");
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
      throw std::runtime_error("DC EMT step " + std::to_string(i) +
                               " failed: " + error.what());
    }
    if (progress && ((i + 1) % progressStride == 0 || i + 1 == stepCount))
      progress(std::min(1.0, static_cast<double>(i + 1) / stepCount));
  }
  simulation.stop();

  const QString resultPath =
      QDir(logDir).filePath(name + QStringLiteral(".csv"));
  const auto samples =
      GuiNetworkResults::read(resultPath, spec, QStringLiteral("EMT-DC"), step);
  return {
      {QStringLiteral("mode"), QStringLiteral("EMT-DC")},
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

} // namespace GuiNetworkDcEmtRunner
