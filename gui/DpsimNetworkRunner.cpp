// SPDX-License-Identifier: MPL-2.0

#include "DpsimNetworkRunner.h"
#include "ComponentModelRegistry.h"
#include "DpsimNetworkCaseSpec.h"
#include "DpsimNetworkResultReader.h"
#include "GfmParameterScaling.h"
#include "GuiPaths.h"
#include "SimulationAdapter.h"
#include "SimulationEventSupport.h"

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
#include <QStandardPaths>
#include <QUuid>

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using namespace DPsim;
using namespace CPS;
using namespace GuiNetworkCase;
using GuiNetworkResults::NetworkCsvResults;

class CallbackEvent final : public DPsim::Event {
public:
  CallbackEvent(Real time, std::function<void()> callback)
      : Event(time), mCallback(std::move(callback)) {}

  void execute() override { mCallback(); }

private:
  std::function<void()> mCallback;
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
  Logger::setLogDirPath(GuiPaths::nativePath(logDir));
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
        std::any_of(
            spec.generators.cbegin(), spec.generators.cend(),
            [&event](const GeneratorSpec &generator) {
              return generator.id == event.target &&
                     SimulationEventSupport::supportsMechanicalPowerSetpoint(
                         generator.modelKind, QStringLiteral("DP"));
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
      for (const std::string state :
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
      for (const std::string state :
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
  const NetworkCsvResults samples =
      GuiNetworkResults::read(resultPath, spec, "DP", step);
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
  Logger::setLogDirPath(GuiPaths::nativePath(logDir));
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
        for (const std::string state :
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
        for (const std::string state :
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
        for (const std::string state :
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

  const NetworkCsvResults samples =
      GuiNetworkResults::read(resultPath, spec, mode, step);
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
  const GuiNetworkCase::CaseSpec spec = GuiNetworkCase::parse(configuration);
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
  Logger::setLogDirPath(GuiPaths::nativePath(logDir));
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
