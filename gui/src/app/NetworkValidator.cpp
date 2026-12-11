#include "NetworkValidator.h"
#include "Emt3ComponentCatalog.h"
#include "GfmParameterScaling.h"
#include "SimulationEventSupport.h"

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

QString invalidGfmControllerMessage(const QString &id) {
  return QStringLiteral(
             "GFM '%1' has invalid controller or electrical parameters: "
             "inertia, filter values, bandwidths, droops, and damping must be "
             "finite and within their supported ranges.")
      .arg(id);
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

QString configuredLoadModelKind(const QVariantMap &configuration,
                                const QString &target) {
  for (const QString &key :
       {QStringLiteral("loads"), QStringLiteral("extraLoads"),
        QStringLiteral("baseComponents"), QStringLiteral("emt3Components")}) {
    for (const QVariant &entry : configuration.value(key).toList()) {
      const QVariantMap component = entry.toMap();
      if (component.value(QStringLiteral("id")).toString() != target)
        continue;
      QString kind =
          key == QStringLiteral("loads") || key == QStringLiteral("extraLoads")
              ? component
                    .value(QStringLiteral("modelKind"),
                           QStringLiteral("pq-load"))
                    .toString()
              : component.value(QStringLiteral("kind")).toString();
      if (kind == QStringLiteral("load"))
        kind = QStringLiteral("pq-load");
      return kind;
    }
  }
  return {};
}

bool isControlledCurrentSourceTarget(const QVariantMap &configuration,
                                     const QString &target) {
  for (const QVariant &entry :
       configuration.value(QStringLiteral("currentSources")).toList()) {
    const QVariantMap source = entry.toMap();
    if (source.value(QStringLiteral("id")).toString() == target &&
        source.value(QStringLiteral("controlled")).toBool())
      return true;
  }
  for (const QVariant &entry :
       configuration.value(QStringLiteral("emt3Components")).toList()) {
    const QVariantMap source = entry.toMap();
    if (source.value(QStringLiteral("id")).toString() == target &&
        (source.value(QStringLiteral("controlled"), false).toBool() ||
         source.value(QStringLiteral("kind")).toString() ==
             QStringLiteral("controlled-current-source")))
      return true;
  }
  return false;
}
} // namespace

