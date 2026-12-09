// SPDX-License-Identifier: MPL-2.0

#include "GflParameterScaling.h"

#include <QtTest>

class GflParameterScalingTests final : public QObject {
  Q_OBJECT

private slots:
  void referenceBasePreservesExistingDefaults() {
    const GflParameters gfl =
        scaleGflParameters({}, GflParameterDefaults::referenceVoltageV,
                           GflParameterDefaults::referencePowerVA,
                           GflParameterDefaults::referenceFrequencyHz);
    QCOMPARE(gfl.filterInductanceH, GflParameterDefaults::filterInductanceH);
    QCOMPARE(gfl.filterCapacitanceF, GflParameterDefaults::filterCapacitanceF);
    QCOMPARE(gfl.filterResistanceOhm,
             GflParameterDefaults::filterResistanceOhm);
    QCOMPARE(gfl.couplingResistanceOhm,
             GflParameterDefaults::couplingResistanceOhm);
    QCOMPARE(gfl.pllKp, GflParameterDefaults::pllKp);
    QCOMPARE(gfl.pllKi, GflParameterDefaults::pllKi);
    QCOMPARE(gfl.powerKp, GflParameterDefaults::powerKp);
    QCOMPARE(gfl.powerKi, GflParameterDefaults::powerKi);
    QCOMPARE(gfl.currentKp, GflParameterDefaults::currentKp);
    QCOMPARE(gfl.currentKi, GflParameterDefaults::currentKi);
  }

  void baseScalingPreservesNormalizedFilterAndControllerDesign() {
    constexpr double voltage = 125000.0;
    constexpr double power = 250000000.0;
    constexpr double impedanceScale =
        (voltage / 400.0) * (voltage / 400.0) * (100000.0 / power);
    const GflParameters gfl = scaleGflParameters({}, voltage, power, 50.0);
    QCOMPARE(gfl.filterInductanceH,
             GflParameterDefaults::filterInductanceH * impedanceScale);
    QCOMPARE(gfl.filterCapacitanceF,
             GflParameterDefaults::filterCapacitanceF / impedanceScale);
    QCOMPARE(gfl.filterResistanceOhm,
             GflParameterDefaults::filterResistanceOhm * impedanceScale);
    QCOMPARE(gfl.pllKp, GflParameterDefaults::pllKp * 400.0 / voltage);
    QCOMPARE(gfl.powerKi, GflParameterDefaults::powerKi * 400.0 / voltage);
    QCOMPARE(gfl.currentKi, GflParameterDefaults::currentKi * impedanceScale);
  }

  void explicitParametersTakePrecedenceOverDefaults() {
    const QVariantMap configured{{QStringLiteral("filterInductanceH"), 4e-3},
                                 {QStringLiteral("pllKp"), 0.25},
                                 {QStringLiteral("powerFilterCutoffHz"), 35.0}};
    const GflParameters gfl =
        scaleGflParameters(configured, 125000.0, 250000000.0, 50.0);
    QCOMPARE(gfl.filterInductanceH, 4e-3);
    QCOMPARE(gfl.pllKp, 0.25);
    QCOMPARE(gfl.powerFilterCutoffHz, 35.0);
  }
};

QTEST_APPLESS_MAIN(GflParameterScalingTests)
#include "GflParameterScalingTests.moc"
