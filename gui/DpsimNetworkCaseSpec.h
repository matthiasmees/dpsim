// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <dpsim/Definitions.h>

#include <QVariantMap>

#include <cstddef>
#include <vector>

namespace GuiNetworkCase {

using Real = DPsim::Real;

inline constexpr Real kFrequency = 50.0;
inline constexpr Real kInductance = 0.1;
inline constexpr Real kCapacitance = 0.1e-6;
inline constexpr Real kDuration = 1.0;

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
  Real conductance = 1e-6;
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
struct PiecewiseInductorCharacteristic {
  std::vector<Real> fluxBreakpoints;
  std::vector<Real> currentBreakpoints;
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
struct DcBusSpec {
  QString id, name;
  Real initialVoltage = 0.0;
  Real shuntConductance = 0.0;
  bool grounded = false;
};
struct DcLineSpec {
  QString id, from, to, name;
  Real resistance = 0.0, inductance = 0.0, capacitance = 0.0, conductance = 0.0,
       initialCurrent = 0.0;
  QString modelKind;
};
struct HvdcConverterSpec {
  QString id, name, converterType, acBus;
  QString positiveDcBus, negativeDcBus;
  Real ratedPower = 0.0, ratedDcVoltage = 0.0;
  Real activePower = 0.0, reactivePower = 0.0;
  Real dcVoltageSetpoint = 0.0;
  bool regulatesDcVoltage = false;
  QVariantMap controls;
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
  std::vector<DcBusSpec> dcBuses;
  std::vector<DcLineSpec> dcLines;
  std::vector<HvdcConverterSpec> hvdcConverters;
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
  Real basePower = 100e6;
  Real frequency = kFrequency;
  Real sourceResistance = 0.001;
  Real timeStep = 0.0;
  Real duration = kDuration;
  bool logBusVoltages = true;
  bool logComponentCurrents = true;
  bool logPower = true;
  bool logPowerSetpoints = true;
  bool logPowerMeasurements = true;
  bool logDeviceState = true;
  bool logControllerStates = false;
  bool logVoltageRms = true;
  bool logVoltagePhases = true;
  bool logCurrentRms = false;
  bool logCurrentPhases = true;
};

CaseSpec parse(const QVariantMap &configuration);
std::size_t busIndex(const CaseSpec &spec, const QString &id);
Real nominalVoltageForBus(const CaseSpec &spec, const QString &id);
PiecewiseInductorCharacteristic
piecewiseInductorCharacteristic(const PassiveSpec &passive);

} // namespace GuiNetworkCase
