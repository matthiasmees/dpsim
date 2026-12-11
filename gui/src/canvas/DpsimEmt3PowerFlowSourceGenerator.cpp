// SPDX-License-Identifier: MPL-2.0

#include "DpsimEmt3PowerFlowSourceGenerator.h"

#include "DpsimCanvasCaseSupport.h"
#include "DpsimEmt3SourceFormatting.h"

#include <QtGlobal>

namespace DpsimEmt3PowerFlowSourceGenerator {

QString generate(const DpsimEmt3CaseModel::Network &network, double frequency,
                 double timeStep, double nominalVoltage, double sourceVoltage,
                 const QString &slackGeneratorId) {
  QString source;
  const auto &buses = network.buses;
  const auto &sources = network.sources;
  const auto &generators = network.pvGenerators;
  const auto &inverters = network.pqInverters;
  const auto &branches = network.lines;
  const auto &loads = network.loads;
  const auto &shunts = network.shunts;
  const auto &piecewiseInductors = network.piecewiseInductors;
  const auto &ssnPassives = network.ssnPassives;
  const auto &busVariables = network.busVariables;
  const auto &busNominalVoltages = network.busNominalVoltages;
  using DpsimCanvasCaseSupport::pccPowerFromFilterPowerReference;
  using DpsimEmt3CaseModel::Bus;
  using DpsimEmt3CaseModel::Component;
  using DpsimEmt3SourceFormatting::cppString;
  using DpsimEmt3SourceFormatting::number;
  using DpsimEmt3SourceFormatting::safeId;
  const auto pfTerminal = [&busVariables](const Component &component,
                                          int port) {
    const QString bus = component.connections.value(port);
    return bus.isEmpty() ? QStringLiteral("SP::SimNode::GND")
                         : busVariables.at(bus) + QStringLiteral("PF");
  };
  for (const Bus &bus : buses)
    source +=
        QStringLiteral(
            "  auto %1PF = SimNode<Complex>::make(%2, PhaseType::Single);\n")
            .arg(bus.variable, cppString(bus.id));
  source += QLatin1Char('\n');
  if (!sources.empty())
    source += QStringLiteral(
                  "  auto sourcePF = SP::Ph1::NetworkInjection::make(%1);\n"
                  "  sourcePF->setParameters(sourceVoltageRms);\n"
                  "  sourcePF->setBaseVoltage(%2);\n"
                  "  sourcePF->modifyPowerFlowBusType(PowerflowBusType::VD);\n"
                  "  sourcePF->connect({%3PF});\n")
                  .arg(cppString(sources.front().id), number(sourceVoltage),
                       busVariables.at(sources.front().connections.front()));
  for (const Component &generator : generators) {
    const QString variable = safeId(generator.id);
    const double rated =
        generator.parameters
            .value(QStringLiteral("ratedApparentPowerVA"), 100000.0)
            .toDouble();
    const double active =
        generator.parameters.value(QStringLiteral("activePowerW"), 30000.0)
            .toDouble();
    const double busVoltage =
        busNominalVoltages.at(generator.connections.front());
    const QString requestedRole =
        generator.parameters
            .value(QStringLiteral("powerFlowRole"), QStringLiteral("PV"))
            .toString();
    const QString generatorBusType =
        !slackGeneratorId.isEmpty() && generator.id == slackGeneratorId
            ? QStringLiteral("VD")
            : (requestedRole == QStringLiteral("PQ") ? QStringLiteral("PQ")
                                                     : QStringLiteral("PV"));
    const double voltage =
        generator.parameters.value(QStringLiteral("voltageV"), busVoltage)
            .toDouble();
    source +=
        QStringLiteral("  auto %1PF = SP::Ph1::SynchronGenerator::make(%2);\n")
            .arg(variable, cppString(generator.id));
    source +=
        QStringLiteral(
            "  %1PF->setParameters(%2, %5, %3, %4, PowerflowBusType::%6);\n"
            "  %1PF->setBaseVoltage(%5);\n"
            "  %1PF->modifyPowerFlowBusType(PowerflowBusType::%6);\n"
            "  %1PF->connect({%7PF});\n")
            .arg(variable, number(rated), number(active), number(voltage),
                 number(busVoltage), generatorBusType,
                 busVariables.at(generator.connections.front()));
  }
  for (const Component &inverter : inverters) {
    const QString variable = safeId(inverter.id);
    const double active =
        inverter.parameters.value(QStringLiteral("activePowerW"), 10000.0)
            .toDouble();
    const double reactive =
        inverter.parameters.value(QStringLiteral("reactivePowerVar"), 5000.0)
            .toDouble();
    const double busVoltage =
        busNominalVoltages.at(inverter.connections.front());
    double pPcc = active;
    double qPcc = reactive;
    if (inverter.kind == QStringLiteral("vsi-state-space")) {
      const double couplingResistance =
          inverter.parameters
              .value(QStringLiteral("couplingResistanceOhm"), 0.2)
              .toDouble();
      pccPowerFromFilterPowerReference(active, reactive, busVoltage,
                                       couplingResistance, pPcc, qPcc);
    }
    source +=
        QStringLiteral("  auto %1PF = SP::Ph1::Load::make(%2);\n"
                       "  %1PF->setParameters(%3, %4, %5);\n"
                       "  %1PF->modifyPowerFlowBusType(PowerflowBusType::PQ);\n"
                       "  %1PF->connect({%6PF});\n")
            .arg(variable, cppString(inverter.id + QStringLiteral("_PF")),
                 number(-pPcc), number(-qPcc), number(busVoltage),
                 busVariables.at(inverter.connections.front()));
  }
  for (const Component &line : branches) {
    const QString variable = safeId(line.id);
    if (line.kind == QStringLiteral("transformer") ||
        line.kind == QStringLiteral("ssn-transformer")) {
      const double primary =
          line.parameters
              .value(QStringLiteral("nominalVoltagePrimaryV"), nominalVoltage)
              .toDouble();
      const double secondary =
          line.parameters
              .value(QStringLiteral("nominalVoltageSecondaryV"), nominalVoltage)
              .toDouble();
      const double rated =
          line.parameters.value(QStringLiteral("ratedPowerVA"), 100000.0)
              .toDouble();
      const double ratio =
          line.parameters.value(QStringLiteral("ratioAbs"), primary / secondary)
              .toDouble();
      const double phase =
          line.parameters.value(QStringLiteral("phaseShiftRad"), 0.0)
              .toDouble();
      const double resistance =
          line.parameters.value(QStringLiteral("resistanceOhm"), 0.01)
              .toDouble();
      const double inductance =
          line.parameters.value(QStringLiteral("inductanceH"), 0.1e-3)
              .toDouble();
      source +=
          QStringLiteral("  auto %1PF = SP::Ph1::Transformer::make(%2, %2, "
                         "Logger::Level::off, true);\n"
                         "  %1PF->setParameters(%3, %4, %5, %6, %7, %8, %9);\n"
                         "  %1PF->setBaseVoltage(%10);\n"
                         "  %1PF->connect({%11, %12});\n")
              .arg(variable, cppString(line.id), number(primary),
                   number(secondary), number(rated), number(ratio),
                   number(phase), number(resistance), number(inductance),
                   number(qMax(primary, secondary)), pfTerminal(line, 0),
                   pfTerminal(line, 1));
      continue;
    }
    double resistance = 0.01;
    double inductance = 0.1e-3;
    double capacitance = 0.0;
    if (line.kind == QStringLiteral("resistor") ||
        line.kind == QStringLiteral("series-resistor")) {
      resistance = line.parameters.value(QStringLiteral("resistanceOhm"), 10.0)
                       .toDouble();
      inductance = 0.0;
    } else if (line.kind == QStringLiteral("inductor")) {
      resistance = 0.0;
      inductance =
          line.parameters.value(QStringLiteral("inductanceH"), 0.01).toDouble();
    } else if (line.kind == QStringLiteral("capacitor")) {
      const double c =
          line.parameters.value(QStringLiteral("capacitanceF"), 1e-6)
              .toDouble();
      const double omega = 2.0 * 3.14159265358979323846 * frequency;
      inductance = -1.0 / (omega * omega * c);
    } else if (line.kind == QStringLiteral("series-switch") ||
               line.kind == QStringLiteral("switch")) {
      const bool closed =
          line.parameters.value(QStringLiteral("closed"), true).toBool();
      resistance = line.parameters
                       .value(closed ? QStringLiteral("closedResistanceOhm")
                                     : QStringLiteral("openResistanceOhm"),
                              closed ? 1e-3 : 1e6)
                       .toDouble();
      inductance = 0.0;
    } else {
      const bool ssnRlc = line.kind == QStringLiteral("ssn-rlc");
      resistance =
          line.parameters
              .value(QStringLiteral("resistanceOhm"), ssnRlc ? 10.0 : 0.01)
              .toDouble();
      inductance =
          line.parameters
              .value(QStringLiteral("inductanceH"), ssnRlc ? 0.05 : 0.1e-3)
              .toDouble();
      if (line.kind == QStringLiteral("ssn-rlc")) {
        const double omega = 2.0 * 3.14159265358979323846 * frequency;
        const double capacitance =
            line.parameters.value(QStringLiteral("capacitanceF"), 15e-6)
                .toDouble();
        inductance -= 1.0 / (omega * omega * capacitance);
      }
      if (line.kind == QStringLiteral("pi-line") ||
          line.kind == QStringLiteral("ssn-pi-line"))
        capacitance =
            line.parameters.value(QStringLiteral("capacitanceF"), 1e-6)
                .toDouble();
      else if (line.kind == QStringLiteral("half-decoupling-line")) {
        resistance = line.parameters.value(QStringLiteral("resistanceOhm"), 0.5)
                         .toDouble();
        inductance = line.parameters.value(QStringLiteral("inductanceH"), 0.01)
                         .toDouble();
        capacitance =
            line.parameters.value(QStringLiteral("capacitanceF"), 1e-4)
                .toDouble();
      }
    }
    source += QStringLiteral("  auto %1PF = SP::Ph1::PiLine::make(%2);\n")
                  .arg(variable, cppString(line.id));
    source += QStringLiteral("  %1PF->setParameters(%2, %3, %4, 1e-6);\n")
                  .arg(variable, number(resistance), number(inductance),
                       number(capacitance));
    const QString referenceBus = line.connections.value(0).isEmpty()
                                     ? line.connections.value(1)
                                     : line.connections.value(0);
    source += QStringLiteral("  %1PF->setBaseVoltage(%2);\n")
                  .arg(variable, number(busNominalVoltages.at(referenceBus)));
    source += QStringLiteral("  %1PF->connect({%2, %3});\n")
                  .arg(variable, pfTerminal(line, 0), pfTerminal(line, 1));
  }
  for (const Component &load : loads) {
    const QString variable = safeId(load.id);
    const double active =
        load.parameters.value(QStringLiteral("activePowerW"), 30000.0)
            .toDouble();
    const double reactive =
        load.parameters.value(QStringLiteral("reactivePowerVar"), 15000.0)
            .toDouble();
    source += QStringLiteral("  auto %1PF = SP::Ph1::Load::make(%2);\n")
                  .arg(variable, cppString(load.id));
    source += QStringLiteral("  %1PF->setParameters(%2, %3, %4);\n")
                  .arg(variable, number(active), number(reactive),
                       number(busNominalVoltages.at(load.connections.front())));
    source += QStringLiteral(
                  "  %1PF->modifyPowerFlowBusType(PowerflowBusType::PQ);\n")
                  .arg(variable);
    source += QStringLiteral("  %1PF->connect({%2PF});\n")
                  .arg(variable, busVariables.at(load.connections.front()));
  }
  for (const Component &shunt : shunts) {
    const QString variable = safeId(shunt.id);
    const double conductance =
        shunt.parameters.value(QStringLiteral("conductanceS"), 1e-6).toDouble();
    const double susceptance =
        shunt.parameters.value(QStringLiteral("susceptanceS"), 0.0).toDouble();
    source += QStringLiteral("  auto %1PF = SP::Ph1::Shunt::make(%2);\n")
                  .arg(variable, cppString(shunt.id));
    source +=
        QStringLiteral("  %1PF->setParameters(%2, %3);\n"
                       "  %1PF->setBaseVoltage(%5);\n"
                       "  %1PF->connect({%4PF});\n")
            .arg(variable, number(conductance), number(susceptance),
                 busVariables.at(shunt.connections.front()),
                 number(busNominalVoltages.at(shunt.connections.front())));
  }
  for (const Component &inductor : piecewiseInductors) {
    const QString variable = safeId(inductor.id);
    const double inductance =
        inductor.parameters.value(QStringLiteral("inductanceH"), 0.01)
            .toDouble();
    const double omega = 2.0 * 3.14159265358979323846 * frequency;
    source +=
        QStringLiteral("  auto %1PF = SP::Ph1::Shunt::make(%2);\n"
                       "  %1PF->setParameters(0.0, %3);\n"
                       "  %1PF->setBaseVoltage(%4);\n"
                       "  %1PF->connect({%5PF});\n")
            .arg(variable, cppString(inductor.id),
                 number(-1.0 / (omega * inductance)),
                 number(busNominalVoltages.at(inductor.connections.front())),
                 busVariables.at(inductor.connections.front()));
  }
  for (const Component &passive : ssnPassives) {
    const QString variable = safeId(passive.id);
    const bool capacitor = passive.kind == QStringLiteral("ssn-capacitor");
    const double value = passive.parameters
                             .value(capacitor ? QStringLiteral("capacitanceF")
                                              : QStringLiteral("inductanceH"),
                                    capacitor ? 10e-6 : 0.5)
                             .toDouble();
    const double omega = 2.0 * 3.14159265358979323846 * frequency;
    const double susceptance =
        capacitor ? omega * value : -1.0 / (omega * value);
    source +=
        QStringLiteral("  auto %1PF = SP::Ph1::Shunt::make(%2);\n"
                       "  %1PF->setParameters(0.0, %3);\n"
                       "  %1PF->setBaseVoltage(%4);\n"
                       "  %1PF->connect({%5PF});\n")
            .arg(variable, cppString(passive.id), number(susceptance),
                 number(busNominalVoltages.at(passive.connections.front())),
                 busVariables.at(passive.connections.front()));
  }
  source += QStringLiteral("\n  SystemComponentList componentsPF;\n");
  if (!sources.empty())
    source += QStringLiteral("  componentsPF.push_back(sourcePF);\n");
  for (const Component &line : branches)
    source += QStringLiteral("  componentsPF.push_back(%1PF);\n")
                  .arg(safeId(line.id));
  for (const Component &load : loads)
    source += QStringLiteral("  componentsPF.push_back(%1PF);\n")
                  .arg(safeId(load.id));
  for (const Component &shunt : shunts)
    source += QStringLiteral("  componentsPF.push_back(%1PF);\n")
                  .arg(safeId(shunt.id));
  for (const Component &inductor : piecewiseInductors)
    source += QStringLiteral("  componentsPF.push_back(%1PF);\n")
                  .arg(safeId(inductor.id));
  for (const Component &passive : ssnPassives)
    source += QStringLiteral("  componentsPF.push_back(%1PF);\n")
                  .arg(safeId(passive.id));
  for (const Component &generator : generators)
    source += QStringLiteral("  componentsPF.push_back(%1PF);\n")
                  .arg(safeId(generator.id));
  for (const Component &inverter : inverters)
    source += QStringLiteral("  componentsPF.push_back(%1PF);\n")
                  .arg(safeId(inverter.id));
  source += QStringLiteral(
      "  auto systemPF = SystemTopology(frequency, SystemNodeList{");
  for (std::size_t i = 0; i < buses.size(); ++i) {
    if (i)
      source += QStringLiteral(", ");
    source += buses[i].variable + QStringLiteral("PF");
  }
  source += QStringLiteral(
      "}, componentsPF);\n"
      "  Simulation simPF(\"Canvas_PF_Init\", Logger::Level::off);\n"
      "  simPF.setSystem(systemPF);\n"
      "  simPF.setDomain(Domain::SP);\n"
      "  simPF.setSolverType(Solver::Type::NRP);\n"
      "  "
      "simPF.setSolverAndComponentBehaviour(Solver::Behaviour::Initialization);"
      "\n"
      "  simPF.doInitFromNodesAndTerminals(true);\n"
      "  simPF.setTimeStep(timeStep);\n"
      "  simPF.setFinalTime(timeStep * 2.0);\n"
      "  simPF.run();\n\n");

  for (const Bus &bus : buses) {
    source +=
        QStringLiteral("  const Complex %1Phasor = %1PF->voltage()(0, 0);\n"
                       "  auto %1EMT = EMT::SimNode::make(%2, PhaseType::ABC,\n"
                       "      std::vector<Complex>{%1Phasor, %1Phasor * "
                       "SHIFT_TO_PHASE_B, %1Phasor * SHIFT_TO_PHASE_C});\n")
            .arg(bus.variable, cppString(bus.id));
  }
  return source;
}

} // namespace DpsimEmt3PowerFlowSourceGenerator
