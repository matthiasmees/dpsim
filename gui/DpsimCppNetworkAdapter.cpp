#include "DpsimCppNetworkAdapter.h"

#include <QHash>
#include <QVariantList>

namespace DpsimCppNetworkAdapter {

QVariantMap canvasConfigurationForNetwork(const QVariantMap &network) {
  QVariantMap canvas;
  QVariantList buses = network.value(QStringLiteral("buses")).toList();
  if (buses.isEmpty())
    buses = network.value(QStringLiteral("layoutBuses")).toList();
  if (buses.isEmpty())
    return {};
  canvas.insert(QStringLiteral("buses"), buses);
  canvas.insert(QStringLiteral("frequencyHz"),
                network.value(QStringLiteral("frequencyHz"), 50.0));
  canvas.insert(QStringLiteral("timeStepSeconds"),
                network.value(QStringLiteral("timeStepSeconds"), 50e-6));
  canvas.insert(QStringLiteral("simulationTimeSeconds"),
                network.value(QStringLiteral("simulationTimeSeconds"), 1.0));
  double nominalVoltage = 400.0;
  if (!buses.isEmpty())
    nominalVoltage =
        buses.first()
            .toMap()
            .value(QStringLiteral("nominalVoltageV"), nominalVoltage)
            .toDouble();
  canvas.insert(QStringLiteral("nominalVoltageV"), nominalVoltage);

  QString sourceBus = network.value(QStringLiteral("sourceBus")).toString();
  double sourceVoltage =
      network.value(QStringLiteral("sourceVoltageKv"), nominalVoltage / 1000.0)
          .toDouble() *
      1000.0;
  const QVariantList baseComponents =
      network.value(QStringLiteral("baseComponents")).toList();
  if (sourceBus.isEmpty()) {
    for (const QVariant &value : baseComponents) {
      const QVariantMap component = value.toMap();
      if (component.value(QStringLiteral("kind")).toString() !=
              QStringLiteral("source") ||
          component.value(QStringLiteral("busType")).toString() !=
              QStringLiteral("Slack"))
        continue;
      sourceBus = component.value(QStringLiteral("bus")).toString();
      sourceVoltage =
          component.value(QStringLiteral("voltageV"), sourceVoltage).toDouble();
      break;
    }
  }
  if (!sourceBus.isEmpty()) {
    for (const QVariant &value : buses) {
      const QVariantMap bus = value.toMap();
      if (bus.value(QStringLiteral("id")).toString() != sourceBus)
        continue;
      // The C++ generator uses the VD voltage to establish bus voltage bases.
      // CIM carries the solved slack magnitude separately, so export the
      // nominal base here and retain the operating point in the imported CIM
      // data rather than creating inconsistent transformer bases.
      sourceVoltage =
          bus.value(QStringLiteral("nominalVoltageV"), sourceVoltage)
              .toDouble();
      break;
    }
  }

  QVariantList components;
  const auto appendComponent = [&components](const QString &id,
                                             const QString &kind,
                                             const QVariantList &connections,
                                             const QVariantMap &parameters) {
    if (id.isEmpty())
      return;
    components.push_back(
        QVariantMap{{QStringLiteral("id"), id},
                    {QStringLiteral("kind"), kind},
                    {QStringLiteral("terminalCount"), connections.size()},
                    {QStringLiteral("connections"), connections},
                    {QStringLiteral("parameters"), parameters}});
  };
  if (!sourceBus.isEmpty()) {
    appendComponent(
        QStringLiteral("grid_reference"), QStringLiteral("network-injection"),
        QVariantList{sourceBus}, {{QStringLiteral("voltageV"), sourceVoltage}});
  }

  QHash<QString, double> busVoltageById;
  for (const QVariant &value : buses) {
    const QVariantMap bus = value.toMap();
    busVoltageById.insert(
        bus.value(QStringLiteral("id")).toString(),
        bus.value(QStringLiteral("nominalVoltageV"), nominalVoltage)
            .toDouble());
  }
  const auto branchComponents = [&appendComponent,
                                 &busVoltageById](const QVariantList &branches,
                                                  const QString &kind) {
    for (const QVariant &value : branches) {
      const QVariantMap branch = value.toMap();
      QVariantMap parameters;
      for (const QString &key :
           {QStringLiteral("resistanceOhm"), QStringLiteral("inductanceH"),
            QStringLiteral("capacitanceF"),
            QStringLiteral("nominalVoltagePrimaryV"),
            QStringLiteral("nominalVoltageSecondaryV"),
            QStringLiteral("ratedPowerVA"), QStringLiteral("ratioAbs"),
            QStringLiteral("phaseShiftRad"), QStringLiteral("noLoadCurrentPu"),
            QStringLiteral("noLoadLossPu")})
        if (branch.contains(key))
          parameters.insert(key, branch.value(key));
      if (kind == QStringLiteral("transformer")) {
        const QString fromBus = branch.value(QStringLiteral("from")).toString();
        const QString toBus = branch.value(QStringLiteral("to")).toString();
        const double primary = busVoltageById.value(
            fromBus, branch.value(QStringLiteral("nominalVoltagePrimaryV"), 0.0)
                         .toDouble());
        const double secondary = busVoltageById.value(
            toBus,
            branch.value(QStringLiteral("nominalVoltageSecondaryV"), primary)
                .toDouble());
        if (primary > 0.0 && secondary > 0.0) {
          parameters.insert(QStringLiteral("nominalVoltagePrimaryV"), primary);
          parameters.insert(QStringLiteral("nominalVoltageSecondaryV"),
                            secondary);
          parameters.insert(QStringLiteral("ratioAbs"), primary / secondary);
        }
      }
      appendComponent(branch.value(QStringLiteral("id")).toString(), kind,
                      QVariantList{branch.value(QStringLiteral("from")),
                                   branch.value(QStringLiteral("to"))},
                      parameters);
    }
  };
  branchComponents(network.value(QStringLiteral("lines")).toList(),
                   QStringLiteral("pi-line"));
  branchComponents(network.value(QStringLiteral("transformers")).toList(),
                   QStringLiteral("transformer"));

  QVariantList loads = network.value(QStringLiteral("loads")).toList();
  for (const QVariant &value : baseComponents) {
    const QVariantMap component = value.toMap();
    if (component.value(QStringLiteral("kind")).toString() ==
            QStringLiteral("load") &&
        !component.value(QStringLiteral("bus")).toString().isEmpty())
      loads.push_back(component);
  }
  for (const QVariant &value : loads) {
    const QVariantMap load = value.toMap();
    const double activePowerW =
        load.value(QStringLiteral("activePowerW"),
                   load.value(QStringLiteral("activePowerKw"),
                              load.value(QStringLiteral("activePowerMw"), 0.0)
                                      .toDouble() *
                                  1000.0))
            .toDouble() *
        (load.contains(QStringLiteral("activePowerW")) ? 1.0 : 1000.0);
    const double reactivePowerVar =
        load.value(
                QStringLiteral("reactivePowerVar"),
                load.value(QStringLiteral("reactivePowerKvar"),
                           load.value(QStringLiteral("reactivePowerMvar"), 0.0)
                                   .toDouble() *
                               1000.0))
            .toDouble() *
        (load.contains(QStringLiteral("reactivePowerVar")) ? 1.0 : 1000.0);
    appendComponent(load.value(QStringLiteral("id")).toString(),
                    QStringLiteral("pq-load"),
                    QVariantList{load.value(QStringLiteral("bus"))},
                    {{QStringLiteral("activePowerW"), activePowerW},
                     {QStringLiteral("reactivePowerVar"), reactivePowerVar}});
  }

  QVariantList generators =
      network.value(QStringLiteral("generators")).toList();
  for (const QVariant &value : baseComponents) {
    const QVariantMap component = value.toMap();
    if (component.value(QStringLiteral("kind")).toString() ==
            QStringLiteral("source") &&
        component.value(QStringLiteral("busType")).toString() !=
            QStringLiteral("Slack"))
      generators.push_back(component);
  }
  for (const QVariant &value : generators) {
    const QVariantMap generator = value.toMap();
    const double ratedPowerVA =
        generator
            .value(QStringLiteral("ratedPowerVA"),
                   generator.value(QStringLiteral("ratedPowerKVA"), 100000.0)
                           .toDouble() *
                       1000.0)
            .toDouble();
    const double activePowerW =
        generator
            .value(QStringLiteral("activePowerW"),
                   generator.value(QStringLiteral("activePowerKw"), 0.0)
                           .toDouble() *
                       1000.0)
            .toDouble();
    const double reactivePowerVar =
        generator
            .value(QStringLiteral("reactivePowerVar"),
                   generator.value(QStringLiteral("reactivePowerKvar"), 0.0)
                           .toDouble() *
                       1000.0)
            .toDouble();
    QVariantMap parameters{
        {QStringLiteral("ratedApparentPowerVA"), ratedPowerVA},
        {QStringLiteral("activePowerW"), activePowerW},
        {QStringLiteral("reactivePowerVar"), reactivePowerVar},
        {QStringLiteral("voltageV"),
         generator.value(QStringLiteral("voltageV"), nominalVoltage)},
        {QStringLiteral("powerFlowRole"), QStringLiteral("PV")}};
    appendComponent(generator.value(QStringLiteral("id")).toString(),
                    QStringLiteral("synchronous-generator-ideal"),
                    QVariantList{generator.value(QStringLiteral("bus"))},
                    parameters);
  }

  for (const QVariant &value :
       network.value(QStringLiteral("shunts")).toList()) {
    const QVariantMap shunt = value.toMap();
    appendComponent(shunt.value(QStringLiteral("id")).toString(),
                    QStringLiteral("shunt"),
                    QVariantList{shunt.value(QStringLiteral("bus"))},
                    {{QStringLiteral("conductanceS"),
                      shunt.value(QStringLiteral("conductanceS"), 0.0)},
                     {QStringLiteral("susceptanceS"),
                      shunt.value(QStringLiteral("susceptanceS"), 0.0)}});
  }
  if (components.isEmpty() || sourceBus.isEmpty())
    return {};
  canvas.insert(QStringLiteral("emt3Components"), components);
  canvas.insert(QStringLiteral("events"),
                network.value(QStringLiteral("events")));
  return canvas;
}

} // namespace DpsimCppNetworkAdapter
