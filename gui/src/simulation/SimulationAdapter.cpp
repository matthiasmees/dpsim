// SPDX-License-Identifier: MPL-2.0

#include "SimulationAdapter.h"
#include "DpsimCanvasInProcessEmtAdapter.h"
#include "DpsimCanvasNetworkAdapter.h"
#include "DpsimCppExampleRunner.h"
#include "DpsimEmt3CaseGenerator.h"
#include "DpsimExternalSimulationRunner.h"
#include "DpsimIeee9NetworkAdapter.h"
#include "DpsimIeee9Runner.h"
#include "GuiTimeSeriesCsvReader.h"

#include "DpsimNetworkRunner.h"
#include "DpsimPowerFlow.h"
#include "GuiDefaultNetworkConfiguration.h"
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
        QVariantMap{{"id", "cpp-readonly"},
                    {"name", "Read-only C++ source"},
                    {"source", "Source text embedded in the project"},
                    {"modes", QStringList{"As authored"}},
                    {"pickerVisible", false},
                    {"executionKind", "read-only-cxx"}},
        QVariantMap{
            {"id", "emt3-canvas"},
            {"name", "New SSN network canvas"},
            {"source", "Shared topology with registered domain models"},
            {"modes", QStringList{"PF", "SP", "DP", "DP-DC", "EMT", "EMT-DC"}},
            {"executionKind", "generated-emt3"}},
        QVariantMap{
            {"id", "ieee9-pf"},
            {"name", "IEEE 9-bus system"},
            {"source", "dpsim/examples/cxx/Examples.h · IEEE9::ScenarioConfig"},
            {"modes", QStringList{"PF", "SP", "DP", "EMT"}},
            {"initialConfiguration",
             GuiDefaultNetworkConfiguration::ieee9Network()}},
        QVariantMap{
            {"id", "hvdc-transmission"},
            {"name", "HVDC transmission line"},
            {"source", "SSN MMC point-to-point · AC/DC network"},
            {"description",
             "Two controlled SSN MMC stations connected by bipolar DC cables, "
             "with a coupled AC/DC operating point."},
            {"modes", QStringList{"PF", "SP", "DP", "EMT"}},
            {"initialConfiguration",
             GuiDefaultNetworkConfiguration::hvdcTransmissionNetwork()}},
        QVariantMap{
            {"id", "slack-piline-load"},
            {"name", "Editable slack + PiLine + PQ network"},
            {"source", "dpsim/examples/cxx/Circuits/"
                       "DP_Slack_PiLine_PQLoad_with_PF_Init.cpp"},
            {"modes", QStringList{"PF", "SP", "DP", "DP-DC", "EMT", "EMT-DC"}}},
        QVariantMap{{"id", "ieee39"},
                    {"name", "IEEE 39-bus benchmark"},
                    {"source", "MATPOWER case39 · PF / SP / DP / EMT"},
                    {"modes", QStringList{"PF", "SP", "DP", "EMT"}},
                    {"initialConfiguration", ieee39}},
        QVariantMap{{"id", "ieee118"},
                    {"name", "IEEE 118-bus benchmark"},
                    {"source", "MATPOWER case118 · PF / SP / DP / EMT"},
                    {"modes", QStringList{"PF", "SP", "DP", "EMT"}},
                    {"initialConfiguration", ieee118}},
        QVariantMap{{"id", "cim-import"},
                    {"name", "Imported CIM network"},
                    {"source", "Imported CIM / CGMES XML"},
                    {"modes", QStringList{"PF", "SP", "DP", "EMT"}},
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
      // The adapted MATLAB MMC point-to-point example is a first-class
      // reference case in the UI. Keep its C++ target behind the normal
      // standalone-example runner so it can be built on demand in a checkout,
      // while giving it a stable, user-facing name in the library.
      if (entry.value(QStringLiteral("id")).toString() ==
          QStringLiteral("cpp-EMT_SSN_MMC_Matlab_P2P_HotStart")) {
        entry.insert(QStringLiteral("name"),
                     QStringLiteral("HVDC transmission line · C++ reference"));
        entry.insert(
            QStringLiteral("source"),
            QStringLiteral("Runnable SSN MMC point-to-point · AC/DC EMT"));
        entry.insert(QStringLiteral("description"),
                     QStringLiteral("Two controlled SSN MMC stations joined "
                                    "by a bipolar DC cable and connected to "
                                    "three-phase AC grids."));
        entry.insert(QStringLiteral("busCount"), 16);
        entry.insert(QStringLiteral("componentCount"), 22);
        entry.insert(
            QStringLiteral("argumentBindings"),
            QVariantList{QVariantMap{{QStringLiteral("configurationKey"),
                                      QStringLiteral("timeStepSeconds")},
                                     {QStringLiteral("defaultValue"), 20e-6}},
                         QVariantMap{{QStringLiteral("configurationKey"),
                                      QStringLiteral("simulationTimeSeconds")},
                                     {QStringLiteral("defaultValue"), 1.0}}});
        const auto bus = [](const QString &id, double x, double y) {
          return QVariantMap{{QStringLiteral("id"), id},
                             {QStringLiteral("x"), x},
                             {QStringLiteral("y"), y}};
        };
        entry.insert(
            QStringLiteral("previewBuses"),
            QVariantList{bus(QStringLiteral("AC source L"), 0.04, 0.24),
                         bus(QStringLiteral("AC bus L"), 0.16, 0.24),
                         bus(QStringLiteral("TR L HV"), 0.27, 0.24),
                         bus(QStringLiteral("MMC L AC"), 0.39, 0.24),
                         bus(QStringLiteral("MMC R AC"), 0.61, 0.24),
                         bus(QStringLiteral("TR R HV"), 0.73, 0.24),
                         bus(QStringLiteral("AC bus R"), 0.84, 0.24),
                         bus(QStringLiteral("AC source R"), 0.96, 0.24),
                         bus(QStringLiteral("DC rectifier +"), 0.39, 0.60),
                         bus(QStringLiteral("DC midpoint +"), 0.50, 0.60),
                         bus(QStringLiteral("DC inverter +"), 0.61, 0.60),
                         bus(QStringLiteral("DC rectifier -"), 0.39, 0.80),
                         bus(QStringLiteral("DC midpoint -"), 0.50, 0.80),
                         bus(QStringLiteral("DC inverter -"), 0.61, 0.80),
                         bus(QStringLiteral("DC ground RC +"), 0.26, 0.66),
                         bus(QStringLiteral("DC ground RC -"), 0.26, 0.88)});
        const auto branch = [](const QString &from, const QString &to) {
          return QVariantMap{{QStringLiteral("from"), from},
                             {QStringLiteral("to"), to}};
        };
        entry.insert(
            QStringLiteral("previewLines"),
            QVariantList{
                branch(QStringLiteral("AC source L"),
                       QStringLiteral("AC bus L")),
                branch(QStringLiteral("AC bus L"), QStringLiteral("TR L HV")),
                branch(QStringLiteral("TR L HV"), QStringLiteral("MMC L AC")),
                branch(QStringLiteral("MMC R AC"), QStringLiteral("TR R HV")),
                branch(QStringLiteral("TR R HV"), QStringLiteral("AC bus R")),
                branch(QStringLiteral("AC bus R"),
                       QStringLiteral("AC source R")),
                branch(QStringLiteral("DC rectifier +"),
                       QStringLiteral("DC midpoint +")),
                branch(QStringLiteral("DC midpoint +"),
                       QStringLiteral("DC inverter +")),
                branch(QStringLiteral("DC inverter -"),
                       QStringLiteral("DC midpoint -")),
                branch(QStringLiteral("DC midpoint -"),
                       QStringLiteral("DC rectifier -"))});
      }
      const bool multiDomain = modeSet.contains(QStringLiteral("PF")) &&
                               modeSet.contains(QStringLiteral("DP")) &&
                               modeSet.contains(QStringLiteral("EMT"));
      entry.insert(
          QStringLiteral("modes"),
          multiDomain
              ? (modeSet.contains(QStringLiteral("SP"))
                     ? QStringList{QStringLiteral("PF"), QStringLiteral("SP"),
                                   QStringLiteral("DP"), QStringLiteral("EMT")}
                     : QStringList{QStringLiteral("PF"), QStringLiteral("DP"),
                                   QStringLiteral("EMT")})
              : QStringList{QStringLiteral("As authored")});
      if (entry.value(QStringLiteral("id")).toString() ==
          QStringLiteral("cpp-EMT_SSN_MMC_Matlab_P2P_HotStart"))
        entry.insert(QStringLiteral("modes"),
                     QStringList{QStringLiteral("EMT")});
      entry.insert(QStringLiteral("pickerVisible"), multiDomain);
      entry.insert(QStringLiteral("executionKind"),
                   QStringLiteral("standalone-cxx"));
      result.push_back(entry);
    }
    return result;
  }();
  return m_cppExamples.mergeInto(cached);
}

