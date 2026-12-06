// SPDX-License-Identifier: MPL-2.0

#include "DpsimEmt3RuntimeSourceGenerator.h"

#include "DpsimEmt3EventSourceGenerator.h"
#include "DpsimEmt3SourceFormatting.h"
#include "SimulationEventSupport.h"

namespace DpsimEmt3RuntimeSourceGenerator {

Result generate(const DpsimEmt3CaseModel::Network &network,
                const QVariantList &events, double duration, double timeStep) {
  Result result;
  const auto &buses = network.buses;
  const auto &sources = network.sources;
  const auto &pvGenerators = network.pvGenerators;
  const auto &pqInverters = network.pqInverters;
  const auto &lines = network.lines;
  const auto &loads = network.loads;
  const auto &shunts = network.shunts;
  const auto &piecewiseInductors = network.piecewiseInductors;
  const auto &ssnPassives = network.ssnPassives;
  using DpsimEmt3CaseModel::Bus;
  using DpsimEmt3CaseModel::Component;
  using DpsimEmt3SourceFormatting::cppString;
  using DpsimEmt3SourceFormatting::safeId;
  result.source += QStringLiteral("\n  SystemComponentList componentsEMT;\n");
  if (!sources.empty())
    result.source += QStringLiteral("  componentsEMT.push_back(sourceEMT);\n");
  for (const Component &line : lines) {
    result.source += QStringLiteral("  componentsEMT.push_back(%1EMT);\n")
                         .arg(safeId(line.id));
    if (line.kind == QStringLiteral("half-decoupling-line"))
      result.source += QStringLiteral("  componentsEMT.push_back(%1EMT_B);\n")
                           .arg(safeId(line.id));
  }
  for (const Component &load : loads)
    result.source += QStringLiteral("  componentsEMT.push_back(%1EMT);\n")
                         .arg(safeId(load.id));
  for (const Component &shunt : shunts)
    result.source += QStringLiteral("  componentsEMT.push_back(%1EMT);\n")
                         .arg(safeId(shunt.id));
  for (const Component &inductor : piecewiseInductors)
    result.source += QStringLiteral("  componentsEMT.push_back(%1EMT);\n")
                         .arg(safeId(inductor.id));
  for (const Component &passive : ssnPassives)
    result.source += QStringLiteral("  componentsEMT.push_back(%1EMT);\n")
                         .arg(safeId(passive.id));
  for (const Component &generator : pvGenerators)
    result.source += QStringLiteral("  componentsEMT.push_back(%1EMT);\n")
                         .arg(safeId(generator.id));
  for (const Component &inverter : pqInverters)
    result.source += QStringLiteral("  componentsEMT.push_back(%1EMT);\n")
                         .arg(safeId(inverter.id));
  result.source += QStringLiteral(
      "  auto systemEMT = SystemTopology(frequency, SystemNodeList{");
  for (std::size_t i = 0; i < buses.size(); ++i) {
    if (i)
      result.source += QStringLiteral(", ");
    result.source += buses[i].variable + QStringLiteral("EMT");
  }
  result.source += QStringLiteral(
      "}, componentsEMT);\n"
      "  systemEMT.initWithPowerflow(systemPF, Domain::EMT);\n"
      "  Logger::setLogDir(\"logs\");\n"
      "  auto logger = DataLogger::make(String(\"Canvas_EMT\"));\n");
  for (const Bus &bus : buses)
    result.source +=
        QStringLiteral("  logger->logAttribute(%1, %2EMT->attribute(\"v\"));\n")
            .arg(cppString(QStringLiteral("v_") + bus.id), bus.variable);
  if (!sources.empty())
    result.source +=
        QStringLiteral(
            "  logger->logAttribute(%1, sourceEMT->attribute(\"i_intf\"));\n")
            .arg(cppString(QStringLiteral("i_") + sources.front().id));
  for (const Component &line : lines) {
    result.source +=
        QStringLiteral(
            "  logger->logAttribute(%1, %2EMT->attribute(\"i_intf\"));\n")
            .arg(cppString(QStringLiteral("i_") + line.id), safeId(line.id));
    if (line.kind == QStringLiteral("switch") ||
        line.kind == QStringLiteral("series-switch"))
      result.source +=
          QStringLiteral(
              "  logger->logAttribute(%1, %2EMT->attribute(\"is_closed\"));\n")
              .arg(cppString(QStringLiteral("state_") + line.id),
                   safeId(line.id));
    if (line.kind == QStringLiteral("half-decoupling-line"))
      result.source +=
          QStringLiteral(
              "  logger->logAttribute(%1, %2EMT_B->attribute(\"i_intf\"));\n")
              .arg(cppString(QStringLiteral("i_") + line.id +
                             QStringLiteral("_B")),
                   safeId(line.id));
  }
  for (const Component &load : loads) {
    result.source +=
        QStringLiteral(
            "  logger->logAttribute(%1, %2EMT->attribute(\"i_intf\"));\n")
            .arg(cppString(QStringLiteral("i_") + load.id), safeId(load.id));
    if (load.kind == QStringLiteral("pq-load") ||
        load.kind == QStringLiteral("rx-load")) {
      result.source +=
          QStringLiteral(
              "  logger->logAttribute(%1, %2EMT->attribute(\"P\"));\n"
              "  logger->logAttribute(%3, %2EMT->attribute(\"Q\"));\n")
              .arg(cppString(QStringLiteral("p_") + load.id), safeId(load.id),
                   cppString(QStringLiteral("q_") + load.id));
    }
  }
  for (const Component &shunt : shunts)
    result.source +=
        QStringLiteral(
            "  logger->logAttribute(%1, %2EMT->attribute(\"i_intf\"));\n")
            .arg(cppString(QStringLiteral("i_") + shunt.id), safeId(shunt.id));
  for (const Component &inductor : piecewiseInductors)
    result.source +=
        QStringLiteral(
            "  logger->logAttribute(%1, %2EMT->attribute(\"i_intf\"));\n")
            .arg(cppString(QStringLiteral("i_") + inductor.id),
                 safeId(inductor.id));
  for (const Component &passive : ssnPassives)
    result.source +=
        QStringLiteral(
            "  logger->logAttribute(%1, %2EMT->attribute(\"i_intf\"));\n")
            .arg(cppString(QStringLiteral("i_") + passive.id),
                 safeId(passive.id));
  for (const Component &generator : pvGenerators)
    result.source +=
        QStringLiteral(
            "  logger->logAttribute(%1, %2EMT->attribute(\"i_intf\"));\n")
            .arg(cppString(QStringLiteral("i_") + generator.id),
                 safeId(generator.id));
  for (const Component &generator : pvGenerators) {
    if (generator.kind == QStringLiteral("ssn-gfm")) {
      result.source +=
          QStringLiteral(
              "  logger->logAttribute(%1, %2EMT->attribute(\"p_inst\"));\n"
              "  logger->logAttribute(%3, %2EMT->attribute(\"q_inst\"));\n")
              .arg(cppString(QStringLiteral("p_") + generator.id),
                   safeId(generator.id),
                   cppString(QStringLiteral("q_") + generator.id));
      continue;
    }
    if (!SimulationEventSupport::supportsGeneratedEmtMechanicalPowerSetpoint(
            generator.kind))
      continue;
    const QString attribute =
        SimulationEventSupport::generatedEmtMechanicalPowerAttribute(
            generator.kind);
    result.source +=
        QStringLiteral("  logger->logAttribute(%1, %2EMT->%3);\n")
            .arg(cppString(QStringLiteral("p_mech_") + generator.id),
                 safeId(generator.id), attribute);
  }
  for (const Component &inverter : pqInverters)
    result.source +=
        QStringLiteral(
            "  logger->logAttribute(%1, %2EMT->attribute(\"i_intf\"));\n")
            .arg(cppString(QStringLiteral("i_") + inverter.id),
                 safeId(inverter.id));
  result.source +=
      QStringLiteral("\n  Simulation sim(\"Canvas_EMT\", Logger::Level::off);\n"
                     "  sim.setSystem(systemEMT);\n"
                     "  sim.setDomain(Domain::EMT);\n"
                     "  sim.setSolverType(Solver::Type::MNA);\n"
                     "  sim.setTimeStep(timeStep);\n"
                     "  sim.setFinalTime(finalTime);\n"
                     "  sim.addLogger(logger);\n");

  const DpsimEmt3EventSourceGenerator::Result eventSource =
      DpsimEmt3EventSourceGenerator::generate(events, duration, network);
  result.source += eventSource.source;
  result.errors += eventSource.errors;
  if (!result.errors.isEmpty())
    return result;
  result.source += QStringLiteral(
      "  sim.start();\n"
      "  const Int totalSteps = static_cast<Int>(finalTime / timeStep);\n"
      "  const Int progressStride = std::max<Int>(1, totalSteps / 100);\n"
      "  while (sim.time() < finalTime + DOUBLE_EPSILON) {\n"
      "    sim.next();\n"
      "    if (sim.timeStepCount() % progressStride == 0 ||\n"
      "        sim.time() >= finalTime) {\n"
      "      const Int percent = static_cast<Int>(std::min<Real>(\n"
      "          100.0, 100.0 * sim.time() / finalTime));\n"
      "      std::cout << \"DPsimGUI_PROGRESS=\" << percent << std::endl;\n"
      "    }\n"
      "  }\n"
      "  sim.stop();\n"
      "  std::cout << \"DPsimGUI_PROGRESS=100\" << std::endl;\n"
      "  return 0;\n}\n");

  return result;
}

} // namespace DpsimEmt3RuntimeSourceGenerator
