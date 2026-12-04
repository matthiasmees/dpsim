// SPDX-License-Identifier: MPL-2.0

#include "DpsimPowerFlow.h"
#include "GuiCsvLineReader.h"
#include "GuiPaths.h"

#include "Examples.h"
#include <DPsim.h>

#include <QDir>
#include <QStandardPaths>
#include <QStringList>
#include <QUuid>
#include <array>
#include <cmath>
#include <sstream>
#include <stdexcept>
#include <vector>

QVariantList DpsimPowerFlow::ieee9BaseComponents() const {
  using namespace CPS::CIM::Examples::Grids::IEEE9;
  const ScenarioConfig data(60.0);
  return {
      QVariantMap{{"id", "baseGenerator1"},
                  {"kind", "source"},
                  {"bus", "BUS1"},
                  {"busType", "Slack"},
                  {"activePowerKw", data.gen1.InitialPower / 1e3},
                  {"reactivePowerKvar", data.gen1.InitialPowerReactive / 1e3},
                  {"voltageV", data.gen1.InitialVoltage},
                  {"ratedPowerKVA", data.gen1.RatedPower / 1e3}},
      QVariantMap{{"id", "baseGenerator2"},
                  {"kind", "source"},
                  {"bus", "BUS2"},
                  {"busType", "PV"},
                  {"activePowerKw", data.gen2.InitialPower / 1e3},
                  {"reactivePowerKvar", data.gen2.InitialPowerReactive / 1e3},
                  {"voltageV", data.gen2.InitialVoltage},
                  {"ratedPowerKVA", data.gen2.RatedPower / 1e3}},
      QVariantMap{{"id", "baseGenerator3"},
                  {"kind", "source"},
                  {"bus", "BUS3"},
                  {"busType", "PV"},
                  {"activePowerKw", data.gen3.InitialPower / 1e3},
                  {"reactivePowerKvar", data.gen3.InitialPowerReactive / 1e3},
                  {"voltageV", data.gen3.InitialVoltage},
                  {"ratedPowerKVA", data.gen3.RatedPower / 1e3}},
      QVariantMap{{"id", "baseLoad5"},
                  {"kind", "load"},
                  {"bus", "BUS5"},
                  {"activePowerMw", data.load5.RealPower / 1e6},
                  {"reactivePowerMvar", data.load5.ReactivePower / 1e6}},
      QVariantMap{{"id", "baseLoad6"},
                  {"kind", "load"},
                  {"bus", "BUS6"},
                  {"activePowerMw", data.load6.RealPower / 1e6},
                  {"reactivePowerMvar", data.load6.ReactivePower / 1e6}},
      QVariantMap{{"id", "baseLoad8"},
                  {"kind", "load"},
                  {"bus", "BUS8"},
                  {"activePowerMw", data.load8.RealPower / 1e6},
                  {"reactivePowerMvar", data.load8.ReactivePower / 1e6}},
      QVariantMap{{"id", "baseLine54"},
                  {"kind", "line"},
                  {"from", "BUS5"},
                  {"to", "BUS4"},
                  {"resistanceOhm", data.line54.Resistance},
                  {"inductanceH", data.line54.Inductance},
                  {"capacitanceF", data.line54.Capacitance},
                  {"conductanceS", data.line54.Conductance}},
      QVariantMap{{"id", "baseLine64"},
                  {"kind", "line"},
                  {"from", "BUS6"},
                  {"to", "BUS4"},
                  {"resistanceOhm", data.line64.Resistance},
                  {"inductanceH", data.line64.Inductance},
                  {"capacitanceF", data.line64.Capacitance},
                  {"conductanceS", data.line64.Conductance}},
      QVariantMap{{"id", "baseLine75"},
                  {"kind", "line"},
                  {"from", "BUS7"},
                  {"to", "BUS5"},
                  {"resistanceOhm", data.line75.Resistance},
                  {"inductanceH", data.line75.Inductance},
                  {"capacitanceF", data.line75.Capacitance},
                  {"conductanceS", data.line75.Conductance}},
      QVariantMap{{"id", "baseLine96"},
                  {"kind", "line"},
                  {"from", "BUS9"},
                  {"to", "BUS6"},
                  {"resistanceOhm", data.line96.Resistance},
                  {"inductanceH", data.line96.Inductance},
                  {"capacitanceF", data.line96.Capacitance},
                  {"conductanceS", data.line96.Conductance}},
      QVariantMap{{"id", "baseLine78"},
                  {"kind", "line"},
                  {"from", "BUS7"},
                  {"to", "BUS8"},
                  {"resistanceOhm", data.line78.Resistance},
                  {"inductanceH", data.line78.Inductance},
                  {"capacitanceF", data.line78.Capacitance},
                  {"conductanceS", data.line78.Conductance}},
      QVariantMap{{"id", "baseLine89"},
                  {"kind", "line"},
                  {"from", "BUS8"},
                  {"to", "BUS9"},
                  {"resistanceOhm", data.line89.Resistance},
                  {"inductanceH", data.line89.Inductance},
                  {"capacitanceF", data.line89.Capacitance},
                  {"conductanceS", data.line89.Conductance}},
      QVariantMap{{"id", "baseTransformer14"},
                  {"kind", "transformer"},
                  {"from", "BUS1"},
                  {"to", "BUS4"},
                  {"nominalVoltagePrimaryV", data.transf14.VoltageLVSide},
                  {"nominalVoltageSecondaryV", data.transf14.VoltageHVSide},
                  {"ratioAbs", data.transf14.Ratio},
                  {"resistanceOhm", data.transf14.Resistance},
                  {"inductanceH", data.transf14.Inductance}},
      QVariantMap{{"id", "baseTransformer27"},
                  {"kind", "transformer"},
                  {"from", "BUS2"},
                  {"to", "BUS7"},
                  {"nominalVoltagePrimaryV", data.transf27.VoltageLVSide},
                  {"nominalVoltageSecondaryV", data.transf27.VoltageHVSide},
                  {"ratioAbs", data.transf27.Ratio},
                  {"resistanceOhm", data.transf27.Resistance},
                  {"inductanceH", data.transf27.Inductance}},
      QVariantMap{{"id", "baseTransformer39"},
                  {"kind", "transformer"},
                  {"from", "BUS3"},
                  {"to", "BUS9"},
                  {"nominalVoltagePrimaryV", data.transf39.VoltageLVSide},
                  {"nominalVoltageSecondaryV", data.transf39.VoltageHVSide},
                  {"ratioAbs", data.transf39.Ratio},
                  {"resistanceOhm", data.transf39.Resistance},
                  {"inductanceH", data.transf39.Inductance}}};
}

