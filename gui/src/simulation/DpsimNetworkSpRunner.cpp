// SPDX-License-Identifier: MPL-2.0

#include "DpsimNetworkSpRunner.h"

#include "ComponentModelRegistry.h"
#include "DpsimNetworkPowerFlow.h"
#include "GuiPaths.h"

#include <DPsim.h>
#include <dpsim-models/SP/SP_Ph1_SSN_PiLine.h>
#include <dpsim-models/SP/SP_Ph1_SSN_Primitives.h>
#include <dpsim-models/SP/SP_Ph1_SSN_Transformer.h>
#include <dpsim/PFSolver.h>

#include <cmath>
#include <stdexcept>

namespace GuiNetworkSp {
namespace {
using namespace CPS;
using namespace DPsim;
using namespace GuiNetworkCase;

void requireModel(const QString &kind, const QString &expected,
                  const QString &componentId) {
  const QString model = componentModelForDomain(kind, QStringLiteral("SP"));
  if (model != expected)
    throw std::invalid_argument(
        QStringLiteral("No single-phase SSN model is registered for '%1' "
                       "(kind '%2').")
            .arg(componentId, kind)
            .toStdString());
}

QVariantMap runModel(const CaseSpec &spec, const QString &logDir,
                     const QString &name) {
  if (!spec.events.empty())
    throw std::invalid_argument(
        "SP currently does not support scheduled dynamic events.");
  const Real step = spec.timeStep > 0.0 ? spec.timeStep : 1e-4;
  const Real requestedSteps = std::ceil(spec.duration / step);
  constexpr Real maximumSteps = 10'000'000.0;
  if (!std::isfinite(requestedSteps) || requestedSteps < 1.0 ||
      requestedSteps > maximumSteps)
    throw std::invalid_argument(
        "SP simulation requests too many steps. Increase the timestep or "
        "reduce the duration (maximum 10 million steps).");

  // Start the single-phase transient from the same solved operating point used
  // by DP and EMT. Zero-starting every bus leaves remote nodes unenergized for
  // part of the run and makes otherwise valid large networks appear to have
  // zero voltage in the results.
  auto powerFlowModel = GuiNetworkPowerFlow::build(spec);
  Logger::setLogDirPath(GuiPaths::nativePath(logDir));
  Simulation powerFlow(name.toStdString() + "_PF", Logger::Level::off);
  powerFlow.setSystem(powerFlowModel.system);
  powerFlow.setTimeStep(0.01);
  powerFlow.setFinalTime(0.01);
  powerFlow.setDomain(Domain::SP);
  powerFlow.setSolverType(Solver::Type::NRP);
  powerFlow.setPFSolverUseSparse(true);
  powerFlow.setZeroSkipping(true);
  powerFlow.run();
  bool hasPowerFlowSolver = false;
  bool powerFlowConverged = true;
  for (const auto &solver : powerFlow.solvers()) {
    const auto pfSolver = std::dynamic_pointer_cast<PFSolver>(solver);
    if (!pfSolver)
      continue;
    hasPowerFlowSolver = true;
    powerFlowConverged = powerFlowConverged && pfSolver->converged();
  }
  if (!hasPowerFlowSolver || !powerFlowConverged)
    throw std::runtime_error("SP power-flow initialization did not converge.");

  std::vector<SP::SimNode::Ptr> nodes;
  nodes.reserve(spec.buses.size());
  for (std::size_t i = 0; i < spec.buses.size(); ++i)
    nodes.push_back(SimNode<Complex>::make(
        spec.buses[i].id.toStdString(), PhaseType::Single,
        std::vector<Complex>{powerFlowModel.nodes[i]->singleVoltage()}));
  const auto nodeAt = [&spec, &nodes](const QString &busId) {
    return nodes.at(busIndex(spec, busId));
  };

  SystemComponentList components;
  requireModel(spec.sourceKind, QStringLiteral("SP::Ph1::SSN::TheveninSource"),
               spec.sourceId);
  auto source = SP::Ph1::SSN::TheveninSource::make(spec.sourceId.toStdString(),
                                                   Logger::Level::off);
  source->setParameters(
      powerFlowModel.nodes[busIndex(spec, spec.sourceBus)]->singleVoltage(),
      spec.sourceResistance);
  source->connect({SP::SimNode::GND, nodeAt(spec.sourceBus)});
  components.push_back(source);

  for (const auto &transformer : spec.transformers) {
    requireModel(transformer.modelKind,
                 QStringLiteral("SP::Ph1::SSN::Transformer"), transformer.id);
    QString primaryBus = transformer.from;
    QString secondaryBus = transformer.to;
    Real primaryVoltage = transformer.primaryVoltage;
    Real secondaryVoltage = transformer.secondaryVoltage;
    Real ratio = transformer.ratio;
    Real phase = transformer.phase;
    // The SP transformer stamps its leakage and magnetizing branches on the
    // higher-voltage reference winding. Normalize the connection here so
    // imported endpoint ordering cannot select the low-voltage side as the
    // reference, while preserving the original ideal turns relationship.
    if (primaryVoltage < secondaryVoltage) {
      std::swap(primaryBus, secondaryBus);
      std::swap(primaryVoltage, secondaryVoltage);
      ratio = 1.0 / ratio;
      phase = -phase;
    }
    auto item = SP::Ph1::SSN::Transformer::make(transformer.id.toStdString(),
                                                transformer.id.toStdString(),
                                                Logger::Level::off, true);
    item->setParameters(primaryVoltage, secondaryVoltage,
                        transformer.ratedPower, ratio, phase,
                        transformer.resistance, transformer.inductance);
    item->setMagnetizingBranch(transformer.noLoadCurrent,
                               transformer.noLoadLoss);
    item->connect({nodeAt(primaryBus), nodeAt(secondaryBus)});
    components.push_back(item);
  }

  for (const auto &line : spec.lines) {
    const QString mapped =
        componentModelForDomain(line.modelKind, QStringLiteral("SP"));
    if (line.modelKind == QStringLiteral("ssn-rlc")) {
      requireModel(line.modelKind, QStringLiteral("SP::Ph1::SSN::SeriesRLC"),
                   line.id);
      auto branch = SP::Ph1::SSN::SeriesRLC::make(line.id.toStdString(),
                                                  Logger::Level::off);
      branch->setParameters(line.resistance, line.inductance, line.capacitance);
      branch->connect({nodeAt(line.from), nodeAt(line.to)});
      components.push_back(branch);
    } else {
      requireModel(line.modelKind, QStringLiteral("SP::Ph1::SSN::PiLine"),
                   line.id);
      if (mapped != QStringLiteral("SP::Ph1::SSN::PiLine"))
        throw std::invalid_argument("Unsupported SP line mapping.");
      auto branch =
          SP::Ph1::SSN::PiLine::make(line.id.toStdString(), Logger::Level::off);
      branch->setParameters(line.resistance, line.inductance, line.capacitance,
                            line.conductance);
      branch->connect({nodeAt(line.from), nodeAt(line.to)});
      components.push_back(branch);
    }
  }

  for (const auto &resistor : spec.resistors) {
    requireModel(QStringLiteral("resistor"),
                 QStringLiteral("SP::Ph1::SSN::Resistor"), resistor.id);
    auto branch = SP::Ph1::SSN::Resistor::make(resistor.id.toStdString(),
                                               Logger::Level::off);
    branch->setParameters(resistor.resistance);
    const SP::SimNode::Ptr from =
        resistor.from.isEmpty() ? SP::SimNode::GND : nodeAt(resistor.from);
    const SP::SimNode::Ptr to =
        resistor.to.isEmpty() ? SP::SimNode::GND : nodeAt(resistor.to);
    if (from == SP::SimNode::GND && to == SP::SimNode::GND)
      throw std::invalid_argument(
          "SP resistor must connect to at least one bus.");
    branch->connect({from, to});
    components.push_back(branch);
  }

  for (const auto &passive : spec.passives) {
    if (passive.kind == QStringLiteral("capacitor") ||
        passive.kind == QStringLiteral("ssn-capacitor")) {
      requireModel(passive.kind, QStringLiteral("SP::Ph1::SSN::Capacitor"),
                   passive.id);
      auto item = SP::Ph1::SSN::Capacitor::make(passive.id.toStdString(),
                                                Logger::Level::off);
      item->setParameters(passive.value);
      item->connect({SP::SimNode::GND, nodeAt(passive.bus)});
      components.push_back(item);
    } else if (passive.kind == QStringLiteral("piecewise-linear-inductor")) {
      requireModel(passive.kind,
                   QStringLiteral("SP::Ph1::SSN::PiecewiseLinearInductor"),
                   passive.id);
      const auto characteristic = piecewiseInductorCharacteristic(passive);
      auto item = SP::Ph1::SSN::PiecewiseLinearInductor::make(
          passive.id.toStdString(), Logger::Level::off);
      item->setParameters(spec.frequency, characteristic.fluxBreakpoints,
                          characteristic.currentBreakpoints);
      item->connect({SP::SimNode::GND, nodeAt(passive.bus)});
      components.push_back(item);
    } else if (passive.kind == QStringLiteral("inductor") ||
               passive.kind == QStringLiteral("ssn-inductor")) {
      requireModel(passive.kind, QStringLiteral("SP::Ph1::SSN::Inductor"),
                   passive.id);
      auto item = SP::Ph1::SSN::Inductor::make(passive.id.toStdString(),
                                               Logger::Level::off);
      item->setParameters(passive.value);
      item->connect({SP::SimNode::GND, nodeAt(passive.bus)});
      components.push_back(item);
    } else {
      throw std::invalid_argument("Unsupported single-phase passive kind: " +
                                  passive.kind.toStdString());
    }
  }

  for (const auto &shunt : spec.shunts) {
    if (shunt.conductance > 0.0) {
      auto item = SP::Ph1::SSN::Resistor::make(
          (shunt.id + QStringLiteral("_G")).toStdString(), Logger::Level::off);
      item->setParameters(1.0 / shunt.conductance);
      item->connect({SP::SimNode::GND, nodeAt(shunt.bus)});
      components.push_back(item);
    }
    const Real omega = 2.0 * std::acos(-1.0) * spec.frequency;
    if (shunt.susceptance > 0.0) {
      auto item = SP::Ph1::SSN::Capacitor::make(
          (shunt.id + QStringLiteral("_B")).toStdString(), Logger::Level::off);
      item->setParameters(shunt.susceptance / omega);
      item->connect({SP::SimNode::GND, nodeAt(shunt.bus)});
      components.push_back(item);
    } else if (shunt.susceptance < 0.0) {
      auto item = SP::Ph1::SSN::Inductor::make(
          (shunt.id + QStringLiteral("_B")).toStdString(), Logger::Level::off);
      item->setParameters(-1.0 / (omega * shunt.susceptance));
      item->connect({SP::SimNode::GND, nodeAt(shunt.bus)});
      components.push_back(item);
    }
  }

  for (const auto &sw : spec.switches) {
    requireModel(QStringLiteral("switch"),
                 QStringLiteral("SP::Ph1::SSN::Switch"), sw.id);
    auto item =
        SP::Ph1::SSN::Switch::make(sw.id.toStdString(), Logger::Level::off);
    item->setParameters(sw.openResistance, sw.closedResistance, sw.closed);
    item->connect({nodeAt(sw.from), nodeAt(sw.to)});
    components.push_back(item);
  }

  for (const auto &load : spec.loads) {
    if (std::abs(load.activePower) <= DOUBLE_EPSILON &&
        std::abs(load.reactivePower) <= DOUBLE_EPSILON)
      continue;
    requireModel(load.modelKind, QStringLiteral("SP::Ph1::SSN::ImpedanceLoad"),
                 load.id);
    auto item = SP::Ph1::SSN::ImpedanceLoad::make(load.id.toStdString(),
                                                  Logger::Level::off);
    item->setParameters(load.activePower, load.reactivePower,
                        nominalVoltageForBus(spec, load.bus));
    item->connect({SP::SimNode::GND, nodeAt(load.bus)});
    components.push_back(item);
  }

  for (const auto &generator : spec.generators) {
    const QString spModel =
        componentModelForDomain(generator.modelKind, QStringLiteral("SP"));
    const Complex nominalVoltage(nominalVoltageForBus(spec, generator.bus),
                                 0.0);
    if (spModel == QStringLiteral("SP::Ph1::SSN::SynchronGenerator")) {
      auto item = SP::Ph1::SSN::SynchronGenerator::make(
          generator.id.toStdString(), Logger::Level::off);
      item->setParameters(generator.activePower, generator.reactivePower,
                          nominalVoltage);
      item->connect({SP::SimNode::GND, nodeAt(generator.bus)});
      components.push_back(item);
    } else {
      requireModel(generator.modelKind,
                   QStringLiteral("SP::Ph1::SSN::PQInjection"), generator.id);
      auto item = SP::Ph1::SSN::PQInjection::make(generator.id.toStdString(),
                                                  Logger::Level::off);
      item->setParameters(generator.activePower, generator.reactivePower,
                          nominalVoltage);
      item->connect({SP::SimNode::GND, nodeAt(generator.bus)});
      components.push_back(item);
    }
  }

  for (const auto &injection : spec.currentSources) {
    requireModel(injection.controlled
                     ? QStringLiteral("controlled-current-source")
                     : QStringLiteral("current-source"),
                 QStringLiteral("SP::Ph1::SSN::CurrentSource"), injection.id);
    const Complex nominalVoltage(nominalVoltageForBus(spec, injection.bus),
                                 0.0);
    const Complex apparentPower(injection.activePower, injection.reactivePower);
    const Complex currentReference = -std::conj(apparentPower / nominalVoltage);
    auto item = SP::Ph1::SSN::CurrentSource::make(injection.id.toStdString(),
                                                  Logger::Level::off);
    item->setParameters(currentReference);
    item->connect({SP::SimNode::GND, nodeAt(injection.bus)});
    components.push_back(item);
  }

  SystemTopology topology(
      spec.frequency, SystemNodeList(nodes.begin(), nodes.end()), components);
  topology.initWithPowerflow(powerFlowModel.system, Domain::SP);
  Logger::setLogDirPath(GuiPaths::nativePath(logDir));
  Simulation simulation(name.toStdString(), Logger::Level::off);
  simulation.setSystem(topology);
  simulation.setDomain(Domain::SP);
  simulation.setTimeStep(step);
  simulation.setFinalTime(spec.duration);
  simulation.run();

  QVariantList labels, voltageV, voltagePu, voltageAngleDeg;
  for (std::size_t i = 0; i < nodes.size(); ++i) {
    const Complex voltage = nodes[i]->singleVoltage();
    const Real magnitude = std::abs(voltage);
    if (!std::isfinite(magnitude) || magnitude <= 0.0) {
      QStringList finalVoltages;
      for (std::size_t j = 0; j < nodes.size(); ++j)
        finalVoltages.push_back(
            QStringLiteral("%1=%2 V")
                .arg(spec.buses[j].name)
                .arg(std::abs(nodes[j]->singleVoltage()), 0, 'g', 6));
      throw std::runtime_error(
          QStringLiteral("SP returned an invalid voltage magnitude at %1: %2 V "
                         "(PF initialization was %3 V; final buses: %4).")
              .arg(spec.buses[i].name)
              .arg(magnitude, 0, 'g', 8)
              .arg(std::abs(powerFlowModel.nodes[i]->singleVoltage()), 0, 'g',
                   8)
              .arg(finalVoltages.join(QStringLiteral(", ")))
              .toStdString());
    }
    labels.push_back(spec.buses[i].name);
    voltageV.push_back(magnitude);
    voltagePu.push_back(magnitude / spec.buses[i].nominalVoltage);
    voltageAngleDeg.push_back(std::arg(voltage) * 180.0 / std::acos(-1.0));
  }
  return {
      {QStringLiteral("mode"), QStringLiteral("SP")},
      {QStringLiteral("caseName"), QStringLiteral("Editable DPsim network")},
      {QStringLiteral("xAxisLabel"), QStringLiteral("Bus number")},
      {QStringLiteral("labels"), labels},
      {QStringLiteral("voltageV"), voltageV},
      {QStringLiteral("voltagePu"), voltagePu},
      {QStringLiteral("voltageAngleDeg"), voltageAngleDeg},
      {QStringLiteral("durationSeconds"), spec.duration},
      {QStringLiteral("converged"), true}};
}
} // namespace

QVariantMap run(const GuiNetworkCase::CaseSpec &spec, const QString &logDir,
                const QString &name) {
  return runModel(spec, logDir, name);
}

} // namespace GuiNetworkSp
