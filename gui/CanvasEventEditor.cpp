// SPDX-License-Identifier: MPL-2.0

#include "CanvasEventEditor.h"

#include <QSet>

#include <algorithm>
#include <cmath>

namespace {
bool supportsMechanicalPowerEvent(const QString &kind) {
  static const QSet<QString> supported{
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
      QStringLiteral("ssn-synchronous-generator")};
  return supported.contains(kind);
}
} // namespace

CanvasEventCreation
CanvasEventEditor::createDefault(const QString &templateId, const QString &mode,
                                 const QVariantMap &configuration,
                                 const QString &type) {
  const QSet<QString> supportedTemplates{
      QStringLiteral("emt3-canvas"), QStringLiteral("ieee9-pf"),
      QStringLiteral("ieee39"),      QStringLiteral("ieee118"),
      QStringLiteral("cim-import"),  QStringLiteral("slack-piline-load")};
  if (!supportedTemplates.contains(templateId))
    return {};
  const bool switchEvent = type == QStringLiteral("switch");
  if (!switchEvent && type != QStringLiteral("load-step") &&
      type != QStringLiteral("setpoint"))
    return {};
  QVariantList targets;
  QSet<QString> seen;
  QSet<QString> buses;
  const bool generatorEventWorkflow =
      templateId == QStringLiteral("emt3-canvas") ||
      templateId == QStringLiteral("ieee39") ||
      templateId == QStringLiteral("ieee118") ||
      templateId == QStringLiteral("cim-import");
  for (const QVariant &value :
       configuration.value(QStringLiteral("buses")).toList())
    buses.insert(value.toMap().value(QStringLiteral("id")).toString());
  auto appendTarget = [&targets, &seen, &buses, type, generatorEventWorkflow,
                       templateId, mode](const QString &id, const QString &kind,
                                         const QString &bus,
                                         double activePowerW,
                                         double ratedPowerVA = 0.0) {
    const bool isSwitch = kind == QStringLiteral("switch") ||
                          kind == QStringLiteral("series-switch");
    const bool isLoad = kind == QStringLiteral("load") ||
                        kind == QStringLiteral("pq-load") ||
                        kind == QStringLiteral("rx-load");
    const bool isSetpointInverter = mode == QStringLiteral("EMT") &&
                                    (kind == QStringLiteral("vsi-average-dq") ||
                                     kind == QStringLiteral("ssn-gfm"));
    const bool isSetpointGenerator =
        (mode == QStringLiteral("DP") || mode == QStringLiteral("EMT")) &&
        supportsMechanicalPowerEvent(kind);
    const bool typeAllows = (type == QStringLiteral("switch") && isSwitch) ||
                            (type == QStringLiteral("load-step") && isLoad) ||
                            (type == QStringLiteral("setpoint") &&
                             (isLoad || isSetpointInverter ||
                              (generatorEventWorkflow && isSetpointGenerator)));
    if (id.isEmpty() || seen.contains(id) || !typeAllows ||
        (!buses.isEmpty() &&
         ((isLoad || isSwitch || isSetpointInverter || isSetpointGenerator) &&
          bus.isEmpty())) ||
        (!buses.isEmpty() && !bus.isEmpty() && !buses.contains(bus)))
      return;
    seen.insert(id);
    targets.push_back(QVariantMap{
        {QStringLiteral("id"), id},
        {QStringLiteral("kind"),
         isSwitch ? QStringLiteral("switch")
                  : (isSetpointGenerator
                         ? QStringLiteral("generator")
                         : (isSetpointInverter ? QStringLiteral("inverter")
                                               : QStringLiteral("load")))},
        {QStringLiteral("activePowerW"), std::max(0.0, activePowerW)},
        {QStringLiteral("ratedPowerVA"), ratedPowerVA}});
  };
  for (const QVariant &value :
       configuration.value(QStringLiteral("baseComponents")).toList()) {
    const QVariantMap component = value.toMap();
    appendTarget(component.value(QStringLiteral("id")).toString(),
                 component.value(QStringLiteral("kind")).toString(),
                 component.value(QStringLiteral("bus")).toString(),
                 component.value(QStringLiteral("activePowerMw")).toDouble() *
                     1e6);
  }
  QStringList loadKeys{QStringLiteral("loads")};
  if (templateId == QStringLiteral("ieee9-pf"))
    loadKeys.push_back(QStringLiteral("extraLoads"));
  for (const QString &listKey : loadKeys) {
    for (const QVariant &value : configuration.value(listKey).toList()) {
      const QVariantMap component = value.toMap();
      const double activePowerW =
          component
              .value(QStringLiteral("activePowerW"),
                     component.value(QStringLiteral("activePowerMw"), 0.0)
                             .toDouble() *
                         1e6)
              .toDouble() +
          component.value(QStringLiteral("activePowerKw"), 0.0).toDouble() *
              1e3;
      appendTarget(component.value(QStringLiteral("id")).toString(),
                   QStringLiteral("load"),
                   component.value(QStringLiteral("bus")).toString(),
                   activePowerW);
    }
  }
  for (const QVariant &value :
       configuration.value(QStringLiteral("switches")).toList()) {
    const QVariantMap component = value.toMap();
    appendTarget(component.value(QStringLiteral("id")).toString(),
                 QStringLiteral("switch"),
                 component.value(QStringLiteral("from")).toString(), 0.0);
  }
  if (type == QStringLiteral("setpoint") &&
      (mode == QStringLiteral("DP") || mode == QStringLiteral("EMT")) &&
      generatorEventWorkflow) {
    for (const QVariant &value :
         configuration.value(QStringLiteral("generators")).toList()) {
      const QVariantMap component = value.toMap();
      QString kind = component.value(QStringLiteral("modelKind")).toString();
      if (kind.isEmpty())
        kind = QStringLiteral("synchronous-generator-ideal");
      const bool isGridFormingInverter = kind == QStringLiteral("ssn-gfm");
      if ((isGridFormingInverter && mode != QStringLiteral("EMT")) ||
          (!isGridFormingInverter && !supportsMechanicalPowerEvent(kind)))
        continue;
      const double activePowerW =
          component
              .value(QStringLiteral("activePowerW"),
                     component.value(QStringLiteral("activePowerKw"), 0.0)
                             .toDouble() *
                         1000.0)
              .toDouble();
      const double ratedPowerVA =
          component
              .value(QStringLiteral("ratedPowerVA"),
                     component.value(QStringLiteral("ratedPowerKVA"), 0.0)
                             .toDouble() *
                         1000.0)
              .toDouble();
      appendTarget(component.value(QStringLiteral("id")).toString(), kind,
                   component.value(QStringLiteral("bus")).toString(),
                   activePowerW, ratedPowerVA);
    }
  }
  for (const QVariant &value :
       configuration.value(QStringLiteral("emt3Components")).toList()) {
    const QVariantMap component = value.toMap();
    const QVariantMap parameters =
        component.value(QStringLiteral("parameters")).toMap();
    QString bus = component
                      .value(QStringLiteral("bus"),
                             component.value(QStringLiteral("busId")))
                      .toString();
    if (bus.isEmpty())
      bus = component.value(QStringLiteral("connections"))
                .toList()
                .value(0)
                .toString();
    appendTarget(
        component.value(QStringLiteral("id")).toString(),
        component.value(QStringLiteral("kind")).toString(), bus,
        parameters.value(QStringLiteral("activePowerW"), 0.0).toDouble(),
        parameters.value(QStringLiteral("ratedApparentPowerVA"), 0.0)
            .toDouble());
  }
  if (targets.isEmpty()) {
    const QString message =
        switchEvent
            ? QStringLiteral(
                  "Add a switch with two bus connections before scheduling a "
                  "switch event.")
            : (type == QStringLiteral("setpoint")
                   ? QStringLiteral(
                         "Connect a load or supported inverter; DP and EMT "
                         "also support mechanical-power steps on three-phase "
                         "SSN synchronous generators.")
                   : QStringLiteral("Add a load with an existing bus "
                                    "connection before scheduling a load "
                                    "step."));
    return {false, {}, message};
  }
  const QVariantMap defaultTarget = targets.first().toMap();
  double defaultSetpoint =
      defaultTarget.value(QStringLiteral("activePowerW")).toDouble() * 1.1;
  if (defaultTarget.value(QStringLiteral("kind")).toString() ==
      QStringLiteral("generator")) {
    const double ratedPower =
        defaultTarget.value(QStringLiteral("ratedPowerVA")).toDouble();
    if (ratedPower > 0.0)
      defaultSetpoint = std::min(defaultSetpoint, ratedPower);
  }
  const double duration =
      configuration.value(QStringLiteral("simulationTimeSeconds"), 0.1)
          .toDouble();
  const QString defaultPowerUnit = defaultSetpoint >= 1e6 ? QStringLiteral("MW")
                                   : defaultSetpoint >= 1e3
                                       ? QStringLiteral("kW")
                                       : QStringLiteral("W");
  QVariantMap event{
      {QStringLiteral("timeSeconds"), std::min(0.05, duration * 0.5)},
      {QStringLiteral("type"), type},
      {QStringLiteral("target"), defaultTarget.value(QStringLiteral("id"))},
      {QStringLiteral("parameter"), QStringLiteral("activePowerW")},
      {QStringLiteral("displayUnit"), defaultPowerUnit},
      {QStringLiteral("value"), defaultSetpoint}};
  if (switchEvent) {
    event.insert(QStringLiteral("parameter"), QStringLiteral("closed"));
    event.remove(QStringLiteral("displayUnit"));
    event.insert(QStringLiteral("value"), false);
  }
  return {true, event,
          QStringLiteral("Added a scheduled %1 event at %2 s for %3.")
              .arg(type)
              .arg(event.value(QStringLiteral("timeSeconds")).toDouble())
              .arg(event.value(QStringLiteral("target")).toString())};
}