namespace {
using namespace CPS::CIM::Examples::Grids::IEEE9;

QVariantMap baseComponent(const QVariantMap &configuration, const QString &id) {
  for (const QVariant &value :
       configuration.value(QStringLiteral("baseComponents")).toList()) {
    const QVariantMap component = value.toMap();
    if (component.value(QStringLiteral("id")).toString() == id)
      return component;
  }
  return {};
}

double componentNumber(const QVariantMap &configuration, const QString &id,
                       const QString &key, double fallback) {
  const QVariantMap component = baseComponent(configuration, id);
  return component.contains(key) ? component.value(key).toDouble() : fallback;
}

void applyBaseComponentValues(ScenarioConfig &data,
                              const QVariantMap &configuration) {
  auto generator = [&](auto &item, const QString &id) {
    item.InitialPower =
        componentNumber(configuration, id, QStringLiteral("activePowerKw"),
                        item.InitialPower / 1e3) *
        1e3;
    item.InitialVoltage = componentNumber(
        configuration, id, QStringLiteral("voltageV"), item.InitialVoltage);
    item.RatedPower =
        componentNumber(configuration, id, QStringLiteral("ratedPowerKVA"),
                        item.RatedPower / 1e3) *
        1e3;
  };
  generator(data.gen1, QStringLiteral("baseGenerator1"));
  generator(data.gen2, QStringLiteral("baseGenerator2"));
  generator(data.gen3, QStringLiteral("baseGenerator3"));
  auto load = [&](auto &item, const QString &id) {
    item.RealPower =
        componentNumber(configuration, id, QStringLiteral("activePowerMw"),
                        item.RealPower / 1e6) *
        1e6;
    item.ReactivePower =
        componentNumber(configuration, id, QStringLiteral("reactivePowerMvar"),
                        item.ReactivePower / 1e6) *
        1e6;
  };
  load(data.load5, QStringLiteral("baseLoad5"));
  load(data.load6, QStringLiteral("baseLoad6"));
  load(data.load8, QStringLiteral("baseLoad8"));
  auto line = [&](auto &item, const QString &id) {
    item.Resistance = componentNumber(
        configuration, id, QStringLiteral("resistanceOhm"), item.Resistance);
    item.Inductance = componentNumber(
        configuration, id, QStringLiteral("inductanceH"), item.Inductance);
    item.Capacitance = componentNumber(
        configuration, id, QStringLiteral("capacitanceF"), item.Capacitance);
    item.Conductance = componentNumber(
        configuration, id, QStringLiteral("conductanceS"), item.Conductance);
  };
  line(data.line54, QStringLiteral("baseLine54"));
  line(data.line64, QStringLiteral("baseLine64"));
  line(data.line75, QStringLiteral("baseLine75"));
  line(data.line96, QStringLiteral("baseLine96"));
  line(data.line78, QStringLiteral("baseLine78"));
  line(data.line89, QStringLiteral("baseLine89"));
  auto transformer = [&](auto &item, const QString &id) {
    item.VoltageLVSide = componentNumber(
        configuration, id, QStringLiteral("nominalVoltagePrimaryV"),
        item.VoltageLVSide);
    item.VoltageHVSide = componentNumber(
        configuration, id, QStringLiteral("nominalVoltageSecondaryV"),
        item.VoltageHVSide);
    item.Ratio = componentNumber(configuration, id, QStringLiteral("ratioAbs"),
                                 item.Ratio);
    item.Resistance = componentNumber(
        configuration, id, QStringLiteral("resistanceOhm"), item.Resistance);
    item.Inductance = componentNumber(
        configuration, id, QStringLiteral("inductanceH"), item.Inductance);
  };
  transformer(data.transf14, QStringLiteral("baseTransformer14"));
  transformer(data.transf27, QStringLiteral("baseTransformer27"));
  transformer(data.transf39, QStringLiteral("baseTransformer39"));
}
} // namespace

