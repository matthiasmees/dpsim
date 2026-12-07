#include "CimImportVerifier.h"

#include "GuiController.h"
#include "GuiPaths.h"
#include "SimulationAdapter.h"

#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QMap>
#include <QRegularExpression>
#include <QSet>
#include <QTemporaryDir>
#include <QTextStream>
#include <QTimer>
#include <QUrl>

#include <algorithm>
#include <cmath>
#include <exception>
#include <iostream>
#include <stdexcept>
#include <string>

int verifyCimImport(const QStringList &arguments) {
  const int cimVerifyIndex =
      arguments.indexOf(QStringLiteral("--verify-cim-import"));
  if (cimVerifyIndex < 0)
    return EXIT_FAILURE;
  try {
    GuiController controller;
    QVariantList inputFiles;
    for (int i = cimVerifyIndex + 1; i < arguments.size(); ++i) {
      if (arguments[i].startsWith(QLatin1Char('-')))
        break;
      inputFiles.push_back(QUrl::fromLocalFile(arguments[i]));
    }
    const bool realProfiles = !inputFiles.isEmpty();
    if (!realProfiles) {
      const QString fixture =
          GuiPaths::dataFile(QStringLiteral("test-cim.xml"));
      inputFiles.push_back(QUrl::fromLocalFile(fixture));
    }
    QEventLoop importLoop;
    QObject::connect(&controller, &GuiController::cimImportingChanged,
                     &importLoop, [&controller, &importLoop]() {
                       if (!controller.cimImporting())
                         importLoop.quit();
                     });
    QTimer::singleShot(240000, &importLoop, &QEventLoop::quit);
    controller.importCimFilesAsync(inputFiles);
    if (controller.cimImporting())
      importLoop.exec();
    if (controller.cimImporting())
      throw std::runtime_error("CIM import did not finish before timeout.");
    if (!controller.errorTitle().isEmpty())
      throw std::runtime_error((controller.errorTitle() + QStringLiteral(": ") +
                                controller.errorDetails())
                                   .toStdString());
    const auto exportCimAndWait = [](GuiController &exporter,
                                     const QString &path) {
      QEventLoop exportLoop;
      QObject::connect(&exporter, &GuiController::cimExportingChanged,
                       &exportLoop, [&exporter, &exportLoop]() {
                         if (!exporter.cimExporting())
                           exportLoop.quit();
                       });
      QTimer::singleShot(240000, &exportLoop, &QEventLoop::quit);
      exporter.exportCimAsync(QUrl::fromLocalFile(path));
      if (exporter.cimExporting())
        exportLoop.exec();
      if (exporter.cimExporting())
        throw std::runtime_error("CIM export did not finish before timeout.");
    };
    const QVariantMap configuration = controller.configuration();
    const qsizetype busCount =
        configuration.value(QStringLiteral("buses")).toList().size();
    const qsizetype lineCount =
        configuration.value(QStringLiteral("lines")).toList().size();
    const qsizetype loadCount =
        configuration.value(QStringLiteral("loads")).toList().size();
    const QVariantList buses =
        configuration.value(QStringLiteral("buses")).toList();
    const QVariantList lines =
        configuration.value(QStringLiteral("lines")).toList();
    const QVariantList transformers =
        configuration.value(QStringLiteral("transformers")).toList();
    const QVariantList loads =
        configuration.value(QStringLiteral("loads")).toList();
    const QVariantList generators =
        configuration.value(QStringLiteral("generators")).toList();
    const QVariantList shunts =
        configuration.value(QStringLiteral("shunts")).toList();
    const QString cgmesAssessment =
        configuration.value(QStringLiteral("cgmesProfileAssessment"))
            .toString();
    const QStringList declaredReleases =
        configuration.value(QStringLiteral("cgmesProfileReleases"))
            .toStringList();
    const QStringList declaredProfiles =
        configuration.value(QStringLiteral("cgmesProfileUris")).toStringList();
    if (cgmesAssessment.isEmpty())
      throw std::runtime_error("CIM import did not report a CGMES profile "
                               "compatibility assessment.");
    if (!realProfiles &&
        (cgmesAssessment != QStringLiteral("declared-profiles-reviewed") ||
         !declaredReleases.contains(QStringLiteral("3.0")) ||
         configuration.value(QStringLiteral("cgmesFullModelCount")).toInt() !=
             3 ||
         !std::any_of(declaredProfiles.cbegin(), declaredProfiles.cend(),
                      [](const QString &profile) {
                        return profile.contains(
                            QStringLiteral("CoreEquipment"));
                      }) ||
         !configuration.value(QStringLiteral("cgmesCompatibilityWarnings"))
              .toStringList()
              .isEmpty()))
      throw std::runtime_error("CGMES profile compatibility metadata was not "
                               "classified correctly for the v3.0 fixture.");
    if (!realProfiles) {
      QFile fixtureFile(GuiPaths::dataFile(QStringLiteral("test-cim.xml")));
      if (!fixtureFile.open(QIODevice::ReadOnly))
        throw std::runtime_error(
            "Could not read the CGMES profile policy fixture.");
      const QByteArray completeFixture = fixtureFile.readAll();
      fixtureFile.close();
      QTemporaryDir profilePolicyDirectory;
      if (!profilePolicyDirectory.isValid())
        throw std::runtime_error(
            "Could not create the CGMES profile policy test directory.");
      const auto checkMissingRequiredProfile = [&completeFixture,
                                                &profilePolicyDirectory](
                                                   const QString &profile,
                                                   const QString &profileName) {
        QByteArray incompleteFixture = completeFixture;
        const QByteArray declaration = "    <md:Model.profile>" +
                                       profile.toUtf8() +
                                       "</md:Model.profile>\n";
        if (!incompleteFixture.contains(declaration))
          throw std::runtime_error(("CGMES test fixture is missing the " +
                                    profileName.toStdString() + " declaration.")
                                       .c_str());
        incompleteFixture.replace(declaration, QByteArray{});
        const QString path = profilePolicyDirectory.filePath(
            QStringLiteral("missing-%1-profile.xml")
                .arg(profileName.toLower().replace(QLatin1Char(' '),
                                                   QLatin1Char('-'))));
        QFile incompleteFile(path);
        if (!incompleteFile.open(QIODevice::WriteOnly) ||
            incompleteFile.write(incompleteFixture) !=
                incompleteFixture.size() ||
            !incompleteFile.flush())
          throw std::runtime_error(("Could not write the missing " +
                                    profileName.toStdString() + " fixture.")
                                       .c_str());
        incompleteFile.close();
        GuiController incompleteController;
        incompleteController.importCim(QUrl::fromLocalFile(path));
        if (!incompleteController.errorTitle().isEmpty())
          throw std::runtime_error(
              ("Missing " + profileName.toStdString() +
               " fixture import failed: " +
               incompleteController.errorDetails().toStdString())
                  .c_str());
        const QVariantMap incompleteConfiguration =
            incompleteController.configuration();
        const QStringList warnings =
            incompleteConfiguration
                .value(QStringLiteral("cgmesCompatibilityWarnings"))
                .toStringList();
        const QString expectedWarning =
            QStringLiteral("no declared %1 profile was found").arg(profileName);
        if (incompleteConfiguration
                    .value(QStringLiteral("cgmesProfileAssessment"))
                    .toString() != QStringLiteral("review-required") ||
            !std::any_of(warnings.cbegin(), warnings.cend(),
                         [&expectedWarning](const QString &warning) {
                           return warning.contains(expectedWarning);
                         }))
          throw std::runtime_error(
              ("Missing " + profileName.toStdString() +
               " profile did not require compatibility review.")
                  .c_str());
      };
      checkMissingRequiredProfile(
          QStringLiteral("http://iec.ch/TC57/ns/CIM/Topology-EU/3.0"),
          QStringLiteral("Topology"));
      checkMissingRequiredProfile(
          QStringLiteral(
              "http://iec.ch/TC57/ns/CIM/SteadyStateHypothesis-EU/3.0"),
          QStringLiteral("SteadyStateHypothesis"));
    }
    if (!declaredProfiles.isEmpty()) {
      std::cout
          << "CGMES profile assessment: " << cgmesAssessment.toStdString()
          << "; release(s): "
          << (declaredReleases.isEmpty()
                  ? "unidentified"
                  : declaredReleases.join(QStringLiteral(", ")).toStdString())
          << "; profile URIs: "
          << declaredProfiles.join(QStringLiteral(", ")).toStdString() << '\n';
      for (const QString &warning :
           configuration.value(QStringLiteral("cgmesCompatibilityWarnings"))
               .toStringList())
        std::cout << "CGMES profile review required: " << warning.toStdString()
                  << '\n';
    }
    QSet<QString> busIds;
    for (const QVariant &busValue : buses) {
      const QVariantMap bus = busValue.toMap();
      const QString id = bus.value(QStringLiteral("id")).toString();
      const double voltage =
          bus.value(QStringLiteral("nominalVoltageV")).toDouble();
      if (id.isEmpty() || busIds.contains(id))
        throw std::runtime_error(
            ("CIM import produced an empty or duplicate bus id: " +
             id.toStdString())
                .c_str());
      if (!std::isfinite(voltage) || voltage <= 0.0)
        throw std::runtime_error(
            ("CIM import produced an invalid nominal voltage for bus " +
             id.toStdString() + ": " + std::to_string(voltage))
                .c_str());
      busIds.insert(id);
    }
    const auto verifyBranches = [&busIds](const QVariantList &branches,
                                          const QString &kind) {
      for (const QVariant &branchValue : branches) {
        const QVariantMap branch = branchValue.toMap();
        const QString from = branch.value(QStringLiteral("from")).toString();
        const QString to = branch.value(QStringLiteral("to")).toString();
        if (from.isEmpty() || to.isEmpty() || from == to ||
            !busIds.contains(from) || !busIds.contains(to))
          throw std::runtime_error(
              ("CIM " + kind.toStdString() +
               " has missing or invalid terminal-to-bus connectivity.")
                  .c_str());
      }
    };
    verifyBranches(lines, QStringLiteral("line"));
    verifyBranches(transformers, QStringLiteral("transformer"));
    const QString sourceBus =
        configuration.value(QStringLiteral("sourceBus")).toString();
    const QString slackMachineId =
        configuration.value(QStringLiteral("slackMachineId")).toString();
    const double sourceVoltageKv =
        configuration.value(QStringLiteral("sourceVoltageKv")).toDouble();
    if (!busIds.contains(sourceBus) || slackMachineId.isEmpty() ||
        !std::isfinite(sourceVoltageKv) || sourceVoltageKv <= 0.0)
      throw std::runtime_error(
          "CIM import did not preserve a connected slack/reference machine.");
    const auto verifyDeviceBuses = [&busIds](const QVariantList &devices,
                                             const QString &kind) {
      for (const QVariant &deviceValue : devices) {
        const QVariantMap device = deviceValue.toMap();
        if (!busIds.contains(device.value(QStringLiteral("bus")).toString()))
          throw std::runtime_error(
              ("CIM " + kind.toStdString() +
               " is disconnected from the imported bus topology.")
                  .c_str());
      }
    };
    verifyDeviceBuses(loads, QStringLiteral("load"));
    verifyDeviceBuses(generators, QStringLiteral("generator"));
    verifyDeviceBuses(shunts, QStringLiteral("shunt"));
    if (controller.templateId() != QStringLiteral("cim-import") ||
        busCount < 2 || (lineCount == 0 && transformers.isEmpty()) ||
        loadCount == 0)
      throw std::runtime_error(
          QStringLiteral("CIM import produced %1 buses, %2 lines, %3 loads; "
                         "status: %4; error: %5")
              .arg(busCount)
              .arg(lineCount)
              .arg(loadCount)
              .arg(controller.status(), controller.errorDetails())
              .toStdString());
    if (!realProfiles && (busCount != 2 || lineCount != 1 || loadCount != 1))
      throw std::runtime_error(
          "CIM fixture did not produce the expected network.");
    if (!realProfiles &&
        configuration.value(QStringLiteral("slackMachineId")).toString() !=
            QStringLiteral("external_grid"))
      throw std::runtime_error(
          "CIM fallback did not select the external network injection as "
          "the reference source.");
    if (!realProfiles && (shunts.size() != 1 ||
                          std::abs(shunts.first()
                                       .toMap()
                                       .value(QStringLiteral("susceptanceS"))
                                       .toDouble() -
                                   0.00002) > 1e-12))
      throw std::runtime_error(
          "CIM shunt susceptance was not mapped to the connected bus.");
    if (realProfiles) {
      const bool hasValidTransformer = std::any_of(
          transformers.cbegin(), transformers.cend(), [](const QVariant &v) {
            const QVariantMap transformer = v.toMap();
            return transformer.value(QStringLiteral("nominalVoltagePrimaryV"))
                           .toDouble() > 0.0 &&
                   transformer.value(QStringLiteral("nominalVoltageSecondaryV"))
                           .toDouble() > 0.0 &&
                   transformer.value(QStringLiteral("ratedPowerVA"))
                           .toDouble() > 0.0;
          });
      const bool hasEnergizedLoad =
          std::any_of(loads.cbegin(), loads.cend(), [](const QVariant &v) {
            return v.toMap().value(QStringLiteral("activePowerKw")).toDouble() >
                   0.0;
          });
      const bool hasRatedGenerator = std::any_of(
          generators.cbegin(), generators.cend(), [](const QVariant &v) {
            return v.toMap().value(QStringLiteral("ratedPowerVA")).toDouble() >
                   0.0;
          });
      if ((!transformers.isEmpty() && !hasValidTransformer) ||
          generators.isEmpty() || !hasRatedGenerator || !hasEnergizedLoad)
        throw std::runtime_error(
            "Real CGMES profiles did not map transformer nameplates, "
            "generator ratings, and load power into connected equipment.");
    }
    if (realProfiles && !generators.isEmpty()) {
      const QString generatorId =
          generators.first().toMap().value(QStringLiteral("id")).toString();
      for (const QString &dynamicMode :
           {QStringLiteral("DP"), QStringLiteral("EMT")}) {
        controller.setMode(dynamicMode);
        const int eventIndex =
            controller.addCanvasEvent(QStringLiteral("setpoint"));
        if (eventIndex < 0)
          throw std::runtime_error(
              ("CIM " + dynamicMode.toStdString() +
               " canvas did not offer the mapped SSN synchronous-generator "
               "mechanical-power event.")
                  .c_str());
        controller.updateCanvasEvent(eventIndex, QStringLiteral("target"),
                                     generatorId);
        const QVariantList guiEvents =
            controller.configuration().value(QStringLiteral("events")).toList();
        const QVariantMap event = guiEvents.at(eventIndex).toMap();
        if (event.value(QStringLiteral("target")).toString() != generatorId ||
            event.value(QStringLiteral("parameter")).toString() !=
                QStringLiteral("activePowerW"))
          throw std::runtime_error(
              ("CIM " + dynamicMode.toStdString() +
               " canvas selected the wrong synchronous-generator event "
               "target.")
                  .c_str());
        controller.removeCanvasEvent(eventIndex);
      }
    }
    DpsimSimulationAdapter adapter;
    const QStringList modes{QStringLiteral("PF"), QStringLiteral("DP"),
                            QStringLiteral("EMT")};
    for (const QString &mode : modes) {
      QVariantMap modeConfiguration = configuration;
      if (mode != QStringLiteral("PF")) {
        // Imported benchmark cases must exercise the same registered SSN
        // path in both dynamic domains. Keep the verifier short and
        // deterministic while retaining enough samples for waveform checks.
        modeConfiguration.insert(QStringLiteral("timeStepSeconds"), 5e-5);
        modeConfiguration.insert(QStringLiteral("simulationTimeSeconds"), 0.02);
      }
      const QVariantMap result =
          adapter.run(mode, controller.templateId(), modeConfiguration);
      const bool hasResults =
          mode == QStringLiteral("PF")
              ? !result.value(QStringLiteral("voltagePu")).toList().isEmpty()
              : !result.value(QStringLiteral("plotSeries")).toList().isEmpty();
      if (!hasResults)
        throw std::runtime_error(
            ("CIM import produced no " + mode.toStdString() + " plot data.")
                .c_str());
      if (mode != QStringLiteral("PF")) {
        const QVariantList series =
            result.value(QStringLiteral("plotSeries")).toList();
        bool hasFiniteElectricalWaveform = false;
        bool hasCimNamedLoadSignal = loads.isEmpty();
        QStringList loadDisplayNames;
        for (const QVariant &loadValue : loads) {
          const QVariantMap load = loadValue.toMap();
          const QString loadName =
              load.value(QStringLiteral("displayName"),
                         load.value(QStringLiteral("name")))
                  .toString()
                  .trimmed();
          if (!loadName.isEmpty() &&
              !QRegularExpression(
                   QStringLiteral("[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-"
                                  "[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-"
                                  "[0-9a-fA-F]{12}"))
                   .match(loadName)
                   .hasMatch())
            loadDisplayNames.push_back(loadName);
        }
        for (const QVariant &entry : series) {
          const QVariantMap signal = entry.toMap();
          const QString signalName =
              signal.value(QStringLiteral("name")).toString();
          const bool loadPowerSignal =
              signalName.startsWith(QStringLiteral("Active power · ")) ||
              signalName.startsWith(QStringLiteral("Reactive power · ")) ||
              signalName.startsWith(
                  QStringLiteral("Measured active power · ")) ||
              signalName.startsWith(
                  QStringLiteral("Measured reactive power · "));
          if (loadPowerSignal &&
              std::any_of(loadDisplayNames.cbegin(), loadDisplayNames.cend(),
                          [&signalName](const QString &loadName) {
                            return signalName.contains(loadName,
                                                       Qt::CaseInsensitive);
                          }))
            hasCimNamedLoadSignal = true;
          const bool electricalSignal =
              signalName.startsWith(QStringLiteral("Voltage at ")) ||
              signalName.startsWith(QStringLiteral("Current in ")) ||
              signalName.startsWith(QStringLiteral("Current from "));
          if (!electricalSignal)
            continue;
          const QVariantList values =
              signal.value(QStringLiteral("values")).toList();
          if (values.size() < 2)
            continue;
          double minimum = std::numeric_limits<double>::infinity();
          double maximum = -std::numeric_limits<double>::infinity();
          for (const QVariant &sample : values) {
            const double value = sample.toDouble();
            if (!std::isfinite(value))
              throw std::runtime_error(("CIM " + mode.toStdString() +
                                        " produced a non-finite waveform for " +
                                        signalName.toStdString())
                                           .c_str());
            minimum = std::min(minimum, value);
            maximum = std::max(maximum, value);
          }
          hasFiniteElectricalWaveform |= maximum - minimum > 1e-12;
        }
        if (result.value(QStringLiteral("sampleCount")).toInt() < 2 ||
            !hasFiniteElectricalWaveform || !hasCimNamedLoadSignal)
          throw std::runtime_error(
              ("CIM " + mode.toStdString() +
               " run did not produce a finite, varying electrical SSN "
               "waveform with a CIM-named load power signal.")
                  .c_str());
      }
      if (realProfiles && mode == QStringLiteral("PF") &&
          !result.value(QStringLiteral("converged")).toBool())
        throw std::runtime_error(
            "The real CGMES CIM power flow did not converge.");
      std::cout << "CIM " << (realProfiles ? "real profiles " : "fixture ")
                << mode.toStdString() << ": "
                << result.value(QStringLiteral("sampleCount")).toInt()
                << " samples, " << busCount << " buses, " << lineCount
                << " lines, " << loadCount << " loads, " << generators.size()
                << " generators, " << transformers.size() << " transformers"
                << (result.contains(QStringLiteral("converged"))
                        ? (result.value(QStringLiteral("converged")).toBool()
                               ? ", converged\n"
                               : ", not converged (last iterate plotted)\n")
                        : "\n");
      if (realProfiles && mode != QStringLiteral("PF") &&
          !generators.isEmpty()) {
        const QVariantMap generator = generators.first().toMap();
        const QString generatorId =
            generator.value(QStringLiteral("id")).toString();
        const double ratedPower =
            generator.value(QStringLiteral("ratedPowerVA")).toDouble();
        const double currentPower =
            generator
                .value(QStringLiteral("activePowerW"),
                       generator.value(QStringLiteral("activePowerKw"))
                               .toDouble() *
                           1000.0)
                .toDouble();
        const double mechanicalPowerSetpoint =
            currentPower > 0.0 ? currentPower * 0.8 : ratedPower * 0.1;
        if (generatorId.isEmpty() || ratedPower <= 0.0 ||
            mechanicalPowerSetpoint > ratedPower)
          throw std::runtime_error(
              "Imported CIM generator has no valid rating for the SSN "
              "mechanical-power event regression.");
        QVariantMap eventConfiguration = modeConfiguration;
        eventConfiguration.insert(
            QStringLiteral("events"),
            QVariantList{QVariantMap{
                {QStringLiteral("timeSeconds"), 0.01},
                {QStringLiteral("type"), QStringLiteral("setpoint")},
                {QStringLiteral("target"), generatorId},
                {QStringLiteral("parameter"), QStringLiteral("activePowerW")},
                {QStringLiteral("value"), mechanicalPowerSetpoint}}});
        const QVariantMap eventResult =
            adapter.run(mode, controller.templateId(), eventConfiguration);
        const QVariantList baselineSeries =
            result.value(QStringLiteral("plotSeries")).toList();
        const QVariantList eventSeries =
            eventResult.value(QStringLiteral("plotSeries")).toList();
        double maximumFrequencyChange = 0.0;
        for (const QVariant &baselineEntry : baselineSeries) {
          const QVariantMap baseline = baselineEntry.toMap();
          const QString signalName =
              baseline.value(QStringLiteral("name")).toString();
          if (!signalName.startsWith(QStringLiteral("Frequency · ")))
            continue;
          const auto changedEntry = std::find_if(
              eventSeries.cbegin(), eventSeries.cend(),
              [&signalName](const QVariant &entry) {
                return entry.toMap().value(QStringLiteral("name")).toString() ==
                       signalName;
              });
          if (changedEntry == eventSeries.cend())
            continue;
          const QVariantList baselineValues =
              baseline.value(QStringLiteral("values")).toList();
          const QVariantList baselineTimes =
              baseline.value(QStringLiteral("times")).toList();
          const QVariantMap changed = changedEntry->toMap();
          const QVariantList changedValues =
              changed.value(QStringLiteral("values")).toList();
          const QVariantList changedTimes =
              changed.value(QStringLiteral("times")).toList();
          const qsizetype count =
              std::min({baselineValues.size(), baselineTimes.size(),
                        changedValues.size(), changedTimes.size()});
          for (qsizetype sample = 0; sample < count; ++sample) {
            if (baselineTimes.at(sample).toDouble() < 0.015 ||
                changedTimes.at(sample).toDouble() < 0.015)
              continue;
            maximumFrequencyChange =
                std::max(maximumFrequencyChange,
                         std::abs(changedValues.at(sample).toDouble() -
                                  baselineValues.at(sample).toDouble()));
          }
        }
        if (eventResult.value(QStringLiteral("sampleCount")).toInt() < 2 ||
            !std::isfinite(maximumFrequencyChange) ||
            maximumFrequencyChange < 1e-7)
          throw std::runtime_error(
              ("CIM " + mode.toStdString() +
               " SSN synchronous-generator mechanical-power event did not "
               "change its measured frequency.")
                  .c_str());
      }
    }
    QTemporaryDir roundTripFolder;
    if (!roundTripFolder.isValid())
      throw std::runtime_error("Could not create a temporary folder for the "
                               "CIM round-trip check.");
    const QString exportedPath =
        roundTripFolder.filePath(QStringLiteral("round-trip.xml"));
    QString phaseTestTransformerId;
    if (!transformers.isEmpty()) {
      phaseTestTransformerId =
          transformers.first().toMap().value(QStringLiteral("id")).toString();
      constexpr double phaseTestValue = 0.125;
      if (phaseTestTransformerId.isEmpty() ||
          !controller.setComponentValue(
              QStringLiteral("transformer"), phaseTestTransformerId,
              QStringLiteral("phaseShiftRad"), phaseTestValue))
        throw std::runtime_error(
            "CIM transformer phase shift could not be edited before export.");
      bool phaseValueFound = false;
      for (const QVariant &entry : controller.configuration()
                                       .value(QStringLiteral("transformers"))
                                       .toList()) {
        const QVariantMap transformer = entry.toMap();
        if (transformer.value(QStringLiteral("id")).toString() ==
                phaseTestTransformerId &&
            std::abs(
                transformer.value(QStringLiteral("phaseShiftRad")).toDouble() -
                phaseTestValue) < 1e-12) {
          phaseValueFound = true;
          break;
        }
      }
      if (!phaseValueFound)
        throw std::runtime_error(
            "CIM transformer phase shift edit was not stored in the case.");
    }
    const QVariantMap roundTripSourceConfiguration = controller.configuration();
    exportCimAndWait(controller, exportedPath);
    if (!controller.errorTitle().isEmpty() || !QFileInfo::exists(exportedPath))
      throw std::runtime_error(
          ("CIM export failed: " + controller.errorDetails()).toStdString());
    GuiController roundTripController;
    roundTripController.importCim(QUrl::fromLocalFile(exportedPath));
    if (!roundTripController.errorTitle().isEmpty())
      throw std::runtime_error(
          ("CIM re-import failed: " + roundTripController.errorDetails())
              .toStdString());
    const QVariantMap roundTrip = roundTripController.configuration();
    for (const QString &key :
         {QStringLiteral("buses"), QStringLiteral("lines"),
          QStringLiteral("transformers"), QStringLiteral("loads"),
          QStringLiteral("generators"), QStringLiteral("shunts")}) {
      const QVariantList originalItems =
          roundTripSourceConfiguration.value(key).toList();
      const QVariantList roundTripItems = roundTrip.value(key).toList();
      if (roundTripItems.size() != originalItems.size())
        throw std::runtime_error(
            ("CIM round-trip changed the " + key.toStdString() + " count.")
                .c_str());
      const auto indexByStableIdentity = [&key](const QVariantList &items) {
        QMap<QString, QVariantMap> indexed;
        for (const QVariant &value : items) {
          const QVariantMap item = value.toMap();
          QString identity =
              item.value(QStringLiteral("cgmesMRID")).toString().trimmed();
          if (identity.isEmpty())
            identity = item.value(QStringLiteral("id")).toString().trimmed();
          if (identity.isEmpty() || indexed.contains(identity))
            throw std::runtime_error(
                ("CIM round-trip cannot uniquely identify a " +
                 key.toStdString() + " item.")
                    .c_str());
          indexed.insert(identity, item);
        }
        return indexed;
      };
      const QMap<QString, QVariantMap> originalByIdentity =
          indexByStableIdentity(originalItems);
      const QMap<QString, QVariantMap> restoredByIdentity =
          indexByStableIdentity(roundTripItems);
      if (originalByIdentity.keys() != restoredByIdentity.keys())
        throw std::runtime_error(
            ("CIM round-trip changed stable identities in the " +
             key.toStdString() + " collection.")
                .c_str());
      for (auto originalIt = originalByIdentity.cbegin();
           originalIt != originalByIdentity.cend(); ++originalIt) {
        const QVariantMap original = originalIt.value();
        const QVariantMap restored = restoredByIdentity.value(originalIt.key());
        if (original.value(QStringLiteral("cgmesMRID")) !=
                restored.value(QStringLiteral("cgmesMRID")) ||
            original.value(QStringLiteral("cgmesOriginalName")) !=
                restored.value(QStringLiteral("cgmesOriginalName")))
          throw std::runtime_error(("CIM round-trip changed the source mRID "
                                    "or original name for " +
                                    key.toStdString() + " item " +
                                    originalIt.key().toStdString() + ".")
                                       .c_str());
        if (key == QStringLiteral("generators") &&
            original.value(QStringLiteral("modelParameters")) !=
                restored.value(QStringLiteral("modelParameters")))
          throw std::runtime_error(
              ("CIM round-trip changed dynamic "
               "parameters or DY identity for " +
               original.value(QStringLiteral("name")).toString().toStdString())
                  .c_str());
        if (key == QStringLiteral("transformers") &&
            std::abs(original.value(QStringLiteral("ratioAbs")).toDouble() -
                     restored.value(QStringLiteral("ratioAbs")).toDouble()) >
                1e-8)
          throw std::runtime_error(
              ("CIM round-trip changed winding ratio for " +
               original.value(QStringLiteral("name")).toString().toStdString())
                  .c_str());
        if (key == QStringLiteral("transformers") &&
            std::abs(
                original.value(QStringLiteral("phaseShiftRad")).toDouble() -
                restored.value(QStringLiteral("phaseShiftRad")).toDouble()) >
                1e-10)
          throw std::runtime_error(
              ("CIM round-trip changed phase shift for " +
               original.value(QStringLiteral("name")).toString().toStdString())
                  .c_str());
        if (key == QStringLiteral("lines") &&
            std::abs(
                original.value(QStringLiteral("conductanceS")).toDouble() -
                restored.value(QStringLiteral("conductanceS")).toDouble()) >
                1e-12)
          throw std::runtime_error(
              ("CIM round-trip changed line shunt conductance for " +
               original.value(QStringLiteral("name")).toString().toStdString())
                  .c_str());
        if (key == QStringLiteral("shunts") &&
            (std::abs(
                 original.value(QStringLiteral("conductanceS")).toDouble() -
                 restored.value(QStringLiteral("conductanceS")).toDouble()) >
                 1e-12 ||
             std::abs(
                 original.value(QStringLiteral("susceptanceS")).toDouble() -
                 restored.value(QStringLiteral("susceptanceS")).toDouble()) >
                 1e-12))
          throw std::runtime_error(
              ("CIM round-trip changed shunt admittance for " +
               original.value(QStringLiteral("name")).toString().toStdString())
                  .c_str());
      }
    }
    if (roundTrip.value(QStringLiteral("slackMachineMRID")) !=
            configuration.value(QStringLiteral("slackMachineMRID")) ||
        roundTrip.value(QStringLiteral("sourceOriginalName")) !=
            configuration.value(QStringLiteral("sourceOriginalName")) ||
        std::abs(
            roundTrip.value(QStringLiteral("frequencyHz")).toDouble() -
            configuration.value(QStringLiteral("frequencyHz")).toDouble()) >
            1e-9)
      throw std::runtime_error(
          "CIM round-trip changed the reference machine, original name, or "
          "system frequency.");
    const QString unnamedProfilePath =
        roundTripFolder.filePath(QStringLiteral("unnamed-topology.xml"));
    const QByteArray unnamedProfile = R"xml(<?xml version="1.0"?>
<rdf:RDF xmlns:rdf="http://www.w3.org/1999/02/22-rdf-syntax-ns#"
 xmlns:cim="http://iec.ch/TC57/CIM-schema-cim16#">
 <cim:BaseVoltage rdf:ID="base20"><cim:BaseVoltage.nominalVoltage>20</cim:BaseVoltage.nominalVoltage></cim:BaseVoltage>
 <cim:VoltageLevel rdf:ID="level"><cim:VoltageLevel.BaseVoltage rdf:resource="#base20"/></cim:VoltageLevel>
 <cim:ConnectivityNode rdf:ID="node_a"><cim:ConnectivityNode.ConnectivityNodeContainer rdf:resource="#level"/></cim:ConnectivityNode>
 <cim:ConnectivityNode rdf:ID="node_b"><cim:ConnectivityNode.ConnectivityNodeContainer rdf:resource="#level"/></cim:ConnectivityNode>
 <cim:ExternalNetworkInjection rdf:ID="grid"><cim:ExternalNetworkInjection.ratedU>20</cim:ExternalNetworkInjection.ratedU></cim:ExternalNetworkInjection>
 <cim:ACLineSegment rdf:ID="branch"><cim:ACLineSegment.r>0.05</cim:ACLineSegment.r><cim:ACLineSegment.x>0.3</cim:ACLineSegment.x></cim:ACLineSegment>
 <cim:EnergyConsumer rdf:ID="consumer"><cim:EnergyConsumer.pfixed>5</cim:EnergyConsumer.pfixed><cim:EnergyConsumer.qfixed>1</cim:EnergyConsumer.qfixed></cim:EnergyConsumer>
 <cim:Terminal rdf:ID="t_grid"><cim:Terminal.ConductingEquipment rdf:resource="#grid"/><cim:Terminal.ConnectivityNode rdf:resource="#node_a"/></cim:Terminal>
 <cim:Terminal rdf:ID="t_branch_a"><cim:Terminal.ConductingEquipment rdf:resource="#branch"/><cim:Terminal.ConnectivityNode rdf:resource="#node_a"/></cim:Terminal>
 <cim:Terminal rdf:ID="t_branch_b"><cim:Terminal.ConductingEquipment rdf:resource="#branch"/><cim:Terminal.ConnectivityNode rdf:resource="#node_b"/></cim:Terminal>
 <cim:Terminal rdf:ID="t_consumer"><cim:Terminal.ConductingEquipment rdf:resource="#consumer"/><cim:Terminal.ConnectivityNode rdf:resource="#node_b"/></cim:Terminal>
</rdf:RDF>)xml";
    QFile unnamedProfileFile(unnamedProfilePath);
    if (!unnamedProfileFile.open(QIODevice::WriteOnly) ||
        unnamedProfileFile.write(unnamedProfile) != unnamedProfile.size() ||
        !unnamedProfileFile.flush())
      throw std::runtime_error("Could not write the unnamed CGMES fixture.");
    unnamedProfileFile.close();
    GuiController unnamedController;
    unnamedController.importCim(QUrl::fromLocalFile(unnamedProfilePath));
    if (!unnamedController.errorTitle().isEmpty())
      throw std::runtime_error(("Unnamed CGMES fixture import failed: " +
                                unnamedController.errorDetails().toStdString())
                                   .c_str());
    const QVariantMap unnamedConfiguration = unnamedController.configuration();
    const QVariantList unnamedBuses =
        unnamedConfiguration.value(QStringLiteral("buses")).toList();
    const QVariantList unnamedLines =
        unnamedConfiguration.value(QStringLiteral("lines")).toList();
    const QVariantList unnamedLoads =
        unnamedConfiguration.value(QStringLiteral("loads")).toList();
    if (unnamedBuses.size() != 2 || unnamedLines.size() != 1 ||
        unnamedLoads.size() != 1 ||
        unnamedBuses.first().toMap().value(QStringLiteral("name")) !=
            QStringLiteral("Bus 1") ||
        unnamedBuses.last().toMap().value(QStringLiteral("name")) !=
            QStringLiteral("Bus 2") ||
        unnamedLines.first().toMap().value(QStringLiteral("name")) !=
            QStringLiteral("Line Bus 1–Bus 2") ||
        unnamedLoads.first().toMap().value(QStringLiteral("name")) !=
            QStringLiteral("Load @ Bus 2") ||
        unnamedConfiguration.value(QStringLiteral("sourceName")) !=
            QStringLiteral("Grid source @ Bus 1"))
      throw std::runtime_error(
          "CGMES naming did not derive readable labels from topology.");
    const QString unnamedExportPath =
        roundTripFolder.filePath(QStringLiteral("unnamed-round-trip.xml"));
    exportCimAndWait(unnamedController, unnamedExportPath);
    if (!unnamedController.errorTitle().isEmpty() ||
        !QFileInfo::exists(unnamedExportPath))
      throw std::runtime_error(
          "Unnamed CGMES export did not write its RDF/XML profile.");
    GuiController unnamedRoundTripController;
    unnamedRoundTripController.importCim(
        QUrl::fromLocalFile(unnamedExportPath));
    const QVariantMap unnamedRoundTrip =
        unnamedRoundTripController.configuration();
    if (!unnamedRoundTripController.errorTitle().isEmpty() ||
        unnamedRoundTrip.value(QStringLiteral("sourceName")) !=
            unnamedConfiguration.value(QStringLiteral("sourceName")))
      throw std::runtime_error(
          "CGMES export/re-import did not preserve generated display names.");
    for (const QString &key : {QStringLiteral("buses"), QStringLiteral("lines"),
                               QStringLiteral("loads")}) {
      const QVariantList originalItems =
          unnamedConfiguration.value(key).toList();
      const QVariantList restoredItems = unnamedRoundTrip.value(key).toList();
      if (originalItems.size() != restoredItems.size())
        throw std::runtime_error(("Unnamed CGMES round-trip changed the " +
                                  key.toStdString() + " count.")
                                     .c_str());
      for (qsizetype item = 0; item < originalItems.size(); ++item) {
        const QVariantMap original = originalItems.at(item).toMap();
        const QVariantMap restored = restoredItems.at(item).toMap();
        if (original.value(QStringLiteral("cgmesMRID")) !=
                restored.value(QStringLiteral("cgmesMRID")) ||
            original.value(QStringLiteral("name")) !=
                restored.value(QStringLiteral("name")))
          throw std::runtime_error(
              ("Unnamed CGMES round-trip changed IDs or labels for " +
               key.toStdString() + ".")
                  .c_str());
      }
    }
    const QVariantMap roundTripPowerFlow = adapter.run(
        QStringLiteral("PF"), QStringLiteral("cim-import"), roundTrip);
    const QVariantList roundTripVoltages =
        roundTripPowerFlow.value(QStringLiteral("voltagePu")).toList();
    const bool hasFiniteRoundTripVoltages =
        std::any_of(roundTripVoltages.cbegin(), roundTripVoltages.cend(),
                    [](const QVariant &voltage) {
                      return std::isfinite(voltage.toDouble());
                    });
    if (roundTripVoltages.size() != buses.size() || !hasFiniteRoundTripVoltages)
      throw std::runtime_error(
          "CIM export/re-import did not produce a voltage result for every "
          "bus.");
    if (!phaseTestTransformerId.isEmpty()) {
      QVariantMap phaseFreeConfiguration = roundTrip;
      QVariantList phaseFreeTransformers =
          phaseFreeConfiguration.value(QStringLiteral("transformers")).toList();
      bool phaseWasCleared = false;
      for (QVariant &entry : phaseFreeTransformers) {
        QVariantMap transformer = entry.toMap();
        if (transformer.value(QStringLiteral("id")).toString() !=
            phaseTestTransformerId)
          continue;
        transformer.insert(QStringLiteral("phaseShiftRad"), 0.0);
        entry = transformer;
        phaseWasCleared = true;
        break;
      }
      if (!phaseWasCleared)
        throw std::runtime_error(
            "The round-tripped transformer phase shift could not be isolated "
            "for the power-flow check.");
      phaseFreeConfiguration.insert(QStringLiteral("transformers"),
                                    phaseFreeTransformers);
      const QVariantMap phaseFreePowerFlow =
          adapter.run(QStringLiteral("PF"), QStringLiteral("cim-import"),
                      phaseFreeConfiguration);
      const QVariantList phaseAngles =
          roundTripPowerFlow.value(QStringLiteral("voltageAngleDeg")).toList();
      const QVariantList phaseFreeAngles =
          phaseFreePowerFlow.value(QStringLiteral("voltageAngleDeg")).toList();
      const qsizetype comparableAngles =
          std::min(phaseAngles.size(), phaseFreeAngles.size());
      double maximumPhaseEffectDeg = 0.0;
      for (qsizetype i = 0; i < comparableAngles; ++i) {
        maximumPhaseEffectDeg = std::max(
            maximumPhaseEffectDeg, std::abs(phaseAngles.at(i).toDouble() -
                                            phaseFreeAngles.at(i).toDouble()));
      }
      if (phaseAngles.size() != buses.size() ||
          phaseFreeAngles.size() != buses.size() ||
          !std::isfinite(maximumPhaseEffectDeg) || maximumPhaseEffectDeg < 1e-4)
        throw std::runtime_error(
            "The edited CIM transformer phase shift did not affect the "
            "power-flow voltage angles.");
    }
    QEventLoop pfRunLoop;
    QObject::connect(&controller, &GuiController::runningChanged, &pfRunLoop,
                     [&controller, &pfRunLoop]() {
                       if (!controller.running())
                         pfRunLoop.quit();
                     });
    QTimer::singleShot(120000, &pfRunLoop, &QEventLoop::quit);
    controller.setMode(QStringLiteral("PF"));
    controller.runSimulation();
    if (controller.running())
      pfRunLoop.exec();
    if (controller.running() || !controller.errorTitle().isEmpty())
      throw std::runtime_error(
          controller.errorDetails().isEmpty()
              ? "The imported CIM power-flow run did not finish."
              : controller.errorDetails().toStdString());
    const bool converged =
        controller.results().value(QStringLiteral("converged")).toBool();
    const QString expectedStatus =
        converged ? QStringLiteral("Power flow converged")
                  : QStringLiteral("Power flow did not converge");
    if (!controller.status().contains(expectedStatus))
      throw std::runtime_error(
          ("The GUI status did not distinguish the CIM power-flow "
           "convergence state. Expected '" +
           expectedStatus + "', got '" + controller.status() + "'.")
              .toStdString());
    return EXIT_SUCCESS;
  } catch (const std::exception &error) {
    std::cerr << "CIM import verification failed: " << error.what() << '\n';
    return EXIT_FAILURE;
  }
}
