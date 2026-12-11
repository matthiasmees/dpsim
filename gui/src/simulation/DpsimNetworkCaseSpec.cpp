// SPDX-License-Identifier: MPL-2.0

#include "DpsimNetworkCaseSpec.h"

#include "DpsimNetworkCaseValidation.h"
#include "SimulationEventSupport.h"

#include <algorithm>
#include <stdexcept>

namespace GuiNetworkCase {
namespace {
QString configuredDisplayName(const QVariantMap &component) {
  const QString displayName =
      component.value(QStringLiteral("displayName")).toString().trimmed();
  return displayName.isEmpty()
             ? component.value(QStringLiteral("name")).toString().trimmed()
             : displayName;
}

} // namespace

std::size_t busIndex(const CaseSpec &spec, const QString &id) {
  for (std::size_t i = 0; i < spec.buses.size(); ++i)
    if (spec.buses[i].id == id)
      return i;
  throw std::logic_error("Validated case contains an unknown bus ID.");
}

Real nominalVoltageForBus(const CaseSpec &spec, const QString &id) {
  return spec.buses[busIndex(spec, id)].nominalVoltage;
}

CaseSpec parse(const QVariantMap &config) {
  CaseSpec spec;
  const QVariantMap loggingOptions =
      config.value(QStringLiteral("guiLoggingOptions")).toMap();
  spec.logBusVoltages =
      loggingOptions.value(QStringLiteral("busVoltages"), true).toBool();
  spec.logComponentCurrents =
      loggingOptions.value(QStringLiteral("componentCurrents"), true).toBool();
  spec.logPowerSetpoints =
      loggingOptions
          .value(QStringLiteral("powerSetpoints"),
                 loggingOptions.value(QStringLiteral("power"), true))
          .toBool();
  spec.logPowerMeasurements =
      loggingOptions
          .value(QStringLiteral("powerMeasurements"),
                 loggingOptions.value(QStringLiteral("power"), true))
          .toBool();
  spec.logPower = spec.logPowerSetpoints || spec.logPowerMeasurements;
  spec.logDeviceState =
      loggingOptions.value(QStringLiteral("deviceState"), true).toBool();
  spec.logControllerStates =
      loggingOptions.value(QStringLiteral("controllerStates"), false).toBool();
  spec.logVoltageRms =
      loggingOptions.value(QStringLiteral("voltageRms"), true).toBool();
  spec.logVoltagePhases =
      loggingOptions.value(QStringLiteral("voltagePhases"), true).toBool();
  spec.logCurrentRms =
      loggingOptions.value(QStringLiteral("currentRms"), true).toBool();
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
  spec.basePower =
      config.value(QStringLiteral("baseMVA"), 100.0).toDouble() * 1.0e6;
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
           configuredDisplayName(map),
           map.value(QStringLiteral("conductanceS"), 1e-6).toDouble()});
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
           SimulationEventSupport::effectiveGeneratorModelKind(
               map.value(QStringLiteral("modelKind")).toString()),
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
    for (const QVariant &value :
         config.value(QStringLiteral("dcBuses")).toList()) {
      const QVariantMap map = value.toMap();
      spec.dcBuses.push_back(
          {map.value(QStringLiteral("id")).toString(),
           map.value(QStringLiteral("name")).toString(),
           map.value(QStringLiteral("initialVoltageV"), 0.0).toDouble(),
           map.value(QStringLiteral("shuntConductanceS"), 0.0).toDouble(),
           map.value(QStringLiteral("grounded"), false).toBool()});
    }
    for (const QVariant &value :
         config.value(QStringLiteral("dcLines")).toList()) {
      const QVariantMap map = value.toMap();
      spec.dcLines.push_back(
          {map.value(QStringLiteral("id")).toString(),
           map.value(QStringLiteral("from")).toString(),
           map.value(QStringLiteral("to")).toString(),
           configuredDisplayName(map),
           map.value(QStringLiteral("resistanceOhm"), 0.0).toDouble(),
           map.value(QStringLiteral("inductanceH"), 0.0).toDouble(),
           map.value(QStringLiteral("capacitanceF"), 0.0).toDouble(),
           map.value(QStringLiteral("conductanceS"), 0.0).toDouble(),
           map.value(QStringLiteral("initialCurrentA"), 0.0).toDouble(),
           map.value(QStringLiteral("modelKind")).toString()});
    }
    for (const QVariant &value :
         config.value(QStringLiteral("hvdcConverters")).toList()) {
      const QVariantMap map = value.toMap();
      QString positiveDcBus;
      QString negativeDcBus;
      QVariantList terminals =
          map.value(QStringLiteral("dcTerminals")).toList();
      std::stable_sort(terminals.begin(), terminals.end(),
                       [](const QVariant &left, const QVariant &right) {
                         return left.toMap()
                                    .value(QStringLiteral("sequenceNumber"))
                                    .toInt() <
                                right.toMap()
                                    .value(QStringLiteral("sequenceNumber"))
                                    .toInt();
                       });
      for (const QVariant &terminalValue : terminals) {
        const QVariantMap terminal = terminalValue.toMap();
        const QString bus = terminal.value(QStringLiteral("bus")).toString();
        const int sequence =
            terminal.value(QStringLiteral("sequenceNumber")).toInt();
        if (sequence == 2)
          positiveDcBus = bus;
        else if (sequence == 3)
          negativeDcBus = bus;
      }
      const QVariantMap controls =
          map.value(QStringLiteral("controls")).toMap();
      const Real dcVoltageSetpoint =
          controls.value(QStringLiteral("targetUdcV"), 0.0).toDouble();
      const QString converterType =
          map.value(QStringLiteral("converterType")).toString();
      const QString activeControl =
          controls.value(QStringLiteral("pPccControl")).toString();
      const bool dcVoltageControl =
          (converterType == QStringLiteral("VsConverter") &&
           activeControl == QStringLiteral("udc")) ||
          (converterType == QStringLiteral("CsConverter") &&
           activeControl == QStringLiteral("dcVoltage"));
      // Older and synthetic CIM inputs may omit the enum; retain the legacy
      // setpoint inference only in that case. An explicit P-control mode must
      // take precedence over a stale/nonzero targetUdc value.
      const bool regulatesDcVoltage =
          dcVoltageControl ||
          (activeControl.isEmpty() && dcVoltageSetpoint > 0.0);
      spec.hvdcConverters.push_back(
          {map.value(QStringLiteral("id")).toString(),
           map.value(QStringLiteral("name")).toString(),
           map.value(QStringLiteral("converterType")).toString(),
           map.value(QStringLiteral("acBus")).toString(), positiveDcBus,
           negativeDcBus,
           map.value(QStringLiteral("ratedPowerVA"), 0.0).toDouble(),
           map.value(QStringLiteral("ratedDcVoltageV"), 0.0).toDouble(),
           map.value(
                  QStringLiteral("dcActivePowerInjectionW"),
                  map.value(
                      QStringLiteral("activePowerW"),
                      map.value(QStringLiteral("activePowerInjectionW"), 0.0)))
               .toDouble(),
           map.value(QStringLiteral("reactivePowerVar"), 0.0).toDouble(),
           dcVoltageSetpoint, regulatesDcVoltage, controls});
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

  validate(spec);
  return spec;
}