QVariantMap DpsimPowerFlow::solveIeee9(const QVariantMap &configuration) const {
  using namespace DPsim;
  using namespace CPS;

  const QString logDirectory =
      QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) +
      QStringLiteral("/results");
  if (!QDir().mkpath(logDirectory))
    throw std::runtime_error("Could not create the DPsim results folder.");
  Logger::setLogDirPath(GuiPaths::nativePath(logDirectory));

  CPS::CIM::Examples::Grids::IEEE9::ScenarioConfig data(60.0);
  applyBaseComponentValues(data, configuration);
  const QVariantList extraBuses =
      configuration.value(QStringLiteral("extraBuses")).toList();
  if (extraBuses.size() > 11)
    throw std::invalid_argument("IEEE 9-bus cases support up to 20 buses.");
  std::vector<SP::SimNode::Ptr> nodes(9 + extraBuses.size());
  for (std::size_t i = 0; i < nodes.size(); ++i)
    nodes[i] =
        SP::SimNode::make("BUS" + std::to_string(i + 1), PhaseType::Single);

  SystemComponentList components;
  auto addGenerator = [&](const auto &item, std::size_t bus) {
    auto gen = SP::Ph1::SynchronGenerator::make(item.Name, Logger::Level::off);
    gen->setParameters(item.RatedPower, item.RatedVoltage, item.InitialPower,
                       item.InitialVoltage, item.BusType,
                       item.InitialPowerReactive);
    gen->setBaseVoltage(item.RatedVoltage);
    gen->connect({nodes[bus]});
    components.push_back(gen);
  };
  addGenerator(data.gen1, 0);
  addGenerator(data.gen2, 1);
  addGenerator(data.gen3, 2);

  auto addLoad = [&](const auto &item, std::size_t bus) {
    auto load = SP::Ph1::Load::make(item.Name, Logger::Level::off);
    load->setParameters(item.RealPower, item.ReactivePower, item.BaseVoltage);
    load->modifyPowerFlowBusType(PowerflowBusType::PQ);
    load->connect({nodes[bus]});
    components.push_back(load);
  };
  addLoad(data.load5, 4);
  addLoad(data.load6, 5);
  addLoad(data.load8, 7);
  std::vector<Real> busBaseVoltage(nodes.size(), data.Vnom);
  busBaseVoltage[0] = data.gen1.RatedVoltage;
  busBaseVoltage[1] = data.gen2.RatedVoltage;
  busBaseVoltage[2] = data.gen3.RatedVoltage;
  for (const QVariant &value : extraBuses) {
    const QVariantMap bus = value.toMap();
    QString busId = bus.value(QStringLiteral("id")).toString().toUpper();
    if (busId.startsWith(QStringLiteral("BUS")))
      busId.remove(0, 3);
    bool ok = false;
    const int busNumber = busId.toInt(&ok);
    const double nominalVoltage =
        bus.value(QStringLiteral("baseVoltageKv"), data.Vnom / 1000.0)
            .toDouble() *
        1000.0;
    if (!ok || busNumber <= 9 ||
        static_cast<std::size_t>(busNumber) > busBaseVoltage.size() ||
        !std::isfinite(nominalVoltage) || nominalVoltage <= 0.0)
      throw std::invalid_argument(
          "An added IEEE 9-bus node needs a valid number and nominal voltage.");
    busBaseVoltage[static_cast<std::size_t>(busNumber - 1)] = nominalVoltage;
  }
  for (const QVariant &item :
       configuration.value(QStringLiteral("extraLoads")).toList()) {
    const QVariantMap loadData = item.toMap();
    QString busId = loadData.value(QStringLiteral("bus")).toString().toUpper();
    if (busId.startsWith(QStringLiteral("BUS")))
      busId.remove(0, 3);
    bool ok = false;
    const int bus = busId.toInt(&ok);
    if (!ok || bus < 1 || static_cast<std::size_t>(bus) > nodes.size())
      throw std::invalid_argument(
          "IEEE 9-bus PQ load refers to a missing bus.");
    auto load = SP::Ph1::Load::make(
        loadData.value(QStringLiteral("id")).toString().toStdString(),
        Logger::Level::off);
    load->setParameters(
        loadData.value(QStringLiteral("activePowerMw"), 10.0).toDouble() * 1e6,
        loadData.value(QStringLiteral("reactivePowerMvar"), 5.0).toDouble() *
            1e6,
        busBaseVoltage[static_cast<std::size_t>(bus - 1)]);
    load->modifyPowerFlowBusType(PowerflowBusType::PQ);
    load->connect({nodes[static_cast<std::size_t>(bus - 1)]});
    components.push_back(load);
  }

  auto addLine = [&](const auto &item, std::size_t from, std::size_t to) {
    auto line = SP::Ph1::PiLine::make(item.Name, Logger::Level::off);
    line->setParameters(item.Resistance, item.Inductance, item.Capacitance,
                        item.Conductance);
    line->setBaseVoltage(item.BaseVoltage);
    line->connect({nodes[from], nodes[to]});
    components.push_back(line);
  };
  addLine(data.line54, 4, 3);
  addLine(data.line64, 5, 3);
  addLine(data.line75, 6, 4);
  addLine(data.line96, 8, 5);
  addLine(data.line78, 6, 7);
  addLine(data.line89, 7, 8);
  for (const QVariant &value :
       configuration.value(QStringLiteral("extraLines")).toList()) {
    const QVariantMap entry = value.toMap();
    auto busNumber = [](QString id) {
      id = id.toUpper();
      if (id.startsWith(QStringLiteral("BUS")))
        id.remove(0, 3);
      bool ok = false;
      const int number = id.toInt(&ok);
      return ok ? number : 0;
    };
    const int from = busNumber(entry.value(QStringLiteral("from")).toString());
    const int to = busNumber(entry.value(QStringLiteral("to")).toString());
    if (from < 4 || to < 4 || from == to ||
        static_cast<std::size_t>(from) > nodes.size() ||
        static_cast<std::size_t>(to) > nodes.size())
      throw std::invalid_argument(
          "An IEEE 9-bus PiLine must connect two different 230 kV buses.");
    auto p = SP::Ph1::PiLine::make(
        entry.value(QStringLiteral("id")).toString().toStdString(),
        Logger::Level::off);
    p->setParameters(
        entry.value(QStringLiteral("resistanceOhm"), 0.05).toDouble(),
        entry.value(QStringLiteral("inductanceH"), 0.1).toDouble(),
        entry.value(QStringLiteral("capacitanceF"), 0.1e-6).toDouble(), 1e-6);
    p->setBaseVoltage(data.Vnom);
    p->connect({nodes[static_cast<std::size_t>(from - 1)],
                nodes[static_cast<std::size_t>(to - 1)]});
    components.push_back(p);
  }

  auto addTransformer = [&](const auto &item, std::size_t from,
                            std::size_t to) {
    auto transformer =
        SP::Ph1::Transformer::make(item.Name, Logger::Level::off);
    transformer->setParameters(item.VoltageLVSide, item.VoltageHVSide,
                               item.Ratio, 0.0, item.Resistance,
                               item.Inductance);
    transformer->setBaseVoltage(item.VoltageHVSide);
    transformer->connect({nodes[from], nodes[to]});
    components.push_back(transformer);
  };
  addTransformer(data.transf14, 0, 3);
  addTransformer(data.transf27, 1, 6);
  addTransformer(data.transf39, 2, 8);
  for (const QVariant &value :
       configuration.value(QStringLiteral("extraTransformers")).toList()) {
    const QVariantMap entry = value.toMap();
    auto busNumber = [](QString id) {
      id = id.toUpper();
      if (id.startsWith(QStringLiteral("BUS")))
        id.remove(0, 3);
      bool ok = false;
      const int number = id.toInt(&ok);
      return ok ? number : 0;
    };
    const int from = busNumber(entry.value(QStringLiteral("from")).toString());
    const int to = busNumber(entry.value(QStringLiteral("to")).toString());
    if (from < 1 || to < 1 || from == to ||
        static_cast<std::size_t>(from) > nodes.size() ||
        static_cast<std::size_t>(to) > nodes.size())
      throw std::invalid_argument("An IEEE 9-bus transformer must connect two "
                                  "different existing buses.");
    const Real vFrom = busBaseVoltage[static_cast<std::size_t>(from - 1)];
    const Real vTo = busBaseVoltage[static_cast<std::size_t>(to - 1)];
    auto p = SP::Ph1::Transformer::make(
        entry.value(QStringLiteral("id")).toString().toStdString(),
        Logger::Level::off);
    p->setParameters(
        vFrom, vTo, vFrom / vTo, 0.0,
        entry.value(QStringLiteral("resistanceOhm"), data.transf14.Resistance)
            .toDouble(),
        entry.value(QStringLiteral("inductanceH"), data.transf14.Inductance)
            .toDouble());
    p->setBaseVoltage(vTo);
    p->connect({nodes[static_cast<std::size_t>(from - 1)],
                nodes[static_cast<std::size_t>(to - 1)]});
    components.push_back(p);
  }

  SystemTopology system(data.nomFreq,
                        SystemNodeList(nodes.begin(), nodes.end()), components);
  Simulation simulation("DPsimGUI_IEEE9_PF", Logger::Level::off);
  simulation.setSystem(system);
  simulation.setTimeStep(0.001);
  simulation.setFinalTime(0.001);
  simulation.setDomain(Domain::SP);
  simulation.setSolverType(Solver::Type::NRP);
  simulation.setSolverAndComponentBehaviour(Solver::Behaviour::Simulation);
  simulation.run();

  const std::vector<Real> baseVoltages = busBaseVoltage;
  QVariantList voltagePu, voltageAngleDeg, activePowerMw, reactivePowerMvar;
  QVariantList loadConsumptionMw;
  std::vector<Real> loadConsumptionByBus(nodes.size(), 0.0);
  loadConsumptionByBus[4] += data.load5.RealPower;
  loadConsumptionByBus[5] += data.load6.RealPower;
  loadConsumptionByBus[7] += data.load8.RealPower;
  for (const QVariant &value :
       configuration.value(QStringLiteral("extraLoads")).toList()) {
    const QVariantMap load = value.toMap();
    const QString bus = load.value(QStringLiteral("bus")).toString();
    bool ok = false;
    const int busNumber = bus.mid(3).toInt(&ok);
    if (ok && busNumber > 0 && busNumber <= static_cast<int>(nodes.size()))
      loadConsumptionByBus[static_cast<std::size_t>(busNumber - 1)] +=
          load.value(QStringLiteral("activePowerMw"), 10.0).toDouble() * 1e6;
  }
  voltagePu.reserve(nodes.size());
  activePowerMw.reserve(nodes.size());
  reactivePowerMvar.reserve(nodes.size());
  for (std::size_t i = 0; i < nodes.size(); ++i) {
    const Real magnitudePu =
        std::abs(nodes[i]->singleVoltage()) / baseVoltages[i];
    const Real angleDeg = std::arg(nodes[i]->singleVoltage()) * 180.0 /
                          std::acos(-1.0);
    if (!std::isfinite(magnitudePu) || magnitudePu <= 0.0)
      throw std::runtime_error(
          "The IEEE 9-bus power flow returned an invalid bus voltage.");
    if (!std::isfinite(angleDeg))
      throw std::runtime_error(
          "The IEEE 9-bus power flow returned an invalid bus voltage angle.");
    const Complex apparentPower = (**nodes[i]->mApparentPower)(0, 0);
    if (!std::isfinite(apparentPower.real()) ||
        !std::isfinite(apparentPower.imag()))
      throw std::runtime_error(
          "The IEEE 9-bus power flow returned invalid bus power.");
    voltagePu.push_back(magnitudePu);
    voltageAngleDeg.push_back(angleDeg);
    activePowerMw.push_back(apparentPower.real() / 1e6);
    reactivePowerMvar.push_back(apparentPower.imag() / 1e6);
    loadConsumptionMw.push_back(-loadConsumptionByBus[i] / 1e6);
  }
  return {{QStringLiteral("voltagePu"), voltagePu},
          {QStringLiteral("voltageAngleDeg"), voltageAngleDeg},
          {QStringLiteral("activePowerMw"), activePowerMw},
          {QStringLiteral("reactivePowerMvar"), reactivePowerMvar},
          {QStringLiteral("loadConsumptionMw"), loadConsumptionMw}};
}
// SPDX-License-Identifier: MPL-2.0

