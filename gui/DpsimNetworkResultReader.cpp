// SPDX-License-Identifier: MPL-2.0

#include "DpsimNetworkResultReader.h"

#include "GuiCsvLineReader.h"

#include <QSet>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <stdexcept>
#include <string>
#include <vector>

namespace GuiNetworkResults {
using namespace GuiNetworkCase;
namespace {
struct DisplayExtreme {
  qsizetype index = -1;
  double time = 0.0;
  double value = 0.0;
};

class CsvDisplaySeries {
public:
  explicit CsvDisplaySeries(qsizetype sampleCount = 0)
      : m_sampleCount(sampleCount),
        m_bucketCount(sampleCount > 2000 ? 999 : sampleCount) {
    if (sampleCount > 0 && sampleCount <= 2000)
      m_all.reserve(sampleCount);
    else
      m_buckets.resize(m_bucketCount);
  }

  void add(qsizetype index, double time, double value) {
    if (!std::isfinite(value)) {
      m_finite = false;
      return;
    }
    const DisplayExtreme point{index, time, value};
    if (index == 0)
      m_first = point;
    if (index == m_sampleCount - 1)
      m_last = point;
    if (m_sampleCount <= 2000) {
      m_all.push_back(point);
      return;
    }
    const qsizetype bucket =
        std::min(m_bucketCount - 1, index * m_bucketCount / m_sampleCount);
    auto &range = m_buckets[static_cast<std::size_t>(bucket)];
    if (!range.hasValue) {
      range.minimum = range.maximum = point;
      range.hasValue = true;
      return;
    }
    if (value < range.minimum.value)
      range.minimum = point;
    if (value > range.maximum.value)
      range.maximum = point;
  }

  bool finite() const { return m_finite; }