PiecewiseInductorCharacteristic
piecewiseInductorCharacteristic(const PassiveSpec &passive) {
  const QVariantMap &parameters = passive.modelParameters;
  const Real inductance = parameters
                              .value(QStringLiteral("inductanceH"),
                                     passive.value > 0.0 ? passive.value : 0.01)
                              .toDouble();
  const Real kneeCurrent =
      parameters.value(QStringLiteral("kneeCurrentA"), 100.0).toDouble();
  const Real saturationCurrent =
      parameters.value(QStringLiteral("saturationCurrentA"), 200.0).toDouble();
  const Real saturationInductance =
      parameters.value(QStringLiteral("saturationInductanceH"), 0.001)
          .toDouble();
  if (!std::isfinite(inductance) || inductance <= 0.0 ||
      !std::isfinite(kneeCurrent) || kneeCurrent <= 0.0 ||
      !std::isfinite(saturationCurrent) || saturationCurrent <= kneeCurrent ||
      !std::isfinite(saturationInductance) || saturationInductance <= 0.0)
    throw std::invalid_argument(
        "Piecewise-linear inductor '" + passive.id.toStdString() +
        "' needs positive inductance, knee current and saturation inductance, "
        "with saturation current above the knee.");
  const Real kneeFlux = inductance * kneeCurrent;
  const Real saturationFlux =
      kneeFlux + saturationInductance * (saturationCurrent - kneeCurrent);
  return {{0.0, kneeFlux, saturationFlux},
          {0.0, kneeCurrent, saturationCurrent}};
}

} // namespace GuiNetworkCase
