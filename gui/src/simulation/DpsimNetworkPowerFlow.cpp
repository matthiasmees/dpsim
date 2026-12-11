// SPDX-License-Identifier: MPL-2.0

#include "DpsimNetworkPowerFlow.h"

#include "ComponentModelRegistry.h"
#include "DpsimCanvasCaseSupport.h"
#include "DpsimNetworkSignalNaming.h"
#include "GuiPaths.h"

#include <dpsim-models/SP/SP_Ph1_Load.h>
#include <dpsim-models/SP/SP_Ph1_NetworkInjection.h>
#include <dpsim-models/SP/SP_Ph1_PiLine.h>
#include <dpsim-models/SP/SP_Ph1_Shunt.h>
#include <dpsim-models/SP/SP_Ph1_Transformer.h>
#include <dpsim/PFSolver.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>

namespace GuiNetworkPowerFlow {
namespace {
using namespace DPsim;
using namespace CPS;
using namespace GuiNetworkCase;
using DpsimCanvasCaseSupport::powerFlowRoleForModel;

struct PowerFlowBranchReference {
  std::size_t fromBus = 0;
  std::size_t toBus = 0;
  Attribute<Matrix>::Ptr activePower;
  Attribute<Matrix>::Ptr reactivePower;
};

Model buildModel(
    const CaseSpec &spec,
    std::vector<PowerFlowBranchReference> *branchReferences = nullptr) {
  Model model;
  auto &nodes = model.nodes;
  auto &generatorModels = model.generators;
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
  SystemComponentList components;
  const QString pfSourceModel =
      componentModelForDomain(spec.sourceKind, QStringLiteral("PF"));
  if (pfSourceModel == QStringLiteral("SP::Ph1::NetworkInjection")) {
    auto source = SP::Ph1::NetworkInjection::make(spec.sourceId.toStdString(),
                                                  Logger::Level::off);
    source->setParameters(spec.voltage);
    source->setBaseVoltage(nominalVoltageForBus(spec, spec.sourceBus));
    source->modifyPowerFlowBusType(PowerflowBusType::VD);
    source->connect({nodes[busIndex(spec, spec.sourceBus)]});
    components.push_back(source);
    model.networkInjection = source;
  } else if (pfSourceModel != QStringLiteral("SP::Ph1::SynchronGenerator")) {
    requirePfModel(spec.sourceKind, QStringLiteral("SP::Ph1::NetworkInjection"),
                   spec.sourceId);
  }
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
                        lineSpec.conductance);
    line->setBaseVoltage(nominalVoltageForBus(spec, lineSpec.from));
    line->connect({nodes[busIndex(spec, lineSpec.from)],
                   nodes[busIndex(spec, lineSpec.to)]});
    if (branchReferences)
      branchReferences->push_back(
          {busIndex(spec, lineSpec.from), busIndex(spec, lineSpec.to),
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
    transformer->connect({nodes[busIndex(spec, transformerSpec.from)],
                          nodes[busIndex(spec, transformerSpec.to)]});
    if (branchReferences)
      branchReferences->push_back({busIndex(spec, transformerSpec.from),
                                   busIndex(spec, transformerSpec.to),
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
      branch->setBaseVoltage(nominalVoltageForBus(spec, resistorSpec.from));
      branch->connect({nodes[busIndex(spec, resistorSpec.from)],
                       nodes[busIndex(spec, resistorSpec.to)]});
      components.push_back(branch);
    } else {
      requirePfModel(QStringLiteral("resistor"),
                     QStringLiteral("SP::Ph1::Shunt"), resistorSpec.id);
      const QString bus =
          resistorSpec.from.isEmpty() ? resistorSpec.to : resistorSpec.from;
      auto resistor = SP::Ph1::Shunt::make(resistorSpec.id.toStdString(),
                                           Logger::Level::off);
      resistor->setParameters(1.0 / resistorSpec.resistance, 0.0);
      resistor->setBaseVoltage(nominalVoltageForBus(spec, bus));
      resistor->connect({nodes[busIndex(spec, bus)]});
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
    shunt->setBaseVoltage(nominalVoltageForBus(spec, passive.bus));
    shunt->connect({nodes[busIndex(spec, passive.bus)]});
    components.push_back(shunt);
  }
  for (const auto &shuntSpec : spec.shunts) {
    requirePfModel(QStringLiteral("shunt"), QStringLiteral("SP::Ph1::Shunt"),
                   shuntSpec.id);
    auto shunt =
        SP::Ph1::Shunt::make(shuntSpec.id.toStdString(), Logger::Level::off);
    shunt->setParameters(shuntSpec.conductance, shuntSpec.susceptance);
    shunt->setBaseVoltage(nominalVoltageForBus(spec, shuntSpec.bus));
    shunt->connect({nodes[busIndex(spec, shuntSpec.bus)]});
    components.push_back(shunt);
  }
  for (const auto &sw : spec.switches) {
    if (!sw.closed)
      continue;
    requirePfModel(QStringLiteral("switch"), QStringLiteral("SP::Ph1::PiLine"),
                   sw.id);
    if (sw.from.isEmpty() || sw.to.isEmpty()) {
      const QString bus = sw.from.isEmpty() ? sw.to : sw.from;
      auto shunt =
          SP::Ph1::Shunt::make(sw.id.toStdString(), Logger::Level::off);
      shunt->setParameters(1.0 / sw.closedResistance, 0.0);
      shunt->setBaseVoltage(nominalVoltageForBus(spec, bus));
      shunt->connect({nodes[busIndex(spec, bus)]});
      components.push_back(shunt);
      continue;
    }
    auto branch =
        SP::Ph1::PiLine::make(sw.id.toStdString(), Logger::Level::off);
    // A milliohm switch equivalent can make the Newton power-flow Jacobian
    // ill-conditioned. Keep the PF approximation numerically resolvable; DP
    // and EMT still use the exact configured switch model below.
    branch->setParameters(std::max(sw.closedResistance, 0.01), 1e-9, 1e-12,
                          1e-6);
    branch->setBaseVoltage(nominalVoltageForBus(spec, sw.from));
    branch->connect(
        {nodes[busIndex(spec, sw.from)], nodes[busIndex(spec, sw.to)]});
    components.push_back(branch);
  }
  for (const auto &generator : spec.generators) {
    requirePfModel(generator.modelKind,
                   QStringLiteral("SP::Ph1::SynchronGenerator"), generator.id);
    const Real baseVoltage = nominalVoltageForBus(spec, generator.bus);
    const QString configuredRole =
        powerFlowRoleForModel(generator.modelKind, generator.modelParameters);
    if (configuredRole != QStringLiteral("PQ") &&
        (generator.voltage / baseVoltage < 0.5 ||
         generator.voltage / baseVoltage > 1.5))
      throw std::invalid_argument(
          "A PV generator voltage setpoint must be between 0.5 and 1.5 per "
          "unit of its bus base.");
    auto component = SP::Ph1::SynchronGenerator::make(
        generator.id.toStdString(), Logger::Level::off);
    const PowerflowBusType generatorBusType =
        (generator.id == spec.sourceId &&
         generator.modelKind == spec.sourceKind) ||
                configuredRole == QStringLiteral("Slack")
            ? PowerflowBusType::VD
            : (configuredRole == QStringLiteral("PQ") ? PowerflowBusType::PQ
                                                      : PowerflowBusType::PV);
    component->setParameters(generator.ratedPower, baseVoltage,
                             generator.activePower, generator.voltage,
                             generatorBusType, generator.reactivePower);
    component->setBaseVoltage(baseVoltage);
    component->modifyPowerFlowBusType(generatorBusType);
    component->connect({nodes[busIndex(spec, generator.bus)]});
    components.push_back(component);
    generatorModels.insert_or_assign(generator.id.toStdString(), component);
  }
  for (const auto &loadSpec : spec.loads) {
    requirePfModel(loadSpec.modelKind, QStringLiteral("SP::Ph1::Load"),
                   loadSpec.id);
    auto load =
        SP::Ph1::Load::make(loadSpec.id.toStdString(), Logger::Level::off);
    load->setParameters(loadSpec.activePower, loadSpec.reactivePower,
                        nominalVoltageForBus(spec, loadSpec.bus));
    load->modifyPowerFlowBusType(PowerflowBusType::PQ);
    load->connect({nodes[busIndex(spec, loadSpec.bus)]});
    components.push_back(load);
  }
  for (const auto &currentSource : spec.currentSources) {
    auto load =
        SP::Ph1::Load::make(currentSource.id.toStdString(), Logger::Level::off);
    // Current-source setpoints use the injection sign convention in the
    // dynamic SSN runners. Represent the same injection as negative demand in
    // the PF model so DP/EMT initialize from a consistent operating point.
    load->setParameters(-currentSource.activePower,
                        -currentSource.reactivePower,
                        nominalVoltageForBus(spec, currentSource.bus));
    load->modifyPowerFlowBusType(PowerflowBusType::PQ);
    load->connect({nodes[busIndex(spec, currentSource.bus)]});
    components.push_back(load);
  }
  model.system = SystemTopology(
      spec.frequency, SystemNodeList(nodes.begin(), nodes.end()), components);
  return model;
}

QVariantMap runPF(const CaseSpec &spec, const QString &logDir,
                  const QString &name) {
  std::vector<PowerFlowBranchReference> branchReferences;
  Model model = buildModel(spec, &branchReferences);
  const auto &nodes = model.nodes;
  Logger::setLogDirPath(GuiPaths::nativePath(logDir));
  Simulation simulation(name.toStdString(), Logger::Level::off);
  simulation.setSystem(model.system);
  simulation.setTimeStep(0.01);
  simulation.setFinalTime(0.01);
  simulation.setDomain(Domain::SP);
  simulation.setSolverType(Solver::Type::NRP);
  // Imported CIM grids can contain several thousand buses. DPsim's default
  // polar PF solver visits every Jacobian entry, even when the network is
  // sparse. Use the sparse Jacobian with topology-based zero skipping so PF
  // work scales with connected branches rather than bus-count squared.
  simulation.setPFSolverUseSparse(true);
  simulation.setZeroSkipping(true);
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
    loadByBus[busIndex(spec, load.bus)] += load.activePower;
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
    labels.push_back(GuiNetworkResults::busDisplayName(spec, spec.buses[i].id));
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

} // namespace

Model build(const GuiNetworkCase::CaseSpec &spec) { return buildModel(spec); }

QVariantMap run(const GuiNetworkCase::CaseSpec &spec, const QString &logDir,
                const QString &name) {
  return runPF(spec, logDir, name);
}

} // namespace GuiNetworkPowerFlow
