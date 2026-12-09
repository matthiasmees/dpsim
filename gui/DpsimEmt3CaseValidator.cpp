// SPDX-License-Identifier: MPL-2.0

#include "DpsimEmt3CaseValidator.h"

#include "DpsimEmt3BranchValidator.h"

#include "DpsimEmt3GeneratorValidator.h"
#include "DpsimEmt3InverterValidator.h"
#include "DpsimEmt3PassiveLoadValidator.h"
#include "DpsimEmt3TopologyValidator.h"

#include <QSet>
#include <QVariantList>

#include <cmath>
#include <map>
#include <utility>
#include <vector>

namespace {
using DpsimEmt3CaseModel::Bus;
using DpsimEmt3CaseModel::Component;
} // namespace

DpsimEmt3CaseModel::PreparedCase
DpsimEmt3CaseValidator::prepare(const QVariantMap &configuration) {
  DpsimEmt3CaseModel::PreparedCase prepared;
  QStringList errors;
  QStringList warnings;
  const QVariantList busValues =
      configuration.value(QStringLiteral("buses")).toList();
  const QVariantList componentValues =
      configuration.value(QStringLiteral("emt3Components")).toList();
  const double frequency =
      configuration.value(QStringLiteral("frequencyHz"), 50.0).toDouble();
  const double timeStep =
      configuration.value(QStringLiteral("timeStepSeconds"), 50e-6).toDouble();
  const double duration =
      configuration.value(QStringLiteral("simulationTimeSeconds"), 1.0)
          .toDouble();
  const double nominalVoltage =
      configuration.value(QStringLiteral("nominalVoltageV"), 400.0).toDouble();

  if (busValues.isEmpty())
    errors << QStringLiteral(
        "Add at least one bus before running the EMT case.");
  if (!std::isfinite(frequency) || frequency <= 0.0)
    errors << QStringLiteral("Frequency must be greater than zero.");
  if (!std::isfinite(timeStep) || timeStep <= 0.0)
    errors << QStringLiteral("Time step must be greater than zero.");
  if (!std::isfinite(duration) || duration <= 0.0)
    errors << QStringLiteral("Simulation time must be greater than zero.");
  if (!std::isfinite(nominalVoltage) || nominalVoltage <= 0.0)
    errors << QStringLiteral("Nominal voltage must be greater than zero.");

  DpsimEmt3CaseModel::Network network;
  auto &buses = network.buses;
  auto &busVariables = network.busVariables;
  for (const QVariant &value : busValues) {
    const QVariantMap map = value.toMap();
    const QString id = map.value(QStringLiteral("id")).toString();
    if (id.isEmpty() || busVariables.count(id)) {
      errors << QStringLiteral("Bus identifiers must be non-empty and unique.");
      continue;
    }
    const QString variable = QStringLiteral("node%1").arg(buses.size() + 1);
    busVariables[id] = variable;
    buses.push_back({id, variable});
  }

  auto &sources = network.sources;
  auto &pvGenerators = network.pvGenerators;
  auto &pqInverters = network.pqInverters;
  auto &lines = network.lines;
  auto &loads = network.loads;
  auto &shunts = network.shunts;
  auto &piecewiseInductors = network.piecewiseInductors;
  auto &ssnPassives = network.ssnPassives;
  QSet<QString> componentIds;
  std::vector<std::vector<std::size_t>> graph(buses.size());
  std::map<QString, std::size_t> busIndex;
  for (std::size_t i = 0; i < buses.size(); ++i)
    busIndex[buses[i].id] = i;
  for (const QVariant &value : componentValues) {
    const QVariantMap map = value.toMap();
    Component component{map.value(QStringLiteral("id")).toString(),
                        map.value(QStringLiteral("kind")).toString(),
                        {},
                        map.value(QStringLiteral("parameters")).toMap()};
    for (const QVariant &connection :
         map.value(QStringLiteral("connections")).toList())
      component.connections << connection.toString();
    if (component.id.isEmpty() || componentIds.contains(component.id)) {
      errors << QStringLiteral(
          "Component identifiers must be non-empty and unique.");
      continue;
    }
    componentIds.insert(component.id);
    if (DpsimEmt3BranchValidator::validate(component, busIndex, frequency,
                                           timeStep, nominalVoltage, errors,
                                           warnings, lines, graph))
      continue;
    if (DpsimEmt3GeneratorValidator::validate(component, busIndex,
                                              nominalVoltage, errors, warnings,
                                              pvGenerators))
      continue;
    if (DpsimEmt3InverterValidator::validate(component, busIndex, errors,
                                             warnings, pqInverters))
      continue;
    if (DpsimEmt3PassiveLoadValidator::validate(component, busIndex, errors,
                                                warnings, shunts, ssnPassives,
                                                piecewiseInductors, loads))
      continue;
    if (component.kind == QStringLiteral("network-injection") ||
        component.kind == QStringLiteral("voltage-source") ||
        component.kind == QStringLiteral("controlled-voltage-source") ||
        component.kind == QStringLiteral("voltage-source-norton")) {
      if (component.connections.size() != 1 ||
          !busIndex.count(component.connections.value(0))) {
        errors << QStringLiteral(
            "Each source must connect to exactly one existing bus.");
        continue;
      }
      if (component.kind == QStringLiteral("voltage-source-norton")) {
        const double resistance =
            component.parameters.value(QStringLiteral("resistanceOhm"), 0.1)
                .toDouble();
        if (!std::isfinite(resistance) || resistance <= 0.0)
          errors << QStringLiteral(
                        "%1 needs a positive finite Norton source resistance.")
                        .arg(component.id);
      }
      sources.push_back(component);
    } else {
      errors << QStringLiteral("%1 is in the EMT 3-phase library but its C++ "
                               "generator is not enabled yet.")
                    .arg(component.kind);
    }
  }

  const DpsimEmt3TopologyValidator::Result topology =
      DpsimEmt3TopologyValidator::validate(network, graph, nominalVoltage);
  errors += topology.errors;
  warnings += topology.warnings;
  const double sourceVoltage = topology.sourceVoltage;

  prepared.network = std::move(network);
  prepared.frequencyHz = frequency;
  prepared.timeStepSeconds = timeStep;
  prepared.durationSeconds = duration;
  prepared.nominalVoltageV = nominalVoltage;
  prepared.sourceVoltageV = sourceVoltage;
  prepared.slackGeneratorId = topology.slackGeneratorId;
  prepared.errors = errors;
  prepared.warnings = warnings;
  return prepared;
}
