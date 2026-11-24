#include "NetworkValidator.h"

#include <QSet>
#include <QStringList>
#include <QVariantList>

#include <cmath>

namespace {
bool isLoadKind(QString kind) {
  kind = kind.toLower();
  return kind.contains(QStringLiteral("load")) ||
         kind == QStringLiteral("pq") || kind == QStringLiteral("rx");
}

bool isSwitchKind(QString kind) {
  return kind.toLower().contains(QStringLiteral("switch"));
}

void collectComponents(const QVariantList &components,
                       const QString &defaultKind, QSet<QString> &all,
                       QSet<QString> &loads, QSet<QString> &switches) {
  for (const QVariant &entry : components) {
    const QVariantMap component = entry.toMap();
    const QString id = component.value(QStringLiteral("id")).toString();
    if (id.isEmpty())
      continue;
    all.insert(id);
    const QString kind =
        component.value(QStringLiteral("kind"), defaultKind).toString();
    if (isLoadKind(kind))
      loads.insert(id);
    if (isSwitchKind(kind))
      switches.insert(id);
  }
}
} // namespace

QVariantMap NetworkValidator::validate(const QString &mode,
                                       const QString &templateId,
                                       const QVariantMap &configuration) {
  QStringList errors;
  QStringList warnings;
  QSet<QString> errorComponentIds;
  const bool dynamic =
      mode == QStringLiteral("DP") || mode == QStringLiteral("EMT");
  const double defaultStep = mode == QStringLiteral("DP") ? 0.001 : 0.00005;
  const double timeStep =
      configuration.value(QStringLiteral("timeStepSeconds"), defaultStep)
          .toDouble();
  const double duration =
      configuration.value(QStringLiteral("simulationTimeSeconds"), 0.1)
          .toDouble();

  if (dynamic && (!std::isfinite(timeStep) || timeStep <= 0.0))
    errors << QStringLiteral(
        "Timestep must be a finite number greater than 0.");
  if (dynamic && (!std::isfinite(duration) || duration <= 0.0))
    errors << QStringLiteral("Runtime must be a finite number greater than 0.");
  const double requestedSteps = duration / timeStep;
  if (dynamic && std::isfinite(timeStep) && timeStep > 0.0 &&
      std::isfinite(duration) && duration > 0.0) {
    if (requestedSteps > 1e7) {
      errors << QStringLiteral(
          "Timestep and Runtime require more than 10 million steps, which "
          "exceeds the backend limit. Increase Timestep or reduce Runtime.");
    } else if (requestedSteps > 1e6) {
      warnings << QStringLiteral(
          "This run contains more than one million time steps and may take a "
          "long time. Increase Timestep or reduce Runtime if that is not "
          "intentional.");
    }
  }

  const QVariantList events =
      configuration.value(QStringLiteral("events")).toList();
  if (mode == QStringLiteral("PF") && !events.isEmpty())
    errors << QStringLiteral(
        "Scheduled events require DP or EMT because power flow has no time "
        "axis.");

  QSet<QString> allComponents;
  QSet<QString> loads;
  QSet<QString> switches;
  QSet<QString> setpointInverters;
  collectComponents(configuration.value(QStringLiteral("loads")).toList(),
                    QStringLiteral("load"), allComponents, loads, switches);
  collectComponents(configuration.value(QStringLiteral("extraLoads")).toList(),
                    QStringLiteral("load"), allComponents, loads, switches);
  collectComponents(configuration.value(QStringLiteral("switches")).toList(),
                    QStringLiteral("switch"), allComponents, loads, switches);
  const QVariantList nativeComponents =
      configuration.value(QStringLiteral("emt3Components")).toList();
  collectComponents(nativeComponents, {}, allComponents, loads, switches);
  for (const QVariant &entry : nativeComponents) {
    const QVariantMap component = entry.toMap();
    if (component.value(QStringLiteral("kind")).toString() ==
        QStringLiteral("vsi-average-dq"))
      setpointInverters.insert(
          component.value(QStringLiteral("id")).toString());
  }
  collectComponents(
      configuration.value(QStringLiteral("baseComponents")).toList(), {},
      allComponents, loads, switches);
  for (const QString &key :
       {QStringLiteral("lines"), QStringLiteral("extraLines"),
        QStringLiteral("transformers"), QStringLiteral("extraTransformers"),
        QStringLiteral("generators"), QStringLiteral("currentSources")})
    collectComponents(configuration.value(key).toList(), {}, allComponents,
                      loads, switches);

  if (dynamic && std::isfinite(duration) && duration > 0.0) {
    for (const QVariant &entry : events) {
      const QVariantMap event = entry.toMap();
      const QString target = event.value(QStringLiteral("target")).toString();
      const QString type = event.value(QStringLiteral("type")).toString();
      const double time =
          event.value(QStringLiteral("timeSeconds"), -1.0).toDouble();
      QString issue;
      if (!std::isfinite(time) || time <= 0.0 || time >= duration) {
        issue = QStringLiteral("Event time must be greater than 0 and earlier "
                               "than Runtime.");
      } else if (!allComponents.contains(target)) {
        issue = QStringLiteral("Event target '%1' is not in this model.")
                    .arg(target.isEmpty() ? QStringLiteral("(empty)") : target);
      } else if (type == QStringLiteral("switch")) {
        if (!switches.contains(target))
          issue = QStringLiteral("Switch event target '%1' is not a switch.")
                      .arg(target);
      } else if (type == QStringLiteral("load-step") ||
                 type == QStringLiteral("setpoint")) {
        const QString parameter =
            event.value(QStringLiteral("parameter")).toString();
        const double value = event.value(QStringLiteral("value")).toDouble();
        const bool inverterTarget = setpointInverters.contains(target);
        const bool supportedTarget =
            loads.contains(target) ||
            (type == QStringLiteral("setpoint") && inverterTarget &&
             mode == QStringLiteral("EMT"));
        if (!supportedTarget) {
          issue = QStringLiteral(
                      "Event target '%1' is not a supported load or inverter "
                      "setpoint target in this "
                      "backend.")
                      .arg(target);
        } else if (parameter != QStringLiteral("activePowerW") &&
                   parameter != QStringLiteral("reactivePowerVar")) {
          issue = QStringLiteral("Power event '%1' uses an unsupported "
                                 "setpoint field.")
                      .arg(target);
        } else if (!std::isfinite(value) ||
                   (parameter == QStringLiteral("activePowerW") &&
                    value < 0.0)) {
          issue = QStringLiteral("Power event '%1' needs a finite value; "
                                 "active power cannot be negative.")
                      .arg(target);
        }
      } else {
        issue = QStringLiteral("Event type '%1' is not supported.").arg(type);
      }
      if (!issue.isEmpty()) {
        errors << issue;
        if (!target.isEmpty())
          errorComponentIds.insert(target);
      }
    }
  }

  Q_UNUSED(templateId)
  return {{QStringLiteral("errors"), errors},
          {QStringLiteral("warnings"), warnings},
          {QStringLiteral("errorComponentIds"), errorComponentIds.values()}};
}
