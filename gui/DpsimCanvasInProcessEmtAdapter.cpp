// SPDX-License-Identifier: MPL-2.0

#include "DpsimCanvasInProcessEmtAdapter.h"

#include "DpsimCanvasCaseSupport.h"
#include "GfmParameterScaling.h"

#include <QSet>
#include <QStringList>
#include <QVariantList>

#include <algorithm>
#include <cmath>

namespace {
using DpsimCanvasCaseSupport::busDisplayName;
using DpsimCanvasCaseSupport::componentDisplayName;
using DpsimCanvasCaseSupport::networkLoadSpec;
using DpsimCanvasCaseSupport::powerFlowRoleForModel;
using DpsimCanvasCaseSupport::selectReferenceGeneratorId;
} // namespace

QVariantMap DpsimCanvasInProcessEmtAdapter::toNetworkConfiguration(
    const QVariantMap &configuration) {
  QStringList errors;
  QVariantMap network;
  network.insert(QStringLiteral("buses"),
                 configuration.value(QStringLiteral("buses")));
  network.insert(QStringLiteral("events"),
                 configuration.value(QStringLiteral("events")));
  network.insert(QStringLiteral("frequencyHz"),
                 configuration.value(QStringLiteral("frequencyHz"), 50.0));
  network.insert(QStringLiteral("timeStepSeconds"),
                 configuration.value(QStringLiteral("timeStepSeconds"), 50e-6));
  network.insert(
      QStringLiteral("simulationTimeSeconds"),
      configuration.value(QStringLiteral("simulationTimeSeconds"), 0.1));

  QVariantList lines;
  QVariantList transformers;
  QVariantList resistors;
  QVariantList passives;
  QVariantList shunts;
  QVariantList switches;
  QVariantList loads;
  QVariantList currentSources;
  QVariantList generators;
  QString sourceBus;
  QString sourceId;
  QString sourceKind;
  double sourceVoltage =
      configuration.value(QStringLiteral("nominalVoltageV"), 400.0).toDouble();

  const QVariantList buses =
      configuration.value(QStringLiteral("buses")).toList();
  QSet<QString> busIds;
  for (const QVariant &value : buses) {
    const QString id = value.toMap().value(QStringLiteral("id")).toString();
    if (!id.isEmpty())
      busIds.insert(id);
  }
  const auto connectionsFor = [](const QVariantMap &component) {
    QStringList result;
    for (const QVariant &connection :
         component.value(QStringLiteral("connections")).toList())
      result << connection.toString();
    return result;
  };
  const auto parametersFor = [](const QVariantMap &component) {
    return component.value(QStringLiteral("parameters")).toMap();
  };
  const auto commonBranch = [](const QVariantMap &component,
                               const QStringList &connections) {
    QVariantMap branch{
        {QStringLiteral("id"), component.value(QStringLiteral("id"))},
        {QStringLiteral("from"), connections.value(0)},
        {QStringLiteral("to"), connections.value(1)}};
    const QString displayName = componentDisplayName(component);
    if (!displayName.isEmpty())
      branch.insert(QStringLiteral("displayName"), displayName);
    return branch;
  };
  const auto hasBusTerminal = [&busIds](const QStringList &connections) {
    return std::any_of(
        connections.cbegin(), connections.cend(),
        [&busIds](const QString &id) { return busIds.contains(id); });
  };

  for (const QVariant &value :
       configuration.value(QStringLiteral("emt3Components")).toList()) {
    const QVariantMap component = value.toMap();
    const QString id = component.value(QStringLiteral("id")).toString();
    const QString kind = component.value(QStringLiteral("kind")).toString();
    const QVariantMap parameters = parametersFor(component);
    const QStringList connections = connectionsFor(component);
    const QString firstBus = connections.value(0);
    const QString secondBus = connections.value(1);
    if (kind == QStringLiteral("network-injection") ||
        kind == QStringLiteral("voltage-source") ||
        kind == QStringLiteral("controlled-voltage-source") ||
        kind == QStringLiteral("voltage-source-norton")) {
      if (!sourceId.isEmpty()) {
        errors << QStringLiteral("The installed EMT runner currently supports "
                                 "one reference source; '%1' is an additional "
                                 "source.")
                      .arg(id);
        continue;
      }
      if (connections.size() != 1 || !busIds.contains(firstBus)) {
        errors << QStringLiteral("%1 must connect to exactly one existing bus.")
                      .arg(id);
        continue;
      }
      sourceId = id;
      sourceKind = kind;
      sourceBus = firstBus;
      sourceVoltage =
          parameters.value(QStringLiteral("voltageV"), sourceVoltage)
              .toDouble();
      if (kind == QStringLiteral("voltage-source-norton")) {
        const double resistance =
            parameters.value(QStringLiteral("resistanceOhm"), 0.1).toDouble();
        if (!std::isfinite(resistance) || resistance <= 0.0)
          errors << QStringLiteral("%1 needs positive finite Norton source "
                                   "resistance.")
                        .arg(id);
        network.insert(QStringLiteral("sourceResistanceOhm"), resistance);
      }
      continue;
    }
    if (kind == QStringLiteral("pi-line") ||
        kind == QStringLiteral("rx-line") ||
        kind == QStringLiteral("ssn-pi-line") ||
        kind == QStringLiteral("ssn-rlc")) {
      if (connections.size() != 2 || !busIds.contains(firstBus) ||
          !busIds.contains(secondBus)) {
        errors << QStringLiteral("%1 PiLine needs two bus connections in the "
                                 "installed EMT runner.")
                      .arg(id);
        continue;
      }
      QVariantMap branch = commonBranch(component, connections);
      branch.insert(QStringLiteral("resistanceOhm"),
                    parameters.value(QStringLiteral("resistanceOhm"), 0.05));
      branch.insert(QStringLiteral("inductanceH"),
                    parameters.value(QStringLiteral("inductanceH"), 0.1));
      branch.insert(
          QStringLiteral("capacitanceF"),
          parameters.value(QStringLiteral("capacitanceF"),
                           kind == QStringLiteral("ssn-rlc") ? 15e-6 : 0.1e-6));
      branch.insert(QStringLiteral("modelKind"), kind);
      lines.push_back(branch);
      continue;
    }
    if (kind == QStringLiteral("transformer") ||
        kind == QStringLiteral("ssn-transformer")) {
      if (connections.size() != 2 || !busIds.contains(firstBus) ||
          !busIds.contains(secondBus)) {
        errors << QStringLiteral("%1 transformer needs two bus connections "
                                 "in the installed EMT runner.")
                      .arg(id);
        continue;
      }
      QVariantMap branch = commonBranch(component, connections);
      for (const QString &key :
           {QStringLiteral("nominalVoltagePrimaryV"),
            QStringLiteral("nominalVoltageSecondaryV"),
            QStringLiteral("ratedPowerVA"), QStringLiteral("ratioAbs"),
            QStringLiteral("phaseShiftRad"), QStringLiteral("resistanceOhm"),
            QStringLiteral("inductanceH"), QStringLiteral("noLoadCurrentPu"),
            QStringLiteral("noLoadLossPu")})
        if (parameters.contains(key))
          branch.insert(key, parameters.value(key));
      branch.insert(QStringLiteral("modelKind"), kind);
      transformers.push_back(branch);
      continue;
    }
    if (kind == QStringLiteral("resistor")) {
      if (connections.size() != 2 || !hasBusTerminal(connections) ||
          (busIds.contains(firstBus) && firstBus == secondBus)) {
        errors << QStringLiteral("%1 resistor must connect to at least one "
                                 "existing bus; an open terminal is grounded.")
                      .arg(id);
        continue;
      }
      QVariantMap branch = commonBranch(component, connections);
      branch.insert(QStringLiteral("resistanceOhm"),
                    parameters.value(QStringLiteral("resistanceOhm"), 10.0));
      resistors.push_back(branch);
      continue;
    }
    if (kind == QStringLiteral("piecewise-linear-inductor")) {
      const bool validGroundedConnection =
          (connections.size() == 1 && busIds.contains(firstBus)) ||
          (connections.size() == 2 &&
           busIds.contains(firstBus) != busIds.contains(secondBus));
      if (!validGroundedConnection) {
        errors << QStringLiteral(
                      "%1 must connect one existing bus to ground in the "
                      "installed EMT runner.")
                      .arg(id);
        continue;
      }
      const double inductance =
          parameters.value(QStringLiteral("inductanceH"), 0.01).toDouble();
      const double knee =
          parameters.value(QStringLiteral("kneeCurrentA"), 100.0).toDouble();
      const double saturation =
          parameters.value(QStringLiteral("saturationCurrentA"), 200.0)
              .toDouble();
      const double saturatedInductance =
          parameters.value(QStringLiteral("saturationInductanceH"), 0.001)
              .toDouble();
      if (!std::isfinite(inductance) || inductance <= 0.0 ||
          !std::isfinite(knee) || knee <= 0.0 || !std::isfinite(saturation) ||
          saturation <= knee || !std::isfinite(saturatedInductance) ||
          saturatedInductance <= 0.0 || saturatedInductance > inductance) {
        errors
            << QStringLiteral("%1 has invalid saturation parameters.").arg(id);
        continue;
      }
      passives.push_back(QVariantMap{
          {QStringLiteral("id"), id},
          {QStringLiteral("kind"), kind},
          {QStringLiteral("bus"),
           busIds.contains(firstBus) ? firstBus : secondBus},
          {QStringLiteral("value"), inductance},
          {QStringLiteral("name"),
           QStringLiteral("Saturable inductor at %1")
               .arg(busDisplayName(
                   buses, busIds.contains(firstBus) ? firstBus : secondBus))},
          {QStringLiteral("modelParameters"), parameters}});
      continue;
    }
    if (kind == QStringLiteral("capacitor") ||
        kind == QStringLiteral("ssn-capacitor") ||
        kind == QStringLiteral("inductor") ||
        kind == QStringLiteral("ssn-inductor")) {
      const bool oneBusAndGround =
          (connections.size() == 1 && busIds.contains(firstBus)) ||
          (connections.size() == 2 &&
           busIds.contains(firstBus) != busIds.contains(secondBus));
      if (!oneBusAndGround) {
        errors << QStringLiteral("%1 must connect to at least one distinct "
                                 "existing bus; an open terminal is grounded.")
                      .arg(id);
        continue;
      }
      const QString bus = busIds.contains(firstBus) ? firstBus : secondBus;
      passives.push_back(QVariantMap{
          {QStringLiteral("id"), id},
          {QStringLiteral("kind"), kind},
          {QStringLiteral("bus"), bus},
          {QStringLiteral("value"),
           parameters.value(kind == QStringLiteral("capacitor") ||
                                    kind == QStringLiteral("ssn-capacitor")
                                ? QStringLiteral("capacitanceF")
                                : QStringLiteral("inductanceH"),
                            kind == QStringLiteral("capacitor") ||
                                    kind == QStringLiteral("ssn-capacitor")
                                ? 1e-6
                                : 0.01)},
          {QStringLiteral("modelParameters"), parameters}});
      continue;
    }
    if (kind == QStringLiteral("shunt")) {
      if (connections.size() != 1 || !busIds.contains(firstBus)) {
        errors << QStringLiteral("%1 shunt must connect to exactly one "
                                 "existing bus.")
                      .arg(id);
        continue;
      }
      shunts.push_back(
          QVariantMap{{QStringLiteral("id"), id},
                      {QStringLiteral("bus"), firstBus},
                      {QStringLiteral("conductanceS"),
                       parameters.value(QStringLiteral("conductanceS"), 0.0)},
                      {QStringLiteral("susceptanceS"),
                       parameters.value(QStringLiteral("susceptanceS"), 0.0)}});
      continue;
    }
    if (kind == QStringLiteral("switch")) {
      if (connections.size() != 2 ||
          (firstBus.isEmpty() && secondBus.isEmpty()) ||
          (!firstBus.isEmpty() && !busIds.contains(firstBus)) ||
          (!secondBus.isEmpty() && !busIds.contains(secondBus)) ||
          (!firstBus.isEmpty() && firstBus == secondBus)) {
        errors << QStringLiteral(
                      "%1 switch must connect two different buses or one bus "
                      "to ground.")
                      .arg(id);
        continue;
      }
      switches.push_back(QVariantMap{
          {QStringLiteral("id"), id},
          {QStringLiteral("from"), firstBus},
          {QStringLiteral("to"), secondBus},
          {QStringLiteral("openResistanceOhm"),
           parameters.value(QStringLiteral("openResistanceOhm"), 1e6)},
          {QStringLiteral("closedResistanceOhm"),
           parameters.value(QStringLiteral("closedResistanceOhm"), 1e-3)},
          {QStringLiteral("closed"),
           parameters.value(QStringLiteral("closed"), true)}});
      continue;
    }
    if (kind == QStringLiteral("pq-load") ||
        kind == QStringLiteral("rx-load") ||
        kind == QStringLiteral("ssn-impedance-load") ||
        kind == QStringLiteral("ssn-induction-motor")) {
      if (connections.size() != 1 || !busIds.contains(firstBus)) {
        errors << QStringLiteral("%1 must connect to exactly one existing bus.")
                      .arg(id);
        continue;
      }
      QVariantMap load = networkLoadSpec(
          id, firstBus, kind,
          parameters.value(QStringLiteral("activePowerW"), 100e3).toDouble(),
          parameters.value(QStringLiteral("reactivePowerVar"), 50e3).toDouble(),
          componentDisplayName(component),
          kind == QStringLiteral("ssn-induction-motor") ? parameters
                                                        : QVariantMap{});
      loads.push_back(load);
      continue;
    }
    if (kind == QStringLiteral("current-source") ||
        kind == QStringLiteral("controlled-current-source")) {
      if (connections.size() != 1 || !busIds.contains(firstBus)) {
        errors << QStringLiteral("%1 must connect to exactly one existing bus.")
                      .arg(id);
        continue;
      }
      currentSources.push_back(QVariantMap{
          {QStringLiteral("id"), id},
          {QStringLiteral("bus"), firstBus},
          {QStringLiteral("controlled"),
           kind == QStringLiteral("controlled-current-source")},
          {QStringLiteral("activePowerKw"),
           parameters.value(QStringLiteral("activePowerW"), 10e3).toDouble() /
               1000.0},
          {QStringLiteral("reactivePowerKvar"),
           parameters.value(QStringLiteral("reactivePowerVar"), 5e3)
                   .toDouble() /
               1000.0}});
      continue;
    }
    if (kind == QStringLiteral("ssn-synchronous-generator") ||
        kind == QStringLiteral("ssn-synchronous-generator-full-order") ||
        kind == QStringLiteral("ssn-gfm") ||
        kind.startsWith(QStringLiteral("ssn-gfl")) ||
        kind == QStringLiteral("vsi-state-space")) {
      if (connections.size() != 1 || !busIds.contains(firstBus)) {
        errors << QStringLiteral("%1 generator must connect to exactly one "
                                 "existing bus.")
                      .arg(id);
        continue;
      }
      QVariantMap modelParameters = parameters;
      if (kind.startsWith(QStringLiteral("ssn-gfl")) ||
          kind == QStringLiteral("vsi-state-space"))
        modelParameters.insert(QStringLiteral("powerFlowRole"),
                               powerFlowRoleForModel(kind, parameters));
      generators.push_back(QVariantMap{
          {QStringLiteral("id"), id},
          {QStringLiteral("bus"), firstBus},
          {QStringLiteral("modelKind"), kind},
          {QStringLiteral("modelParameters"), modelParameters},
          {QStringLiteral("ratedPowerVA"),
           parameters.value(QStringLiteral("ratedApparentPowerVA"),
                            NetworkGeneratorDefaults::ratedApparentPowerVA)},
          {QStringLiteral("activePowerW"),
           parameters.value(QStringLiteral("activePowerW"),
                            NetworkGeneratorDefaults::activePowerW)},
          {QStringLiteral("reactivePowerVar"),
           parameters.value(QStringLiteral("reactivePowerVar"), 0.0)},
          {QStringLiteral("voltageV"),
           parameters.value(QStringLiteral("voltageV"), sourceVoltage)}});
      continue;
    }
    errors << QStringLiteral(
                  "%1 uses '%2', which has no registered EMT SSN model and "
                  "is unsupported by the in-process EMT runner. No "
                  "conventional fallback or approximation was applied.")
                  .arg(id, kind);
  }

  if (sourceId.isEmpty()) {
    sourceId = selectReferenceGeneratorId(generators);
    const auto selectedGenerator = std::find_if(
        generators.cbegin(), generators.cend(),
        [&sourceId](const QVariant &value) {
          return value.toMap().value(QStringLiteral("id")).toString() ==
                 sourceId;
        });
    if (selectedGenerator != generators.cend()) {
      const QVariantMap generator = selectedGenerator->toMap();
      sourceBus = generator.value(QStringLiteral("bus")).toString();
      sourceKind = generator.value(QStringLiteral("modelKind")).toString();
      sourceVoltage =
          generator.value(QStringLiteral("voltageV"), sourceVoltage).toDouble();
    }
  }
  if (sourceId.isEmpty() || sourceBus.isEmpty())
    errors << QStringLiteral(
        "Add a network injection or a voltage-forming synchronous "
        "generator/grid-forming inverter connected to a bus to "
        "provide the EMT reference.");
  else if (sourceKind != QStringLiteral("network-injection") &&
           sourceKind != QStringLiteral("voltage-source") &&
           sourceKind != QStringLiteral("ssn-synchronous-generator") &&
           sourceKind !=
               QStringLiteral("ssn-synchronous-generator-full-order") &&
           sourceKind != QStringLiteral("ssn-gfm"))
    errors << QStringLiteral("The selected source '%1' has no registered "
                             "three-phase SSN model. "
                             "Dynamic EMT runs use SSN components only.")
                  .arg(sourceId);
  if (buses.size() < 2)
    errors << QStringLiteral("The installed EMT runner needs at least two "
                             "buses connected by a branch.");
  if (lines.isEmpty() && transformers.isEmpty() && resistors.isEmpty())
    errors << QStringLiteral("Connect the buses with a PiLine, transformer, or "
                             "resistor before running EMT.");

  network.insert(QStringLiteral("sourceId"), sourceId);
  network.insert(QStringLiteral("sourceKind"), sourceKind);
  network.insert(QStringLiteral("sourceBus"), sourceBus);
  network.insert(QStringLiteral("sourceVoltageKv"), sourceVoltage / 1000.0);
  network.insert(QStringLiteral("lines"), lines);
  network.insert(QStringLiteral("transformers"), transformers);
  network.insert(QStringLiteral("resistors"), resistors);
  network.insert(QStringLiteral("passives"), passives);
  network.insert(QStringLiteral("shunts"), shunts);
  network.insert(QStringLiteral("switches"), switches);
  network.insert(QStringLiteral("loads"), loads);
  network.insert(QStringLiteral("currentSources"), currentSources);
  network.insert(QStringLiteral("generators"), generators);
  network.insert(QStringLiteral("plotBus"), sourceBus);
  if (!lines.isEmpty())
    network.insert(QStringLiteral("plotLine"),
                   lines.front().toMap().value(QStringLiteral("id")));
  return {{QStringLiteral("configuration"), network},
          {QStringLiteral("errors"), errors}};
}
