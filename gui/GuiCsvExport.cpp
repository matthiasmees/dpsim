// SPDX-License-Identifier: MPL-2.0
#include "GuiCsvExport.h"

#include <QSaveFile>

#include <cmath>

namespace {
QString csvField(QString value) {
  value.replace(QLatin1Char('"'), QStringLiteral("\"\""));
  if (value.contains(QLatin1Char(',')) || value.contains(QLatin1Char('"')) ||
      value.contains(QLatin1Char('\n')) || value.contains(QLatin1Char('\r')))
    value = QLatin1Char('"') + value + QLatin1Char('"');
  return value;
}

QString csvNumber(const QVariant &value) {
  bool ok = false;
  const double number = value.toDouble(&ok);
  return ok && std::isfinite(number) ? QString::number(number, 'g', 16)
                                     : QString{};
}
} // namespace

bool GuiCsvExport::writeRunResultsCsv(QTextStream &stream, const QString &mode,
                                      const QVariantMap &results,
                                      QString *error) {
  const QVariantList labels = results.value(QStringLiteral("labels")).toList();
  if (mode == QStringLiteral("PF")) {
    const QVariantList voltage =
        results.value(QStringLiteral("voltagePu")).toList();
    const QVariantList active =
        results.value(QStringLiteral("activePowerMw")).toList();
    const QVariantList reactive =
        results.value(QStringLiteral("reactivePowerMvar")).toList();
    stream << "Bus,Voltage (pu),Active power (MW),Reactive power (Mvar)\n";
    for (qsizetype row = 0; row < voltage.size(); ++row) {
      const QString bus = row < labels.size()
                              ? labels[row].toString()
                              : QStringLiteral("Bus %1").arg(row + 1);
      stream << csvField(bus) << ',' << csvNumber(voltage[row]) << ','
             << (row < active.size() ? csvNumber(active[row]) : QString{})
             << ','
             << (row < reactive.size() ? csvNumber(reactive[row]) : QString{})
             << '\n';
    }
    if (voltage.isEmpty()) {
      if (error)
        *error =
            QStringLiteral("The latest PF run has no bus results to export.");
      return false;
    }
    return true;
  }

  QVariantList times = results.value(QStringLiteral("time")).toList();
  QVariantList plotSeries =
      results.value(QStringLiteral("plotSeries")).toList();
  if (plotSeries.isEmpty()) {
    for (const QString &key :
         {QStringLiteral("voltage"), QStringLiteral("current"),
          QStringLiteral("activePower"), QStringLiteral("reactivePower"),
          QStringLiteral("frequency")}) {
      const QVariantList values = results.value(key).toList();
      if (values.isEmpty())
        continue;
      QString unit = QStringLiteral("value");
      if (key == QStringLiteral("voltage"))
        unit = mode == QStringLiteral("EMT") ? QStringLiteral("V")
                                             : QStringLiteral("V rms");
      else if (key == QStringLiteral("current"))
        unit = mode == QStringLiteral("EMT") ? QStringLiteral("A")
                                             : QStringLiteral("A rms");
      else if (key == QStringLiteral("activePower"))
        unit = QStringLiteral("MW");
      else if (key == QStringLiteral("reactivePower"))
        unit = QStringLiteral("Mvar");
      else if (key == QStringLiteral("frequency"))
        unit = QStringLiteral("Hz");
      plotSeries.push_back(QVariantMap{{QStringLiteral("name"), key},
                                       {QStringLiteral("unit"), unit},
                                       {QStringLiteral("values"), values}});
    }
  }
  if (plotSeries.isEmpty()) {
    if (error)
      *error =
          QStringLiteral("The latest run has no plotted signals to export.");
    return false;
  }
  if (times.isEmpty())
    times = plotSeries.first().toMap().value(QStringLiteral("times")).toList();

  stream << "Time (s)";
  QList<QVariantList> valuesBySeries;
  qsizetype rowCount = times.size();
  for (const QVariant &entry : plotSeries) {
    const QVariantMap series = entry.toMap();
    QString heading = series.value(QStringLiteral("name")).toString();
    const QString unit = series.value(QStringLiteral("unit")).toString();
    if (!unit.isEmpty())
      heading += QStringLiteral(" (%1)").arg(unit);
    stream << ',' << csvField(heading);
    const QVariantList values = series.value(QStringLiteral("values")).toList();
    valuesBySeries.push_back(values);
    rowCount = qMax(rowCount, values.size());
  }
  stream << '\n';
  for (qsizetype row = 0; row < rowCount; ++row) {
    stream << (row < times.size() ? csvNumber(times[row])
                                  : QString::number(row));
    for (const QVariantList &values : valuesBySeries)
      stream << ','
             << (row < values.size() ? csvNumber(values[row]) : QString{});
    stream << '\n';
  }
  return true;
}

void GuiCsvExport::writePlotWorkspaceCsv(QTextStream &stream,
                                         const QVariantList &columns) {
  stream << "Run,Plot,Time (s),Category,Value,Unit\n";
  for (const QVariant &columnValue : columns) {
    const QVariantMap column = columnValue.toMap();
    const QString run =
        csvField(column.value(QStringLiteral("run")).toString());
    const QString plot =
        csvField(column.value(QStringLiteral("plot")).toString());
    const QString unit =
        csvField(column.value(QStringLiteral("unit")).toString());
    const QVariantList values = column.value(QStringLiteral("values")).toList();
    const QVariantList times = column.value(QStringLiteral("times")).toList();
    const QVariantList labels = column.value(QStringLiteral("labels")).toList();
    for (qsizetype row = 0; row < values.size(); ++row) {
      const QString time =
          row < times.size() ? csvNumber(times[row]) : QString{};
      const QString category =
          row < labels.size() ? csvField(labels[row].toString()) : QString{};
      stream << run << ',' << plot << ',' << time << ',' << category << ','
             << csvNumber(values[row]) << ',' << unit << '\n';
    }
  }
}

bool GuiCsvExport::savePlotWorkspaceCsv(const QString &path,
                                        const QVariantList &columns,
                                        QString *error) {
  QSaveFile output(path);
  if (!output.open(QIODevice::WriteOnly | QIODevice::Text)) {
    if (error)
      *error = QStringLiteral("Could not export Plot Workspace CSV: %1")
                   .arg(output.errorString());
    return false;
  }
  QTextStream stream(&output);
  writePlotWorkspaceCsv(stream, columns);
  stream.flush();
  if (stream.status() != QTextStream::Ok || !output.commit()) {
    if (error)
      *error = QStringLiteral("Could not finish Plot Workspace CSV: %1")
                   .arg(output.errorString());
    return false;
  }
  return true;
}