  QVariantMap toVariantMap(qsizetype rawSampleCount) const {
    std::vector<DisplayExtreme> points;
    if (m_sampleCount <= 2000) {
      points = m_all;
    } else {
      points.reserve(static_cast<std::size_t>(m_bucketCount * 2 + 2));
      points.push_back(m_first);
      for (const auto &range : m_buckets) {
        if (!range.hasValue)
          continue;
        points.push_back(range.minimum);
        if (range.maximum.index != range.minimum.index)
          points.push_back(range.maximum);
      }
      points.push_back(m_last);
      std::sort(points.begin(), points.end(),
                [](const DisplayExtreme &a, const DisplayExtreme &b) {
                  return a.index < b.index;
                });
      points.erase(
          std::unique(points.begin(), points.end(),
                      [](const DisplayExtreme &a, const DisplayExtreme &b) {
                        return a.index == b.index;
                      }),
          points.end());
    }
    QVariantList times;
    QVariantList values;
    times.reserve(static_cast<qsizetype>(points.size()));
    values.reserve(static_cast<qsizetype>(points.size()));
    for (const auto &point : points) {
      times.push_back(point.time);
      values.push_back(point.value);
    }
    return {{QStringLiteral("times"), times},
            {QStringLiteral("values"), values},
            {QStringLiteral("rawSampleCount"), rawSampleCount}};
  }

private:
  struct BucketRange {
    DisplayExtreme minimum;
    DisplayExtreme maximum;
    bool hasValue = false;
  };
  qsizetype m_sampleCount = 0;
  qsizetype m_bucketCount = 0;
  bool m_finite = true;
  DisplayExtreme m_first;
  DisplayExtreme m_last;
  std::vector<DisplayExtreme> m_all;
  std::vector<BucketRange> m_buckets;
};

struct LoggedSignal {
  QString name;
  QString unit;
  std::size_t column = 0;
  std::size_t otherColumn = 0;
  bool magnitude = false;
  bool angleDegrees = false;
  bool finite = true;
  CsvDisplaySeries display;
};

struct RmsSignal {
  QString name;
  QString unit;
  double scale = 1.0;
  std::array<std::size_t, 3> columns{};
  std::vector<std::array<double, 3>> window;
  std::size_t windowSize = 0;
  double squaredSum = 0.0;
  std::size_t outputCount = 0;
  bool finite = true;
  CsvDisplaySeries display;
};

QString busDisplayName(const CaseSpec &spec, const QString &id) {
  const auto bus =
      std::find_if(spec.buses.cbegin(), spec.buses.cend(),
                   [&id](const BusSpec &entry) { return entry.id == id; });
  return bus == spec.buses.cend()
             ? id
             : (bus->name.isEmpty() ? QStringLiteral("Bus") : bus->name);
}

QString componentDisplayName(const CaseSpec &spec, const QString &id) {
  if (id == spec.sourceId)
    return spec.sourceName.isEmpty() ? QStringLiteral("Grid source")
                                     : spec.sourceName;
  for (std::size_t i = 0; i < spec.lines.size(); ++i) {
    const auto &line = spec.lines[i];
    if (line.id == id)
      return line.name.isEmpty() ? QStringLiteral("Line %1–%2")
                                       .arg(busDisplayName(spec, line.from),
                                            busDisplayName(spec, line.to))
                                 : line.name;
  }
  for (std::size_t i = 0; i < spec.transformers.size(); ++i) {
    const auto &transformer = spec.transformers[i];
    if (transformer.id == id)
      return transformer.name.isEmpty()
                 ? QStringLiteral("Transformer %1–%2")
                       .arg(busDisplayName(spec, transformer.from),
                            busDisplayName(spec, transformer.to))
                 : transformer.name;
  }
  for (std::size_t i = 0; i < spec.loads.size(); ++i) {
    const auto &load = spec.loads[i];
    if (load.id == id)
      return load.name.isEmpty() ? QStringLiteral("Load %1 at %2")
                                       .arg(i + 1)
                                       .arg(busDisplayName(spec, load.bus))
                                 : load.name;
  }
  for (std::size_t i = 0; i < spec.generators.size(); ++i) {
    const auto &generator = spec.generators[i];
    if (generator.id == id)
      return generator.name.isEmpty()
                 ? QStringLiteral("Generator %1 at %2")
                       .arg(i + 1)
                       .arg(busDisplayName(spec, generator.bus))
                 : generator.name;
  }
  for (const auto &source : spec.currentSources)
    if (source.id == id)
      return source.name.isEmpty() ? QStringLiteral("Current source at %1")
                                         .arg(busDisplayName(spec, source.bus))
                                   : source.name;
  for (const auto &sw : spec.switches)
    if (sw.id == id)
      return sw.name.isEmpty() ? QStringLiteral("Switch %1–%2")
                                     .arg(busDisplayName(spec, sw.from),
                                          busDisplayName(spec, sw.to))
                               : sw.name;
  for (const auto &resistor : spec.resistors)
    if (resistor.id == id)
      return !resistor.name.isEmpty()
                 ? resistor.name
                 : (resistor.from.isEmpty()
                        ? QStringLiteral("Resistor at %1")
                              .arg(busDisplayName(spec, resistor.to))
                        : QStringLiteral("Resistor %1–%2")
                              .arg(busDisplayName(spec, resistor.from),
                                   busDisplayName(spec, resistor.to)));
  for (const auto &passive : spec.passives)
    if (passive.id == id)
      return passive.name.isEmpty()
                 ? QStringLiteral("%1 at %2")
                       .arg(passive.kind.contains(QStringLiteral("capacitor"),
                                                  Qt::CaseInsensitive)
                                ? QStringLiteral("Capacitor")
                                : QStringLiteral("Inductor"),
                            busDisplayName(spec, passive.bus))
                 : passive.name;
  for (const auto &shunt : spec.shunts)
    if (shunt.id == id)
      return shunt.name.isEmpty() ? QStringLiteral("Shunt at %1")
                                        .arg(busDisplayName(spec, shunt.bus))
                                  : shunt.name;
  return id;
}

QString humanReadableSignalName(const QString &rawName, const CaseSpec &spec,
                                bool magnitude) {
  QString name = rawName;
  if (name.endsWith(QStringLiteral(".re")) ||
      name.endsWith(QStringLiteral(".im")))
    name.chop(3);
  static const QStringList phases{QStringLiteral("A"), QStringLiteral("B"),
                                  QStringLiteral("C")};
  for (int phase = 0; phase < phases.size(); ++phase) {
    const QString suffix = QStringLiteral("_%1").arg(phase);
    if (name == QStringLiteral("i_") + spec.sourceId + suffix)
      return QStringLiteral("Current from Grid source · phase %1%2")
          .arg(phases[phase],
               magnitude ? QStringLiteral(" magnitude") : QString{});
    if (name == QStringLiteral("voltage") + suffix ||
        name == QStringLiteral("voltage") + suffix + QStringLiteral("_re") ||
        name == QStringLiteral("voltage") + suffix + QStringLiteral("_im"))
      return QStringLiteral("Voltage at %1 · phase %2%3")
          .arg(busDisplayName(spec, spec.plotBus), phases[phase],
               magnitude ? QStringLiteral(" magnitude") : QString{});
    if (name == QStringLiteral("current") + suffix ||
        name == QStringLiteral("current") + suffix + QStringLiteral("_re") ||
        name == QStringLiteral("current") + suffix + QStringLiteral("_im")) {
      const auto line = std::find_if(
          spec.lines.cbegin(), spec.lines.cend(),
          [&spec](const LineSpec &entry) { return entry.id == spec.plotLine; });
      const QString branch = line == spec.lines.cend()
                                 ? QStringLiteral("selected branch")
                                 : componentDisplayName(spec, line->id);
      return QStringLiteral("Current in %1 · phase %2%3")
          .arg(branch, phases[phase],
               magnitude ? QStringLiteral(" magnitude") : QString{});
    }
    for (const auto &bus : spec.buses) {
      const QString stem = QStringLiteral("v_") + bus.id + suffix;
      if (name == stem || name.startsWith(stem + QStringLiteral("_")))
        return QStringLiteral("Voltage at %1 · phase %2%3")
            .arg(busDisplayName(spec, bus.id), phases[phase],
                 magnitude ? QStringLiteral(" magnitude") : QString{});
    }
    const QString currentSuffix = suffix;
    for (const auto &line : spec.lines) {
      const QString stem = QStringLiteral("i_") + line.id + currentSuffix;
      if (name == stem || name.startsWith(stem + QStringLiteral("_")))
        return QStringLiteral("Current in %1 · phase %2%3")
            .arg(componentDisplayName(spec, line.id), phases[phase],
                 magnitude ? QStringLiteral(" magnitude") : QString{});
    }
    for (const auto &transformer : spec.transformers) {
      const QString stem =
          QStringLiteral("i_") + transformer.id + currentSuffix;
      if (name == stem || name.startsWith(stem + QStringLiteral("_")))
        return QStringLiteral("Current in %1 · phase %2%3")
            .arg(componentDisplayName(spec, transformer.id), phases[phase],
                 magnitude ? QStringLiteral(" magnitude") : QString{});
    }
    for (const auto &passive : spec.passives) {
      const QString stem = QStringLiteral("i_") + passive.id + suffix;
      if (name == stem || name.startsWith(stem + QStringLiteral("_")))
        return QStringLiteral("Current through %1 · phase %2%3")
            .arg(componentDisplayName(spec, passive.id), phases[phase],
                 magnitude ? QStringLiteral(" magnitude") : QString{});
    }
    for (const auto &resistor : spec.resistors) {
      const QString stem = QStringLiteral("i_") + resistor.id + suffix;
      if (name == stem || name.startsWith(stem + QStringLiteral("_")))
        return QStringLiteral("Current through %1 · phase %2%3")
            .arg(componentDisplayName(spec, resistor.id), phases[phase],
                 magnitude ? QStringLiteral(" magnitude") : QString{});
    }
    for (const auto &sw : spec.switches) {
      const QString stem = QStringLiteral("i_") + sw.id + suffix;
      if (name == stem || name.startsWith(stem + QStringLiteral("_")))
        return QStringLiteral("Current through %1 · phase %2%3")
            .arg(componentDisplayName(spec, sw.id), phases[phase],
                 magnitude ? QStringLiteral(" magnitude") : QString{});
    }
    for (const auto &shunt : spec.shunts) {
      const QString stem = QStringLiteral("i_") + shunt.id;
      if (name.startsWith(stem) && name.endsWith(suffix))
        return QStringLiteral("Current through %1 · phase %2%3")
            .arg(componentDisplayName(spec, shunt.id), phases[phase],
                 magnitude ? QStringLiteral(" magnitude") : QString{});
    }
    for (const auto &bus : spec.buses) {
      const QString stem = QStringLiteral("i_") + bus.id + currentSuffix;
      if (name == stem || name.startsWith(stem + QStringLiteral("_")))
        return QStringLiteral("Current at %1 · phase %2%3")
            .arg(busDisplayName(spec, bus.id), phases[phase],
                 magnitude ? QStringLiteral(" magnitude") : QString{});
    }
  }
  for (std::size_t i = 0; i < spec.loads.size(); ++i) {
    const auto &load = spec.loads[i];
    const QString suffix = QString::number(i + 1);
    const QString displayName = componentDisplayName(spec, load.id);
    if (name == QStringLiteral("p_load") + suffix)
      return QStringLiteral("Active power · %1").arg(displayName);
    if (name == QStringLiteral("q_load") + suffix)
      return QStringLiteral("Reactive power · %1").arg(displayName);
  }
  for (const auto &bus : spec.buses)
    if (name == QStringLiteral("v_") + bus.id)
      return QStringLiteral("Voltage at %1").arg(busDisplayName(spec, bus.id));
  for (const auto &load : spec.loads) {
    if (name == QStringLiteral("v_") + load.id ||
        name.startsWith(QStringLiteral("v_") + load.id + QLatin1Char('_')))
      return QStringLiteral("Voltage at %1 · %2")
          .arg(componentDisplayName(spec, load.id),
               busDisplayName(spec, load.bus));
  }
  for (const auto &load : spec.loads)
    if (name == QStringLiteral("i_") + load.id ||
        name.startsWith(QStringLiteral("i_") + load.id + QLatin1Char('_')))
      return QStringLiteral("Current in %1")
          .arg(componentDisplayName(spec, load.id));
  for (const auto &line : spec.lines)
    if (name == QStringLiteral("i_") + line.id ||
        name.startsWith(QStringLiteral("i_") + line.id + QLatin1Char('_')))
      return QStringLiteral("Current in %1")
          .arg(componentDisplayName(spec, line.id));
  for (const auto &transformer : spec.transformers)
    if (name == QStringLiteral("i_") + transformer.id ||
        name.startsWith(QStringLiteral("i_") + transformer.id +
                        QLatin1Char('_')))
      return QStringLiteral("Current in %1")
          .arg(componentDisplayName(spec, transformer.id));
  for (const auto &passive : spec.passives)
    if (name == QStringLiteral("i_") + passive.id ||
        name.startsWith(QStringLiteral("i_") + passive.id + QLatin1Char('_')))
      return QStringLiteral("Current through %1")
          .arg(componentDisplayName(spec, passive.id));
  for (const auto &resistor : spec.resistors)
    if (name == QStringLiteral("i_") + resistor.id ||
        name.startsWith(QStringLiteral("i_") + resistor.id + QLatin1Char('_')))
      return QStringLiteral("Current through %1")
          .arg(componentDisplayName(spec, resistor.id));
  for (const auto &sw : spec.switches)
    if (name == QStringLiteral("i_") + sw.id ||
        name.startsWith(QStringLiteral("i_") + sw.id + QLatin1Char('_')))
      return QStringLiteral("Current through %1")
          .arg(componentDisplayName(spec, sw.id));
  for (const auto &shunt : spec.shunts)
    if (name.startsWith(QStringLiteral("i_") + shunt.id))
      return QStringLiteral("Current through %1")
          .arg(componentDisplayName(spec, shunt.id));
  for (const auto &source : spec.currentSources)
    if (name == QStringLiteral("i_") + source.id ||
        name.startsWith(QStringLiteral("i_") + source.id + QLatin1Char('_')))
      return QStringLiteral("Current from %1")
          .arg(componentDisplayName(spec, source.id));
  for (const auto &load : spec.loads) {
    if (name == QStringLiteral("mechanical_speed_") + load.id)
      return QStringLiteral("Mechanical speed · %1")
          .arg(componentDisplayName(spec, load.id));
    if (name == QStringLiteral("slip_") + load.id)
      return QStringLiteral("Slip · %1")
          .arg(componentDisplayName(spec, load.id));
  }
  for (const auto &generator : spec.generators) {
    const QString displayName = componentDisplayName(spec, generator.id);
    for (int phase = 0; phase < phases.size(); ++phase) {
      const QString stem = QStringLiteral("i_") + generator.id +
                           QStringLiteral("_%1").arg(phase);
      if (name == stem || name.startsWith(stem + QLatin1Char('_')))
        return QStringLiteral("Current from %1 · phase %2%3")
            .arg(displayName, phases[phase],
                 magnitude ? QStringLiteral(" magnitude") : QString{});
    }
    if (name.startsWith(QStringLiteral("i_") + generator.id))
      return QStringLiteral("Current from %1").arg(displayName);
    if (name == QStringLiteral("p_") + generator.id + QStringLiteral("_inst") ||
        name == QStringLiteral("p_") + generator.id)
      return QStringLiteral("Active power · %1").arg(displayName);
    if (name == QStringLiteral("q_") + generator.id + QStringLiteral("_inst") ||
        name == QStringLiteral("q_") + generator.id)
      return QStringLiteral("Reactive power · %1").arg(displayName);
    if (name == QStringLiteral("frequency_") + generator.id)
      return QStringLiteral("Frequency · %1").arg(displayName);
    if (name == QStringLiteral("rotor_speed_pu_") + generator.id)
      return QStringLiteral("Rotor speed · %1").arg(displayName);
    if (name == QStringLiteral("omega_") + generator.id)
      return QStringLiteral("PLL angular speed · %1").arg(displayName);
  }
  for (const auto &bus : spec.buses)
    if (name == QStringLiteral("v_") + bus.id)
      return QStringLiteral("Voltage at %1").arg(busDisplayName(spec, bus.id));
  return rawName;
}

} // namespace

NetworkCsvResults read(const QString &path, const CaseSpec &spec,
                       const QString &mode, Real step) {
  auto split = [](const std::string &row) {
    std::vector<std::string> cells;
    // DPsim's CSV writer uses a comma followed by padding spaces between
    // columns, while the active de_DE locale also uses a comma inside numeric
    // values. Split only on the padded column delimiter so decimal commas do
    // not turn every data row into twice as many cells as its header.
    std::size_t start = 0;
    while (start < row.size()) {
      std::size_t delimiter = row.find(',', start);
      while (delimiter != std::string::npos && delimiter + 1 < row.size() &&
             !std::isspace(static_cast<unsigned char>(row[delimiter + 1])))
        delimiter = row.find(',', delimiter + 1);
      std::string cell =
          row.substr(start, delimiter == std::string::npos ? std::string::npos
                                                           : delimiter - start);
      const auto first = cell.find_first_not_of(" \t\r\n"),
                 last = cell.find_last_not_of(" \t\r\n");
      if (first == std::string::npos) {
        cells.emplace_back();
      } else {
        cell = cell.substr(first, last - first + 1);
        std::replace(cell.begin(), cell.end(), ',', '.');
        cells.push_back(std::move(cell));
      }
      if (delimiter == std::string::npos)
        break;
      start = delimiter + 1;
      while (start < row.size() &&
             std::isspace(static_cast<unsigned char>(row[start])))
        ++start;
    }
    return cells;
  };
  const auto number = [](const std::string &cell) {
    return GuiCsvLineReader::parseNumber(cell);
  };
  GuiCsvLineReader input(path);
  if (!input.open())
    throw std::runtime_error(
        QStringLiteral("Could not open DPsim result CSV: %1")
            .arg(input.errorString())
            .toStdString());
  std::string line;
  if (!input.readLine(line))
    throw std::runtime_error("DPsim result CSV is empty.");
  const std::vector<std::string> headers = split(line);
  const auto columnIndex = [&headers](const QString &name) {
    const auto it =
        std::find(headers.begin(), headers.end(), name.toStdString());
    return it == headers.end()
               ? headers.size()
               : static_cast<std::size_t>(std::distance(headers.begin(), it));
  };
  const std::size_t timeIndex = columnIndex(QStringLiteral("time"));
  const std::size_t voltageIndex =
      columnIndex(QStringLiteral("voltage_0.re")) < headers.size()
          ? columnIndex(QStringLiteral("voltage_0.re"))
          : (columnIndex(QStringLiteral("voltage_0")) < headers.size()
                 ? columnIndex(QStringLiteral("voltage_0"))
                 : columnIndex(QStringLiteral("voltage.re")));
  const std::size_t currentIndex =
      columnIndex(QStringLiteral("current_0.re")) < headers.size()
          ? columnIndex(QStringLiteral("current_0.re"))
          : (columnIndex(QStringLiteral("current_0")) < headers.size()
                 ? columnIndex(QStringLiteral("current_0"))
                 : columnIndex(QStringLiteral("current.re")));
  if (timeIndex >= headers.size())
    throw std::runtime_error("DPsim result CSV is missing the time signal.");

  qsizetype rowCount = 0;
  while (input.readLine(line)) {
    const auto cells = split(line);
    if (cells.size() == headers.size() &&
        std::isfinite(number(cells[timeIndex])) &&
        (voltageIndex >= headers.size() ||
         std::isfinite(number(cells[voltageIndex]))) &&
        (currentIndex >= headers.size() ||
         std::isfinite(number(cells[currentIndex]))))
      ++rowCount;
  }
  if (rowCount == 0)
    throw std::runtime_error("DPsim completed without finite result samples.");

  std::vector<LoggedSignal> loggedSignals;
  QSet<QString> consumed;
  for (std::size_t column = 0; column < headers.size(); ++column) {
    if (column == timeIndex)
      continue;
    const QString name = QString::fromStdString(headers[column]);
    if (consumed.contains(name))
      continue;
    const bool voltageValue = name.startsWith(QStringLiteral("v_")) ||
                              name.startsWith(QStringLiteral("voltage"));
    const bool currentValue = name.startsWith(QStringLiteral("i_")) ||
                              name.startsWith(QStringLiteral("current"));
    if ((voltageValue && !spec.logBusVoltages) ||
        (currentValue && !spec.logComponentCurrents))
      continue;
    QString phaseStem = name;
    if (phaseStem.endsWith(QStringLiteral(".re")) ||
        phaseStem.endsWith(QStringLiteral(".im")))
      phaseStem.chop(3);
    const bool phaseValue = phaseStem.endsWith(QStringLiteral("_0")) ||
                            phaseStem.endsWith(QStringLiteral("_1")) ||
                            phaseStem.endsWith(QStringLiteral("_2"));
    const bool voltagePhaseValue =
        phaseValue && (name.startsWith(QStringLiteral("v_")) ||
                       name.startsWith(QStringLiteral("voltage_")));
    const bool currentPhaseValue =
        phaseValue && (name.startsWith(QStringLiteral("i_")) ||
                       name.startsWith(QStringLiteral("current_")));
    if (phaseValue && ((voltagePhaseValue && !spec.logVoltagePhases) ||
                       (currentPhaseValue && !spec.logCurrentPhases)))
      continue;
    const bool powerValue = name.startsWith(QStringLiteral("p_")) ||
                            name.startsWith(QStringLiteral("q_")) ||
                            name.startsWith(QStringLiteral("active_power")) ||
                            name.startsWith(QStringLiteral("reactive_power"));
    if (powerValue && !spec.logPower)
      continue;
    const bool controllerStateValue =
        name.startsWith(QStringLiteral("controller_")) ||
        name.startsWith(QStringLiteral("state_"));
    if (controllerStateValue && !spec.logControllerStates)
      continue;
    const bool deviceStateValue =
        name.startsWith(QStringLiteral("frequency_")) ||
        name.startsWith(QStringLiteral("rotor_")) ||
        name.startsWith(QStringLiteral("mechanical_speed_")) ||
        name.startsWith(QStringLiteral("slip_")) ||
        name.startsWith(QStringLiteral("omega_")) ||
        name.startsWith(QStringLiteral("angle_")) ||
        name.startsWith(QStringLiteral("voltage_magnitude_"));
    if (deviceStateValue && !spec.logDeviceState)
      continue;
    QString label = name;
    QString unit;
    bool magnitude = false;
    bool addPhaseAngle = false;
    std::size_t otherColumn = column;
    if (name.endsWith(QStringLiteral(".re"))) {
      const QString otherName =
          name.left(name.size() - 3) + QStringLiteral(".im");
      const auto found =
          std::find(headers.begin(), headers.end(), otherName.toStdString());
      if (found != headers.end()) {
        magnitude = true;
        addPhaseAngle = mode == QStringLiteral("DP") &&
                        (name.startsWith(QStringLiteral("v_")) ||
                         name.startsWith(QStringLiteral("voltage")));
        otherColumn = static_cast<std::size_t>(found - headers.begin());
        consumed.insert(otherName);
        label = name.left(name.size() - 3) + QStringLiteral(" magnitude");
      }
    } else if (name.endsWith(QStringLiteral(".im")) &&
               std::find(headers.begin(), headers.end(),
                         (name.left(name.size() - 3) + QStringLiteral(".re"))
                             .toStdString()) != headers.end()) {
      continue;
    }
    if (name.startsWith(QStringLiteral("v_")) ||
        name.startsWith(QStringLiteral("voltage")))
      unit = QStringLiteral("V");
    else if (name.startsWith(QStringLiteral("i_")) ||
             name.startsWith(QStringLiteral("current")))
      unit = QStringLiteral("A");
    else if (name.startsWith(QStringLiteral("p_")))
      unit = QStringLiteral("W");
    else if (name.startsWith(QStringLiteral("q_")))
      unit = QStringLiteral("var");
    else if (name.startsWith(QStringLiteral("mechanical_speed_")))
      unit = QStringLiteral("rad/s");
    else if (name.startsWith(QStringLiteral("omega_")))
      unit = QStringLiteral("rad/s");
    else if (name.startsWith(QStringLiteral("rotor_speed_pu_")) ||
             name.startsWith(QStringLiteral("slip_")))
      unit = QStringLiteral("pu");
    else if (name.startsWith(QStringLiteral("frequency_")))
      unit = QStringLiteral("Hz");
    label = humanReadableSignalName(name, spec, magnitude);
    LoggedSignal signal;
    signal.name = label;
    signal.unit = unit;
    signal.column = column;
    signal.otherColumn = otherColumn;
    signal.magnitude = magnitude;
    signal.display = CsvDisplaySeries(rowCount);
    loggedSignals.push_back(std::move(signal));
    if (addPhaseAngle) {
      LoggedSignal angleSignal;
      angleSignal.name = humanReadableSignalName(name, spec, true);
      const QString magnitudeSuffix = QStringLiteral(" magnitude");
      if (angleSignal.name.endsWith(magnitudeSuffix))
        angleSignal.name.chop(magnitudeSuffix.size());
      angleSignal.name += QStringLiteral(" angle");
      angleSignal.unit = QStringLiteral("deg");
      angleSignal.column = column;
      angleSignal.otherColumn = otherColumn;
      angleSignal.angleDegrees = true;
      angleSignal.display = CsvDisplaySeries(rowCount);
      loggedSignals.push_back(std::move(angleSignal));
    }
    consumed.insert(name);
  }

  QStringList pColumns, qColumns;
  for (std::size_t i = 0; i < spec.loads.size(); ++i) {
    const QString suffix = QString::number(i + 1);
    const bool eventMakesPq =
        spec.loads[i].modelKind.isEmpty() &&
        std::any_of(spec.events.cbegin(), spec.events.cend(),
                    [&spec, i](const EventSpec &event) {
                      return event.target == spec.loads[i].id &&
                             event.type != QStringLiteral("switch");
                    });
    const bool isPqLoad =
        spec.loads[i].modelKind == QStringLiteral("pq-load") ||
        spec.loads[i].modelKind == QStringLiteral("rx-load") ||
        spec.loads[i].modelKind == QStringLiteral("ssn-impedance-load") ||
        spec.loads[i].modelKind == QStringLiteral("ssn-induction-motor") ||
        eventMakesPq;
    const bool matrixLoad = mode == QStringLiteral("EMT") && !isPqLoad;
    if (matrixLoad) {
      for (int phase = 0; phase < 3; ++phase) {
        const auto diagonal = QStringLiteral("_%1_%1").arg(phase);
        pColumns.push_back("p_load" + suffix + diagonal);
        qColumns.push_back("q_load" + suffix + diagonal);
      }
    } else {
      pColumns.push_back("p_load" + suffix);
      qColumns.push_back("q_load" + suffix);
    }
  }
  const auto columnIndices = [&columnIndex,
                              &headers](const QStringList &names) {
    std::vector<std::size_t> indices;
    indices.reserve(static_cast<std::size_t>(names.size()));
    for (const auto &name : names) {
      const std::size_t index = columnIndex(name);
      if (index >= headers.size())
        throw std::runtime_error(
            ("DPsim output is missing " + name).toStdString());
      indices.push_back(index);
    }
    return indices;
  };
  const auto sumColumns = [](const std::vector<double> &row,
                             const std::vector<std::size_t> &indices) {
    double total = 0.0;
    for (const std::size_t index : indices)
      total += row[index];
    return total;
  };
  const auto pIndices =
      spec.logPower ? columnIndices(pColumns) : std::vector<std::size_t>{};
  const auto qIndices =
      spec.logPower ? columnIndices(qColumns) : std::vector<std::size_t>{};
  const std::size_t voltageImaginaryIndex =
      columnIndex(QStringLiteral("voltage_0.im")) < headers.size()
          ? columnIndex(QStringLiteral("voltage_0.im"))
          : columnIndex(QStringLiteral("voltage.im"));
  const std::size_t currentImaginaryIndex =
      columnIndex(QStringLiteral("current_0.im")) < headers.size()
          ? columnIndex(QStringLiteral("current_0.im"))
          : columnIndex(QStringLiteral("current.im"));
  // The GUI's Frequency result is a measured dynamic quantity. Choose the
  // first generator whose SSN model logs frequency in Hz; nominal system
  // frequency is configuration, not a measurement.
  std::size_t frequencyIndex = headers.size();
  for (const auto &generator : spec.generators) {
    const std::size_t candidate =
        columnIndex(QStringLiteral("frequency_%1").arg(generator.id));
    if (candidate < headers.size()) {
      frequencyIndex = candidate;
      break;
    }
  }

  std::vector<RmsSignal> rmsSignals;
  if (mode == QStringLiteral("EMT") && step > 0.0 && spec.frequency > 0.0 &&
      ((spec.logBusVoltages && spec.logVoltageRms) ||
       (spec.logComponentCurrents && spec.logCurrentRms))) {
    const std::size_t windowSize = static_cast<std::size_t>(
        std::llround(1.0 / (static_cast<double>(spec.frequency) * step)));
    if (windowSize >= 2 && static_cast<qsizetype>(windowSize) <= rowCount) {
      const auto appendRms = [&](const QString &base, const QString &label,
                                 const QString &unit, double scale) {
        RmsSignal signal;
        signal.name = label;
        signal.unit = unit;
        signal.scale = scale;
        signal.windowSize = windowSize;
        signal.window.resize(windowSize);
        signal.display =
            CsvDisplaySeries(rowCount - static_cast<qsizetype>(windowSize) + 1);
        for (std::size_t phase = 0; phase < 3; ++phase) {
          const std::size_t index =
              columnIndex(base + QLatin1Char('_') + QString::number(phase));
          signal.columns[phase] = index;
          if (index >= headers.size())
            return;
        }
        rmsSignals.push_back(std::move(signal));
      };
      if (spec.logBusVoltages && spec.logVoltageRms) {
        for (const auto &bus : spec.buses) {
          if (bus.nominalVoltage <= 0.0)
            continue;
          const auto trailingNumber = [](const QString &text) {
            qsizetype start = text.size();
            while (start > 0 && text.at(start - 1).isDigit())
              --start;
            bool ok = false;
            const int value = text.mid(start).toInt(&ok);
            return ok ? value : 0;
          };
          const int nodeNumber =
              trailingNumber(bus.id) > 0
                  ? trailingNumber(bus.id)
                  : static_cast<int>(&bus - spec.buses.data()) + 1;
          const QString base = QStringLiteral("v_%1").arg(bus.id);
          appendRms(
              base,
              QStringLiteral("Voltage RMS · pu · Node %1").arg(nodeNumber),
              QStringLiteral("pu"), bus.nominalVoltage / std::sqrt(3.0));
        }
      }
      if (spec.logComponentCurrents && spec.logCurrentRms) {
        for (std::size_t column = 0; column < headers.size(); ++column) {
          const QString header = QString::fromStdString(headers[column]);
          if (!header.startsWith(QStringLiteral("i_")) ||
              !header.endsWith(QStringLiteral("_0")))
            continue;
          const QString base = header.left(header.size() - 2);
          appendRms(base,
                    QStringLiteral("Current RMS · A · %1")
                        .arg(humanReadableSignalName(header, spec, false)),
                    QStringLiteral("A"), 1.0);
        }
      }
    }
  }

  NetworkCsvResults result;
  result.sampleCount = rowCount;
  result.time.reserve(rowCount);
  result.voltage.reserve(rowCount);
  result.current.reserve(rowCount);
  result.activePower.reserve(rowCount);
  result.reactivePower.reserve(rowCount);
  result.frequency.reserve(rowCount);
  if (!input.rewind() || !input.readLine(line))
    throw std::runtime_error("DPsim result CSV could not be rewound.");
  std::vector<double> row(headers.size());
  qsizetype sampleIndex = 0;
  while (input.readLine(line)) {
    const auto cells = split(line);
    if (cells.size() != headers.size())
      continue;
    for (std::size_t column = 0; column < cells.size(); ++column)
      row[column] = number(cells[column]);
    const double time = row[timeIndex];
    if (!std::isfinite(time) ||
        (voltageIndex < headers.size() && !std::isfinite(row[voltageIndex])) ||
        (currentIndex < headers.size() && !std::isfinite(row[currentIndex])))
      continue;

    result.time.push_back(time);
    double voltage = voltageIndex < headers.size() ? row[voltageIndex] : 0.0;
    double current = currentIndex < headers.size() ? row[currentIndex] : 0.0;
    if (mode == QStringLiteral("DP")) {
      if (voltageIndex < headers.size() &&
          voltageImaginaryIndex < headers.size())
        voltage = std::hypot(voltage, row[voltageImaginaryIndex]);
      if (currentIndex < headers.size() &&
          currentImaginaryIndex < headers.size())
        current = std::hypot(current, row[currentImaginaryIndex]);
    }
    if (voltageIndex < headers.size())
      result.voltage.push_back(voltage);
    if (currentIndex < headers.size())
      result.current.push_back(current);
    if (!pIndices.empty())
      result.activePower.push_back(sumColumns(row, pIndices) / 1e6);
    if (!qIndices.empty())
      result.reactivePower.push_back(sumColumns(row, qIndices) / 1e6);
    if (spec.logDeviceState && frequencyIndex < headers.size())
      result.frequency.push_back(row[frequencyIndex]);

    for (auto &signal : loggedSignals) {
      const double value =
          signal.angleDegrees
              ? std::atan2(row[signal.otherColumn], row[signal.column]) *
                    180.0 / std::acos(-1.0)
              : (signal.magnitude
                     ? std::hypot(row[signal.column], row[signal.otherColumn])
                     : row[signal.column]);
      if (!std::isfinite(value)) {
        signal.finite = false;
        continue;
      }
      signal.display.add(sampleIndex, time, value);
    }

    for (auto &signal : rmsSignals) {
      double sampleSquaredSum = 0.0;
      for (std::size_t phase = 0; phase < 3; ++phase) {
        const double value = row[signal.columns[phase]];
        sampleSquaredSum += value * value;
      }
      const std::size_t windowIndex =
          static_cast<std::size_t>(sampleIndex) % signal.windowSize;
      auto &sampleValues = signal.window[windowIndex];
      if (sampleIndex >= static_cast<qsizetype>(signal.windowSize))
        for (const double value : sampleValues)
          signal.squaredSum -= value * value;
      for (std::size_t phase = 0; phase < 3; ++phase)
        sampleValues[phase] = row[signal.columns[phase]];
      signal.squaredSum += sampleSquaredSum;
      if (sampleIndex + 1 >= static_cast<qsizetype>(signal.windowSize)) {
        const double phaseRms = std::sqrt(
            std::max(0.0, signal.squaredSum /
                              (3.0 * static_cast<double>(signal.windowSize))));
        const double scaledRms = phaseRms / signal.scale;
        if (!std::isfinite(scaledRms))
          signal.finite = false;
        else
          signal.display.add(signal.outputCount, time, scaledRms);
        ++signal.outputCount;
      }
    }
    ++sampleIndex;
  }
  if (sampleIndex != rowCount)
    throw std::runtime_error(
        "DPsim result CSV changed while it was being read.");

  QVariantList plotSeries;
  for (const auto &signal : loggedSignals) {
    if (!signal.finite || !signal.display.finite())
      continue;
    QVariantMap entry = signal.display.toVariantMap(rowCount);
    entry.insert(QStringLiteral("name"), signal.name);
    entry.insert(QStringLiteral("unit"), signal.unit);
    plotSeries.push_back(entry);
  }
  for (std::size_t i = 0; i < rmsSignals.size(); ++i) {
    const auto &signal = rmsSignals[i];
    if (!signal.finite || !signal.display.finite())
      continue;
    QVariantMap entry =
        signal.display.toVariantMap(static_cast<qsizetype>(signal.outputCount));
    entry.insert(QStringLiteral("name"), signal.name);
    entry.insert(QStringLiteral("unit"), signal.unit);
    plotSeries.push_back(entry);
  }
  result.plotSeries = plotSeries;
  return result;
}

} // namespace GuiNetworkResults
