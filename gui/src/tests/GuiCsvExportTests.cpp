// SPDX-License-Identifier: MPL-2.0
#include "GuiCsvExport.h"
#include "GuiResultCsvExport.h"

#include <QBuffer>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

#include <limits>

class GuiCsvExportTests : public QObject {
  Q_OBJECT

private slots:
  void writesPowerFlowRowsAndEscapesLabels() {
    QByteArray bytes;
    QBuffer buffer(&bytes);
    QVERIFY(buffer.open(QIODevice::WriteOnly));
    QTextStream stream(&buffer);
    QString error;
    const QVariantMap results{
        {QStringLiteral("labels"),
         QVariantList{QStringLiteral("bus,one"), QStringLiteral("bus\"two")}},
        {QStringLiteral("voltagePu"), QVariantList{1.0, 1.02}},
        {QStringLiteral("activePowerMw"), QVariantList{10.5}},
        {QStringLiteral("reactivePowerMvar"), QVariantList{0.4, 0.5}}};

    QVERIFY(GuiCsvExport::writeRunResultsCsv(stream, QStringLiteral("PF"),
                                             results, &error));
    stream.flush();
    QCOMPARE(error, QString{});
    QCOMPARE(bytes,
             QByteArray("Bus,Voltage (pu),Active power (MW),Reactive power "
                        "(Mvar)\n\"bus,one\",1,10.5,0.4\n\"bus\"\"two\","
                        "1.02,,0.5\n"));
  }

  void writesDynamicFallbackSignalsAndBlanksNonFiniteValues() {
    QByteArray bytes;
    QBuffer buffer(&bytes);
    QVERIFY(buffer.open(QIODevice::WriteOnly));
    QTextStream stream(&buffer);
    QString error;
    const QVariantMap results{
        {QStringLiteral("time"), QVariantList{0.0, 0.1}},
        {QStringLiteral("voltage"),
         QVariantList{1.2, std::numeric_limits<double>::quiet_NaN()}},
        {QStringLiteral("current"), QVariantList{2.0}},
        {QStringLiteral("activePower"), QVariantList{3.0, 4.0}},
        {QStringLiteral("reactivePower"), QVariantList{5.0, 6.0}},
        {QStringLiteral("frequency"), QVariantList{50.0, 50.1}}};

    QVERIFY(GuiCsvExport::writeRunResultsCsv(stream, QStringLiteral("EMT"),
                                             results, &error));
    stream.flush();
    QCOMPARE(error, QString{});
    QCOMPARE(bytes,
             QByteArray("Time (s),voltage (V),current (A),activePower (MW),"
                        "reactivePower (Mvar),frequency (Hz)\n"
                        "0,1.2,2,3,5,50\n0.1,,,4,6,50.1\n"));
  }

  void reportsMissingRunSignals() {
    QByteArray bytes;
    QBuffer buffer(&bytes);
    QVERIFY(buffer.open(QIODevice::WriteOnly));
    QTextStream stream(&buffer);
    QString error;

    QVERIFY(!GuiCsvExport::writeRunResultsCsv(stream, QStringLiteral("PF"), {},
                                              &error));
    QCOMPARE(error,
             QStringLiteral("The latest PF run has no bus results to export."));
  }

  void writesSelectedPlotWorkspaceColumns() {
    QByteArray bytes;
    QBuffer buffer(&bytes);
    QVERIFY(buffer.open(QIODevice::WriteOnly));
    QTextStream stream(&buffer);
    const QVariantList columns{QVariantMap{
        {QStringLiteral("run"), QStringLiteral("run,one")},
        {QStringLiteral("plot"), QStringLiteral("P\"load")},
        {QStringLiteral("unit"), QStringLiteral("MW")},
        {QStringLiteral("times"), QVariantList{0.0}},
        {QStringLiteral("labels"), QVariantList{QStringLiteral("phase, A")}},
        {QStringLiteral("values"), QVariantList{2.5, 3.0}}}};

    GuiCsvExport::writePlotWorkspaceCsv(stream, columns);
    stream.flush();
    QCOMPARE(bytes,
             QByteArray("Run,Plot,Time (s),Category,Value,Unit\n"
                        "\"run,one\",\"P\"\"load\",0,\"phase, A\",2.5,MW\n"
                        "\"run,one\",\"P\"\"load\",,,3,MW\n"));
  }

  void copiesFullResolutionDynamicRunSource() {
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());

    const QByteArray solverCsv("Time,Voltage\n0,100\n0.1,101\n");
    const QString sourcePath =
        temporary.filePath(QStringLiteral("solver-output.csv"));
    QFile source(sourcePath);
    QVERIFY(source.open(QIODevice::WriteOnly));
    QCOMPARE(source.write(solverCsv), solverCsv.size());
    source.close();

    const QVariantMap results{
        {QStringLiteral("rawDataSources"),
         QVariantList{QVariantMap{{QStringLiteral("path"), sourcePath}}}}};
    const GuiResultCsvExport::SaveResult saved =
        GuiResultCsvExport::saveToDownloads(QStringLiteral("test-case"),
                                            QStringLiteral("EMT"), results,
                                            temporary.path());
    const GuiResultCsvExport::SaveResult savedAgain =
        GuiResultCsvExport::saveToDownloads(QStringLiteral("test-case"),
                                            QStringLiteral("EMT"), results,
                                            temporary.path());

    QVERIFY(saved.error.isEmpty());
    QVERIFY(savedAgain.error.isEmpty());
    QVERIFY(saved.fullResolution);
    QVERIFY(savedAgain.fullResolution);
    QVERIFY(!saved.path.isEmpty());
    QVERIFY(!savedAgain.path.isEmpty());
    QVERIFY(saved.path != savedAgain.path);
    QFile exported(saved.path);
    QVERIFY(exported.open(QIODevice::ReadOnly));
    QCOMPARE(exported.readAll(), solverCsv);
    QFile exportedAgain(savedAgain.path);
    QVERIFY(exportedAgain.open(QIODevice::ReadOnly));
    QCOMPARE(exportedAgain.readAll(), solverCsv);
  }
};

QTEST_APPLESS_MAIN(GuiCsvExportTests)
#include "GuiCsvExportTests.moc"
