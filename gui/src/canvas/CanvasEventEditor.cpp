// SPDX-License-Identifier: MPL-2.0

#include "CanvasEventEditor.h"
#include "SimulationEventSupport.h"

#include <QSet>

#include <algorithm>
#include <cmath>
#include <limits>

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
  for (const QString &busListKey :
       {QStringLiteral("buses"), QStringLiteral("layoutBuses"),
        QStringLiteral("extraBuses")}) {
    for (const QVariant &value : configuration.value(busListKey).toList())
      buses.insert(value.toMap().value(QStringLiteral("id")).toString());
  }
  const auto componentName = [](const QVariantMap &component) {
    QString name = component.value(QStringLiteral("name")).toString();
    if (name.isEmpty())
      name = component.value(QStringLiteral("title")).toString();
    return name;
  };
  auto appendTarget = [&targets, &seen, &buses, type, mode](
                          const QString &id, const QString &kind,
                          const QString &bus, double activePowerW,
                          double reactivePowerVar = 0.0,
                          double ratedPowerVA = 0.0, QString displayName = {},
                          bool controlled = false) {
    const bool isSwitch = kind == QStringLiteral("switch") ||
                          kind == QStringLiteral("series-switch");
    const bool isLoad = type == QStringLiteral("load-step") &&
                        SimulationEventSupport::supportsLoadStep(kind, mode);
    const bool isSetpointInverter =
        SimulationEventSupport::supportsConverterPowerSetpoint(kind, mode);
    const bool isSetpointGenerator =
        (mode == QStringLiteral("DP") || mode == QStringLiteral("EMT")) &&
        SimulationEventSupport::supportsMechanicalPowerSetpoint(kind, mode);
    const bool isSetpointCurrentSource =
        controlled &&
        SimulationEventSupport::supportsConverterPowerSetpoint(kind, mode);
    const bool typeAllows = (type == QStringLiteral("switch") && isSwitch) ||
                            (type == QStringLiteral("load-step") && isLoad) ||
                            (type == QStringLiteral("setpoint") &&
                             (isSetpointInverter || isSetpointCurrentSource ||
                              isSetpointGenerator));
    if (id.isEmpty() || seen.contains(id) || !typeAllows ||
        (!buses.isEmpty() &&
         ((isLoad || isSwitch || isSetpointInverter || isSetpointGenerator ||
           isSetpointCurrentSource) &&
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
         isSwitch
             ? QStringLiteral("switch")
             : (isSetpointGenerator
                    ? QStringLiteral("generator")
                    : (isSetpointCurrentSource
                           ? QStringLiteral("current-source")
                           : (isSetpointInverter ? QStringLiteral("inverter")
                                                 : QStringLiteral("load"))))},
        {QStringLiteral("activePowerW"), activePowerW},
        {QStringLiteral("reactivePowerVar"), reactivePowerVar},
        {QStringLiteral("ratedPowerVA"), ratedPowerVA},
        {QStringLiteral("parameter"), QStringLiteral("activePowerW")},
        {QStringLiteral("name"), displayName}});
  };
  for (const QVariant &value :
       configuration.value(QStringLiteral("baseComponents")).toList()) {
    const QVariantMap component = value.toMap();
    const QString baseKind = component.value(QStringLiteral("kind")).toString();
    if (baseKind == QStringLiteral("load")) {
      // Older built-in cases keep their original elements in baseComponents.
      // Normalize their legacy `load` label to the catalog model that the
      // dynamic backend assembles, so these loads are selectable for steps.
      appendTarget(
          component.value(QStringLiteral("id")).toString(),
          QStringLiteral("pq-load"),
          component.value(QStringLiteral("bus")).toString(),
          component.value(QStringLiteral("activePowerMw")).toDouble() * 1e6,
          component.value(QStringLiteral("reactivePowerMvar")).toDouble() * 1e6,
          0.0, componentName(component));
    } else if ((baseKind == QStringLiteral("source") ||
                baseKind == QStringLiteral("generator")) &&
               component.value(QStringLiteral("busType")).toString() !=
                   QStringLiteral("Slack")) {
      // Legacy PV machines are materialized as SSN synchronous generators by
      // the network adapter. Present the same target and capability here.
      appendTarget(
          component.value(QStringLiteral("id")).toString(),
          QStringLiteral("synchronous-generator-ideal"),
          component.value(QStringLiteral("bus")).toString(),
          component.value(QStringLiteral("activePowerKw")).toDouble() * 1e3,
          component.value(QStringLiteral("reactivePowerKvar")).toDouble() * 1e3,
          component.value(QStringLiteral("ratedPowerKVA")).toDouble() * 1e3,
          componentName(component));
    }
  }
  QStringList loadKeys{QStringLiteral("loads"), QStringLiteral("extraLoads")};
  for (const QString &listKey : loadKeys) {
    for (const QVariant &value : configuration.value(listKey).toList()) {
      const QVariantMap component = value.toMap();
      const QString modelKind =
          component
              .value(QStringLiteral("modelKind"), QStringLiteral("pq-load"))
              .toString();
      if (type == QStringLiteral("load-step") &&
          !SimulationEventSupport::supportsLoadStep(modelKind, mode))
        continue;
      const double activePowerW =
          component
              .value(QStringLiteral("activePowerW"),
                     component.value(QStringLiteral("activePowerMw"), 0.0)
                             .toDouble() *
                         1e6)
              .toDouble() +
          component.value(QStringLiteral("activePowerKw"), 0.0).toDouble() *
              1e3;
      const double reactivePowerVar =
          component
              .value(QStringLiteral("reactivePowerVar"),
                     component.value(QStringLiteral("reactivePowerMvar"), 0.0)
                             .toDouble() *
                         1e6)
              .toDouble() +
          component.value(QStringLiteral("reactivePowerKvar"), 0.0).toDouble() *
              1e3;
      appendTarget(component.value(QStringLiteral("id")).toString(), modelKind,
                   component.value(QStringLiteral("bus")).toString(),
                   activePowerW, reactivePowerVar, 0.0,
                   componentName(component));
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
                 QStringLiteral("switch"), from, 0.0, 0.0, 0.0,
                 componentName(component));
  }
  if (type == QStringLiteral("setpoint") &&
      (mode == QStringLiteral("DP") || mode == QStringLiteral("EMT"))) {
    for (const QVariant &value :
         configuration.value(QStringLiteral("generators")).toList()) {
      const QVariantMap component = value.toMap();
      const QString kind = SimulationEventSupport::effectiveGeneratorModelKind(
          component.value(QStringLiteral("modelKind")).toString());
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
      const double reactivePowerVar =
          component
              .value(QStringLiteral("reactivePowerVar"),
                     component.value(QStringLiteral("reactivePowerKvar"), 0.0)
                             .toDouble() *
                         1e3)
              .toDouble();
      appendTarget(component.value(QStringLiteral("id")).toString(), kind,
                   component.value(QStringLiteral("bus")).toString(),
                   activePowerW, reactivePowerVar, ratedPowerVA,
                   componentName(component));
    }
  }
  if (type == QStringLiteral("setpoint") &&
      (mode == QStringLiteral("DP") || mode == QStringLiteral("EMT"))) {
    for (const QVariant &value :
         configuration.value(QStringLiteral("hvdcConverters")).toList()) {
      const QVariantMap converter = value.toMap();
      const QString id = converter.value(QStringLiteral("id")).toString();
      if (seen.contains(id))
        continue;
      appendTarget(
          id, QStringLiteral("ssn-mmc"),
          converter.value(QStringLiteral("acBus")).toString(),
          converter
              .value(QStringLiteral("dcActivePowerInjectionW"),
                     converter.value(QStringLiteral("activePowerW"), 0.0))
              .toDouble(),
          converter.value(QStringLiteral("reactivePowerVar"), 0.0).toDouble(),
          converter.value(QStringLiteral("ratedPowerVA"), 0.0).toDouble(),
          componentName(converter));
    }
    for (const QVariant &value :
         configuration.value(QStringLiteral("currentSources")).toList()) {
      const QVariantMap source = value.toMap();
      if (!source.value(QStringLiteral("controlled")).toBool())
        continue;
      const double activePowerW =
          source
              .value(QStringLiteral("activePowerW"),
                     source.value(QStringLiteral("activePowerKw"), 0.0)
                             .toDouble() *
                         1e3)
              .toDouble();
      const double reactivePowerVar =
          source
              .value(QStringLiteral("reactivePowerVar"),
                     source.value(QStringLiteral("reactivePowerKvar"), 0.0)
                             .toDouble() *
                         1e3)
              .toDouble();
      appendTarget(source.value(QStringLiteral("id")).toString(),
                   QStringLiteral("controlled-current-source"),
                   source.value(QStringLiteral("bus")).toString(), activePowerW,
                   reactivePowerVar,
                   source.value(QStringLiteral("ratedPowerVA"), 0.0).toDouble(),
                   componentName(source), true);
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
        parameters.value(QStringLiteral("reactivePowerVar"), 0.0).toDouble(),
        parameters.value(QStringLiteral("ratedApparentPowerVA"), 0.0)
            .toDouble(),
        componentName(component),
        component
            .value(QStringLiteral("controlled"),
                   component.value(QStringLiteral("kind")).toString() ==
                       QStringLiteral("controlled-current-source"))
            .toBool());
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
          : defaultTarget.value(QStringLiteral("activePowerW")).toDouble();
  if (type == QStringLiteral("load-step"))
    defaultSetpoint *= 1.1;
  if (defaultTarget.value(QStringLiteral("kind")).toString() ==
      QStringLiteral("generator")) {
    const double ratedPower =
        defaultTarget.value(QStringLiteral("ratedPowerVA")).toDouble();
    if (ratedPower > 0.0)
      defaultSetpoint = std::min(defaultSetpoint, ratedPower);
  }
  const double duration =
      configuration.value(QStringLiteral("simulationTimeSeconds"), 1.0)
          .toDouble();
  const double defaultMagnitude = std::abs(defaultSetpoint);
  const QString defaultPowerUnit =
      defaultMagnitude >= 1e6   ? QStringLiteral("MW")
      : defaultMagnitude >= 1e3 ? QStringLiteral("kW")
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
                               const QString &key, const QVariant &value,
                               const QString &templateId, const QString &mode) {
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
    double time = value.toDouble();
    const double duration =
        configuration.value(QStringLiteral("simulationTimeSeconds"), 1.0)
            .toDouble();
    if (!std::isfinite(time) || !std::isfinite(duration) || time <= 0.0 ||
        duration <= 0.0 || time >= duration)
      return false;
    const double step =
        configuration.value(QStringLiteral("timeStepSeconds"), 0.0).toDouble();
    if (std::isfinite(step) && step > 0.0) {
      const double stepRatio = time / step;
      const double nearestStep = std::round(stepRatio);
      const double tolerance = 32.0 * std::numeric_limits<double>::epsilon() *
                               std::max(1.0, std::abs(stepRatio));
      const double stepIndex =
          std::abs(stepRatio - nearestStep) <= tolerance
              ? nearestStep
              : std::ceil(stepRatio);
      time = stepIndex * step;
      if (!std::isfinite(time) || time <= 0.0 || time >= duration)
        return false;
    }
    event.insert(key, time);
  } else if (key == QStringLiteral("value") &&
             event.value(QStringLiteral("type")).toString() !=
                 QStringLiteral("switch")) {
    const double numeric = value.toDouble();
    const bool activePower =
        event.value(QStringLiteral("parameter")).toString() ==
        QStringLiteral("activePowerW");
    const QVariantMap target = [&]() {
      const QVariantList available =
          targets(templateId, mode, configuration,
                  event.value(QStringLiteral("type")).toString());
      for (const QVariant &candidate : available) {
        const QVariantMap item = candidate.toMap();
        if (item.value(QStringLiteral("id")).toString() ==
            event.value(QStringLiteral("target")).toString())
          return item;
      }
      return QVariantMap{};
    }();
    const QString targetKind = target.value(QStringLiteral("kind")).toString();
    const bool mayReversePower = targetKind == QStringLiteral("inverter") ||
                                 targetKind == QStringLiteral("current-source");
    if (!std::isfinite(numeric) ||
        (activePower && numeric < 0.0 && !mayReversePower))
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
  } else if (key == QStringLiteral("target")) {
    const QVariantMap selectedTarget = [&]() {
      const QVariantList available =
          targets(templateId, mode, configuration,
                  event.value(QStringLiteral("type")).toString());
      for (const QVariant &candidate : available) {
        const QVariantMap target = candidate.toMap();
        if (target.value(QStringLiteral("id")).toString() == value.toString())
          return target;
      }
      return QVariantMap{};
    }();
    if (selectedTarget.isEmpty())
      return false;
    const QString kind =
        selectedTarget.value(QStringLiteral("kind")).toString();
    const QString parameter = kind == QStringLiteral("source")
                                  ? QStringLiteral("voltageV")
                                  : QStringLiteral("activePowerW");
    const double initial =
        kind == QStringLiteral("source")
            ? selectedTarget.value(QStringLiteral("voltageV")).toDouble()
            : selectedTarget.value(QStringLiteral("activePowerW")).toDouble();
    double defaultValue = initial;
    if (event.value(QStringLiteral("type")).toString() ==
        QStringLiteral("load-step"))
      defaultValue *= 1.1;
    const double rating =
        selectedTarget.value(QStringLiteral("ratedPowerVA")).toDouble();
    if (rating > 0.0 && std::abs(defaultValue) > rating)
      defaultValue = std::copysign(rating, defaultValue);
    event.insert(QStringLiteral("target"), value);
    event.insert(QStringLiteral("parameter"), parameter);
    event.insert(QStringLiteral("value"), defaultValue);
    event.insert(
        QStringLiteral("displayUnit"),
        parameter == QStringLiteral("voltageV")
            ? QStringLiteral("V")
            : (std::abs(defaultValue) >= 1e6
                   ? QStringLiteral("MW")
                   : (std::abs(defaultValue) >= 1e3 ? QStringLiteral("kW")
                                                    : QStringLiteral("W"))));
  } else if (key == QStringLiteral("parameter")) {
    const QVariantMap selectedTarget = [&]() {
      const QVariantList available =
          targets(templateId, mode, configuration,
                  event.value(QStringLiteral("type")).toString());
      for (const QVariant &candidate : available) {
        const QVariantMap target = candidate.toMap();
        if (target.value(QStringLiteral("id")).toString() ==
            event.value(QStringLiteral("target")).toString())
          return target;
      }
      return QVariantMap{};
    }();
    const QString parameter = value.toString();
    const QString kind =
        selectedTarget.value(QStringLiteral("kind")).toString();
    const bool validParameter =
        (parameter == QStringLiteral("voltageV") &&
         kind == QStringLiteral("source")) ||
        (parameter == QStringLiteral("activePowerW") &&
         kind != QStringLiteral("source")) ||
        (parameter == QStringLiteral("reactivePowerVar") &&
         (kind == QStringLiteral("load") ||
          kind == QStringLiteral("inverter") ||
          kind == QStringLiteral("current-source")));
    if (!validParameter)
      return false;
    double defaultValue =
        parameter == QStringLiteral("voltageV")
            ? selectedTarget.value(QStringLiteral("voltageV")).toDouble()
            : selectedTarget
                  .value(parameter == QStringLiteral("reactivePowerVar")
                             ? QStringLiteral("reactivePowerVar")
                             : QStringLiteral("activePowerW"))
                  .toDouble();
    if (event.value(QStringLiteral("type")).toString() ==
        QStringLiteral("load-step"))
      defaultValue *= 1.1;
    event.insert(key, parameter);
    event.insert(QStringLiteral("value"), defaultValue);
    const double magnitude = std::abs(defaultValue);
    event.insert(
        QStringLiteral("displayUnit"),
        parameter == QStringLiteral("voltageV") ? QStringLiteral("V")
        : parameter == QStringLiteral("reactivePowerVar")
            ? (magnitude >= 1e6 ? QStringLiteral("Mvar")
                                : (magnitude >= 1e3 ? QStringLiteral("kvar")
                                                    : QStringLiteral("var")))
            : (magnitude >= 1e6 ? QStringLiteral("MW")
                                : (magnitude >= 1e3 ? QStringLiteral("kW")
                                                    : QStringLiteral("W"))));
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
