// SPDX-License-Identifier: MPL-2.0

#include "GuiTimeSeriesCsvReader.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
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

  void largeCsvStreamingMatchesBatchDecimation() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    constexpr qsizetype count = 20037;
    QVector<double> times;
    QVector<double> signal;
    QVector<double> magnitude;
    times.reserve(count);
    signal.reserve(count);
    magnitude.reserve(count);
    QByteArray csv("time,signal,phasor.re,phasor.im\n");
    for (qsizetype i = 0; i < count; ++i) {
      const double time = i * 0.01;
      double value = std::sin(i * 0.071) * 3.0;
      if (i == 1234)
        value = -500.0;
      else if (i == 18001)
        value = 750.0;
      const double real = std::sin(i * 0.013) * 4.0;
      const double imaginary = std::cos(i * 0.017) * 5.0;
      const QByteArray timeText = QByteArray::number(time, 'g', 16);
      const QByteArray valueText = QByteArray::number(value, 'g', 16);
      const QByteArray realText = QByteArray::number(real, 'g', 16);
      const QByteArray imaginaryText = QByteArray::number(imaginary, 'g', 16);
      const double parsedTime = timeText.toDouble();
      const double parsedValue = valueText.toDouble();
      const double parsedReal = realText.toDouble();
      const double parsedImaginary = imaginaryText.toDouble();
      times.push_back(parsedTime);
      signal.push_back(parsedValue);
      magnitude.push_back(std::hypot(parsedReal, parsedImaginary));
      csv += timeText + ',' + valueText + ',' + realText + ',' + imaginaryText +
             '\n';
    }
    QFile file(directory.filePath(QStringLiteral("large.csv")));
    QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Text));
    QCOMPARE(file.write(csv), qint64(csv.size()));
    file.close();

    const GuiTimeSeriesCsvSamples result =
        GuiTimeSeriesCsvReader::read(directory.path());
    QCOMPARE(result.rawSampleCount, count);
    QCOMPARE(result.rawDataSources.size(), 1);
    QCOMPARE(result.rawDataSources.first()
                 .toMap()
                 .value(QStringLiteral("sampleCount"))
                 .toLongLong(),
             qlonglong(count));
    const QVariantMap expectedTimes =
        GuiTimeSeriesCsvReader::decimate(times, times);
    QCOMPARE(result.times, expectedTimes.value(QStringLiteral("times")));

    QCOMPARE(result.series.size(), 2);
    const QVariantMap sampledSignal = result.series[0].toMap();
    const QVariantMap expectedSignal =
        GuiTimeSeriesCsvReader::decimate(times, signal);
    QCOMPARE(sampledSignal.value(QStringLiteral("values")),
             expectedSignal.value(QStringLiteral("values")));
    QCOMPARE(sampledSignal.value(QStringLiteral("times")),
             expectedSignal.value(QStringLiteral("times")));
    const QVariantMap sampledMagnitude = result.series[1].toMap();
    const QVariantMap expectedMagnitude =
        GuiTimeSeriesCsvReader::decimate(times, magnitude);
    QCOMPARE(sampledMagnitude.value(QStringLiteral("name")).toString(),
             QStringLiteral("phasor magnitude"));
    QCOMPARE(sampledMagnitude.value(QStringLiteral("values")),
             expectedMagnitude.value(QStringLiteral("values")));
    QCOMPARE(sampledMagnitude.value(QStringLiteral("times")),
             expectedMagnitude.value(QStringLiteral("times")));
  }

  void manySignalsShareAggregateDisplayPointBudget() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    constexpr int signalCount = 160;
    constexpr int sampleCount = 10001;
    const auto writeCsv = [&directory](const QString &fileName,
                                       bool includeNarrowPeak) {
      QFile file(directory.filePath(fileName));
      if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
        return false;

      QByteArray header("time");
      for (int signal = 0; signal < signalCount; ++signal)
        header += ",signal_" + QByteArray::number(signal);
      header += '\n';
      if (file.write(header) != header.size())
        return false;

      for (int sample = 0; sample < sampleCount; ++sample) {
        QByteArray row = QByteArray::number(sample * 0.01, 'g', 16);
        for (int signal = 0; signal < signalCount; ++signal) {
          const double value =
              includeNarrowPeak && signal == 0 && sample == 5555 ? -1000.0
                                                                 : 0.0;
          row += ',' + QByteArray::number(value, 'g', 8);
        }
        row += '\n';
        if (file.write(row) != row.size())
          return false;
      }
      return true;
    };
    QVERIFY(writeCsv(QStringLiteral("a-many-signals.csv"), true));
    QVERIFY(writeCsv(QStringLiteral("b-many-signals.csv"), false));

    const GuiTimeSeriesCsvSamples result =
        GuiTimeSeriesCsvReader::read(directory.path());
    QCOMPARE(result.rawSampleCount, qsizetype(sampleCount));
    QCOMPARE(result.series.size(), signalCount * 2);
    QCOMPARE(result.rawDataSources.size(), 2);
    QVERIFY(result.times.size() <= 3750);
    for (const QVariant &entry : result.series) {
      const QVariantMap series = entry.toMap();
      const QVariantList times = series.value(QStringLiteral("times")).toList();
      const QVariantList values =
          series.value(QStringLiteral("values")).toList();
      QVERIFY(times.size() <= 3750);
      QCOMPARE(times.size(), values.size());
    }

    const QVariantMap firstSignal = result.series.first().toMap();
    QVERIFY(
        firstSignal.value(QStringLiteral("values")).toList().contains(-1000.0));
    QCOMPARE(result.rawDataSources.size(), 2);
    QCOMPARE(result.rawDataSources.first()
                 .toMap()
                 .value(QStringLiteral("sampleCount"))
                 .toLongLong(),
             qlonglong(sampleCount));
  }

  void sharesUnitsForDeviceStateAndPowerSignals() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QFile file(directory.filePath(QStringLiteral("states.csv")));
    QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Text));
    file.write("time,frequency_machine,mechanical_speed_motor,"
               "rotor_speed_pu_motor,slip_motor,active_power_motor,"
               "reactive_power_motor\n"
               "0,50,157.08,1.0,0.02,5000,1000\n"
               "0.01,50,157.08,1.0,0.02,5000,1000\n");
    file.close();

    const GuiTimeSeriesCsvSamples result =
        GuiTimeSeriesCsvReader::read(directory.path());
    const auto unitFor = [&result](const QString &name) {
      for (const QVariant &entry : result.series) {
        const QVariantMap signal = entry.toMap();
        if (signal.value(QStringLiteral("name")).toString() == name)
          return signal.value(QStringLiteral("unit")).toString();
      }
      return QString{};
    };
    QCOMPARE(unitFor(QStringLiteral("frequency_machine")),
             QStringLiteral("Hz"));
    QCOMPARE(unitFor(QStringLiteral("mechanical_speed_motor")),
             QStringLiteral("rad/s"));
    QCOMPARE(unitFor(QStringLiteral("rotor_speed_pu_motor")),
             QStringLiteral("pu"));
    QCOMPARE(unitFor(QStringLiteral("slip_motor")), QStringLiteral("pu"));
    QCOMPARE(unitFor(QStringLiteral("active_power_motor")),
             QStringLiteral("W"));
    QCOMPARE(unitFor(QStringLiteral("reactive_power_motor")),
             QStringLiteral("var"));
  }

  void discoversCsvFilesDeterministicallyAcrossCaseVariants() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QVERIFY(QDir().mkpath(directory.filePath(QStringLiteral("a"))));
    QVERIFY(QDir().mkpath(directory.filePath(QStringLiteral("b"))));
    const auto writeCsv = [&directory](const QString &relativePath) {
      QFile file(directory.filePath(relativePath));
      if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
        return false;
      file.write("time,shared_signal\n0,1\n0.01,2\n");
      return true;
    };
    QVERIFY(writeCsv(QStringLiteral("b/second.csv")));
    QVERIFY(writeCsv(QStringLiteral("a/first.CSV")));

    const GuiTimeSeriesCsvSamples result =
        GuiTimeSeriesCsvReader::read(directory.path());
    QCOMPARE(result.rawDataSources.size(), 2);
    QCOMPARE(QFileInfo(result.rawDataSources[0]
                           .toMap()
                           .value(QStringLiteral("path"))
                           .toString())
                 .fileName(),
             QStringLiteral("first.CSV"));
    QCOMPARE(QFileInfo(result.rawDataSources[1]
                           .toMap()
                           .value(QStringLiteral("path"))
                           .toString())
                 .fileName(),
             QStringLiteral("second.csv"));
    QCOMPARE(result.series.size(), 2);
    QCOMPARE(result.series[0].toMap().value(QStringLiteral("name")),
             QStringLiteral("shared_signal"));
    QCOMPARE(result.series[1].toMap().value(QStringLiteral("name")),
             QStringLiteral("shared_signal · second"));
  }
};

QTEST_APPLESS_MAIN(GuiTimeSeriesCsvReaderTests)
#include "GuiTimeSeriesCsvReaderTests.moc"
