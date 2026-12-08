// SPDX-License-Identifier: MPL-2.0

#include "DpsimEmt3TopologyValidator.h"

#include "DpsimCanvasCaseSupport.h"

#include <QSet>

#include <algorithm>
#include <cmath>
#include <map>
#include <vector>

namespace {
using DpsimCanvasCaseSupport::isTransformerKind;
using DpsimCanvasCaseSupport::pccPowerFromFilterPowerReference;
using DpsimCanvasCaseSupport::selectReferenceGeneratorId;
using DpsimEmt3CaseModel::Bus;
using DpsimEmt3CaseModel::Component;
} // namespace

DpsimEmt3TopologyValidator::Result DpsimEmt3TopologyValidator::validate(
    DpsimEmt3CaseModel::Network &network,
    const std::vector<std::vector<std::size_t>> &graph, double nominalVoltage) {
  Result result;
  const auto &buses = network.buses;
  const auto &sources = network.sources;
  const auto &pvGenerators = network.pvGenerators;
  const auto &pqInverters = network.pqInverters;
  const auto &lines = network.lines;
  auto &busNominalVoltages = network.busNominalVoltages;
  if (sources.size() > 1)
    result.errors << QStringLiteral(
        "Use one voltage source, or remove the voltage sources and let the "
        "highest-rated generator or grid-forming inverter anchor EMT "
        "initialization.");
  QVariantList referenceGeneratorCandidates;
  if (sources.empty()) {
    for (const Component &generator : pvGenerators) {
      referenceGeneratorCandidates.push_back(
          QVariantMap{{QStringLiteral("id"), generator.id},
                      {QStringLiteral("kind"), generator.kind},
                      {QStringLiteral("parameters"), generator.parameters}});
    }
  }
  const QStringList generatedEmtReferenceKinds{
      QStringLiteral("ssn-synchronous-generator"),
      QStringLiteral("ssn-synchronous-generator-full-order"),
      QStringLiteral("ssn-gfm"),
      QStringLiteral("synchronous-generator-ideal"),
      QStringLiteral("synchronous-generator-transient-stability"),
      QStringLiteral("synchronous-generator-3vbr"),
      QStringLiteral("synchronous-generator-4vbr"),
      QStringLiteral("synchronous-generator-5vbr"),
      QStringLiteral("synchronous-generator-6avbr"),
      QStringLiteral("synchronous-generator-6bvbr"),
      QStringLiteral("synchronous-generator-vbr"),
      QStringLiteral("synchronous-generator-dq-ode"),
      QStringLiteral("synchronous-generator-dq-trapezoidal"),
      QStringLiteral("synchronous-generator-4pcm"),
      QStringLiteral("vsi-voltage-control-vco")};
  const QString slackGeneratorId = selectReferenceGeneratorId(
      referenceGeneratorCandidates, generatedEmtReferenceKinds);
  const auto slackGenerator =
      std::find_if(pvGenerators.cbegin(), pvGenerators.cend(),
                   [&slackGeneratorId](const Component &generator) {
                     return generator.id == slackGeneratorId;
                   });
  if (sources.empty() && slackGeneratorId.isEmpty())
    result.errors << QStringLiteral(
        "Add a voltage source or a voltage-forming generator/grid-forming "
        "inverter before running EMT.");
  double sourceVoltage = nominalVoltage;
  QString slackBus;
  if (sources.size() == 1) {
    slackBus = sources.front().connections.front();
    sourceVoltage =
        sources.front()
            .parameters.value(QStringLiteral("voltageV"), nominalVoltage)
            .toDouble();
    if (!std::isfinite(sourceVoltage) || sourceVoltage <= 0.0)
      result.errors << QStringLiteral(
          "Network-injection voltage must be greater than zero.");
    else if (sourceVoltage < 1.0)
      result.warnings << QStringLiteral(
          "The VD source voltage is below 1 V; check its initial value.");
  } else if (!slackGeneratorId.isEmpty()) {
    slackBus = slackGenerator->connections.front();
    sourceVoltage = slackGenerator->parameters
                        .value(QStringLiteral("voltageV"), nominalVoltage)
                        .toDouble();
    if (!std::isfinite(sourceVoltage) || sourceVoltage <= 0.0)
      result.errors << QStringLiteral(
                           "%1 voltage setpoint must be greater than zero.")
                           .arg(slackGeneratorId);
  }
  QSet<QString> knownBusNominalVoltages;
  if (!slackBus.isEmpty()) {
    busNominalVoltages[slackBus] = sourceVoltage;
    knownBusNominalVoltages.insert(slackBus);
  }
  for (std::size_t pass = 0; pass < buses.size(); ++pass) {
    bool changed = false;
    for (const Component &branch : lines) {
      const QString &bus0 = branch.connections[0];
      const QString &bus1 = branch.connections[1];
      const bool known0 = knownBusNominalVoltages.contains(bus0);
      const bool known1 = knownBusNominalVoltages.contains(bus1);
      if (isTransformerKind(branch.kind)) {
        const double primary =
            branch.parameters
                .value(QStringLiteral("nominalVoltagePrimaryV"), nominalVoltage)
                .toDouble();
        const double secondary =
            branch.parameters
                .value(QStringLiteral("nominalVoltageSecondaryV"),
                       nominalVoltage)
                .toDouble();
        if (known0 && !known1) {
          busNominalVoltages[bus1] = secondary;
          knownBusNominalVoltages.insert(bus1);
          changed = true;
        } else if (known1 && !known0) {
          busNominalVoltages[bus0] = primary;
          knownBusNominalVoltages.insert(bus0);
          changed = true;
        }
      } else if (known0 && !known1) {
        busNominalVoltages[bus1] = busNominalVoltages.at(bus0);
        knownBusNominalVoltages.insert(bus1);
        changed = true;
      } else if (known1 && !known0) {
        busNominalVoltages[bus0] = busNominalVoltages.at(bus1);
        knownBusNominalVoltages.insert(bus0);
        changed = true;
      }
    }
    if (!changed)
      break;
  }
  for (const Bus &bus : buses)
    if (!knownBusNominalVoltages.contains(bus.id))
      busNominalVoltages[bus.id] = nominalVoltage;
  for (const Component &branch : lines) {
    const QString &bus0 = branch.connections[0];
    const QString &bus1 = branch.connections[1];
    // A single connected terminal is a deliberate EMT connection to ground.
    // It has no second bus voltage to compare against.
    if (bus0.isEmpty() || bus1.isEmpty())
      continue;
    if (isTransformerKind(branch.kind)) {
      const double primary =
          branch.parameters
              .value(QStringLiteral("nominalVoltagePrimaryV"), nominalVoltage)
              .toDouble();
      const double secondary =
          branch.parameters
              .value(QStringLiteral("nominalVoltageSecondaryV"), nominalVoltage)
              .toDouble();
      if (std::abs(busNominalVoltages.at(bus0) - primary) >
          qMax(1e-6, primary * 1e-6))
        result.errors << QStringLiteral(
                             "Transformer %1 primary voltage does not "
                             "match connected bus %2.")
                             .arg(branch.id, bus0);
      if (std::abs(busNominalVoltages.at(bus1) - secondary) >
          qMax(1e-6, secondary * 1e-6))
        result.errors << QStringLiteral(
                             "Transformer %1 secondary voltage does not "
                             "match connected bus %2.")
                             .arg(branch.id, bus1);
    } else if (std::abs(busNominalVoltages.at(bus0) -
                        busNominalVoltages.at(bus1)) >
               qMax(1e-6, qMax(busNominalVoltages.at(bus0),
                               busNominalVoltages.at(bus1)) *
                              1e-6)) {
      result.errors
          << QStringLiteral(
                 "Branch %1 connects different nominal voltage levels; "
                 "connect voltage levels through a transformer.")
                 .arg(branch.id);
    }
  }
  for (const Component &inverter : pqInverters) {
    if (inverter.kind != QStringLiteral("vsi-state-space") ||
        inverter.connections.isEmpty() ||
        !busNominalVoltages.count(inverter.connections.front()))
      continue;
    const double active =
        inverter.parameters.value(QStringLiteral("activePowerW"), 10000.0)
            .toDouble();
    const double reactive =
        inverter.parameters.value(QStringLiteral("reactivePowerVar"), 5000.0)
            .toDouble();
    const double couplingResistance =
        inverter.parameters.value(QStringLiteral("couplingResistanceOhm"), 0.2)
            .toDouble();
    double pPcc = 0.0;
    double qPcc = 0.0;
    if (std::isfinite(active) && std::isfinite(reactive) &&
        std::isfinite(couplingResistance) && couplingResistance > 0.0 &&
        !pccPowerFromFilterPowerReference(
            active, reactive,
            busNominalVoltages.at(inverter.connections.front()),
            couplingResistance, pPcc, qPcc))
      result.errors
          << QStringLiteral(
                 "%1 has no feasible PCC power at its connected bus voltage.")
                 .arg(inverter.id);
  }
  if (sources.size() == 1)
    for (const Component &generator : pvGenerators)
      if (generator.connections.front() == sources.front().connections.front())
        result.errors
            << QStringLiteral(
                   "A PV generator cannot share the VD source bus (%1).")
                   .arg(generator.connections.front());
  if (!slackBus.isEmpty() && !buses.empty()) {
    std::map<QString, std::size_t> busIndex;
    for (std::size_t i = 0; i < buses.size(); ++i)
      busIndex.emplace(buses[i].id, i);
    const std::size_t start = busIndex.at(slackBus);
    std::vector<bool> visited(buses.size(), false);
    std::vector<std::size_t> stack{start};
    while (!stack.empty()) {
      const std::size_t current = stack.back();
      stack.pop_back();
      if (visited[current])
        continue;
      visited[current] = true;
      for (std::size_t neighbour : graph[current])
        if (!visited[neighbour])
          stack.push_back(neighbour);
    }
    if (std::find(visited.begin(), visited.end(), false) != visited.end())
      result.errors << QStringLiteral(
          "Every bus must be electrically connected to the VD source.");
  }

  result.sourceVoltage = sourceVoltage;
  result.slackGeneratorId = slackGeneratorId;
  return result;
}
