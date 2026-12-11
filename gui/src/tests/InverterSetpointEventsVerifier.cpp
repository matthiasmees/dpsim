#include "InverterSetpointEventsVerifier.h"

#include "DpsimEmt3CaseGenerator.h"
#include "GuiController.h"
#include "SimulationAdapter.h"

#include <QFile>
#include <QIODevice>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QTemporaryDir>
#include <QTextStream>
#include <QUrl>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <stdexcept>

int verifyInverterSetpointEvents(bool skipGfm) {
  GuiController controller;
  controller.createStarterModel();
  const QVariantList buses =
      controller.configuration().value(QStringLiteral("buses")).toList();
  if (buses.size() < 2)
    throw std::runtime_error("Starter EMT model has no load bus.");
  const QString inverterId =
      controller.createComponent(QStringLiteral("ssn-gfl"), 0.65, 0.35);
  controller.connectComponent(
      QStringLiteral("ssn-gfl"), inverterId,
      buses[1].toMap().value(QStringLiteral("id")).toString(), 0);
  const int reactiveEvent =
      controller.addCanvasEvent(QStringLiteral("setpoint"));
  if (inverterId.isEmpty() || reactiveEvent < 0)
    throw std::runtime_error(
        "The connected VSI did not appear in setpoint event targets.");
  controller.updateCanvasEvent(reactiveEvent, QStringLiteral("target"),
                               inverterId);
  controller.updateCanvasEvent(reactiveEvent, QStringLiteral("parameter"),
                               QStringLiteral("reactivePowerVar"));
  controller.updateCanvasEvent(reactiveEvent, QStringLiteral("timeSeconds"),
                               0.01);
  controller.updateCanvasEvent(reactiveEvent, QStringLiteral("value"), -500.0);
  const int activeEvent = controller.addCanvasEvent(QStringLiteral("setpoint"));
  if (activeEvent < 0)
    throw std::runtime_error("The active-power event could not be added.");
  controller.updateCanvasEvent(activeEvent, QStringLiteral("target"),
                               inverterId);
  controller.updateCanvasEvent(activeEvent, QStringLiteral("parameter"),
                               QStringLiteral("activePowerW"));
  controller.updateCanvasEvent(activeEvent, QStringLiteral("timeSeconds"),
                               0.015);
  controller.updateCanvasEvent(activeEvent, QStringLiteral("value"), 20000.0);
  const QVariantMap generated =
      DpsimEmt3CaseGenerator::generate(controller.configuration());
  const QString generatedSource =
      generated.value(QStringLiteral("source")).toString();
  const bool generatedEvents =
      generated.value(QStringLiteral("runnable")).toBool() &&
      generatedSource.contains(
          QStringLiteral("setReactivePowerReference(setpoint)")) &&
      generatedSource.contains(
          QStringLiteral("setActivePowerReference(setpoint)"));
  DpsimSimulationAdapter adapter;
  QVariantMap baselineConfiguration = controller.configuration();
  baselineConfiguration.remove(QStringLiteral("events"));
  const QVariantMap baseline =
      adapter.run(QStringLiteral("EMT"), QStringLiteral("emt3-canvas"),
                  baselineConfiguration);
  const QVariantMap stepped =
      adapter.run(QStringLiteral("EMT"), QStringLiteral("emt3-canvas"),
                  controller.configuration());
  const QString currentPrefix = QStringLiteral("Current from Generator ");
  QMap<QString, QVariantList> baselineCurrents;
  for (const QVariant &entry :
       baseline.value(QStringLiteral("plotSeries")).toList()) {
    const QVariantMap series = entry.toMap();
    const QString name = series.value(QStringLiteral("name")).toString();
    if (name.startsWith(currentPrefix))
      baselineCurrents.insert(name,
                              series.value(QStringLiteral("values")).toList());
  }
  double maximumCurrentChange = 0.0;
  qsizetype comparedCurrentSeries = 0;
  QStringList currentNames;
  for (const QVariant &entry :
       stepped.value(QStringLiteral("plotSeries")).toList()) {
    const QVariantMap series = entry.toMap();
    const QString name = series.value(QStringLiteral("name")).toString();
    if (series.value(QStringLiteral("unit")).toString() == QStringLiteral("A"))
      currentNames.push_back(name);
    if (!name.startsWith(currentPrefix) || !baselineCurrents.contains(name))
      continue;
    ++comparedCurrentSeries;
    const QVariantList current =
        series.value(QStringLiteral("values")).toList();
    const QVariantList prior = baselineCurrents.value(name);
    const QVariantList times = series.value(QStringLiteral("times")).toList();
    const qsizetype count =
        std::min({current.size(), prior.size(), times.size()});
    for (qsizetype i = 0; i < count; ++i)
      if (times[i].toDouble() >= 0.016)
        maximumCurrentChange =
            std::max(maximumCurrentChange,
                     std::abs(current[i].toDouble() - prior[i].toDouble()));
  }
  const bool plottedSetpoints =
      stepped.value(QStringLiteral("sampleCount")).toInt() > 100 &&
      maximumCurrentChange > 1e-6;
  if (skipGfm) {
    const bool passed = generatedEvents && plottedSetpoints;
    QTextStream(stdout) << "SSN GFL P/Q event generation and plotted response: "
                        << (passed ? "passed" : "failed")
                        << " (maximum current change=" << maximumCurrentChange
                        << " A, compared channels=" << comparedCurrentSeries
                        << ")\n";
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
  }
  GuiController gfmController;
  gfmController.createStarterModel();
  gfmController.setConfigurationValue(QStringLiteral("simulationTimeSeconds"),
                                      1.0);
  const QVariantList gfmBuses =
      gfmController.configuration().value(QStringLiteral("buses")).toList();
  const QString gfmId =
      gfmController.createComponent(QStringLiteral("ssn-gfm"), 0.65, 0.35);
  gfmController.connectComponent(
      QStringLiteral("ssn-gfm"), gfmId,
      gfmBuses.value(1).toMap().value(QStringLiteral("id")).toString(), 0);
  const int gfmEvent = gfmController.addCanvasEvent(QStringLiteral("setpoint"));
  if (gfmEvent < 0)
    throw std::runtime_error(
        "The connected SSN GFM was not offered a P/Q setpoint event.");
  gfmController.updateCanvasEvent(gfmEvent, QStringLiteral("target"), gfmId);
  gfmController.updateCanvasEvent(gfmEvent, QStringLiteral("parameter"),
                                  QStringLiteral("activePowerW"));
  gfmController.updateCanvasEvent(gfmEvent, QStringLiteral("timeSeconds"),
                                  0.01);
  gfmController.updateCanvasEvent(gfmEvent, QStringLiteral("value"), 60000.0);
  const int gfmReactiveEvent =
      gfmController.addCanvasEvent(QStringLiteral("setpoint"));
  if (gfmReactiveEvent < 0)
    throw std::runtime_error("The SSN GFM Q event could not be added.");
  gfmController.updateCanvasEvent(gfmReactiveEvent, QStringLiteral("target"),
                                  gfmId);
  gfmController.updateCanvasEvent(gfmReactiveEvent, QStringLiteral("parameter"),
                                  QStringLiteral("reactivePowerVar"));
  gfmController.updateCanvasEvent(gfmReactiveEvent,
                                  QStringLiteral("timeSeconds"), 0.02);
  // This scenario asserts a decrease in generator reactive power, so request
  // a negative reactive-power setpoint using the same signed units as results.
  gfmController.updateCanvasEvent(gfmReactiveEvent, QStringLiteral("value"),
                                  -20000.0);
  const QVariantMap generatedGfmEvent =
      DpsimEmt3CaseGenerator::generate(gfmController.configuration());
  const QString generatedGfmSource =
      generatedGfmEvent.value(QStringLiteral("source")).toString();
  const bool generatedGfmEventWorks =
      generatedGfmEvent.value(QStringLiteral("runnable")).toBool() &&
      generatedGfmSource.contains(QStringLiteral("CanvasCallbackEvent")) &&
      generatedGfmSource.contains(QStringLiteral("setActivePowerReference")) &&
      generatedGfmSource.contains(QStringLiteral("setReactivePowerReference"));
  const QVariantList configuredGfmEvents =
      gfmController.configuration().value(QStringLiteral("events")).toList();
  QVariantMap gfmActiveOnlyConfiguration = gfmController.configuration();
  QVariantMap gfmReactiveOnlyConfiguration = gfmController.configuration();
  if (configuredGfmEvents.size() == 2) {
    gfmActiveOnlyConfiguration.insert(QStringLiteral("events"),
                                      QVariantList{configuredGfmEvents[0]});
    gfmReactiveOnlyConfiguration.insert(QStringLiteral("events"),
                                        QVariantList{configuredGfmEvents[1]});
  }
  QVariantMap gfmBaselineConfiguration = gfmController.configuration();
  gfmBaselineConfiguration.remove(QStringLiteral("events"));
  const QVariantMap gfmBaseline =
      adapter.run(QStringLiteral("EMT"), QStringLiteral("emt3-canvas"),
                  gfmBaselineConfiguration);
  const QVariantMap gfmActiveStep =
      adapter.run(QStringLiteral("EMT"), QStringLiteral("emt3-canvas"),
                  gfmActiveOnlyConfiguration);
  const QVariantMap gfmReactiveStep =
      adapter.run(QStringLiteral("EMT"), QStringLiteral("emt3-canvas"),
                  gfmReactiveOnlyConfiguration);
  const QString gfmPowerName =
      QStringLiteral("Measured active power · Generator ");
  const QString gfmReactiveName =
      QStringLiteral("Measured reactive power · Generator ");
  QVariantList baselineGfmPower, steppedGfmPower, baselineGfmReactive,
      steppedGfmReactive, steppedGfmTimes;
  QStringList gfmSeriesNames;
  for (const QVariant &entry :
       gfmBaseline.value(QStringLiteral("plotSeries")).toList()) {
    const QVariantMap series = entry.toMap();
    const QString name = series.value(QStringLiteral("name")).toString();
    if (name.startsWith(gfmPowerName)) {
      gfmSeriesNames.push_back(name);
      baselineGfmPower = series.value(QStringLiteral("values")).toList();
    }
    if (name.startsWith(gfmReactiveName))
      baselineGfmReactive = series.value(QStringLiteral("values")).toList();
  }
  for (const QVariant &entry :
       gfmActiveStep.value(QStringLiteral("plotSeries")).toList()) {
    const QVariantMap series = entry.toMap();
    const QString name = series.value(QStringLiteral("name")).toString();
    if (name.startsWith(gfmPowerName)) {
      gfmSeriesNames.push_back(name);
      steppedGfmPower = series.value(QStringLiteral("values")).toList();
      steppedGfmTimes = series.value(QStringLiteral("times")).toList();
    }
  }
  for (const QVariant &entry :
       gfmReactiveStep.value(QStringLiteral("plotSeries")).toList()) {
    const QVariantMap series = entry.toMap();
    const QString name = series.value(QStringLiteral("name")).toString();
    if (name.startsWith(gfmReactiveName))
      steppedGfmReactive = series.value(QStringLiteral("values")).toList();
  }
  double baselineGfmActiveTail = 0.0, steppedGfmActiveTail = 0.0;
  double baselineGfmReactiveTail = 0.0, steppedGfmReactiveTail = 0.0;
  double maxAbsSteppedGfmP = 0.0, maxAbsSteppedGfmQ = 0.0;
  qsizetype gfmTailSamples = 0;
  const qsizetype gfmCount =
      std::min({baselineGfmPower.size(), steppedGfmPower.size(),
                baselineGfmReactive.size(), steppedGfmReactive.size(),
                steppedGfmTimes.size()});
  for (qsizetype i = 0; i < gfmCount; ++i) {
    const double time = steppedGfmTimes[i].toDouble();
    maxAbsSteppedGfmP =
        std::max(maxAbsSteppedGfmP, std::abs(steppedGfmPower[i].toDouble()));
    maxAbsSteppedGfmQ =
        std::max(maxAbsSteppedGfmQ, std::abs(steppedGfmReactive[i].toDouble()));
    if (time < 0.8 || time > 0.95)
      continue;
    baselineGfmActiveTail += baselineGfmPower[i].toDouble();
    steppedGfmActiveTail += steppedGfmPower[i].toDouble();
    baselineGfmReactiveTail += baselineGfmReactive[i].toDouble();
    steppedGfmReactiveTail += steppedGfmReactive[i].toDouble();
    ++gfmTailSamples;
  }
  if (gfmTailSamples > 0) {
    baselineGfmActiveTail /= gfmTailSamples;
    steppedGfmActiveTail /= gfmTailSamples;
    baselineGfmReactiveTail /= gfmTailSamples;
    steppedGfmReactiveTail /= gfmTailSamples;
  }
  const double gfmActivePowerChange =
      steppedGfmActiveTail - baselineGfmActiveTail;
  const double gfmReactivePowerChange =
      steppedGfmReactiveTail - baselineGfmReactiveTail;
  const bool gfmSetpointWorks =
      gfmController.configuration()
              .value(QStringLiteral("events"))
              .toList()
              .size() == 2 &&
      generatedGfmEventWorks &&
      gfmActiveStep.value(QStringLiteral("sampleCount")).toInt() > 1900 &&
      gfmReactiveStep.value(QStringLiteral("sampleCount")).toInt() > 1900 &&
      gfmTailSamples > 250 && std::isfinite(gfmActivePowerChange) &&
      std::isfinite(gfmReactivePowerChange) && gfmActivePowerChange > 5000.0 &&
      gfmReactivePowerChange < -5000.0 && maxAbsSteppedGfmP < 150e3 &&
      maxAbsSteppedGfmQ < 150e3;
  GuiController benchmarkGfmController;
  benchmarkGfmController.setTemplateId(QStringLiteral("ieee39"));
  QVariantMap benchmarkGfmConfiguration =
      benchmarkGfmController.configuration();
  const QVariantList benchmarkBuses =
      benchmarkGfmConfiguration.value(QStringLiteral("buses")).toList();
  const QString benchmarkGfmBus =
      benchmarkBuses.value(1).toMap().value(QStringLiteral("id")).toString();
  benchmarkGfmConfiguration.insert(QStringLiteral("loads"), QVariantList{});
  benchmarkGfmConfiguration.insert(QStringLiteral("events"), QVariantList{});
  benchmarkGfmConfiguration.insert(
      QStringLiteral("generators"),
      QVariantList{
          QVariantMap{{QStringLiteral("id"), QStringLiteral("benchmark_gfm")},
                      {QStringLiteral("bus"), benchmarkGfmBus},
                      {QStringLiteral("modelKind"), QStringLiteral("ssn-gfm")},
                      {QStringLiteral("ratedPowerVA"), 100000.0},
                      {QStringLiteral("activePowerW"), 30000.0},
                      {QStringLiteral("reactivePowerVar"), 0.0},
                      {QStringLiteral("voltageV"), 345000.0},
                      {QStringLiteral("modelParameters"), QVariantMap{}}}});
  QTemporaryDir eventProjectDirectory;
  const QString eventProjectPath =
      eventProjectDirectory.filePath(QStringLiteral("benchmark-gfm.json"));
  QJsonObject eventProject{
      {QStringLiteral("schemaVersion"), 2},
      {QStringLiteral("templateId"), QStringLiteral("ieee39")},
      {QStringLiteral("mode"), QStringLiteral("EMT")},
      {QStringLiteral("configuration"),
       QJsonObject::fromVariantMap(benchmarkGfmConfiguration)},
      {QStringLiteral("workspace"), QJsonObject{}},
      {QStringLiteral("appearance"), QJsonObject{}}};
  QFile eventProjectFile(eventProjectPath);
  if (!eventProjectFile.open(QIODevice::WriteOnly) ||
      eventProjectFile.write(QJsonDocument(eventProject).toJson()) < 0 ||
      !eventProjectFile.flush())
    throw std::runtime_error(
        "Could not prepare a benchmark GFM event project for testing.");
  eventProjectFile.close();
  GuiController loadedBenchmarkGfmController;
  const bool benchmarkProjectLoaded = loadedBenchmarkGfmController.loadCase(
      QUrl::fromLocalFile(eventProjectPath));
  const int benchmarkGfmEvent =
      benchmarkProjectLoaded ? loadedBenchmarkGfmController.addCanvasEvent(
                                   QStringLiteral("setpoint"))
                             : -1;
  const QVariantList benchmarkGfmEvents =
      loadedBenchmarkGfmController.configuration()
          .value(QStringLiteral("events"))
          .toList();
  const bool benchmarkGfmTargetOffered =
      benchmarkGfmEvent >= 0 && !benchmarkGfmEvents.isEmpty() &&
      benchmarkGfmEvents.first()
              .toMap()
              .value(QStringLiteral("target"))
              .toString() == QStringLiteral("benchmark_gfm");
  if (!gfmSetpointWorks)
    QTextStream(stderr) << "GFM event diagnostics: expected=" << gfmPowerName
                        << ", series="
                        << gfmSeriesNames.join(QStringLiteral(", "))
                        << ", baseline/step sample counts="
                        << baselineGfmPower.size() << "/"
                        << steppedGfmPower.size()
                        << ", tail P response=" << gfmActivePowerChange
                        << " W, tail Q response=" << gfmReactivePowerChange
                        << " var\n";
  const bool passed = generatedEvents && plottedSetpoints && gfmSetpointWorks &&
                      benchmarkGfmTargetOffered;
  QTextStream(stdout)
      << "SSN GFL and SSN GFM P/Q event generation and plotted response: "
      << (passed ? "passed" : "failed")
      << " (GFM 0.8–0.95 s mean ΔP=" << gfmActivePowerChange
      << " W, ΔQ=" << gfmReactivePowerChange
      << " var, max |P/Q|=" << maxAbsSteppedGfmP << "/" << maxAbsSteppedGfmQ
      << ")"
      << (passed
              ? QString()
              : QStringLiteral(
                    " (GFL generation=%1, sample count=%2, maximum current "
                    "change=%3 A, compared channels=%4, current channels=%5; "
                    "GFM tail active/reactive power change=%6/%7; "
                    "benchmark GFM target=%8; "
                    "errors: %9)")
                    .arg(generatedEvents)
                    .arg(stepped.value(QStringLiteral("sampleCount")).toInt())
                    .arg(maximumCurrentChange, 0, 'g', 8)
                    .arg(comparedCurrentSeries)
                    .arg(currentNames.join(QStringLiteral(", ")))
                    .arg(gfmActivePowerChange, 0, 'g', 8)
                    .arg(gfmReactivePowerChange, 0, 'g', 8)
                    .arg(benchmarkGfmTargetOffered)
                    .arg(generated.value(QStringLiteral("errors"))
                             .toStringList()
                             .join(QStringLiteral("; "))))
      << "\n";
  return passed ? EXIT_SUCCESS : EXIT_FAILURE;
}
