// SPDX-License-Identifier: MPL-2.0

#include "DpsimEmt3CaseGenerator.h"
#include "GfmParameterScaling.h"
#include "SimulationEventSupport.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QSet>
#include <QVariantList>
#include <dpsim-models/Config.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <utility>
#include <vector>

namespace {
QString cppString(const QString &value) {
  const QByteArray json =
      QJsonDocument(QJsonArray{value}).toJson(QJsonDocument::Compact);
  return QString::fromUtf8(json.mid(1, json.size() - 2));
}

QString safeId(QString id) {
  for (qsizetype i = 0; i < id.size(); ++i) {
    const QChar ch = id[i];
    if (!ch.isLetterOrNumber() && ch != QLatin1Char('_'))
      id[i] = QLatin1Char('_');
  }
  if (id.isEmpty() || id.front().isDigit())
    id.prepend(QStringLiteral("n_"));
  return id;
}

QString number(double value) { return QString::number(value, 'g', 17); }

QString busDisplayName(const QVariantList &buses, const QString &id) {
  for (const QVariant &value : buses) {
    const QVariantMap bus = value.toMap();
    if (bus.value(QStringLiteral("id")).toString() != id)
      continue;
    const QString displayName = bus.value(QStringLiteral("displayName"),
                                          bus.value(QStringLiteral("name")))
                                    .toString()
                                    .trimmed();
    if (!displayName.isEmpty())
      return displayName;
  }
  return id;
}

QString componentDisplayName(const QVariantMap &component) {
  for (const QString &key :
       {QStringLiteral("displayName"), QStringLiteral("name")}) {
    const QString name = component.value(key).toString().trimmed();
    if (!name.isEmpty())
      return name;
  }
  return {};
}

bool pccPowerFromFilterPowerReference(double pFilter, double qFilter,
                                      double lineVoltageRms,
                                      double couplingResistance, double &pPcc,
                                      double &qPcc) {
  qPcc = qFilter;
  if (couplingResistance < 1e-12 || lineVoltageRms < 1e-9) {
    pPcc = pFilter;
    return true;
  }
  const double a = couplingResistance / (lineVoltageRms * lineVoltageRms);
  const double discriminant = 1.0 + 4.0 * a * (pFilter - a * qPcc * qPcc);
  if (!std::isfinite(discriminant) || discriminant < 0.0)
    return false;
  const double root = std::sqrt(discriminant);
  const double p1 = (-1.0 + root) / (2.0 * a);
  const double p2 = (-1.0 - root) / (2.0 * a);
  pPcc = std::abs(p1 - pFilter) < std::abs(p2 - pFilter) ? p1 : p2;
  return std::isfinite(pPcc);
}

bool isTransformerKind(const QString &kind) {
  return kind == QStringLiteral("transformer") ||
         kind == QStringLiteral("ssn-transformer");
}

struct Bus {
  QString id;
  QString variable;
};

struct Component {
  QString id;
  QString kind;
  QStringList connections;
  QVariantMap parameters;
};

} // namespace

QVariantMap DpsimEmt3CaseGenerator::toNetworkConfiguration(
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
                              100000.0)},
            {QStringLiteral("activePowerW"),
             parameters.value(QStringLiteral("activePowerW"), 30000.0)},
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
      if (connections.size() != 2 || connections[0].isEmpty() ||
          connections[1].isEmpty() || connections[0] == connections[1]) {
        errors << QStringLiteral(
                      "%1 must connect two different buses for PF or DP.")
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
        kind == QStringLiteral("ssn-gfm") ||
        kind == QStringLiteral("vsi-voltage-control-vco")) {
      if (connections.size() != 1 || connections.front().isEmpty()) {
        errors << QStringLiteral("%1 must connect to one bus for PF or DP.")
                      .arg(id);
        continue;
      }
      const double rated =
          parameters.value(QStringLiteral("ratedApparentPowerVA"), 100000.0)
              .toDouble();
      const double active =
          parameters.value(QStringLiteral("activePowerW"), 30000.0).toDouble();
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
      QVariantMap load{
          {QStringLiteral("id"), id},
          {QStringLiteral("bus"), connections.front()},
          {QStringLiteral("activePowerKw"),
           parameters.value(QStringLiteral("activePowerW"), 10000.0)
                   .toDouble() /
               1000.0},
          {QStringLiteral("reactivePowerKvar"),
           parameters.value(QStringLiteral("reactivePowerVar"), 5000.0)
                   .toDouble() /
               1000.0}};
      const QString displayName = componentDisplayName(component);
      if (!displayName.isEmpty())
        load.insert(QStringLiteral("displayName"), displayName);
      load.insert(QStringLiteral("modelKind"), kind);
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
  if (sourceBus.isEmpty())
    errors << QStringLiteral("Add one network injection or voltage source as "
                             "the slack source before a PF or DP run.");
  if (lines.isEmpty() &&
      !(mergeExisting &&
        !configuration.value(QStringLiteral("lines")).toList().isEmpty()))
    errors << QStringLiteral(
        "Add at least one PiLine connecting the buses before a PF or DP run.");
  if (!std::isfinite(sourceVoltage) || sourceVoltage <= 0.0)
    errors << QStringLiteral(
        "The slack source voltage must be finite and greater than zero.");

  network.insert(QStringLiteral("sourceBus"), sourceBus);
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
  network.insert(QStringLiteral("plotBus"), sourceBus);
  network.insert(QStringLiteral("plotLine"),
                 !lines.isEmpty()
                     ? lines.front().toMap().value(QStringLiteral("id"))
                     : configuration.value(QStringLiteral("plotLine")));
  return {{QStringLiteral("configuration"), network},
          {QStringLiteral("errors"), errors}};
}

