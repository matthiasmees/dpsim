#include "CsvResultSamplingVerifier.h"

#include "DpsimNetworkResultReader.h"
#include "SimulationAdapter.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTextStream>
#include <QVariant>
#include <QVector>

#include <cmath>
#include <cstdlib>

int verifyCsvResultSampling() {
  QVector<double> times;
  QVector<double> values;
  constexpr qsizetype sampleCount = 100000;
  times.reserve(sampleCount);
  values.reserve(sampleCount);
  for (qsizetype i = 0; i < sampleCount; ++i) {
    times.push_back(static_cast<double>(i) * 1e-5);
    values.push_back(std::sin(static_cast<double>(i) * 0.01));
  }
  values[54321] = 125.0;
  values[77777] = -240.0;
  const QVariantMap sampled =
      DpsimSimulationAdapter::decimateSeriesForDisplay(times, values, 1000);
  const QVariantList sampledTimes =
      sampled.value(QStringLiteral("times")).toList();
  const QVariantList sampledValues =
      sampled.value(QStringLiteral("values")).toList();
  bool preservedPeak = false;
  bool preservedTrough = false;
  for (const QVariant &value : sampledValues) {
    preservedPeak |= value.toDouble() == 125.0;
    preservedTrough |= value.toDouble() == -240.0;
  }
  const bool passed =
      sampled.value(QStringLiteral("rawSampleCount")).toLongLong() ==
          sampleCount &&
      sampledTimes.size() <= 1000 &&
      sampledTimes.size() == sampledValues.size() && !sampledTimes.isEmpty() &&
      sampledTimes.first().toDouble() == times.first() &&
      sampledTimes.last().toDouble() == times.last() && preservedPeak &&
      preservedTrough;
  if (!passed) {
    QTextStream(stderr)
        << "CSV display sampling failed to cap points, keep endpoints, or "
           "preserve narrow peaks.\n";
    return EXIT_FAILURE;
  }

  // Exercise the network-result reader's bounded summary arrays separately
  // from plot-series decimation. Large runs still retain their full CSV on
  // disk; only the convenience arrays sent to the GUI are sampled.
  QTemporaryDir temporaryDirectory;
  if (!temporaryDirectory.isValid()) {
    QTextStream(stderr) << "Could not create a temporary result fixture.\n";
    return EXIT_FAILURE;
  }
  const QString resultPath =
      temporaryDirectory.filePath(QStringLiteral("network-results.csv"));
  QFile resultFile(resultPath);
  if (!resultFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
    QTextStream(stderr) << "Could not write a temporary result fixture.\n";
    return EXIT_FAILURE;
  }
  QTextStream csv(&resultFile);
  csv << "time, voltage_0.re, current_0.re, p_load1, q_load1, "
         "frequency_gen1\n";
  constexpr qsizetype networkSampleCount = 10000;
  for (qsizetype i = 0; i < networkSampleCount; ++i) {
    const double time = static_cast<double>(i) * 1e-5;
    csv << QString::number(time, 'g', 16) << ", "
        << QString::number(230.0 + static_cast<double>(i), 'g', 16) << ", "
        << QString::number(5.0 + static_cast<double>(i), 'g', 16) << ", "
        << QString::number(1000.0 + static_cast<double>(i), 'g', 16) << ", "
        << QString::number(200.0 + static_cast<double>(i), 'g', 16) << ", "
        << QString::number(50.0 + static_cast<double>(i) * 1e-6, 'g', 16)
        << '\n';
  }
  resultFile.close();

  GuiNetworkCase::CaseSpec spec;
  spec.buses.push_back({QStringLiteral("bus1"), QStringLiteral("Bus 1"),
                        0.5, 0.5, 230.0});
  GuiNetworkCase::LoadSpec load;
  load.id = QStringLiteral("load1");
  load.bus = QStringLiteral("bus1");
  spec.loads.push_back(load);
  GuiNetworkCase::GeneratorSpec generator;
  generator.id = QStringLiteral("gen1");
  generator.bus = QStringLiteral("bus1");
  spec.generators.push_back(generator);
  const auto networkResults =
      GuiNetworkResults::read(resultPath, spec, QStringLiteral("DP"), 1e-5);
  const QVariantList summaryArrays[] = {
      networkResults.time,          networkResults.voltage,
      networkResults.current,       networkResults.activePower,
      networkResults.reactivePower, networkResults.frequency};
  bool boundedNetworkSummary = networkResults.sampleCount == networkSampleCount;
  for (const QVariantList &summary : summaryArrays)
    boundedNetworkSummary &= summary.size() == 2000;
  if (boundedNetworkSummary)
    boundedNetworkSummary =
        networkResults.time.first().toDouble() == 0.0 &&
        std::abs(networkResults.time.last().toDouble() -
                 static_cast<double>(networkSampleCount - 1) * 1e-5) < 1e-12;
  if (!boundedNetworkSummary) {
    QTextStream(stderr)
        << "Network result summaries did not retain bounded, aligned samples "
           "and full raw sample count.\n";
    return EXIT_FAILURE;
  }
  QTextStream(stdout)
      << "CSV display decimation kept both narrow extrema and endpoints from "
      << sampleCount << " raw samples in " << sampledTimes.size()
      << " plotted points; network summaries retained 2000 of "
      << networkSampleCount << " rows\n";
  return EXIT_SUCCESS;
}
