// SPDX-License-Identifier: MPL-2.0

#include "GuiTimeSeriesCsvReader.h"

#include "GuiSignalMetadata.h"

#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QSet>
#include <QStringList>
#include <QTextStream>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace {
constexpr qsizetype kCsvPlotPointLimit = 10000;
constexpr qsizetype kCsvPlotPointBudget = 1200000;

bool parseCsvRow(const QString &line, qsizetype expectedColumns,
                 QVector<double> &row) {
  const QStringList fields = line.split(QLatin1Char(','));
  if (fields.size() != expectedColumns)
    return false;
  row.resize(expectedColumns);
  for (qsizetype i = 0; i < fields.size(); ++i) {
    bool ok = false;
    row[i] = fields[i].trimmed().toDouble(&ok);
    if (!ok || !std::isfinite(row[i]))
      return false;
  }
  return true;
}

QVariantList toVariantList(const QVector<double> &values) {
  QVariantList result;
  result.reserve(values.size());
  for (double value : values)
    result.push_back(value);
  return result;
}

struct CsvSignalSpec {
  qsizetype firstColumn = -1;
  qsizetype secondColumn = -1;
  QString label;
};

struct CsvSignalSamples {
  QVector<double> times;
  QVector<double> values;
};

class CsvDecimationCollector {
public:
  CsvDecimationCollector(qsizetype sampleCount, qsizetype channelCount,
                         qsizetype pointLimit)
      : m_sampleCount(sampleCount),
        m_limit(qBound<qsizetype>(2, pointLimit, kCsvPlotPointLimit)),
        m_channels(channelCount),
        m_bucketCount(
            sampleCount > m_limit ? qMax<qsizetype>(1, (m_limit - 2) / 2) : 0),
        m_minimumIndices(channelCount, -1), m_maximumIndices(channelCount, -1),
        m_minimumValues(channelCount, std::numeric_limits<double>::infinity()),
        m_maximumValues(channelCount, -std::numeric_limits<double>::infinity()),
        m_minimumTimes(channelCount), m_maximumTimes(channelCount),
        m_lastIndices(channelCount, -1) {
    for (CsvSignalSamples &channel : m_channels) {
      channel.times.reserve(qMin(sampleCount, m_limit));
      channel.values.reserve(qMin(sampleCount, m_limit));
    }
  }

  void append(qsizetype index, double time, const QVector<double> &values) {
    if (m_sampleCount <= m_limit) {
      appendAt(index, time, values);
      return;
    }
    if (index == 0) {
      appendAt(index, time, values);
      return;
    }
    if (index == m_sampleCount - 1) {
      finishBucketsThrough(m_bucketCount);
      appendAt(index, time, values);
      return;
    }
    finishBucketsBefore(index);
    for (qsizetype channel = 0; channel < m_channels.size(); ++channel) {
      const double value = values[channel];
      if (value < m_minimumValues[channel]) {
        m_minimumValues[channel] = value;
        m_minimumIndices[channel] = index;
        m_minimumTimes[channel] = time;
      }
      if (value > m_maximumValues[channel]) {
        m_maximumValues[channel] = value;
        m_maximumIndices[channel] = index;
        m_maximumTimes[channel] = time;
      }
    }
  }

  QVector<CsvSignalSamples> takeSamples() {
    if (m_sampleCount > m_limit)
      finishBucketsThrough(m_bucketCount);
    return std::move(m_channels);
  }

private:
  qsizetype bucketEnd(qsizetype bucket) const {
    return 1 + (bucket + 1) * (m_sampleCount - 2) / m_bucketCount;
  }

  void finishBucketsBefore(qsizetype index) {
    while (m_bucket < m_bucketCount && index >= bucketEnd(m_bucket))
      finishBucket();
  }

  void finishBucketsThrough(qsizetype bucketCount) {
    while (m_bucket < bucketCount)
      finishBucket();
  }

