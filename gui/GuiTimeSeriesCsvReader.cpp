// SPDX-License-Identifier: MPL-2.0

#include "GuiTimeSeriesCsvReader.h"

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

namespace {
QString inferredUnit(const QString &name) {
  const QString lower = name.toLower();
  if (lower.startsWith(QLatin1Char('v')) ||
      lower.contains(QStringLiteral("voltage")) ||
      lower.contains(QStringLiteral("_v_")) ||
      lower.endsWith(QStringLiteral("_v")) ||
      lower.contains(QStringLiteral(".voltage")))
    return QStringLiteral("V");
  if (lower.startsWith(QLatin1Char('i')) ||
      lower.contains(QStringLiteral("current")) ||
      lower.contains(QStringLiteral("_i_")) ||
      lower.endsWith(QStringLiteral("_i")) ||
      lower.contains(QStringLiteral(".current")))
    return QStringLiteral("A");
  if (lower.startsWith(QLatin1Char('f')) ||
      lower.contains(QStringLiteral("frequency")) ||
      lower.contains(QStringLiteral("_freq")))
    return QStringLiteral("Hz");
  if (lower.startsWith(QLatin1Char('q')) ||
      lower.contains(QStringLiteral("reactive_power")) ||
      lower.contains(QStringLiteral("_q_")) ||
      lower.endsWith(QStringLiteral("_q")))
    return QStringLiteral("var");
  if (lower.startsWith(QLatin1Char('p')) ||
      lower.contains(QStringLiteral("active_power")) ||
      lower.contains(QStringLiteral("_p_")) ||
      lower.endsWith(QStringLiteral("_p")) ||
      lower.contains(QStringLiteral("_power")))
    return QStringLiteral("W");
  return {};
}

GuiTimeSeriesCsvSamples loadTimeSeriesCsvs(const QString &directory) {
  GuiTimeSeriesCsvSamples best;
  QVector<QVariantMap> allSeries;
  QSet<QString> usedLabels;
  QDirIterator files(directory, {QStringLiteral("*.csv")}, QDir::Files,
                     QDirIterator::Subdirectories);
  while (files.hasNext()) {
    QFile file(files.next());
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
    QVector<QVector<double>> values(columns.size());
    QVector<double> times;
    while (!input.atEnd()) {
      const QStringList fields = input.readLine().split(QLatin1Char(','));
      if (fields.size() != columns.size())
        continue;
      QVector<double> row(columns.size());
      bool valid = true;
      for (qsizetype i = 0; i < fields.size(); ++i) {
        bool ok = false;
        row[i] = fields[i].trimmed().toDouble(&ok);
        if (!ok || !std::isfinite(row[i])) {
          valid = false;
          break;
        }
      }
      if (!valid)
        continue;
      times.push_back(row[timeColumn]);
      for (qsizetype i = 0; i < columns.size(); ++i)
        if (i != timeColumn)
          values[i].push_back(row[i]);
    }
    if (times.isEmpty())
      continue;
    best.rawDataSources.push_back(QVariantMap{
        {QStringLiteral("path"), QFileInfo(file).absoluteFilePath()},
        {QStringLiteral("sampleCount"), times.size()}});
    const QVariantMap sampledTimeSeries =
        GuiTimeSeriesCsvReader::decimate(times, times);
    const QVariantList sampledTimes =
        sampledTimeSeries.value(QStringLiteral("times")).toList();
    QVector<QVariantMap> orderedSeries;
    QSet<qsizetype> used;
    for (qsizetype i = 0; i < columns.size(); ++i) {
      if (i == timeColumn || used.contains(i))
        continue;
      QString label = columns[i];
      QVector<double> rawSamples = values[i];
      if (label.endsWith(QStringLiteral(".re")) ||
          label.endsWith(QStringLiteral(".im"))) {
        const QString suffix = label.right(3);
        const QString base = label.left(label.size() - 3);
        const QString otherName =
            base + (suffix == QStringLiteral(".re") ? QStringLiteral(".im")
                                                    : QStringLiteral(".re"));
        const qsizetype other = columns.indexOf(otherName);
        if (other >= 0 && other != i &&
            values[other].size() == rawSamples.size()) {
          for (qsizetype j = 0; j < rawSamples.size(); ++j)
            rawSamples[j] = std::hypot(rawSamples[j], values[other][j]);
          used.insert(other);
          label = base + QStringLiteral(" magnitude");
        }
      }
      const QVariantMap sampledSeries =
          GuiTimeSeriesCsvReader::decimate(times, rawSamples);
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
      orderedSeries.push_back(
          QVariantMap{{QStringLiteral("name"), uniqueLabel},
                      {QStringLiteral("unit"), inferredUnit(label)},
                      {QStringLiteral("values"),
                       sampledSeries.value(QStringLiteral("values"))},
                      {QStringLiteral("times"),
                       sampledSeries.value(QStringLiteral("times"))}});
    }
    for (const QVariantMap &item : orderedSeries)
      allSeries.push_back(item);
    if (times.size() > best.rawSampleCount) {
      best.times = sampledTimes;
      best.sampleCount = sampledTimes.size();
      best.rawSampleCount = times.size();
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
