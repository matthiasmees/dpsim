// SPDX-License-Identifier: MPL-2.0

#include "DpsimNetworkDpRunner.h"

#include "ComponentModelRegistry.h"
#include "DpsimNetworkCaseSpec.h"
#include "DpsimNetworkDcPowerFlow.h"
#include "DpsimNetworkEventScheduling.h"
#include "GflParameterScaling.h"
#include "GfmParameterScaling.h"
#include "SimulationEventSupport.h"

#include <DPsim.h>
#include <dpsim-models/DP/DP_DC_SSN_Capacitor.h>
#include <dpsim-models/DP/DP_DC_SSN_Resistor.h>
#include <dpsim-models/DP/DP_Ph3_AvVoltSourceInverterStateSpace.h>
#include <dpsim-models/DP/DP_Ph3_Capacitor.h>
#include <dpsim-models/DP/DP_Ph3_Inductor.h>
#include <dpsim-models/DP/DP_Ph3_NetworkInjection.h>
#include <dpsim-models/DP/DP_Ph3_PiLine.h>
#include <dpsim-models/DP/DP_Ph3_Resistor.h>
#include <dpsim-models/DP/DP_Ph3_SSN_Capacitor.h>
#include <dpsim-models/DP/DP_Ph3_SSN_CurrentSource.h>
#include <dpsim-models/DP/DP_Ph3_SSN_Full_Serial_RLC.h>
#include <dpsim-models/DP/DP_Ph3_SSN_GridFormingInverter.h>
#include <dpsim-models/DP/DP_Ph3_SSN_ImpedanceLoad.h>
#include <dpsim-models/DP/DP_Ph3_SSN_InductionMotor.h>
#include <dpsim-models/DP/DP_Ph3_SSN_Inductor.h>
#include <dpsim-models/DP/DP_Ph3_SSN_MMC.h>
#include <dpsim-models/DP/DP_Ph3_SSN_PiLine.h>
#include <dpsim-models/DP/DP_Ph3_SSN_PiecewiseLinearInductor.h>
#include <dpsim-models/DP/DP_Ph3_SSN_Resistor.h>
#include <dpsim-models/DP/DP_Ph3_SSN_Switch.h>
#include <dpsim-models/DP/DP_Ph3_SSN_SynchronGenerator4Order.h>
#include <dpsim-models/DP/DP_Ph3_SSN_SynchronGeneratorFullOrder.h>
#include <dpsim-models/DP/DP_Ph3_SSN_TheveninSource.h>
#include <dpsim-models/DP/DP_Ph3_SSN_Transformer.h>
#include <dpsim-models/DP/DP_Ph3_Switch.h>
#include <dpsim-models/DP/DP_Ph3_Transformer.h>

#include <QDir>

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <stdexcept>

