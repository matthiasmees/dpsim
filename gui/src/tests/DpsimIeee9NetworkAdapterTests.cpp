#include "DpsimIeee9NetworkAdapter.h"

#include <QtTest>

#include <cmath>

class DpsimIeee9NetworkAdapterTests : public QObject {
  Q_OBJECT

private slots:
  void convertsLegacyComponentsAndAddedComponents() {
    const QVariantMap configuration{
        {QStringLiteral("layoutBuses"),
         QVariantList{
             QVariantMap{{QStringLiteral("id"), QStringLiteral("bus1")}},
             QVariantMap{{QStringLiteral("id"), QStringLiteral("bus2")}}}},
        {QStringLiteral("baseComponents"),
         QVariantList{
             QVariantMap{{QStringLiteral("kind"), QStringLiteral("source")},
                         {QStringLiteral("id"), QStringLiteral("source1")},
                         {QStringLiteral("bus"), QStringLiteral("bus1")},
                         {QStringLiteral("busType"), QStringLiteral("Slack")},
                         {QStringLiteral("voltageV"), 230000.0},
                         {QStringLiteral("activePowerKw"), 70.0},
                         {QStringLiteral("reactivePowerKvar"), 20.0},
                         {QStringLiteral("ratedPowerKVA"), 300.0}},
             QVariantMap{{QStringLiteral("kind"), QStringLiteral("source")},
                         {QStringLiteral("id"), QStringLiteral("source2")},
                         {QStringLiteral("bus"), QStringLiteral("bus2")},
                         {QStringLiteral("busType"), QStringLiteral("PV")},
                         {QStringLiteral("voltageV"), 115000.0},
                         {QStringLiteral("activePowerKw"), 20.0},
                         {QStringLiteral("reactivePowerKvar"), 5.0},
                         {QStringLiteral("ratedPowerKVA"), 10.0}},
             QVariantMap{{QStringLiteral("kind"), QStringLiteral("load")},
                         {QStringLiteral("id"), QStringLiteral("load1")},
                         {QStringLiteral("bus"), QStringLiteral("bus2")},
                         {QStringLiteral("activePowerMw"), 3.0},
                         {QStringLiteral("reactivePowerMvar"), 1.0}},
             QVariantMap{{QStringLiteral("kind"), QStringLiteral("line")},
                         {QStringLiteral("id"), QStringLiteral("line1")},
                         {QStringLiteral("from"), QStringLiteral("bus1")},
                         {QStringLiteral("to"), QStringLiteral("bus2")},
                         {QStringLiteral("resistanceOhm"), 2.0},
                         {QStringLiteral("inductanceH"), 0.01},
                         {QStringLiteral("capacitanceF"), 1e-6}},
             QVariantMap{
                 {QStringLiteral("kind"), QStringLiteral("transformer")},
                 {QStringLiteral("id"), QStringLiteral("transformer1")},
                 {QStringLiteral("from"), QStringLiteral("bus1")},
                 {QStringLiteral("to"), QStringLiteral("bus2")},
                 {QStringLiteral("nominalVoltagePrimaryV"), 230000.0},
                 {QStringLiteral("nominalVoltageSecondaryV"), 115000.0},
                 {QStringLiteral("ratioAbs"), 2.0},
                 {QStringLiteral("resistanceOhm"), 0.1},
                 {QStringLiteral("inductanceH"), 0.02}}}},
        {QStringLiteral("extraBuses"),
         QVariantList{
             QVariantMap{{QStringLiteral("id"), QStringLiteral("bus9")},
                         {QStringLiteral("baseVoltageKv"), 33.0}}}},
        {QStringLiteral("extraLines"),
         QVariantList{
             QVariantMap{{QStringLiteral("id"), QStringLiteral("line2")}}}},
        {QStringLiteral("extraLoads"),
         QVariantList{
             QVariantMap{{QStringLiteral("id"), QStringLiteral("load2")},
                         {QStringLiteral("activePowerMw"), 2.0},
                         {QStringLiteral("reactivePowerMvar"), 0.5}}}}};

    const QVariantMap input =
        DpsimIeee9NetworkAdapter::dynamicNetworkInput(configuration);
    const QVariantList buses = input.value(QStringLiteral("buses")).toList();
    const QVariantList lines = input.value(QStringLiteral("lines")).toList();
    const QVariantList transformers =
        input.value(QStringLiteral("transformers")).toList();
    const QVariantList loads = input.value(QStringLiteral("loads")).toList();
    const QVariantList generators =
        input.value(QStringLiteral("generators")).toList();

    QCOMPARE(buses.size(), 3);
    QCOMPARE(
        buses.at(0).toMap().value(QStringLiteral("nominalVoltageV")).toDouble(),
        230000.0);
    QCOMPARE(
        buses.at(1).toMap().value(QStringLiteral("nominalVoltageV")).toDouble(),
        115000.0);
    QCOMPARE(
        buses.at(2).toMap().value(QStringLiteral("nominalVoltageV")).toDouble(),
        33000.0);
    QCOMPARE(lines.size(), 2);
    QCOMPARE(
        lines.at(1).toMap().value(QStringLiteral("capacitanceF")).toDouble(),
        1e-6);
    QCOMPARE(transformers.size(), 1);
    QCOMPARE(transformers.first()
                 .toMap()
                 .value(QStringLiteral("ratedPowerVA"))
                 .toDouble(),
             100e6);
    QCOMPARE(loads.size(), 2);
    QCOMPARE(
        loads.first().toMap().value(QStringLiteral("activePowerKw")).toDouble(),
        3000.0);
    QCOMPARE(
        loads.last().toMap().value(QStringLiteral("activePowerKw")).toDouble(),
        2000.0);
    QCOMPARE(generators.size(), 2);
    QCOMPARE(generators.first()
                 .toMap()
                 .value(QStringLiteral("ratedPowerVA"))
                 .toDouble(),
             300000.0);
    QCOMPARE(generators.last()
                 .toMap()
                 .value(QStringLiteral("ratedPowerVA"))
                 .toDouble(),
             std::hypot(20.0 * 1000.0, 5.0 * 1000.0) * 1.01);
    QCOMPARE(input.value(QStringLiteral("sourceBus")).toString(),
             QStringLiteral("bus1"));
    QCOMPARE(input.value(QStringLiteral("sourceId")).toString(),
             QStringLiteral("source1"));
    QCOMPARE(input.value(QStringLiteral("sourceKind")).toString(),
             QStringLiteral("synchronous-generator-ideal"));
    QCOMPARE(input.value(QStringLiteral("sourceVoltageKv")).toDouble(), 230.0);
    QCOMPARE(input.value(QStringLiteral("plotLine")).toString(),
             QStringLiteral("baseLine54"));
    QCOMPARE(input.value(QStringLiteral("frequencyHz")).toDouble(), 60.0);
  }
};

QTEST_GUILESS_MAIN(DpsimIeee9NetworkAdapterTests)
#include "DpsimIeee9NetworkAdapterTests.moc"
