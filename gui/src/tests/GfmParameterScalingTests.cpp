// SPDX-License-Identifier: MPL-2.0

#include "DpsimEmt3GfmSourceGenerator.h"
#include "GfmParameterScaling.h"

#include <QRegularExpression>
#include <QtTest>

class GfmParameterScalingTests final : public QObject {
  Q_OBJECT

private slots:
  void reactiveDroopCutoffUsesRadiansPerSecond() {
    GfmPhysicalParameters physical;

    const GfmControllerParameters defaults =
        scaleGfmControllerParameters({}, physical);
    QVERIFY(std::abs(defaults.reactiveDroopCutoffRadPerSecond -
                     gfmRadiansPerSecondPerHertz *
                         GfmParameterDefaults::reactiveDroopCutoffHz) < 1e-12);

    const QVariantMap configured{
        {QStringLiteral("reactiveDroopCutoffHz"), 2.5}};
    const GfmControllerParameters scaled =
        scaleGfmControllerParameters(configured, physical);
    QVERIFY(std::abs(scaled.reactiveDroopCutoffRadPerSecond -
                     gfmRadiansPerSecondPerHertz * 2.5) < 1e-12);

    const QVariantMap disabled{{QStringLiteral("reactiveDroopCutoffHz"), 0.0}};
    QCOMPARE(scaleGfmControllerParameters(disabled, physical)
                 .reactiveDroopCutoffRadPerSecond,
             0.0);
  }

  void generatedEmtUsesTheSharedScaledCutoff() {
    const QVariantMap parameters{
        {QStringLiteral("reactiveDroopCutoffHz"), 2.5}};
    const QString generated =
        generateGfmEmtSource(QStringLiteral("test_gfm"), QStringLiteral("bus1"),
                             400.0, 50.0, parameters);
    const QRegularExpression expression(
        QStringLiteral("setReactivePowerDroop\\([^,]+,\\s*([^\\)]+)\\);"));
    const QRegularExpressionMatch match = expression.match(generated);
    QVERIFY2(match.hasMatch(), qPrintable(generated));
    bool ok = false;
    const double emittedCutoff = match.captured(1).toDouble(&ok);
    QVERIFY(ok);
    QVERIFY(std::abs(emittedCutoff - gfmRadiansPerSecondPerHertz * 2.5) <
            1e-12);
  }
};

QTEST_APPLESS_MAIN(GfmParameterScalingTests)
#include "GfmParameterScalingTests.moc"
