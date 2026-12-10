// SPDX-License-Identifier: MPL-2.0

#include "DpsimNetworkEmtRunner.h"
#include "ComponentModelRegistry.h"
#include "DpsimNetworkDcPowerFlow.h"
#include "DpsimNetworkEventScheduling.h"
#include "GflParameterScaling.h"
#include "GfmParameterScaling.h"
#include "GuiPaths.h"

#include <DPsim.h>
#include <dpsim-models/EMT/EMT_DC_SSN_Resistor.h>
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
#include <dpsim-models/EMT/EMT_Ph3_SSN_CurrentSource.h>
#include <dpsim-models/EMT/EMT_Ph3_SSN_Full_Serial_RLC.h>
#include <dpsim-models/EMT/EMT_Ph3_SSN_GFL.h>
#include <dpsim-models/EMT/EMT_Ph3_SSN_GFL_Split.h>
#include <dpsim-models/EMT/EMT_Ph3_SSN_GFM.h>
#include <dpsim-models/EMT/EMT_Ph3_SSN_ImpedanceLoad.h>
#include <dpsim-models/EMT/EMT_Ph3_SSN_InductionMotor.h>
#include <dpsim-models/EMT/EMT_Ph3_SSN_Inductor.h>
#include <dpsim-models/EMT/EMT_Ph3_SSN_MMC.h>
#include <dpsim-models/EMT/EMT_Ph3_SSN_PiLine.h>
#include <dpsim-models/EMT/EMT_Ph3_SSN_Resistor.h>
#include <dpsim-models/EMT/EMT_Ph3_SSN_Switch.h>
#include <dpsim-models/EMT/EMT_Ph3_SSN_SynchronGenerator4Order.h>
#include <dpsim-models/EMT/EMT_Ph3_SSN_SynchronGeneratorFullOrder.h>
#include <dpsim-models/EMT/EMT_Ph3_SSN_TheveninSource.h>
#include <dpsim-models/EMT/EMT_Ph3_SSN_Transformer.h>
#include <dpsim-models/EMT/EMT_Ph3_Shunt.h>
#include <dpsim-models/EMT/EMT_Ph3_Switch.h>
#include <dpsim-models/EMT/EMT_Ph3_SynchronGeneratorIdeal.h>
#include <dpsim-models/EMT/EMT_Ph3_Transformer.h>
#include <dpsim-models/EMT/EMT_Ph3_VoltageSource.h>
#include <dpsim-models/EMT/EMT_Ph3_VoltageSourceNorton.h>
#include <dpsim/Event.h>
#include <dpsim/PFSolver.h>

#include <QDir>
#include <QStandardPaths>
#include <QUuid>

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

