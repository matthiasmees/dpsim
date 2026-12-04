// SPDX-License-Identifier: MPL-2.0

#include "DpsimNetworkDpRunner.h"

#include "ComponentModelRegistry.h"
#include "DpsimNetworkCallbackEvent.h"
#include "DpsimNetworkCaseSpec.h"
#include "DpsimNetworkResultReader.h"
#include "GfmParameterScaling.h"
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

#include <QDir>

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace GuiNetworkDpRunner {
using namespace DPsim;
using namespace CPS;
using namespace GuiNetworkCase;
using GuiNetworkResults::NetworkCsvResults;
using GuiNetworkSimulation::CallbackEvent;

QVariantMap run(const CaseSpec &spec, const QString &logDir,
                const QString &name,
                const std::shared_ptr<std::atomic_bool> &stopRequested,
                const std::function<void(double)> &progress, Real step,
                Real duration, int stepCount,
                const GuiNetworkPowerFlow::Model &powerFlowModel,
                const QVariantMap &powerFlowInitialization) {
  const auto &pfSystem = powerFlowModel.system;
  const auto &pfNodes = powerFlowModel.nodes;
  const auto &powerFlowGenerators = powerFlowModel.generators;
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
      pfNodes[GuiNetworkCase::busIndex(spec, spec.sourceBus)]->singleVoltage();
  const Complex sourceVoltage = RMS3PH_TO_PEAK1PH * sourceBusVoltage;
  source->setParameters(sourceVoltage, spec.frequency, spec.sourceResistance);
  source->connect({DP::SimNode::GND,
                   nodes[GuiNetworkCase::busIndex(spec, spec.sourceBus)]});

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
    line->connect({nodes[GuiNetworkCase::busIndex(spec, lineSpec.from)],
                   nodes[GuiNetworkCase::busIndex(spec, lineSpec.to)]});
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
          generatorSpec.activePower,
          pfGenerator->second->getApparentPower().imag(),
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
    component->connect({nodes[GuiNetworkCase::busIndex(spec, switchSpec.from)],
                        nodes[GuiNetworkCase::busIndex(spec, switchSpec.to)]});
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

  const QString resultPath =
      QDir(logDir).filePath(name + QStringLiteral(".csv"));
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

} // namespace GuiNetworkDpRunner