  void finishBucket() {
    for (qsizetype channel = 0; channel < m_channels.size(); ++channel) {
      const qsizetype minimumIndex = m_minimumIndices[channel];
      const qsizetype maximumIndex = m_maximumIndices[channel];
      if (minimumIndex < 0 || maximumIndex < 0)
        continue;
      if (minimumIndex < maximumIndex) {
        appendExtremum(channel, minimumIndex, m_minimumTimes[channel],
                       m_minimumValues[channel]);
        appendExtremum(channel, maximumIndex, m_maximumTimes[channel],
                       m_maximumValues[channel]);
      } else {
        appendExtremum(channel, maximumIndex, m_maximumTimes[channel],
                       m_maximumValues[channel]);
        appendExtremum(channel, minimumIndex, m_minimumTimes[channel],
                       m_minimumValues[channel]);
      }
    }
    ++m_bucket;
    std::fill(m_minimumIndices.begin(), m_minimumIndices.end(), -1);
    std::fill(m_maximumIndices.begin(), m_maximumIndices.end(), -1);
    std::fill(m_minimumValues.begin(), m_minimumValues.end(),
              std::numeric_limits<double>::infinity());
    std::fill(m_maximumValues.begin(), m_maximumValues.end(),
              -std::numeric_limits<double>::infinity());
  }

  void appendAt(qsizetype index, double time, const QVector<double> &values) {
    for (qsizetype channel = 0; channel < m_channels.size(); ++channel)
      appendExtremum(channel, index, time, values[channel]);
  }

  void appendExtremum(qsizetype channel, qsizetype index, double time,
                      double value) {
    CsvSignalSamples &samples = m_channels[channel];
    if (index == m_lastIndices[channel])
      return;
    m_lastIndices[channel] = index;
    samples.times.push_back(time);
    samples.values.push_back(value);
  }

  qsizetype m_sampleCount;
  qsizetype m_limit;
  QVector<CsvSignalSamples> m_channels;
  qsizetype m_bucketCount;
  qsizetype m_bucket = 0;
  QVector<qsizetype> m_minimumIndices;
  QVector<qsizetype> m_maximumIndices;
  QVector<double> m_minimumValues;
  QVector<double> m_maximumValues;
  QVector<double> m_minimumTimes;
  QVector<double> m_maximumTimes;
  QVector<qsizetype> m_lastIndices;
};