QVariantMap NetworkValidator::validate(const QString &mode,
                                       const QString &templateId,
                                       const QVariantMap &configuration) {
  QStringList errors;
  QStringList warnings;
  QSet<QString> errorComponentIds;
  const bool dynamic =
      mode == QStringLiteral("DP") || mode == QStringLiteral("DP-DC") ||
      mode == QStringLiteral("EMT") || mode == QStringLiteral("EMT-DC");
  const double defaultStep =
      (mode == QStringLiteral("DP") || mode == QStringLiteral("DP-DC"))
          ? 0.001
          : (mode == QStringLiteral("EMT-DC") ? 50e-6 : 0.00005);
  const double timeStep =
      configuration.value(QStringLiteral("timeStepSeconds"), defaultStep)
          .toDouble();
  const double duration =
      configuration.value(QStringLiteral("simulationTimeSeconds"), 1.0)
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
  QSet<QString> dcPqLoadTargets;
  if (mode == QStringLiteral("EMT-DC") || mode == QStringLiteral("DP-DC")) {
    for (const QVariant &entry :
         configuration.value(QStringLiteral("emt3Components")).toList()) {
      const QVariantMap component = entry.toMap();
      if (component.value(QStringLiteral("kind")).toString() ==
          QStringLiteral("pq-load"))
        dcPqLoadTargets.insert(
            component.value(QStringLiteral("id")).toString());
    }
    for (const QVariant &entry :
         configuration.value(QStringLiteral("loads")).toList()) {
      const QVariantMap load = entry.toMap();
      if (load.value(QStringLiteral("modelKind")).toString() ==
          QStringLiteral("pq-load"))
        dcPqLoadTargets.insert(load.value(QStringLiteral("id")).toString());
    }
  }
  if (mode == QStringLiteral("SP") && !events.isEmpty())
    errors << QStringLiteral(
        "Scheduled events are not supported in the single-phase steady-state "
        "SP domain.");
  if (mode == QStringLiteral("DP-DC")) {
    for (const QVariant &entry : events) {
      const QVariantMap event = entry.toMap();
      const QString type = event.value(QStringLiteral("type")).toString();
      const QString target = event.value(QStringLiteral("target")).toString();
      const QString parameter =
          event.value(QStringLiteral("parameter")).toString();
      const bool currentSourceSetpoint =
          type == QStringLiteral("setpoint") &&
          (parameter == QStringLiteral("activePowerW") ||
           parameter == QStringLiteral("reactivePowerVar")) &&
          isControlledCurrentSourceTarget(configuration, target);
      const bool pqLoadStep = type == QStringLiteral("load-step") &&
                              parameter == QStringLiteral("activePowerW") &&
                              dcPqLoadTargets.contains(target);
      const bool sourceVoltageSetpoint =
          type == QStringLiteral("setpoint") &&
          parameter == QStringLiteral("voltageV") &&
          target ==
              configuration
                  .value(QStringLiteral("sourceId"), QStringLiteral("Slack"))
                  .toString();
      if (type != QStringLiteral("switch") && !currentSourceSetpoint &&
          !pqLoadStep && !sourceVoltageSetpoint) {
        errors << QStringLiteral(
            "DP DC supports switch events, PQ-load active-power steps, "
            "controlled current-source power setpoints, and source-voltage "
            "steps.");
        break;
      }
    }
  }
  if (mode == QStringLiteral("EMT-DC")) {
    for (const QVariant &entry : events) {
      const QVariantMap event = entry.toMap();
      const QString type = event.value(QStringLiteral("type")).toString();
      const QString target = event.value(QStringLiteral("target")).toString();
      const QString parameter =
          event.value(QStringLiteral("parameter")).toString();
      const bool controlledSourcePowerEvent =
          type == QStringLiteral("setpoint") &&
          (parameter == QStringLiteral("activePowerW") ||
           parameter == QStringLiteral("reactivePowerVar")) &&
          isControlledCurrentSourceTarget(configuration, target);
      const bool pqLoadStep = type == QStringLiteral("load-step") &&
                              parameter == QStringLiteral("activePowerW") &&
                              dcPqLoadTargets.contains(target);
      const bool sourceVoltageSetpoint =
          type == QStringLiteral("setpoint") &&
          parameter == QStringLiteral("voltageV") &&
          target ==
              configuration
                  .value(QStringLiteral("sourceId"), QStringLiteral("Slack"))
                  .toString();
      if (type != QStringLiteral("switch") && !controlledSourcePowerEvent &&
          !pqLoadStep && !sourceVoltageSetpoint) {
        errors << QStringLiteral(
            "EMT DC supports switch events, PQ-load active-power steps, "
            "controlled current-source power setpoints, and source-voltage "
            "steps.");
        break;
      }
    }
  }

  QSet<QString> allComponents;
  QSet<QString> loads;
  QSet<QString> switches;
  QSet<QString> setpointInverters;
  QSet<QString> setpointGfms;
  QSet<QString> setpointStateSpaceInverters;
  QSet<QString> setpointCurrentSources;
  QSet<QString> setpointSynchronousGenerators;
  QSet<QString> setpointMmcConverters;
  QSet<QString> busIds;
  const QVariantList busList =
      configuration.value(QStringLiteral("buses")).toList() +
      configuration.value(QStringLiteral("layoutBuses")).toList() +
      configuration.value(QStringLiteral("extraBuses")).toList();
  for (const QVariant &busValue : busList) {
    const QString id = busValue.toMap().value(QStringLiteral("id")).toString();
    if (!id.isEmpty())
      busIds.insert(id);
  }
  QSet<QString> connectedBusIds;
  if (!busIds.isEmpty()) {
    const auto validateBusReference = [&busIds, &connectedBusIds, &errors,
                                       &errorComponentIds](
                                          const QVariantMap &component,
                                          const QString &field,
                                          const QString &componentType) {
      const QString id = component.value(QStringLiteral("id")).toString();
      const QString busId = component.value(field).toString();
      if (busId.isEmpty()) {
        errors << QStringLiteral("%1 '%2' is missing its required '%3' bus.")
                      .arg(componentType,
                           id.isEmpty() ? QStringLiteral("(unnamed)") : id,
                           field);
        if (!id.isEmpty())
          errorComponentIds.insert(id);
      } else if (!busIds.contains(busId)) {
        errors << QStringLiteral("%1 '%2' references missing bus '%3'.")
                      .arg(componentType,
                           id.isEmpty() ? QStringLiteral("(unnamed)") : id,
                           busId);
        if (!id.isEmpty())
          errorComponentIds.insert(id);
      } else {
        connectedBusIds.insert(busId);
      }
    };
    const auto validateTwoBusComponents = [&validateBusReference, &errors,
                                           &errorComponentIds](
                                              const QVariantList &components,
                                              const QString &componentType) {
      for (const QVariant &entry : components) {
        const QVariantMap component = entry.toMap();
        const QString id = component.value(QStringLiteral("id")).toString();
        const QString from = component.value(QStringLiteral("from")).toString();
        const QString to = component.value(QStringLiteral("to")).toString();
        validateBusReference(component, QStringLiteral("from"), componentType);
        validateBusReference(component, QStringLiteral("to"), componentType);
        if (!from.isEmpty() && from == to) {
          errors << QStringLiteral("%1 '%2' connects both ends to bus '%3'.")
                        .arg(componentType,
                             id.isEmpty() ? QStringLiteral("(unnamed)") : id,
                             from);
          if (!id.isEmpty())
            errorComponentIds.insert(id);
        }
      }
    };
    for (const QString &key :
         {QStringLiteral("lines"), QStringLiteral("extraLines")})
      validateTwoBusComponents(configuration.value(key).toList(),
                               QStringLiteral("Line"));
    for (const QString &key :
         {QStringLiteral("transformers"), QStringLiteral("extraTransformers")})
      validateTwoBusComponents(configuration.value(key).toList(),
                               QStringLiteral("Transformer"));
    for (const QString &key :
         {QStringLiteral("loads"), QStringLiteral("extraLoads"),
          QStringLiteral("generators"), QStringLiteral("currentSources")}) {
      const QString componentType = key.contains(QStringLiteral("load"))
                                        ? QStringLiteral("Load")
                                        : (key == QStringLiteral("generators")
                                               ? QStringLiteral("Generator")
                                               : QStringLiteral("Source"));
      for (const QVariant &entry : configuration.value(key).toList())
        validateBusReference(entry.toMap(), QStringLiteral("bus"),
                             componentType);
    }
    for (const QVariant &entry :
         configuration.value(QStringLiteral("switches")).toList()) {
      const QVariantMap component = entry.toMap();
      if (component.contains(QStringLiteral("from")) ||
          component.contains(QStringLiteral("to"))) {
        validateTwoBusComponents(QVariantList{component},
                                 QStringLiteral("Switch"));
      } else {
        validateBusReference(component, QStringLiteral("bus"),
                             QStringLiteral("Switch"));
      }
    }
    for (const QVariant &entry :
         configuration.value(QStringLiteral("emt3Components")).toList()) {
      for (const QVariant &connection :
           entry.toMap().value(QStringLiteral("connections")).toList()) {
        const QString busId = connection.toString();
        if (busIds.contains(busId))
          connectedBusIds.insert(busId);
      }
    }
    const QString referenceBus =
        configuration.value(QStringLiteral("sourceBus")).toString();
    if (!referenceBus.isEmpty()) {
      if (!busIds.contains(referenceBus)) {
        errors << QStringLiteral("Reference source points to missing bus '%1'.")
                      .arg(referenceBus);
      } else {
        connectedBusIds.insert(referenceBus);
      }
    }
    bool hasVoltageReference =
        !referenceBus.isEmpty() && busIds.contains(referenceBus);
    for (const QVariant &entry :
         configuration.value(QStringLiteral("generators")).toList()) {
      const QString busId =
          entry.toMap().value(QStringLiteral("bus")).toString();
      if (busIds.contains(busId))
        hasVoltageReference = true;
    }
    const QVariantList referenceComponents =
        configuration.value(QStringLiteral("emt3Components")).toList() +
        configuration.value(QStringLiteral("baseComponents")).toList();
    for (const QVariant &entry : referenceComponents) {
      const QVariantMap component = entry.toMap();
      const QString kind =
          component.value(QStringLiteral("kind")).toString().toLower();
      bool referenceKind = kind.contains(QStringLiteral("generator")) ||
                           kind.contains(QStringLiteral("voltage-source")) ||
                           kind.contains(QStringLiteral("gfm"));
      for (const QVariant &connection :
           component.value(QStringLiteral("connections")).toList())
        if (busIds.contains(connection.toString()) && referenceKind)
          hasVoltageReference = true;
      const QString busId = component.value(QStringLiteral("bus")).toString();
      if (busIds.contains(busId) && referenceKind)
        hasVoltageReference = true;
    }
    if ((mode == QStringLiteral("PF") || mode == QStringLiteral("SP")) &&
        !hasVoltageReference)
      errors
          << (mode == QStringLiteral("PF")
                  ? QStringLiteral(
                        "Power flow needs a voltage reference. Connect a "
                        "voltage source, generator, or grid-forming inverter "
                        "to a bus.")
                  : QStringLiteral(
                        "SP needs a voltage reference. Connect a voltage "
                        "source, generator, or grid-forming inverter to a "
                        "bus."));
    for (const QString &busId : busIds)
      if (!connectedBusIds.contains(busId))
        warnings << QStringLiteral(
                        "Bus '%1' has no connected component or branch.")
                        .arg(busId);
  }
  collectComponents(configuration.value(QStringLiteral("loads")).toList(),
                    QStringLiteral("load"), allComponents, loads, switches);
  collectComponents(configuration.value(QStringLiteral("extraLoads")).toList(),
                    QStringLiteral("load"), allComponents, loads, switches);
  collectComponents(configuration.value(QStringLiteral("switches")).toList(),
                    QStringLiteral("switch"), allComponents, loads, switches);
  const QVariantList nativeComponents =
      configuration.value(QStringLiteral("emt3Components")).toList();
  collectComponents(nativeComponents, {}, allComponents, loads, switches);
  QSet<QString> nativeComponentIds;
  for (const QVariant &entry : nativeComponents) {
    const QVariantMap component = entry.toMap();
    const QString id = component.value(QStringLiteral("id")).toString();
    const QString kind = component.value(QStringLiteral("kind")).toString();
    if (!id.isEmpty()) {
      if (nativeComponentIds.contains(id)) {
        errors << QStringLiteral("Component ID '%1' is duplicated.").arg(id);
        errorComponentIds.insert(id);
      }
      nativeComponentIds.insert(id);
    }
    if (kind == QStringLiteral("vsi-state-space")) {
      setpointStateSpaceInverters.insert(id);
    } else if (kind == QStringLiteral("ssn-gfm")) {
      setpointGfms.insert(id);
      if (dynamic &&
          !isValidGfmModelParameters(
              component.value(QStringLiteral("parameters")).toMap())) {
        errors << invalidGfmControllerMessage(id);
        if (!id.isEmpty())
          errorComponentIds.insert(id);
      }
    }
    if (SimulationEventSupport::supportsConverterPowerSetpoint(kind, mode))
      setpointInverters.insert(id);
    if (SimulationEventSupport::supportsMechanicalPowerSetpoint(kind, mode))
      setpointSynchronousGenerators.insert(id);

    const QVariantMap descriptor = emt3ComponentDescriptor(kind);
    if (id.isEmpty()) {
      errors << QStringLiteral("A library component has no component ID.");
    } else if (kind.isEmpty() || descriptor.isEmpty()) {
      errors << QStringLiteral("Component '%1' has unknown library type '%2'.")
                    .arg(id, kind.isEmpty() ? QStringLiteral("(empty)") : kind);
      errorComponentIds.insert(id);
      continue;
    } else if (mode == QStringLiteral("EMT") &&
               !descriptor.value(QStringLiteral("initiallyRunnable"))
                    .toBool()) {
      errors << QStringLiteral(
                    "Component '%1' (%2) is unavailable in the current EMT "
                    "backend build.")
                    .arg(id,
                         descriptor.value(QStringLiteral("title")).toString());
      errorComponentIds.insert(id);
      continue;
    }

    const int terminalCount =
        component
            .value(QStringLiteral("terminalCount"),
                   descriptor.value(QStringLiteral("terminalCount")))
            .toInt();
    const QVariantList connections =
        component.value(QStringLiteral("connections")).toList();
    if (terminalCount < 1 || connections.size() != terminalCount) {
      errors << QStringLiteral("Component '%1' has %2 connection slots; its "
                               "library type requires %3.")
                    .arg(id)
                    .arg(connections.size())
                    .arg(terminalCount);
      if (!id.isEmpty())
        errorComponentIds.insert(id);
      continue;
    }
    int connectedTerminals = 0;
    for (const QVariant &connection : connections) {
      const QString busId = connection.toString();
      if (busId.isEmpty())
        continue; // An unconnected terminal is explicitly grounded.
      ++connectedTerminals;
      if (!busIds.contains(busId)) {
        errors << QStringLiteral("Component '%1' references missing bus '%2'.")
                      .arg(id, busId);
        if (!id.isEmpty())
          errorComponentIds.insert(id);
      }
    }
    if (connectedTerminals == 0) {
      errors << QStringLiteral("Component '%1' is not connected to a bus; "
                               "connect at least one terminal or bus.")
                    .arg(id);
      if (!id.isEmpty())
        errorComponentIds.insert(id);
    } else if (terminalCount == 2 && connections[0].toString().size() > 0 &&
               connections[0].toString() == connections[1].toString()) {
      errors << QStringLiteral("Component '%1' connects both terminals to "
                               "the same bus.")
                    .arg(id);
      if (!id.isEmpty())
        errorComponentIds.insert(id);
    }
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
  for (const QVariant &entry :
       configuration.value(QStringLiteral("generators")).toList()) {
    const QVariantMap generator = entry.toMap();
    const QString kind = SimulationEventSupport::effectiveGeneratorModelKind(
        generator.value(QStringLiteral("modelKind")).toString());
    const QString id = generator.value(QStringLiteral("id")).toString();
    if (kind == QStringLiteral("ssn-gfm")) {
      setpointGfms.insert(id);
      if (dynamic &&
          !isValidGfmModelParameters(
              generator.value(QStringLiteral("modelParameters")).toMap())) {
        errors << invalidGfmControllerMessage(id);
        if (!id.isEmpty())
          errorComponentIds.insert(id);
      }
    } else if (kind == QStringLiteral("vsi-state-space")) {
      setpointStateSpaceInverters.insert(id);
    }
    if (SimulationEventSupport::supportsMechanicalPowerSetpoint(kind, mode))
      setpointSynchronousGenerators.insert(id);
    if (SimulationEventSupport::supportsConverterPowerSetpoint(kind, mode))
      setpointInverters.insert(id);
  }
  for (const QVariant &entry :
       configuration.value(QStringLiteral("baseComponents")).toList()) {
    const QVariantMap component = entry.toMap();
    QString kind = component.value(QStringLiteral("kind")).toString();
    const QString id = component.value(QStringLiteral("id")).toString();
    // Legacy IEEE9 PV machines are stored as source base-components but the
    // dynamic network adapter instantiates them as synchronous generators.
    if ((kind == QStringLiteral("source") ||
         kind == QStringLiteral("generator")) &&
        component.value(QStringLiteral("busType")).toString() !=
            QStringLiteral("Slack"))
      kind = QStringLiteral("synchronous-generator-ideal");
    if (SimulationEventSupport::supportsMechanicalPowerSetpoint(kind, mode))
      setpointSynchronousGenerators.insert(id);
    if (SimulationEventSupport::supportsConverterPowerSetpoint(kind, mode))
      setpointInverters.insert(id);
  }
  for (const QVariant &entry :
       configuration.value(QStringLiteral("hvdcConverters")).toList()) {
    const QString id = entry.toMap().value(QStringLiteral("id")).toString();
    if (!id.isEmpty() &&
        (mode == QStringLiteral("DP") || mode == QStringLiteral("EMT"))) {
      setpointMmcConverters.insert(id);
      allComponents.insert(id);
    }
  }
  for (const QVariant &entry :
       configuration.value(QStringLiteral("currentSources")).toList()) {
    const QVariantMap source = entry.toMap();
    if (source.value(QStringLiteral("controlled")).toBool())
      setpointCurrentSources.insert(
          source.value(QStringLiteral("id")).toString());
  }
  for (const QVariant &entry :
       configuration.value(QStringLiteral("emt3Components")).toList()) {
    const QVariantMap source = entry.toMap();
    if (source.value(QStringLiteral("kind")).toString() ==
        QStringLiteral("controlled-current-source"))
      setpointCurrentSources.insert(
          source.value(QStringLiteral("id")).toString());
  }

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
        const bool gfmTarget = setpointGfms.contains(target);
        const bool stateSpaceTarget =
            setpointStateSpaceInverters.contains(target);
        const bool currentSourceTarget =
            setpointCurrentSources.contains(target);
        const bool synchronousGeneratorTarget =
            setpointSynchronousGenerators.contains(target);
        const bool mmcTarget = setpointMmcConverters.contains(target);
        const bool dcMode =
            mode == QStringLiteral("EMT-DC") || mode == QStringLiteral("DP-DC");
        const bool dcLoadStep = dcMode && type == QStringLiteral("load-step") &&
                                parameter == QStringLiteral("activePowerW") &&
                                dcPqLoadTargets.contains(target);
        const bool acLoadStep =
            !dcMode && loads.contains(target) &&
            type == QStringLiteral("load-step") &&
            SimulationEventSupport::supportsLoadStep(
                configuredLoadModelKind(configuration, target), mode);
        const bool dcSourceVoltageTarget =
            type == QStringLiteral("setpoint") &&
            (mode == QStringLiteral("EMT-DC") ||
             mode == QStringLiteral("DP-DC")) &&
            parameter == QStringLiteral("voltageV") &&
            (target ==
                 configuration
                     .value(QStringLiteral("sourceId"), QStringLiteral("Slack"))
                     .toString() ||
             std::any_of(
                 nativeComponents.cbegin(), nativeComponents.cend(),
                 [&target](const QVariant &candidate) {
                   const QVariantMap component = candidate.toMap();
                   const QString kind =
                       component.value(QStringLiteral("kind")).toString();
                   return component.value(QStringLiteral("id")).toString() ==
                              target &&
                          (kind == QStringLiteral("voltage-source") ||
                           kind == QStringLiteral("network-injection"));
                 }));
        const bool supportedTarget =
            dcLoadStep || acLoadStep ||
            (type == QStringLiteral("setpoint") &&
             (dcSourceVoltageTarget ||
              (currentSourceTarget &&
               (parameter == QStringLiteral("activePowerW") ||
                parameter == QStringLiteral("reactivePowerVar"))) ||
              (inverterTarget && (mode == QStringLiteral("DP") ||
                                  mode == QStringLiteral("EMT"))) ||
              (stateSpaceTarget && (mode == QStringLiteral("DP") ||
                                    mode == QStringLiteral("EMT"))) ||
              (gfmTarget && (mode == QStringLiteral("DP") ||
                             mode == QStringLiteral("EMT"))) ||
              (mmcTarget && (mode == QStringLiteral("DP") ||
                             mode == QStringLiteral("EMT"))) ||
              (synchronousGeneratorTarget &&
               parameter == QStringLiteral("activePowerW"))));
        if (!supportedTarget) {
          issue = QStringLiteral(
                      "Event target '%1' is not a supported load, converter, "
                      "current source, or synchronous-generator setpoint "
                      "target in this backend.")
                      .arg(target);
        } else if (parameter != QStringLiteral("activePowerW") &&
                   parameter != QStringLiteral("reactivePowerVar") &&
                   !dcSourceVoltageTarget) {
          issue = QStringLiteral("Power event '%1' uses an unsupported "
                                 "setpoint field.")
                      .arg(target);
        } else if (!std::isfinite(value) ||
                   (parameter == QStringLiteral("activePowerW") &&
                    value < 0.0 && !inverterTarget && !gfmTarget &&
                    !stateSpaceTarget && !mmcTarget && !currentSourceTarget) ||
                   (dcSourceVoltageTarget && value <= 0.0)) {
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
