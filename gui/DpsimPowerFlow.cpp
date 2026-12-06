// SPDX-License-Identifier: MPL-2.0

#include "DpsimPowerFlow.h"
#include "GuiPaths.h"

#include "Examples.h"
#include <DPsim.h>

#include <QDir>
#include <cmath>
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

QString resultDirectory() { return GuiPaths::resultsDirectory(); }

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

  const QString logDirectory = resultDirectory();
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
    const Real angleDeg =
        std::arg(nodes[i]->singleVoltage()) * 180.0 / std::acos(-1.0);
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