GuiTimeSeriesCsvSamples loadTimeSeriesCsvs(const QString &directory) {
  GuiTimeSeriesCsvSamples best;
  QVector<QVariantMap> allSeries;
  QSet<QString> usedLabels;
  const QDir root(directory);
  QStringList csvFiles;
  QDirIterator files(directory, QDir::Files, QDirIterator::Subdirectories);
  while (files.hasNext()) {
    const QString path = files.next();
    if (QFileInfo(path).suffix().compare(QStringLiteral("csv"),
                                         Qt::CaseInsensitive) == 0)
      csvFiles.push_back(path);
  }
  std::sort(csvFiles.begin(), csvFiles.end(),
            [&root](const QString &left, const QString &right) {
              const QString leftRelative =
                  QDir::fromNativeSeparators(root.relativeFilePath(left));
              const QString rightRelative =
                  QDir::fromNativeSeparators(root.relativeFilePath(right));
              const int foldedOrder = QString::compare(
                  leftRelative, rightRelative, Qt::CaseInsensitive);
              return foldedOrder == 0 ? leftRelative < rightRelative
                                      : foldedOrder < 0;
            });
  for (const QString &csvPath : csvFiles) {
    QFile file(csvPath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
      continue;
    QTextStream input(&file);
    if (input.atEnd())
      continue;
    QStringList columns = input.readLine().split(QLatin1Char(','));
    for (QString &column : columns)
      column = column.trimmed();
    const qsizetype timeColumn = columns.indexOf(QStringLiteral("time"));
    if (timeColumn < 0 || columns.size() < 2)
      continue;
    QVector<double> row;
    qsizetype sampleCount = 0;
    while (!input.atEnd()) {
      if (parseCsvRow(input.readLine(), columns.size(), row))
        ++sampleCount;
    }
    file.close();
    if (sampleCount == 0)
      continue;

    QVector<CsvSignalSpec> signalSpecs;
    QSet<qsizetype> usedColumns;
    for (qsizetype i = 0; i < columns.size(); ++i) {
      if (i == timeColumn || usedColumns.contains(i))
        continue;
      QString label = columns[i];
      qsizetype pairedColumn = -1;
      if (label.endsWith(QStringLiteral(".re")) ||
          label.endsWith(QStringLiteral(".im"))) {
        const QString suffix = label.right(3);
        const QString base = label.left(label.size() - 3);
        const QString otherName =
            base + (suffix == QStringLiteral(".re") ? QStringLiteral(".im")
                                                    : QStringLiteral(".re"));
        const qsizetype other = columns.indexOf(otherName);
        if (other >= 0 && other != i) {
          pairedColumn = other;
          usedColumns.insert(other);
          label = base + QStringLiteral(" magnitude");
        }
      }
      usedColumns.insert(i);
      signalSpecs.push_back(CsvSignalSpec{i, pairedColumn, label});
    }

    const qsizetype outputSignalCount = qMax<qsizetype>(1, signalSpecs.size());
    const qsizetype fileCount = qMax<qsizetype>(1, csvFiles.size());
    const qsizetype aggregatePointLimit =
        qMax<qsizetype>(2, kCsvPlotPointBudget / fileCount / outputSignalCount);
    CsvDecimationCollector collector(
        sampleCount, signalSpecs.size() + 1,
        qMin(kCsvPlotPointLimit, aggregatePointLimit));
    QFile sampleFile(csvPath);
    if (!sampleFile.open(QIODevice::ReadOnly | QIODevice::Text))
      continue;
    QTextStream sampleInput(&sampleFile);
    if (sampleInput.atEnd())
      continue;
    sampleInput.readLine();
    qsizetype sampleIndex = 0;
    QVector<double> channelValues(signalSpecs.size() + 1);
    while (!sampleInput.atEnd()) {
      if (!parseCsvRow(sampleInput.readLine(), columns.size(), row))
        continue;
      const double time = row[timeColumn];
      channelValues[0] = time;
      for (qsizetype i = 0; i < signalSpecs.size(); ++i) {
        const CsvSignalSpec &spec = signalSpecs[i];
        channelValues[i + 1] =
            spec.secondColumn < 0
                ? row[spec.firstColumn]
                : std::hypot(row[spec.firstColumn], row[spec.secondColumn]);
      }
      collector.append(sampleIndex++, time, channelValues);
    }
    if (sampleIndex != sampleCount)
      continue;
    const QVector<CsvSignalSamples> sampled = collector.takeSamples();
    best.rawDataSources.push_back(QVariantMap{
        {QStringLiteral("path"), QFileInfo(file).absoluteFilePath()},
        {QStringLiteral("sampleCount"), sampleCount}});
    QVector<QVariantMap> orderedSeries;
    for (qsizetype i = 0; i < signalSpecs.size(); ++i) {
      const QString &label = signalSpecs[i].label;
      QString uniqueLabel = label;
      if (usedLabels.contains(uniqueLabel)) {
        const QString suffix = QFileInfo(file.fileName()).completeBaseName();
        uniqueLabel += QStringLiteral(" · ") + suffix;
        int duplicate = 2;
        while (usedLabels.contains(uniqueLabel))
          uniqueLabel =
              label + QStringLiteral(" · %1 (%2)").arg(suffix).arg(duplicate++);
      }
      usedLabels.insert(uniqueLabel);
      orderedSeries.push_back(QVariantMap{
          {QStringLiteral("name"), uniqueLabel},
          {QStringLiteral("unit"), GuiSignalMetadata::unitForSignal(label)},
          {QStringLiteral("values"), toVariantList(sampled[i + 1].values)},
          {QStringLiteral("times"), toVariantList(sampled[i + 1].times)}});
    }
    for (const QVariantMap &item : orderedSeries)
      allSeries.push_back(item);
    if (sampleCount > best.rawSampleCount) {
      best.times = toVariantList(sampled[0].values);
      best.sampleCount = best.times.size();
      best.rawSampleCount = sampleCount;
    }
  }
  std::stable_sort(allSeries.begin(), allSeries.end(),
                   [](const QVariantMap &left, const QVariantMap &right) {
                     auto priority = [](const QVariantMap &series) {
                       const QString unit =
                           series.value(QStringLiteral("unit")).toString();
                       return unit == QStringLiteral("V")
                                  ? 0
                                  : (unit == QStringLiteral("A") ? 1 : 2);
                     };
                     return priority(left) < priority(right);
                   });
  for (const QVariantMap &series : allSeries)
    best.series.push_back(series);
  return best;
}

void appendCanvasVoltageRmsPu(GuiTimeSeriesCsvSamples &samples,
                              const QVariantMap &configuration) {
  if (samples.times.size() < 2)
    return;
  const double frequency =
      configuration.value(QStringLiteral("frequencyHz"), 50.0).toDouble();
  const double sampleInterval =
      samples.times[1].toDouble() - samples.times[0].toDouble();
  if (!std::isfinite(frequency) || frequency <= 0.0 ||
      !std::isfinite(sampleInterval) || sampleInterval <= 0.0)
    return;
  const qsizetype window = qRound(1.0 / (frequency * sampleInterval));
  if (window < 2 || samples.times.size() < window)
    return;

  QHash<QString, qsizetype> firstSeriesIndex;
  QVector<QVariantList> seriesValues(samples.series.size());
  for (qsizetype i = 0; i < samples.series.size(); ++i) {
    const QVariantMap series = samples.series[i].toMap();
    const QString name = series.value(QStringLiteral("name")).toString();
    if (!firstSeriesIndex.contains(name))
      firstSeriesIndex.insert(name, i);
    seriesValues[i] = series.value(QStringLiteral("values")).toList();
  }
  const auto findSignal = [&firstSeriesIndex, &seriesValues](const QString &id,
                                                             int phase) {
    const QString base = QStringLiteral("v_%1_%2").arg(id).arg(phase);
    const QString suffixed = base + QLatin1Char('_') + QString::number(phase);
    const qsizetype baseIndex = firstSeriesIndex.value(base, -1);
    const qsizetype suffixedIndex = firstSeriesIndex.value(suffixed, -1);
    if (baseIndex < 0)
      return suffixedIndex < 0 ? QVariantList{} : seriesValues[suffixedIndex];
    if (suffixedIndex < 0 || baseIndex < suffixedIndex)
      return seriesValues[baseIndex];
    return seriesValues[suffixedIndex];
  };
  for (const QVariant &entry :
       configuration.value(QStringLiteral("buses")).toList()) {
    const QVariantMap bus = entry.toMap();
    const QString id = bus.value(QStringLiteral("id")).toString();
    const QString label = bus.value(QStringLiteral("name")).toString();
    const double nominalVoltage =
        bus.value(QStringLiteral("nominalVoltageV"),
                  configuration.value(QStringLiteral("nominalVoltageV"), 0.0))
            .toDouble();
    if (id.isEmpty() || nominalVoltage <= 0.0)
      continue;
    const std::array<QVariantList, 3> phases{
        findSignal(id, 0), findSignal(id, 1), findSignal(id, 2)};
    if (std::any_of(phases.cbegin(), phases.cend(),
                    [&samples](const QVariantList &values) {
                      return values.size() != samples.times.size();
                    }))
      continue;
    QVariantList rmsPu;
    rmsPu.reserve(samples.times.size() - window + 1);
    double squaredSum = 0.0;
    for (qsizetype sample = 0; sample < samples.times.size(); ++sample) {
      for (const QVariantList &phase : phases) {
        const double value = phase[sample].toDouble();
        squaredSum += value * value;
      }
      if (sample >= window)
        for (const QVariantList &phase : phases) {
          const double value = phase[sample - window].toDouble();
          squaredSum -= value * value;
        }
      if (sample + 1 < window)
        continue;
      const double phaseRms =
          std::sqrt(std::max(0.0, squaredSum) / (3.0 * window));
      rmsPu.push_back(phaseRms / (nominalVoltage / std::sqrt(3.0)));
    }
    QVariantList rmsTimes;
    for (qsizetype i = window - 1; i < samples.times.size(); ++i)
      rmsTimes.push_back(samples.times[i]);
    samples.series.push_back(QVariantMap{
        {QStringLiteral("name"), QStringLiteral("Voltage RMS · pu · %1")
                                     .arg(label.isEmpty() ? id : label)},
        {QStringLiteral("unit"), QStringLiteral("pu")},
        {QStringLiteral("values"), rmsPu},
        {QStringLiteral("times"), rmsTimes}});
  }
}
} // namespace

