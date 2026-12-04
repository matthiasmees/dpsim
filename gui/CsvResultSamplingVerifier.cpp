#include "CsvResultSamplingVerifier.h"

#include "SimulationAdapter.h"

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
      sampledTimes.size() == sampledValues.size() &&
      !sampledTimes.isEmpty() &&
      sampledTimes.first().toDouble() == times.first() &&
      sampledTimes.last().toDouble() == times.last() && preservedPeak &&
      preservedTrough;
  if (!passed) {
    QTextStream(stderr)
        << "CSV display sampling failed to cap points, keep endpoints, or "
           "preserve narrow peaks.\n";
    return EXIT_FAILURE;
  }
  QTextStream(stdout)
      << "CSV display decimation kept both narrow extrema and endpoints from "
      << sampleCount << " raw samples in " << sampledTimes.size()
      << " plotted points\n";
  return EXIT_SUCCESS;
}
