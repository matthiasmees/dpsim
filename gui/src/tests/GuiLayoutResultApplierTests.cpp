// SPDX-License-Identifier: MPL-2.0

#include "GuiLayoutResultApplier.h"

#include <QtTest/QtTest>

class GuiLayoutResultApplierTests : public QObject {
  Q_OBJECT

private slots:
  void appliesBuiltInDiagramLayout() {
    QVariantMap configuration;
    configuration.insert(
        QStringLiteral("buses"),
        QVariantList{
            QVariantMap{{QStringLiteral("id"), QStringLiteral("b1")}},
            QVariantMap{{QStringLiteral("id"), QStringLiteral("b2")}}});
    configuration.insert(
        QStringLiteral("diagramPositions"),
        QVariantMap{{QStringLiteral("old-component"),
                     QVariantMap{{QStringLiteral("x"), 0.1}}}});

    QVariantMap positions;
    positions.insert(QStringLiteral("bus:b1"),
                     QVariantMap{{QStringLiteral("x"), 0.2},
                                 {QStringLiteral("y"), 0.3},
                                 {QStringLiteral("rotationDeg"), 90},
                                 {QStringLiteral("busbarLength"), 120.0}});
    positions.insert(
        QStringLiteral("bus:b2"),
        QVariantMap{{QStringLiteral("x"), 0.8}, {QStringLiteral("y"), 0.7}});
    positions.insert(QStringLiteral("component:l1"),
                     QVariantMap{{QStringLiteral("x"), 0.5},
                                 {QStringLiteral("y"), 0.4},
                                 {QStringLiteral("rotationDeg"), 90}});
    const QVariantMap rendered{
        {QStringLiteral("positions"), positions},
        {QStringLiteral("routes"), QVariantMap{{QStringLiteral("l1"), 1}}},
        {QStringLiteral("canvasWidth"), 1600.0},
        {QStringLiteral("canvasHeight"), 900.0}};

    GuiLayoutResultApplier::applyDiagram(
        configuration, QStringLiteral("ieee9-pf"), rendered, 800.0, 600.0);

    const QVariantList buses =
        configuration.value(QStringLiteral("buses")).toList();
    QCOMPARE(buses[0].toMap().value(QStringLiteral("x")).toDouble(), 0.2);
    QCOMPARE(buses[0].toMap().value(QStringLiteral("rotationDeg")).toInt(), 90);
    QCOMPARE(buses[0].toMap().value(QStringLiteral("busbarLength")).toDouble(),
             120.0);
    QCOMPARE(buses[1].toMap().value(QStringLiteral("y")).toDouble(), 0.7);
    const QVariantMap diagramPositions =
        configuration.value(QStringLiteral("diagramPositions")).toMap();
    QCOMPARE(diagramPositions.value(QStringLiteral("l1"))
                 .toMap()
                 .value(QStringLiteral("rotationDeg"))
                 .toInt(),
             90);
    QVERIFY(diagramPositions.contains(QStringLiteral("old-component")));
    QCOMPARE(configuration.value(QStringLiteral("diagramRoutes")).toMap(),
             rendered.value(QStringLiteral("routes")).toMap());
    QCOMPARE(
        configuration.value(QStringLiteral("diagramCanvasWidth")).toDouble(),
        1600.0);
    QCOMPARE(
        configuration.value(QStringLiteral("diagramCanvasHeight")).toDouble(),
        900.0);
  }

  void appliesCppTopologyAndConnectionPorts() {
    QVariantMap line{{QStringLiteral("id"), QStringLiteral("line1")},
                     {QStringLiteral("from"), QStringLiteral("b1")},
                     {QStringLiteral("to"), QStringLiteral("b2")}};
    QVariantMap topology{{QStringLiteral("buses"),
                          QVariantList{QVariantMap{
                              {QStringLiteral("id"), QStringLiteral("b1")}}}},
                         {QStringLiteral("components"), QVariantList{line}}};
    QVariantMap configuration{{QStringLiteral("genericTopology"), topology}};

    QVariantMap positions;
    positions.insert(QStringLiteral("bus:b1"),
                     QVariantMap{{QStringLiteral("x"), 0.25},
                                 {QStringLiteral("y"), 0.35},
                                 {QStringLiteral("rotationDeg"), 0}});
    positions.insert(QStringLiteral("component:line1"),
                     QVariantMap{{QStringLiteral("x"), 0.5},
                                 {QStringLiteral("y"), 0.6},
                                 {QStringLiteral("rotationDeg"), 90}});
    QVariantMap connectionPorts;
    connectionPorts.insert(
        QStringLiteral("line1|b1"),
        QVariantMap{{QStringLiteral("busPort"), QStringLiteral("north")},
                    {QStringLiteral("componentPort"), QStringLiteral("left")}});
    connectionPorts.insert(
        QStringLiteral("line1|b2"),
        QVariantMap{
            {QStringLiteral("busPort"), QStringLiteral("south")},
            {QStringLiteral("componentPort"), QStringLiteral("right")}});
    const QVariantMap rendered{
        {QStringLiteral("positions"), positions},
        {QStringLiteral("connectionPorts"), connectionPorts},
        {QStringLiteral("routes"), QVariantMap{{QStringLiteral("line1"), 1}}},
        {QStringLiteral("canvasWidth"), 1280.0},
        {QStringLiteral("canvasHeight"), 720.0}};

    GuiLayoutResultApplier::applyCppTopology(configuration, rendered);

    const QVariantMap appliedTopology =
        configuration.value(QStringLiteral("genericTopology")).toMap();
    const QVariantMap bus =
        appliedTopology.value(QStringLiteral("buses")).toList()[0].toMap();
    QCOMPARE(bus.value(QStringLiteral("x")).toDouble(), 0.25);
    const QVariantMap component =
        appliedTopology.value(QStringLiteral("components")).toList()[0].toMap();
    QCOMPARE(component.value(QStringLiteral("rotationDeg")).toInt(), 90);
    QCOMPARE(component.value(QStringLiteral("fromBusPort")).toString(),
             QStringLiteral("north"));
    QCOMPARE(
        component.value(QStringLiteral("fromComponentPortSide")).toString(),
        QStringLiteral("left"));
    QCOMPARE(component.value(QStringLiteral("toBusPort")).toString(),
             QStringLiteral("south"));
    QCOMPARE(component.value(QStringLiteral("toComponentPortSide")).toString(),
             QStringLiteral("right"));
    QCOMPARE(appliedTopology.value(QStringLiteral("routes")).toMap(),
             rendered.value(QStringLiteral("routes")).toMap());
    QCOMPARE(
        appliedTopology.value(QStringLiteral("routesUseIecPorts")).toBool(),
        false);
    QCOMPARE(appliedTopology.value(QStringLiteral("canvasWidth")).toDouble(),
             1280.0);
    QCOMPARE(appliedTopology.value(QStringLiteral("canvasHeight")).toDouble(),
             720.0);
  }
};

QTEST_GUILESS_MAIN(GuiLayoutResultApplierTests)
#include "GuiLayoutResultApplierTests.moc"
