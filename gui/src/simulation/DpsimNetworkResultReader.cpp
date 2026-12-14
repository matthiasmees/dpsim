// SPDX-License-Identifier: MPL-2.0

#include "DpsimNetworkResultReader.h"

#include "DpsimNetworkSignalNaming.h"

#include "GuiSignalMetadata.h"

#include "GuiCsvLineReader.h"

#include <QHash>
#include <QSet>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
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
  double scale = 1.0;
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
  double lastScaledValue = 0.0;
  bool combinedPhaseMagnitude = false;
  bool instantaneousPhaseMagnitude = false;
  std::vector<double> timeHistory;
  bool finite = true;
  CsvDisplaySeries display;
};

struct MeasuredPowerSignal {
  QString name;
  QString unit;
  double scale = 1.0;
  std::array<std::array<std::size_t, 4>, 3> columns{};
  std::size_t phaseCount = 1;
  std::size_t windowSize = 1;
  std::size_t outputWarmup = 1;
  std::size_t delaySamples = 0;
  std::size_t outputCount = 0;
  std::vector<std::array<double, 2>> window;
  std::vector<std::array<double, 3>> currentHistory;
  double sum = 0.0;
  bool reactive = false;
  bool finite = true;
  CsvDisplaySeries display;
};

struct DerivedSignal {
  QString name;
  QString unit;
  std::array<std::array<std::size_t, 2>, 3> columns{};
  double scale = 1.0;
  bool finite = true;
  CsvDisplaySeries display;
};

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
  const SignalNameIndex signalNames(spec);
  QHash<QString, std::size_t> headerColumns;
  headerColumns.reserve(static_cast<qsizetype>(headers.size()));
  for (std::size_t index = 0; index < headers.size(); ++index) {
    const QString name = QString::fromStdString(headers[index]);
    if (!headerColumns.contains(name))
      headerColumns.insert(name, index);
  }
  const auto columnIndex = [&headers, &headerColumns](const QString &name) {
    return headerColumns.value(name, headers.size());
  };
  const std::size_t timeIndex = columnIndex(QStringLiteral("time"));
  const bool dcMode =
      mode == QStringLiteral("EMT-DC") || mode == QStringLiteral("DP-DC");
  const std::size_t voltageIndex =
      (mode == QStringLiteral("EMT-DC") || mode == QStringLiteral("DP-DC"))
          ? (mode == QStringLiteral("EMT-DC")
                 ? columnIndex(QStringLiteral("voltage"))
                 : (columnIndex(QStringLiteral("voltage_0.re")) < headers.size()
                        ? columnIndex(QStringLiteral("voltage_0.re"))
                        : (columnIndex(QStringLiteral("voltage_0")) <
                                   headers.size()
                               ? columnIndex(QStringLiteral("voltage_0"))
                               : columnIndex(QStringLiteral("voltage.re")))))
          : (columnIndex(QStringLiteral("voltage_0.re")) < headers.size()
                 ? columnIndex(QStringLiteral("voltage_0.re"))
                 : (columnIndex(QStringLiteral("voltage_0")) < headers.size()
                        ? columnIndex(QStringLiteral("voltage_0"))
                        : columnIndex(QStringLiteral("voltage.re"))));
  const std::size_t currentIndex =
      (mode == QStringLiteral("EMT-DC") || mode == QStringLiteral("DP-DC"))
          ? (mode == QStringLiteral("EMT-DC")
                 ? columnIndex(QStringLiteral("current"))
                 : (columnIndex(QStringLiteral("current_0.re")) < headers.size()
                        ? columnIndex(QStringLiteral("current_0.re"))
                        : (columnIndex(QStringLiteral("current_0")) <
                                   headers.size()
                               ? columnIndex(QStringLiteral("current_0"))
                               : columnIndex(QStringLiteral("current.re")))))
          : (columnIndex(QStringLiteral("current_0.re")) < headers.size()
                 ? columnIndex(QStringLiteral("current_0.re"))
                 : (columnIndex(QStringLiteral("current_0")) < headers.size()
                        ? columnIndex(QStringLiteral("current_0"))
                        : columnIndex(QStringLiteral("current.re"))));
  if (timeIndex >= headers.size())
    throw std::runtime_error("DPsim result CSV is missing the time signal.");

  const auto hasValidSampleColumns = [&](const std::string &row) {
    std::size_t column = 0;
    std::size_t start = 0;
    bool finiteTime = false;
    bool finiteVoltage = voltageIndex >= headers.size();
    bool finiteCurrent = currentIndex >= headers.size();
    while (start < row.size()) {
      std::size_t delimiter = row.find(',', start);
      while (delimiter != std::string::npos && delimiter + 1 < row.size() &&
             !std::isspace(static_cast<unsigned char>(row[delimiter + 1])))
        delimiter = row.find(',', delimiter + 1);
      const std::size_t end =
          delimiter == std::string::npos ? row.size() : delimiter;
      if (column == timeIndex || column == voltageIndex ||
          column == currentIndex) {
        const std::size_t first = row.find_first_not_of(" \t\r\n", start);
        if (first == std::string::npos || first >= end)
          return false;
        const std::size_t last = row.find_last_not_of(" \t\r\n", end - 1);
        if (last == std::string::npos || last < first)
          return false;
        std::string cell = row.substr(first, last - first + 1);
        std::replace(cell.begin(), cell.end(), ',', '.');
        const bool finiteValue = std::isfinite(number(cell));
        if (column == timeIndex)
          finiteTime = finiteValue;
        if (column == voltageIndex)
          finiteVoltage = finiteValue;
        if (column == currentIndex)
          finiteCurrent = finiteValue;
      }
      ++column;
      if (delimiter == std::string::npos)
        break;
      start = delimiter + 1;
      while (start < row.size() &&
             std::isspace(static_cast<unsigned char>(row[start])))
        ++start;
    }
    return column == headers.size() && finiteTime && finiteVoltage &&
           finiteCurrent;
  };

  qsizetype rowCount = 0;
  while (input.readLine(line))
    if (hasValidSampleColumns(line))
      ++rowCount;
  if (rowCount == 0)
    throw std::runtime_error("DPsim completed without finite result samples.");

  std::vector<LoggedSignal> loggedSignals;
  QSet<QString> consumed;
  const bool componentCurrentIsLogged =
      spec.logComponentCurrents &&
      std::any_of(headers.begin(), headers.end(), [](const std::string &name) {
        const bool component = name.compare(0, 2, "i_") == 0;
        const bool phaseZero =
            (name.size() >= 2 && name.compare(name.size() - 2, 2, "_0") == 0) ||
            (name.size() >= 5 &&
             name.compare(name.size() - 5, 5, "_0.re") == 0);
        return component && phaseZero;
      });
  for (std::size_t column = 0; column < headers.size(); ++column) {
    if (column == timeIndex)
      continue;
    const QString name = QString::fromStdString(headers[column]);
    if (name.startsWith(QStringLiteral("measure_")))
      continue;
    // The selected-bus alias duplicates the corresponding v_<bus> phase
    // signals logged below. Keep the per-bus signal as the single picker row.
    if (spec.logBusVoltages && name.startsWith(QStringLiteral("voltage")))
      continue;
    // DP/EMT runners also log a convenient `current` alias for the selected
    // line. The per-component i_<id> channels are the canonical signals.
    if (componentCurrentIsLogged &&
        (name == QStringLiteral("current") ||
         name.startsWith(QStringLiteral("current_"))))
      continue;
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
    const bool phaseValue =
        !dcMode && (phaseStem.endsWith(QStringLiteral("_0")) ||
                    phaseStem.endsWith(QStringLiteral("_1")) ||
                    phaseStem.endsWith(QStringLiteral("_2")));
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
      const std::size_t pairedColumn = columnIndex(otherName);
      if (pairedColumn < headers.size()) {
        magnitude = true;
        addPhaseAngle = mode == QStringLiteral("DP") &&
                        (name.startsWith(QStringLiteral("v_")) ||
                         name.startsWith(QStringLiteral("voltage")));
        otherColumn = pairedColumn;
        consumed.insert(otherName);
        label = name.left(name.size() - 3) + QStringLiteral(" magnitude");
      }
    } else if (name.endsWith(QStringLiteral(".im")) &&
               columnIndex(name.left(name.size() - 3) + QStringLiteral(".re")) <
                   headers.size()) {
      continue;
    }
    unit = GuiSignalMetadata::unitForSignal(name, mode);
    QString displayName = name;
    if (dcMode) {
      // DC SSN attributes are scalar, but DPsim's CSV writer can still suffix
      // the single scalar cell with `_0` (or `_0.re` for complex storage).
      // Do not present that storage index as a three-phase channel.
      if (displayName.endsWith(QStringLiteral(".re")) ||
          displayName.endsWith(QStringLiteral(".im")))
        displayName.chop(3);
      for (const QString &scalarIndex :
           {QStringLiteral("_0"), QStringLiteral("_1"), QStringLiteral("_2")}) {
        if (displayName.endsWith(scalarIndex)) {
          displayName.chop(scalarIndex.size());
          break;
        }
      }
    }
    label = signalNames.humanReadableSignalName(displayName, magnitude);
    if (!dcMode && spec.logCurrentPhases && !magnitude &&
        name.startsWith(QStringLiteral("i_"))) {
      const auto scalarLoad =
          std::find_if(spec.loads.cbegin(), spec.loads.cend(),
                       [&name](const LoadSpec &load) {
                         return name == QStringLiteral("i_") + load.id;
                       });
      if (scalarLoad != spec.loads.cend())
        label += QStringLiteral(" · phase A");
    }
    if (powerValue && !label.startsWith(QStringLiteral("Measured ")) &&
        !label.endsWith(QStringLiteral(" · setpoint"))) {
      label[0] = label.at(0).toLower();
      label.prepend(QStringLiteral("Measured "));
    }
    LoggedSignal signal;
    signal.name = label;
    signal.unit = unit;
    signal.column = column;
    signal.otherColumn = otherColumn;
    signal.magnitude = magnitude;
    signal.display = CsvDisplaySeries(rowCount);
    if (powerValue && spec.basePower > 0.0) {
      LoggedSignal perUnit;
      perUnit.name = label + QStringLiteral(" · pu");
      perUnit.unit = QStringLiteral("pu");
      perUnit.scale = spec.basePower;
      perUnit.column = column;
      perUnit.otherColumn = otherColumn;
      perUnit.magnitude = magnitude;
      perUnit.display = CsvDisplaySeries(rowCount);
      loggedSignals.push_back(std::move(perUnit));
    }
    loggedSignals.push_back(std::move(signal));
    if (addPhaseAngle) {
      LoggedSignal angleSignal;
      angleSignal.name = signalNames.humanReadableSignalName(name, true);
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
    const bool measuredMotor =
        spec.loads[i].modelKind == QStringLiteral("ssn-induction-motor");
    if (measuredMotor && !spec.logPowerMeasurements)
      continue;
    if (!measuredMotor && !spec.logPowerSetpoints)
      continue;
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
  const auto pIndices = (spec.logPowerSetpoints ? columnIndices(pColumns)
                                                : std::vector<std::size_t>{});
  const auto qIndices = (spec.logPowerSetpoints ? columnIndices(qColumns)
                                                : std::vector<std::size_t>{});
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
  std::vector<MeasuredPowerSignal> measuredPowerSignals;
  if (spec.logPowerMeasurements) {
    std::vector<std::pair<QString, QString>> measurementTargets;
    measurementTargets.reserve(spec.loads.size() + spec.generators.size());
    for (std::size_t loadIndex = 0; loadIndex < spec.loads.size(); ++loadIndex)
      measurementTargets.emplace_back(
          QStringLiteral("load%1").arg(loadIndex + 1),
          signalNames.componentDisplayName(spec.loads[loadIndex].id));
    for (const auto &generator : spec.generators)
      measurementTargets.emplace_back(
          QStringLiteral("gen_") + generator.id,
          signalNames.componentDisplayName(generator.id));
    for (const auto &target : measurementTargets) {
      const QString &suffix = target.first;
      const QString &component = target.second;
      MeasuredPowerSignal active, reactive;
      active.name = QStringLiteral("Measured active power · %1").arg(component);
      active.unit = QStringLiteral("W");
      reactive.name =
          QStringLiteral("Measured reactive power · %1").arg(component);
      reactive.unit = QStringLiteral("var");
      reactive.reactive = true;
      active.window.resize(1);
      reactive.window.resize(1);
      bool available = true;
      QStringList voltageNames, currentNames;
      const auto appendPhaseColumns = [&](bool complexColumns) {
        QStringList candidateVoltages, candidateCurrents;
        for (int phase = 0; phase < 3; ++phase) {
          const QString phaseBase =
              QStringLiteral("measure_v_%1_%2").arg(suffix).arg(phase);
          const QString currentBase =
              QStringLiteral("measure_i_%1_%2").arg(suffix).arg(phase);
          const QString valueSuffix =
              complexColumns ? QStringLiteral(".re") : QString{};
          if (columnIndex(phaseBase + valueSuffix) >= headers.size() ||
              columnIndex(currentBase + valueSuffix) >= headers.size()) {
            candidateVoltages.clear();
            candidateCurrents.clear();
            return false;
          }
          candidateVoltages.push_back(phaseBase);
          candidateCurrents.push_back(currentBase);
        }
        voltageNames = candidateVoltages;
        currentNames = candidateCurrents;
        return true;
      };
      // DP logs complex phase phasors (.re/.im); EMT logs three real
      // instantaneous phase channels. Prefer the phase-resolved representation
      // in either domain before falling back to the scalar balanced-load form.
      if (mode == QStringLiteral("EMT"))
        appendPhaseColumns(false);
      if (voltageNames.isEmpty())
        appendPhaseColumns(true);
      if (voltageNames.isEmpty()) {
        voltageNames << QStringLiteral("measure_v_") + suffix;
        currentNames << QStringLiteral("measure_i_") + suffix;
      }
      active.phaseCount = reactive.phaseCount =
          static_cast<std::size_t>(voltageNames.size());
      for (std::size_t phase = 0; phase < active.phaseCount; ++phase) {
        const QString vBase = voltageNames.at(static_cast<qsizetype>(phase));
        const QString iBase = currentNames.at(static_cast<qsizetype>(phase));
        const auto vr = columnIndex(vBase + QStringLiteral(".re"));
        const auto vi = columnIndex(vBase + QStringLiteral(".im"));
        const auto ir = columnIndex(iBase + QStringLiteral(".re"));
        const auto ii = columnIndex(iBase + QStringLiteral(".im"));
        const auto vs = columnIndex(vBase);
        const auto is = columnIndex(iBase);
        if (vr < headers.size() && vi < headers.size() && ir < headers.size() &&
            ii < headers.size()) {
          active.columns[phase] = reactive.columns[phase] = {vr, vi, ir, ii};
        } else if (vs < headers.size() && is < headers.size()) {
          active.columns[phase] = reactive.columns[phase] = {
              vs, headers.size(), is, headers.size()};
        } else {
          available = false;
          break;
        }
      }
      if (!available)
        continue;
      active.display = CsvDisplaySeries(rowCount);
      reactive.display = CsvDisplaySeries(rowCount);
      if (mode == QStringLiteral("EMT")) {
        const auto cycle = static_cast<std::size_t>(std::max<long long>(
            2,
            std::llround(1.0 / (static_cast<double>(spec.frequency) * step))));
        const std::size_t sampleCount = static_cast<std::size_t>(rowCount);
        active.windowSize = std::min(cycle, sampleCount);
        active.outputWarmup = active.windowSize;
        // The quarter-cycle phase shift and the averaging window both consume
        // startup samples. Keep at least two output points even when an
        // imported model's nominal frequency does not match the sampled
        // waveform closely enough for a full-cycle window to fit in the run.
        const std::size_t maximumDelay =
            sampleCount > 3 ? (sampleCount - 2) / 2 : 0;
        reactive.delaySamples = std::min(cycle / 4, maximumDelay);
        const std::size_t maximumWindow =
            sampleCount > reactive.delaySamples + 1
                ? sampleCount - reactive.delaySamples - 1
                : 1;
        reactive.windowSize = std::min(cycle, maximumWindow);
        reactive.outputWarmup = reactive.delaySamples + reactive.windowSize;
        active.window.resize(active.windowSize);
        reactive.window.resize(reactive.windowSize);
        reactive.currentHistory.resize(reactive.delaySamples + 1);
        active.display = CsvDisplaySeries(
            rowCount - static_cast<qsizetype>(active.outputWarmup) + 1);
        reactive.display = CsvDisplaySeries(
            rowCount - static_cast<qsizetype>(reactive.outputWarmup) + 1);
      }
      if (spec.basePower > 0.0) {
        MeasuredPowerSignal activePerUnit = active;
        activePerUnit.name = active.name + QStringLiteral(" · pu");
        activePerUnit.unit = QStringLiteral("pu");
        activePerUnit.scale = spec.basePower;
        MeasuredPowerSignal reactivePerUnit = reactive;
        reactivePerUnit.name = reactive.name + QStringLiteral(" · pu");
        reactivePerUnit.unit = QStringLiteral("pu");
        reactivePerUnit.scale = spec.basePower;
        measuredPowerSignals.push_back(std::move(activePerUnit));
        measuredPowerSignals.push_back(std::move(reactivePerUnit));
      }
      measuredPowerSignals.push_back(std::move(active));
      measuredPowerSignals.push_back(std::move(reactive));
    }
  }
  std::vector<DerivedSignal> dpVoltageRmsSignals;
  if (mode == QStringLiteral("DP") && spec.logBusVoltages &&
      spec.logVoltageRms) {
    dpVoltageRmsSignals.reserve(spec.buses.size());
    for (std::size_t busIndex = 0; busIndex < spec.buses.size(); ++busIndex) {
      const auto &bus = spec.buses[busIndex];
      if (bus.nominalVoltage <= 0.0)
        continue;
      DerivedSignal signal;
      // The per-run node index is unique even when imported CIM bus names
      // repeat (for example, two terminals both called "BE_PCC1").
      const int nodeNumber = static_cast<int>(busIndex + 1);
      signal.name =
          QStringLiteral("Voltage RMS · pu · Node %1").arg(nodeNumber);
      signal.unit = QStringLiteral("pu");
      signal.scale = bus.nominalVoltage * std::sqrt(2.0 / 3.0);
      signal.display = CsvDisplaySeries(rowCount);
      bool columnsAvailable = true;
      for (std::size_t phase = 0; phase < 3; ++phase) {
        const QString base = QStringLiteral("v_%1_%2").arg(bus.id).arg(phase);
        const auto real = columnIndex(base + QStringLiteral(".re"));
        const auto imaginary = columnIndex(base + QStringLiteral(".im"));
        if (real >= headers.size() || imaginary >= headers.size()) {
          columnsAvailable = false;
          break;
        }
        signal.columns[phase] = {real, imaginary};
      }
      if (columnsAvailable)
        dpVoltageRmsSignals.push_back(std::move(signal));
      if (columnsAvailable) {
        DerivedSignal magnitude;
        magnitude.name =
            QStringLiteral("Voltage RMS · V · Node %1").arg(nodeNumber);
        magnitude.unit = QStringLiteral("V");
        magnitude.scale = std::sqrt(2.0 / 3.0);
        magnitude.columns = dpVoltageRmsSignals.back().columns;
        magnitude.display = CsvDisplaySeries(rowCount);
        dpVoltageRmsSignals.push_back(std::move(magnitude));
      }
    }
    for (const auto &load : spec.loads) {
      const double nominalVoltage = nominalVoltageForBus(spec, load.bus);
      if (nominalVoltage <= 0.0)
        continue;
      QString base = QStringLiteral("v_%1").arg(load.id);
      if (columnIndex(base + QStringLiteral(".re")) >= headers.size() &&
          !load.name.isEmpty())
        base = QStringLiteral("v_%1").arg(load.name);
      const QString component =
          signalNames.humanReadableSignalName(base, false);
      DerivedSignal perUnit;
      perUnit.name = QStringLiteral("Voltage RMS · pu · %1").arg(component);
      perUnit.unit = QStringLiteral("pu");
      perUnit.scale = nominalVoltage * std::sqrt(2.0 / 3.0);
      perUnit.display = CsvDisplaySeries(rowCount);
      DerivedSignal magnitude;
      magnitude.name = QStringLiteral("Voltage RMS · V · %1").arg(component);
      magnitude.unit = QStringLiteral("V");
      magnitude.scale = std::sqrt(2.0 / 3.0);
      magnitude.display = CsvDisplaySeries(rowCount);
      bool columnsAvailable = true;
      for (std::size_t phase = 0; phase < 3; ++phase) {
        const QString phaseBase =
            base + QLatin1Char('_') + QString::number(phase);
        const auto real = columnIndex(phaseBase + QStringLiteral(".re"));
        const auto imaginary = columnIndex(phaseBase + QStringLiteral(".im"));
        if (real >= headers.size() || imaginary >= headers.size()) {
          columnsAvailable = false;
          break;
        }
        perUnit.columns[phase] = magnitude.columns[phase] = {real, imaginary};
      }
      if (columnsAvailable) {
        dpVoltageRmsSignals.push_back(std::move(perUnit));
        dpVoltageRmsSignals.push_back(std::move(magnitude));
      } else {
        const auto real = columnIndex(base + QStringLiteral(".re"));
        const auto imaginary = columnIndex(base + QStringLiteral(".im"));
        if (real < headers.size() && imaginary < headers.size()) {
          perUnit.columns.fill({real, imaginary});
          magnitude.columns.fill({real, imaginary});
          dpVoltageRmsSignals.push_back(std::move(perUnit));
          dpVoltageRmsSignals.push_back(std::move(magnitude));
        }
      }
    }
  }
  if (mode == QStringLiteral("DP") && spec.logComponentCurrents &&
      spec.logCurrentRms) {
    const auto nominalVoltageForComponent = [&spec](const QString &id) {
      for (const auto &line : spec.lines)
        if (line.id == id)
          return nominalVoltageForBus(spec, line.from);
      for (const auto &transformer : spec.transformers)
        if (transformer.id == id)
          return nominalVoltageForBus(spec, transformer.from);
      for (const auto &load : spec.loads)
        if (load.id == id)
          return nominalVoltageForBus(spec, load.bus);
      for (const auto &generator : spec.generators)
        if (generator.id == id)
          return nominalVoltageForBus(spec, generator.bus);
      for (const auto &source : spec.currentSources)
        if (source.id == id)
          return nominalVoltageForBus(spec, source.bus);
      return Real(0.0);
    };
    for (std::size_t column = 0; column < headers.size(); ++column) {
      const QString header = QString::fromStdString(headers[column]);
      if (!header.startsWith(QStringLiteral("i_")) ||
          !header.endsWith(QStringLiteral("_0.re")))
        continue;
      const QString base = header.left(header.size() - 5);
      const QString componentId = base.mid(2);
      const double nominalVoltage = nominalVoltageForComponent(componentId);
      const double baseCurrent = nominalVoltage > 0.0 && spec.basePower > 0.0
                                     ? spec.basePower / nominalVoltage
                                     : 0.0;
      const auto makeCurrentSignal = [&](const QString &unit, double scale) {
        DerivedSignal signal;
        signal.name =
            QStringLiteral("Current RMS · %1 · %2")
                .arg(unit, signalNames.humanReadableSignalName(base, false));
        signal.unit = unit;
        signal.scale = scale;
        signal.display = CsvDisplaySeries(rowCount);
        bool available = true;
        for (std::size_t phase = 0; phase < 3; ++phase) {
          const QString phaseBase =
              base + QLatin1Char('_') + QString::number(phase);
          const auto real = columnIndex(phaseBase + QStringLiteral(".re"));
          const auto imaginary = columnIndex(phaseBase + QStringLiteral(".im"));
          if (real >= headers.size() || imaginary >= headers.size()) {
            available = false;
            break;
          }
          signal.columns[phase] = {real, imaginary};
        }
        if (available)
          dpVoltageRmsSignals.push_back(std::move(signal));
      };
      makeCurrentSignal(QStringLiteral("A"), std::sqrt(2.0 / 3.0));
      if (baseCurrent > 0.0)
        makeCurrentSignal(QStringLiteral("pu"),
                          baseCurrent * std::sqrt(2.0 / 3.0));
    }
    for (const auto &load : spec.loads) {
      QString base = QStringLiteral("i_%1").arg(load.id);
      if (columnIndex(base + QStringLiteral(".re")) >= headers.size() &&
          !load.name.isEmpty())
        base = QStringLiteral("i_%1").arg(load.name);
      const auto real = columnIndex(base + QStringLiteral(".re"));
      const auto imaginary = columnIndex(base + QStringLiteral(".im"));
      if (real >= headers.size() || imaginary >= headers.size())
        continue;
      const double nominalVoltage = nominalVoltageForBus(spec, load.bus);
      const double baseCurrent = nominalVoltage > 0.0 && spec.basePower > 0.0
                                     ? spec.basePower / nominalVoltage
                                     : 0.0;
      const QString component =
          signalNames.humanReadableSignalName(base, false);
      const auto makeScalarCurrentSignal = [&](const QString &unit,
                                               double scale) {
        DerivedSignal signal;
        signal.name =
            QStringLiteral("Current RMS · %1 · %2").arg(unit, component);
        signal.unit = unit;
        signal.scale = scale;
        signal.columns.fill({real, imaginary});
        signal.display = CsvDisplaySeries(rowCount);
        dpVoltageRmsSignals.push_back(std::move(signal));
      };
      makeScalarCurrentSignal(QStringLiteral("A"), std::sqrt(2.0 / 3.0));
      if (baseCurrent > 0.0)
        makeScalarCurrentSignal(QStringLiteral("pu"),
                                baseCurrent * std::sqrt(2.0 / 3.0));
    }
  }
  if (mode == QStringLiteral("EMT") && step > 0.0 && spec.frequency > 0.0 &&
      ((spec.logBusVoltages && spec.logVoltageRms) ||
       (spec.logComponentCurrents && spec.logCurrentRms))) {
    // A full-cycle window can leave exactly one RMS sample when the EMT run
    // lasts one period (a common duration for imported CIM examples). Use a
    // half-cycle moving window instead: it still averages away the carrier,
    // while retaining a useful time trace across short transients. For runs
    // shorter than half a cycle, use all available samples rather than
    // dropping the RMS signals entirely.
    const auto nominalHalfCycleWindow =
        static_cast<std::size_t>(std::max<long long>(
            2,
            std::llround(0.5 / (static_cast<double>(spec.frequency) * step))));
    const auto availableSamples = static_cast<std::size_t>(rowCount);
    const std::size_t windowSize =
        std::min(nominalHalfCycleWindow, availableSamples);
    if (windowSize >= 2) {
      const auto appendRms = [&](const QString &base, const QString &label,
                                 const QString &unit, double scale,
                                 bool combinedPhaseMagnitude = false) {
        RmsSignal signal;
        signal.name = label;
        signal.unit = unit;
        signal.scale = scale;
        signal.combinedPhaseMagnitude = combinedPhaseMagnitude;
        for (std::size_t phase = 0; phase < 3; ++phase) {
          const std::size_t index =
              columnIndex(base + QLatin1Char('_') + QString::number(phase));
          signal.columns[phase] = index;
          if (index >= headers.size())
            return;
        }
        auto distinctColumns = signal.columns;
        std::sort(distinctColumns.begin(), distinctColumns.end());
        signal.instantaneousPhaseMagnitude =
            std::adjacent_find(distinctColumns.begin(),
                               distinctColumns.end()) == distinctColumns.end();
        signal.windowSize = signal.instantaneousPhaseMagnitude ? 1 : windowSize;
        signal.window.resize(signal.windowSize);
        signal.timeHistory.resize(signal.windowSize);
        signal.display = CsvDisplaySeries(rowCount);
        rmsSignals.push_back(std::move(signal));
      };
      if (spec.logBusVoltages && spec.logVoltageRms) {
        for (std::size_t busIndex = 0; busIndex < spec.buses.size();
             ++busIndex) {
          const auto &bus = spec.buses[busIndex];
          if (bus.nominalVoltage <= 0.0)
            continue;
          // Use canonical case order so duplicates cannot silently discard
          // a bus trace during result de-duplication.
          const int nodeNumber = static_cast<int>(busIndex + 1);
          const QString base = QStringLiteral("v_%1").arg(bus.id);
          appendRms(
              base,
              QStringLiteral("Voltage RMS · pu · Node %1").arg(nodeNumber),
              QStringLiteral("pu"), bus.nominalVoltage / std::sqrt(3.0));
          appendRms(base,
                    QStringLiteral("Voltage RMS · V · Node %1").arg(nodeNumber),
                    QStringLiteral("V"), 1.0, true);
        }
        for (const auto &load : spec.loads) {
          const double nominalVoltage =
              nominalVoltageForBus(spec, load.bus) / std::sqrt(3.0);
          if (nominalVoltage <= 0.0)
            continue;
          const QString base = QStringLiteral("v_%1").arg(load.id);
          const QString label =
              QStringLiteral("Voltage RMS · pu · %1")
                  .arg(signalNames.humanReadableSignalName(base, false));
          const QString magnitudeLabel =
              QStringLiteral("Voltage RMS · V · %1")
                  .arg(signalNames.humanReadableSignalName(base, false));
          const auto scalar = columnIndex(base);
          if (scalar < headers.size()) {
            RmsSignal signal;
            signal.name = label;
            signal.unit = QStringLiteral("pu");
            signal.scale = nominalVoltage;
            signal.columns.fill(scalar);
            signal.windowSize = windowSize;
            signal.window.resize(windowSize);
            signal.timeHistory.resize(windowSize);
            signal.display = CsvDisplaySeries(rowCount);
            rmsSignals.push_back(std::move(signal));
            RmsSignal magnitude;
            magnitude.name = magnitudeLabel;
            magnitude.unit = QStringLiteral("V");
            // This scalar waveform is one phase of a balanced load. Match the
            // three-column path by converting its phase RMS to line RMS.
            magnitude.scale = 1.0 / std::sqrt(3.0);
            magnitude.combinedPhaseMagnitude = true;
            magnitude.columns.fill(scalar);
            magnitude.windowSize = windowSize;
            magnitude.window.resize(windowSize);
            magnitude.timeHistory.resize(windowSize);
            magnitude.display = CsvDisplaySeries(rowCount);
            rmsSignals.push_back(std::move(magnitude));
          } else {
            appendRms(base, label, QStringLiteral("pu"), nominalVoltage);
            appendRms(base, magnitudeLabel, QStringLiteral("V"), 1.0, true);
          }
        }
      }
      if (spec.logComponentCurrents && spec.logCurrentRms) {
        const auto nominalVoltageForComponent = [&spec](const QString &id) {
          for (const auto &line : spec.lines)
            if (line.id == id)
              return nominalVoltageForBus(spec, line.from);
          for (const auto &transformer : spec.transformers)
            if (transformer.id == id)
              return nominalVoltageForBus(spec, transformer.from);
          for (const auto &load : spec.loads)
            if (load.id == id)
              return nominalVoltageForBus(spec, load.bus);
          for (const auto &generator : spec.generators)
            if (generator.id == id)
              return nominalVoltageForBus(spec, generator.bus);
          for (const auto &source : spec.currentSources)
            if (source.id == id)
              return nominalVoltageForBus(spec, source.bus);
          return Real(0.0);
        };
        for (std::size_t column = 0; column < headers.size(); ++column) {
          const QString header = QString::fromStdString(headers[column]);
          if (!header.startsWith(QStringLiteral("i_")) ||
              !header.endsWith(QStringLiteral("_0")))
            continue;
          const QString base = header.left(header.size() - 2);
          const double nominalVoltage = nominalVoltageForComponent(base.mid(2));
          const double baseCurrent =
              nominalVoltage > 0.0 && spec.basePower > 0.0
                  ? spec.basePower / nominalVoltage
                  : 0.0;
          appendRms(base,
                    QStringLiteral("Current RMS · A · %1")
                        .arg(signalNames.humanReadableSignalName(base, false)),
                    QStringLiteral("A"), 1.0, true);
          if (baseCurrent > 0.0)
            appendRms(
                base,
                QStringLiteral("Current RMS · pu · %1")
                    .arg(signalNames.humanReadableSignalName(base, false)),
                QStringLiteral("pu"), baseCurrent, true);
        }

        // Some built-in balanced EnergyConsumer models expose only one
        // instantaneous current column. Reconstruct the combined three-phase
        // magnitude from that phase current: for a balanced load the three
        // phase squares are equal at every instant, so the magnitude is
        // sqrt(3) times the one-phase RMS over a cycle.
        for (const auto &load : spec.loads) {
          QString header = QStringLiteral("i_%1").arg(load.id);
          std::size_t index = columnIndex(header);
          if (index >= headers.size() && !load.name.isEmpty()) {
            header = QStringLiteral("i_%1").arg(load.name);
            index = columnIndex(header);
          }
          if (index >= headers.size())
            continue;
          RmsSignal signal;
          signal.name =
              QStringLiteral("Current RMS · A · %1")
                  .arg(signalNames.humanReadableSignalName(header, false));
          signal.unit = QStringLiteral("A");
          signal.combinedPhaseMagnitude = true;
          // The scalar load logger records one phase; the combined magnitude
          // is sqrt(3) times that phase's RMS.
          signal.scale = 1.0 / std::sqrt(3.0);
          signal.columns.fill(index);
          signal.windowSize = windowSize;
          signal.window.resize(windowSize);
          signal.timeHistory.resize(windowSize);
          signal.display = CsvDisplaySeries(rowCount);
          rmsSignals.push_back(std::move(signal));
          const double nominalVoltage = nominalVoltageForBus(spec, load.bus);
          const double baseCurrent =
              nominalVoltage > 0.0 && spec.basePower > 0.0
                  ? spec.basePower / nominalVoltage
                  : 0.0;
          if (baseCurrent > 0.0) {
            RmsSignal perUnit;
            perUnit.name =
                QStringLiteral("Current RMS · pu · %1")
                    .arg(signalNames.humanReadableSignalName(header, false));
            perUnit.unit = QStringLiteral("pu");
            perUnit.combinedPhaseMagnitude = true;
            perUnit.scale = baseCurrent / std::sqrt(3.0);
            perUnit.columns.fill(index);
            perUnit.windowSize = windowSize;
            perUnit.window.resize(windowSize);
            perUnit.timeHistory.resize(windowSize);
            perUnit.display = CsvDisplaySeries(rowCount);
            rmsSignals.push_back(std::move(perUnit));
          }
        }
      }
    }
  }

  NetworkCsvResults result;
  result.sampleCount = rowCount;
  constexpr qsizetype maximumSummarySamples = 2000;
  const qsizetype summaryBucketCount =
      std::min(rowCount, maximumSummarySamples);
  result.time.reserve(summaryBucketCount);
  result.voltage.reserve(summaryBucketCount);
  result.current.reserve(summaryBucketCount);
  result.activePower.reserve(summaryBucketCount);
  result.reactivePower.reserve(summaryBucketCount);
  result.frequency.reserve(summaryBucketCount);
  if (!input.rewind() || !input.readLine(line))
    throw std::runtime_error("DPsim result CSV could not be rewound.");
  std::vector<double> row(headers.size());
  qsizetype sampleIndex = 0;
  qsizetype lastSummaryBucket = -1;
  double simulationStartTime = std::numeric_limits<double>::quiet_NaN();
  double simulationEndTime = std::numeric_limits<double>::quiet_NaN();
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
    if (sampleIndex == 0)
      simulationStartTime = time;
    simulationEndTime = time;

    double voltage = voltageIndex < headers.size() ? row[voltageIndex] : 0.0;
    double current = currentIndex < headers.size() ? row[currentIndex] : 0.0;
    if (mode == QStringLiteral("DP") || mode == QStringLiteral("DP-DC")) {
      if (voltageIndex < headers.size() &&
          voltageImaginaryIndex < headers.size())
        voltage = std::hypot(voltage, row[voltageImaginaryIndex]);
      if (currentIndex < headers.size() &&
          currentImaginaryIndex < headers.size())
        current = std::hypot(current, row[currentImaginaryIndex]);
    }
    const qsizetype summaryBucket =
        summaryBucketCount <= 1
            ? 0
            : sampleIndex * (summaryBucketCount - 1) / (rowCount - 1);
    const bool retainSummarySample = summaryBucket != lastSummaryBucket;
    if (retainSummarySample) {
      lastSummaryBucket = summaryBucket;
      result.time.push_back(time);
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
    }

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
      signal.display.add(sampleIndex, time, value / signal.scale);
    }

    for (auto &signal : measuredPowerSignals) {
      double instant = 0.0;
      std::array<double, 3> phaseCurrents{};
      for (std::size_t phase = 0; phase < signal.phaseCount; ++phase) {
        const auto &columns = signal.columns[phase];
        const double vr = row[columns[0]];
        const double vi = columns[1] < headers.size() ? row[columns[1]] : 0.0;
        const double ir = row[columns[2]];
        const double ii = columns[3] < headers.size() ? row[columns[3]] : 0.0;
        if (mode == QStringLiteral("DP"))
          instant += signal.reactive ? vi * ir - vr * ii : vr * ir + vi * ii;
        else {
          phaseCurrents[phase] = ir;
          if (!signal.reactive)
            instant += vr * ir;
        }
      }
      if (mode == QStringLiteral("EMT")) {
        const double multiplier = signal.phaseCount == 1 ? 3.0 : 1.0;
        if (signal.reactive) {
          const std::size_t delay = signal.delaySamples;
          const std::size_t historySize = signal.currentHistory.size();
          const std::size_t writeIndex =
              static_cast<std::size_t>(sampleIndex) % historySize;
          const bool hasDelayedSample =
              static_cast<std::size_t>(sampleIndex) >= delay;
          const std::size_t delayedIndex =
              (static_cast<std::size_t>(sampleIndex) + historySize - delay) %
              historySize;
          for (std::size_t phase = 0; phase < signal.phaseCount; ++phase) {
            const double delayedCurrent =
                hasDelayedSample ? signal.currentHistory[delayedIndex][phase]
                                 : 0.0;
            instant -=
                multiplier * row[signal.columns[phase][0]] * delayedCurrent;
            signal.currentHistory[writeIndex][phase] = phaseCurrents[phase];
          }
        } else {
          instant *= multiplier;
        }
      }
      if (mode == QStringLiteral("DP") && signal.phaseCount == 1)
        instant *= 3.0;
      const std::size_t windowIndex =
          static_cast<std::size_t>(sampleIndex) % signal.windowSize;
      auto &stored = signal.window[windowIndex];
      signal.sum += instant;
      if (static_cast<std::size_t>(sampleIndex) >= signal.windowSize)
        signal.sum -= stored[0];
      stored[0] = instant;
      if (static_cast<std::size_t>(sampleIndex) + 1 >= signal.outputWarmup) {
        const double value =
            signal.sum / static_cast<double>(signal.windowSize);
        if (!std::isfinite(value))
          signal.finite = false;
        else
          signal.display.add(signal.outputCount, time, value / signal.scale);
        ++signal.outputCount;
      }
    }

    for (auto &signal : dpVoltageRmsSignals) {
      double squaredMagnitudeSum = 0.0;
      for (const auto &phaseColumns : signal.columns) {
        const double magnitude =
            std::hypot(row[phaseColumns[0]], row[phaseColumns[1]]);
        squaredMagnitudeSum += magnitude * magnitude;
      }
      const double voltagePu =
          std::sqrt(squaredMagnitudeSum / 3.0) / signal.scale;
      if (!std::isfinite(voltagePu))
        signal.finite = false;
      else
        signal.display.add(sampleIndex, time, voltagePu);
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
      signal.timeHistory[windowIndex] = time;
      if (!signal.instantaneousPhaseMagnitude &&
          sampleIndex >= static_cast<qsizetype>(signal.windowSize))
        for (const double value : sampleValues)
          signal.squaredSum -= value * value;
      for (std::size_t phase = 0; phase < 3; ++phase)
        sampleValues[phase] = row[signal.columns[phase]];
      signal.squaredSum += sampleSquaredSum;
      if (signal.instantaneousPhaseMagnitude) {
        const double phaseCount = signal.combinedPhaseMagnitude ? 1.0 : 3.0;
        const double phaseRms = std::sqrt(std::max(
            0.0, sampleSquaredSum /
                     (phaseCount * static_cast<double>(signal.windowSize))));
        const double scaledRms = phaseRms / signal.scale;
        if (!std::isfinite(scaledRms))
          signal.finite = false;
        else {
          signal.display.add(sampleIndex, time, scaledRms);
          signal.lastScaledValue = scaledRms;
        }
        ++signal.outputCount;
      } else if (sampleIndex + 1 >= static_cast<qsizetype>(signal.windowSize)) {
        const double phaseCount = signal.combinedPhaseMagnitude ? 1.0 : 3.0;
        const double phaseRms = std::sqrt(std::max(
            0.0, signal.squaredSum /
                     (phaseCount * static_cast<double>(signal.windowSize))));
        const double scaledRms = phaseRms / signal.scale;
        if (!std::isfinite(scaledRms)) {
          signal.finite = false;
        } else {
          // Center the sliding window in time, then extend the first and last
          // calculated magnitudes to the run endpoints. This keeps the RMS
          // trace aligned to the full simulation rather than hiding the first
          // half-cycle (or leaving a lone point at the end of short runs).
          const qsizetype centerIndex =
              sampleIndex - static_cast<qsizetype>(signal.windowSize / 2);
          if (signal.outputCount == 0) {
            for (qsizetype index = 0; index <= centerIndex; ++index) {
              const auto historyIndex =
                  static_cast<std::size_t>(index) % signal.windowSize;
              signal.display.add(index, signal.timeHistory[historyIndex],
                                 scaledRms);
              ++signal.outputCount;
            }
          } else {
            const auto historyIndex =
                static_cast<std::size_t>(centerIndex) % signal.windowSize;
            signal.display.add(centerIndex, signal.timeHistory[historyIndex],
                               scaledRms);
            ++signal.outputCount;
          }
          signal.lastScaledValue = scaledRms;
        }
      }
    }
    ++sampleIndex;
  }
  if (sampleIndex != rowCount)
    throw std::runtime_error(
        "DPsim result CSV changed while it was being read.");
  for (auto &signal : rmsSignals) {
    if (signal.instantaneousPhaseMagnitude || signal.outputCount == 0)
      continue;
    for (qsizetype index = static_cast<qsizetype>(signal.outputCount);
         index < rowCount; ++index) {
      const auto historyIndex =
          static_cast<std::size_t>(index) % signal.windowSize;
      signal.display.add(index, signal.timeHistory[historyIndex],
                         signal.lastScaledValue);
      ++signal.outputCount;
    }
  }
  simulationStartTime = 0.0;
  simulationEndTime =
      std::max(simulationEndTime, static_cast<double>(spec.duration));

  QVariantList plotSeries;
  QSet<QString> emittedSignalKeys;
  const auto appendUniqueSignal = [&plotSeries,
                                   &emittedSignalKeys](QVariantMap entry) {
    const QString key = entry.value(QStringLiteral("name")).toString() +
                        QLatin1Char('|') +
                        entry.value(QStringLiteral("unit")).toString();
    if (emittedSignalKeys.contains(key))
      return;
    emittedSignalKeys.insert(key);
    plotSeries.push_back(std::move(entry));
  };
  for (const auto &signal : loggedSignals) {
    if (!signal.finite || !signal.display.finite())
      continue;
    QVariantMap entry = signal.display.toVariantMap(rowCount);
    entry.insert(QStringLiteral("name"), signal.name);
    entry.insert(QStringLiteral("unit"), signal.unit);
    entry.insert(QStringLiteral("timeStart"), simulationStartTime);
    entry.insert(QStringLiteral("timeEnd"), simulationEndTime);
    appendUniqueSignal(std::move(entry));
  }
  for (std::size_t i = 0; i < rmsSignals.size(); ++i) {
    const auto &signal = rmsSignals[i];
    if (!signal.finite || !signal.display.finite())
      continue;
    QVariantMap entry =
        signal.display.toVariantMap(static_cast<qsizetype>(signal.outputCount));
    entry.insert(QStringLiteral("name"), signal.name);
    entry.insert(QStringLiteral("unit"), signal.unit);
    entry.insert(QStringLiteral("timeStart"), simulationStartTime);
    entry.insert(QStringLiteral("timeEnd"), simulationEndTime);
    appendUniqueSignal(std::move(entry));
  }
  for (const auto &signal : dpVoltageRmsSignals) {
    if (!signal.finite || !signal.display.finite())
      continue;
    QVariantMap entry = signal.display.toVariantMap(rowCount);
    entry.insert(QStringLiteral("name"), signal.name);
    entry.insert(QStringLiteral("unit"), signal.unit);
    entry.insert(QStringLiteral("timeStart"), simulationStartTime);
    entry.insert(QStringLiteral("timeEnd"), simulationEndTime);
    appendUniqueSignal(std::move(entry));
  }
  for (const auto &signal : measuredPowerSignals) {
    if (!signal.finite || !signal.display.finite())
      continue;
    QVariantMap entry =
        signal.display.toVariantMap(static_cast<qsizetype>(signal.outputCount));
    entry.insert(QStringLiteral("name"), signal.name);
    entry.insert(QStringLiteral("unit"), signal.unit);
    entry.insert(QStringLiteral("timeStart"), simulationStartTime);
    entry.insert(QStringLiteral("timeEnd"), simulationEndTime);
    appendUniqueSignal(std::move(entry));
  }
  result.plotSeries = plotSeries;
  return result;
}

} // namespace GuiNetworkResults
