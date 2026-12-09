// SPDX-License-Identifier: MPL-2.0

#include "CanvasEventEditor.h"
#include "SimulationEventSupport.h"

#include <QSet>

#include <algorithm>
#include <cmath>

bool CanvasEventEditor::supportsTemplate(const QString &templateId) {
  static const QSet<QString> supportedTemplates{
      QStringLiteral("emt3-canvas"), QStringLiteral("ieee9-pf"),
      QStringLiteral("ieee39"),      QStringLiteral("ieee118"),
      QStringLiteral("cim-import"),  QStringLiteral("slack-piline-load")};
  return supportedTemplates.contains(templateId);
}

QVariantList CanvasEventEditor::targets(const QString &templateId,
                                        const QString &mode,
                                        const QVariantMap &configuration,
                                        const QString &type) {
  if (!supportsTemplate(templateId))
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
  const auto componentName = [](const QVariantMap &component) {
    QString name = component.value(QStringLiteral("name")).toString();
    if (name.isEmpty())
      name = component.value(QStringLiteral("title")).toString();
    return name;
  };
  auto appendTarget = [&targets, &seen, &buses, type, generatorEventWorkflow,
                       templateId, mode](
                          const QString &id, const QString &kind,
                          const QString &bus, double activePowerW,
                          double ratedPowerVA = 0.0, QString displayName = {}) {
    const bool isSwitch = kind == QStringLiteral("switch") ||
                          kind == QStringLiteral("series-switch");
    const bool isLoad = kind == QStringLiteral("load") ||
                        kind == QStringLiteral("pq-load") ||
                        kind == QStringLiteral("rx-load");
    const bool isSetpointInverter =
        SimulationEventSupport::supportsConverterPowerSetpoint(kind, mode);
    const bool isSetpointGenerator =
        (mode == QStringLiteral("DP") || mode == QStringLiteral("EMT")) &&
        SimulationEventSupport::supportsMechanicalPowerSetpoint(kind, mode);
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
    displayName = displayName.trimmed();
    if (displayName.isEmpty())
      displayName = id;
    if (!bus.isEmpty())
      displayName += QStringLiteral(" · ") + bus;
    targets.push_back(QVariantMap{
        {QStringLiteral("id"), id},
        {QStringLiteral("kind"),
         isSwitch ? QStringLiteral("switch")
                  : (isSetpointGenerator
                         ? QStringLiteral("generator")
                         : (isSetpointInverter ? QStringLiteral("inverter")
                                               : QStringLiteral("load")))},
        {QStringLiteral("activePowerW"), std::max(0.0, activePowerW)},
        {QStringLiteral("ratedPowerVA"), ratedPowerVA},
        {QStringLiteral("parameter"), QStringLiteral("activePowerW")},
        {QStringLiteral("name"), displayName}});
  };
  for (const QVariant &value :
       configuration.value(QStringLiteral("baseComponents")).toList()) {
    const QVariantMap component = value.toMap();
    appendTarget(component.value(QStringLiteral("id")).toString(),
                 component.value(QStringLiteral("kind")).toString(),
                 component.value(QStringLiteral("bus")).toString(),
                 component.value(QStringLiteral("activePowerMw")).toDouble() *
                     1e6,
                 0.0, componentName(component));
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
                   activePowerW, 0.0, componentName(component));
    }
  }
  for (const QVariant &value :
       configuration.value(QStringLiteral("switches")).toList()) {
    const QVariantMap component = value.toMap();
    const QString from = component.value(QStringLiteral("from")).toString();
    const QString to = component.value(QStringLiteral("to")).toString();
    if (!buses.isEmpty() && (to.isEmpty() || !buses.contains(to)))
      continue;
    appendTarget(component.value(QStringLiteral("id")).toString(),
                 QStringLiteral("switch"), from, 0.0, 0.0,
                 componentName(component));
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
      if (!SimulationEventSupport::supportsConverterPowerSetpoint(kind, mode) &&
          !SimulationEventSupport::supportsMechanicalPowerSetpoint(kind, mode))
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
                   activePowerW, ratedPowerVA, componentName(component));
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
            .toDouble(),
        componentName(component));
  }
  if (type == QStringLiteral("setpoint") &&
      (mode == QStringLiteral("DP-DC") || mode == QStringLiteral("EMT-DC"))) {
    const QVariantMap source =
        configuration.value(QStringLiteral("source")).toMap();
    QString sourceId =
        configuration.value(QStringLiteral("sourceId"), QStringLiteral("Slack"))
            .toString();
    if (sourceId.isEmpty())
      sourceId = QStringLiteral("Slack");
    if (!seen.contains(sourceId)) {
      QString sourceName = componentName(source);
      if (sourceName.isEmpty())
        sourceName = sourceId;
      targets.push_back(QVariantMap{
          {QStringLiteral("id"), sourceId},
          {QStringLiteral("kind"), QStringLiteral("source")},
          {QStringLiteral("voltageV"),
           configuration.value(QStringLiteral("sourceVoltageKv"), 20.0)
                   .toDouble() *
               1000.0},
          {QStringLiteral("parameter"), QStringLiteral("voltageV")},
          {QStringLiteral("name"), sourceName}});
    }
  }
  return targets;
}

CanvasEventCreation
CanvasEventEditor::createDefault(const QString &templateId, const QString &mode,
                                 const QVariantMap &configuration,
                                 const QString &type) {
  const bool switchEvent = type == QStringLiteral("switch");
  const QVariantList targets =
      CanvasEventEditor::targets(templateId, mode, configuration, type);
  if (targets.isEmpty()) {
    const QString message =
        switchEvent
            ? QStringLiteral(
                  "Add a switch with two bus connections before scheduling a "
                  "switch event.")
            : (type == QStringLiteral("setpoint")
                   ? QStringLiteral(
                         "Connect a load or supported inverter; DP and EMT "
                         "also support converter power setpoints and "
                         "mechanical-power steps on three-phase SSN "
                         "synchronous generators.")
                   : QStringLiteral("Add a load with an existing bus "
                                    "connection before scheduling a load "
                                    "step."));
    return {false, {}, message};
  }
  const QVariantMap defaultTarget = targets.first().toMap();
  const bool voltageSourceTarget =
      defaultTarget.value(QStringLiteral("kind")).toString() ==
      QStringLiteral("source");
  double defaultSetpoint =
      voltageSourceTarget
          ? defaultTarget.value(QStringLiteral("voltageV")).toDouble()
          : defaultTarget.value(QStringLiteral("activePowerW")).toDouble() *
                1.1;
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
      {QStringLiteral("parameter"), voltageSourceTarget
                                        ? QStringLiteral("voltageV")
                                        : QStringLiteral("activePowerW")},
      {QStringLiteral("displayUnit"),
       voltageSourceTarget ? QStringLiteral("V") : defaultPowerUnit},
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
  // A no-op edit is still a valid edit. In particular, the event-time field
  // uses the return value to distinguish an accepted time from a rejected
  // one, so re-entering the current valid value must clear any stale error.
  if (previousValue == event.value(key))
    return true;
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
