// SPDX-License-Identifier: MPL-2.0

#include "SimulationAdapter.h"
#include "DpsimEmt3CaseGenerator.h"
#include "DpsimExternalSimulationRunner.h"
#include "GuiTimeSeriesCsvReader.h"

#include "DpsimNetworkRunner.h"
#include "DpsimPowerFlow.h"
#include "GuiPaths.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>

#include <stdexcept>

namespace {
QString preferredExamplesManifestPath() {
  const QString buildManifest = QStringLiteral(DPSIM_GUI_CXX_MANIFEST);
  return GuiPaths::preferredPath(buildManifest,
                                 GuiPaths::installedExamplesManifestPath(),
                                 GuiPaths::runningFromBuildTree());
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

} // namespace

QVariantMap
DpsimSimulationAdapter::decimateSeriesForDisplay(const QVector<double> &times,
                                                 const QVector<double> &values,
                                                 qsizetype maxPoints) {
  return GuiTimeSeriesCsvReader::decimate(times, values, maxPoints);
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
    if (!GuiPaths::runningFromBuildTree())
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
    return DpsimExternalSimulationRunner::runGeneratedEmtCase(
        source, configuration, stopRequested, progress);
  }
  if (templateId.startsWith(QStringLiteral("cpp-")))
    return DpsimExternalSimulationRunner::runCppExample(
        templates(), templateId, configuration, stopRequested);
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
