// SPDX-License-Identifier: MPL-2.0

#include "SimulationAdapter.h"
#include "DpsimEmt3CaseGenerator.h"
#include "DpsimTopologyLayout.h"

#include "DpsimNetworkRunner.h"
#include "DpsimPowerFlow.h"
#include "GuiPaths.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QProcess>
#include <QProcessEnvironment>
#include <QSaveFile>
#include <QSet>
#include <QTemporaryDir>
#include <QTextStream>
#include <QUuid>

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>

namespace {
QString installedExamplesManifestPath() {
  const QDir applicationDirectory(QCoreApplication::applicationDirPath());
#ifdef Q_OS_MACOS
  const QString bundledManifest = QDir::cleanPath(applicationDirectory.filePath(
      QStringLiteral("../Resources/dpsim-cxx-examples.json")));
  if (QFileInfo::exists(bundledManifest))
    return bundledManifest;
#endif
  return QDir::cleanPath(applicationDirectory.filePath(
      QStringLiteral(DPSIM_GUI_INSTALL_DATADIR_FROM_BINDIR) +
      QStringLiteral("/dpsim-cxx-examples.json")));
}

bool runningFromBuildTree() {
  const QString applicationDirectory =
      QDir::cleanPath(QCoreApplication::applicationDirPath());
  const QString buildGuiDirectory =
      QDir::cleanPath(QDir(QStringLiteral(DPSIM_GUI_BUILD_DIR))
                          .filePath(QStringLiteral("gui")));
  return applicationDirectory == buildGuiDirectory ||
         applicationDirectory.startsWith(buildGuiDirectory + QDir::separator());
}

QString preferredExamplesManifestPath() {
  const QString buildManifest = QStringLiteral(DPSIM_GUI_CXX_MANIFEST);
  const QString installedManifest = installedExamplesManifestPath();
  const QStringList candidates =
      runningFromBuildTree() ? QStringList{buildManifest, installedManifest}
                             : QStringList{installedManifest, buildManifest};
  for (const QString &candidate : candidates)
    if (QFileInfo::exists(candidate))
      return candidate;
  return candidates.first();
}

QString guiDataPath(const QString &fileName) {
  return GuiPaths::dataFile(fileName);
}

QVariantMap readNetworkTemplate(const QString &fileName) {
  QFile file(guiDataPath(fileName));
  if (!file.open(QIODevice::ReadOnly))
    return {};
  QJsonParseError error{};
  const QJsonDocument document =
      QJsonDocument::fromJson(file.readAll(), &error);
  return error.error == QJsonParseError::NoError && document.isObject()
             ? document.object().toVariantMap()
             : QVariantMap{};
}

QString installedExecutablePath(const QVariantMap &entry) {
  const QString relativePath =
      entry.value(QStringLiteral("installedExecutable")).toString();
  if (relativePath.isEmpty())
    return {};
#ifdef Q_OS_MACOS
  const QString bundledExecutable =
      QDir(QCoreApplication::applicationDirPath())
          .absoluteFilePath(QStringLiteral("../Helpers/cxx-examples/") +
                            QFileInfo(relativePath).fileName());
  if (QFileInfo::exists(bundledExecutable))
    return bundledExecutable;
#endif
  const QString prefix = QDir(QCoreApplication::applicationDirPath())
                             .absoluteFilePath(QStringLiteral(
                                 DPSIM_GUI_INSTALL_PREFIX_FROM_BINDIR));
  const QString candidate = QDir(prefix).absoluteFilePath(relativePath);
  return QFileInfo::exists(candidate) ? candidate : QString{};
}

QString resolveExecutablePath(const QVariantMap &entry) {
  const QString buildExecutable =
      entry.value(QStringLiteral("executable")).toString();
  const QString installedExecutable = installedExecutablePath(entry);
  const QStringList candidates =
      runningFromBuildTree()
          ? QStringList{buildExecutable, installedExecutable}
          : QStringList{installedExecutable, buildExecutable};
  for (const QString &candidate : candidates)
    if (!candidate.isEmpty() && QFileInfo::exists(candidate))
      return candidate;
  return {};
}

QString resolveSymbolDirectory() {
  const QString buildDirectory = QStringLiteral(DPSIM_GUI_SYMBOL_DIR);
  if (QFileInfo::exists(buildDirectory))
    return buildDirectory;
  const QString installedDirectory =
      QDir(QCoreApplication::applicationDirPath())
          .filePath(QStringLiteral(DPSIM_GUI_INSTALL_DATADIR_FROM_BINDIR) +
                    QStringLiteral("/Visuals"));
  return QFileInfo::exists(installedDirectory) ? installedDirectory
                                               : buildDirectory;
}

QString graphvizPluginDirectory(const QString &buildDirectory) {
  QFile cache(QDir(buildDirectory).filePath(QStringLiteral("CMakeCache.txt")));
  if (!cache.open(QIODevice::ReadOnly | QIODevice::Text))
    return {};
  const QRegularExpression libraryExpression(
      QStringLiteral("^GVC_LIBRARY:[^=]*=(.+)$"),
      QRegularExpression::MultilineOption);
  const QRegularExpressionMatch libraryMatch =
      libraryExpression.match(QString::fromUtf8(cache.readAll()));
  if (!libraryMatch.hasMatch())
    return {};
  const QString libraryPath =
      QFileInfo(libraryMatch.captured(1).trimmed()).canonicalFilePath();
  if (libraryPath.isEmpty())
    return {};
  const QString pluginDirectory =
      QDir(QFileInfo(libraryPath).absolutePath())
          .absoluteFilePath(QStringLiteral("graphviz"));
  return QFileInfo(QDir(pluginDirectory).filePath(QStringLiteral("config8")))
                 .isFile()
             ? pluginDirectory
             : QString{};
}

struct CsvSamples {
  QVariantList times;
  QVariantList series;
  QVariantList rawDataSources;
  qsizetype sampleCount = 0;
  qsizetype rawSampleCount = 0;
};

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

CsvSamples loadTimeSeriesCsvs(const QString &directory) {
  CsvSamples best;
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
        DpsimSimulationAdapter::decimateSeriesForDisplay(times, times);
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
          DpsimSimulationAdapter::decimateSeriesForDisplay(times, rawSamples);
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

void appendCanvasVoltageRmsPu(CsvSamples &samples,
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

  const auto findSignal = [&samples](const QString &id, int phase) {
    const QString base = QStringLiteral("v_%1_%2").arg(id).arg(phase);
    for (const QVariant &entry : samples.series) {
      const QVariantMap series = entry.toMap();
      const QString name = series.value(QStringLiteral("name")).toString();
      if (name == base ||
          name == base + QLatin1Char('_') + QString::number(phase))
        return series;
    }
    return QVariantMap{};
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
        findSignal(id, 0).value(QStringLiteral("values")).toList(),
        findSignal(id, 1).value(QStringLiteral("values")).toList(),
        findSignal(id, 2).value(QStringLiteral("values")).toList()};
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

QVariantMap
DpsimSimulationAdapter::decimateSeriesForDisplay(const QVector<double> &times,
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

QVariantList DpsimSimulationAdapter::templates() const {
  static const QVariantList cached = []() {
    QVariantMap ieee39 = readNetworkTemplate(QStringLiteral("ieee39.json"));
    QVariantMap ieee118 = readNetworkTemplate(QStringLiteral("ieee118.json"));
    QVariantList result{
        QVariantMap{{"id", "emt3-canvas"},
                    {"name", "New 3-phase EMT case"},
                    {"source", "Generated C++ from the blank EMT canvas"},
                    {"modes", QStringList{"PF", "DP", "EMT"}},
                    {"executionKind", "generated-emt3"}},
        QVariantMap{
            {"id", "ieee9-pf"},
            {"name", "IEEE 9-bus system"},
            {"source", "dpsim/examples/cxx/Examples.h · IEEE9::ScenarioConfig"},
            {"modes", QStringList{"PF"}}},
        QVariantMap{{"id", "slack-piline-load"},
                    {"name", "Editable slack + PiLine + PQ network"},
                    {"source", "dpsim/examples/cxx/Circuits/"
                               "DP_Slack_PiLine_PQLoad_with_PF_Init.cpp"},
                    {"modes", QStringList{"PF", "DP", "EMT"}}},
        QVariantMap{{"id", "ieee39"},
                    {"name", "IEEE 39-bus benchmark"},
                    {"source", "MATPOWER case39 · PF / DP / EMT"},
                    {"modes", QStringList{"PF", "DP", "EMT"}},
                    {"initialConfiguration", ieee39}},
        QVariantMap{{"id", "ieee118"},
                    {"name", "IEEE 118-bus benchmark"},
                    {"source", "MATPOWER case118 · PF / DP / EMT"},
                    {"modes", QStringList{"PF", "DP", "EMT"}},
                    {"initialConfiguration", ieee118}},
        QVariantMap{{"id", "cim-import"},
                    {"name", "Imported CIM network"},
                    {"source", "Imported CIM / CGMES XML"},
                    {"modes", QStringList{"PF", "DP", "EMT"}},
                    {"pickerVisible", false}}};
    QFile manifest(preferredExamplesManifestPath());
    if (!manifest.open(QIODevice::ReadOnly))
      return result;
    QJsonParseError error;
    const QJsonDocument document =
        QJsonDocument::fromJson(manifest.readAll(), &error);
    if (error.error != QJsonParseError::NoError || !document.isArray())
      return result;
    for (const QJsonValue &value : document.array()) {
      if (!value.isObject())
        continue;
      const QJsonObject item = value.toObject();
      const QJsonArray supportedModes =
          item.value(QStringLiteral("modes")).toArray();
      const QSet<QString> modeSet = [&supportedModes]() {
        QSet<QString> modes;
        for (const QJsonValue &mode : supportedModes)
          if (mode.isString())
            modes.insert(mode.toString());
        return modes;
      }();
      QVariantMap entry = item.toVariantMap();
      const bool multiDomain = modeSet.contains(QStringLiteral("PF")) &&
                               modeSet.contains(QStringLiteral("DP")) &&
                               modeSet.contains(QStringLiteral("EMT"));
      entry.insert(QStringLiteral("modes"),
                   multiDomain
                       ? QStringList{QStringLiteral("PF"), QStringLiteral("DP"),
                                     QStringLiteral("EMT")}
                       : QStringList{QStringLiteral("As authored")});
      entry.insert(QStringLiteral("pickerVisible"), multiDomain);
      entry.insert(QStringLiteral("executionKind"),
                   QStringLiteral("standalone-cxx"));
      result.push_back(entry);
    }
    return result;
  }();
  QVariantList result = cached;
  for (const QVariant &dynamicValue : m_registeredCppExamples) {
    const QVariantMap dynamic = dynamicValue.toMap();
    const QString id = dynamic.value(QStringLiteral("id")).toString();
    bool replaced = false;
    for (QVariant &value : result) {
      if (value.toMap().value(QStringLiteral("id")).toString() != id)
        continue;
      value = dynamic;
      replaced = true;
      break;
    }
    if (!replaced)
      result.push_back(dynamic);
  }
  return result;
}

void DpsimSimulationAdapter::registerCppExample(const QVariantMap &entry) {
  const QString id = entry.value(QStringLiteral("id")).toString();
  if (id.isEmpty())
    return;
  for (QVariant &value : m_registeredCppExamples) {
    if (value.toMap().value(QStringLiteral("id")).toString() != id)
      continue;
    value = entry;
    return;
  }
  m_registeredCppExamples.push_back(entry);
}

void DpsimSimulationAdapter::clearRegisteredCppExamples() {
  m_registeredCppExamples.clear();
}

QVariantMap DpsimSimulationAdapter::run(
    const QString &mode, const QString &templateId,
    const QVariantMap &configuration,
    const std::shared_ptr<std::atomic_bool> &stopRequested,
    const ProgressCallback &progress) {
  const auto withLoggingOptions = [&configuration](QVariantMap network) {
    if (network.isEmpty())
      return network;
    if (configuration.contains(QStringLiteral("guiLoggingOptions")))
      network.insert(QStringLiteral("guiLoggingOptions"),
                     configuration.value(QStringLiteral("guiLoggingOptions")));
    return network;
  };
  if (templateId == QStringLiteral("emt3-canvas")) {
    if (mode == QStringLiteral("PF") || mode == QStringLiteral("DP")) {
      const QVariantMap networkConfiguration = withLoggingOptions(
          configuration.value(QStringLiteral("_canvasNetworkConfiguration"))
              .toMap());
      if (networkConfiguration.isEmpty())
        throw std::invalid_argument("PF/DP canvas translation is missing.");
      return DpsimNetworkRunner{}.run(mode, networkConfiguration, stopRequested,
                                      progress);
    }
    QVariantMap inProcessNetwork =
        configuration.value(QStringLiteral("_inProcessEmtNetworkConfiguration"))
            .toMap();
    QVariantMap inProcessTranslation;
    if (inProcessNetwork.isEmpty()) {
      inProcessTranslation =
          DpsimEmt3CaseGenerator::toInProcessEmtConfiguration(configuration);
      inProcessNetwork =
          inProcessTranslation.value(QStringLiteral("configuration")).toMap();
    }
    const QStringList inProcessErrors =
        inProcessTranslation.value(QStringLiteral("errors")).toStringList();
    bool forceGeneratedForVerification = false;
#ifdef DPSIM_GUI_ENABLE_QML_TESTS
    forceGeneratedForVerification =
        configuration
            .value(QStringLiteral("_guiForceGeneratedEmtForVerification"))
            .toBool();
#endif
    if (inProcessErrors.isEmpty() && !forceGeneratedForVerification)
      return DpsimNetworkRunner{}.run(
          mode, withLoggingOptions(inProcessNetwork), stopRequested, progress);
    if (!forceGeneratedForVerification)
      throw std::invalid_argument(
          inProcessErrors.join(QLatin1Char('\n')).toStdString());
    if (!runningFromBuildTree())
      throw std::invalid_argument(
          forceGeneratedForVerification
              ? "The generated EMT verification path is only available in a "
                "development build."
              : inProcessErrors.join(QLatin1Char('\n')).toStdString());
    const QVariantMap generated =
        DpsimEmt3CaseGenerator::generate(configuration);
    const QStringList errors =
        generated.value(QStringLiteral("errors")).toStringList();
    if (!errors.isEmpty())
      throw std::invalid_argument(errors.join(QLatin1Char('\n')).toStdString());
    const QString source = configuration
                               .value(QStringLiteral("_generatedCppSource"),
                                      generated.value(QStringLiteral("source")))
                               .toString();
    if (source.isEmpty())
      throw std::runtime_error(
          "Canvas-to-C++ generation returned an empty source file.");
    QSaveFile generatedFile(QStringLiteral(DPSIM_GUI_GENERATED_CASE_SOURCE));
    if (!generatedFile.open(QIODevice::WriteOnly | QIODevice::Text) ||
        generatedFile.write(source.toUtf8()) != source.toUtf8().size() ||
        !generatedFile.commit())
      throw std::runtime_error(
          QStringLiteral("Could not write the generated C++ case: %1")
              .arg(generatedFile.errorString())
              .toStdString());

    QProcess builder;
    builder.setProgram(QStringLiteral(DPSIM_GUI_CMAKE_COMMAND));
    QStringList buildArguments{QStringLiteral("--build"),
                               QStringLiteral(DPSIM_GUI_BUILD_DIR),
                               QStringLiteral("--target"),
                               QStringLiteral(DPSIM_GUI_GENERATED_CASE_TARGET)};
    const QString buildConfig = QStringLiteral(DPSIM_GUI_BUILD_CONFIG);
    if (!buildConfig.isEmpty())
      buildArguments << QStringLiteral("--config") << buildConfig;
    builder.setArguments(buildArguments);
    builder.setWorkingDirectory(QStringLiteral(DPSIM_GUI_BUILD_DIR));
    builder.setProcessChannelMode(QProcess::MergedChannels);
    builder.start();
    if (!builder.waitForStarted(10000))
      throw std::runtime_error(
          QStringLiteral("Could not build the generated EMT case: %1")
              .arg(builder.errorString())
              .toStdString());
    while (!builder.waitForFinished(100)) {
      if (stopRequested && stopRequested->load()) {
        builder.terminate();
        if (!builder.waitForFinished(2000))
          builder.kill();
        builder.waitForFinished(1000);
        return {
            {QStringLiteral("executionKind"), QStringLiteral("generated-emt3")},
            {QStringLiteral("cancelled"), true},
            {QStringLiteral("externalLog"),
             QString::fromUtf8(builder.readAll())}};
      }
    }
    const QString buildLog = QString::fromUtf8(builder.readAll());
    if (builder.exitStatus() != QProcess::NormalExit || builder.exitCode() != 0)
      throw std::runtime_error(
          QStringLiteral("Building the generated EMT case failed:\n%1")
              .arg(buildLog)
              .toStdString());

    const QString runDirectory =
        QDir(GuiPaths::appDataDirectory())
            .filePath(
                QStringLiteral("emt3-canvas/%1")
                    .arg(QUuid::createUuid().toString(QUuid::WithoutBraces)));
    if (!QDir().mkpath(runDirectory))
      throw std::runtime_error(
          "Could not create an isolated generated EMT run directory.");
    QProcess child;
    child.setProgram(QStringLiteral(DPSIM_GUI_GENERATED_CASE_EXECUTABLE));
    child.setWorkingDirectory(runDirectory);
    child.setProcessChannelMode(QProcess::MergedChannels);
    child.start();
    if (!child.waitForStarted(10000))
      throw std::runtime_error(
          QStringLiteral("Could not start the generated EMT case: %1")
              .arg(child.errorString())
              .toStdString());
    bool cancelled = false;
    QByteArray simulationOutput;
    QByteArray pendingProgressOutput;
    const auto drainSimulationOutput = [&]() {
      const QByteArray chunk = child.readAll();
      if (chunk.isEmpty())
        return;
      simulationOutput += chunk;
      pendingProgressOutput += chunk;
      qsizetype lineEnd = -1;
      while ((lineEnd = pendingProgressOutput.indexOf('\n')) >= 0) {
        const QByteArray line = pendingProgressOutput.left(lineEnd).trimmed();
        pendingProgressOutput.remove(0, lineEnd + 1);
        constexpr char progressPrefix[] = "DPsimGUI_PROGRESS=";
        if (!line.startsWith(progressPrefix) || !progress)
          continue;
        bool ok = false;
        const int percent = line.mid(sizeof(progressPrefix) - 1).toInt(&ok);
        if (ok)
          progress(qBound(0, percent, 100) / 100.0);
      }
    };
    while (!child.waitForFinished(100)) {
      drainSimulationOutput();
      if (stopRequested && stopRequested->load()) {
        cancelled = true;
        child.terminate();
        if (!child.waitForFinished(2000))
          child.kill();
        child.waitForFinished(1000);
        break;
      }
    }
    drainSimulationOutput();
    const QString simulationLog = QString::fromUtf8(simulationOutput);
    if (!cancelled &&
        (child.exitStatus() != QProcess::NormalExit || child.exitCode() != 0))
      throw std::runtime_error(
          QStringLiteral("Generated EMT simulation failed:\n%1")
              .arg(simulationLog)
              .toStdString());
    CsvSamples samples = loadTimeSeriesCsvs(runDirectory);
    appendCanvasVoltageRmsPu(samples, configuration);
    return {{QStringLiteral("caseName"), QStringLiteral("Canvas EMT case")},
            {QStringLiteral("executionKind"), QStringLiteral("generated-emt3")},
            {QStringLiteral("externalLog"),
             buildLog + QLatin1Char('\n') + simulationLog},
            {QStringLiteral("cancelled"), cancelled},
            {QStringLiteral("time"), samples.times},
            {QStringLiteral("plotSeries"), samples.series},
            {QStringLiteral("rawDataSources"), samples.rawDataSources},
            {QStringLiteral("rawSampleCount"), samples.rawSampleCount},
            {QStringLiteral("sampleCount"), samples.sampleCount}};
  }
  if (templateId.startsWith(QStringLiteral("cpp-"))) {
    QVariantMap entry;
    for (const QVariant &value : templates()) {
      const QVariantMap candidate = value.toMap();
      if (candidate.value(QStringLiteral("id")).toString() == templateId) {
        entry = candidate;
        break;
      }
    }
    if (entry.isEmpty())
      throw std::invalid_argument(
          "C++ example is not present in the generated build catalog.");
    const bool previewOnly =
        configuration.value(QStringLiteral("_previewOnly")).toBool();
    if (previewOnly &&
        !entry.value(QStringLiteral("hasSystemTopology")).toBool())
      return {{QStringLiteral("caseName"), entry.value(QStringLiteral("name"))},
              {QStringLiteral("executionKind"),
               QStringLiteral("standalone-cxx-preview")},
              {QStringLiteral("topology"), QVariantMap{}},
              {QStringLiteral("previewSkipped"), true}};

    QString executable = resolveExecutablePath(entry);
    const QString target = entry.value(QStringLiteral("target")).toString();
    if (executable.isEmpty() && target.isEmpty())
      throw std::invalid_argument(
          "C++ example catalog entry has no executable or build target.");
    QString buildDirectory =
        entry.value(QStringLiteral("buildDirectory")).toString();
    if (buildDirectory.isEmpty() && runningFromBuildTree())
      buildDirectory = QStringLiteral(DPSIM_GUI_BUILD_DIR);
    const bool canBuildFromRegisteredSource =
        !entry.value(QStringLiteral("sourceRoot")).toString().isEmpty() &&
        !buildDirectory.isEmpty();
    const bool canBuildInDevelopmentTree =
        (runningFromBuildTree() || canBuildFromRegisteredSource) &&
        !target.isEmpty();
    // The build tree already carries one executable per catalog entry. Avoid
    // invoking `cmake --build` for every import: even an up-to-date build
    // performs substantial CMake work, which makes large catalogs feel frozen.
    // Build on demand only when this target has not been built yet.
    if (canBuildInDevelopmentTree && !QFileInfo::exists(executable)) {
      if (!QFileInfo::exists(QDir(buildDirectory)
                                 .filePath(QStringLiteral("CMakeCache.txt"))))
        throw std::runtime_error(
            QStringLiteral("C++ example %1 is not installed and no development "
                           "build is available.")
                .arg(entry.value(QStringLiteral("name")).toString())
                .toStdString());
      QProcess builder;
      builder.setProgram(QStringLiteral(DPSIM_GUI_CMAKE_COMMAND));
      QStringList buildArguments{QStringLiteral("--build"),
                                 buildDirectory,
                                 QStringLiteral("--target"), target};
      const QString buildConfig = QStringLiteral(DPSIM_GUI_BUILD_CONFIG);
      if (!buildConfig.isEmpty())
        buildArguments << QStringLiteral("--config") << buildConfig;
      builder.setArguments(buildArguments);
      builder.setWorkingDirectory(buildDirectory);
      builder.setProcessChannelMode(QProcess::MergedChannels);
      builder.start();
      if (!builder.waitForStarted(10000))
        throw std::runtime_error(
            QStringLiteral("Could not build C++ example %1: %2")
                .arg(target, builder.errorString())
                .toStdString());
      while (!builder.waitForFinished(100)) {
        if (stopRequested && stopRequested->load()) {
          builder.terminate();
          if (!builder.waitForFinished(2500))
            builder.kill();
          builder.waitForFinished(2500);
          return {
              {QStringLiteral("caseName"), entry.value(QStringLiteral("name"))},
              {QStringLiteral("executionKind"),
               QStringLiteral("standalone-cxx")},
              {QStringLiteral("externalLog"),
               QString::fromUtf8(builder.readAll())},
              {QStringLiteral("cancelled"), true}};
        }
      }
      const QString buildOutput = QString::fromUtf8(builder.readAll());
      if (builder.exitStatus() != QProcess::NormalExit ||
          builder.exitCode() != 0)
        throw std::runtime_error(
            QStringLiteral("Building C++ example %1 failed:\n%2")
                .arg(target, buildOutput)
                .toStdString());
      executable = entry.value(QStringLiteral("executable")).toString();
    }
    if (!QFileInfo::exists(executable))
      throw std::runtime_error(
          QStringLiteral("C++ example executable is missing: %1")
              .arg(executable)
              .toStdString());
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    const QString symbolDir = resolveSymbolDirectory();
    environment.insert(QStringLiteral("DPSIM_GUI_SYMBOL_DIR"), symbolDir);
    QTemporaryDir topologyTemporaryDirectory(QDir::temp().filePath(
        QStringLiteral("dpsim-gui-%1-XXXXXX").arg(target)));
    if (!topologyTemporaryDirectory.isValid())
      throw std::runtime_error(
          "Could not create a temporary topology output directory.");
    const QString svgPath =
        topologyTemporaryDirectory.filePath(QStringLiteral("topology.svg"));
    const QString readyPath = svgPath + QStringLiteral(".ready");
    if (previewOnly) {
      environment.insert(QStringLiteral("DPSIM_GUI_TOPOLOGY_SVG"), svgPath);
      environment.insert(QStringLiteral("DPSIM_GUI_TOPOLOGY_READY"), readyPath);
      const QString graphvizDirectory =
          graphvizPluginDirectory(buildDirectory);
      if (!graphvizDirectory.isEmpty())
        environment.insert(QStringLiteral("GVBINDIR"), graphvizDirectory);
    } else {
      // Topology rendering is only needed for the import preview. Keep normal
      // authored simulations independent of Graphviz/plugin setup.
      environment.remove(QStringLiteral("DPSIM_GUI_TOPOLOGY_SVG"));
      environment.remove(QStringLiteral("DPSIM_GUI_TOPOLOGY_READY"));
    }
    const QString runRoot = previewOnly ? QStringLiteral("cxx-previews")
                                        : QStringLiteral("cxx-runs");
    const QString runDirectory =
        QDir(GuiPaths::appDataDirectory())
            .filePath(
                QStringLiteral("%1/%2-%3")
                    .arg(runRoot, target,
                         QUuid::createUuid().toString(QUuid::WithoutBraces)));
    if (!QDir().mkpath(runDirectory))
      throw std::runtime_error(
          "Could not create an isolated run directory for the C++ example.");

    if (previewOnly) {
      // Run previews from an isolated writable directory, while preserving
      // the repository-relative input paths used by some bundled examples.
      QDir previewDirectory(runDirectory);
      previewDirectory.mkpath(QStringLiteral("logs"));
      const QDir sourceRoot(QDir(QStringLiteral(DPSIM_GUI_DATA_DIR))
                                .absoluteFilePath(QStringLiteral("../..")));
      for (const QString &relativePath :
           {QStringLiteral("configs"), QStringLiteral("dpsim")}) {
        const QString linkPath = previewDirectory.filePath(relativePath);
        if (!QFileInfo::exists(linkPath))
          QFile::link(sourceRoot.filePath(relativePath), linkPath);
      }
    }

    QProcess child;
    child.setProcessEnvironment(environment);
    child.setProgram(executable);
    if (previewOnly) {
      // These examples require explicit runtime choices; their library
      // defaults are intentionally unset, which makes standalone execution
      // fail before the topology is rendered.
      if (target == QStringLiteral("DP_Multimachine_DQ_Parallel"))
        child.setArguments({QStringLiteral("-o"), QStringLiteral("gen=2"),
                            QStringLiteral("-o"), QStringLiteral("threads=0"),
                            QStringLiteral("-o"), QStringLiteral("seq=0")});
      else if (target ==
                   QStringLiteral("DP_Inverter_Grid_Parallel_FreqSplit") ||
               target ==
                   QStringLiteral("DP_Inverter_Grid_Sequential_FreqSplit"))
        child.setArguments({QStringLiteral("-o"), QStringLiteral("threads=0"),
                            QStringLiteral("-o"), QStringLiteral("seq=0")});
    }
    child.setWorkingDirectory(runDirectory);
    child.setProcessChannelMode(QProcess::MergedChannels);
    child.start();
    if (!child.waitForStarted(10000))
      throw std::runtime_error(
          QStringLiteral("Could not launch C++ example %1: %2")
              .arg(target, child.errorString())
              .toStdString());
    QByteArray usableSvgSnapshot;
    auto snapshotUsableTopology = [&]() {
      QFile candidateFile(svgPath);
      if (!candidateFile.open(QIODevice::ReadOnly))
        return false;
      const QByteArray candidate = candidateFile.readAll();
      if (!candidate.contains("<svg") ||
          !candidate.trimmed().endsWith("</svg>"))
        return false;
      const QVariantMap topology =
          DpsimTopologyLayout{}.parseRenderedTopology(svgPath, 1600.0, 900.0);
      if (topology.value(QStringLiteral("buses")).toList().isEmpty() ||
          topology.value(QStringLiteral("components")).toList().isEmpty())
        return false;
      usableSvgSnapshot = candidate;
      return true;
    };
    if (previewOnly) {
      const auto previewCancelled = [&stopRequested]() {
        return stopRequested && stopRequested->load();
      };
      QElapsedTimer previewTimer;
      previewTimer.start();
      while (child.state() != QProcess::NotRunning &&
             !previewCancelled() && !QFileInfo::exists(readyPath) &&
             previewTimer.elapsed() < 30000) {
        child.waitForFinished(50);
      }
      // C++ examples can call setSystem repeatedly while sweeping parameters.
      // Import the first complete, usable topology rather than waiting for
      // the whole simulation sweep; the process may rewrite the same SVG for
      // each subsequent run.
      if (child.state() != QProcess::NotRunning &&
          QFileInfo::exists(readyPath)) {
        QElapsedTimer settleTimer;
        settleTimer.start();
        while (child.state() != QProcess::NotRunning &&
               !previewCancelled() && settleTimer.elapsed() < 10000) {
          if (snapshotUsableTopology())
            break;
          child.waitForFinished(25);
        }
      }
      if (child.state() != QProcess::NotRunning) {
        child.terminate();
        if (!child.waitForFinished(1000))
          child.kill();
        child.waitForFinished(1000);
      }
      if (previewCancelled()) {
        QDir(runDirectory).removeRecursively();
        return {};
      }
      if (usableSvgSnapshot.isEmpty())
        snapshotUsableTopology();
      if (!usableSvgSnapshot.isEmpty()) {
        QFile snapshotFile(svgPath);
        if (snapshotFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
          snapshotFile.write(usableSvgSnapshot);
          snapshotFile.close();
        }
      }
      QVariantMap preview{
          {QStringLiteral("caseName"), entry.value(QStringLiteral("name"))},
          {QStringLiteral("executionKind"),
           QStringLiteral("standalone-cxx-preview")},
          {QStringLiteral("externalLog"), QString::fromUtf8(child.readAll())}};
      if (QFileInfo::exists(svgPath)) {
        preview.insert(QStringLiteral("topology"),
                       DpsimTopologyLayout{}.parseRenderedTopology(
                           svgPath, 1600.0, 900.0));
      }
      QDir(runDirectory).removeRecursively();
      return preview;
    }
    while (!child.waitForFinished(100)) {
      if (stopRequested && stopRequested->load()) {
        child.terminate();
        if (!child.waitForFinished(2500))
          child.kill();
        child.waitForFinished(2500);
        const CsvSamples partial = loadTimeSeriesCsvs(runDirectory);
        QVariantMap stopped{
            {QStringLiteral("caseName"), entry.value(QStringLiteral("name"))},
            {QStringLiteral("executionKind"), QStringLiteral("standalone-cxx")},
            {QStringLiteral("externalLog"), QString::fromUtf8(child.readAll())},
            {QStringLiteral("cancelled"), true},
            {QStringLiteral("time"), partial.times},
            {QStringLiteral("plotSeries"), partial.series},
            {QStringLiteral("rawDataSources"), partial.rawDataSources},
            {QStringLiteral("rawSampleCount"), partial.rawSampleCount},
            {QStringLiteral("sampleCount"), partial.sampleCount}};
        if (QFileInfo::exists(svgPath)) {
          stopped.insert(QStringLiteral("topology"),
                         DpsimTopologyLayout{}.parseRenderedTopology(
                             svgPath, 1600.0, 900.0));
        }
        return stopped;
      }
    }
    const QString output = QString::fromUtf8(child.readAll());
    if (child.exitStatus() != QProcess::NormalExit || child.exitCode() != 0)
      throw std::runtime_error(
          QStringLiteral("C++ example %1 failed (exit %2):\n%3")
              .arg(target)
              .arg(child.exitCode())
              .arg(output)
              .toStdString());
    const CsvSamples logged = loadTimeSeriesCsvs(runDirectory);
    QVariantMap completed{
        {QStringLiteral("caseName"), entry.value(QStringLiteral("name"))},
        {QStringLiteral("executionKind"), QStringLiteral("standalone-cxx")},
        {QStringLiteral("externalLog"), output},
        {QStringLiteral("cancelled"), false},
        {QStringLiteral("time"), logged.times},
        {QStringLiteral("plotSeries"), logged.series},
        {QStringLiteral("rawDataSources"), logged.rawDataSources},
        {QStringLiteral("rawSampleCount"), logged.rawSampleCount},
        {QStringLiteral("sampleCount"), logged.sampleCount},
        {QStringLiteral("mode"), QStringLiteral("As authored")}};
    if (QFileInfo::exists(svgPath)) {
      completed.insert(
          QStringLiteral("topology"),
          DpsimTopologyLayout{}.parseRenderedTopology(svgPath, 1600.0, 900.0));
    }
    return completed;
  }
  if (templateId == QStringLiteral("ieee9-pf")) {
    const QVariantMap canvasNetwork = withLoggingOptions(
        configuration.value(QStringLiteral("_canvasNetworkConfiguration"))
            .toMap());
    if (!canvasNetwork.isEmpty())
      return DpsimNetworkRunner{}.run(mode, canvasNetwork, stopRequested,
                                      progress);
    if (mode != QStringLiteral("PF"))
      throw std::runtime_error(
          "The built-in IEEE 9-bus dynamic model has not been migrated to "
          "three-phase SSN components. Dynamic simulation is unavailable for "
          "this template until an SSN canvas model is provided.");
    QVariantMap results = DpsimPowerFlow{}.solveIeee9(configuration);
    results.insert(QStringLiteral("mode"), mode);
    results.insert(QStringLiteral("caseName"),
                   QStringLiteral("IEEE 9-bus power flow"));
    results.insert(QStringLiteral("xAxisLabel"), QStringLiteral("Bus number"));
    results.insert(QStringLiteral("xAxisUnit"), QString{});
    QVariantList labels;
    for (qsizetype i = 0;
         i < results.value(QStringLiteral("voltagePu")).toList().size(); ++i)
      labels.push_back(QStringLiteral("Bus %1").arg(i + 1));
    results.insert(QStringLiteral("labels"), labels);
    return results;
  }
  if (templateId == QStringLiteral("ieee39") ||
      templateId == QStringLiteral("ieee118") ||
      templateId == QStringLiteral("cim-import")) {
    const QVariantMap canvasNetwork = withLoggingOptions(
        configuration.value(QStringLiteral("_canvasNetworkConfiguration"))
            .toMap());
    if (!canvasNetwork.isEmpty())
      return DpsimNetworkRunner{}.run(mode, canvasNetwork, stopRequested,
                                      progress);
    return DpsimNetworkRunner{}.run(mode, configuration, stopRequested,
                                    progress);
  }
  if (templateId == QStringLiteral("slack-piline-load"))
    return DpsimNetworkRunner{}.run(mode, configuration, stopRequested,
                                    progress);
  throw std::invalid_argument("Choose a supported C++ simulation template.");
}