void DpsimSimulationAdapter::registerCppExample(const QVariantMap &entry) {
  m_cppExamples.registerSessionExample(entry);
}

void DpsimSimulationAdapter::setIntegratedCppExamples(
    const QVariantList &entries) {
  m_cppExamples.setIntegratedExamples(entries);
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
    if (mode == QStringLiteral("PF") || mode == QStringLiteral("SP") ||
        mode == QStringLiteral("DP") || mode == QStringLiteral("DP-DC")) {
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
          DpsimCanvasInProcessEmtAdapter::toNetworkConfiguration(configuration);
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
    return DpsimCppExampleRunner::run(templates(), templateId, configuration,
                                      stopRequested);
  if (templateId == QStringLiteral("ieee9-pf")) {
    const QVariantMap canvasNetwork = withLoggingOptions(
        configuration.value(QStringLiteral("_canvasNetworkConfiguration"))
            .toMap());
    if (!canvasNetwork.isEmpty())
      return DpsimNetworkRunner{}.run(mode, canvasNetwork, stopRequested,
                                      progress);
    if (mode == QStringLiteral("DP") || mode == QStringLiteral("EMT")) {
      if (!configuration.value(QStringLiteral("events")).toList().isEmpty()) {
        const QVariantMap network =
            DpsimIeee9NetworkAdapter::dynamicNetworkInput(
                withLoggingOptions(configuration));
        return DpsimNetworkRunner{}.run(mode, network, stopRequested, progress);
      }
      return DpsimIeee9Runner{}.run(mode, withLoggingOptions(configuration),
                                    stopRequested, progress);
    }
    if (mode == QStringLiteral("SP")) {
      const QVariantMap network = DpsimIeee9NetworkAdapter::dynamicNetworkInput(
          withLoggingOptions(configuration));
      return DpsimNetworkRunner{}.run(mode, network, stopRequested, progress);
    }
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
  if (templateId == QStringLiteral("hvdc-transmission"))
    return DpsimNetworkRunner{}.run(mode, configuration, stopRequested,
                                    progress);
  throw std::invalid_argument("Choose a supported C++ simulation template.");
}