QVariantMap GuiTimeSeriesCsvReader::decimate(const QVector<double> &times,
                                             const QVector<double> &values,
                                             qsizetype maxPoints) {
  const qsizetype count = qMin(times.size(), values.size());
  if (count <= 0)
    return {{QStringLiteral("times"), QVariantList{}},
            {QStringLiteral("values"), QVariantList{}}};
  const qsizetype limit = qMax<qsizetype>(2, maxPoints);
  QVariantList sampledTimes;
  QVariantList sampledValues;
  qsizetype lastIndex = -1;
  const auto append = [&times, &values, &sampledTimes, &sampledValues,
                       &lastIndex, count](qsizetype index) {
    if (index < 0 || index >= count || index == lastIndex)
      return;
    lastIndex = index;
    sampledTimes.push_back(times[index]);
    sampledValues.push_back(values[index]);
  };
  if (count <= limit) {
    sampledTimes.reserve(count);
    sampledValues.reserve(count);
    for (qsizetype i = 0; i < count; ++i)
      append(i);
  } else {
    const qsizetype bucketCount = qMax<qsizetype>(1, (limit - 2) / 2);
    append(0);
    for (qsizetype bucket = 0; bucket < bucketCount; ++bucket) {
      const qsizetype begin = 1 + bucket * (count - 2) / bucketCount;
      const qsizetype end = 1 + (bucket + 1) * (count - 2) / bucketCount;
      if (begin >= end)
        continue;
      qsizetype minimumIndex = begin;
      qsizetype maximumIndex = begin;
      for (qsizetype i = begin + 1; i < end; ++i) {
        if (values[i] < values[minimumIndex])
          minimumIndex = i;
        if (values[i] > values[maximumIndex])
          maximumIndex = i;
      }
      if (minimumIndex < maximumIndex) {
        append(minimumIndex);
        append(maximumIndex);
      } else {
        append(maximumIndex);
        append(minimumIndex);
      }
    }
    append(count - 1);
  }
  return {{QStringLiteral("times"), sampledTimes},
          {QStringLiteral("values"), sampledValues},
          {QStringLiteral("rawSampleCount"), count}};
}

GuiTimeSeriesCsvSamples
GuiTimeSeriesCsvReader::read(const QString &directory,
                             const QVariantMap &configuration) {
  GuiTimeSeriesCsvSamples samples = loadTimeSeriesCsvs(directory);
  if (!configuration.isEmpty())
    appendCanvasVoltageRmsPu(samples, configuration);
  return samples;
}
