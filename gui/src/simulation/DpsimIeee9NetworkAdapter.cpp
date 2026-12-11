#include "DpsimIeee9NetworkAdapter.h"

#include <QVariantList>

#include <algorithm>
#include <cmath>

QVariantMap DpsimIeee9NetworkAdapter::dynamicNetworkInput(
    const QVariantMap &configuration) {
  QVariantMap networkInput = configuration;
  QVariantList buses =
      configuration.value(QStringLiteral("layoutBuses")).toList();
  const QVariantList base =
      configuration.value(QStringLiteral("baseComponents")).toList();
  QVariantMap nominalVoltages;
  QVariantList lines, transformers, loads, generators;
  QString sourceBus;
  double sourceVoltage = 0.0;

  for (const QVariant &value : base) {
    const QVariantMap component = value.toMap();
    const QString kind = component.value(QStringLiteral("kind")).toString();
    const QString id = component.value(QStringLiteral("id")).toString();
    if (kind == QStringLiteral("source")) {
      const QString bus = component.value(QStringLiteral("bus")).toString();
      const double voltage =
          component.value(QStringLiteral("voltageV")).toDouble();
      nominalVoltages.insert(bus, voltage);
      if (component.value(QStringLiteral("busType")).toString() ==
          QStringLiteral("Slack")) {
        sourceBus = bus;
        sourceVoltage = voltage;
      } else {
        const double activePowerW =
            component.value(QStringLiteral("activePowerKw")).toDouble() *
            1000.0;
        const double reactivePowerVar =
            component.value(QStringLiteral("reactivePowerKvar")).toDouble() *
            1000.0;
        const double ratedPowerVA = std::max(
            component.value(QStringLiteral("ratedPowerKVA")).toDouble() *
                1000.0,
            std::hypot(activePowerW, reactivePowerVar) * 1.01);
        generators.push_back(
            QVariantMap{{QStringLiteral("id"), id},
                        {QStringLiteral("bus"), bus},
                        {QStringLiteral("ratedPowerVA"), ratedPowerVA},
                        {QStringLiteral("activePowerW"), activePowerW},
                        {QStringLiteral("reactivePowerVar"), reactivePowerVar},
                        {QStringLiteral("voltageV"), voltage}});
      }
    } else if (kind == QStringLiteral("load")) {
      loads.push_back(QVariantMap{
          {QStringLiteral("id"), id},
          {QStringLiteral("bus"), component.value(QStringLiteral("bus"))},
          {QStringLiteral("activePowerKw"),
           component.value(QStringLiteral("activePowerMw")).toDouble() *
               1000.0},
          {QStringLiteral("reactivePowerKvar"),
           component.value(QStringLiteral("reactivePowerMvar")).toDouble() *
               1000.0}});
    } else if (kind == QStringLiteral("line")) {
      lines.push_back(QVariantMap{
          {QStringLiteral("id"), id},
          {QStringLiteral("from"), component.value(QStringLiteral("from"))},
          {QStringLiteral("to"), component.value(QStringLiteral("to"))},
          {QStringLiteral("resistanceOhm"),
           component.value(QStringLiteral("resistanceOhm"))},
          {QStringLiteral("inductanceH"),
           component.value(QStringLiteral("inductanceH"))},
          {QStringLiteral("capacitanceF"),
           component.value(QStringLiteral("capacitanceF"))}});
    } else if (kind == QStringLiteral("transformer")) {
      transformers.push_back(QVariantMap{
          {QStringLiteral("id"), id},
          {QStringLiteral("from"), component.value(QStringLiteral("from"))},
          {QStringLiteral("to"), component.value(QStringLiteral("to"))},
          {QStringLiteral("nominalVoltagePrimaryV"),
           component.value(QStringLiteral("nominalVoltagePrimaryV"))},
          {QStringLiteral("nominalVoltageSecondaryV"),
           component.value(QStringLiteral("nominalVoltageSecondaryV"))},
          {QStringLiteral("ratedPowerVA"), 100e6},
          {QStringLiteral("ratioAbs"),
           component.value(QStringLiteral("ratioAbs"))},
          {QStringLiteral("resistanceOhm"),
           component.value(QStringLiteral("resistanceOhm"))},
          {QStringLiteral("inductanceH"),
           component.value(QStringLiteral("inductanceH"))}});
      nominalVoltages.insert(
          component.value(QStringLiteral("from")).toString(),
          component.value(QStringLiteral("nominalVoltagePrimaryV")));
      nominalVoltages.insert(
          component.value(QStringLiteral("to")).toString(),
          component.value(QStringLiteral("nominalVoltageSecondaryV")));
    }
  }

  for (QVariant &value : buses) {
    QVariantMap bus = value.toMap();
    bus.insert(QStringLiteral("nominalVoltageV"),
               nominalVoltages.value(bus.value(QStringLiteral("id")).toString(),
                                     230000.0));
    value = bus;
  }
  for (const QVariant &value :
       configuration.value(QStringLiteral("extraBuses")).toList()) {
    const QVariantMap bus = value.toMap();
    const QString id = bus.value(QStringLiteral("id")).toString();
    buses.push_back(QVariantMap{
        {QStringLiteral("id"), id},
        {QStringLiteral("name"), QStringLiteral("Bus %1").arg(id.mid(3))},
        {QStringLiteral("nominalVoltageV"),
         bus.value(QStringLiteral("baseVoltageKv"), 230.0).toDouble() * 1000.0},
        {QStringLiteral("x"), 0.5},
        {QStringLiteral("y"), 0.5}});
  }
  for (const QVariant &value :
       configuration.value(QStringLiteral("extraLines")).toList()) {
    QVariantMap line = value.toMap();
    line.insert(QStringLiteral("capacitanceF"),
                line.value(QStringLiteral("capacitanceF"), 1e-6));
    lines.push_back(line);
  }
  for (const QVariant &value :
       configuration.value(QStringLiteral("extraTransformers")).toList())
    transformers.push_back(value);
  for (const QVariant &value :
       configuration.value(QStringLiteral("extraLoads")).toList()) {
    QVariantMap load = value.toMap();
    load.insert(QStringLiteral("activePowerKw"),
                load.value(QStringLiteral("activePowerMw"), 10.0).toDouble() *
                    1000.0);
    load.insert(
        QStringLiteral("reactivePowerKvar"),
        load.value(QStringLiteral("reactivePowerMvar"), 5.0).toDouble() *
            1000.0);
    loads.push_back(load);
  }

  networkInput.insert(QStringLiteral("buses"), buses);
  networkInput.insert(QStringLiteral("lines"), lines);
  networkInput.insert(QStringLiteral("transformers"), transformers);
  networkInput.insert(QStringLiteral("loads"), loads);
  networkInput.insert(QStringLiteral("generators"), generators);
  networkInput.insert(QStringLiteral("sourceBus"), sourceBus);
  networkInput.insert(QStringLiteral("sourceVoltageKv"),
                      sourceVoltage / 1000.0);
  networkInput.insert(QStringLiteral("plotLine"), QStringLiteral("baseLine54"));
  networkInput.insert(QStringLiteral("frequencyHz"), 60.0);
  return networkInput;
}
