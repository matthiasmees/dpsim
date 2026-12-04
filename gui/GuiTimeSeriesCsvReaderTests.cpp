// SPDX-License-Identifier: MPL-2.0

#include "GuiTimeSeriesCsvReader.h"

#include <QFile>
#include <QTemporaryDir>
#include <QtTest/QTest>

class GuiTimeSeriesCsvReaderTests final : public QObject {
  Q_OBJECT

private slots:
  void readsAndClassifiesCsvSeries() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("run.csv"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Text));
    file.write("time,v_bus1_0,v_bus1_1,v_bus1_2,i_bus1_0,p_load\n"
               "0,230,230,230,2,100\n"
               "0.01,230,230,230,3,110\n"
               "0.02,230,230,230,4,120\n");
    file.close();

    const GuiTimeSeriesCsvSamples result =
        GuiTimeSeriesCsvReader::read(directory.path());
    QCOMPARE(result.rawSampleCount, qsizetype(3));
    QCOMPARE(result.sampleCount, qsizetype(3));
    QCOMPARE(result.times.size(), 3);
    QCOMPARE(result.rawDataSources.size(), 1);
    QCOMPARE(
        result.rawDataSources.first().toMap().value(QStringLiteral("path")),
        path);
    QCOMPARE(result.series.size(), 5);

    const QVariantMap voltage = result.series[0].toMap();
    QCOMPARE(voltage.value(QStringLiteral("name")).toString(),
             QStringLiteral("v_bus1_0"));
    QCOMPARE(voltage.value(QStringLiteral("unit")).toString(),
             QStringLiteral("V"));
    const QVariantMap current = result.series[3].toMap();
    QCOMPARE(current.value(QStringLiteral("unit")).toString(),
             QStringLiteral("A"));
    const QVariantMap power = result.series[4].toMap();
    QCOMPARE(power.value(QStringLiteral("unit")).toString(),
             QStringLiteral("W"));

    const QVariantMap configuration{
        {QStringLiteral("frequencyHz"), 50.0},
        {QStringLiteral("buses"),
         QVariantList{
             QVariantMap{{QStringLiteral("id"), QStringLiteral("bus1")},
                         {QStringLiteral("name"), QStringLiteral("Bus 1")},
                         {QStringLiteral("nominalVoltageV"), 400.0}}}}};
    const GuiTimeSeriesCsvSamples withRms =
        GuiTimeSeriesCsvReader::read(directory.path(), configuration);
    QCOMPARE(withRms.series.size(), 6);
    const QVariantMap rms = withRms.series.last().toMap();
    QCOMPARE(rms.value(QStringLiteral("name")).toString(),
             QStringLiteral("Voltage RMS · pu · Bus 1"));
    const QVariantList rmsValues = rms.value(QStringLiteral("values")).toList();
    QCOMPARE(rmsValues.size(), 2);
    QVERIFY(qAbs(rmsValues.first().toDouble() - 230.0 / (400.0 / qSqrt(3.0))) <
            1e-6);
  }

  void decimationKeepsEndpointsAndExtrema() {
    const QVector<double> times{0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
    const QVector<double> values{0, 5, -4, 3, 1, 8, 2, 7, -2, 0};
    const QVariantMap result =
        GuiTimeSeriesCsvReader::decimate(times, values, 4);
    const QVariantList sampledTimes =
        result.value(QStringLiteral("times")).toList();
    const QVariantList sampledValues =
        result.value(QStringLiteral("values")).toList();
    QCOMPARE(result.value(QStringLiteral("rawSampleCount")).toLongLong(),
             qlonglong(10));
    QCOMPARE(sampledTimes.size(), 4);
    QCOMPARE(sampledTimes.first().toInt(), 0);
    QCOMPARE(sampledTimes.last().toInt(), 9);
    QVERIFY(sampledValues.contains(-4.0));
    QVERIFY(sampledValues.contains(8.0));
  }
};

QTEST_APPLESS_MAIN(GuiTimeSeriesCsvReaderTests)
#include "GuiTimeSeriesCsvReaderTests.moc"