QVariantMap DpsimEmt3CaseGenerator::toInProcessEmtConfiguration(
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
      if (connections.size() != 2 || !hasBusTerminal(connections) ||
          (busIds.contains(firstBus) && firstBus == secondBus)) {
        errors << QStringLiteral("%1 must connect to at least one distinct "
                                 "existing bus; an open terminal is grounded.")
                      .arg(id);
        continue;
      }
      if (busIds.contains(firstBus) && busIds.contains(secondBus)) {
        errors << QStringLiteral("%1 has two bus connections. The installed "
                                 "EMT runner currently supports grounded "
                                 "capacitors and inductors only.")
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
      if (connections.size() != 2 || !busIds.contains(firstBus) ||
          !busIds.contains(secondBus)) {
        errors << QStringLiteral("%1 switch needs two bus connections in the "
                                 "installed EMT runner.")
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
      QVariantMap load{
          {QStringLiteral("id"), id},
          {QStringLiteral("bus"), firstBus},
          {QStringLiteral("modelKind"), kind},
          {QStringLiteral("activePowerW"),
           parameters.value(QStringLiteral("activePowerW"), 100e3)},
          {QStringLiteral("reactivePowerVar"),
           parameters.value(QStringLiteral("reactivePowerVar"), 50e3)}};
      if (kind == QStringLiteral("ssn-induction-motor"))
        load.insert(QStringLiteral("modelParameters"), parameters);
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
        kind == QStringLiteral("ssn-gfm") ||
        kind.startsWith(QStringLiteral("ssn-gfl"))) {
      if (connections.size() != 1 || !busIds.contains(firstBus)) {
        errors << QStringLiteral("%1 generator must connect to exactly one "
                                 "existing bus.")
                      .arg(id);
        continue;
      }
      generators.push_back(QVariantMap{
          {QStringLiteral("id"), id},
          {QStringLiteral("bus"), firstBus},
          {QStringLiteral("modelKind"), kind},
          {QStringLiteral("modelParameters"), parameters},
          {QStringLiteral("ratedPowerVA"),
           parameters.value(QStringLiteral("ratedApparentPowerVA"), 100e3)},
          {QStringLiteral("activePowerW"),
           parameters.value(QStringLiteral("activePowerW"), 30e3)},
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

  if (!sourceKind.isEmpty() &&
      sourceKind != QStringLiteral("network-injection"))
    errors << QStringLiteral("The selected source '%1' has no registered "
                             "three-phase SSN model. "
                             "Dynamic EMT runs use SSN components only.")
                  .arg(sourceId);
  if (sourceId.isEmpty())
    errors << QStringLiteral(
        "Add one network injection or voltage source "
        "connected to a bus to provide the EMT reference.");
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

QVariantMap DpsimEmt3CaseGenerator::generate(const QVariantMap &configuration) {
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
      configuration.value(QStringLiteral("simulationTimeSeconds"), 0.1)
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

  std::vector<Bus> buses;
  std::map<QString, QString> busVariables;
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

  const auto pfTerminal = [&busVariables](const Component &component,
                                          int port) {
    const QString bus = component.connections.value(port);
    return bus.isEmpty() ? QStringLiteral("SP::SimNode::GND")
                         : busVariables.at(bus) + QStringLiteral("PF");
  };
  const auto emtTerminal = [&busVariables](const Component &component,
                                           int port) {
    const QString bus = component.connections.value(port);
    return bus.isEmpty() ? QStringLiteral("EMT::SimNode::GND")
                         : busVariables.at(bus) + QStringLiteral("EMT");
  };

  std::vector<Component> sources, pvGenerators, pqInverters, lines, loads,
      shunts, piecewiseInductors, ssnPassives;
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
    if (component.kind == QStringLiteral("synchronous-generator-dq-ode")) {
#ifndef WITH_SUNDIALS
      errors << QStringLiteral(
          "The dq ODE generator needs a DPsim build configured with SUNDIALS.");
#endif
    }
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
    } else if (component.kind ==
                   QStringLiteral("synchronous-generator-ideal") ||
               component.kind == QStringLiteral("ssn-gfm") ||
               component.kind == QStringLiteral("ssn-synchronous-generator") ||
               component.kind ==
                   QStringLiteral(
                       "synchronous-generator-transient-stability") ||
               component.kind == QStringLiteral("synchronous-generator-3vbr") ||
               component.kind == QStringLiteral("synchronous-generator-4vbr") ||
               component.kind == QStringLiteral("synchronous-generator-5vbr") ||
               component.kind ==
                   QStringLiteral("synchronous-generator-6avbr") ||
               component.kind ==
                   QStringLiteral("synchronous-generator-6bvbr") ||
               component.kind == QStringLiteral("synchronous-generator-vbr") ||
               component.kind ==
                   QStringLiteral("synchronous-generator-dq-ode") ||
               component.kind ==
                   QStringLiteral("synchronous-generator-dq-trapezoidal") ||
               component.kind == QStringLiteral("synchronous-generator-4pcm") ||
               component.kind == QStringLiteral("vsi-voltage-control-vco")) {
      if (component.connections.size() != 1 ||
          !busIndex.count(component.connections.value(0))) {
        errors << QStringLiteral(
            "Each PV generator must connect to exactly one existing bus.");
        continue;
      }
      const double rated =
          component.parameters
              .value(QStringLiteral("ratedApparentPowerVA"), 100000.0)
              .toDouble();
      const double active =
          component.parameters.value(QStringLiteral("activePowerW"), 30000.0)
              .toDouble();
      const double reactive =
          component.parameters.value(QStringLiteral("reactivePowerVar"), 0.0)
              .toDouble();
      const double voltage =
          component.parameters.value(QStringLiteral("voltageV"), nominalVoltage)
              .toDouble();
      if (!std::isfinite(rated) || rated <= 0.0 || !std::isfinite(active) ||
          active < 0.0 || !std::isfinite(reactive) || !std::isfinite(voltage) ||
          voltage <= 0.0)
        errors << QStringLiteral("%1 needs positive finite rating and voltage "
                                 "and non-negative active power.")
                      .arg(component.id);
      if (component.kind == QStringLiteral("ssn-synchronous-generator")) {
        const double inertia =
            component.parameters.value(QStringLiteral("inertiaSeconds"), 3.5)
                .toDouble();
        const double resistance =
            component.parameters.value(QStringLiteral("resistancePu"), 0.003)
                .toDouble();
        const double xdTransient =
            component.parameters.value(QStringLiteral("xdTransientPu"), 0.3)
                .toDouble();
        const double xqTransient =
            component.parameters.value(QStringLiteral("xqTransientPu"), 0.55)
                .toDouble();
        const double xd =
            component.parameters.value(QStringLiteral("xdPu"), 1.8).toDouble();
        const double xq =
            component.parameters.value(QStringLiteral("xqPu"), 1.7).toDouble();
        const double td0Transient =
            component.parameters
                .value(QStringLiteral("td0TransientSeconds"), 8.0)
                .toDouble();
        const double tq0Transient =
            component.parameters
                .value(QStringLiteral("tq0TransientSeconds"), 0.4)
                .toDouble();
        const double damping =
            component.parameters.value(QStringLiteral("dampingPu"), 1.0)
                .toDouble();
        if (!std::isfinite(inertia) || inertia <= 0.0 ||
            !std::isfinite(resistance) || resistance < 0.0 ||
            !std::isfinite(xdTransient) || xdTransient <= 0.0 ||
            !std::isfinite(xqTransient) || xqTransient <= 0.0 ||
            !std::isfinite(xd) || xd <= xdTransient || !std::isfinite(xq) ||
            xq <= xqTransient || !std::isfinite(td0Transient) ||
            td0Transient <= 0.0 || !std::isfinite(tq0Transient) ||
            tq0Transient <= 0.0 || !std::isfinite(damping) || damping < 0.0)
          errors << QStringLiteral(
                        "%1 needs positive inertia, ordered "
                        "transient/synchronous reactances and time constants, "
                        "plus non-negative resistance and damping.")
                        .arg(component.id);
      }
      if (component.kind == QStringLiteral("ssn-gfm")) {
        const double ratedApparentPower =
            component.parameters
                .value(QStringLiteral("ratedApparentPowerVA"), 100000.0)
                .toDouble();
        const double virtualInertia =
            component.parameters.value(QStringLiteral("virtualInertia"), 0.2)
                .toDouble();
        const double damping =
            component.parameters
                .value(QStringLiteral("dampingCoefficient"), 25.0)
                .toDouble();
        const double voltageDroop =
            component.parameters
                .value(QStringLiteral("voltageDroopGain"), 1.0 / 15.0)
                .toDouble();
        const double reactiveIntegralGain =
            component.parameters
                .value(QStringLiteral("reactiveIntegralGain"), 0.3)
                .toDouble();
        const double reactiveDroop =
            component.parameters
                .value(QStringLiteral("reactivePowerDroopGain"), 1.0 / 15.0)
                .toDouble();
        const double reactiveDroopCutoffHz =
            component.parameters
                .value(QStringLiteral("reactiveDroopCutoffHz"), 10.0)
                .toDouble();
        const double gridCurrentFeedforward =
            component.parameters
                .value(QStringLiteral("gridCurrentFeedforward"), 0.0)
                .toDouble();
        const double virtualResistance =
            component.parameters
                .value(QStringLiteral("virtualResistanceOhm"), 0.0)
                .toDouble();
        const double virtualReactance =
            component.parameters
                .value(QStringLiteral("virtualReactanceOhm"), 0.0)
                .toDouble();
        if (!std::isfinite(ratedApparentPower) || ratedApparentPower <= 0.0 ||
            !std::isfinite(virtualInertia) || virtualInertia <= 0.0 ||
            !std::isfinite(damping) || damping < 0.0 ||
            !std::isfinite(voltageDroop) || voltageDroop < 0.0 ||
            !std::isfinite(reactiveIntegralGain) ||
            reactiveIntegralGain < 0.0 || !std::isfinite(reactiveDroop) ||
            reactiveDroop < 0.0 || !std::isfinite(reactiveDroopCutoffHz) ||
            reactiveDroopCutoffHz < 0.0 ||
            !std::isfinite(gridCurrentFeedforward) ||
            !std::isfinite(virtualResistance) || virtualResistance < 0.0 ||
            !std::isfinite(virtualReactance))
          errors << QStringLiteral(
                        "%1 needs positive virtual inertia and finite, "
                        "non-negative damping/droop settings and valid "
                        "virtual impedance/feedforward parameters.")
                        .arg(component.id);
      }
      if (component.kind ==
          QStringLiteral("synchronous-generator-transient-stability")) {
        const double inertia =
            component.parameters.value(QStringLiteral("inertiaSeconds"), 3.5)
                .toDouble();
        const double resistance =
            component.parameters.value(QStringLiteral("resistancePu"), 0.003)
                .toDouble();
        const double transientReactance =
            component.parameters
                .value(QStringLiteral("transientReactancePu"), 0.3)
                .toDouble();
        const double damping =
            component.parameters.value(QStringLiteral("dampingPu"), 1.0)
                .toDouble();
        if (!std::isfinite(inertia) || inertia <= 0.0 ||
            !std::isfinite(resistance) || resistance < 0.0 ||
            !std::isfinite(transientReactance) || transientReactance <= 0.0 ||
            !std::isfinite(damping) || damping < 0.0)
          errors << QStringLiteral(
                        "%1 needs positive inertia and transient reactance, "
                        "plus finite non-negative resistance and damping.")
                        .arg(component.id);
      }
      if (component.kind.endsWith(QStringLiteral("vbr")) ||
          component.kind == QStringLiteral("synchronous-generator-4pcm") ||
          component.kind ==
              QStringLiteral("synchronous-generator-dq-trapezoidal") ||
          component.kind == QStringLiteral("synchronous-generator-dq-ode")) {
        const double inertia =
            component.parameters.value(QStringLiteral("inertiaSeconds"), 3.5)
                .toDouble();
        const double xd =
            component.parameters.value(QStringLiteral("xdPu"), 1.8).toDouble();
        const double xq =
            component.parameters.value(QStringLiteral("xqPu"), 1.7).toDouble();
        const double x0 =
            component.parameters.value(QStringLiteral("x0Pu"), 0.1).toDouble();
        const double xdt =
            component.parameters.value(QStringLiteral("xdTransientPu"), 0.3)
                .toDouble();
        const double xqt =
            component.parameters.value(QStringLiteral("xqTransientPu"), 0.55)
                .toDouble();
        const double td = component.parameters
                              .value(QStringLiteral("td0TransientSeconds"), 8.0)
                              .toDouble();
        const double tq = component.parameters
                              .value(QStringLiteral("tq0TransientSeconds"), 0.4)
                              .toDouble();
        const double xds =
            component.parameters.value(QStringLiteral("xdSubtransientPu"), 0.2)
                .toDouble();
        const double xqs =
            component.parameters.value(QStringLiteral("xqSubtransientPu"), 0.2)
                .toDouble();
        const double tds =
            component.parameters
                .value(QStringLiteral("td0SubtransientSeconds"), 0.03)
                .toDouble();
        const double tqs =
            component.parameters
                .value(QStringLiteral("tq0SubtransientSeconds"), 0.05)
                .toDouble();
        if (!std::isfinite(inertia) || inertia <= 0.0 || !std::isfinite(xd) ||
            xd <= 0.0 || !std::isfinite(xq) || xq <= 0.0 ||
            !std::isfinite(x0) || x0 < 0.0 || !std::isfinite(xdt) ||
            xdt <= 0.0 || xdt >= xd || !std::isfinite(xqt) || xqt <= 0.0 ||
            xqt >= xq || !std::isfinite(td) || td <= 0.0 ||
            !std::isfinite(tq) || tq <= 0.0)
          errors << QStringLiteral(
                        "%1 needs positive inertia and time constants, valid "
                        "positive sequence reactances, and transient "
                        "reactances below synchronous reactances.")
                        .arg(component.id);
        if (component.kind != QStringLiteral("synchronous-generator-3vbr") &&
            ((!std::isfinite(xds) || xds <= 0.0 || xds >= xdt) ||
             (!std::isfinite(xqs) || xqs <= 0.0 || xqs >= xqt) ||
             (!std::isfinite(tds) || tds <= 0.0) ||
             (!std::isfinite(tqs) || tqs <= 0.0)))
          errors << QStringLiteral(
                        "%1 needs positive subtransient time constants and "
                        "subtransient reactances below transient reactances.")
                        .arg(component.id);
      }
      if (component.kind ==
              QStringLiteral("synchronous-generator-dq-trapezoidal") ||
          component.kind == QStringLiteral("synchronous-generator-dq-ode") ||
          component.kind == QStringLiteral("synchronous-generator-vbr")) {
        const int poles =
            component.parameters.value(QStringLiteral("poleNumber"), 2).toInt();
        const double fieldCurrent =
            component.parameters
                .value(QStringLiteral("nominalFieldCurrentA"), 1300.0)
                .toDouble();
        const double statorResistance =
            component.parameters
                .value(QStringLiteral("statorResistancePu"), 0.003)
                .toDouble();
        const double leakageInductance =
            component.parameters
                .value(QStringLiteral("leakageInductancePu"), 0.15)
                .toDouble();
        if (poles <= 0 || !std::isfinite(fieldCurrent) || fieldCurrent <= 0.0 ||
            !std::isfinite(statorResistance) || statorResistance < 0.0 ||
            !std::isfinite(leakageInductance) || leakageInductance <= 0.0)
          errors << QStringLiteral("%1 needs a positive pole count, nominal "
                                   "field current, leakage inductance, and "
                                   "finite non-negative stator resistance.")
                        .arg(component.id);
      }
      if (component.kind == QStringLiteral("vsi-voltage-control-vco")) {
        const double lf =
            component.parameters
                .value(QStringLiteral("filterInductanceH"), 100e-6)
                .toDouble();
        const double cf =
            component.parameters
                .value(QStringLiteral("filterCapacitanceF"), 2.5e-3)
                .toDouble();
        const double rf =
            component.parameters
                .value(QStringLiteral("filterResistanceOhm"), 2.07e-3)
                .toDouble();
        const double rc =
            component.parameters
                .value(QStringLiteral("couplingResistanceOhm"), 10e-6)
                .toDouble();
        if (!std::isfinite(lf) || lf <= 0.0 || !std::isfinite(cf) ||
            cf <= 0.0 || !std::isfinite(rf) || rf < 0.0 || !std::isfinite(rc) ||
            rc < 0.0)
          errors << QStringLiteral("%1 needs positive filter L/C and finite "
                                   "non-negative filter/coupling resistance.")
                        .arg(component.id);
      }
      if (active == 0.0)
        warnings
            << QStringLiteral(
                   "%1 has zero initial active power; check its PV setpoint.")
                   .arg(component.id);
      pvGenerators.push_back(component);
    } else if (component.kind == QStringLiteral("gfl") ||
               component.kind == QStringLiteral("ssn-gfl") ||
               component.kind == QStringLiteral("ssn-gfl-split") ||
               component.kind == QStringLiteral("vsi-average-dq") ||
               component.kind == QStringLiteral("vsi-state-space")) {
      if (component.connections.size() != 1 ||
          !busIndex.count(component.connections.value(0))) {
        errors << QStringLiteral(
            "Each inverter must connect to exactly one existing bus.");
        continue;
      }
      const double active =
          component.parameters.value(QStringLiteral("activePowerW"), 10000.0)
              .toDouble();
      const double reactive =
          component.parameters.value(QStringLiteral("reactivePowerVar"), 5000.0)
              .toDouble();
      if (!std::isfinite(active) || active < 0.0 || !std::isfinite(reactive))
        errors << QStringLiteral("%1 needs finite P/Q references; active power "
                                 "cannot be negative.")
                      .arg(component.id);
      if (component.kind == QStringLiteral("vsi-state-space")) {
        const double lf = component.parameters
                              .value(QStringLiteral("filterInductanceH"), 2e-3)
                              .toDouble();
        const double cf =
            component.parameters
                .value(QStringLiteral("filterCapacitanceF"), 10e-6)
                .toDouble();
        const double rf = component.parameters
                              .value(QStringLiteral("filterResistanceOhm"), 0.2)
                              .toDouble();
        const double rc =
            component.parameters
                .value(QStringLiteral("couplingResistanceOhm"), 0.2)
                .toDouble();
        double pPcc = 0.0;
        double qPcc = 0.0;
        if (!std::isfinite(lf) || lf <= 0.0 || !std::isfinite(cf) ||
            cf <= 0.0 || !std::isfinite(rf) || rf < 0.0 || !std::isfinite(rc) ||
            rc <= 0.0)
          errors << QStringLiteral(
                        "%1 needs positive filter L/C and coupling resistance, "
                        "plus non-negative filter resistance.")
                        .arg(component.id);
        if (std::isfinite(active) && std::isfinite(reactive) && active >= 0.0 &&
            std::isfinite(rc) && rc > 0.0 &&
            !pccPowerFromFilterPowerReference(active, reactive, nominalVoltage,
                                              rc, pPcc, qPcc))
          errors << QStringLiteral(
                        "%1 has no feasible PCC power for its P/Q reference, "
                        "coupling resistance, and nominal voltage.")
                        .arg(component.id);
      }
      if (active == 0.0 && reactive == 0.0)
        warnings << QStringLiteral("%1 has zero initial P and Q references; it "
                                   "will not inject power.")
                        .arg(component.id);
      pqInverters.push_back(component);
    } else if (component.kind == QStringLiteral("pi-line") ||
               component.kind == QStringLiteral("ssn-pi-line") ||
               component.kind == QStringLiteral("ssn-rlc") ||
               component.kind == QStringLiteral("ssn-transformer") ||
               component.kind == QStringLiteral("half-decoupling-line") ||
               component.kind == QStringLiteral("transformer") ||
               component.kind == QStringLiteral("rx-line") ||
               component.kind == QStringLiteral("resistor") ||
               component.kind == QStringLiteral("series-resistor") ||
               component.kind == QStringLiteral("inductor") ||
               component.kind == QStringLiteral("capacitor") ||
               component.kind == QStringLiteral("series-switch") ||
               component.kind == QStringLiteral("switch")) {
      const QString fromBus = component.connections.value(0);
      const QString toBus = component.connections.value(1);
      const bool fromConnected = busIndex.count(fromBus) != 0;
      const bool toConnected = busIndex.count(toBus) != 0;
      if (component.connections.size() != 2 ||
          (!fromConnected && !toConnected) ||
          (fromConnected && toConnected && fromBus == toBus)) {
        errors << QStringLiteral(
            "Connect at least one end of this branch to a bus; the other end "
            "is grounded automatically. If both ends are connected, use two "
            "different buses.");
        continue;
      }
      if (fromConnected != toConnected)
        warnings << QStringLiteral("%1 has one unconnected terminal; it will "
                                   "be grounded automatically.")
                        .arg(component.id);
      const bool halfDecoupledLine =
          component.kind == QStringLiteral("half-decoupling-line");
      const bool ssnRlc = component.kind == QStringLiteral("ssn-rlc");
      const bool transformer =
          component.kind == QStringLiteral("transformer") ||
          component.kind == QStringLiteral("ssn-transformer");
      const double resistance =
          component.parameters
              .value(QStringLiteral("resistanceOhm"),
                     halfDecoupledLine
                         ? 0.5
                         : (ssnRlc ? 10.0
                                   : ((component.kind ==
                                           QStringLiteral("resistor") ||
                                       component.kind ==
                                           QStringLiteral("series-resistor"))
                                          ? 10.0
                                          : 0.01)))
              .toDouble();
      const double inductance =
          component.parameters
              .value(QStringLiteral("inductanceH"),
                     halfDecoupledLine
                         ? 0.01
                         : (ssnRlc
                                ? 0.05
                                : (component.kind == QStringLiteral("inductor")
                                       ? 0.01
                                       : 0.1e-3)))
              .toDouble();
      const double capacitance =
          component.parameters
              .value(QStringLiteral("capacitanceF"),
                     halfDecoupledLine ? 1e-4 : (ssnRlc ? 15e-6 : 1e-6))
              .toDouble();
      if (!std::isfinite(resistance) || resistance < 0.0 ||
          !std::isfinite(inductance) || inductance < 0.0 ||
          !std::isfinite(capacitance) || capacitance < 0.0)
        errors << QStringLiteral(
            "Branch R, L, and C values must be finite and non-negative.");
      if (((component.kind == QStringLiteral("resistor") ||
            component.kind == QStringLiteral("series-resistor")) &&
           resistance == 0.0) ||
          (component.kind == QStringLiteral("inductor") && inductance == 0.0))
        errors << QStringLiteral("%1 needs a non-zero initial value.")
                      .arg(component.id);
      if (component.kind == QStringLiteral("capacitor") && capacitance == 0.0)
        errors << QStringLiteral("%1 needs a non-zero capacitance for "
                                 "power-flow initialization.")
                      .arg(component.id);
      if (ssnRlc && (inductance <= 0.0 || capacitance <= 0.0))
        errors << QStringLiteral(
                      "%1 needs positive finite L and C values for the series "
                      "RLC EMT model and power-flow initialization.")
                      .arg(component.id);
      if (ssnRlc && frequency > 0.0 && std::isfinite(frequency) &&
          resistance == 0.0 && inductance > 0.0 && capacitance > 0.0) {
        const double omega = 2.0 * 3.14159265358979323846 * frequency;
        const double equivalentInductance =
            inductance - 1.0 / (omega * omega * capacitance);
        if (std::abs(equivalentInductance) <=
            std::max(1e-15, inductance * 1e-12))
          errors << QStringLiteral("%1 is resonant with zero resistance at the "
                                   "selected frequency and cannot initialize a "
                                   "finite power-flow branch.")
                        .arg(component.id);
      }
      if (ssnRlc) {
        warnings << QStringLiteral(
                        "%1 uses its series RLC impedance at the selected "
                        "frequency for power-flow initialization.")
                        .arg(component.id);
        if (resistance == 0.0)
          warnings << QStringLiteral("%1 has zero series resistance; check "
                                     "damping and initial transients.")
                          .arg(component.id);
      }
      if (halfDecoupledLine && (inductance <= 0.0 || capacitance <= 0.0))
        errors << QStringLiteral("%1 needs positive inductance and capacitance "
                                 "for its travelling-wave model.")
                      .arg(component.id);
      else if (halfDecoupledLine &&
               std::sqrt(inductance * capacitance) < timeStep)
        errors << QStringLiteral(
                      "%1 has a line travel time shorter than the timestep; "
                      "reduce the timestep or increase L/C.")
                      .arg(component.id);
      if (transformer) {
        const double primary =
            component.parameters
                .value(QStringLiteral("nominalVoltagePrimaryV"), nominalVoltage)
                .toDouble();
        const double secondary =
            component.parameters
                .value(QStringLiteral("nominalVoltageSecondaryV"),
                       nominalVoltage)
                .toDouble();
        const double rated =
            component.parameters.value(QStringLiteral("ratedPowerVA"), 100000.0)
                .toDouble();
        const double ratio =
            component.parameters
                .value(QStringLiteral("ratioAbs"), primary / secondary)
                .toDouble();
        const double phase =
            component.parameters.value(QStringLiteral("phaseShiftRad"), 0.0)
                .toDouble();
        if (!std::isfinite(primary) || primary <= 0.0 ||
            !std::isfinite(secondary) || secondary <= 0.0 ||
            !std::isfinite(rated) || rated <= 0.0 || !std::isfinite(ratio) ||
            ratio <= 0.0 || !std::isfinite(phase) ||
            !std::isfinite(resistance) || resistance < 0.0 ||
            !std::isfinite(inductance) || inductance < 0.0)
          errors << QStringLiteral(
                        "%1 needs positive nominal voltages, rating and ratio, "
                        "plus finite non-negative series R/L.")
                        .arg(component.id);
        if (std::isfinite(primary) && primary > 0.0 &&
            std::isfinite(secondary) && secondary > 0.0 &&
            std::isfinite(ratio) && ratio > 0.0 &&
            std::abs(ratio - primary / secondary) >
                qMax(1e-6, primary / secondary * 1e-6))
          errors << QStringLiteral("%1 turns ratio must match its primary and "
                                   "secondary nominal voltages.")
                        .arg(component.id);
        if (std::abs(phase) > 1e-9)
          errors << QStringLiteral("%1 has a phase shift, which the current "
                                   "EMT transformer model cannot represent.")
                        .arg(component.id);
        if (resistance == 0.0 && inductance == 0.0)
          errors << QStringLiteral("%1 needs non-zero series impedance for "
                                   "power-flow initialization.")
                        .arg(component.id);
        if (component.kind == QStringLiteral("ssn-transformer")) {
          const double noLoadCurrent =
              component.parameters
                  .value(QStringLiteral("noLoadCurrentPu"), 0.01)
                  .toDouble();
          const double noLoadLoss =
              component.parameters.value(QStringLiteral("noLoadLossPu"), 0.001)
                  .toDouble();
          if (!std::isfinite(noLoadCurrent) || !std::isfinite(noLoadLoss) ||
              noLoadLoss <= 0.0 || noLoadCurrent <= noLoadLoss)
            errors << QStringLiteral("%1 needs finite magnetizing current "
                                     "greater than positive no-load loss.")
                          .arg(component.id);
        }
      }
      if (component.kind == QStringLiteral("series-switch") ||
          component.kind == QStringLiteral("switch")) {
        const double openResistance =
            component.parameters.value(QStringLiteral("openResistanceOhm"), 1e6)
                .toDouble();
        const double closedResistance =
            component.parameters
                .value(QStringLiteral("closedResistanceOhm"), 1e-3)
                .toDouble();
        if (!std::isfinite(openResistance) || openResistance <= 0.0 ||
            !std::isfinite(closedResistance) || closedResistance <= 0.0)
          errors << QStringLiteral("%1 needs positive finite open and closed "
                                   "switch resistances.")
                        .arg(component.id);
        if (!component.parameters.value(QStringLiteral("closed"), true)
                 .toBool())
          warnings << QStringLiteral("%1 is open and will not connect its "
                                     "buses in the power-flow initialization.")
                          .arg(component.id);
      }
      if ((component.kind == QStringLiteral("pi-line") ||
           component.kind == QStringLiteral("ssn-pi-line") ||
           component.kind == QStringLiteral("ssn-rlc") ||
           component.kind == QStringLiteral("rx-line")) &&
          (resistance == 0.0 || inductance == 0.0))
        warnings << QStringLiteral("%1 has zero series resistance or "
                                   "inductance; check the initial values.")
                        .arg(component.id);
      lines.push_back(component);
      if (fromConnected && toConnected &&
          ((component.kind != QStringLiteral("series-switch") &&
            component.kind != QStringLiteral("switch")) ||
           component.parameters.value(QStringLiteral("closed"), true)
               .toBool())) {
        const std::size_t from = busIndex.at(fromBus);
        const std::size_t to = busIndex.at(toBus);
        graph[from].push_back(to);
        graph[to].push_back(from);
      }
    } else if (component.kind == QStringLiteral("shunt")) {
      if (component.connections.size() != 1 ||
          !busIndex.count(component.connections.value(0))) {
        errors << QStringLiteral(
            "Each shunt must connect to exactly one existing bus.");
        continue;
      }
      const double conductance =
          component.parameters.value(QStringLiteral("conductanceS"), 1e-6)
              .toDouble();
      const double susceptance =
          component.parameters.value(QStringLiteral("susceptanceS"), 0.0)
              .toDouble();
      if (!std::isfinite(conductance) || conductance < 0.0 ||
          !std::isfinite(susceptance))
        errors << QStringLiteral("Shunt conductance and susceptance must be "
                                 "finite; conductance cannot be negative.");
      if (conductance == 0.0 && susceptance == 0.0)
        warnings << QStringLiteral("%1 has zero initial conductance and "
                                   "susceptance; it has no effect.")
                        .arg(component.id);
      shunts.push_back(component);
    } else if (component.kind == QStringLiteral("ssn-inductor") ||
               component.kind == QStringLiteral("ssn-capacitor")) {
      if (component.connections.size() != 1 ||
          !busIndex.count(component.connections.value(0))) {
        errors << QStringLiteral("Each SSN capacitor or inductor connects to "
                                 "one bus and is grounded internally.");
        continue;
      }
      const bool capacitor = component.kind == QStringLiteral("ssn-capacitor");
      const QString parameter = capacitor ? QStringLiteral("capacitanceF")
                                          : QStringLiteral("inductanceH");
      const double value =
          component.parameters.value(parameter, capacitor ? 10e-6 : 0.5)
              .toDouble();
      if (!std::isfinite(value) || value <= 0.0)
        errors << QStringLiteral("%1 needs a positive finite initial %2.")
                      .arg(component.id, capacitor
                                             ? QStringLiteral("capacitance")
                                             : QStringLiteral("inductance"));
      ssnPassives.push_back(component);
    } else if (component.kind == QStringLiteral("piecewise-linear-inductor")) {
      if (component.connections.size() != 1 ||
          !busIndex.count(component.connections.value(0))) {
        errors << QStringLiteral("Each piecewise-linear inductor connects to "
                                 "one bus and is grounded internally.");
        continue;
      }
      const double inductance =
          component.parameters.value(QStringLiteral("inductanceH"), 0.01)
              .toDouble();
      const double kneeCurrent =
          component.parameters.value(QStringLiteral("kneeCurrentA"), 100.0)
              .toDouble();
      const double saturationCurrent =
          component.parameters
              .value(QStringLiteral("saturationCurrentA"), 200.0)
              .toDouble();
      const double saturationInductance =
          component.parameters
              .value(QStringLiteral("saturationInductanceH"), 0.001)
              .toDouble();
      if (!std::isfinite(inductance) || inductance <= 0.0 ||
          !std::isfinite(kneeCurrent) || kneeCurrent <= 0.0 ||
          !std::isfinite(saturationCurrent) ||
          saturationCurrent <= kneeCurrent ||
          !std::isfinite(saturationInductance) || saturationInductance <= 0.0 ||
          saturationInductance > inductance)
        errors << QStringLiteral(
                      "%1 needs positive inductances, a positive knee current, "
                      "and a higher saturation current; saturated inductance "
                      "cannot exceed unsaturated inductance.")
                      .arg(component.id);
      warnings
          << QStringLiteral(
                 "%1 uses its unsaturated inductance for power-flow "
                 "initialization; DP uses a fundamental describing-function "
                 "approximation and EMT uses the time-domain piecewise "
                 "saturation characteristic.")
                 .arg(component.id);
      piecewiseInductors.push_back(component);
    } else if (component.kind == QStringLiteral("pq-load") ||
               component.kind == QStringLiteral("rx-load") ||
               component.kind == QStringLiteral("ssn-impedance-load") ||
               component.kind == QStringLiteral("ssn-induction-motor") ||
               component.kind == QStringLiteral("current-source") ||
               component.kind == QStringLiteral("controlled-current-source")) {
      if (component.connections.size() != 1 ||
          !busIndex.count(component.connections.value(0))) {
        errors << QStringLiteral("%1 must connect to exactly one existing bus.")
                      .arg(component.id);
        continue;
      }
      const double active =
          component.parameters.value(QStringLiteral("activePowerW"), 30000.0)
              .toDouble();
      const double reactive =
          component.parameters
              .value(QStringLiteral("reactivePowerVar"), 15000.0)
              .toDouble();
      if (!std::isfinite(active) || active < 0.0 || !std::isfinite(reactive))
        errors << QStringLiteral(
            "Load values must be finite; active power cannot be negative.");
      if (component.kind == QStringLiteral("ssn-induction-motor")) {
        const int polePairs =
            component.parameters.value(QStringLiteral("polePairs"), 2).toInt();
        const double rs = component.parameters
                              .value(QStringLiteral("statorResistanceOhm"), 2.0)
                              .toDouble();
        const double rr = component.parameters
                              .value(QStringLiteral("rotorResistanceOhm"), 1.5)
                              .toDouble();
        const double ls = component.parameters
                              .value(QStringLiteral("statorInductanceH"), 0.16)
                              .toDouble();
        const double lr =
            component.parameters.value(QStringLiteral("rotorInductanceH"), 0.16)
                .toDouble();
        const double lm = component.parameters
                              .value(QStringLiteral("mutualInductanceH"), 0.15)
                              .toDouble();
        const double inertia =
            component.parameters.value(QStringLiteral("rotorInertiaKgM2"), 0.05)
                .toDouble();
        const double damping =
            component.parameters
                .value(QStringLiteral("mechanicalDampingNmS"), 0.003)
                .toDouble();
        if (polePairs <= 0 || !std::isfinite(rs) || rs < 0.0 ||
            !std::isfinite(rr) || rr < 0.0 || !std::isfinite(ls) ||
            !std::isfinite(lr) || !std::isfinite(lm) || ls <= lm || lr <= lm ||
            lm <= 0.0 || !std::isfinite(inertia) || inertia <= 0.0 ||
            !std::isfinite(damping) || damping < 0.0)
          errors << QStringLiteral(
                        "%1 needs positive pole pairs, valid winding "
                        "resistances, total winding inductances above mutual "
                        "inductance, and positive inertia.")
                        .arg(component.id);
        if (active <= 0.0 || reactive <= 0.0)
          errors << QStringLiteral("%1 needs positive initial P and Q to solve "
                                   "its induction-motor operating point.")
                        .arg(component.id);
        warnings << QStringLiteral(
                        "%1 must have a PF P/Q point consistent with its "
                        "configured motor equivalent circuit; the EMT "
                        "initializer checks slip and torque consistency.")
                        .arg(component.id);
      }
      if (active == 0.0 && reactive == 0.0)
        warnings << QStringLiteral(
                        "%1 has zero initial P and Q; it will not draw power.")
                        .arg(component.id);
      loads.push_back(component);
    } else {
      errors << QStringLiteral("%1 is in the EMT 3-phase library but its C++ "
                               "generator is not enabled yet.")
                    .arg(component.kind);
    }
  }

  if (sources.size() > 1)
    errors << QStringLiteral(
        "Use one voltage source, or remove the voltage sources and let the "
        "highest-rated generator or grid-forming inverter anchor EMT "
        "initialization.");
  const Component *slackGenerator = nullptr;
  if (sources.empty()) {
    for (const Component &generator : pvGenerators) {
      const QString role =
          generator.parameters
              .value(QStringLiteral("powerFlowRole"), QStringLiteral("PV"))
              .toString();
      if (role == QStringLiteral("PQ"))
        continue;
      const double rated =
          generator.parameters
              .value(
                  QStringLiteral("ratedApparentPowerVA"),
                  std::hypot(generator.parameters
                                 .value(QStringLiteral("activePowerW"), 0.0)
                                 .toDouble(),
                             generator.parameters
                                 .value(QStringLiteral("reactivePowerVar"), 0.0)
                                 .toDouble()))
              .toDouble();
      const double previousRating =
          slackGenerator
              ? slackGenerator->parameters
                    .value(
                        QStringLiteral("ratedApparentPowerVA"),
                        std::hypot(
                            slackGenerator->parameters
                                .value(QStringLiteral("activePowerW"), 0.0)
                                .toDouble(),
                            slackGenerator->parameters
                                .value(QStringLiteral("reactivePowerVar"), 0.0)
                                .toDouble()))
                    .toDouble()
              : -1.0;
      const bool explicitReference = role == QStringLiteral("VD");
      const bool previousIsExplicitReference =
          slackGenerator &&
          slackGenerator->parameters
                  .value(QStringLiteral("powerFlowRole"), QStringLiteral("PV"))
                  .toString() == QStringLiteral("VD");
      if (!slackGenerator ||
          (explicitReference && !previousIsExplicitReference) ||
          (explicitReference == previousIsExplicitReference &&
           rated > previousRating))
        slackGenerator = &generator;
    }
  }
  if (sources.empty() && !slackGenerator)
    errors << QStringLiteral(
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
      errors << QStringLiteral(
          "Network-injection voltage must be greater than zero.");
    else if (sourceVoltage < 1.0)
      warnings << QStringLiteral(
          "The VD source voltage is below 1 V; check its initial value.");
  } else if (slackGenerator) {
    slackBus = slackGenerator->connections.front();
    sourceVoltage = slackGenerator->parameters
                        .value(QStringLiteral("voltageV"), nominalVoltage)
                        .toDouble();
    if (!std::isfinite(sourceVoltage) || sourceVoltage <= 0.0)
      errors << QStringLiteral("%1 voltage setpoint must be greater than zero.")
                    .arg(slackGenerator->id);
  }
  std::map<QString, double> busNominalVoltages;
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
        errors << QStringLiteral("Transformer %1 primary voltage does not "
                                 "match connected bus %2.")
                      .arg(branch.id, bus0);
      if (std::abs(busNominalVoltages.at(bus1) - secondary) >
          qMax(1e-6, secondary * 1e-6))
        errors << QStringLiteral("Transformer %1 secondary voltage does not "
                                 "match connected bus %2.")
                      .arg(branch.id, bus1);
    } else if (std::abs(busNominalVoltages.at(bus0) -
                        busNominalVoltages.at(bus1)) >
               qMax(1e-6, qMax(busNominalVoltages.at(bus0),
                               busNominalVoltages.at(bus1)) *
                              1e-6)) {
      errors << QStringLiteral(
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
      errors
          << QStringLiteral(
                 "%1 has no feasible PCC power at its connected bus voltage.")
                 .arg(inverter.id);
  }
  if (sources.size() == 1)
    for (const Component &generator : pvGenerators)
      if (generator.connections.front() == sources.front().connections.front())
        errors << QStringLiteral(
                      "A PV generator cannot share the VD source bus (%1).")
                      .arg(generator.connections.front());
  if (!slackBus.isEmpty() && !buses.empty()) {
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
      errors << QStringLiteral(
          "Every bus must be electrically connected to the VD source.");
  }

  if (!errors.isEmpty())
    return {{QStringLiteral("runnable"), false},
            {QStringLiteral("errors"), errors},
            {QStringLiteral("warnings"), warnings}};

  // Keep the generated example readable even when its source model uses UUIDs
  // (as CIM imports commonly do). These names are only applied to the emitted
  // C++ text; the original IDs remain the keys for connections and events.
  std::map<QString, QString> generatedComponentNames;
  std::map<QString, int> generatedNameCounts;
  const auto nameComponent = [&](const Component &component,
                                 const QString &prefix) {
    const int index = ++generatedNameCounts[prefix];
    generatedComponentNames[component.id] = prefix + QString::number(index);
  };
  const auto nameComponents = [&](const std::vector<Component> &items,
                                  const QString &prefix) {
    for (const Component &component : items)
      nameComponent(component, prefix);
  };
  nameComponents(sources, QStringLiteral("source"));
  nameComponents(pvGenerators, QStringLiteral("generator"));
  nameComponents(pqInverters, QStringLiteral("inverter"));
  for (const Component &line : lines)
    nameComponent(line, isTransformerKind(line.kind)
                            ? QStringLiteral("transformer")
                            : QStringLiteral("line"));
  nameComponents(loads, QStringLiteral("load"));
  nameComponents(shunts, QStringLiteral("shunt"));
  nameComponents(piecewiseInductors, QStringLiteral("inductor"));
  for (const Component &passive : ssnPassives)
    nameComponent(passive, passive.kind == QStringLiteral("ssn-capacitor")
                               ? QStringLiteral("capacitor")
                               : QStringLiteral("inductor"));

  QString code = QString::fromUtf8(
                     R"CPP(// Generated from the DPsim blank 3-phase EMT canvas.
#include <DPsim.h>
#include <dpsim/Event.h>
#include <dpsim-models/EMT/EMT_Ph3_SSN_InductionMotor.h>
#include <dpsim-models/EMT/EMT_Ph3_SSN_Transformer.h>
#include <algorithm>
#include <functional>
#include <iostream>
#include <utility>

using namespace CPS;
using namespace DPsim;

class CanvasCallbackEvent final : public Event {
public:
  CanvasCallbackEvent(Real time, std::function<void()> callback)
      : Event(time), mCallback(std::move(callback)) {}
  void execute() override { mCallback(); }

private:
  std::function<void()> mCallback;
};

int main() {
  const Real frequency = %1;
  const Real timeStep = %2;
  const Real finalTime = %3;
  const Real nominalVoltage = %4;
  const Real sourceVoltageRms = %5;
  const MatrixComp sourceVoltage = Math::singlePhaseVariableToThreePhase(
      Complex(sourceVoltageRms, 0.0));

)CPP")
                     .arg(number(frequency), number(timeStep), number(duration),
                          number(nominalVoltage), number(sourceVoltage));

  for (const Bus &bus : buses)
    code +=
        QStringLiteral(
            "  auto %1PF = SimNode<Complex>::make(%2, PhaseType::Single);\n")
            .arg(bus.variable, cppString(bus.id));
  code += QLatin1Char('\n');
  if (!sources.empty())
    code += QStringLiteral(
                "  auto sourcePF = SP::Ph1::NetworkInjection::make(%1);\n"
                "  sourcePF->setParameters(sourceVoltageRms);\n"
                "  sourcePF->setBaseVoltage(%2);\n"
                "  sourcePF->modifyPowerFlowBusType(PowerflowBusType::VD);\n"
                "  sourcePF->connect({%3PF});\n")
                .arg(cppString(sources.front().id), number(sourceVoltage),
                     busVariables.at(sources.front().connections.front()));
  for (const Component &generator : pvGenerators) {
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
        slackGenerator && generator.id == slackGenerator->id
            ? QStringLiteral("VD")
            : (requestedRole == QStringLiteral("PQ") ? QStringLiteral("PQ")
                                                     : QStringLiteral("PV"));
    const double voltage =
        generator.parameters.value(QStringLiteral("voltageV"), busVoltage)
            .toDouble();
    code +=
        QStringLiteral("  auto %1PF = SP::Ph1::SynchronGenerator::make(%2);\n")
            .arg(variable, cppString(generator.id));
    code += QStringLiteral(
                "  %1PF->setParameters(%2, %5, %3, %4, PowerflowBusType::%6);\n"
                "  %1PF->setBaseVoltage(%5);\n"
                "  %1PF->modifyPowerFlowBusType(PowerflowBusType::%6);\n"
                "  %1PF->connect({%7PF});\n")
                .arg(variable, number(rated), number(active), number(voltage),
                     number(busVoltage), generatorBusType,
                     busVariables.at(generator.connections.front()));
  }
  for (const Component &inverter : pqInverters) {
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
    code +=
        QStringLiteral("  auto %1PF = SP::Ph1::Load::make(%2);\n"
                       "  %1PF->setParameters(%3, %4, %5);\n"
                       "  %1PF->modifyPowerFlowBusType(PowerflowBusType::PQ);\n"
                       "  %1PF->connect({%6PF});\n")
            .arg(variable, cppString(inverter.id + QStringLiteral("_PF")),
                 number(-pPcc), number(-qPcc), number(busVoltage),
                 busVariables.at(inverter.connections.front()));
  }
  for (const Component &line : lines) {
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
      code +=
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
    code += QStringLiteral("  auto %1PF = SP::Ph1::PiLine::make(%2);\n")
                .arg(variable, cppString(line.id));
    code += QStringLiteral("  %1PF->setParameters(%2, %3, %4, 1e-6);\n")
                .arg(variable, number(resistance), number(inductance),
                     number(capacitance));
    const QString referenceBus = line.connections.value(0).isEmpty()
                                     ? line.connections.value(1)
                                     : line.connections.value(0);
    code += QStringLiteral("  %1PF->setBaseVoltage(%2);\n")
                .arg(variable, number(busNominalVoltages.at(referenceBus)));
    code += QStringLiteral("  %1PF->connect({%2, %3});\n")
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
    code += QStringLiteral("  auto %1PF = SP::Ph1::Load::make(%2);\n")
                .arg(variable, cppString(load.id));
    code += QStringLiteral("  %1PF->setParameters(%2, %3, %4);\n")
                .arg(variable, number(active), number(reactive),
                     number(busNominalVoltages.at(load.connections.front())));
    code += QStringLiteral(
                "  %1PF->modifyPowerFlowBusType(PowerflowBusType::PQ);\n")
                .arg(variable);
    code += QStringLiteral("  %1PF->connect({%2PF});\n")
                .arg(variable, busVariables.at(load.connections.front()));
  }
  for (const Component &shunt : shunts) {
    const QString variable = safeId(shunt.id);
    const double conductance =
        shunt.parameters.value(QStringLiteral("conductanceS"), 1e-6).toDouble();
    const double susceptance =
        shunt.parameters.value(QStringLiteral("susceptanceS"), 0.0).toDouble();
    code += QStringLiteral("  auto %1PF = SP::Ph1::Shunt::make(%2);\n")
                .arg(variable, cppString(shunt.id));
    code += QStringLiteral("  %1PF->setParameters(%2, %3);\n"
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
    code +=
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
    code += QStringLiteral("  auto %1PF = SP::Ph1::Shunt::make(%2);\n"
                           "  %1PF->setParameters(0.0, %3);\n"
                           "  %1PF->setBaseVoltage(%4);\n"
                           "  %1PF->connect({%5PF});\n")
                .arg(variable, cppString(passive.id), number(susceptance),
                     number(busNominalVoltages.at(passive.connections.front())),
                     busVariables.at(passive.connections.front()));
  }
  code += QStringLiteral("\n  SystemComponentList componentsPF;\n");
  if (!sources.empty())
    code += QStringLiteral("  componentsPF.push_back(sourcePF);\n");
  for (const Component &line : lines)
    code += QStringLiteral("  componentsPF.push_back(%1PF);\n")
                .arg(safeId(line.id));
  for (const Component &load : loads)
    code += QStringLiteral("  componentsPF.push_back(%1PF);\n")
                .arg(safeId(load.id));
  for (const Component &shunt : shunts)
    code += QStringLiteral("  componentsPF.push_back(%1PF);\n")
                .arg(safeId(shunt.id));
  for (const Component &inductor : piecewiseInductors)
    code += QStringLiteral("  componentsPF.push_back(%1PF);\n")
                .arg(safeId(inductor.id));
  for (const Component &passive : ssnPassives)
    code += QStringLiteral("  componentsPF.push_back(%1PF);\n")
                .arg(safeId(passive.id));
  for (const Component &generator : pvGenerators)
    code += QStringLiteral("  componentsPF.push_back(%1PF);\n")
                .arg(safeId(generator.id));
  for (const Component &inverter : pqInverters)
    code += QStringLiteral("  componentsPF.push_back(%1PF);\n")
                .arg(safeId(inverter.id));
  code += QStringLiteral(
      "  auto systemPF = SystemTopology(frequency, SystemNodeList{");
  for (std::size_t i = 0; i < buses.size(); ++i) {
    if (i)
      code += QStringLiteral(", ");
    code += buses[i].variable + QStringLiteral("PF");
  }
  code += QStringLiteral(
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
    code +=
        QStringLiteral("  const Complex %1Phasor = %1PF->voltage()(0, 0);\n"
                       "  auto %1EMT = EMT::SimNode::make(%2, PhaseType::ABC,\n"
                       "      std::vector<Complex>{%1Phasor, %1Phasor * "
                       "SHIFT_TO_PHASE_B, %1Phasor * SHIFT_TO_PHASE_C});\n")
            .arg(bus.variable, cppString(bus.id));
  }
  if (!sources.empty() &&
      sources.front().kind == QStringLiteral("voltage-source"))
    code += QStringLiteral(
                "\n  auto sourceEMT = EMT::Ph3::VoltageSource::make(%1);\n")
                .arg(cppString(sources.front().id));
  else if (!sources.empty() &&
           sources.front().kind == QStringLiteral("controlled-voltage-source"))
    code += QStringLiteral("\n  auto sourceEMT = "
                           "EMT::Ph3::ControlledVoltageSource::make(%1);\n")
                .arg(cppString(sources.front().id));
  else if (!sources.empty() &&
           sources.front().kind == QStringLiteral("voltage-source-norton"))
    code +=
        QStringLiteral(
            "\n  auto sourceEMT = EMT::Ph3::VoltageSourceNorton::make(%1);\n")
            // Keep the EMT Norton source out of the name-based PF attribute
            // copy: it is paired with a PF network injection, a different
            // model whose internal voltage/current matrices do not match.
            .arg(cppString(sources.front().id + QStringLiteral("_EMT")));
  else if (!sources.empty())
    code += QStringLiteral(
                "\n  auto sourceEMT = EMT::Ph3::NetworkInjection::make(%1);\n")
                .arg(cppString(sources.front().id));
  if (!sources.empty() &&
      sources.front().kind == QStringLiteral("controlled-voltage-source"))
    code += QStringLiteral("  sourceEMT->setParameters((RMS3PH_TO_PEAK1PH * "
                           "Math::singlePhaseVariableToThreePhase(Complex("
                           "sourceVoltageRms, 0.0))).real());\n");
  else if (!sources.empty() &&
           sources.front().kind == QStringLiteral("voltage-source-norton")) {
    const double resistance =
        sources.front()
            .parameters.value(QStringLiteral("resistanceOhm"), 0.1)
            .toDouble();
    code +=
        QStringLiteral("  sourceEMT->setParameters(Complex(RMS3PH_TO_PEAK1PH * "
                       "sourceVoltageRms, 0.0), frequency, %1);\n")
            .arg(number(resistance));
  } else if (!sources.empty())
    code += QStringLiteral(
        "  sourceEMT->setParameters(sourceVoltage, frequency);\n");
  if (!sources.empty() &&
      (sources.front().kind == QStringLiteral("voltage-source") ||
       sources.front().kind == QStringLiteral("controlled-voltage-source") ||
       sources.front().kind == QStringLiteral("voltage-source-norton")))
    code +=
        QStringLiteral("  sourceEMT->connect({EMT::SimNode::GND, %1EMT});\n")
            .arg(busVariables.at(sources.front().connections.front()));
  else if (!sources.empty())
    code += QStringLiteral("  sourceEMT->connect({%1EMT});\n")
                .arg(busVariables.at(sources.front().connections.front()));
  for (const Component &generator : pvGenerators) {
    const QString variable = safeId(generator.id);
    if (generator.kind == QStringLiteral("ssn-gfm")) {
      const double active =
          generator.parameters.value(QStringLiteral("activePowerW"), 30000.0)
              .toDouble();
      const double voltage =
          generator.parameters
              .value(QStringLiteral("voltageV"),
                     busNominalVoltages.at(generator.connections.front()))
              .toDouble();
      const double nominalPeakPhaseVoltage = std::sqrt(2.0 / 3.0) * voltage;
      const double ratedApparentPower =
          generator.parameters
              .value(QStringLiteral("ratedApparentPowerVA"), 100000.0)
              .toDouble();
      const double omega = 2.0 * 3.14159265358979323846 * frequency;
      const GfmPhysicalParameters gfmParameters = scaleGfmParameters(
          generator.parameters, voltage, ratedApparentPower, frequency);
      const GfmControllerParameters controllerParameters =
          scaleGfmControllerParameters(generator.parameters, gfmParameters);
      const double voltageDroopGain =
          generator.parameters
              .value(QStringLiteral("voltageDroopGain"), 1.0 / 15.0)
              .toDouble();
      const double reactiveIntegralGain =
          generator.parameters
              .value(QStringLiteral("reactiveIntegralGain"), 0.3)
              .toDouble();
      const double reactiveDroopCutoffHz =
          generator.parameters
              .value(QStringLiteral("reactiveDroopCutoffHz"), 10.0)
              .toDouble();
      code += QStringLiteral(
                  "  const Real %1ReactivePowerFromPF = "
                  "%1PF->getApparentPower().imag();\n"
                  "  auto %1EMT = EMT::Ph3::SSN_GFM::make(%2);\n"
                  "  const Real %1Lf = %13;\n"
                  "  const Real %1Cf = %14;\n"
                  "  const Real %1Rf = %15;\n"
                  "  const Real %1Rc = %16;\n"
                  "  const Real %1Omega = %12;\n"
                  "  const Real %1KpVoltage = %17;\n"
                  "  const Real %1KiVoltage = %18;\n"
                  "  const Real %1KpCurrent = %19;\n"
                  "  const Real %1KiCurrent = %20;\n"
                  "  %1EMT->setNumericalLinearizationParameters(1e-6, 1e-8);\n"
                  "  %1EMT->setParameters(%1Lf, %1Cf, %1Rf, %1Rc, %3, %1Omega, "
                  "%4,\n"
                  "      %1ReactivePowerFromPF, %6, %7, %8, %9,\n"
                  "      %1KpVoltage, %1KiVoltage, %1KpCurrent, %1KiCurrent,\n"
                  "      %21, %22, %23);\n"
                  "  %1EMT->setGridCurrentFeedforward(%24);\n"
                  "  %1EMT->setVirtualImpedance(%25, %26);\n"
                  "  %1EMT->setReactivePowerDroop(%10, 2.0 * "
                  "3.14159265358979323846 * %11);\n"
                  "  %1EMT->connect({EMT::SimNode::GND, %5EMT});\n")
                  .arg(variable)
                  .arg(cppString(generator.id + QStringLiteral("_EMT")))
                  .arg(number(nominalPeakPhaseVoltage))
                  .arg(number(active))
                  .arg(busVariables.at(generator.connections.front()))
                  .arg(number(gfmParameters.virtualInertiaKgM2))
                  .arg(number(gfmParameters.dampingCoefficient))
                  .arg(number(voltageDroopGain))
                  .arg(number(reactiveIntegralGain))
                  .arg(number(gfmParameters.reactivePowerDroopVoltsPerVar))
                  .arg(number(reactiveDroopCutoffHz))
                  .arg(number(omega))
                  .arg(number(gfmParameters.filterInductanceH))
                  .arg(number(gfmParameters.filterCapacitanceF))
                  .arg(number(gfmParameters.filterResistanceOhm))
                  .arg(number(gfmParameters.converterResistanceOhm))
                  .arg(number(controllerParameters.kpVoltage))
                  .arg(number(controllerParameters.kiVoltage))
                  .arg(number(controllerParameters.kpCurrent))
                  .arg(number(controllerParameters.kiCurrent))
                  .arg(number(controllerParameters.activeDampingGain))
                  .arg(number(controllerParameters.powerFilterCutoffHz))
                  .arg(number(controllerParameters.delayBandwidthRadPerSecond))
                  .arg(number(controllerParameters.gridCurrentFeedforward))
                  .arg(number(controllerParameters.virtualResistanceOhm))
                  .arg(number(controllerParameters.virtualReactanceOhm));
    } else if (generator.kind == QStringLiteral("ssn-synchronous-generator")) {
      const double rated =
          generator.parameters
              .value(QStringLiteral("ratedApparentPowerVA"), 100000.0)
              .toDouble();
      const double voltage =
          generator.parameters
              .value(QStringLiteral("voltageV"),
                     busNominalVoltages.at(generator.connections.front()))
              .toDouble();
      const double inertia =
          generator.parameters.value(QStringLiteral("inertiaSeconds"), 3.5)
              .toDouble();
      const double resistance =
          generator.parameters.value(QStringLiteral("resistancePu"), 0.003)
              .toDouble();
      const double xdTransient =
          generator.parameters.value(QStringLiteral("xdTransientPu"), 0.3)
              .toDouble();
      const double xqTransient =
          generator.parameters.value(QStringLiteral("xqTransientPu"), 0.55)
              .toDouble();
      const double xd =
          generator.parameters.value(QStringLiteral("xdPu"), 1.8).toDouble();
      const double xq =
          generator.parameters.value(QStringLiteral("xqPu"), 1.7).toDouble();
      const double td0Transient =
          generator.parameters.value(QStringLiteral("td0TransientSeconds"), 8.0)
              .toDouble();
      const double tq0Transient =
          generator.parameters.value(QStringLiteral("tq0TransientSeconds"), 0.4)
              .toDouble();
      const double damping =
          generator.parameters.value(QStringLiteral("dampingPu"), 1.0)
              .toDouble();
      const QString bus = busVariables.at(generator.connections.front());
      code += QStringLiteral(
                  "  const Complex %1SolvedVoltage = %2PF->voltage()(0, 0);\n")
                  .arg(variable, bus);
      code +=
          QStringLiteral(
              "  const Complex %1SolvedPower = %1PF->getApparentPower();\n"
              "  auto %1EMT = "
              "EMT::Ph3::SSN::SynchronGenerator4Order::make(%2);\n")
              .arg(variable, cppString(generator.id + QStringLiteral("_EMT")));
      QString parameters = QStringLiteral(
          "  %1EMT->setParametersOperationalPerUnit(%2, %3, frequency, %4, %5, "
          "%6, %7, %8, %9, %10, %11, %12);\n");
      parameters = parameters.arg(variable)
                       .arg(number(rated))
                       .arg(number(voltage))
                       .arg(number(inertia))
                       .arg(number(resistance))
                       .arg(number(xdTransient))
                       .arg(number(xqTransient))
                       .arg(number(xd))
                       .arg(number(xq))
                       .arg(number(td0Transient))
                       .arg(number(tq0Transient))
                       .arg(number(damping));
      code += parameters;
      QString initialValues = QStringLiteral(
          "  %1EMT->setPowerflowInitialValues(%1SolvedPower.real() / %2, "
          "%1SolvedPower.imag() / %2,\n"
          "      std::abs(%1SolvedVoltage) / %3, "
          "std::arg(%1SolvedVoltage));\n");
      initialValues =
          initialValues.arg(variable).arg(number(rated)).arg(number(voltage));
      code += initialValues;
      code += QStringLiteral("  %1EMT->connect({EMT::SimNode::GND, %2EMT});\n")
                  .arg(variable, bus);
    } else if (generator.kind == QStringLiteral("vsi-voltage-control-vco")) {
      const double voltage =
          generator.parameters
              .value(QStringLiteral("voltageV"),
                     busNominalVoltages.at(generator.connections.front()))
              .toDouble();
      const double lf = generator.parameters
                            .value(QStringLiteral("filterInductanceH"), 100e-6)
                            .toDouble();
      const double cf = generator.parameters
                            .value(QStringLiteral("filterCapacitanceF"), 2.5e-3)
                            .toDouble();
      const double rf =
          generator.parameters
              .value(QStringLiteral("filterResistanceOhm"), 2.07e-3)
              .toDouble();
      const double rc =
          generator.parameters
              .value(QStringLiteral("couplingResistanceOhm"), 10e-6)
              .toDouble();
      code += QStringLiteral(
                  "  auto %1EMT = EMT::Ph3::VSIVoltageControlVCO::make(%2, %2, "
                  "Logger::Level::off, false);\n"
                  "  %1EMT->setParameters(2.0 * 3.14159265358979323846 * "
                  "frequency, %3, 0.0);\n"
                  "  %1EMT->setControllerParameters(0.25, 0.2, 0.25, 1.0, 2.0 "
                  "* 3.14159265358979323846 * frequency);\n"
                  "  %1EMT->setFilterParameters(%4, %5, %6, %7);\n"
                  "  %1EMT->withControl(true);\n"
                  "  %1EMT->connect({%8EMT});\n")
                  .arg(variable, cppString(generator.id),
                       number(voltage * std::sqrt(3.0 / 2.0)), number(lf),
                       number(cf), number(rf), number(rc),
                       busVariables.at(generator.connections.front()));
    } else if (generator.kind ==
               QStringLiteral("synchronous-generator-transient-stability")) {
      const double rated =
          generator.parameters
              .value(QStringLiteral("ratedApparentPowerVA"), 100000.0)
              .toDouble();
      const double voltage =
          generator.parameters
              .value(QStringLiteral("voltageV"),
                     busNominalVoltages.at(generator.connections.front()))
              .toDouble();
      const double inertia =
          generator.parameters.value(QStringLiteral("inertiaSeconds"), 3.5)
              .toDouble();
      const double resistance =
          generator.parameters.value(QStringLiteral("resistancePu"), 0.003)
              .toDouble();
      const double transientReactance =
          generator.parameters
              .value(QStringLiteral("transientReactancePu"), 0.3)
              .toDouble();
      const double damping =
          generator.parameters.value(QStringLiteral("dampingPu"), 1.0)
              .toDouble();
      const QString bus = busVariables.at(generator.connections.front());
      code +=
          QStringLiteral(
              "  const Complex %1SolvedPower = %1PF->getApparentPower();\n"
              "  auto %1EMT = EMT::Ph3::SynchronGeneratorTrStab::make(%2);\n"
              "  %1EMT->setStandardParametersPU(%3, %4, frequency, %5, %6, %7, "
              "%8);\n"
              "  %1EMT->setInitialValues(%1SolvedPower, "
              "%1SolvedPower.real());\n"
              "  %1EMT->connect({%9EMT});\n")
              .arg(variable)
              .arg(cppString(generator.id))
              .arg(number(rated))
              .arg(number(voltage))
              .arg(number(transientReactance))
              .arg(number(inertia))
              .arg(number(resistance))
              .arg(number(damping))
              .arg(bus);
    } else if (generator.kind == QStringLiteral("synchronous-generator-4pcm")) {
      const double rated =
          generator.parameters
              .value(QStringLiteral("ratedApparentPowerVA"), 100000.0)
              .toDouble();
      const double voltage =
          generator.parameters
              .value(QStringLiteral("voltageV"),
                     busNominalVoltages.at(generator.connections.front()))
              .toDouble();
      const double inertia =
          generator.parameters.value(QStringLiteral("inertiaSeconds"), 3.5)
              .toDouble();
      const double xd =
          generator.parameters.value(QStringLiteral("xdPu"), 1.8).toDouble();
      const double xq =
          generator.parameters.value(QStringLiteral("xqPu"), 1.7).toDouble();
      const double x0 =
          generator.parameters.value(QStringLiteral("x0Pu"), 0.1).toDouble();
      const double xdt =
          generator.parameters.value(QStringLiteral("xdTransientPu"), 0.3)
              .toDouble();
      const double xqt =
          generator.parameters.value(QStringLiteral("xqTransientPu"), 0.55)
              .toDouble();
      const double td =
          generator.parameters.value(QStringLiteral("td0TransientSeconds"), 8.0)
              .toDouble();
      const double tq =
          generator.parameters.value(QStringLiteral("tq0TransientSeconds"), 0.4)
              .toDouble();
      const QString bus = busVariables.at(generator.connections.front());
      code +=
          QStringLiteral(
              "  auto %1EMT = EMT::Ph3::SynchronGenerator4OrderPCM::make(%2);\n"
              "  %1EMT->setOperationalParametersPerUnit(%3, %4, frequency, %5, "
              "%6, %7, %8, %9, %10, %11, %12);\n"
              "  %1EMT->setDamping(%13);\n"
              "  %1EMT->connect({%14EMT});\n")
              .arg(variable, cppString(generator.id))
              .arg(number(rated))
              .arg(number(voltage))
              .arg(number(inertia))
              .arg(number(xd))
              .arg(number(xq))
              .arg(number(x0))
              .arg(number(xdt))
              .arg(number(xqt))
              .arg(number(td))
              .arg(number(tq))
              .arg(number(
                  generator.parameters.value(QStringLiteral("dampingPu"), 0.0)
                      .toDouble()))
              .arg(bus);
    } else if (generator.kind ==
                   QStringLiteral("synchronous-generator-dq-trapezoidal") ||
               generator.kind ==
                   QStringLiteral("synchronous-generator-dq-ode")) {
      const double rated =
          generator.parameters
              .value(QStringLiteral("ratedApparentPowerVA"), 100000.0)
              .toDouble();
      const double voltage =
          generator.parameters
              .value(QStringLiteral("voltageV"),
                     busNominalVoltages.at(generator.connections.front()))
              .toDouble();
      const double inertia =
          generator.parameters.value(QStringLiteral("inertiaSeconds"), 3.7)
              .toDouble();
      const int poles =
          generator.parameters.value(QStringLiteral("poleNumber"), 2).toInt();
      const double fieldCurrent =
          generator.parameters
              .value(QStringLiteral("nominalFieldCurrentA"), 1300.0)
              .toDouble();
      const double statorResistance =
          generator.parameters
              .value(QStringLiteral("statorResistancePu"), 0.003)
              .toDouble();
      const double leakageInductance =
          generator.parameters
              .value(QStringLiteral("leakageInductancePu"), 0.15)
              .toDouble();
      const QString bus = busVariables.at(generator.connections.front());
      const QString modelClass =
          generator.kind == QStringLiteral("synchronous-generator-dq-ode")
              ? QStringLiteral("SynchronGeneratorDQODE")
              : QStringLiteral("SynchronGeneratorDQTrapez");
      code +=
          QStringLiteral("  auto %1EMT = EMT::Ph3::%2::make(%3);\n"
                         "  %1EMT->setParametersOperationalPerUnit(%4, %5, "
                         "frequency, %6, %7, %8,\n"
                         "      %9, %10, %11, %12, %13, %14, %15, %16, %17, "
                         "%18, %19, %20);\n"
                         "  %1EMT->connect({%21EMT});\n")
              .arg(variable, modelClass, cppString(generator.id))
              .arg(number(rated))
              .arg(number(voltage))
              .arg(poles)
              .arg(number(fieldCurrent))
              .arg(number(statorResistance))
              .arg(number(
                  generator.parameters.value(QStringLiteral("xdPu"), 1.8099)
                      .toDouble()))
              .arg(number(
                  generator.parameters.value(QStringLiteral("xqPu"), 1.7600)
                      .toDouble()))
              .arg(number(generator.parameters
                              .value(QStringLiteral("xdTransientPu"), 0.2999)
                              .toDouble()))
              .arg(number(generator.parameters
                              .value(QStringLiteral("xqTransientPu"), 0.6500)
                              .toDouble()))
              .arg(number(generator.parameters
                              .value(QStringLiteral("xdSubtransientPu"), 0.2299)
                              .toDouble()))
              .arg(number(generator.parameters
                              .value(QStringLiteral("xqSubtransientPu"), 0.2500)
                              .toDouble()))
              .arg(number(leakageInductance))
              .arg(number(generator.parameters
                              .value(QStringLiteral("td0TransientSeconds"), 8.0)
                              .toDouble()))
              .arg(number(
                  generator.parameters
                      .value(QStringLiteral("tq0TransientSeconds"), 0.9991)
                      .toDouble()))
              .arg(number(
                  generator.parameters
                      .value(QStringLiteral("td0SubtransientSeconds"), 0.0300)
                      .toDouble()))
              .arg(number(
                  generator.parameters
                      .value(QStringLiteral("tq0SubtransientSeconds"), 0.0700)
                      .toDouble()))
              .arg(number(inertia))
              .arg(bus);
    } else if (generator.kind.endsWith(QStringLiteral("vbr"))) {
      const double rated =
          generator.parameters
              .value(QStringLiteral("ratedApparentPowerVA"), 100000.0)
              .toDouble();
      const double voltage =
          generator.parameters
              .value(QStringLiteral("voltageV"),
                     busNominalVoltages.at(generator.connections.front()))
              .toDouble();
      const double inertia =
          generator.parameters.value(QStringLiteral("inertiaSeconds"), 3.5)
              .toDouble();
      const double xd =
          generator.parameters.value(QStringLiteral("xdPu"), 1.8).toDouble();
      const double xq =
          generator.parameters.value(QStringLiteral("xqPu"), 1.7).toDouble();
      const double x0 =
          generator.parameters.value(QStringLiteral("x0Pu"), 0.1).toDouble();
      const double xdt =
          generator.parameters.value(QStringLiteral("xdTransientPu"), 0.3)
              .toDouble();
      const double xqt =
          generator.parameters.value(QStringLiteral("xqTransientPu"), 0.55)
              .toDouble();
      const double td =
          generator.parameters.value(QStringLiteral("td0TransientSeconds"), 8.0)
              .toDouble();
      const double tq =
          generator.parameters.value(QStringLiteral("tq0TransientSeconds"), 0.4)
              .toDouble();
      const double xds =
          generator.parameters.value(QStringLiteral("xdSubtransientPu"), 0.2)
              .toDouble();
      const double xqs =
          generator.parameters.value(QStringLiteral("xqSubtransientPu"), 0.2)
              .toDouble();
      const double tds =
          generator.parameters
              .value(QStringLiteral("td0SubtransientSeconds"), 0.03)
              .toDouble();
      const double tqs =
          generator.parameters
              .value(QStringLiteral("tq0SubtransientSeconds"), 0.05)
              .toDouble();
      const QString bus = busVariables.at(generator.connections.front());
      QString model = QStringLiteral("SynchronGenerator3OrderVBR");
      if (generator.kind == QStringLiteral("synchronous-generator-vbr"))
        model = QStringLiteral("SynchronGeneratorVBR");
      else if (generator.kind == QStringLiteral("synchronous-generator-4vbr"))
        model = QStringLiteral("SynchronGenerator4OrderVBR");
      else if (generator.kind == QStringLiteral("synchronous-generator-5vbr"))
        model = QStringLiteral("SynchronGenerator5OrderVBR");
      else if (generator.kind == QStringLiteral("synchronous-generator-6avbr"))
        model = QStringLiteral("SynchronGenerator6aOrderVBR");
      else if (generator.kind == QStringLiteral("synchronous-generator-6bvbr"))
        model = QStringLiteral("SynchronGenerator6bOrderVBR");
      code += QStringLiteral("  auto %1EMT = EMT::Ph3::%2::make(%3);\n")
                  .arg(variable, model, cppString(generator.id));
      if (generator.kind == QStringLiteral("synchronous-generator-vbr")) {
        const int poles =
            generator.parameters.value(QStringLiteral("poleNumber"), 2).toInt();
        const double fieldCurrent =
            generator.parameters
                .value(QStringLiteral("nominalFieldCurrentA"), 1300.0)
                .toDouble();
        const double statorResistance =
            generator.parameters
                .value(QStringLiteral("statorResistancePu"), 0.003)
                .toDouble();
        const double leakageInductance =
            generator.parameters
                .value(QStringLiteral("leakageInductancePu"), 0.15)
                .toDouble();
        code +=
            QStringLiteral(
                "  %1EMT->setBaseAndOperationalPerUnitParameters(%2, %3, "
                "frequency, %4, %5, %6,\n"
                "      %7, %8, %9, %10, %11, %12, %13, %14, %15, %16, %17, "
                "%18);\n")
                .arg(variable)
                .arg(number(rated))
                .arg(number(voltage))
                .arg(poles)
                .arg(number(fieldCurrent))
                .arg(number(statorResistance))
                .arg(number(
                    generator.parameters.value(QStringLiteral("xdPu"), 1.8099)
                        .toDouble()))
                .arg(number(
                    generator.parameters.value(QStringLiteral("xqPu"), 1.7600)
                        .toDouble()))
                .arg(number(generator.parameters
                                .value(QStringLiteral("xdTransientPu"), 0.2999)
                                .toDouble()))
                .arg(number(generator.parameters
                                .value(QStringLiteral("xqTransientPu"), 0.6500)
                                .toDouble()))
                .arg(number(
                    generator.parameters
                        .value(QStringLiteral("xdSubtransientPu"), 0.2299)
                        .toDouble()))
                .arg(number(
                    generator.parameters
                        .value(QStringLiteral("xqSubtransientPu"), 0.2500)
                        .toDouble()))
                .arg(number(leakageInductance))
                .arg(number(
                    generator.parameters
                        .value(QStringLiteral("td0TransientSeconds"), 8.0669)
                        .toDouble()))
                .arg(number(
                    generator.parameters
                        .value(QStringLiteral("tq0TransientSeconds"), 0.9991)
                        .toDouble()))
                .arg(number(
                    generator.parameters
                        .value(QStringLiteral("td0SubtransientSeconds"), 0.0300)
                        .toDouble()))
                .arg(number(
                    generator.parameters
                        .value(QStringLiteral("tq0SubtransientSeconds"), 0.0700)
                        .toDouble()))
                .arg(number(inertia));
      } else if (generator.kind ==
                 QStringLiteral("synchronous-generator-3vbr")) {
        code += QStringLiteral("  %1EMT->setOperationalParametersPerUnit(%2, "
                               "%3, frequency, %4, %5, %6, %7, %8, %9);\n")
                    .arg(variable)
                    .arg(number(rated))
                    .arg(number(voltage))
                    .arg(number(inertia))
                    .arg(number(xd))
                    .arg(number(xq))
                    .arg(number(x0))
                    .arg(number(xdt))
                    .arg(number(td));
      } else if (generator.kind ==
                 QStringLiteral("synchronous-generator-4vbr")) {
        code +=
            QStringLiteral("  %1EMT->setOperationalParametersPerUnit(%2, %3, "
                           "frequency, %4, %5, %6, %7, %8, %9, %10, %11);\n")
                .arg(variable)
                .arg(number(rated))
                .arg(number(voltage))
                .arg(number(inertia))
                .arg(number(xd))
                .arg(number(xq))
                .arg(number(x0))
                .arg(number(xdt))
                .arg(number(xqt))
                .arg(number(td))
                .arg(number(tq));
      } else {
        code +=
            QStringLiteral(
                "  %1EMT->setOperationalParametersPerUnit(%2, %3, frequency, "
                "%4, %5, %6, %7, %8, %9, %10, %11, %12, %13, %14, %15, 0.0);\n")
                .arg(variable)
                .arg(number(rated))
                .arg(number(voltage))
                .arg(number(inertia))
                .arg(number(xd))
                .arg(number(xq))
                .arg(number(x0))
                .arg(number(xdt))
                .arg(number(xqt))
                .arg(number(td))
                .arg(number(tq))
                .arg(number(xds))
                .arg(number(xqs))
                .arg(number(tds))
                .arg(number(tqs));
      }
      if (generator.kind != QStringLiteral("synchronous-generator-vbr"))
        code += QStringLiteral("  %1EMT->setDamping(%2);\n")
                    .arg(variable)
                    .arg(number(generator.parameters
                                    .value(QStringLiteral("dampingPu"), 0.0)
                                    .toDouble()));
      code += QStringLiteral("  %1EMT->connect({%2EMT});\n").arg(variable, bus);
    } else {
      code += QStringLiteral(
                  "  auto %1EMT = EMT::Ph3::SynchronGeneratorIdeal::make(%2);\n"
                  "  %1EMT->connect({%3EMT});\n")
                  .arg(variable, cppString(generator.id),
                       busVariables.at(generator.connections.front()));
    }
  }
  for (const Component &inverter : pqInverters) {
    const QString variable = safeId(inverter.id);
    const double active =
        inverter.parameters.value(QStringLiteral("activePowerW"), 10000.0)
            .toDouble();
    const double reactive =
        inverter.parameters.value(QStringLiteral("reactivePowerVar"), 5000.0)
            .toDouble();
    const double omega = 2.0 * 3.14159265358979323846 * frequency;
    const double voltage = busNominalVoltages.at(inverter.connections.front());
    const QString busVariable = busVariables.at(inverter.connections.front());
    if (inverter.kind == QStringLiteral("vsi-state-space")) {
      const double lf =
          inverter.parameters.value(QStringLiteral("filterInductanceH"), 2e-3)
              .toDouble();
      const double cf =
          inverter.parameters.value(QStringLiteral("filterCapacitanceF"), 10e-6)
              .toDouble();
      const double rf =
          inverter.parameters.value(QStringLiteral("filterResistanceOhm"), 0.2)
              .toDouble();
      const double rc = inverter.parameters
                            .value(QStringLiteral("couplingResistanceOhm"), 0.2)
                            .toDouble();
      code +=
          QStringLiteral(
              "  auto %1EMT = "
              "EMT::Ph3::AvVoltSourceInverterStateSpace::make(%2);\n"
              "  %1EMT->setParameters(%3, %4, %5, %6, %7, 0.25, 0.2, %7,\n"
              "      %8, %9, 0.05, 0.2, 0.25, 1.0);\n"
              "  %1EMT->connect({EMT::SimNode::GND, %10EMT});\n")
              .arg(variable, cppString(inverter.id + QStringLiteral("_EMT")),
                   number(lf), number(cf), number(rf), number(rc),
                   number(omega), number(active), number(reactive),
                   busVariable);
    } else if (inverter.kind == QStringLiteral("vsi-average-dq")) {
      code +=
          QStringLiteral(
              "  auto %1EMT = EMT::Ph3::AvVoltageSourceInverterDQ::make(%2, "
              "%2, Logger::Level::off, false);\n"
              "  %1EMT->setParameters(%3, %4, %5, %6);\n"
              "  %1EMT->setControllerParameters(0.25, 0.2, 0.05, 0.2, 0.25, "
              "1.0, %3);\n"
              "  %1EMT->setFilterParameters(2e-3, 10e-6, 0.2, 0.2);\n"
              "  %1EMT->withControl(true);\n"
              "  %1EMT->connect({%7EMT});\n")
              .arg(variable, cppString(inverter.id + QStringLiteral("_EMT")),
                   number(omega), number(voltage), number(active),
                   number(reactive), busVariable);
    } else if (inverter.kind == QStringLiteral("gfl")) {
      code +=
          QStringLiteral("  auto %1EMT = EMT::Ph3::GFL::make(%2);\n"
                         "  %1EMT->setParameters(%3, %4, %5, %6);\n"
                         "  %1EMT->setControllerParameters(0.25, 0.2, 0.05, "
                         "0.2, 0.25, 1.0, %3);\n"
                         "  %1EMT->setFilterParameters(2e-3, 10e-6, 0.2);\n"
                         "  %1EMT->withControl(true);\n"
                         "  %1EMT->connect({%7EMT});\n")
              .arg(variable, cppString(inverter.id + QStringLiteral("_EMT")),
                   number(omega), number(voltage), number(active),
                   number(reactive), busVariable);
    } else {
      const QString model = inverter.kind == QStringLiteral("ssn-gfl")
                                ? QStringLiteral("SSN_GFL")
                                : QStringLiteral("SSN_GFL_Split");
      code +=
          QStringLiteral("  auto %1EMT = EMT::Ph3::%2::make(%3);\n"
                         "  %1EMT->setParameters(2e-3, 10e-6, 0.2, 0.2, %4,\n"
                         "      0.25, 0.2, %4, %5, %6, 0.05, 0.2, 0.25, 1.0);\n"
                         "  %1EMT->connect({EMT::SimNode::GND, %7EMT});\n")
              .arg(variable, model,
                   cppString(inverter.id + QStringLiteral("_EMT")),
                   number(omega), number(active), number(reactive),
                   busVariable);
    }
  }
  for (const Component &line : lines) {
    const QString variable = safeId(line.id);
    if (line.kind == QStringLiteral("half-decoupling-line")) {
      const double resistance =
          line.parameters.value(QStringLiteral("resistanceOhm"), 0.5)
              .toDouble();
      const double inductance =
          line.parameters.value(QStringLiteral("inductanceH"), 0.01).toDouble();
      const double capacitance =
          line.parameters.value(QStringLiteral("capacitanceF"), 1e-4)
              .toDouble();
      code +=
          QStringLiteral(
              "  auto %1EMT = EMT::Ph3::HalfDecouplingLine::make(%2);\n"
              "  auto %1EMT_B = EMT::Ph3::HalfDecouplingLine::make(%3);\n"
              "  const Matrix %1R = Matrix::Identity(3, 3) * %4;\n"
              "  const Matrix %1L = Matrix::Identity(3, 3) * %5;\n"
              "  const Matrix %1C = Matrix::Identity(3, 3) * %6;\n"
              "  %1EMT->setParameters(%1R, %1L, %1C);\n"
              "  %1EMT_B->setParameters(%1R, %1L, %1C);\n"
              "  %1EMT->connect({%7});\n"
              "  %1EMT_B->connect({%8});\n"
              "  %1EMT->setCouplingSource(%1EMT_B->mSendingVolt, "
              "%1EMT_B->mSendingCur);\n"
              "  %1EMT_B->setCouplingSource(%1EMT->mSendingVolt, "
              "%1EMT->mSendingCur);\n")
              .arg(variable, cppString(line.id + QStringLiteral("_A")),
                   cppString(line.id + QStringLiteral("_B")),
                   number(resistance), number(inductance), number(capacitance),
                   emtTerminal(line, 0), emtTerminal(line, 1));
      continue;
    }
    if (line.kind == QStringLiteral("transformer")) {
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
      code +=
          QStringLiteral("  auto %1EMT = EMT::Ph3::Transformer::make(%2, %2, "
                         "Logger::Level::off, true);\n"
                         "  %1EMT->setParameters(%3, %4, %5, %6, %7,\n"
                         "      Math::singlePhaseParameterToThreePhase(%8),\n"
                         "      Math::singlePhaseParameterToThreePhase(%9));\n"
                         "  %1EMT->connect({%10, %11});\n")
              .arg(variable, cppString(line.id), number(primary),
                   number(secondary), number(rated), number(ratio),
                   number(phase), number(resistance), number(inductance),
                   emtTerminal(line, 0), emtTerminal(line, 1));
      continue;
    }
    if (line.kind == QStringLiteral("ssn-transformer")) {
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
      const double resistance =
          line.parameters.value(QStringLiteral("resistanceOhm"), 0.01)
              .toDouble();
      const double inductance =
          line.parameters.value(QStringLiteral("inductanceH"), 0.1e-3)
              .toDouble();
      const double noLoadCurrent =
          line.parameters.value(QStringLiteral("noLoadCurrentPu"), 0.01)
              .toDouble();
      const double noLoadLoss =
          line.parameters.value(QStringLiteral("noLoadLossPu"), 0.001)
              .toDouble();
      code += QStringLiteral(
                  "  auto %1EMT = EMT::Ph3::SSN::Transformer::make(%2, %2, "
                  "Logger::Level::off, true);\n"
                  "  %1EMT->setParameters(%3, %4, %5, %6, 0.0,\n"
                  "      Math::singlePhaseParameterToThreePhase(%7),\n"
                  "      Math::singlePhaseParameterToThreePhase(%8));\n"
                  "  %1EMT->setMagnetizingBranch(%9, %10);\n"
                  "  %1EMT->connect({%11, %12});\n")
                  .arg(variable, cppString(line.id), number(primary),
                       number(secondary), number(rated), number(ratio),
                       number(resistance), number(inductance),
                       number(noLoadCurrent), number(noLoadLoss),
                       emtTerminal(line, 0), emtTerminal(line, 1));
      continue;
    }
    const bool ssnRlc = line.kind == QStringLiteral("ssn-rlc");
    const double resistance =
        line.parameters
            .value(QStringLiteral("resistanceOhm"),
                   ssnRlc ? 10.0
                          : ((line.kind == QStringLiteral("resistor") ||
                              line.kind == QStringLiteral("series-resistor"))
                                 ? 10.0
                                 : 0.01))
            .toDouble();
    const double inductance =
        line.parameters
            .value(QStringLiteral("inductanceH"),
                   ssnRlc ? 0.05
                          : (line.kind == QStringLiteral("inductor") ? 0.01
                                                                     : 0.1e-3))
            .toDouble();
    const double capacitance =
        line.parameters
            .value(QStringLiteral("capacitanceF"), ssnRlc ? 15e-6 : 1e-6)
            .toDouble();
    if (line.kind == QStringLiteral("ssn-pi-line")) {
      code +=
          QStringLiteral("  auto %1EMT = EMT::Ph3::SSN::PiLine::make(%2);\n"
                         "  %1EMT->setParameters(\n"
                         "      Math::singlePhaseParameterToThreePhase(%3),\n"
                         "      Math::singlePhaseParameterToThreePhase(%4),\n"
                         "      Math::singlePhaseParameterToThreePhase(%5),\n"
                         "      Matrix::Identity(3, 3) * 1e-6);\n")
              .arg(variable, cppString(line.id + QStringLiteral("_EMT")),
                   number(resistance), number(inductance), number(capacitance));
    } else if (line.kind == QStringLiteral("ssn-rlc")) {
      code +=
          QStringLiteral(
              "  auto %1EMT = EMT::Ph3::SSN::Full_Serial_RLC::make(%2);\n"
              "  %1EMT->setParameters(\n"
              "      Matrix::Identity(3, 3) * %3,\n"
              "      Matrix::Identity(3, 3) * %4,\n"
              "      Matrix::Identity(3, 3) * %5);\n")
              .arg(variable, cppString(line.id + QStringLiteral("_EMT")),
                   number(resistance), number(inductance), number(capacitance));
    } else if (line.kind == QStringLiteral("pi-line")) {
      code += QStringLiteral("  auto %1EMT = EMT::Ph3::PiLine::make(%2);\n")
                  .arg(variable, cppString(line.id));
      code +=
          QStringLiteral("  %1EMT->setParameters(\n"
                         "      Math::singlePhaseParameterToThreePhase(%2),\n"
                         "      Math::singlePhaseParameterToThreePhase(%3),\n"
                         "      Math::singlePhaseParameterToThreePhase(%4));\n")
              .arg(variable, number(resistance), number(inductance),
                   number(capacitance));
    } else if (line.kind == QStringLiteral("rx-line")) {
      code += QStringLiteral("  auto %1EMT = EMT::Ph3::RxLine::make(%2);\n")
                  .arg(variable, cppString(line.id));
      code +=
          QStringLiteral("  %1EMT->setParameters(\n"
                         "      Math::singlePhaseParameterToThreePhase(%2),\n"
                         "      Math::singlePhaseParameterToThreePhase(%3),\n"
                         "      Matrix::Zero(3, 3), Matrix::Zero(3, 3));\n")
              .arg(variable, number(resistance), number(inductance));
    } else if (line.kind == QStringLiteral("resistor")) {
      code += QStringLiteral("  auto %1EMT = EMT::Ph3::Resistor::make(%2);\n"
                             "  "
                             "%1EMT->setParameters(Math::"
                             "singlePhaseParameterToThreePhase(%3));\n")
                  .arg(variable, cppString(line.id), number(resistance));
    } else if (line.kind == QStringLiteral("series-resistor")) {
      code +=
          QStringLiteral("  auto %1EMT = EMT::Ph3::SeriesResistor::make(%2);\n"
                         "  %1EMT->setParameters(%3);\n")
              .arg(variable, cppString(line.id), number(resistance));
    } else if (line.kind == QStringLiteral("inductor")) {
      code += QStringLiteral("  auto %1EMT = EMT::Ph3::Inductor::make(%2);\n"
                             "  "
                             "%1EMT->setParameters(Math::"
                             "singlePhaseParameterToThreePhase(%3));\n")
                  .arg(variable, cppString(line.id), number(inductance));
    } else if (line.kind == QStringLiteral("series-switch")) {
      const double openResistance =
          line.parameters.value(QStringLiteral("openResistanceOhm"), 1e6)
              .toDouble();
      const double closedResistance =
          line.parameters.value(QStringLiteral("closedResistanceOhm"), 1e-3)
              .toDouble();
      const bool closed =
          line.parameters.value(QStringLiteral("closed"), true).toBool();
      code +=
          QStringLiteral("  auto %1EMT = EMT::Ph3::SeriesSwitch::make(%2);\n"
                         "  %1EMT->setParameters(%3, %4, %5);\n")
              .arg(variable, cppString(line.id), number(openResistance),
                   number(closedResistance),
                   closed ? QStringLiteral("true") : QStringLiteral("false"));
    } else if (line.kind == QStringLiteral("switch")) {
      const double openResistance =
          line.parameters.value(QStringLiteral("openResistanceOhm"), 1e6)
              .toDouble();
      const double closedResistance =
          line.parameters.value(QStringLiteral("closedResistanceOhm"), 1e-3)
              .toDouble();
      const bool closed =
          line.parameters.value(QStringLiteral("closed"), true).toBool();
      code +=
          QStringLiteral("  auto %1EMT = EMT::Ph3::Switch::make(%2);\n"
                         "  %1EMT->setParameters(Matrix::Identity(3, 3) * %3, "
                         "Matrix::Identity(3, 3) * %4, %5);\n"
                         "  "
                         "%1EMT->setSwitchingMode(EMT::Ph3::Switch::"
                         "SwitchingMode::Ideal);\n")
              .arg(variable, cppString(line.id), number(openResistance),
                   number(closedResistance),
                   closed ? QStringLiteral("true") : QStringLiteral("false"));
    } else {
      code += QStringLiteral("  auto %1EMT = EMT::Ph3::Capacitor::make(%2);\n"
                             "  "
                             "%1EMT->setParameters(Math::"
                             "singlePhaseParameterToThreePhase(%3));\n")
                  .arg(variable, cppString(line.id), number(capacitance));
    }
    code += QStringLiteral("  %1EMT->connect({%2, %3});\n")
                .arg(variable, emtTerminal(line, 0), emtTerminal(line, 1));
  }
  for (const Component &load : loads) {
    const QString variable = safeId(load.id);
    const double active =
        load.parameters.value(QStringLiteral("activePowerW"), 30000.0)
            .toDouble();
    const double reactive =
        load.parameters.value(QStringLiteral("reactivePowerVar"), 15000.0)
            .toDouble();
    if (load.kind == QStringLiteral("ssn-induction-motor")) {
      const int polePairs =
          load.parameters.value(QStringLiteral("polePairs"), 2).toInt();
      const double rs =
          load.parameters.value(QStringLiteral("statorResistanceOhm"), 2.0)
              .toDouble();
      const double rr =
          load.parameters.value(QStringLiteral("rotorResistanceOhm"), 1.5)
              .toDouble();
      const double ls =
          load.parameters.value(QStringLiteral("statorInductanceH"), 0.16)
              .toDouble();
      const double lr =
          load.parameters.value(QStringLiteral("rotorInductanceH"), 0.16)
              .toDouble();
      const double lm =
          load.parameters.value(QStringLiteral("mutualInductanceH"), 0.15)
              .toDouble();
      const double inertia =
          load.parameters.value(QStringLiteral("rotorInertiaKgM2"), 0.05)
              .toDouble();
      const double damping =
          load.parameters.value(QStringLiteral("mechanicalDampingNmS"), 0.003)
              .toDouble();
      code += QStringLiteral(
                  "  auto %1EMT = EMT::Ph3::SSN_InductionMotor::make(%2);\n"
                  "  %1EMT->setParameters(frequency, %3, %4, %5, %6, %7, %8, "
                  "%9, %10, 0.0, 0.0, true);\n"
                  "  %1EMT->connect({EMT::SimNode::GND, %11EMT});\n")
                  .arg(variable, cppString(load.id))
                  .arg(polePairs)
                  .arg(number(rs))
                  .arg(number(rr))
                  .arg(number(ls))
                  .arg(number(lr))
                  .arg(number(lm))
                  .arg(number(inertia))
                  .arg(number(damping))
                  .arg(busVariables.at(load.connections.front()));
    } else if (load.kind == QStringLiteral("current-source")) {
      code +=
          QStringLiteral("  auto %1EMT = EMT::Ph3::CurrentSource::make(%2);\n"
                         "  %1EMT->connect({EMT::SimNode::GND, %3EMT});\n")
              .arg(variable, cppString(load.id),
                   busVariables.at(load.connections.front()));
    } else if (load.kind == QStringLiteral("controlled-current-source")) {
      code +=
          QStringLiteral(
              "  auto %1EMT = EMT::Ph3::ControlledCurrentSource::make(%2);\n"
              "  %1EMT->connect({EMT::SimNode::GND, %3EMT});\n")
              .arg(variable, cppString(load.id),
                   busVariables.at(load.connections.front()));
    } else if (load.kind == QStringLiteral("ssn-impedance-load")) {
      const double busVoltage = busNominalVoltages.at(load.connections.front());
      code += QStringLiteral(
                  "  auto %1EMT = EMT::Ph3::SSN::ImpedanceLoad::make(%2);\n"
                  "  %1EMT->setParameters(%3, %4, %5);\n")
                  .arg(variable, cppString(load.id + QStringLiteral("_EMT")),
                       number(active), number(reactive), number(busVoltage));
    } else if (load.kind == QStringLiteral("rx-load")) {
      code += QStringLiteral("  auto %1EMT = EMT::Ph3::RXLoad::make(%2);\n")
                  .arg(variable, cppString(load.id));
      code +=
          QStringLiteral(
              "  %1EMT->setParameters(Math::singlePhasePowerToThreePhase(%2),\n"
              "      Math::singlePhasePowerToThreePhase(%3), "
              "nominalVoltage);\n")
              .arg(variable, number(active), number(reactive));
    } else {
      code += QStringLiteral("  auto %1EMT = EMT::Ph3::PQLoad::make(%2);\n")
                  .arg(variable, cppString(load.id));
      code +=
          QStringLiteral("  %1EMT->setParameters(%2, %3, nominalVoltage);\n")
              .arg(variable, number(active), number(reactive));
    }
    if (load.kind != QStringLiteral("current-source") &&
        load.kind != QStringLiteral("controlled-current-source") &&
        load.kind != QStringLiteral("ssn-induction-motor"))
      code += QStringLiteral("  %1EMT->connect({%2EMT});\n")
                  .arg(variable, busVariables.at(load.connections.front()));
  }
  for (const Component &shunt : shunts) {
    const QString variable = safeId(shunt.id);
    const double conductance =
        shunt.parameters.value(QStringLiteral("conductanceS"), 1e-6).toDouble();
    const double susceptance =
        shunt.parameters.value(QStringLiteral("susceptanceS"), 0.0).toDouble();
    code += QStringLiteral("  auto %1EMT = EMT::Ph3::Shunt::make(%2);\n"
                           "  %1EMT->setParameters(%3, %4);\n"
                           "  %1EMT->connect({%5EMT});\n")
                .arg(variable, cppString(shunt.id), number(conductance),
                     number(susceptance),
                     busVariables.at(shunt.connections.front()));
  }
  for (const Component &inductor : piecewiseInductors) {
    const QString variable = safeId(inductor.id);
    const double inductance =
        inductor.parameters.value(QStringLiteral("inductanceH"), 0.01)
            .toDouble();
    const double kneeCurrent =
        inductor.parameters.value(QStringLiteral("kneeCurrentA"), 100.0)
            .toDouble();
    const double saturationCurrent =
        inductor.parameters.value(QStringLiteral("saturationCurrentA"), 200.0)
            .toDouble();
    const double saturationInductance =
        inductor.parameters
            .value(QStringLiteral("saturationInductanceH"), 0.001)
            .toDouble();
    const double kneeFlux = inductance * kneeCurrent;
    const double saturationFlux =
        kneeFlux + saturationInductance * (saturationCurrent - kneeCurrent);
    code += QStringLiteral(
                "  auto %1EMT = EMT::Ph3::PiecewiseLinearInductor::make(%2);\n"
                "  %1EMT->setParameters(std::vector<Real>{0.0, %3, %4},\n"
                "      std::vector<Real>{0.0, %5, %6});\n"
                "  %1EMT->connect({EMT::SimNode::GND, %7EMT});\n")
                .arg(variable, cppString(inductor.id + QStringLiteral("_EMT")),
                     number(kneeFlux), number(saturationFlux),
                     number(kneeCurrent), number(saturationCurrent),
                     busVariables.at(inductor.connections.front()));
  }
  for (const Component &passive : ssnPassives) {
    const QString variable = safeId(passive.id);
    const bool capacitor = passive.kind == QStringLiteral("ssn-capacitor");
    const QString parameter = capacitor ? QStringLiteral("capacitanceF")
                                        : QStringLiteral("inductanceH");
    const double value =
        passive.parameters.value(parameter, capacitor ? 10e-6 : 0.5).toDouble();
    const QString className =
        capacitor ? QStringLiteral("Capacitor") : QStringLiteral("Inductor");
    code +=
        QStringLiteral("  auto %1EMT = EMT::Ph3::SSN::%2::make(%3);\n"
                       "  %1EMT->setParameters(Matrix::Identity(3, 3) * %4);\n"
                       "  %1EMT->connect({EMT::SimNode::GND, %5EMT});\n")
            .arg(variable, className,
                 cppString(passive.id + QStringLiteral("_EMT")), number(value),
                 busVariables.at(passive.connections.front()));
  }
  code += QStringLiteral("\n  SystemComponentList componentsEMT;\n");
  if (!sources.empty())
    code += QStringLiteral("  componentsEMT.push_back(sourceEMT);\n");
  for (const Component &line : lines) {
    code += QStringLiteral("  componentsEMT.push_back(%1EMT);\n")
                .arg(safeId(line.id));
    if (line.kind == QStringLiteral("half-decoupling-line"))
      code += QStringLiteral("  componentsEMT.push_back(%1EMT_B);\n")
                  .arg(safeId(line.id));
  }
  for (const Component &load : loads)
    code += QStringLiteral("  componentsEMT.push_back(%1EMT);\n")
                .arg(safeId(load.id));
  for (const Component &shunt : shunts)
    code += QStringLiteral("  componentsEMT.push_back(%1EMT);\n")
                .arg(safeId(shunt.id));
  for (const Component &inductor : piecewiseInductors)
    code += QStringLiteral("  componentsEMT.push_back(%1EMT);\n")
                .arg(safeId(inductor.id));
  for (const Component &passive : ssnPassives)
    code += QStringLiteral("  componentsEMT.push_back(%1EMT);\n")
                .arg(safeId(passive.id));
  for (const Component &generator : pvGenerators)
    code += QStringLiteral("  componentsEMT.push_back(%1EMT);\n")
                .arg(safeId(generator.id));
  for (const Component &inverter : pqInverters)
    code += QStringLiteral("  componentsEMT.push_back(%1EMT);\n")
                .arg(safeId(inverter.id));
  code += QStringLiteral(
      "  auto systemEMT = SystemTopology(frequency, SystemNodeList{");
  for (std::size_t i = 0; i < buses.size(); ++i) {
    if (i)
      code += QStringLiteral(", ");
    code += buses[i].variable + QStringLiteral("EMT");
  }
  code += QStringLiteral(
      "}, componentsEMT);\n"
      "  systemEMT.initWithPowerflow(systemPF, Domain::EMT);\n"
      "  Logger::setLogDir(\"logs\");\n"
      "  auto logger = DataLogger::make(String(\"Canvas_EMT\"));\n");
  for (const Bus &bus : buses)
    code +=
        QStringLiteral("  logger->logAttribute(%1, %2EMT->attribute(\"v\"));\n")
            .arg(cppString(QStringLiteral("v_") + bus.id), bus.variable);
  if (!sources.empty())
    code +=
        QStringLiteral(
            "  logger->logAttribute(%1, sourceEMT->attribute(\"i_intf\"));\n")
            .arg(cppString(QStringLiteral("i_") + sources.front().id));
  for (const Component &line : lines) {
    code +=
        QStringLiteral(
            "  logger->logAttribute(%1, %2EMT->attribute(\"i_intf\"));\n")
            .arg(cppString(QStringLiteral("i_") + line.id), safeId(line.id));
    if (line.kind == QStringLiteral("switch") ||
        line.kind == QStringLiteral("series-switch"))
      code +=
          QStringLiteral(
              "  logger->logAttribute(%1, %2EMT->attribute(\"is_closed\"));\n")
              .arg(cppString(QStringLiteral("state_") + line.id),
                   safeId(line.id));
    if (line.kind == QStringLiteral("half-decoupling-line"))
      code +=
          QStringLiteral(
              "  logger->logAttribute(%1, %2EMT_B->attribute(\"i_intf\"));\n")
              .arg(cppString(QStringLiteral("i_") + line.id +
                             QStringLiteral("_B")),
                   safeId(line.id));
  }
  for (const Component &load : loads) {
    code +=
        QStringLiteral(
            "  logger->logAttribute(%1, %2EMT->attribute(\"i_intf\"));\n")
            .arg(cppString(QStringLiteral("i_") + load.id), safeId(load.id));
    if (load.kind == QStringLiteral("pq-load") ||
        load.kind == QStringLiteral("rx-load")) {
      code +=
          QStringLiteral(
              "  logger->logAttribute(%1, %2EMT->attribute(\"P\"));\n"
              "  logger->logAttribute(%3, %2EMT->attribute(\"Q\"));\n")
              .arg(cppString(QStringLiteral("p_") + load.id), safeId(load.id),
                   cppString(QStringLiteral("q_") + load.id));
    }
  }
  for (const Component &shunt : shunts)
    code +=
        QStringLiteral(
            "  logger->logAttribute(%1, %2EMT->attribute(\"i_intf\"));\n")
            .arg(cppString(QStringLiteral("i_") + shunt.id), safeId(shunt.id));
  for (const Component &inductor : piecewiseInductors)
    code += QStringLiteral(
                "  logger->logAttribute(%1, %2EMT->attribute(\"i_intf\"));\n")
                .arg(cppString(QStringLiteral("i_") + inductor.id),
                     safeId(inductor.id));
  for (const Component &passive : ssnPassives)
    code += QStringLiteral(
                "  logger->logAttribute(%1, %2EMT->attribute(\"i_intf\"));\n")
                .arg(cppString(QStringLiteral("i_") + passive.id),
                     safeId(passive.id));
  for (const Component &generator : pvGenerators)
    code += QStringLiteral(
                "  logger->logAttribute(%1, %2EMT->attribute(\"i_intf\"));\n")
                .arg(cppString(QStringLiteral("i_") + generator.id),
                     safeId(generator.id));
  for (const Component &generator : pvGenerators) {
    if (generator.kind == QStringLiteral("ssn-gfm")) {
      code += QStringLiteral(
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
    code += QStringLiteral("  logger->logAttribute(%1, %2EMT->%3);\n")
                .arg(cppString(QStringLiteral("p_mech_") + generator.id),
                     safeId(generator.id), attribute);
  }
  for (const Component &inverter : pqInverters)
    code += QStringLiteral(
                "  logger->logAttribute(%1, %2EMT->attribute(\"i_intf\"));\n")
                .arg(cppString(QStringLiteral("i_") + inverter.id),
                     safeId(inverter.id));
  code +=
      QStringLiteral("\n  Simulation sim(\"Canvas_EMT\", Logger::Level::off);\n"
                     "  sim.setSystem(systemEMT);\n"
                     "  sim.setDomain(Domain::EMT);\n"
                     "  sim.setSolverType(Solver::Type::MNA);\n"
                     "  sim.setTimeStep(timeStep);\n"
                     "  sim.setFinalTime(finalTime);\n"
                     "  sim.addLogger(logger);\n");

  for (const QVariant &eventValue :
       configuration.value(QStringLiteral("events")).toList()) {
    const QVariantMap event = eventValue.toMap();
    const QString target = event.value(QStringLiteral("target")).toString();
    const QString type = event.value(QStringLiteral("type")).toString();
    const QString parameter =
        event.value(QStringLiteral("parameter")).toString();
    const double time = event.value(QStringLiteral("timeSeconds")).toDouble();
    const bool isLoad =
        std::any_of(loads.begin(), loads.end(), [&](const Component &load) {
          return load.id == target && (load.kind == QStringLiteral("pq-load") ||
                                       load.kind == QStringLiteral("rx-load"));
        });
    const bool isSwitch =
        std::any_of(lines.begin(), lines.end(), [&](const Component &branch) {
          return branch.id == target &&
                 (branch.kind == QStringLiteral("switch") ||
                  branch.kind == QStringLiteral("series-switch"));
        });
    const auto inverterTarget = std::find_if(
        pqInverters.begin(), pqInverters.end(), [&](const Component &inverter) {
          return inverter.id == target &&
                 (inverter.kind == QStringLiteral("vsi-average-dq") ||
                  inverter.kind.startsWith(QStringLiteral("ssn-gfl")));
        });
    const bool isSetpointInverter = inverterTarget != pqInverters.end();
    const auto gfmTarget = std::find_if(
        pvGenerators.begin(), pvGenerators.end(), [&](const Component &gen) {
          return gen.id == target && gen.kind == QStringLiteral("ssn-gfm");
        });
    const bool isSetpointGfm = gfmTarget != pvGenerators.end();
    const auto generatorTarget = std::find_if(
        pvGenerators.begin(), pvGenerators.end(), [&](const Component &gen) {
          return gen.id == target &&
                 SimulationEventSupport::
                     supportsGeneratedEmtMechanicalPowerSetpoint(gen.kind);
        });
    const bool isSetpointGenerator = generatorTarget != pvGenerators.end();
    if (!std::isfinite(time) || time <= 0.0 || time >= duration) {
      errors << QStringLiteral("Event on %1 must occur after 0 and before the "
                               "simulation ends.")
                    .arg(target);
      continue;
    }
    if ((type == QStringLiteral("load-step") ||
         type == QStringLiteral("setpoint")) &&
        isLoad &&
        (parameter == QStringLiteral("activePowerW") ||
         parameter == QStringLiteral("reactivePowerVar"))) {
      const double setpoint = event.value(QStringLiteral("value")).toDouble();
      if (!std::isfinite(setpoint) ||
          (parameter == QStringLiteral("activePowerW") && setpoint < 0.0)) {
        errors << QStringLiteral(
                      "Load event on %1 needs a finite setpoint; active power "
                      "cannot be negative.")
                      .arg(target);
        continue;
      }
      const QString attribute = parameter == QStringLiteral("activePowerW")
                                    ? QStringLiteral("mActivePower")
                                    : QStringLiteral("mReactivePower");
      const bool rxLoad =
          std::any_of(loads.begin(), loads.end(), [&](const Component &load) {
            return load.id == target && load.kind == QStringLiteral("rx-load");
          });
      if (rxLoad) {
        // RXLoad stores per-phase active/reactive power in diagonal 3x3
        // matrices, with each phase carrying one third of the total setpoint.
        code +=
            QStringLiteral(
                "  sim.addEvent(DPsim::AttributeEvent<Matrix>::make(%1, "
                "%2EMT->%3, Matrix::Identity(3, 3) * (%4 / 3.0)));\n")
                .arg(number(time), safeId(target), attribute, number(setpoint));
      } else {
        code +=
            QStringLiteral(
                "  sim.addEvent(DPsim::AttributeEvent<Real>::make(%1, "
                "%2EMT->%3, %4));\n")
                .arg(number(time), safeId(target), attribute, number(setpoint));
      }
    } else if (type == QStringLiteral("setpoint") && isSetpointInverter &&
               (parameter == QStringLiteral("activePowerW") ||
                parameter == QStringLiteral("reactivePowerVar"))) {
      const double setpoint = event.value(QStringLiteral("value")).toDouble();
      if (!std::isfinite(setpoint) ||
          (parameter == QStringLiteral("activePowerW") && setpoint < 0.0)) {
        errors << QStringLiteral(
                      "Inverter event on %1 needs a finite setpoint; active "
                      "power cannot be negative.")
                      .arg(target);
        continue;
      }
      if (inverterTarget->kind.startsWith(QStringLiteral("ssn-gfl"))) {
        const QString setter =
            parameter == QStringLiteral("activePowerW")
                ? QStringLiteral("setActivePowerReference")
                : QStringLiteral("setReactivePowerReference");
        code += QStringLiteral(
                    "  sim.addEvent(std::make_shared<CanvasCallbackEvent>(%1, "
                    "[%2 = %3EMT, setpoint = %4]() { %2->%5(setpoint); }));\n")
                    .arg(number(time), safeId(target), safeId(target),
                         number(setpoint), setter);
      } else {
        const QString attribute = parameter == QStringLiteral("activePowerW")
                                      ? QStringLiteral("mPref")
                                      : QStringLiteral("mQref");
        code +=
            QStringLiteral(
                "  sim.addEvent(DPsim::AttributeEvent<Real>::make(%1, "
                "%2EMT->%3, %4));\n")
                .arg(number(time), safeId(target), attribute, number(setpoint));
      }
    } else if (type == QStringLiteral("setpoint") && isSetpointGfm &&
               (parameter == QStringLiteral("activePowerW") ||
                parameter == QStringLiteral("reactivePowerVar"))) {
      const double setpoint = event.value(QStringLiteral("value")).toDouble();
      const double ratedPower =
          gfmTarget->parameters
              .value(QStringLiteral("ratedApparentPowerVA"), 100000.0)
              .toDouble();
      if (!std::isfinite(setpoint) ||
          (parameter == QStringLiteral("activePowerW") &&
           (setpoint < 0.0 || !std::isfinite(ratedPower) || ratedPower <= 0.0 ||
            setpoint > ratedPower))) {
        errors << QStringLiteral(
                      "SSN GFM event on %1 needs finite active/reactive power; "
                      "active power must be between zero and its rated power.")
                      .arg(target);
        continue;
      }
      const QString setter = parameter == QStringLiteral("activePowerW")
                                 ? QStringLiteral("setActivePowerReference")
                                 : QStringLiteral("setReactivePowerReference");
      code += QStringLiteral(
                  "  sim.addEvent(std::make_shared<CanvasCallbackEvent>(%1, "
                  "[%2 = %3EMT, setpoint = %4]() { %2->%5(setpoint); }));\n")
                  .arg(number(time), safeId(target), safeId(target),
                       number(setpoint), setter);
    } else if (type == QStringLiteral("setpoint") && isSetpointGenerator &&
               parameter == QStringLiteral("activePowerW")) {
      const double setpoint = event.value(QStringLiteral("value")).toDouble();
      const double ratedPower =
          generatorTarget->parameters
              .value(QStringLiteral("ratedApparentPowerVA"), 100000.0)
              .toDouble();
      if (!std::isfinite(setpoint) || setpoint < 0.0 ||
          !std::isfinite(ratedPower) || ratedPower <= 0.0 ||
          setpoint > ratedPower) {
        errors << QStringLiteral(
                      "Synchronous-generator event on %1 needs active power "
                      "between 0 and its positive rated apparent power (%2 W).")
                      .arg(target)
                      .arg(ratedPower);
        continue;
      }
      const QString attribute =
          SimulationEventSupport::generatedEmtMechanicalPowerAttribute(
              generatorTarget->kind);
      const double backendSetpoint =
          generatorTarget->kind ==
                  QStringLiteral("synchronous-generator-transient-stability")
              ? setpoint
              : setpoint / ratedPower;
      code +=
          QStringLiteral("  sim.addEvent(DPsim::AttributeEvent<Real>::make(%1, "
                         "%2EMT->%3, %4));\n")
              .arg(number(time), safeId(target), attribute,
                   number(backendSetpoint));
    } else if (type == QStringLiteral("switch") && isSwitch &&
               parameter == QStringLiteral("closed")) {
      const bool seriesSwitch =
          std::any_of(lines.begin(), lines.end(), [&](const Component &branch) {
            return branch.id == target &&
                   branch.kind == QStringLiteral("series-switch");
          });
      code +=
          QStringLiteral("  sim.addEvent(DPsim::%1::make(%2, %3EMT, %4));\n")
              .arg(seriesSwitch ? QStringLiteral("SwitchEvent")
                                : QStringLiteral("SwitchEvent3Ph"),
                   number(time), safeId(target),
                   event.value(QStringLiteral("value")).toBool()
                       ? QStringLiteral("true")
                       : QStringLiteral("false"));
    } else {
      errors << QStringLiteral("Event target %1 does not match a supported EMT "
                               "load, inverter, dynamic synchronous generator, "
                               "or three-phase switch.")
                    .arg(target);
    }
  }
  if (!errors.isEmpty())
    return {{QStringLiteral("runnable"), false},
            {QStringLiteral("errors"), errors},
            {QStringLiteral("warnings"), warnings}};
  code += QStringLiteral(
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

  // Rename generated symbols and runtime component/node names in one pass so
  // aliases cannot cascade into one another (for example node1/node10).
  std::vector<std::pair<QString, QString>> replacements;
  replacements.reserve((buses.size() + generatedComponentNames.size()) * 2);
  const auto addCppStringAliases =
      [&replacements](const QString &id, const QString &name,
                      const QStringList &prefixes) {
        const QStringList suffixes{QString{}, QStringLiteral("_PF"),
                                   QStringLiteral("_EMT"), QStringLiteral("_A"),
                                   QStringLiteral("_B")};
        for (const QString &suffix : suffixes) {
          replacements.emplace_back(cppString(id + suffix),
                                    cppString(name + suffix));
          for (const QString &prefix : prefixes)
            replacements.emplace_back(cppString(prefix + id + suffix),
                                      cppString(prefix + name + suffix));
        }
      };
  for (const Bus &bus : buses) {
    replacements.emplace_back(safeId(bus.id), bus.variable);
    addCppStringAliases(bus.id, bus.variable,
                        {QStringLiteral("v_"), QStringLiteral("i_")});
  }
  for (const auto &entry : generatedComponentNames) {
    replacements.emplace_back(safeId(entry.first), entry.second);
    addCppStringAliases(
        entry.first, entry.second,
        {QStringLiteral("i_"), QStringLiteral("p_"), QStringLiteral("state_")});
  }
  std::sort(replacements.begin(), replacements.end(),
            [](const auto &left, const auto &right) {
              return left.first.size() > right.first.size();
            });
  for (std::size_t i = 0; i < replacements.size(); ++i)
    code.replace(replacements[i].first,
                 QStringLiteral("__DPSIM_GENERATED_NAME_%1__").arg(i));
  for (std::size_t i = 0; i < replacements.size(); ++i)
    code.replace(QStringLiteral("__DPSIM_GENERATED_NAME_%1__").arg(i),
                 replacements[i].second);

  return {{QStringLiteral("runnable"), true},
          {QStringLiteral("source"), code},
          {QStringLiteral("warnings"), warnings},
          {QStringLiteral("errors"), errors}};
}