namespace GuiNetworkEmtRunner {
namespace {
using namespace DPsim;
using namespace CPS;
using namespace GuiNetworkCase;
} // namespace

QString run(const GuiNetworkCase::CaseSpec &spec, const QString &logDir,
            const QString &name,
            const std::shared_ptr<std::atomic_bool> &stopRequested,
            const std::function<void(double)> &progress, Real step,
            Real duration, int stepCount,
            GuiNetworkPowerFlow::Model &powerFlowModel) {
  const auto &pfNodes = powerFlowModel.nodes;
  const auto &powerFlowGenerators = powerFlowModel.generators;
  SystemTopology &pfSystem = powerFlowModel.system;
  const GuiNetworkDcPowerFlow::Result dcPowerFlow =
      GuiNetworkDcPowerFlow::solve(spec);
  if (!dcPowerFlow.converged)
    throw std::runtime_error("HVDC power-flow initialization failed: " +
                             dcPowerFlow.error.toStdString());
  QString resultPath;

  std::vector<EMT::SimNode::Ptr> nodes;
  nodes.reserve(spec.buses.size() + spec.dcBuses.size());
  for (const auto &bus : spec.buses)
    nodes.push_back(EMT::SimNode::make(bus.id.toStdString(), PhaseType::ABC));
  std::map<QString, EMT::SimNode::Ptr> dcNodes;
  std::map<QString, std::size_t> dcBusIndices;
  for (std::size_t i = 0; i < spec.dcBuses.size(); ++i) {
    const Real initialVoltage =
        i < dcPowerFlow.busVoltagesV.size() &&
                std::isfinite(dcPowerFlow.busVoltagesV[i])
            ? dcPowerFlow.busVoltagesV[i]
            : spec.dcBuses[i].initialVoltage;
    auto node =
        EMT::SimNode::make(spec.dcBuses[i].id.toStdString(), PhaseType::DC);
    node->setInitialVoltage(Complex(initialVoltage, 0.0));
    dcNodes.emplace(spec.dcBuses[i].id, node);
    dcBusIndices.emplace(spec.dcBuses[i].id, i);
    nodes.push_back(std::move(node));
  }
  const bool usesNetworkInjection =
      componentModelForDomain(spec.sourceKind, QStringLiteral("EMT")) ==
      QStringLiteral("EMT::Ph3::SSN::TheveninSource");
  const auto referenceGenerator =
      std::find_if(spec.generators.cbegin(), spec.generators.cend(),
                   [&spec](const GeneratorSpec &generator) {
                     return generator.id == spec.sourceId &&
                            generator.modelKind == spec.sourceKind;
                   });
  if (!usesNetworkInjection && referenceGenerator == spec.generators.cend())
    throw std::invalid_argument(
        "The EMT network needs a registered SSN grid source or a "
        "voltage-forming synchronous generator/grid-forming inverter.");
  SystemComponentList components;
  using CurrentSourceReference =
      GuiNetworkSimulation::CurrentSourcePowerReferences<
          EMT::Ph3::SSN::CurrentSource>;
  std::vector<std::shared_ptr<CurrentSourceReference>> currentSourceReferences;
  std::vector<std::pair<QString, std::shared_ptr<EMT::Ph3::SSN::CurrentSource>>>
      cimConverterEquivalentSources;
  if (usesNetworkInjection) {
    auto ssnNetworkSource = EMT::Ph3::SSN::TheveninSource::make(
        spec.sourceId.toStdString(), Logger::Level::off);
    const Complex sourceBusVoltage =
        pfNodes[GuiNetworkCase::busIndex(spec, spec.sourceBus)]
            ->singleVoltage();
    ssnNetworkSource->setParameters(RMS3PH_TO_PEAK1PH * sourceBusVoltage,
                                    spec.frequency, spec.sourceResistance);
    if (!powerFlowModel.networkInjection)
      throw std::runtime_error(
          "Power-flow initialization did not retain the network injection.");
    const Complex sourcePower(
        **powerFlowModel.networkInjection->mActivePowerInjection,
        **powerFlowModel.networkInjection->mReactivePowerInjection);
    const Complex phaseCurrentRms =
        std::conj(sourcePower / (std::sqrt(3.0) * sourceBusVoltage));
    ssnNetworkSource->setPowerFlowInitialCurrent(phaseCurrentRms);
    ssnNetworkSource->connect(
        {EMT::SimNode::GND,
         nodes[GuiNetworkCase::busIndex(spec, spec.sourceBus)]});
    components.push_back(ssnNetworkSource);
  }
  for (const auto &currentSourceSpec : spec.currentSources) {
    const QString model = componentModelForDomain(
        currentSourceSpec.controlled
            ? QStringLiteral("controlled-current-source")
            : QStringLiteral("current-source"),
        QStringLiteral("EMT"));
    if (model != QStringLiteral("EMT::Ph3::SSN::CurrentSource"))
      throw std::invalid_argument("No registered three-phase EMT SSN current "
                                  "source model for " +
                                  currentSourceSpec.id.toStdString() + ".");
    const Complex busVoltage =
        pfNodes[GuiNetworkCase::busIndex(spec, currentSourceSpec.bus)]
            ->singleVoltage();
    if (std::abs(busVoltage) <= std::numeric_limits<Real>::epsilon())
      throw std::invalid_argument("Cannot initialize current source on a zero-"
                                  "voltage bus: " +
                                  currentSourceSpec.id.toStdString() + ".");
    const Complex apparentPower(currentSourceSpec.activePower,
                                currentSourceSpec.reactivePower);
    const Complex phaseACurrentPeak =
        -RMS_TO_PEAK * std::conj(apparentPower / (std::sqrt(3.0) * busVoltage));
    auto currentSource = EMT::Ph3::SSN::CurrentSource::make(
        currentSourceSpec.id.toStdString(), Logger::Level::off);
    currentSource->setParameters(phaseACurrentPeak, spec.frequency);
    currentSource->connect(
        {EMT::SimNode::GND,
         nodes[GuiNetworkCase::busIndex(spec, currentSourceSpec.bus)]});
    components.push_back(currentSource);
    if (currentSourceSpec.controlled)
      currentSourceReferences.push_back(
          std::make_shared<CurrentSourceReference>(
              currentSourceSpec.id.toStdString(), busVoltage, spec.frequency,
              currentSourceSpec.activePower, currentSourceSpec.reactivePower,
              currentSource));
  }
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
  std::vector<std::shared_ptr<EMT::Ph3::SSN::SynchronGeneratorFullOrder>>
      fullOrderSynchronousGenerators;
  std::vector<std::shared_ptr<EMT::Ph3::SSN::ImpedanceLoad>> ssnLoads;
  std::vector<std::shared_ptr<EMT::Ph3::SSN_InductionMotor>> inductionMotors;
  std::vector<std::shared_ptr<EMT::Ph3::SSN::Switch>> switchComponents;
  std::vector<std::shared_ptr<EMT::Ph3::SSN_MMC>> mmcConverters;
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
      auto ssnLine =
          EMT::Ph3::SSN::PiLine::make(ls.id.toStdString(), Logger::Level::off);
      ssnLine->setParameters(
          Math::singlePhaseParameterToThreePhase(ls.resistance),
          Math::singlePhaseParameterToThreePhase(ls.inductance),
          Math::singlePhaseParameterToThreePhase(ls.capacitance),
          Matrix::Identity(3, 3) * ls.conductance);
      line = ssnLine;
    } else {
      throw std::invalid_argument(
          "No registered three-phase EMT SSN line model for " +
          ls.id.toStdString() + ".");
    }
    line->connect({nodes[GuiNetworkCase::busIndex(spec, ls.from)],
                   nodes[GuiNetworkCase::busIndex(spec, ls.to)]});
    components.push_back(line);
    lines.push_back(line);
  }
  std::vector<std::shared_ptr<EMT::DC::SSN::Resistor>> dcBranches;
  std::vector<std::shared_ptr<EMT::DC::SSN::PiLine>> dcPiLines;
  for (const auto &line : spec.dcLines) {
    if (line.inductance > 0.0 || line.capacitance > 0.0 ||
        line.conductance > 0.0 ||
        line.modelKind == QStringLiteral("ssn-pi-line")) {
      auto branch =
          EMT::DC::SSN::PiLine::make(line.id.toStdString(), Logger::Level::off);
      branch->setParameters(line.resistance, line.inductance, line.capacitance,
                            line.conductance, line.initialCurrent);
      branch->connect({dcNodes.at(line.from), dcNodes.at(line.to)});
      components.push_back(branch);
      dcPiLines.push_back(branch);
      continue;
    }
    auto branch =
        EMT::DC::SSN::Resistor::make(line.id.toStdString(), Logger::Level::off);
    branch->setParameters(line.resistance);
    branch->connect({dcNodes.at(line.from), dcNodes.at(line.to)});
    components.push_back(branch);
    dcBranches.push_back(branch);
  }
  for (const auto &bus : spec.dcBuses) {
    // The DC power-flow solver honors grounded/shunt buses. Stamp the same
    // reference into the EMT MNA model so an otherwise floating bipolar DC
    // cable has a defined common-mode potential.
    const Real conductance = bus.shuntConductance + (bus.grounded ? 1e6 : 0.0);
    if (conductance <= 0.0)
      continue;
    auto ground = EMT::DC::SSN::Resistor::make(
        (QStringLiteral("dc-ground-") + bus.id).toStdString(),
        Logger::Level::off);
    ground->setParameters(1.0 / conductance);
    ground->connect({dcNodes.at(bus.id), EMT::SimNode::GND});
    components.push_back(ground);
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
    transformer->connect({nodes[GuiNetworkCase::busIndex(spec, ts.from)],
                          nodes[GuiNetworkCase::busIndex(spec, ts.to)]});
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
    auto resistor =
        EMT::Ph3::SSN::Resistor::make(rs.id.toStdString(), Logger::Level::off);
    resistor->setParameters(
        Math::singlePhaseParameterToThreePhase(rs.resistance));
    resistor->connect(
        {rs.from.isEmpty() ? EMT::SimNode::GND
                           : nodes[GuiNetworkCase::busIndex(spec, rs.from)],
         rs.to.isEmpty() ? EMT::SimNode::GND
                         : nodes[GuiNetworkCase::busIndex(spec, rs.to)]});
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
        component->connect({nodes[GuiNetworkCase::busIndex(spec, passive.bus)],
                            EMT::SimNode::GND});
        components.push_back(component);
        continue;
      }
      throw std::invalid_argument(
          "No registered three-phase EMT SSN capacitor model for " +
          passive.id.toStdString() + ".");
    } else {
      if (emtSsnModel == QStringLiteral("EMT::Ph3::SSN::Inductor")) {
        auto component = EMT::Ph3::SSN::Inductor::make(passive.id.toStdString(),
                                                       Logger::Level::off);
        component->setParameters(
            Math::singlePhaseParameterToThreePhase(passive.value));
        component->connect({nodes[GuiNetworkCase::busIndex(spec, passive.bus)],
                            EMT::SimNode::GND});
        components.push_back(component);
        continue;
      }
      if (passive.kind == QStringLiteral("piecewise-linear-inductor") &&
          emtSsnModel == QStringLiteral("EMT::Ph3::PiecewiseLinearInductor")) {
        const auto characteristic =
            GuiNetworkCase::piecewiseInductorCharacteristic(passive);
        auto component = EMT::Ph3::PiecewiseLinearInductor::make(
            passive.id.toStdString(), Logger::Level::off);
        component->setParameters(characteristic.fluxBreakpoints,
                                 characteristic.currentBreakpoints);
        component->connect(
            {EMT::SimNode::GND,
             nodes[GuiNetworkCase::busIndex(spec, passive.bus)]});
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
      resistor->connect({nodes[GuiNetworkCase::busIndex(spec, shuntSpec.bus)],
                         EMT::SimNode::GND});
      components.push_back(resistor);
    }
    if (shuntSpec.susceptance > 0.0) {
      auto capacitor = EMT::Ph3::SSN::Capacitor::make(
          shuntSpec.id.toStdString() + "_B", Logger::Level::off);
      capacitor->setParameters(Matrix::Identity(3, 3) *
                               (shuntSpec.susceptance / omega));
      capacitor->connect({nodes[GuiNetworkCase::busIndex(spec, shuntSpec.bus)],
                          EMT::SimNode::GND});
      components.push_back(capacitor);
    } else if (shuntSpec.susceptance < 0.0) {
      auto inductor = EMT::Ph3::SSN::Inductor::make(
          shuntSpec.id.toStdString() + "_B", Logger::Level::off);
      inductor->setParameters(Matrix::Identity(3, 3) *
                              (-1.0 / (omega * shuntSpec.susceptance)));
      inductor->connect({nodes[GuiNetworkCase::busIndex(spec, shuntSpec.bus)],
                         EMT::SimNode::GND});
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
        {sw.from.isEmpty() ? EMT::SimNode::GND
                           : nodes[GuiNetworkCase::busIndex(spec, sw.from)],
         sw.to.isEmpty() ? EMT::SimNode::GND
                         : nodes[GuiNetworkCase::busIndex(spec, sw.to)]});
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
                          GuiNetworkCase::nominalVoltageForBus(spec, ls.bus));
      load->connect({nodes[GuiNetworkCase::busIndex(spec, ls.bus)]});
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
      motor->connect(
          {EMT::SimNode::GND, nodes[GuiNetworkCase::busIndex(spec, ls.bus)]});
      components.push_back(motor);
      inductionMotors.push_back(motor);
      ssnLoads.push_back(nullptr);
    } else {
      throw std::invalid_argument(
          "The selected EMT load has no supported SSN assembly.");
    }
  }

  for (const auto &generator : spec.generators) {
    const auto bus = nodes[GuiNetworkCase::busIndex(spec, generator.bus)];
    const QVariantMap &parameters = generator.modelParameters;
    const auto hvdc =
        std::find_if(spec.hvdcConverters.cbegin(), spec.hvdcConverters.cend(),
                     [&generator](const HvdcConverterSpec &converter) {
                       return converter.id == generator.id;
                     });
    if (hvdc != spec.hvdcConverters.cend()) {
      const auto pfGenerator =
          powerFlowGenerators.find(generator.id.toStdString());
      if (pfGenerator == powerFlowGenerators.end())
        throw std::runtime_error(
            "Power-flow initialization did not create a solved model for " +
            generator.id.toStdString() + ".");
      const Complex operatingPower = pfGenerator->second->getApparentPower();
      const Real dcVoltage =
          dcPowerFlow.busVoltagesV.at(dcBusIndices.at(hvdc->positiveDcBus)) -
          dcPowerFlow.busVoltagesV.at(dcBusIndices.at(hvdc->negativeDcBus));
      const Real nominalDcVoltage =
          hvdc->ratedDcVoltage > 1.0 ? hvdc->ratedDcVoltage : dcVoltage;
      const Real ratedPower = std::max<Real>(
          generator.ratedPower,
          std::hypot(operatingPower.real(), operatingPower.imag()));
      const Real omega = 2.0 * std::acos(-1.0) * spec.frequency;
      const Real vBaseAc = std::sqrt(2.0 / 3.0) * generator.voltage;
      const Real iBaseAc = (2.0 / 3.0) * ratedPower / vBaseAc;
      const Real zBaseAc = vBaseAc / iBaseAc;
      const Real armInductance = 0.15 * zBaseAc / omega;
      const Real armResistance = 0.0015 * zBaseAc;
      const Real dcBaseVoltage = nominalDcVoltage > 1.0
                                     ? nominalDcVoltage
                                     : std::max<Real>(dcVoltage, 1.0);
      const Real submoduleCapacitance =
          parameters
              .value(QStringLiteral("submoduleCapacitanceF"),
                     1.758e-3 * ratedPower / 1e9 * 640e3 / dcBaseVoltage)
              .toDouble();
      const UInt submodules = static_cast<UInt>(std::max(
          1, parameters.value(QStringLiteral("submodulesPerArm"), 36).toInt()));

      auto converter = EMT::Ph3::SSN_MMC::make(generator.id.toStdString(),
                                               Logger::Level::off);
      converter->setNumericalLinearizationParameters(1e-6, 1e-8);
      converter->setParameters(spec.frequency, generator.voltage, dcBaseVoltage,
                               armInductance, armResistance,
                               submoduleCapacitance, submodules, 0.0, 0.0);
      converter->setPLL(180.0 / vBaseAc, 3200.0 / vBaseAc, true);
      converter->setOutputCurrentController(0.6 * zBaseAc, 6.0 * zBaseAc);
      converter->setCirculatingCurrentController(zBaseAc, 5.0 * zBaseAc);
      converter->setEnergyController(0.0, 0.0, false);
      converter->setZeroSequenceCurrentController(0.0, 0.0);
      if (hvdc->regulatesDcVoltage) {
        const Real reference =
            hvdc->dcVoltageSetpoint > 1.0 ? hvdc->dcVoltageSetpoint : dcVoltage;
        converter->setDcVoltageControl(reference, 4.0 * iBaseAc / dcBaseVoltage,
                                       100.0 * iBaseAc / dcBaseVoltage);
      } else {
        // The active-power controller output is an AC d-axis current
        // reference, so zero gains silently turn this mode into zero current
        // even when a nonzero power setpoint is supplied. Scale its PI gains
        // from the converter's own current and power bases, matching the
        // dimensional convention used by the reactive-power controller.
        converter->setActivePowerControl(
            operatingPower.real(),
            parameters
                .value(QStringLiteral("activePowerKp"),
                       (0.5 / 3.0) * iBaseAc / ratedPower)
                .toDouble(),
            parameters
                .value(QStringLiteral("activePowerKi"), iBaseAc / ratedPower)
                .toDouble());
      }
      converter->setReactivePowerControl(operatingPower.imag(),
                                         (0.5 / 3.0) * iBaseAc / ratedPower,
                                         iBaseAc / ratedPower);
      converter->setInitialOperatingPoint(operatingPower.real(),
                                          operatingPower.imag());
      converter->connect({bus, dcNodes.at(hvdc->positiveDcBus),
                          dcNodes.at(hvdc->negativeDcBus)});
      components.push_back(converter);
      mmcConverters.push_back(converter);
      continue;
    }
    if (parameters.contains(QStringLiteral("cgmesConverterType"))) {
      // These imported converters have no CGMES DY controller profile. A
      // generic GFL controller invents control dynamics that are absent from
      // the archive and can become unstable on the full-grid HVDC case. Keep
      // the solved AC-terminal P/Q injection as a balanced SSN current-source
      // equivalent until the corresponding converter/DC controls are modeled.
      const auto pfGenerator =
          powerFlowGenerators.find(generator.id.toStdString());
      if (pfGenerator == powerFlowGenerators.end())
        throw std::runtime_error(
            "Power-flow initialization did not create a solved model for " +
            generator.id.toStdString() + ".");
      const Complex busVoltage =
          pfNodes[GuiNetworkCase::busIndex(spec, generator.bus)]
              ->singleVoltage();
      if (std::abs(busVoltage) <= std::numeric_limits<Real>::epsilon())
        throw std::invalid_argument(
            "Cannot initialize imported converter on a zero-voltage bus: " +
            generator.id.toStdString() + ".");
      const Complex apparentPower = pfGenerator->second->getApparentPower();
      const Complex phaseACurrentPeak =
          -RMS_TO_PEAK *
          std::conj(apparentPower / (std::sqrt(3.0) * busVoltage));
      auto source = EMT::Ph3::SSN::CurrentSource::make(
          generator.id.toStdString(), Logger::Level::off);
      source->setParameters(phaseACurrentPeak, spec.frequency);
      source->connect({EMT::SimNode::GND, bus});
      components.push_back(source);
      currentSourceReferences.push_back(
          std::make_shared<CurrentSourceReference>(
              generator.id.toStdString(), busVoltage, spec.frequency,
              apparentPower.real(), apparentPower.imag(), source));
      cimConverterEquivalentSources.emplace_back(generator.id, source);
      continue;
    }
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
      const GfmPhysicalParameters gfmParameters = scaleGfmParameters(
          parameters, generator.voltage, generator.ratedPower, spec.frequency);
      const GfmControllerParameters controller =
          scaleGfmControllerParameters(parameters, gfmParameters);
      const Real lf = gfmParameters.filterInductanceH;
      const Real cf = gfmParameters.filterCapacitanceF;
      const Real rf = gfmParameters.filterResistanceOhm;
      const Real rc = gfmParameters.converterResistanceOhm;
      const Real omega = 2.0 * std::acos(-1.0) * spec.frequency;
      const Real reactivePowerFromPowerFlow =
          pfGenerator->second->getApparentPower().imag();
      auto component = EMT::Ph3::SSN_GFM::make(generator.id.toStdString(),
                                               Logger::Level::off);
      component->setNumericalLinearizationParameters(1e-6, 1e-8);
      component->setParameters(
          lf, cf, rf, rc, nominalPeakPhaseVoltage, omega, generator.activePower,
          reactivePowerFromPowerFlow, gfmParameters.virtualInertiaKgM2,
          gfmParameters.dampingCoefficient,
          parameters
              .value(QStringLiteral("voltageDroopGain"),
                     GfmParameterDefaults::voltageDroopGain)
              .toDouble(),
          parameters
              .value(QStringLiteral("reactiveIntegralGain"),
                     GfmParameterDefaults::reactiveIntegralGain)
              .toDouble(),
          controller.kpVoltage, controller.kiVoltage, controller.kpCurrent,
          controller.kiCurrent, controller.activeDampingGain,
          controller.powerFilterCutoffRadPerSecond,
          controller.delayBandwidthRadPerSecond);
      component->setGridCurrentFeedforward(controller.gridCurrentFeedforward);
      component->setVirtualImpedance(controller.virtualResistanceOhm,
                                     controller.virtualReactanceOhm);
      component->setReactivePowerDroop(
          gfmParameters.reactivePowerDroopVoltsPerVar,
          controller.reactiveDroopCutoffRadPerSecond);
      component->connect({EMT::SimNode::GND, bus});
      components.push_back(component);
      gridFormingConverters.push_back(component);
    } else if (emtSsnModel == QStringLiteral("EMT::Ph3::SSN_GFL") ||
               emtSsnModel == QStringLiteral("EMT::Ph3::SSN_GFL_Split")) {
      const QVariantMap &parameters = generator.modelParameters;
      const auto pfGenerator =
          powerFlowGenerators.find(generator.id.toStdString());
      if (pfGenerator == powerFlowGenerators.end())
        throw std::runtime_error(
            "Power-flow initialization did not create a solved model for " +
            generator.id.toStdString() + ".");
      const GflParameters gfl = scaleGflParameters(
          parameters, GuiNetworkCase::nominalVoltageForBus(spec, generator.bus),
          generator.ratedPower, spec.frequency);
      const auto configure = [&](auto &component) {
        component->setParameters(
            gfl.filterInductanceH, gfl.filterCapacitanceF,
            gfl.filterResistanceOhm, gfl.couplingResistanceOhm,
            2.0 * std::acos(-1.0) * spec.frequency, gfl.pllKp, gfl.pllKi,
            gfl.powerFilterCutoffHz * 2.0 * std::acos(-1.0),
            generator.activePower,
            pfGenerator->second->getApparentPower().imag(), gfl.powerKp,
            gfl.powerKi, gfl.currentKp, gfl.currentKi);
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
          value(QStringLiteral("activePowerW"), generator.activePower),
          value(QStringLiteral("reactivePowerVar"),
                pfGenerator->second->getApparentPower().imag()),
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
      const QVariantMap &parameters = generator.modelParameters;
      if (model ==
          QStringLiteral("EMT::Ph3::SSN::SynchronGeneratorFullOrder")) {
        auto fullOrder = EMT::Ph3::SSN::SynchronGeneratorFullOrder::make(
            generator.id.toStdString(), Logger::Level::off);
        fullOrder->setParametersOperationalPerUnit(
            generator.ratedPower, generator.voltage, spec.frequency,
            parameters.value(QStringLiteral("poleNumber"), 2).toInt(),
            parameters.value(QStringLiteral("nominalFieldCurrentA"), 1300.0)
                .toDouble(),
            parameters.value(QStringLiteral("resistancePu"), 0.003).toDouble(),
            parameters.value(QStringLiteral("xdPu"), 1.8).toDouble(),
            parameters.value(QStringLiteral("xqPu"), 1.7).toDouble(),
            parameters.value(QStringLiteral("xdTransientPu"), 0.3).toDouble(),
            parameters.value(QStringLiteral("xqTransientPu"), 0.55).toDouble(),
            parameters.value(QStringLiteral("xdSubtransientPu"), 0.2)
                .toDouble(),
            parameters.value(QStringLiteral("xqSubtransientPu"), 0.2)
                .toDouble(),
            parameters.value(QStringLiteral("leakageInductancePu"), 0.15)
                .toDouble(),
            parameters.value(QStringLiteral("td0TransientSeconds"), 8.0)
                .toDouble(),
            parameters.value(QStringLiteral("tq0TransientSeconds"), 0.4)
                .toDouble(),
            parameters.value(QStringLiteral("td0SubtransientSeconds"), 0.03)
                .toDouble(),
            parameters.value(QStringLiteral("tq0SubtransientSeconds"), 0.05)
                .toDouble(),
            parameters.value(QStringLiteral("inertiaSeconds"), 3.5).toDouble());
        if (parameters.value(QStringLiteral("governorEnabled")).toBool())
          fullOrder->setGovernorTurbineParameters(
              parameters.value(QStringLiteral("governorDroop"), 0.05)
                  .toDouble(),
              parameters
                  .value(QStringLiteral("governorTimeConstantSeconds"), 0.2)
                  .toDouble(),
              parameters
                  .value(QStringLiteral("turbineTimeConstantSeconds"), 0.5)
                  .toDouble());
        fullOrder->connect({EMT::SimNode::GND, bus});
        components.push_back(fullOrder);
        fullOrderSynchronousGenerators.push_back(fullOrder);
        continue;
      }
      if (model != QStringLiteral("EMT::Ph3::SSN::SynchronGenerator4Order"))
        throw std::invalid_argument(
            "No registered three-phase EMT SSN generator model for " +
            generator.id.toStdString() + ".");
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
      if (parameters.value(QStringLiteral("governorEnabled")).toBool())
        component->setGovernorTurbineParameters(
            parameters.value(QStringLiteral("governorDroop"), 0.05).toDouble(),
            parameters.value(QStringLiteral("governorTimeConstantSeconds"), 0.2)
                .toDouble(),
            parameters.value(QStringLiteral("turbineTimeConstantSeconds"), 0.5)
                .toDouble());
      const auto pfGenerator =
          powerFlowGenerators.find(generator.id.toStdString());
      if (pfGenerator == powerFlowGenerators.end())
        throw std::runtime_error(
            "Power-flow initialization did not create a solved model for " +
            generator.id.toStdString() + ".");
      const Complex pfVoltage =
          pfNodes[GuiNetworkCase::busIndex(spec, generator.bus)]
              ->singleVoltage();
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
  SystemTopology system(spec.frequency,
                        SystemNodeList(nodes.begin(), nodes.end()), components);
  system.initWithPowerflow(pfSystem, Domain::EMT);
  auto logger = DataLogger::make(name.toStdString());
  const auto plotIndex = GuiNetworkCase::busIndex(spec, spec.plotBus);
  if (spec.logBusVoltages)
    logger->logAttribute("voltage", nodes[plotIndex]->attribute("v"));
  if (spec.logBusVoltages)
    for (std::size_t i = 0; i < spec.buses.size(); ++i)
      logger->logAttribute("v_" + spec.buses[i].id.toStdString(),
                           nodes[i]->attribute("v"));
  if (spec.logBusVoltages)
    for (const auto &bus : spec.dcBuses)
      logger->logAttribute("v_dc_" + bus.id.toStdString(),
                           dcNodes.at(bus.id)->attribute("v"));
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
            "current_integrator_q_As", "delay_voltage_d_V", "delay_voltage_q_V",
            "capacitor_voltage_a_V", "capacitor_voltage_b_V",
            "capacitor_voltage_c_V", "filter_current_a_A", "filter_current_b_A",
            "filter_current_c_A"})
        logger->logAttribute("controller_" + gfm->name() + "_" + state,
                             gfm->attribute("state_" + state));
    }
    if (spec.logComponentCurrents) {
      logger->logAttribute("i_" + gfm->name() + "_grid_d",
                           gfm->attribute("i_grid_d"));
      logger->logAttribute("i_" + gfm->name() + "_grid_q",
                           gfm->attribute("i_grid_q"));
    }
    if (spec.logPowerMeasurements) {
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
           {"theta_pll_rad", "pll_integrator", "p_filtered_W", "q_filtered_var",
            "active_power_integrator", "reactive_power_integrator",
            "voltage_d_integrator", "voltage_q_integrator"})
        logger->logAttribute("controller_" + gfl->name() + "_" + state,
                             gfl->attribute("state_" + state));
    }
    if (spec.logPowerMeasurements) {
      logger->logAttribute("p_" + gfl->name() + "_inst",
                           gfl->attribute("p_inst"));
      logger->logAttribute("q_" + gfl->name() + "_inst",
                           gfl->attribute("q_inst"));
    }
    if (spec.logDeviceState) {
      logger->logAttribute("omega_" + gfl->name(), gfl->attribute("omega_pll"));
      logger->logAttribute("frequency_" + gfl->name(),
                           gfl->attribute("frequency_hz"));
    }
  }
  for (const auto &converter : mmcConverters) {
    if (spec.logPowerMeasurements) {
      logger->logAttribute("p_" + converter->name() + "_inst",
                           converter->activePowerAttribute());
      logger->logAttribute("q_" + converter->name() + "_inst",
                           converter->reactivePowerAttribute());
      logger->logAttribute("dc_voltage_" + converter->name(),
                           converter->dcVoltageAttribute());
      logger->logAttribute("dc_current_" + converter->name(),
                           converter->dcCurrentAttribute());
    }
  }
  if (spec.logComponentCurrents)
    for (const auto &branch : dcBranches)
      logger->logAttribute("i_" + branch->name(), branch->attribute("i_intf"));
  for (const auto &gfl : splitGridFollowingConverters) {
    if (spec.logControllerStates) {
      for (const std::string state :
           {"theta_pll_rad", "pll_integrator", "p_filtered_W", "q_filtered_var",
            "active_power_integrator", "reactive_power_integrator",
            "voltage_d_integrator", "voltage_q_integrator"})
        logger->logAttribute("controller_" + gfl->name() + "_" + state,
                             gfl->attribute("state_" + state));
    }
    if (spec.logPowerMeasurements) {
      logger->logAttribute("p_" + gfl->name() + "_inst",
                           gfl->attribute("p_inst"));
      logger->logAttribute("q_" + gfl->name() + "_inst",
                           gfl->attribute("q_inst"));
    }
    if (spec.logDeviceState) {
      logger->logAttribute("omega_" + gfl->name(), gfl->attribute("omega_pll"));
      logger->logAttribute("frequency_" + gfl->name(),
                           gfl->attribute("frequency_hz"));
    }
  }
  if (spec.logComponentCurrents) {
    for (const auto &[id, source] : cimConverterEquivalentSources)
      logger->logAttribute("i_" + id.toStdString(),
                           source->attribute("i_intf"));
  }
  for (const auto &converter : stateSpaceGridFollowingConverters) {
    if (spec.logPowerMeasurements) {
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
  for (const auto &generator : fullOrderSynchronousGenerators) {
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
      if (spec.logPowerSetpoints) {
        logger->logAttribute("p_load" + suffix,
                             ssnLoads[i]->mActivePowerAttribute);
        logger->logAttribute("q_load" + suffix,
                             ssnLoads[i]->mReactivePowerAttribute);
      }
      if (spec.logPowerMeasurements) {
        logger->logAttribute("measure_v_load" + suffix,
                             ssnLoads[i]->attribute("v_intf"));
        logger->logAttribute("measure_i_load" + suffix,
                             ssnLoads[i]->attribute("i_intf"));
      }
      if (spec.logComponentCurrents)
        logger->logAttribute("i_" + ssnLoads[i]->name(),
                             ssnLoads[i]->attribute("i_intf"));
      if (spec.logBusVoltages)
        logger->logAttribute("v_" + ssnLoads[i]->name(),
                             ssnLoads[i]->attribute("v_intf"));
    } else if (inductionMotors[i]) {
      if (spec.logPowerMeasurements) {
        logger->logAttribute("p_load" + suffix,
                             inductionMotors[i]->attribute("electrical_power"));
        logger->logAttribute("q_load" + suffix,
                             inductionMotors[i]->attribute("reactive_power"));
        logger->logAttribute("measure_v_load" + suffix,
                             inductionMotors[i]->attribute("v_intf"));
        logger->logAttribute("measure_i_load" + suffix,
                             inductionMotors[i]->attribute("i_intf"));
      }
      if (spec.logDeviceState) {
        logger->logAttribute("mechanical_speed_" + inductionMotors[i]->name(),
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
    if (event.type == QStringLiteral("setpoint")) {
      const bool activePower =
          event.parameter == QStringLiteral("activePowerW");
      const bool reactivePower =
          event.parameter == QStringLiteral("reactivePowerVar");
      if (activePower || reactivePower) {
        const auto setPowerReference = [activePower](const auto &component,
                                                     Real value) {
          if (activePower)
            component->setActivePowerReference(value);
          else
            component->setReactivePowerReference(value);
        };
        if (GuiNetworkSimulation::addNamedSetpointEvent(
                simulation, event, gridFormingConverters, setPowerReference) ||
            GuiNetworkSimulation::addNamedSetpointEvent(simulation, event,
                                                        gridFollowingConverters,
                                                        setPowerReference) ||
            GuiNetworkSimulation::addNamedSetpointEvent(
                simulation, event, splitGridFollowingConverters,
                setPowerReference) ||
            GuiNetworkSimulation::addNamedSetpointEvent(
                simulation, event, stateSpaceGridFollowingConverters,
                setPowerReference) ||
            GuiNetworkSimulation::addNamedSetpointEvent(
                simulation, event, mmcConverters, setPowerReference))
          continue;
        const auto setCurrentSourceReference =
            [activePower](const auto &reference, Real value) {
              if (activePower)
                reference->setActivePowerReference(value);
              else
                reference->setReactivePowerReference(value);
            };
        if (GuiNetworkSimulation::addNamedSetpointEvent(
                simulation, event, currentSourceReferences,
                setCurrentSourceReference))
          continue;
      }
      if (activePower) {
        const auto setMechanicalPower = [](const auto &component, Real value) {
          component->setMechanicalPowerReferenceW(value);
        };
        if (GuiNetworkSimulation::addNamedSetpointEvent(
                simulation, event, synchronousGenerators, setMechanicalPower))
          continue;
        if (GuiNetworkSimulation::addNamedSetpointEvent(
                simulation, event, fullOrderSynchronousGenerators,
                setMechanicalPower))
          continue;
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
      const auto it = GuiNetworkSimulation::findNamedTarget(
          spec.switches, event.target,
          [](const SwitchSpec &sw) { return sw.id; });
      if (it == spec.switches.end())
        throw std::invalid_argument("Switch event target does not exist.");
      const auto index =
          static_cast<std::size_t>(std::distance(spec.switches.begin(), it));
      if (index >= switchComponents.size() || !switchComponents[index])
        throw std::logic_error(
            "Validated switch event has no assembled EMT switch.");
      simulation.addEvent(DPsim::SwitchEvent3Ph::make(
          event.time, switchComponents[index], event.state));
      continue;
    }
  }
  simulation.start();
  const int progressStride = std::max(1, stepCount / 100);
  for (int i = 0; i < stepCount && !(stopRequested && stopRequested->load());
       ++i) {
    try {
      simulation.next();
    } catch (const std::exception &error) {
      throw std::runtime_error("EMT step " + std::to_string(i) +
                               " failed: " + error.what());
    }
    if (progress && ((i + 1) % progressStride == 0 || i + 1 == stepCount))
      progress(std::min(1.0, static_cast<double>(i + 1) / stepCount));
  }
  simulation.stop();
  resultPath = QDir(logDir).filePath(name + QStringLiteral(".csv"));
  return resultPath;
}

} // namespace GuiNetworkEmtRunner
