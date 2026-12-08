// SPDX-License-Identifier: MPL-2.0

#include "DpsimCanvasNetworkAdapter.h"

#include "DpsimCanvasCaseSupport.h"
#include "GfmParameterScaling.h"

#include <QStringList>
#include <QVariantList>

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <utility>
#include <vector>

namespace {
using DpsimCanvasCaseSupport::busDisplayName;
using DpsimCanvasCaseSupport::componentDisplayName;
using DpsimCanvasCaseSupport::isTransformerKind;
using DpsimCanvasCaseSupport::networkLoadSpec;
using DpsimCanvasCaseSupport::pccPowerFromFilterPowerReference;
using DpsimCanvasCaseSupport::powerFlowRoleForModel;
using DpsimCanvasCaseSupport::selectReferenceGeneratorId;
} // namespace

QVariantMap DpsimCanvasNetworkAdapter::toNetworkConfiguration(
    const QVariantMap &configuration) {
  QStringList errors;
  QVariantMap network = configuration;
  const bool mergeExisting =
      configuration.value(QStringLiteral("_mergeExistingNetwork")).toBool();
  const QVariantList buses =
      configuration.value(QStringLiteral("buses")).toList();
  const QVariantList components =
      configuration.value(QStringLiteral("emt3Components")).toList();
  if (buses.size() < 2)
    errors << QStringLiteral(
        "PF and DP canvas runs need at least two buses connected by a PiLine.");

  QVariantList lines;
  QVariantList transformers;
  QVariantList resistors;
  QVariantList passives;
  QVariantList shunts;
  QVariantList switches;
  QVariantList loads;
  QVariantList currentSources;
  QVariantList generators;
  QString sourceBus =
      mergeExisting
          ? configuration.value(QStringLiteral("sourceBus")).toString()
          : QString{};
  QString sourceId =
      mergeExisting ? configuration.value(QStringLiteral("sourceId")).toString()
                    : QString{};
  QString sourceKind = mergeExisting
                           ? configuration
                                 .value(QStringLiteral("sourceKind"),
                                        QStringLiteral("network-injection"))
                                 .toString()
                           : QString{};
  if (mergeExisting && !sourceBus.isEmpty() && sourceId.isEmpty())
    sourceId = QStringLiteral("Slack");
  double sourceVoltage =
      mergeExisting
          ? configuration.value(QStringLiteral("sourceVoltageKv"), 0.4)
                    .toDouble() *
                1000.0
          : configuration.value(QStringLiteral("nominalVoltageV"), 400.0)
                .toDouble();
  if (!mergeExisting) {
    for (const QVariant &value : components) {
      const QVariantMap component = value.toMap();
      const QString kind = component.value(QStringLiteral("kind")).toString();
      if (kind == QStringLiteral("network-injection") ||
          kind == QStringLiteral("voltage-source") ||
          kind == QStringLiteral("controlled-voltage-source") ||
          kind == QStringLiteral("voltage-source-norton")) {
        sourceVoltage = component.value(QStringLiteral("parameters"))
                            .toMap()
                            .value(QStringLiteral("voltageV"), sourceVoltage)
                            .toDouble();
        break;
      }
    }
  }
  const auto nominalVoltageAtBus = [&buses, &components,
                                    sourceVoltage](const QString &busId) {
    for (const QVariant &value : buses) {
      const QVariantMap bus = value.toMap();
      if (bus.value(QStringLiteral("id")).toString() == busId) {
        const double nominal =
            bus.value(QStringLiteral("nominalVoltageV"), 0.0).toDouble();
        if (std::isfinite(nominal) && nominal > 0.0)
          return nominal;
      }
    }
    for (const QVariant &value : components) {
      const QVariantMap component = value.toMap();
      if (!isTransformerKind(
              component.value(QStringLiteral("kind")).toString()))
        continue;
      QStringList terminals;
      for (const QVariant &terminal :
           component.value(QStringLiteral("connections")).toList())
        terminals << terminal.toString();
      if (terminals.size() != 2)
        continue;
      const QVariantMap parameters =
          component.value(QStringLiteral("parameters")).toMap();
      if (terminals[0] == busId)
        return parameters
            .value(QStringLiteral("nominalVoltagePrimaryV"), sourceVoltage)
            .toDouble();
      if (terminals[1] == busId)
        return parameters
            .value(QStringLiteral("nominalVoltageSecondaryV"), sourceVoltage)
            .toDouble();
    }
    return sourceVoltage;
  };
  for (const QVariant &value : components) {
    const QVariantMap component = value.toMap();
    const QString kind = component.value(QStringLiteral("kind")).toString();
    const QString id = component.value(QStringLiteral("id")).toString();
    const QVariantMap parameters =
        component.value(QStringLiteral("parameters")).toMap();
    const QStringList connections = [&component]() {
      QStringList result;
      for (const QVariant &connection :
           component.value(QStringLiteral("connections")).toList())
        result << connection.toString();
      return result;
    }();
    if (kind == QStringLiteral("network-injection") ||
        kind == QStringLiteral("voltage-source") ||
        kind == QStringLiteral("controlled-voltage-source") ||
        kind == QStringLiteral("voltage-source-norton")) {
      if (mergeExisting && !sourceBus.isEmpty()) {
        if (connections.size() != 1 || connections.front().isEmpty()) {
          errors << QStringLiteral("%1 must connect to one bus.").arg(id);
          continue;
        }
        generators.push_back(QVariantMap{
            {QStringLiteral("id"), id},
            {QStringLiteral("bus"), connections.front()},
            {QStringLiteral("ratedPowerVA"),
             parameters.value(QStringLiteral("ratedApparentPowerVA"),
                              NetworkGeneratorDefaults::ratedApparentPowerVA)},
            {QStringLiteral("activePowerW"),
             parameters.value(QStringLiteral("activePowerW"),
                              NetworkGeneratorDefaults::activePowerW)},
            {QStringLiteral("voltageV"),
             parameters.value(QStringLiteral("voltageV"),
                              nominalVoltageAtBus(connections.front()))}});
        continue;
      }
      if (!sourceBus.isEmpty()) {
        errors << QStringLiteral(
            "PF and DP canvas runs currently need one slack source.");
        continue;
      }
      if (connections.size() != 1 || connections.front().isEmpty()) {
        errors << QStringLiteral("%1 needs one bus connection to serve as the "
                                 "PF slack source.")
                      .arg(id);
        continue;
      }
      sourceBus = connections.front();
      sourceId = id;
      // These canvas source variants share the registered PF/DP network
      // injection boundary; preserve that established solver mapping.
      sourceKind = QStringLiteral("network-injection");
      sourceVoltage =
          parameters.value(QStringLiteral("voltageV"), sourceVoltage)
              .toDouble();
      continue;
    }
    if (kind == QStringLiteral("pi-line") ||
        kind == QStringLiteral("ssn-pi-line") ||
        kind == QStringLiteral("rx-line") ||
        kind == QStringLiteral("half-decoupling-line")) {
      if (connections.size() != 2 || connections[0].isEmpty() ||
          connections[1].isEmpty() || connections[0] == connections[1]) {
        errors << QStringLiteral(
                      "%1 must connect two different buses for PF or DP.")
                      .arg(id);
        continue;
      }
      QVariantMap line{
          {QStringLiteral("id"), id},
          {QStringLiteral("from"), connections[0]},
          {QStringLiteral("to"), connections[1]},
          {QStringLiteral("resistanceOhm"),
           parameters.value(QStringLiteral("resistanceOhm"), 0.01)},
          {QStringLiteral("inductanceH"),
           parameters.value(QStringLiteral("inductanceH"), 0.1e-3)},
          {QStringLiteral("capacitanceF"),
           kind == QStringLiteral("rx-line")
               ? 1e-12
               : parameters.value(QStringLiteral("capacitanceF"), 1e-6)},
          {QStringLiteral("modelKind"), kind}};
      const QString displayName = componentDisplayName(component);
      if (!displayName.isEmpty())
        line.insert(QStringLiteral("displayName"), displayName);
      lines.push_back(line);
      continue;
    }
    if (kind == QStringLiteral("transformer") ||
        kind == QStringLiteral("ssn-transformer")) {
      if (connections.size() != 2 || connections[0].isEmpty() ||
          connections[1].isEmpty() || connections[0] == connections[1]) {
        errors << QStringLiteral(
                      "%1 must connect two different buses for PF or DP.")
                      .arg(id);
        continue;
      }
      const double primaryVoltage =
          parameters
              .value(QStringLiteral("nominalVoltagePrimaryV"), sourceVoltage)
              .toDouble();
      const double secondaryVoltage =
          parameters
              .value(QStringLiteral("nominalVoltageSecondaryV"), sourceVoltage)
              .toDouble();
      QVariantMap transformer{
          {QStringLiteral("id"), id},
          {QStringLiteral("from"), connections[0]},
          {QStringLiteral("to"), connections[1]},
          {QStringLiteral("nominalVoltagePrimaryV"), primaryVoltage},
          {QStringLiteral("nominalVoltageSecondaryV"), secondaryVoltage},
          {QStringLiteral("ratedPowerVA"),
           parameters.value(QStringLiteral("ratedPowerVA"), 100000.0)},
          {QStringLiteral("ratioAbs"),
           parameters.value(QStringLiteral("ratioAbs"),
                            primaryVoltage > 0.0 && secondaryVoltage > 0.0
                                ? primaryVoltage / secondaryVoltage
                                : 1.0)},
          {QStringLiteral("phaseShiftRad"),
           parameters.value(QStringLiteral("phaseShiftRad"), 0.0)},
          {QStringLiteral("resistanceOhm"),
           parameters.value(QStringLiteral("resistanceOhm"), 0.01)},
          {QStringLiteral("inductanceH"),
           parameters.value(QStringLiteral("inductanceH"), 1e-3)},
          {QStringLiteral("noLoadCurrentPu"),
           parameters.value(QStringLiteral("noLoadCurrentPu"), 0.01)},
          {QStringLiteral("noLoadLossPu"),
           parameters.value(QStringLiteral("noLoadLossPu"), 0.001)}};
      const QString displayName = componentDisplayName(component);
      if (!displayName.isEmpty())
        transformer.insert(QStringLiteral("displayName"), displayName);
      transformers.push_back(transformer);
      continue;
    }
    if (kind == QStringLiteral("resistor") ||
        kind == QStringLiteral("series-resistor")) {
      if (connections.size() != 2 ||
          (connections[0].isEmpty() && connections[1].isEmpty()) ||
          (!connections[0].isEmpty() && connections[0] == connections[1])) {
        errors << QStringLiteral(
                      "%1 must connect at least one bus; an unconnected "
                      "two-terminal resistor is invalid.")
                      .arg(id);
        continue;
      }
      QVariantMap resistor{
          {QStringLiteral("id"), id},
          {QStringLiteral("from"), connections[0]},
          {QStringLiteral("to"), connections[1]},
          {QStringLiteral("resistanceOhm"),
           parameters.value(QStringLiteral("resistanceOhm"), 10.0)}};
      const QString displayName = componentDisplayName(component);
      if (!displayName.isEmpty())
        resistor.insert(QStringLiteral("displayName"), displayName);
      resistors.push_back(resistor);
      continue;
    }
    if (kind == QStringLiteral("capacitor") ||
        kind == QStringLiteral("ssn-capacitor") ||
        kind == QStringLiteral("inductor") ||
        kind == QStringLiteral("ssn-inductor") ||
        kind == QStringLiteral("piecewise-linear-inductor")) {
      QString bus;
      if (connections.size() == 1) {
        bus = connections.front();
      } else if (connections.size() == 2 &&
                 connections[0].isEmpty() != connections[1].isEmpty()) {
        bus = connections[0].isEmpty() ? connections[1] : connections[0];
      }
      if (bus.isEmpty()) {
        errors << QStringLiteral(
                      "%1 must connect one bus to ground for PF or DP; "
                      "bus-to-bus capacitors and inductors are EMT-only.")
                      .arg(id);
        continue;
      }
      const bool capacitor = kind == QStringLiteral("capacitor") ||
                             kind == QStringLiteral("ssn-capacitor");
      const QString parameter = capacitor ? QStringLiteral("capacitanceF")
                                          : QStringLiteral("inductanceH");
      const QString passiveKind =
          kind == QStringLiteral("ssn-capacitor") ||
                  kind == QStringLiteral("ssn-inductor")
              ? kind
              : (kind == QStringLiteral("piecewise-linear-inductor")
                     ? kind
                     : (capacitor ? QStringLiteral("capacitor")
                                  : QStringLiteral("inductor")));
      QVariantMap passive{
          {QStringLiteral("id"), id},
          {QStringLiteral("kind"), passiveKind},
          {QStringLiteral("bus"), bus},
          {QStringLiteral("value"),
           parameters.value(parameter, capacitor ? 10e-6 : 0.01)}};
      if (kind == QStringLiteral("piecewise-linear-inductor")) {
        passive.insert(QStringLiteral("modelParameters"), parameters);
        const QString displayName = componentDisplayName(component);
        passive.insert(QStringLiteral("name"),
                       displayName.isEmpty()
                           ? QStringLiteral("Saturable inductor at %1")
                                 .arg(busDisplayName(buses, bus))
                           : displayName);
      } else {
        const QString displayName = componentDisplayName(component);
        if (!displayName.isEmpty())
          passive.insert(QStringLiteral("name"), displayName);
      }
      passives.push_back(passive);
      continue;
    }
    if (kind == QStringLiteral("shunt")) {
      if (connections.size() != 1 || connections.front().isEmpty()) {
        errors << QStringLiteral("%1 must connect to one bus for PF or DP.")
                      .arg(id);
        continue;
      }
      shunts.push_back(
          QVariantMap{{QStringLiteral("id"), id},
                      {QStringLiteral("bus"), connections.front()},
                      {QStringLiteral("conductanceS"),
                       parameters.value(QStringLiteral("conductanceS"), 1e-6)},
                      {QStringLiteral("susceptanceS"),
                       parameters.value(QStringLiteral("susceptanceS"), 0.0)}});
      continue;
    }
    if (kind == QStringLiteral("switch") ||
        kind == QStringLiteral("series-switch")) {
      if (connections.size() != 2 ||
          (connections[0].isEmpty() && connections[1].isEmpty()) ||
          (!connections[0].isEmpty() && connections[0] == connections[1])) {
        errors << QStringLiteral(
                      "%1 must connect two different buses or one bus to "
                      "ground for PF or DP.")
                      .arg(id);
        continue;
      }
      switches.push_back(QVariantMap{
          {QStringLiteral("id"), id},
          {QStringLiteral("from"), connections[0]},
          {QStringLiteral("to"), connections[1]},
          {QStringLiteral("openResistanceOhm"),
           parameters.value(QStringLiteral("openResistanceOhm"), 1e6)},
          {QStringLiteral("closedResistanceOhm"),
           parameters.value(QStringLiteral("closedResistanceOhm"), 1e-3)},
          {QStringLiteral("closed"),
           parameters.value(QStringLiteral("closed"), true)}});
      continue;
    }
    if (kind == QStringLiteral("current-source") ||
        kind == QStringLiteral("controlled-current-source")) {
      if (connections.size() != 1 || connections.front().isEmpty()) {
        errors << QStringLiteral("%1 must connect to one bus for PF or DP.")
                      .arg(id);
        continue;
      }
      currentSources.push_back(QVariantMap{
          {QStringLiteral("id"), id},
          {QStringLiteral("bus"), connections.front()},
          {QStringLiteral("activePowerKw"),
           parameters.value(QStringLiteral("activePowerW"), 10000.0)
                   .toDouble() /
               1000.0},
          {QStringLiteral("reactivePowerKvar"),
           parameters.value(QStringLiteral("reactivePowerVar"), 5000.0)
                   .toDouble() /
               1000.0},
          {QStringLiteral("controlled"),
           kind == QStringLiteral("controlled-current-source")}});
      continue;
    }
    if (kind == QStringLiteral("gfl") || kind == QStringLiteral("ssn-gfl") ||
        kind == QStringLiteral("ssn-gfl-split") ||
        kind == QStringLiteral("vsi-average-dq") ||
        kind == QStringLiteral("vsi-state-space")) {
      if (connections.size() != 1 || connections.front().isEmpty()) {
        errors << QStringLiteral("%1 must connect to one bus for PF or DP.")
                      .arg(id);
        continue;
      }
      const double active =
          parameters.value(QStringLiteral("activePowerW"), 10000.0).toDouble();
      const double reactive =
          parameters.value(QStringLiteral("reactivePowerVar"), 5000.0)
              .toDouble();
      if (!std::isfinite(active) || active < 0.0 || !std::isfinite(reactive)) {
        errors << QStringLiteral("%1 needs finite P/Q references; active power "
                                 "cannot be negative.")
                      .arg(id);
        continue;
      }
      double pPcc = active;
      double qPcc = reactive;
      if (kind == QStringLiteral("vsi-state-space")) {
        const double couplingResistance =
            parameters.value(QStringLiteral("couplingResistanceOhm"), 0.2)
                .toDouble();
        if (!std::isfinite(couplingResistance) || couplingResistance <= 0.0 ||
            !pccPowerFromFilterPowerReference(
                active, reactive, nominalVoltageAtBus(connections.front()),
                couplingResistance, pPcc, qPcc)) {
          errors << QStringLiteral(
                        "%1 has no feasible PCC P/Q operating point for its "
                        "coupling resistance and bus voltage.")
                        .arg(id);
          continue;
        }
      }
      if (kind.startsWith(QStringLiteral("ssn-gfl")) ||
          kind == QStringLiteral("vsi-state-space")) {
        QVariantMap modelParameters = parameters;
        modelParameters.insert(QStringLiteral("powerFlowRole"),
                               powerFlowRoleForModel(kind, parameters));
        const double ratedPower =
            parameters.value(QStringLiteral("ratedApparentPowerVA"), 100e3)
                .toDouble();
        QVariantMap generator{
            {QStringLiteral("id"), id},
            {QStringLiteral("bus"), connections.front()},
            {QStringLiteral("ratedPowerVA"), ratedPower},
            {QStringLiteral("activePowerW"), pPcc},
            {QStringLiteral("reactivePowerVar"), qPcc},
            {QStringLiteral("voltageV"),
             parameters.value(QStringLiteral("voltageV"),
                              nominalVoltageAtBus(connections.front()))},
            {QStringLiteral("modelKind"), kind},
            {QStringLiteral("modelParameters"), modelParameters}};
        const QString displayName = componentDisplayName(component);
        if (!displayName.isEmpty())
          generator.insert(QStringLiteral("displayName"), displayName);
        generators.push_back(generator);
        continue;
      }
      loads.push_back(
          QVariantMap{{QStringLiteral("id"), id},
                      {QStringLiteral("bus"), connections.front()},
                      {QStringLiteral("activePowerKw"), -pPcc / 1000.0},
                      {QStringLiteral("reactivePowerKvar"), -qPcc / 1000.0}});
      continue;
    }
    if (kind == QStringLiteral("synchronous-generator-ideal") ||
        kind.startsWith(QStringLiteral("synchronous-generator-")) ||
        kind == QStringLiteral("ssn-synchronous-generator") ||
        kind == QStringLiteral("ssn-synchronous-generator-full-order") ||
        kind == QStringLiteral("ssn-gfm") ||
        kind == QStringLiteral("vsi-voltage-control-vco")) {
      if (connections.size() != 1 || connections.front().isEmpty()) {
        errors << QStringLiteral("%1 must connect to one bus for PF or DP.")
                      .arg(id);
        continue;
      }
      const double rated =
          parameters
              .value(QStringLiteral("ratedApparentPowerVA"),
                     NetworkGeneratorDefaults::ratedApparentPowerVA)
              .toDouble();
      const double active = parameters
                                .value(QStringLiteral("activePowerW"),
                                       NetworkGeneratorDefaults::activePowerW)
                                .toDouble();
      const double voltage =
          parameters.value(QStringLiteral("voltageV"), sourceVoltage)
              .toDouble();
      if (!std::isfinite(rated) || rated <= 0.0 || !std::isfinite(active) ||
          active < 0.0 || active > rated || !std::isfinite(voltage) ||
          voltage <= 0.0) {
        errors << QStringLiteral("%1 needs positive rating and voltage and "
                                 "active power between zero and its rating.")
                      .arg(id);
        continue;
      }
      QVariantMap generator{{QStringLiteral("id"), id},
                            {QStringLiteral("bus"), connections.front()},
                            {QStringLiteral("ratedPowerVA"), rated},
                            {QStringLiteral("activePowerW"), active},
                            {QStringLiteral("voltageV"), voltage}};
      const QString displayName = componentDisplayName(component);
      if (!displayName.isEmpty())
        generator.insert(QStringLiteral("displayName"), displayName);
      // Preserve the physical generator model choice and its parameters so
      // each domain can select its registered implementation.
      if (kind == QStringLiteral("ssn-gfm") ||
          kind == QStringLiteral("ssn-synchronous-generator") ||
          kind == QStringLiteral("ssn-synchronous-generator-full-order") ||
          kind.startsWith(QStringLiteral("synchronous-generator-"))) {
        generator.insert(QStringLiteral("modelKind"), kind);
        generator.insert(QStringLiteral("modelParameters"), parameters);
      }
      generators.push_back(generator);
      continue;
    }
    if (kind == QStringLiteral("pq-load") ||
        kind == QStringLiteral("rx-load") ||
        kind == QStringLiteral("ssn-impedance-load") ||
        kind == QStringLiteral("ssn-induction-motor")) {
      if (connections.size() != 1 || connections.front().isEmpty()) {
        errors << QStringLiteral("%1 must connect to one bus for PF or DP.")
                      .arg(id);
        continue;
      }
      QVariantMap load = networkLoadSpec(
          id, connections.front(), kind,
          parameters.value(QStringLiteral("activePowerW"), 10000.0).toDouble(),
          parameters.value(QStringLiteral("reactivePowerVar"), 5000.0)
              .toDouble(),
          componentDisplayName(component));
      if (kind == QStringLiteral("ssn-induction-motor"))
        load.insert(QStringLiteral("modelParameters"), parameters);
      loads.push_back(load);
      continue;
    }
    if (kind == QStringLiteral("ssn-rlc")) {
      if (connections.size() != 2 ||
          (connections[0].isEmpty() && connections[1].isEmpty()) ||
          (!connections[0].isEmpty() && connections[0] == connections[1])) {
        errors
            << QStringLiteral("%1 must connect to a bus for PF or DP.").arg(id);
        continue;
      }
      const QString displayName = componentDisplayName(component);
      QVariantMap resistanceBranch{
          {QStringLiteral("id"), id + QStringLiteral("_R")},
          {QStringLiteral("from"), connections[0]},
          {QStringLiteral("to"), connections[1]},
          {QStringLiteral("resistanceOhm"),
           parameters.value(QStringLiteral("resistanceOhm"), 0.01)}};
      if (!displayName.isEmpty())
        resistanceBranch.insert(
            QStringLiteral("displayName"),
            QStringLiteral("%1 resistance").arg(displayName));
      resistors.push_back(resistanceBranch);
      QString bus;
      if (connections[0].isEmpty() != connections[1].isEmpty())
        bus = connections[0].isEmpty() ? connections[1] : connections[0];
      if (!bus.isEmpty()) {
        QVariantMap inductanceBranch{
            {QStringLiteral("id"), id + QStringLiteral("_L")},
            {QStringLiteral("kind"), QStringLiteral("inductor")},
            {QStringLiteral("bus"), bus},
            {QStringLiteral("value"),
             parameters.value(QStringLiteral("inductanceH"), 0.01)}};
        if (!displayName.isEmpty())
          inductanceBranch.insert(
              QStringLiteral("name"),
              QStringLiteral("%1 inductance").arg(displayName));
        passives.push_back(inductanceBranch);
      }
      continue;
    }
    errors
        << QStringLiteral(
               "%1 (%2) is not yet mapped to the shared PF/DP canvas model; "
               "run this model in EMT or replace it with a supported slack "
               "source, ideal synchronous generator, PiLine/RX/half-decoupling "
               "line, transformer, grounded or bus-to-bus R/L branch, grounded "
               "capacitor/shunt, switch, P/Q load/current-source equivalent, "
               "or P/Q inverter injection.")
               .arg(id, kind);
  }
  if (sourceBus.isEmpty()) {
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
  if (sourceBus.isEmpty() || sourceId.isEmpty() || sourceKind.isEmpty())
    errors << QStringLiteral(
        "Connect a network injection or a voltage-forming "
        "synchronous generator/grid-forming inverter as the slack "
        "source before a PF or DP run.");
  if (lines.isEmpty() &&
      !(mergeExisting &&
        !configuration.value(QStringLiteral("lines")).toList().isEmpty()))
    errors << QStringLiteral(
        "Add at least one PiLine connecting the buses before a PF or DP run.");
  if (!std::isfinite(sourceVoltage) || sourceVoltage <= 0.0)
    errors << QStringLiteral(
        "The slack source voltage must be finite and greater than zero.");

  network.insert(QStringLiteral("sourceBus"), sourceBus);
  network.insert(QStringLiteral("sourceId"), sourceId);
  network.insert(QStringLiteral("sourceKind"), sourceKind);
  network.insert(QStringLiteral("sourceVoltageKv"), sourceVoltage / 1000.0);
  const auto appendExisting = [&configuration, mergeExisting](
                                  const QString &key, QVariantList additions) {
    if (mergeExisting) {
      QVariantList combined = configuration.value(key).toList();
      combined.append(additions);
      return combined;
    }
    return additions;
  };
  network.insert(QStringLiteral("lines"), appendExisting("lines", lines));
  network.insert(QStringLiteral("transformers"),
                 appendExisting("transformers", transformers));
  network.insert(QStringLiteral("resistors"),
                 appendExisting("resistors", resistors));
  network.insert(QStringLiteral("passives"),
                 appendExisting("passives", passives));
  network.insert(QStringLiteral("shunts"), appendExisting("shunts", shunts));
  network.insert(QStringLiteral("switches"),
                 appendExisting("switches", switches));
  network.insert(QStringLiteral("loads"), appendExisting("loads", loads));
  network.insert(QStringLiteral("currentSources"),
                 appendExisting("currentSources", currentSources));
  network.insert(QStringLiteral("generators"),
                 appendExisting("generators", generators));
  const QString requestedPlotBus =
      configuration.value(QStringLiteral("plotBus")).toString();
  const bool requestedPlotBusExists = std::any_of(
      buses.cbegin(), buses.cend(), [&requestedPlotBus](const QVariant &value) {
        return value.toMap().value(QStringLiteral("id")).toString() ==
               requestedPlotBus;
      });
  network.insert(QStringLiteral("plotBus"),
                 requestedPlotBusExists ? requestedPlotBus : sourceBus);
  network.insert(QStringLiteral("plotLine"),
                 !lines.isEmpty()
                     ? lines.front().toMap().value(QStringLiteral("id"))
                     : configuration.value(QStringLiteral("plotLine")));
  return {{QStringLiteral("configuration"), network},
          {QStringLiteral("errors"), errors}};
}