#include "DpsimIeee9Runner.h"

#include "Examples.h"
#include <DPsim.h>

#include <QDir>
#include <QStandardPaths>

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <functional>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <thread>

namespace {
using namespace DPsim;
using namespace CPS;
using namespace CPS::CIM::Examples::Grids::IEEE9;
constexpr Real defaultDuration = 0.1;

std::size_t ieee9BusCount(const QVariantMap &configuration) {
  const auto count =
      9 + configuration.value(QStringLiteral("extraBuses")).toList().size();
  if (count > 20)
    throw std::invalid_argument("IEEE 9-bus cases support up to 20 buses.");
  return static_cast<std::size_t>(count);
}

std::vector<Real> ieee9BaseVoltages(const ScenarioConfig &d,
                                    const QVariantMap &configuration) {
  std::vector<Real> values(ieee9BusCount(configuration), d.Vnom);
  values[0] = d.gen1.RatedVoltage;
  values[1] = d.gen2.RatedVoltage;
  values[2] = d.gen3.RatedVoltage;
  for (const QVariant &value :
       configuration.value(QStringLiteral("extraBuses")).toList()) {
    const QVariantMap bus = value.toMap();
    QString busId = bus.value(QStringLiteral("id")).toString().toUpper();
    if (busId.startsWith(QStringLiteral("BUS")))
      busId.remove(0, 3);
    bool ok = false;
    const int busNumber = busId.toInt(&ok);
    const double nominalVoltage =
        bus.value(QStringLiteral("baseVoltageKv"), d.Vnom / 1000.0).toDouble() *
        1000.0;
    if (!ok || busNumber <= 9 ||
        static_cast<std::size_t>(busNumber) > values.size() ||
        !std::isfinite(nominalVoltage) || nominalVoltage <= 0.0)
      throw std::invalid_argument(
          "An added IEEE 9-bus node needs a valid number and nominal voltage.");
    values[static_cast<std::size_t>(busNumber - 1)] = nominalVoltage;
  }
  return values;
}

int ieee9BusNumber(QString id) {
  id = id.toUpper();
  if (id.startsWith(QStringLiteral("BUS")))
    id.remove(0, 3);
  bool ok = false;
  const int number = id.toInt(&ok);
  return ok ? number : 0;
}

SystemTopology makePowerFlow(const ScenarioConfig &d,
                             std::vector<SP::SimNode::Ptr> &n,
                             const QVariantMap &configuration) {
  n.resize(ieee9BusCount(configuration));
  for (std::size_t i = 0; i < n.size(); ++i)
    n[i] = SP::SimNode::make("BUS" + std::to_string(i + 1), PhaseType::Single);
  SystemComponentList c;
  auto generator = [&](const auto &g, std::size_t i) {
    auto p = SP::Ph1::SynchronGenerator::make(g.Name, Logger::Level::off);
    p->setParameters(g.RatedPower, g.RatedVoltage, g.InitialPower,
                     g.InitialVoltage, g.BusType, g.InitialPowerReactive);
    p->setBaseVoltage(g.RatedVoltage);
    p->connect({n[i]});
    c.push_back(p);
  };
  generator(d.gen1, 0);
  generator(d.gen2, 1);
  generator(d.gen3, 2);
  auto load = [&](const auto &l, std::size_t i) {
    auto p = SP::Ph1::Load::make(l.Name, Logger::Level::off);
    p->setParameters(l.RealPower, l.ReactivePower, l.BaseVoltage);
    p->modifyPowerFlowBusType(PowerflowBusType::PQ);
    p->connect({n[i]});
    c.push_back(p);
  };
  load(d.load5, 4);
  load(d.load6, 5);
  load(d.load8, 7);
  const std::vector<Real> baseVoltage = ieee9BaseVoltages(d, configuration);
  for (const QVariant &value :
       configuration.value(QStringLiteral("extraLoads")).toList()) {
    const QVariantMap entry = value.toMap();
    const int bus =
        ieee9BusNumber(entry.value(QStringLiteral("bus")).toString());
    if (bus < 1 || static_cast<std::size_t>(bus) > n.size())
      throw std::invalid_argument(
          "IEEE 9-bus PQ load refers to a missing bus.");
    auto p = SP::Ph1::Load::make(
        entry.value(QStringLiteral("id")).toString().toStdString(),
        Logger::Level::off);
    p->setParameters(
        entry.value(QStringLiteral("activePowerMw"), 10.0).toDouble() * 1e6,
        entry.value(QStringLiteral("reactivePowerMvar"), 5.0).toDouble() * 1e6,
        baseVoltage[static_cast<std::size_t>(bus - 1)]);
    p->modifyPowerFlowBusType(PowerflowBusType::PQ);
    p->connect({n[static_cast<std::size_t>(bus - 1)]});
    c.push_back(p);
  }
  auto line = [&](const auto &l, std::size_t a, std::size_t b) {
    auto p = SP::Ph1::PiLine::make(l.Name, Logger::Level::off);
    p->setParameters(l.Resistance, l.Inductance, l.Capacitance, l.Conductance);
    p->setBaseVoltage(l.BaseVoltage);
    p->connect({n[a], n[b]});
    c.push_back(p);
  };
  line(d.line54, 4, 3);
  line(d.line64, 5, 3);
  line(d.line75, 6, 4);
  line(d.line96, 8, 5);
  line(d.line78, 6, 7);
  line(d.line89, 7, 8);
  auto transformer = [&](const auto &t, std::size_t a, std::size_t b) {
    auto p = SP::Ph1::Transformer::make(t.Name, Logger::Level::off);
    p->setParameters(t.VoltageLVSide, t.VoltageHVSide, t.Ratio, 0.0,
                     t.Resistance, t.Inductance);
    p->setBaseVoltage(t.VoltageHVSide);
    p->connect({n[a], n[b]});
    c.push_back(p);
  };
  transformer(d.transf14, 0, 3);
  transformer(d.transf27, 1, 6);
  transformer(d.transf39, 2, 8);
  for (const QVariant &value :
       configuration.value(QStringLiteral("extraLines")).toList()) {
    const QVariantMap entry = value.toMap();
    QString fromId = entry.value(QStringLiteral("from")).toString().toUpper(),
            toId = entry.value(QStringLiteral("to")).toString().toUpper();
    if (fromId.startsWith(QStringLiteral("BUS")))
      fromId.remove(0, 3);
    if (toId.startsWith(QStringLiteral("BUS")))
      toId.remove(0, 3);
    bool fromOk = false, toOk = false;
    const int from = fromId.toInt(&fromOk), to = toId.toInt(&toOk);
    if (!fromOk || !toOk || from < 4 ||
        static_cast<std::size_t>(from) > n.size() || to < 4 ||
        static_cast<std::size_t>(to) > n.size() || from == to)
      throw std::invalid_argument(
          "An IEEE 9-bus PiLine must connect two different 230 kV buses.");
    auto p = SP::Ph1::PiLine::make(
        entry.value(QStringLiteral("id")).toString().toStdString(),
        Logger::Level::off);
    p->setParameters(
        entry.value(QStringLiteral("resistanceOhm"), 0.05).toDouble(),
        entry.value(QStringLiteral("inductanceH"), 0.1).toDouble(),
        entry.value(QStringLiteral("capacitanceF"), 0.1e-6).toDouble(), 0.0);
    p->setBaseVoltage(d.Vnom);
    p->connect({n[static_cast<std::size_t>(from - 1)],
                n[static_cast<std::size_t>(to - 1)]});
    c.push_back(p);
  }
  for (const QVariant &value :
       configuration.value(QStringLiteral("extraTransformers")).toList()) {
    const QVariantMap entry = value.toMap();
    QString fromId = entry.value(QStringLiteral("from")).toString().toUpper(),
            toId = entry.value(QStringLiteral("to")).toString().toUpper();
    if (fromId.startsWith(QStringLiteral("BUS")))
      fromId.remove(0, 3);
    if (toId.startsWith(QStringLiteral("BUS")))
      toId.remove(0, 3);
    bool fromOk = false, toOk = false;
    const int from = fromId.toInt(&fromOk), to = toId.toInt(&toOk);
    if (!fromOk || !toOk || from < 1 ||
        static_cast<std::size_t>(from) > n.size() || to < 1 ||
        static_cast<std::size_t>(to) > n.size() || from == to)
      throw std::invalid_argument("An IEEE 9-bus transformer must connect two "
                                  "different existing buses.");
    const Real vFrom = baseVoltage[static_cast<std::size_t>(from - 1)],
               vTo = baseVoltage[static_cast<std::size_t>(to - 1)];
    auto p = SP::Ph1::Transformer::make(
        entry.value(QStringLiteral("id")).toString().toStdString(),
        Logger::Level::off);
    p->setParameters(
        vFrom, vTo, vFrom / vTo, 0.0,
        entry.value(QStringLiteral("resistanceOhm"), d.transf14.Resistance)
            .toDouble(),
        entry.value(QStringLiteral("inductanceH"), d.transf14.Inductance)
            .toDouble());
    p->setBaseVoltage(vTo);
    p->connect({n[static_cast<std::size_t>(from - 1)],
                n[static_cast<std::size_t>(to - 1)]});
    c.push_back(p);
  }
  return SystemTopology(d.nomFreq, SystemNodeList(n.begin(), n.end()), c);
}

struct CsvData {
  std::vector<std::string> headers;
  std::vector<std::vector<double>> rows;
};
CsvData readCsv(const QString &path) {
  GuiCsvLineReader file(path);
  if (!file.open())
    throw std::runtime_error(
        QStringLiteral("Could not open IEEE 9-bus result CSV: %1")
            .arg(file.errorString())
            .toStdString());
  std::string line;
  if (!file.readLine(line))
    throw std::runtime_error("IEEE 9-bus result CSV is empty.");
  auto split = [](const std::string &s) {
    std::vector<std::string> v;
    std::stringstream ss(s);
    std::string item;
    while (std::getline(ss, item, ',')) {
      const auto first = item.find_first_not_of(" \t\r\n");
      const auto last = item.find_last_not_of(" \t\r\n");
      v.push_back(first == std::string::npos
                      ? std::string{}
                      : item.substr(first, last - first + 1));
    }
    return v;
  };
  CsvData result;
  result.headers = split(line);
  while (file.readLine(line)) {
    const auto cells = split(line);
    if (cells.size() != result.headers.size())
      continue;
    std::vector<double> row;
    row.reserve(cells.size());
    bool validRow = true;
    for (const auto &cell : cells) {
      const double value = GuiCsvLineReader::parseNumber(cell);
      if (!std::isfinite(value)) {
        validRow = false;
        break;
      }
      row.push_back(value);
    }
    if (!validRow)
      continue;
    result.rows.push_back(std::move(row));
  }
  if (result.rows.empty())
    throw std::runtime_error(
        "IEEE 9-bus simulation returned no finite samples.");
  return result;
}
QVariantList column(const CsvData &data, const QString &name) {
  const auto found =
      std::find(data.headers.begin(), data.headers.end(), name.toStdString());
  if (found == data.headers.end())
    throw std::runtime_error(
        ("IEEE 9-bus result is missing " + name).toStdString());
  const auto index = static_cast<std::size_t>(found - data.headers.begin());
  QVariantList result;
  result.reserve(static_cast<qsizetype>(data.rows.size()));
  for (const auto &row : data.rows)
    result.push_back(row[index]);
  return result;
}
[[maybe_unused]] QVariantMap
runDynamic(const QString &mode, const QVariantMap &configuration,
           const std::shared_ptr<std::atomic_bool> &stop,
           const std::function<void(double)> &progress) {
  const bool dp = mode == QStringLiteral("DP");
  const Real duration =
      configuration
          .value(QStringLiteral("simulationTimeSeconds"), defaultDuration)
          .toDouble();
  const Real configuredStep =
      configuration.value(QStringLiteral("timeStepSeconds"), 0.0).toDouble();
  const Real step =
      configuredStep > 0.0 ? configuredStep : (dp ? 0.001 : 0.0001);
  if (!std::isfinite(duration) || duration <= 0.0 || !std::isfinite(step) ||
      step <= 0.0)
    throw std::invalid_argument("IEEE 9-bus simulation duration and timestep "
                                "must be positive finite values.");
  const Real requestedSteps = std::ceil(duration / step);
  constexpr Real maximumSteps = 10'000'000.0;
  if (!std::isfinite(requestedSteps) || requestedSteps < 1.0 ||
      requestedSteps > maximumSteps)
    throw std::invalid_argument(
        "IEEE 9-bus simulation requests too many steps. Increase the timestep "
        "or reduce the duration (maximum 10 million steps).");
  const std::size_t stepCount = static_cast<std::size_t>(requestedSteps);
  const std::size_t progressStride = std::max<std::size_t>(1, stepCount / 100);
  const auto reportProgress = [&progress, progressStride,
                               stepCount](std::size_t completedSteps) {
    if (progress &&
        (completedSteps % progressStride == 0 || completedSteps == stepCount))
      progress(std::min(1.0, static_cast<double>(completedSteps) / stepCount));
  };
  ScenarioConfig d(60.0);
  applyBaseComponentValues(d, configuration);
  const QVariantList extraLoads =
      configuration.value(QStringLiteral("extraLoads")).toList();
  const std::vector<Real> busBaseVoltages = ieee9BaseVoltages(d, configuration);
  QString plotBusName =
      configuration.value(QStringLiteral("plotBus"), QStringLiteral("BUS5"))
          .toString()
          .toUpper();
  if (plotBusName.startsWith(QStringLiteral("BUS")))
    plotBusName.remove(0, 3);
  bool plotBusOk = false;
  const int plotBusNumber = plotBusName.toInt(&plotBusOk);
  const std::size_t busCount = ieee9BusCount(configuration);
  if (!plotBusOk || plotBusNumber < 1 ||
      static_cast<std::size_t>(plotBusNumber) > busCount)
    throw std::invalid_argument(
        "The selected IEEE 9-bus plot bus must refer to an existing bus.");
  plotBusName = QStringLiteral("Bus %1").arg(plotBusNumber);
  const std::size_t plotIndex = static_cast<std::size_t>(plotBusNumber - 1);
  std::vector<SP::SimNode::Ptr> pfNodes;
  SystemTopology pfSystem = makePowerFlow(d, pfNodes, configuration);
  Logger::setLogDirPath(GuiPaths::nativePath(
      QDir(QStandardPaths::writableLocation(
               QStandardPaths::AppLocalDataLocation))
          .filePath(QStringLiteral("results"))));
  Simulation pf("DPsimGUI_IEEE9_Init_" + mode.toStdString(),
                Logger::Level::off);
  pf.setSystem(pfSystem);
  pf.setTimeStep(0.001);
  pf.setFinalTime(0.001);
  pf.setDomain(Domain::SP);
  pf.setSolverType(Solver::Type::NRP);
  pf.run();
  QString selectedLine =
      configuration
          .value(QStringLiteral("plotLine"), QStringLiteral("baseLine54"))
          .toString();
  if (selectedLine.startsWith(QStringLiteral("baseLine")))
    selectedLine = QStringLiteral("LINE") + selectedLine.mid(8);
  const std::string name =
      std::string(dp ? "DPsimGUI_IEEE9_DP_" : "DPsimGUI_IEEE9_EMT_") +
      QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString();
  QString resultPath;
  if (dp) {
    std::vector<DP::SimNode::Ptr> n(busCount);
    for (std::size_t i = 0; i < n.size(); ++i)
      n[i] =
          DP::SimNode::make("BUS" + std::to_string(i + 1), PhaseType::Single);
    SystemComponentList c;
    std::vector<std::shared_ptr<DP::Ph1::SynchronGeneratorIdeal>> gens;
    auto gen = [&](const auto &g, std::size_t i) {
      auto p =
          DP::Ph1::SynchronGeneratorIdeal::make(g.Name, Logger::Level::off);
      p->connect({n[i]});
      c.push_back(p);
      gens.push_back(p);
    };
    gen(d.gen1, 0);
    gen(d.gen2, 1);
    gen(d.gen3, 2);
    std::vector<std::shared_ptr<DP::Ph1::RXLoad>> loads;
    auto load = [&](const auto &l, std::size_t i) {
      auto p = DP::Ph1::RXLoad::make(l.Name, Logger::Level::off);
      p->setParameters(l.RealPower, l.ReactivePower, l.BaseVoltage);
      p->connect({n[i]});
      c.push_back(p);
      loads.push_back(p);
    };
    load(d.load5, 4);
    load(d.load6, 5);
    load(d.load8, 7);
    for (const QVariant &value : extraLoads) {
      const QVariantMap entry = value.toMap();
      QString id = entry.value(QStringLiteral("bus")).toString().toUpper();
      if (id.startsWith(QStringLiteral("BUS")))
        id.remove(0, 3);
      bool ok = false;
      const int bus = id.toInt(&ok);
      if (!ok || bus < 1 || static_cast<std::size_t>(bus) > busCount)
        throw std::invalid_argument(
            "IEEE 9-bus PQ load refers to a missing bus.");
      auto p = DP::Ph1::RXLoad::make(
          entry.value(QStringLiteral("id")).toString().toStdString(),
          Logger::Level::off);
      p->setParameters(
          entry.value(QStringLiteral("activePowerMw"), 10.0).toDouble() * 1e6,
          entry.value(QStringLiteral("reactivePowerMvar"), 5.0).toDouble() *
              1e6,
          busBaseVoltages[static_cast<std::size_t>(bus - 1)]);
      p->connect({n[static_cast<std::size_t>(bus - 1)]});
      c.push_back(p);
      loads.push_back(p);
    }
    std::vector<std::shared_ptr<DP::Ph1::PiLine>> lines;
    QStringList lineIds;
    auto line = [&](const auto &l, std::size_t a, std::size_t b) {
      auto p = DP::Ph1::PiLine::make(l.Name, Logger::Level::off);
      p->setParameters(l.Resistance, l.Inductance, l.Capacitance,
                       l.Conductance);
      p->connect({n[a], n[b]});
      c.push_back(p);
      lines.push_back(p);
      lineIds.push_back(QString::fromStdString(l.Name));
    };
    line(d.line54, 4, 3);
    line(d.line64, 5, 3);
    line(d.line75, 6, 4);
    line(d.line96, 8, 5);
    line(d.line78, 6, 7);
    line(d.line89, 7, 8);
    for (const QVariant &value :
         configuration.value(QStringLiteral("extraLines")).toList()) {
      const QVariantMap entry = value.toMap();
      QString fromId = entry.value(QStringLiteral("from")).toString().toUpper(),
              toId = entry.value(QStringLiteral("to")).toString().toUpper();
      if (fromId.startsWith(QStringLiteral("BUS")))
        fromId.remove(0, 3);
      if (toId.startsWith(QStringLiteral("BUS")))
        toId.remove(0, 3);
      bool fromOk = false, toOk = false;
      const int from = fromId.toInt(&fromOk), to = toId.toInt(&toOk);
      if (!fromOk || !toOk || from < 4 ||
          static_cast<std::size_t>(from) > busCount || to < 4 ||
          static_cast<std::size_t>(to) > busCount || from == to)
        throw std::invalid_argument(
            "An IEEE 9-bus PiLine must connect two different 230 kV buses.");
      auto p = DP::Ph1::PiLine::make(
          entry.value(QStringLiteral("id")).toString().toStdString(),
          Logger::Level::off);
      p->setParameters(
          entry.value(QStringLiteral("resistanceOhm"), 0.05).toDouble(),
          entry.value(QStringLiteral("inductanceH"), 0.1).toDouble(),
          entry.value(QStringLiteral("capacitanceF"), 0.1e-6).toDouble(), 0.0);
      p->connect({n[static_cast<std::size_t>(from - 1)],
                  n[static_cast<std::size_t>(to - 1)]});
      c.push_back(p);
      lines.push_back(p);
      lineIds.push_back(entry.value(QStringLiteral("id")).toString());
    }
    auto transformer = [&](const auto &t, std::size_t a, std::size_t b) {
      auto p = DP::Ph1::Transformer::make(t.Name, Logger::Level::off);
      p->setParameters(t.VoltageLVSide, t.VoltageHVSide, t.RatedPower, t.Ratio,
                       0.0, t.Resistance, t.Inductance);
      p->connect({n[a], n[b]});
      c.push_back(p);
    };
    transformer(d.transf14, 0, 3);
    transformer(d.transf27, 1, 6);
    transformer(d.transf39, 2, 8);
    for (const QVariant &value :
         configuration.value(QStringLiteral("extraTransformers")).toList()) {
      const QVariantMap entry = value.toMap();
      QString fromId = entry.value(QStringLiteral("from")).toString().toUpper(),
              toId = entry.value(QStringLiteral("to")).toString().toUpper();
      if (fromId.startsWith(QStringLiteral("BUS")))
        fromId.remove(0, 3);
      if (toId.startsWith(QStringLiteral("BUS")))
        toId.remove(0, 3);
      bool fromOk = false, toOk = false;
      const int from = fromId.toInt(&fromOk), to = toId.toInt(&toOk);
      if (!fromOk || !toOk || from < 1 ||
          static_cast<std::size_t>(from) > busCount || to < 1 ||
          static_cast<std::size_t>(to) > busCount || from == to)
        throw std::invalid_argument("An IEEE 9-bus transformer must connect "
                                    "two different existing buses.");
      const Real vFrom = busBaseVoltages[static_cast<std::size_t>(from - 1)],
                 vTo = busBaseVoltages[static_cast<std::size_t>(to - 1)];
      auto p = DP::Ph1::Transformer::make(
          entry.value(QStringLiteral("id")).toString().toStdString(),
          Logger::Level::off);
      p->setParameters(
          vFrom, vTo, 100e6, vFrom / vTo, 0.0,
          entry.value(QStringLiteral("resistanceOhm"), d.transf14.Resistance)
              .toDouble(),
          entry.value(QStringLiteral("inductanceH"), d.transf14.Inductance)
              .toDouble());
      p->connect({n[static_cast<std::size_t>(from - 1)],
                  n[static_cast<std::size_t>(to - 1)]});
      c.push_back(p);
    }
    SystemTopology system(d.nomFreq, SystemNodeList(n.begin(), n.end()), c);
    system.initWithPowerflow(pfSystem, Domain::DP);
    auto logger = DataLogger::make(name);
    logger->logAttribute("voltage", n[plotIndex]->attribute("v"));
    int plotLineIndex = lineIds.indexOf(selectedLine);
    if (plotLineIndex < 0) {
      plotLineIndex = 0;
      selectedLine = lineIds.front();
    }
    logger->logAttribute(
        "current",
        lines[static_cast<std::size_t>(plotLineIndex)]->attribute("i_intf"));
    logger->logAttribute("p5", loads[0]->mActivePower);
    logger->logAttribute("q5", loads[0]->mReactivePower);
    logger->logAttribute("p6", loads[1]->mActivePower);
    logger->logAttribute("q6", loads[1]->mReactivePower);
    logger->logAttribute("p8", loads[2]->mActivePower);
    logger->logAttribute("q8", loads[2]->mReactivePower);
    for (qsizetype i = 0; i < extraLoads.size(); ++i) {
      const auto suffix = std::to_string(i + 1);
      logger->logAttribute(
          "pextra" + suffix,
          loads[static_cast<std::size_t>(i) + 3]->mActivePower);
      logger->logAttribute(
          "qextra" + suffix,
          loads[static_cast<std::size_t>(i) + 3]->mReactivePower);
    }
    Simulation sim(name, Logger::Level::off);
    sim.setSystem(system);
    sim.setDomain(Domain::DP);
    sim.setSolverType(Solver::Type::MNA);
    sim.setTimeStep(step);
    sim.setFinalTime(duration);
    sim.addLogger(logger);
    sim.start();
    for (std::size_t i = 0; i < stepCount && !(stop && stop->load()); ++i) {
      sim.next();
      reportProgress(i + 1);
    }
    sim.stop();
    resultPath =
        QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) +
        "/results/" + QString::fromStdString(name) + ".csv";
  } else {
    std::vector<EMT::SimNode::Ptr> n(busCount);
    for (std::size_t i = 0; i < n.size(); ++i)
      n[i] = EMT::SimNode::make("BUS" + std::to_string(i + 1), PhaseType::ABC);
    SystemComponentList c;
    std::vector<std::shared_ptr<EMT::Ph3::SynchronGeneratorIdeal>> gens;
    auto gen = [&](const auto &g, std::size_t i) {
      auto p =
          EMT::Ph3::SynchronGeneratorIdeal::make(g.Name, Logger::Level::off);
      p->connect({n[i]});
      c.push_back(p);
      gens.push_back(p);
    };
    gen(d.gen1, 0);
    gen(d.gen2, 1);
    gen(d.gen3, 2);
    std::vector<std::shared_ptr<EMT::Ph3::RXLoad>> loads;
    auto load = [&](const auto &l, std::size_t i) {
      auto p = EMT::Ph3::RXLoad::make(l.Name, Logger::Level::off);
      p->setParameters(Math::singlePhasePowerToThreePhase(l.RealPower),
                       Math::singlePhasePowerToThreePhase(l.ReactivePower),
                       l.BaseVoltage);
      p->connect({n[i]});
      c.push_back(p);
      loads.push_back(p);
    };
    load(d.load5, 4);
    load(d.load6, 5);
    load(d.load8, 7);
    for (const QVariant &value : extraLoads) {
      const QVariantMap entry = value.toMap();
      QString id = entry.value(QStringLiteral("bus")).toString().toUpper();
      if (id.startsWith(QStringLiteral("BUS")))
        id.remove(0, 3);
      bool ok = false;
      const int bus = id.toInt(&ok);
      if (!ok || bus < 1 || static_cast<std::size_t>(bus) > busCount)
        throw std::invalid_argument(
            "IEEE 9-bus PQ load refers to a missing bus.");
      auto p = EMT::Ph3::RXLoad::make(
          entry.value(QStringLiteral("id")).toString().toStdString(),
          Logger::Level::off);
      p->setParameters(
          Math::singlePhasePowerToThreePhase(
              entry.value(QStringLiteral("activePowerMw"), 10.0).toDouble() *
              1e6),
          Math::singlePhasePowerToThreePhase(
              entry.value(QStringLiteral("reactivePowerMvar"), 5.0).toDouble() *
              1e6),
          busBaseVoltages[static_cast<std::size_t>(bus - 1)]);
      p->connect({n[static_cast<std::size_t>(bus - 1)]});
      c.push_back(p);
      loads.push_back(p);
    }
    std::vector<std::shared_ptr<EMT::Ph3::PiLine>> lines;
    QStringList lineIds;
    auto line = [&](const auto &l, std::size_t a, std::size_t b) {
      auto p = EMT::Ph3::PiLine::make(l.Name, Logger::Level::off);
      p->setParameters(Math::singlePhaseParameterToThreePhase(l.Resistance),
                       Math::singlePhaseParameterToThreePhase(l.Inductance),
                       Math::singlePhaseParameterToThreePhase(l.Capacitance),
                       Math::singlePhaseParameterToThreePhase(l.Conductance));
      p->connect({n[a], n[b]});
      c.push_back(p);
      lines.push_back(p);
      lineIds.push_back(QString::fromStdString(l.Name));
    };
    line(d.line54, 4, 3);
    line(d.line64, 5, 3);
    line(d.line75, 6, 4);
    line(d.line96, 8, 5);
    line(d.line78, 6, 7);
    line(d.line89, 7, 8);
    for (const QVariant &value :
         configuration.value(QStringLiteral("extraLines")).toList()) {
      const QVariantMap entry = value.toMap();
      QString fromId = entry.value(QStringLiteral("from")).toString().toUpper(),
              toId = entry.value(QStringLiteral("to")).toString().toUpper();
      if (fromId.startsWith(QStringLiteral("BUS")))
        fromId.remove(0, 3);
      if (toId.startsWith(QStringLiteral("BUS")))
        toId.remove(0, 3);
      bool fromOk = false, toOk = false;
      const int from = fromId.toInt(&fromOk), to = toId.toInt(&toOk);
      if (!fromOk || !toOk || from < 4 ||
          static_cast<std::size_t>(from) > busCount || to < 4 ||
          static_cast<std::size_t>(to) > busCount || from == to)
        throw std::invalid_argument(
            "An IEEE 9-bus PiLine must connect two different 230 kV buses.");
      auto p = EMT::Ph3::PiLine::make(
          entry.value(QStringLiteral("id")).toString().toStdString(),
          Logger::Level::off);
      p->setParameters(
          Math::singlePhaseParameterToThreePhase(
              entry.value(QStringLiteral("resistanceOhm"), 0.05).toDouble()),
          Math::singlePhaseParameterToThreePhase(
              entry.value(QStringLiteral("inductanceH"), 0.1).toDouble()),
          Math::singlePhaseParameterToThreePhase(
              entry.value(QStringLiteral("capacitanceF"), 0.1e-6).toDouble()));
      p->connect({n[static_cast<std::size_t>(from - 1)],
                  n[static_cast<std::size_t>(to - 1)]});
      c.push_back(p);
      lines.push_back(p);
      lineIds.push_back(entry.value(QStringLiteral("id")).toString());
    }
    auto transformer = [&](const auto &t, std::size_t a, std::size_t b) {
      auto p = EMT::Ph3::Transformer::make(t.Name, Logger::Level::off);
      p->setParameters(t.VoltageLVSide, t.VoltageHVSide, t.RatedPower, t.Ratio,
                       0.0,
                       Math::singlePhaseParameterToThreePhase(t.Resistance),
                       Math::singlePhaseParameterToThreePhase(t.Inductance));
      p->connect({n[a], n[b]});
      c.push_back(p);
    };
    transformer(d.transf14, 0, 3);
    transformer(d.transf27, 1, 6);
    transformer(d.transf39, 2, 8);
    for (const QVariant &value :
         configuration.value(QStringLiteral("extraTransformers")).toList()) {
      const QVariantMap entry = value.toMap();
      QString fromId = entry.value(QStringLiteral("from")).toString().toUpper(),
              toId = entry.value(QStringLiteral("to")).toString().toUpper();
      if (fromId.startsWith(QStringLiteral("BUS")))
        fromId.remove(0, 3);
      if (toId.startsWith(QStringLiteral("BUS")))
        toId.remove(0, 3);
      bool fromOk = false, toOk = false;
      const int from = fromId.toInt(&fromOk), to = toId.toInt(&toOk);
      if (!fromOk || !toOk || from < 1 ||
          static_cast<std::size_t>(from) > busCount || to < 1 ||
          static_cast<std::size_t>(to) > busCount || from == to)
        throw std::invalid_argument("An IEEE 9-bus transformer must connect "
                                    "two different existing buses.");
      const Real vFrom = busBaseVoltages[static_cast<std::size_t>(from - 1)],
                 vTo = busBaseVoltages[static_cast<std::size_t>(to - 1)];
      auto p = EMT::Ph3::Transformer::make(
          entry.value(QStringLiteral("id")).toString().toStdString(),
          Logger::Level::off);
      p->setParameters(
          vFrom, vTo, 100e6, vFrom / vTo, 0.0,
          Math::singlePhaseParameterToThreePhase(
              entry
                  .value(QStringLiteral("resistanceOhm"), d.transf14.Resistance)
                  .toDouble()),
          Math::singlePhaseParameterToThreePhase(
              entry.value(QStringLiteral("inductanceH"), d.transf14.Inductance)
                  .toDouble()));
      p->connect({n[static_cast<std::size_t>(from - 1)],
                  n[static_cast<std::size_t>(to - 1)]});
      c.push_back(p);
    }
    SystemTopology system(d.nomFreq, SystemNodeList(n.begin(), n.end()), c);
    system.initWithPowerflow(pfSystem, Domain::EMT);
    auto logger = DataLogger::make(name);
    logger->logAttribute("voltage", n[plotIndex]->attribute("v"));
    int plotLineIndex = lineIds.indexOf(selectedLine);
    if (plotLineIndex < 0) {
      plotLineIndex = 0;
      selectedLine = lineIds.front();
    }
    logger->logAttribute(
        "current",
        lines[static_cast<std::size_t>(plotLineIndex)]->attribute("i_intf"));
    logger->logAttribute("p5", loads[0]->mActivePower);
    logger->logAttribute("q5", loads[0]->mReactivePower);
    logger->logAttribute("p6", loads[1]->mActivePower);
    logger->logAttribute("q6", loads[1]->mReactivePower);
    logger->logAttribute("p8", loads[2]->mActivePower);
    logger->logAttribute("q8", loads[2]->mReactivePower);
    for (qsizetype i = 0; i < extraLoads.size(); ++i) {
      const auto suffix = std::to_string(i + 1);
      logger->logAttribute(
          "pextra" + suffix,
          loads[static_cast<std::size_t>(i) + 3]->mActivePower);
      logger->logAttribute(
          "qextra" + suffix,
          loads[static_cast<std::size_t>(i) + 3]->mReactivePower);
    }
    logger->logAttribute("frequency", gens.front()->attribute("f_src"));
    Simulation sim(name, Logger::Level::off);
    sim.setSystem(system);
    sim.setDomain(Domain::EMT);
    sim.setSolverType(Solver::Type::MNA);
    sim.setTimeStep(step);
    sim.setFinalTime(duration);
    sim.addLogger(logger);
    sim.start();
    for (std::size_t i = 0; i < stepCount && !(stop && stop->load()); ++i) {
      sim.next();
      reportProgress(i + 1);
    }
    sim.stop();
    resultPath =
        QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) +
        "/results/" + QString::fromStdString(name) + ".csv";
  }
  const CsvData data = readCsv(resultPath);
  QVariantList time = column(data, QStringLiteral("time"));
  QVariantList voltage, current;
  if (dp) {
    const auto vr = column(data, "voltage.re"), vi = column(data, "voltage.im");
    const auto ir = column(data, "current.re"), ii = column(data, "current.im");
    for (qsizetype i = 0; i < vr.size(); ++i) {
      voltage.push_back(std::hypot(vr[i].toDouble(), vi[i].toDouble()));
      current.push_back(std::hypot(ir[i].toDouble(), ii[i].toDouble()));
    }
  } else {
    voltage = column(data, "voltage_0");
    current = column(data, "current_0");
  }
  QVariantList active, reactive;
  for (const QString &suffix :
       {QStringLiteral("5"), QStringLiteral("6"), QStringLiteral("8")}) {
    const QString phase = dp ? QString{} : QStringLiteral("_0_0");
    const auto p = column(data, "p" + suffix + phase),
               q = column(data, "q" + suffix + phase);
    if (active.isEmpty()) {
      active = p;
      reactive = q;
    } else
      for (qsizetype i = 0; i < p.size(); ++i) {
        active[i] = active[i].toDouble() + p[i].toDouble();
        reactive[i] = reactive[i].toDouble() + q[i].toDouble();
      }
  }
  for (qsizetype i = 0; i < extraLoads.size(); ++i) {
    const QString suffix = QString::number(i + 1),
                  phase = dp ? QString{} : QStringLiteral("_0_0");
    const auto p = column(data, "pextra" + suffix + phase),
               q = column(data, "qextra" + suffix + phase);
    for (qsizetype j = 0; j < p.size(); ++j) {
      active[j] = active[j].toDouble() + p[j].toDouble();
      reactive[j] = reactive[j].toDouble() + q[j].toDouble();
    }
  }
  for (qsizetype i = 0; i < active.size(); ++i) {
    active[i] = active[i].toDouble() / 1e6;
    reactive[i] = reactive[i].toDouble() / 1e6;
  }
  QVariantList frequency;
  if (!dp)
    frequency = column(data, "frequency");
  else {
    frequency.reserve(time.size());
    for (qsizetype i = 0; i < time.size(); ++i)
      frequency.push_back(d.nomFreq);
  }
  return {{"mode", mode},
          {"caseName", "IEEE 9-bus power system"},
          {"time", time},
          {"voltage", voltage},
          {"current", current},
          {"activePower", active},
          {"reactivePower", reactive},
          {"frequency", frequency},
          {"sampleCount", time.size()},
          {"plotBusName", plotBusName},
          {"plotLineName", selectedLine},
          {"cancelled", stop && stop->load()}};
}
} // namespace

QVariantMap
DpsimIeee9Runner::run(const QString &mode, const QVariantMap &configuration,
                      const std::shared_ptr<std::atomic_bool> &stopRequested,
                      const std::function<void(double)> &progress) const {
  Q_UNUSED(configuration);
  Q_UNUSED(stopRequested);
  Q_UNUSED(progress);
  if (mode == QStringLiteral("DP") || mode == QStringLiteral("EMT"))
    throw std::invalid_argument(
        "The built-in IEEE 9-bus dynamic model still uses conventional "
        "components. Dynamic simulation is unavailable until it is migrated "
        "to registered three-phase SSN models.");
  throw std::invalid_argument("Unknown IEEE 9-bus dynamic mode.");
}