namespace GuiNetworkDpRunner {
using namespace DPsim;
using namespace CPS;
using namespace GuiNetworkCase;

QString run(const CaseSpec &spec, const QString &logDir, const QString &name,
            const std::shared_ptr<std::atomic_bool> &stopRequested,
            const std::function<void(double)> &progress, Real step,
            Real duration, int stepCount,
            const GuiNetworkPowerFlow::Model &powerFlowModel) {
  const auto &pfSystem = powerFlowModel.system;
  const auto &pfNodes = powerFlowModel.nodes;
  const auto &powerFlowGenerators = powerFlowModel.generators;
  const GuiNetworkDcPowerFlow::Result dcPowerFlow =
      GuiNetworkDcPowerFlow::solve(spec);
  if (!dcPowerFlow.converged)
    throw std::runtime_error("HVDC power-flow initialization failed: " +
                             dcPowerFlow.error.toStdString());
  const bool usesNetworkInjection =
      componentModelForDomain(spec.sourceKind, QStringLiteral("DP")) ==
      QStringLiteral("DP::Ph3::SSN::TheveninSource");
  const auto referenceGenerator =
      std::find_if(spec.generators.cbegin(), spec.generators.cend(),
                   [&spec](const GeneratorSpec &generator) {
                     return generator.id == spec.sourceId &&
                            generator.modelKind == spec.sourceKind;
                   });
  if (!usesNetworkInjection && referenceGenerator == spec.generators.cend())
    throw std::invalid_argument(
        "Three-phase DP SSN runs require a registered grid source or a "
        "voltage-forming synchronous generator/grid-forming inverter.");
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
    const bool supportedConverterSetpoint =
        event.type == QStringLiteral("setpoint") &&
        (event.parameter == QStringLiteral("activePowerW") ||
         event.parameter == QStringLiteral("reactivePowerVar")) &&
        std::any_of(
            spec.generators.cbegin(), spec.generators.cend(),
            [&event](const GeneratorSpec &generator) {
              return generator.id == event.target &&
                     SimulationEventSupport::supportsConverterPowerSetpoint(
                         generator.modelKind, QStringLiteral("DP"));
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
    const bool supportedCurrentSourceSetpoint =
        event.type == QStringLiteral("setpoint") &&
        (event.parameter == QStringLiteral("activePowerW") ||
         event.parameter == QStringLiteral("reactivePowerVar")) &&
        std::any_of(spec.currentSources.cbegin(), spec.currentSources.cend(),
                    [&event](const CurrentSourceSpec &source) {
                      return source.id == event.target && source.controlled;
                    });
    if (!supportedConverterSetpoint && !supportedSynchronousGeneratorSetpoint &&
        !supportedCurrentSourceSetpoint)
      throw std::invalid_argument(
          "Three-phase DP SSN supports switch, impedance-load P/Q, converter "
          "P/Q, controlled current-source P/Q, and synchronous-generator "
          "mechanical-power events.");
  }

  std::vector<DP::SimNode::Ptr> nodes;
  nodes.reserve(spec.buses.size() + spec.dcBuses.size());
  for (const auto &bus : spec.buses)
    nodes.push_back(DP::SimNode::make(bus.id.toStdString(), PhaseType::ABC));
  std::map<QString, DP::SimNode::Ptr> dcNodes;
  std::map<QString, std::size_t> dcBusIndices;
  for (std::size_t i = 0; i < spec.dcBuses.size(); ++i) {
    const Real initialVoltage =
        i < dcPowerFlow.busVoltagesV.size() &&
                std::isfinite(dcPowerFlow.busVoltagesV[i])
            ? dcPowerFlow.busVoltagesV[i]
            : spec.dcBuses[i].initialVoltage;
    auto node =
        DP::SimNode::make(spec.dcBuses[i].id.toStdString(), PhaseType::DC,
                          std::vector<Complex>{Complex(initialVoltage, 0.0)});
    dcNodes.emplace(spec.dcBuses[i].id, node);
    dcBusIndices.emplace(spec.dcBuses[i].id, i);
    nodes.push_back(std::move(node));
  }

  SystemComponentList components;
  using CurrentSourceReference =
      GuiNetworkSimulation::CurrentSourcePowerReferences<
          DP::Ph3::SSN::CurrentSource>;
  std::vector<std::shared_ptr<CurrentSourceReference>> currentSourceReferences;
  if (usesNetworkInjection) {
    auto source = DP::Ph3::SSN::TheveninSource::make(
        spec.sourceId.toStdString(), Logger::Level::off);
    const Complex sourceBusVoltage =
        pfNodes[GuiNetworkCase::busIndex(spec, spec.sourceBus)]
            ->singleVoltage();
    const Complex sourceVoltage = RMS3PH_TO_PEAK1PH * sourceBusVoltage;
    source->setParameters(sourceVoltage, spec.frequency, spec.sourceResistance);
    if (!powerFlowModel.networkInjection)
      throw std::runtime_error(
          "Power-flow initialization did not retain the network injection.");
    const Complex sourcePower(
        **powerFlowModel.networkInjection->mActivePowerInjection,
        **powerFlowModel.networkInjection->mReactivePowerInjection);
    const Complex phaseCurrentRms =
        std::conj(sourcePower / (std::sqrt(3.0) * sourceBusVoltage));
    source->setPowerFlowInitialCurrent(phaseCurrentRms);
    source->connect({DP::SimNode::GND,
                     nodes[GuiNetworkCase::busIndex(spec, spec.sourceBus)]});
    components.push_back(source);
  }
  for (const auto &currentSourceSpec : spec.currentSources) {
    const QString model = componentModelForDomain(
        currentSourceSpec.controlled
            ? QStringLiteral("controlled-current-source")
            : QStringLiteral("current-source"),
        QStringLiteral("DP"));
    if (model != QStringLiteral("DP::Ph3::SSN::CurrentSource"))
      throw std::invalid_argument("No registered three-phase DP SSN current "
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
    auto currentSource = DP::Ph3::SSN::CurrentSource::make(
        currentSourceSpec.id.toStdString(), Logger::Level::off);
    currentSource->setParameters(phaseACurrentPeak, spec.frequency);
    currentSource->connect(
        {DP::SimNode::GND,
         nodes[GuiNetworkCase::busIndex(spec, currentSourceSpec.bus)]});
    components.push_back(currentSource);
    if (currentSourceSpec.controlled)
      currentSourceReferences.push_back(
          std::make_shared<CurrentSourceReference>(
              currentSourceSpec.id.toStdString(), busVoltage, spec.frequency,
              currentSourceSpec.activePower, currentSourceSpec.reactivePower,
              currentSource));
  }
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
  std::vector<std::shared_ptr<DP::Ph3::SSN::SynchronGeneratorFullOrder>>
      fullOrderGenerators;
  std::vector<std::shared_ptr<DP::Ph3::SSN::MMC>> mmcConverters;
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
      ssnLine->setParameters(r, l, c,
                             lineSpec.conductance * Matrix::Identity(3, 3));
      line = ssnLine;
    } else {
      throw std::invalid_argument(
          "No registered three-phase DP SSN line model for " +
          lineSpec.id.toStdString() + ".");
    }
    line->connect({nodes[GuiNetworkCase::busIndex(spec, lineSpec.from)],
                   nodes[GuiNetworkCase::busIndex(spec, lineSpec.to)]});
    components.push_back(line);
    lines.push_back(line);
  }

  // Keep the imported DC network in the same DP MNA system as the AC buses.
  // Use native scalar DC SSN PiLines when the case supplies cable dynamics;
  // resistance-only branches stay on the simpler SSN resistor.
  std::vector<std::shared_ptr<DP::DC::SSN::Resistor>> dcBranches;
  std::vector<std::shared_ptr<DP::DC::SSN::PiLine>> dcPiLines;
  for (const auto &lineSpec : spec.dcLines) {
    if (lineSpec.inductance > 0.0 || lineSpec.capacitance > 0.0 ||
        lineSpec.conductance > 0.0 ||
        lineSpec.modelKind == QStringLiteral("ssn-pi-line")) {
      auto branch = DP::DC::SSN::PiLine::make(lineSpec.id.toStdString(),
                                              Logger::Level::off);
      branch->setParameters(lineSpec.resistance, lineSpec.inductance,
                            lineSpec.capacitance, lineSpec.conductance,
                            lineSpec.initialCurrent);
      branch->connect({dcNodes.at(lineSpec.from), dcNodes.at(lineSpec.to)});
      components.push_back(branch);
      dcPiLines.push_back(branch);
      continue;
    }
    auto branch = DP::DC::SSN::Resistor::make(lineSpec.id.toStdString(),
                                              Logger::Level::off);
    branch->setParameters(lineSpec.resistance);
    branch->connect({dcNodes.at(lineSpec.from), dcNodes.at(lineSpec.to)});
    components.push_back(branch);
    dcBranches.push_back(branch);
  }
  for (const auto &bus : spec.dcBuses) {
    // Keep an explicit DC reference in the transient MNA system too. The
    // grounded flag already anchors this node in DC power flow; without the
    // equivalent shunt the dynamic DC network has a floating common mode.
    const Real conductance = bus.shuntConductance + (bus.grounded ? 1e6 : 0.0);
    if (conductance <= 0.0)
      continue;
    auto ground = DP::DC::SSN::Resistor::make(
        (QStringLiteral("dc-ground-") + bus.id).toStdString(),
        Logger::Level::off);
    ground->setParameters(1.0 / conductance);
    ground->connect({dcNodes.at(bus.id), DP::SimNode::GND});
    components.push_back(ground);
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
    transformer->connect(
        {nodes[GuiNetworkCase::busIndex(spec, transformerSpec.from)],
         nodes[GuiNetworkCase::busIndex(spec, transformerSpec.to)]});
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
        {resistorSpec.from.isEmpty()
             ? DP::SimNode::GND
             : nodes[GuiNetworkCase::busIndex(spec, resistorSpec.from)],
         resistorSpec.to.isEmpty()
             ? DP::SimNode::GND
             : nodes[GuiNetworkCase::busIndex(spec, resistorSpec.to)]});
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
      component->connect({nodes[GuiNetworkCase::busIndex(spec, passive.bus)],
                          DP::SimNode::GND});
      components.push_back(component);
    } else if (capacitor) {
      throw std::invalid_argument(
          "No registered three-phase DP SSN capacitor model for " +
          passive.id.toStdString() + ".");
    } else if (model ==
               QStringLiteral("DP::Ph3::SSN::PiecewiseLinearInductor")) {
      const auto characteristic =
          GuiNetworkCase::piecewiseInductorCharacteristic(passive);
      auto component = DP::Ph3::SSN::PiecewiseLinearInductor::make(
          passive.id.toStdString(), Logger::Level::off);
      component->setParameters(spec.frequency, characteristic.fluxBreakpoints,
                               characteristic.currentBreakpoints);
      component->connect({nodes[GuiNetworkCase::busIndex(spec, passive.bus)],
                          DP::SimNode::GND});
      components.push_back(component);
    } else if (model == QStringLiteral("DP::Ph3::SSN::Inductor")) {
      auto component = DP::Ph3::SSN::Inductor::make(passive.id.toStdString(),
                                                    Logger::Level::off);
      component->setParameters(passive.value * Matrix::Identity(3, 3));
      component->connect({nodes[GuiNetworkCase::busIndex(spec, passive.bus)],
                          DP::SimNode::GND});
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
      motor->connect({DP::SimNode::GND,
                      nodes[GuiNetworkCase::busIndex(spec, loadSpec.bus)]});
      components.push_back(motor);
      inductionMotors.push_back(motor);
      loads.push_back(nullptr);
    } else if (dpSsnModel == QStringLiteral("DP::Ph3::SSN::ImpedanceLoad")) {
      auto load = DP::Ph3::SSN::ImpedanceLoad::make(loadSpec.id.toStdString(),
                                                    Logger::Level::off);
      load->setParameters(
          loadSpec.activePower, loadSpec.reactivePower,
          GuiNetworkCase::nominalVoltageForBus(spec, loadSpec.bus));
      load->connect({nodes[GuiNetworkCase::busIndex(spec, loadSpec.bus)]});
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
    const auto hvdc =
        std::find_if(spec.hvdcConverters.cbegin(), spec.hvdcConverters.cend(),
                     [&generatorSpec](const HvdcConverterSpec &converter) {
                       return converter.id == generatorSpec.id;
                     });
    if (hvdc != spec.hvdcConverters.cend()) {
      const Real dcVoltage =
          dcPowerFlow.busVoltagesV.at(dcBusIndices.at(hvdc->positiveDcBus)) -
          dcPowerFlow.busVoltagesV.at(dcBusIndices.at(hvdc->negativeDcBus));
      const Real activePower = pfGenerator->second->getApparentPower().real();
      const Real reactivePower = pfGenerator->second->getApparentPower().imag();
      const Real powerBase = std::max<Real>(
          hvdc->ratedPower, std::hypot(activePower, reactivePower));
      auto converter = DP::Ph3::SSN::MMC::make(generatorSpec.id.toStdString(),
                                               Logger::Level::off);
      converter->setParameters(
          activePower, reactivePower,
          parameters
              .value(QStringLiteral("activePowerTimeConstantSeconds"), 0.02)
              .toDouble(),
          parameters
              .value(QStringLiteral("reactivePowerTimeConstantSeconds"), 0.02)
              .toDouble(),
          parameters.value(QStringLiteral("converterLossPowerW"), 0.0)
              .toDouble());
      if (hvdc->regulatesDcVoltage) {
        const Real referenceVoltage =
            hvdc->dcVoltageSetpoint > 1.0 ? hvdc->dcVoltageSetpoint : dcVoltage;
        converter->setDcVoltageControl(
            referenceVoltage, activePower,
            parameters
                .value(QStringLiteral("dcVoltageKpWPerV"),
                       0.01 * powerBase / std::max<Real>(dcVoltage, 1.0))
                .toDouble(),
            parameters
                .value(QStringLiteral("dcVoltageKiWPerVs"),
                       0.1 * powerBase / std::max<Real>(dcVoltage, 1.0))
                .toDouble());
      }
      converter->setInitialOperatingPoint(activePower, reactivePower);
      converter->connect(
          {nodes[GuiNetworkCase::busIndex(spec, generatorSpec.bus)],
           dcNodes.at(hvdc->positiveDcBus), dcNodes.at(hvdc->negativeDcBus)});
      components.push_back(converter);
      const Real dcLinkCapacitance =
          parameters.value(QStringLiteral("dcLinkCapacitanceF"), 1e-3)
              .toDouble();
      if (dcLinkCapacitance > 0.0) {
        auto dcLink = DP::DC::SSN::Capacitor::make(
            generatorSpec.id.toStdString() + "_dc_link_capacitor",
            Logger::Level::off);
        dcLink->setParameters(dcLinkCapacitance);
        dcLink->connect(
            {dcNodes.at(hvdc->positiveDcBus), dcNodes.at(hvdc->negativeDcBus)});
        components.push_back(dcLink);
      }
      mmcConverters.push_back(converter);
      continue;
    }
    if (dpSsnModel == QStringLiteral("DP::Ph3::SSN::TheveninSource")) {
      const Complex busVoltage =
          pfNodes[GuiNetworkCase::busIndex(spec, generatorSpec.bus)]
              ->singleVoltage();
      if (std::abs(busVoltage) <= std::numeric_limits<Real>::epsilon())
        throw std::invalid_argument(
            "Cannot initialize external grid on a zero-voltage bus: " +
            generatorSpec.id.toStdString() + ".");
      const Complex apparentPower = pfGenerator->second->getApparentPower();
      const Complex phaseCurrentRms =
          std::conj(apparentPower / (std::sqrt(3.0) * busVoltage));
      auto source = DP::Ph3::SSN::TheveninSource::make(
          generatorSpec.id.toStdString(), Logger::Level::off);
      source->setParameters(
          RMS3PH_TO_PEAK1PH * busVoltage, spec.frequency,
          parameters.value(QStringLiteral("sourceResistanceOhm"), 1e-3)
              .toDouble());
      source->setPowerFlowInitialCurrent(phaseCurrentRms);
      source->connect(
          {DP::SimNode::GND,
           nodes[GuiNetworkCase::busIndex(spec, generatorSpec.bus)]});
      components.push_back(source);
      continue;
    }
    if (dpSsnModel == QStringLiteral("DP::Ph3::SSN::GridFormingInverter")) {
      const Real nominalPeakPhaseVoltage =
          std::sqrt(2.0 / 3.0) * generatorSpec.voltage;
      const GfmPhysicalParameters gfm =
          scaleGfmParameters(parameters, generatorSpec.voltage,
                             generatorSpec.ratedPower, spec.frequency);
      const GfmControllerParameters controller =
          scaleGfmControllerParameters(parameters, gfm);
      auto converter = DP::Ph3::SSN::GridFormingInverter::make(
          generatorSpec.id.toStdString(), Logger::Level::off);
      converter->setParameters(
          gfm.filterInductanceH, gfm.filterCapacitanceF,
          gfm.filterResistanceOhm, gfm.converterResistanceOhm,
          nominalPeakPhaseVoltage, spec.frequency, generatorSpec.activePower,
          pfGenerator->second->getApparentPower().imag(),
          gfm.virtualInertiaKgM2, gfm.dampingCoefficient,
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
      converter->setGridCurrentFeedforward(controller.gridCurrentFeedforward);
      converter->setVirtualImpedance(controller.virtualResistanceOhm,
                                     controller.virtualReactanceOhm);
      converter->setReactivePowerDroop(
          gfm.reactivePowerDroopVoltsPerVar,
          controller.reactiveDroopCutoffRadPerSecond);
      converter->connect(
          {DP::SimNode::GND,
           nodes[GuiNetworkCase::busIndex(spec, generatorSpec.bus)]});
      components.push_back(converter);
      gridFormingConverters.push_back(converter);
      continue;
    }
    if (dpSsnModel == QStringLiteral("DP::Ph3::SSN::GridFollowingInverter")) {
      const auto value = [&parameters](const QString &key, Real fallback) {
        return parameters.value(key, fallback).toDouble();
      };
      const GflParameters gfl = scaleGflParameters(
          parameters,
          GuiNetworkCase::nominalVoltageForBus(spec, generatorSpec.bus),
          generatorSpec.ratedPower, spec.frequency);
      auto converter = DP::Ph3::SSN::GridFollowingInverter::make(
          generatorSpec.id.toStdString(), Logger::Level::off);
      converter->setParameters(
          gfl.filterInductanceH, gfl.filterCapacitanceF,
          gfl.filterResistanceOhm, gfl.couplingResistanceOhm, spec.frequency,
          gfl.pllKp, gfl.pllKi, gfl.powerFilterCutoffHz * 2.0 * std::acos(-1.0),
          value(QStringLiteral("activePowerW"), generatorSpec.activePower),
          value(QStringLiteral("reactivePowerVar"),
                pfGenerator->second->getApparentPower().imag()),
          gfl.powerKp, gfl.powerKi, gfl.currentKp, gfl.currentKi);
      converter->connect(
          {DP::SimNode::GND,
           nodes[GuiNetworkCase::busIndex(spec, generatorSpec.bus)]});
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
          value(QStringLiteral("activePowerW"), generatorSpec.activePower),
          value(QStringLiteral("reactivePowerVar"),
                pfGenerator->second->getApparentPower().imag()),
          value(QStringLiteral("powerKp"), 0.05),
          value(QStringLiteral("powerKi"), 0.2),
          value(QStringLiteral("currentKp"), 0.25),
          value(QStringLiteral("currentKi"), 1.0));
      converter->connect(
          {DP::SimNode::GND,
           nodes[GuiNetworkCase::busIndex(spec, generatorSpec.bus)]});
      components.push_back(converter);
      stateSpaceGridFollowingConverters.push_back(converter);
      continue;
    }
    if (dpSsnModel ==
        QStringLiteral("DP::Ph3::SSN::SynchronGeneratorFullOrder")) {
      auto fullOrder = DP::Ph3::SSN::SynchronGeneratorFullOrder::make(
          generatorSpec.id.toStdString(), Logger::Level::off);
      fullOrder->setParametersOperationalPerUnit(
          generatorSpec.ratedPower, generatorSpec.voltage, spec.frequency,
          parameters.value(QStringLiteral("poleNumber"), 2).toInt(),
          parameters.value(QStringLiteral("nominalFieldCurrentA"), 1300.0)
              .toDouble(),
          parameters.value(QStringLiteral("resistancePu"), 0.003).toDouble(),
          parameters.value(QStringLiteral("xdPu"), 1.8).toDouble(),
          parameters.value(QStringLiteral("xqPu"), 1.7).toDouble(),
          parameters.value(QStringLiteral("xdTransientPu"), 0.3).toDouble(),
          parameters.value(QStringLiteral("xqTransientPu"), 0.55).toDouble(),
          parameters.value(QStringLiteral("xdSubtransientPu"), 0.2).toDouble(),
          parameters.value(QStringLiteral("xqSubtransientPu"), 0.2).toDouble(),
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
            parameters.value(QStringLiteral("governorDroop"), 0.05).toDouble(),
            parameters.value(QStringLiteral("governorTimeConstantSeconds"), 0.2)
                .toDouble(),
            parameters.value(QStringLiteral("turbineTimeConstantSeconds"), 0.5)
                .toDouble());
      fullOrder->connect(
          {DP::SimNode::GND,
           nodes[GuiNetworkCase::busIndex(spec, generatorSpec.bus)]});
      components.push_back(fullOrder);
      fullOrderGenerators.push_back(fullOrder);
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
    if (parameters.value(QStringLiteral("governorEnabled")).toBool())
      generator->setGovernorTurbineParameters(
          parameters.value(QStringLiteral("governorDroop"), 0.05).toDouble(),
          parameters.value(QStringLiteral("governorTimeConstantSeconds"), 0.2)
              .toDouble(),
          parameters.value(QStringLiteral("turbineTimeConstantSeconds"), 0.5)
              .toDouble());
    const Complex pfVoltage =
        pfNodes[GuiNetworkCase::busIndex(spec, generatorSpec.bus)]
            ->singleVoltage();
    const Complex pfPower = pfGenerator->second->getApparentPower();
    const Real basePhasePeakVoltage = nominalVoltage * std::sqrt(2.0 / 3.0);
    generator->setPowerflowInitialValues(
        pfPower.real() / nominalPower, pfPower.imag() / nominalPower,
        std::abs(pfVoltage) * RMS3PH_TO_PEAK1PH / basePhasePeakVoltage,
        std::arg(pfVoltage));
    generator->connect(
        {DP::SimNode::GND,
         nodes[GuiNetworkCase::busIndex(spec, generatorSpec.bus)]});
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
    component->connect(
        {switchSpec.from.isEmpty()
             ? DP::SimNode::GND
             : nodes[GuiNetworkCase::busIndex(spec, switchSpec.from)],
         switchSpec.to.isEmpty()
             ? DP::SimNode::GND
             : nodes[GuiNetworkCase::busIndex(spec, switchSpec.to)]});
    components.push_back(component);
    switches.push_back(component);
  }

  const Real omega = 2.0 * std::acos(-1.0) * spec.frequency;
  for (const auto &shuntSpec : spec.shunts) {
    if (shuntSpec.conductance > 0.0) {
      auto resistor = DP::Ph3::SSN::Resistor::make(
          shuntSpec.id.toStdString() + "_G", Logger::Level::off);
      resistor->setParameters(Matrix::Identity(3, 3) / shuntSpec.conductance);
      resistor->connect({nodes[GuiNetworkCase::busIndex(spec, shuntSpec.bus)],
                         DP::SimNode::GND});
      components.push_back(resistor);
      resistors.push_back(resistor);
    }
    if (shuntSpec.susceptance > 0.0) {
      auto capacitor = DP::Ph3::SSN::Capacitor::make(
          shuntSpec.id.toStdString() + "_B", Logger::Level::off);
      capacitor->setParameters(Matrix::Identity(3, 3) *
                               (shuntSpec.susceptance / omega));
      capacitor->connect({nodes[GuiNetworkCase::busIndex(spec, shuntSpec.bus)],
                          DP::SimNode::GND});
      components.push_back(capacitor);
    } else if (shuntSpec.susceptance < 0.0) {
      auto inductor = DP::Ph3::SSN::Inductor::make(
          shuntSpec.id.toStdString() + "_B", Logger::Level::off);
      inductor->setParameters(Matrix::Identity(3, 3) *
                              (-1.0 / (omega * shuntSpec.susceptance)));
      inductor->connect({nodes[GuiNetworkCase::busIndex(spec, shuntSpec.bus)],
                         DP::SimNode::GND});
      components.push_back(inductor);
    }
  }

  SystemTopology system(spec.frequency,
                        SystemNodeList(nodes.begin(), nodes.end()), components);
  system.initWithPowerflow(pfSystem, Domain::DP);
  auto logger = DataLogger::make(name.toStdString());
  const std::size_t plotIndex = GuiNetworkCase::busIndex(spec, spec.plotBus);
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
      if (spec.logPowerMeasurements) {
        logger->logAttribute("p_load" + suffix,
                             inductionMotors[i]->attribute("active_power"));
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
      continue;
    }
    if (!loads[i])
      continue;
    if (spec.logPowerSetpoints) {
      logger->logAttribute("p_load" + suffix, loads[i]->mActivePowerAttribute);
      logger->logAttribute("q_load" + suffix,
                           loads[i]->mReactivePowerAttribute);
    }
    if (spec.logPowerMeasurements) {
      logger->logAttribute("measure_v_load" + suffix,
                           loads[i]->attribute("v_intf"));
      logger->logAttribute("measure_i_load" + suffix,
                           loads[i]->attribute("i_intf"));
    }
    if (spec.logComponentCurrents)
      logger->logAttribute("i_" + loads[i]->name(),
                           loads[i]->attribute("i_intf"));
    if (spec.logBusVoltages)
      logger->logAttribute("v_" + loads[i]->name(),
                           loads[i]->attribute("v_intf"));
  }
  for (const auto &converter : gridFormingConverters) {
    if (spec.logPowerSetpoints) {
      logger->logAttribute("p_" + converter->name() + "_setpoint",
                           converter->attribute("active_power_reference_w"));
      logger->logAttribute(
          "q_" + converter->name() + "_setpoint",
          converter->attribute("reactive_power_reference_var"));
    }
    if (spec.logControllerStates) {
      for (const std::string state :
           {"p_filtered_W", "q_filtered_var", "omega_rad_per_s", "theta_rad",
            "voltage_magnitude_V", "voltage_integrator_d_Vs",
            "voltage_integrator_q_Vs", "current_integrator_d_As",
            "current_integrator_q_As", "delay_voltage_d_V", "delay_voltage_q_V",
            "capacitor_voltage_d_V", "capacitor_voltage_q_V",
            "grid_current_d_A", "grid_current_q_A", "filter_current_d_A",
            "filter_current_q_A"})
        logger->logAttribute("controller_" + converter->name() + "_" + state,
                             converter->attribute("state_" + state));
    }
    if (spec.logPowerMeasurements) {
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
    if (spec.logPowerSetpoints) {
      logger->logAttribute("p_" + converter->name() + "_setpoint",
                           converter->attribute("active_power_reference_w"));
      logger->logAttribute(
          "q_" + converter->name() + "_setpoint",
          converter->attribute("reactive_power_reference_var"));
    }
    if (spec.logControllerStates) {
      for (const std::string state :
           {"theta_pll_rad", "pll_integrator", "p_filtered_W", "q_filtered_var",
            "active_power_integrator", "reactive_power_integrator",
            "current_d_integrator", "current_q_integrator"})
        logger->logAttribute("controller_" + converter->name() + "_" + state,
                             converter->attribute("state_" + state));
    }
    if (spec.logPowerMeasurements) {
      logger->logAttribute("p_" + converter->name() + "_inst",
                           converter->attribute("active_power"));
      logger->logAttribute("q_" + converter->name() + "_inst",
                           converter->attribute("reactive_power"));
    }
    if (spec.logDeviceState)
      logger->logAttribute("frequency_" + converter->name(),
                           converter->attribute("grid_frequency"));
  }
  for (const auto &converter : mmcConverters) {
    if (spec.logPowerMeasurements) {
      logger->logAttribute("p_" + converter->name(),
                           converter->activePowerAttribute());
      logger->logAttribute("q_" + converter->name(),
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
  for (const auto &generator : generators) {
    if (spec.logPowerSetpoints)
      logger->logAttribute(
          "p_" + generator->name() + "_setpoint",
          generator->attribute("mechanical_power_reference_w"));
    if (spec.logPowerMeasurements) {
      logger->logAttribute("measure_v_gen_" + generator->name(),
                           generator->attribute("v_intf"));
      logger->logAttribute("measure_i_gen_" + generator->name(),
                           generator->attribute("i_intf"));
    }
    if (spec.logDeviceState) {
      logger->logAttribute("frequency_" + generator->name(),
                           generator->attribute("rotor_frequency_hz"));
      logger->logAttribute("rotor_speed_pu_" + generator->name(),
                           generator->attribute("rotor_speed_pu"));
    }
  }
  for (const auto &generator : fullOrderGenerators) {
    if (spec.logPowerSetpoints)
      logger->logAttribute(
          "p_" + generator->name() + "_setpoint",
          generator->attribute("mechanical_power_reference_w"));
    if (spec.logPowerMeasurements) {
      logger->logAttribute("measure_v_gen_" + generator->name(),
                           generator->attribute("v_intf"));
      logger->logAttribute("measure_i_gen_" + generator->name(),
                           generator->attribute("i_intf"));
    }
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
                simulation, event, generators, setMechanicalPower))
          continue;
        if (GuiNetworkSimulation::addNamedSetpointEvent(
                simulation, event, fullOrderGenerators, setMechanicalPower))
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
    const auto it = GuiNetworkSimulation::findNamedTarget(
        spec.switches, event.target,
        [](const SwitchSpec &item) { return item.id; });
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

  return QDir(logDir).filePath(name + QStringLiteral(".csv"));
}

} // namespace GuiNetworkDpRunner