bool CanvasEventEditor::update(QVariantMap &configuration, int index,
                               const QString &key, const QVariant &value) {
  QVariantList events = configuration.value(QStringLiteral("events")).toList();
  if (index < 0 || index >= events.size() ||
      !QSet<QString>{QStringLiteral("timeSeconds"), QStringLiteral("target"),
                     QStringLiteral("parameter"), QStringLiteral("value"),
                     QStringLiteral("displayUnit")}
           .contains(key))
    return false;
  QVariantMap event = events[index].toMap();
  const QVariant previousValue = event.value(key);
  if (key == QStringLiteral("timeSeconds")) {
    const double time = value.toDouble();
    const double duration =
        configuration.value(QStringLiteral("simulationTimeSeconds"), 0.1)
            .toDouble();
    if (!std::isfinite(time) || !std::isfinite(duration) || time <= 0.0 ||
        duration <= 0.0 || time >= duration)
      return false;
    event.insert(key, time);
  } else if (key == QStringLiteral("value") &&
             event.value(QStringLiteral("type")).toString() !=
                 QStringLiteral("switch")) {
    const double numeric = value.toDouble();
    const bool activePower =
        event.value(QStringLiteral("parameter")).toString() ==
        QStringLiteral("activePowerW");
    if (!std::isfinite(numeric) || (activePower && numeric < 0.0))
      return false;
    event.insert(key, numeric);
  } else if (key == QStringLiteral("displayUnit")) {
    const QString parameter =
        event.value(QStringLiteral("parameter")).toString();
    const QString unit = value.toString();
    const QSet<QString> expectedUnits =
        parameter == QStringLiteral("reactivePowerVar")
            ? QSet<QString>{QStringLiteral("var"), QStringLiteral("kvar"),
                            QStringLiteral("Mvar")}
        : parameter == QStringLiteral("voltageV")
            ? QSet<QString>{QStringLiteral("V")}
            : QSet<QString>{QStringLiteral("W"), QStringLiteral("kW"),
                            QStringLiteral("MW")};
    if (!expectedUnits.contains(unit))
      return false;
    event.insert(key, unit);
  } else {
    event.insert(key, value);
  }
  if (previousValue == event.value(key))
    return false;
  events[index] = event;
  configuration.insert(QStringLiteral("events"), events);
  return true;
}

bool CanvasEventEditor::remove(QVariantMap &configuration, int index) {
  QVariantList events = configuration.value(QStringLiteral("events")).toList();
  if (index < 0 || index >= events.size())
    return false;
  events.removeAt(index);
  configuration.insert(QStringLiteral("events"), events);
  return true;
}
