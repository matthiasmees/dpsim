// SPDX-License-Identifier: MPL-2.0

#include "DpsimPh3SsnSmokeCommand.h"

#include "SimulationAdapter.h"

#include <QVariant>
#include <QVariantList>
#include <QVariantMap>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <utility>

int runDpsimPh3SsnSmoke() {
  QVariantMap configuration{
      {QStringLiteral("sourceVoltageKv"), 0.4},
      {QStringLiteral("sourceBus"), QStringLiteral("bus1")},
      {QStringLiteral("frequencyHz"), 50.0},
      {QStringLiteral("timeStepSeconds"), 1e-5},
      {QStringLiteral("simulationTimeSeconds"), 1.0},
      {QStringLiteral("plotBus"), QStringLiteral("bus2")},
      {QStringLiteral("plotLine"), QStringLiteral("line1")},
      {QStringLiteral("buses"),
       QVariantList{
           QVariantMap{{QStringLiteral("id"), QStringLiteral("bus1")},
                       {QStringLiteral("name"), QStringLiteral("Bus 1")},
                       {QStringLiteral("nominalVoltageV"), 400.0}},
           QVariantMap{{QStringLiteral("id"), QStringLiteral("bus2")},
                       {QStringLiteral("name"), QStringLiteral("Bus 2")},
                       {QStringLiteral("nominalVoltageV"), 400.0}}}},
      {QStringLiteral("lines"),
       QVariantList{QVariantMap{
           {QStringLiteral("id"), QStringLiteral("line1")},
           {QStringLiteral("from"), QStringLiteral("bus1")},
           {QStringLiteral("to"), QStringLiteral("bus2")},
           {QStringLiteral("modelKind"), QStringLiteral("ssn-pi-line")},
           {QStringLiteral("resistanceOhm"), 1e-6},
           {QStringLiteral("inductanceH"), 1e-6},
           {QStringLiteral("capacitanceF"), 1e-6}}}},
      {QStringLiteral("loads"),
       QVariantList{QVariantMap{
           {QStringLiteral("id"), QStringLiteral("load1")},
           {QStringLiteral("bus"), QStringLiteral("bus2")},
           {QStringLiteral("modelKind"), QStringLiteral("ssn-impedance-load")},
           {QStringLiteral("activePowerKw"), 5.0},
           {QStringLiteral("reactivePowerKvar"), 1.0}}}}};
  configuration.insert(
      QStringLiteral("passives"),
      QVariantList{
          QVariantMap{{QStringLiteral("id"), QStringLiteral("capacitor1")},
                      {QStringLiteral("kind"), QStringLiteral("ssn-capacitor")},
                      {QStringLiteral("bus"), QStringLiteral("bus2")},
                      {QStringLiteral("value"), 10e-6}},
          QVariantMap{{QStringLiteral("id"), QStringLiteral("inductor1")},
                      {QStringLiteral("kind"), QStringLiteral("ssn-inductor")},
                      {QStringLiteral("bus"), QStringLiteral("bus2")},
                      {QStringLiteral("value"), 0.1}}});
  configuration.insert(QStringLiteral("resistors"),
                       QVariantList{QVariantMap{
                           {QStringLiteral("id"), QStringLiteral("resistor1")},
                           {QStringLiteral("to"), QStringLiteral("bus2")},
                           {QStringLiteral("resistanceOhm"), 100.0}}});
  configuration.insert(
      QStringLiteral("generators"),
      QVariantList{QVariantMap{
          {QStringLiteral("id"), QStringLiteral("gfl1")},
          {QStringLiteral("bus"), QStringLiteral("bus2")},
          {QStringLiteral("ratedPowerVA"), 50000.0},
          {QStringLiteral("activePowerW"), 5000.0},
          {QStringLiteral("reactivePowerVar"), 1000.0},
          {QStringLiteral("voltageV"), 400.0},
          {QStringLiteral("modelKind"), QStringLiteral("ssn-gfl")}}});
  configuration.insert(QStringLiteral("switches"),
                       QVariantList{QVariantMap{
                           {QStringLiteral("id"), QStringLiteral("switch1")},
                           {QStringLiteral("from"), QStringLiteral("bus1")},
                           {QStringLiteral("to"), QStringLiteral("bus2")},
                           {QStringLiteral("openResistanceOhm"), 1e6},
                           {QStringLiteral("closedResistanceOhm"), 1e-3},
                           {QStringLiteral("closed"), true}}});
  configuration.insert(
      QStringLiteral("events"),
      QVariantList{
          QVariantMap{{QStringLiteral("type"), QStringLiteral("switch")},
                      {QStringLiteral("target"), QStringLiteral("switch1")},
                      {QStringLiteral("parameter"), QStringLiteral("closed")},
                      {QStringLiteral("timeSeconds"), 9.95e-1},
                      {QStringLiteral("value"), false}},
          QVariantMap{
              {QStringLiteral("type"), QStringLiteral("setpoint")},
              {QStringLiteral("target"), QStringLiteral("gfl1")},
              {QStringLiteral("parameter"), QStringLiteral("activePowerW")},
              {QStringLiteral("timeSeconds"), 3e-3},
              {QStringLiteral("value"), 6000.0}},
          QVariantMap{
              {QStringLiteral("type"), QStringLiteral("setpoint")},
              {QStringLiteral("target"), QStringLiteral("gfl1")},
              {QStringLiteral("parameter"), QStringLiteral("reactivePowerVar")},
              {QStringLiteral("timeSeconds"), 3.2e-1},
              {QStringLiteral("value"), 1500.0}}});
  try {
    // Run the full-order flux-winding model through both shared network
    // assemblers and verify that it provides finite frequency samples.
    for (const QString &domain :
         {QStringLiteral("DP"), QStringLiteral("EMT")}) {
      QVariantMap fullOrderConfiguration = configuration;
      fullOrderConfiguration.insert(QStringLiteral("simulationTimeSeconds"),
                                    0.02);
      fullOrderConfiguration.insert(QStringLiteral("timeStepSeconds"),
                                    domain == QStringLiteral("DP") ? 1e-5
                                                                   : 5e-5);
      fullOrderConfiguration.insert(
          QStringLiteral("events"),
          QVariantList{QVariantMap{
              {QStringLiteral("type"), QStringLiteral("setpoint")},
              {QStringLiteral("target"), QStringLiteral("gfl1")},
              {QStringLiteral("parameter"), QStringLiteral("activePowerW")},
              {QStringLiteral("timeSeconds"), 0.01},
              {QStringLiteral("value"), 5500.0}}});
      fullOrderConfiguration.insert(QStringLiteral("logDeviceState"), true);
      QVariantList fullOrderGenerators =
          fullOrderConfiguration.value(QStringLiteral("generators")).toList();
      QVariantMap generator = fullOrderGenerators.front().toMap();
      generator.insert(QStringLiteral("modelKind"),
                       QStringLiteral("ssn-synchronous-generator-full-order"));
      QVariantMap parameters =
          generator.value(QStringLiteral("modelParameters")).toMap();
      parameters.insert(QStringLiteral("poleNumber"), 2);
      parameters.insert(QStringLiteral("nominalFieldCurrentA"), 1300.0);
      parameters.insert(QStringLiteral("xdSubtransientPu"), 0.2);
      parameters.insert(QStringLiteral("xqSubtransientPu"), 0.2);
      parameters.insert(QStringLiteral("td0SubtransientSeconds"), 0.03);
      parameters.insert(QStringLiteral("tq0SubtransientSeconds"), 0.05);
      parameters.insert(QStringLiteral("leakageInductancePu"), 0.15);
      parameters.insert(QStringLiteral("governorEnabled"), true);
      parameters.insert(QStringLiteral("governorDroop"), 0.05);
      parameters.insert(QStringLiteral("governorTimeConstantSeconds"), 0.2);
      parameters.insert(QStringLiteral("turbineTimeConstantSeconds"), 0.5);
      generator.insert(QStringLiteral("modelParameters"), parameters);
      fullOrderGenerators.front() = generator;
      fullOrderConfiguration.insert(QStringLiteral("generators"),
                                    fullOrderGenerators);
      const QVariantMap fullOrderResult = DpsimSimulationAdapter{}.run(
          domain, QStringLiteral("slack-piline-load"), fullOrderConfiguration,
          std::make_shared<std::atomic_bool>(false));
      const QVariantList fullOrderPlots =
          fullOrderResult.value(QStringLiteral("plotSeries")).toList();
      const auto frequency = std::find_if(
          fullOrderPlots.cbegin(), fullOrderPlots.cend(),
          [](const QVariant &entry) {
            const QVariantMap plot = entry.toMap();
            const QString name = plot.value(QStringLiteral("name")).toString();
            return name.contains(QStringLiteral("Generator 1 at Bus 2")) &&
                   name.startsWith(QStringLiteral("Frequency · "));
          });
      if (frequency == fullOrderPlots.cend())
        throw std::runtime_error(
            (domain + QStringLiteral(" full-order SSN run omitted generator "
                                     "frequency logging."))
                .toStdString());
      const QVariantList values =
          frequency->toMap().value(QStringLiteral("values")).toList();
      if (values.size() < 10 ||
          !std::all_of(values.cbegin(), values.cend(),
                       [](const QVariant &value) {
                         const double hz = value.toDouble();
                         return std::isfinite(hz) && hz > 45.0 && hz < 55.0;
                       }))
        throw std::runtime_error(
            (domain + QStringLiteral(" full-order SSN frequency samples are "
                                     "missing or non-finite."))
                .toStdString());
    }
    const QVariantMap result = DpsimSimulationAdapter{}.run(
        QStringLiteral("DP"), QStringLiteral("slack-piline-load"),
        configuration, std::make_shared<std::atomic_bool>(false));
    const int samples = result.value(QStringLiteral("sampleCount")).toInt();
    const auto series = result.value(QStringLiteral("plotSeries")).toList();
    const auto hasTrace = [&series](const QString &part) {
      return std::any_of(series.cbegin(), series.cend(),
                         [&part](const QVariant &entry) {
                           return entry.toMap()
                               .value(QStringLiteral("name"))
                               .toString()
                               .contains(part, Qt::CaseInsensitive);
                         });
    };
    const auto hasMeasuredGflFrequency = [](const QVariantList &plots) {
      const auto signal =
          std::find_if(plots.cbegin(), plots.cend(), [](const QVariant &entry) {
            const QVariantMap trace = entry.toMap();
            const QString name = trace.value(QStringLiteral("name")).toString();
            return name.startsWith(QStringLiteral("Frequency · ")) &&
                   name.contains(QStringLiteral("Generator 1 at Bus 2"));
          });
      if (signal == plots.cend())
        return false;
      const QVariantMap trace = signal->toMap();
      const QVariantList values =
          trace.value(QStringLiteral("values")).toList();
      return trace.value(QStringLiteral("unit")).toString() ==
                 QStringLiteral("Hz") &&
             values.size() >= 100 &&
             std::all_of(values.cbegin(), values.cend(),
                         [](const QVariant &value) {
                           const double hz = value.toDouble();
                           return std::isfinite(hz) && hz > 45.0 && hz < 55.0;
                         });
    };
    const bool dpGflFrequencyValid = hasMeasuredGflFrequency(series);
    const QVariantList dpFrequency =
        result.value(QStringLiteral("frequency")).toList();
    const bool dpFrequencySummaryValid =
        dpFrequency.size() >= 100 &&
        std::all_of(dpFrequency.cbegin(), dpFrequency.cend(),
                    [](const QVariant &value) {
                      const double hz = value.toDouble();
                      return std::isfinite(hz) && hz > 45.0 && hz < 55.0;
                    });
    const auto gflSignal =
        std::find_if(series.cbegin(), series.cend(), [](const QVariant &entry) {
          const QString name =
              entry.toMap().value(QStringLiteral("name")).toString();
          return name.startsWith(QStringLiteral("Measured active power · ")) &&
                 entry.toMap().value(QStringLiteral("unit")).toString() ==
                     QStringLiteral("W") &&
                 name.contains(QStringLiteral("Generator 1 at Bus 2"));
        });
    const auto meanPowerInWindow = [](const QVariant &entry, double start,
                                      double end) {
      const QVariantMap series = entry.toMap();
      const QVariantList times = series.value(QStringLiteral("times")).toList();
      const QVariantList values =
          series.value(QStringLiteral("values")).toList();
      double sum = 0.0;
      int count = 0;
      for (qsizetype i = 0; i < std::min(times.size(), values.size()); ++i) {
        const double time = times[i].toDouble();
        if (time < start || time >= end)
          continue;
        sum += values[i].toDouble();
        ++count;
      }
      return std::pair<double, int>{count ? sum / count : 0.0, count};
    };
    bool gflSignalFiniteAndResponsive = false;
    double dpGflInitialPower = 0.0;
    double dpGflFinalPower = 0.0;
    double dpGflWindowMean = 0.0;
    int dpGflWindowSamples = 0;
    if (gflSignal != series.cend()) {
      const QVariantList values =
          gflSignal->toMap().value(QStringLiteral("values")).toList();
      const bool bounded = std::all_of(
          values.cbegin(), values.cend(), [](const QVariant &value) {
            return std::abs(value.toDouble()) < 2e4;
          });
      gflSignalFiniteAndResponsive =
          values.size() >= 100 && bounded &&
          std::abs(values.last().toDouble() - values.first().toDouble()) > 50.0;
      if (!values.isEmpty()) {
        dpGflInitialPower = values.first().toDouble();
        dpGflFinalPower = values.last().toDouble();
      }
      const auto window = meanPowerInWindow(*gflSignal, 2e-1, 3e-1);
      dpGflWindowMean = window.first;
      dpGflWindowSamples = window.second;
    }
    const auto dpGflReactiveSignal =
        std::find_if(series.cbegin(), series.cend(), [](const QVariant &entry) {
          const QString name =
              entry.toMap().value(QStringLiteral("name")).toString();
          return name.startsWith(
                     QStringLiteral("Measured reactive power · ")) &&
                 entry.toMap().value(QStringLiteral("unit")).toString() ==
                     QStringLiteral("var") &&
                 name.contains(QStringLiteral("Generator 1 at Bus 2"));
        });
    double dpGflReactiveWindowMean = 0.0;
    double dpGflPreReactiveWindowMean = 0.0;
    int dpGflReactiveWindowSamples = 0;
    bool dpGflReactiveResponsive = false;
    if (dpGflReactiveSignal != series.cend()) {
      const QVariantList values =
          dpGflReactiveSignal->toMap().value(QStringLiteral("values")).toList();
      const bool bounded = std::all_of(
          values.cbegin(), values.cend(), [](const QVariant &value) {
            return std::abs(value.toDouble()) < 2e4;
          });
      dpGflReactiveResponsive =
          values.size() >= 900 && bounded &&
          std::abs(values.last().toDouble() - values.first().toDouble()) > 50.0;
      const auto window = meanPowerInWindow(*dpGflReactiveSignal, 4e-1, 4.4e-1);
      dpGflReactiveWindowMean = window.first;
      dpGflReactiveWindowSamples = window.second;
      dpGflPreReactiveWindowMean =
          meanPowerInWindow(*dpGflReactiveSignal, 2e-1, 3e-1).first;
    }
    const auto dpGflLateP = gflSignal != series.cend()
                                ? meanPowerInWindow(*gflSignal, 8e-1, 9e-1)
                                : std::pair<double, int>{0.0, 0};
    const auto dpGflLateQ =
        dpGflReactiveSignal != series.cend()
            ? meanPowerInWindow(*dpGflReactiveSignal, 8e-1, 9e-1)
            : std::pair<double, int>{0.0, 0};
    if (samples < 99000 || !gflSignalFiniteAndResponsive ||
        !dpGflFrequencyValid || !dpFrequencySummaryValid ||
        !hasTrace(QStringLiteral("Line Bus 1–Bus 2")) ||
        !hasTrace(QStringLiteral("Load 1 at Bus 2")) ||
        !hasTrace(QStringLiteral("Capacitor at Bus 2")) ||
        !hasTrace(QStringLiteral("Inductor at Bus 2")) ||
        !hasTrace(QStringLiteral("Resistor at Bus 2")) ||
        !hasTrace(QStringLiteral("Switch Bus 1–Bus 2")) ||
        !hasTrace(QStringLiteral("Generator 1 at Bus 2"))) {
      QStringList names;
      for (const QVariant &entry : series)
        names.push_back(entry.toMap().value(QStringLiteral("name")).toString());
      throw std::runtime_error(
          QStringLiteral("DP Ph3 SSN result check failed (samples=%1, "
                         "GFL responsive=%2, P initial/final=%3/%4 W, "
                         "P 200-300 ms=%5 W, Q 200-300/400-440 ms=%6/%7 "
                         "var, series=[%8]).")
              .arg(samples)
              .arg(gflSignalFiniteAndResponsive)
              .arg(dpGflInitialPower, 0, 'g', 12)
              .arg(dpGflFinalPower, 0, 'g', 12)
              .arg(dpGflWindowMean, 0, 'g', 12)
              .arg(dpGflPreReactiveWindowMean, 0, 'g', 12)
              .arg(dpGflReactiveWindowMean, 0, 'g', 12)
              .arg(names.join(QStringLiteral("; ")))
              .toStdString());
    }
    QVariantMap emtConfiguration = configuration;
    QVariantList emtGenerators =
        emtConfiguration.value(QStringLiteral("generators")).toList();
    if (!emtGenerators.isEmpty()) {
      QVariantMap gfl = emtGenerators.front().toMap();
      gfl.insert(QStringLiteral("modelKind"), QStringLiteral("ssn-gfl-split"));
      emtGenerators.front() = gfl;
      emtConfiguration.insert(QStringLiteral("generators"), emtGenerators);
    }
    const QVariantMap emtResult = DpsimSimulationAdapter{}.run(
        QStringLiteral("EMT"), QStringLiteral("slack-piline-load"),
        emtConfiguration, std::make_shared<std::atomic_bool>(false));
    const auto emtSeries =
        emtResult.value(QStringLiteral("plotSeries")).toList();
    const bool emtGflFrequencyValid = hasMeasuredGflFrequency(emtSeries);
    const QVariantList emtFrequency =
        emtResult.value(QStringLiteral("frequency")).toList();
    const bool emtFrequencySummaryValid =
        emtFrequency.size() >= 100 &&
        std::all_of(emtFrequency.cbegin(), emtFrequency.cend(),
                    [](const QVariant &value) {
                      const double hz = value.toDouble();
                      return std::isfinite(hz) && hz > 45.0 && hz < 55.0;
                    });
    const bool emtResistorTrace = std::any_of(
        emtSeries.cbegin(), emtSeries.cend(), [](const QVariant &entry) {
          return entry.toMap()
              .value(QStringLiteral("name"))
              .toString()
              .contains(QStringLiteral("Resistor at Bus 2"),
                        Qt::CaseInsensitive);
        });
    const bool emtSwitchTrace = std::any_of(
        emtSeries.cbegin(), emtSeries.cend(), [](const QVariant &entry) {
          return entry.toMap()
              .value(QStringLiteral("name"))
              .toString()
              .contains(QStringLiteral("Switch Bus 1–Bus 2"),
                        Qt::CaseInsensitive);
        });
    const auto emtGflSignal = std::find_if(
        emtSeries.cbegin(), emtSeries.cend(), [](const QVariant &entry) {
          const QString name =
              entry.toMap().value(QStringLiteral("name")).toString();
          return name.startsWith(QStringLiteral("Measured active power · ")) &&
                 entry.toMap().value(QStringLiteral("unit")).toString() ==
                     QStringLiteral("W") &&
                 name.contains(QStringLiteral("Generator 1 at Bus 2"));
        });
    bool emtGflSignalFiniteAndResponsive = false;
    double emtGflInitialPower = 0.0;
    double emtGflFinalPower = 0.0;
    double emtGflWindowMean = 0.0;
    int emtGflWindowSamples = 0;
    if (emtGflSignal != emtSeries.cend()) {
      const QVariantList values =
          emtGflSignal->toMap().value(QStringLiteral("values")).toList();
      const bool bounded = std::all_of(
          values.cbegin(), values.cend(), [](const QVariant &value) {
            return std::abs(value.toDouble()) < 2e4;
          });
      emtGflSignalFiniteAndResponsive =
          values.size() >= 900 && bounded &&
          std::abs(values.last().toDouble() - values.first().toDouble()) > 50.0;
      if (!values.isEmpty()) {
        emtGflInitialPower = values.first().toDouble();
        emtGflFinalPower = values.last().toDouble();
      }
      const auto window = meanPowerInWindow(*emtGflSignal, 2e-1, 3e-1);
      emtGflWindowMean = window.first;
      emtGflWindowSamples = window.second;
    }
    const auto emtGflReactiveSignal = std::find_if(
        emtSeries.cbegin(), emtSeries.cend(), [](const QVariant &entry) {
          const QString name =
              entry.toMap().value(QStringLiteral("name")).toString();
          return name.startsWith(
                     QStringLiteral("Measured reactive power · ")) &&
                 entry.toMap().value(QStringLiteral("unit")).toString() ==
                     QStringLiteral("var") &&
                 name.contains(QStringLiteral("Generator 1 at Bus 2"));
        });
    double emtGflReactiveWindowMean = 0.0;
    double emtGflPreReactiveWindowMean = 0.0;
    int emtGflReactiveWindowSamples = 0;
    bool emtGflReactiveResponsive = false;
    if (emtGflReactiveSignal != emtSeries.cend()) {
      const QVariantList values = emtGflReactiveSignal->toMap()
                                      .value(QStringLiteral("values"))
                                      .toList();
      const bool bounded = std::all_of(
          values.cbegin(), values.cend(), [](const QVariant &value) {
            return std::abs(value.toDouble()) < 2e4;
          });
      emtGflReactiveResponsive =
          values.size() >= 900 && bounded &&
          std::abs(values.last().toDouble() - values.first().toDouble()) > 50.0;
      const auto window =
          meanPowerInWindow(*emtGflReactiveSignal, 4e-1, 4.4e-1);
      emtGflReactiveWindowMean = window.first;
      emtGflReactiveWindowSamples = window.second;
      emtGflPreReactiveWindowMean =
          meanPowerInWindow(*emtGflReactiveSignal, 2e-1, 3e-1).first;
    }
    const auto emtGflLateP = emtGflSignal != emtSeries.cend()
                                 ? meanPowerInWindow(*emtGflSignal, 8e-1, 9e-1)
                                 : std::pair<double, int>{0.0, 0};
    const auto emtGflLateQ =
        emtGflReactiveSignal != emtSeries.cend()
            ? meanPowerInWindow(*emtGflReactiveSignal, 8e-1, 9e-1)
            : std::pair<double, int>{0.0, 0};
    if (emtResult.value(QStringLiteral("sampleCount")).toInt() < 99000 ||
        !emtResistorTrace || !emtSwitchTrace || !emtGflFrequencyValid ||
        !emtFrequencySummaryValid || !emtGflSignalFiniteAndResponsive ||
        dpGflWindowSamples < 50 || emtGflWindowSamples < 50 ||
        !dpGflReactiveResponsive || !emtGflReactiveResponsive ||
        dpGflReactiveWindowSamples < 50 || emtGflReactiveWindowSamples < 50 ||
        dpGflLateP.second < 50 || dpGflLateQ.second < 50 ||
        emtGflLateP.second < 50 || emtGflLateQ.second < 50 ||
        dpGflReactiveWindowMean - dpGflPreReactiveWindowMean < 500.0 ||
        emtGflReactiveWindowMean - emtGflPreReactiveWindowMean < 500.0 ||
        std::abs(dpGflReactiveWindowMean - emtGflReactiveWindowMean) >
            0.05 * std::max(std::abs(dpGflReactiveWindowMean),
                            std::abs(emtGflReactiveWindowMean)) ||
        std::abs(dpGflWindowMean - 6000.0) > 600.0 ||
        std::abs(emtGflWindowMean - 6000.0) > 600.0 ||
        std::abs(dpGflWindowMean - emtGflWindowMean) >
            0.05 * std::max(std::abs(dpGflWindowMean),
                            std::abs(emtGflWindowMean)) ||
        std::abs(dpGflLateP.first - 6000.0) > 600.0 ||
        std::abs(emtGflLateP.first - 6000.0) > 600.0 ||
        std::abs(dpGflLateQ.first - 1500.0) > 100.0 ||
        std::abs(emtGflLateQ.first - 1500.0) > 100.0 ||
        std::abs(dpGflLateP.first - emtGflLateP.first) > 300.0 ||
        std::abs(dpGflLateQ.first - emtGflLateQ.first) > 100.0)
      throw std::runtime_error(
          QStringLiteral(
              "The EMT Ph3 SSN validation failed (samples=%1, resistor=%2, "
              "switch=%3, GFL frequency=%4, frequency summary=%5, P "
              "response=%6, "
              "Q response=%7, P mean=%8 W, Q pre/post means=%9/%10 var, "
              "Q window samples=%11).")
              .arg(emtResult.value(QStringLiteral("sampleCount")).toInt())
              .arg(emtResistorTrace)
              .arg(emtSwitchTrace)
              .arg(emtGflFrequencyValid)
              .arg(emtFrequencySummaryValid)
              .arg(emtGflSignalFiniteAndResponsive)
              .arg(emtGflReactiveResponsive)
              .arg(emtGflWindowMean)
              .arg(emtGflPreReactiveWindowMean)
              .arg(emtGflReactiveWindowMean)
              .arg(emtGflReactiveWindowSamples)
              .toStdString());
    const auto runStateSpaceVsi = [&configuration](const QString &domain) {
      QVariantMap testConfiguration = configuration;
      testConfiguration.insert(QStringLiteral("timeStepSeconds"), 50e-6);
      testConfiguration.insert(QStringLiteral("simulationTimeSeconds"), 0.05);
      testConfiguration.insert(QStringLiteral("events"), QVariantList{});
      QVariantList generators =
          testConfiguration.value(QStringLiteral("generators")).toList();
      if (generators.isEmpty())
        throw std::runtime_error(
            "The state-space VSI regression has no generator fixture.");
      QVariantMap converter = generators.front().toMap();
      converter.insert(QStringLiteral("modelKind"),
                       QStringLiteral("vsi-state-space"));
      generators.front() = converter;
      testConfiguration.insert(QStringLiteral("generators"), generators);
      const QVariantMap result = DpsimSimulationAdapter{}.run(
          domain, QStringLiteral("slack-piline-load"), testConfiguration,
          std::make_shared<std::atomic_bool>(false));
      const QVariantList plots =
          result.value(QStringLiteral("plotSeries")).toList();
      const auto meanSignal = [&plots, &domain](const QString &prefix) {
        const auto signal = std::find_if(
            plots.cbegin(), plots.cend(), [&prefix](const QVariant &entry) {
              const QVariantMap series = entry.toMap();
              return series.value(QStringLiteral("name"))
                         .toString()
                         .startsWith(prefix) &&
                     series.value(QStringLiteral("name"))
                         .toString()
                         .contains(QStringLiteral("Generator 1 at Bus 2"));
            });
        if (signal == plots.cend())
          throw std::runtime_error(("The " + domain.toStdString() +
                                    " state-space VSI result omitted " +
                                    prefix.toStdString())
                                       .c_str());
        const QVariantMap series = signal->toMap();
        const QVariantList times =
            series.value(QStringLiteral("times")).toList();
        const QVariantList values =
            series.value(QStringLiteral("values")).toList();
        double sum = 0.0;
        int count = 0;
        for (qsizetype i = 0; i < std::min(times.size(), values.size()); ++i) {
          const double time = times[i].toDouble();
          const double value = values[i].toDouble();
          if (!std::isfinite(time) || !std::isfinite(value) ||
              std::abs(value) > 1e8)
            throw std::runtime_error(
                ("The " + domain.toStdString() +
                 " state-space VSI produced non-finite or unbounded " +
                 prefix.toStdString())
                    .c_str());
          if (time >= 0.02 && time < 0.04) {
            sum += value;
            ++count;
          }
        }
        if (count < 100)
          throw std::runtime_error(
              ("The " + domain.toStdString() +
               " state-space VSI has too few late-window samples for " +
               prefix.toStdString())
                  .c_str());
        return sum / count;
      };
      if (result.value(QStringLiteral("sampleCount")).toInt() < 100)
        throw std::runtime_error(("The " + domain.toStdString() +
                                  " state-space VSI returned too few samples.")
                                     .c_str());
      return std::pair<double, double>{
          meanSignal(QStringLiteral("Measured active power · ")),
          meanSignal(QStringLiteral("Measured reactive power · "))};
    };
    const auto dpStateSpaceVsi = runStateSpaceVsi(QStringLiteral("DP"));
    const auto emtStateSpaceVsi = runStateSpaceVsi(QStringLiteral("EMT"));
    const auto withinRelativeTolerance = [](double left, double right,
                                            double tolerance) {
      return std::abs(left - right) <=
             tolerance * std::max({1.0, std::abs(left), std::abs(right)});
    };
    if (!withinRelativeTolerance(dpStateSpaceVsi.first, emtStateSpaceVsi.first,
                                 0.3) ||
        !withinRelativeTolerance(dpStateSpaceVsi.second,
                                 emtStateSpaceVsi.second, 0.3))
      throw std::runtime_error(
          QStringLiteral("The DP/EMT state-space VSI powers diverged "
                         "(P=%1/%2 W, Q=%3/%4 var).")
              .arg(dpStateSpaceVsi.first)
              .arg(emtStateSpaceVsi.first)
              .arg(dpStateSpaceVsi.second)
              .arg(emtStateSpaceVsi.second)
              .toStdString());
    std::cout << "DP/EMT Ph3 SSN grid-following inverter, PiLine, "
                 "impedance-load, capacitor, "
                 "inductor, and resistor simulations passed "
              << "with " << samples << " DP and "
              << emtResult.value(QStringLiteral("sampleCount")).toInt()
              << " EMT samples; GFL P initial/final " << dpGflInitialPower
              << "/" << dpGflFinalPower << " W (DP), " << emtGflInitialPower
              << "/" << emtGflFinalPower << " W (EMT); 200-300 ms mean P "
              << dpGflWindowMean << "/" << emtGflWindowMean
              << " W (DP/EMT); 400-440 ms mean Q " << dpGflReactiveWindowMean
              << "/" << emtGflReactiveWindowMean
              << " var (DP/EMT); 800-900 ms mean P/Q " << dpGflLateP.first
              << "/" << emtGflLateP.first << " W, " << dpGflLateQ.first << "/"
              << emtGflLateQ.first << " var (DP/EMT).\n";
    return EXIT_SUCCESS;
  } catch (const std::exception &error) {
    std::cerr << "DP Ph3 SSN simulation failed: " << error.what() << '\n';
    return EXIT_FAILURE;
  }
}

int runDpsimPh3SsnCurrentSourceSmoke() {
  QVariantMap configuration{
      {QStringLiteral("sourceKind"), QStringLiteral("network-injection")},
      {QStringLiteral("sourceVoltageKv"), 0.4},
      {QStringLiteral("sourceBus"), QStringLiteral("bus1")},
      {QStringLiteral("frequencyHz"), 50.0},
      {QStringLiteral("timeStepSeconds"), 1e-5},
      {QStringLiteral("simulationTimeSeconds"), 0.02},
      {QStringLiteral("buses"),
       QVariantList{
           QVariantMap{{QStringLiteral("id"), QStringLiteral("bus1")},
                       {QStringLiteral("name"), QStringLiteral("Bus 1")},
                       {QStringLiteral("nominalVoltageV"), 400.0}},
           QVariantMap{{QStringLiteral("id"), QStringLiteral("bus2")},
                       {QStringLiteral("name"), QStringLiteral("Bus 2")},
                       {QStringLiteral("nominalVoltageV"), 400.0}}}},
      {QStringLiteral("lines"),
       QVariantList{QVariantMap{
           {QStringLiteral("id"), QStringLiteral("line1")},
           {QStringLiteral("from"), QStringLiteral("bus1")},
           {QStringLiteral("to"), QStringLiteral("bus2")},
           {QStringLiteral("modelKind"), QStringLiteral("ssn-pi-line")},
           {QStringLiteral("resistanceOhm"), 0.1},
           {QStringLiteral("inductanceH"), 1e-4},
           {QStringLiteral("capacitanceF"), 1e-8}}}},
      {QStringLiteral("currentSources"),
       QVariantList{QVariantMap{
           {QStringLiteral("id"), QStringLiteral("current-source-ssn")},
           {QStringLiteral("bus"), QStringLiteral("bus2")},
           {QStringLiteral("activePowerKw"), 0.5},
           {QStringLiteral("reactivePowerKvar"), 0.1}}}},
      {QStringLiteral("guiLoggingOptions"),
       QVariantMap{{QStringLiteral("currentRms"), true}}}};
  try {
    const auto run = [&configuration](const QString &domain,
                                      bool controlled = false,
                                      bool withSetpoint = false,
                                      bool withReactiveSetpoint = false) {
      QVariantMap testConfiguration = configuration;
      QVariantList sources =
          testConfiguration.value(QStringLiteral("currentSources")).toList();
      QVariantMap source = sources.front().toMap();
      source.insert(QStringLiteral("controlled"), controlled);
      sources.front() = source;
      testConfiguration.insert(QStringLiteral("currentSources"), sources);
      if (withSetpoint)
        testConfiguration.insert(
            QStringLiteral("events"),
            QVariantList{QVariantMap{
                {QStringLiteral("type"), QStringLiteral("setpoint")},
                {QStringLiteral("target"),
                 QStringLiteral("current-source-ssn")},
                {QStringLiteral("parameter"), QStringLiteral("activePowerW")},
                {QStringLiteral("timeSeconds"), 0.01},
                {QStringLiteral("value"), 1500.0}}});
      if (withReactiveSetpoint) {
        QVariantList events =
            testConfiguration.value(QStringLiteral("events")).toList();
        events.push_back(QVariantMap{
            {QStringLiteral("type"), QStringLiteral("setpoint")},
            {QStringLiteral("target"), QStringLiteral("current-source-ssn")},
            {QStringLiteral("parameter"), QStringLiteral("reactivePowerVar")},
            {QStringLiteral("timeSeconds"), 0.015},
            {QStringLiteral("value"), 1000.0}});
        testConfiguration.insert(QStringLiteral("events"), events);
      }
      return DpsimSimulationAdapter{}.run(
          domain, QStringLiteral("slack-piline-load"), testConfiguration,
          std::make_shared<std::atomic_bool>(false));
    };
    const QVariantMap dp = run(QStringLiteral("DP"));
    const QVariantMap emt = run(QStringLiteral("EMT"));
    const auto findCurrent = [](const QVariantMap &result,
                                const QString &domain) {
      const QVariantList plots =
          result.value(QStringLiteral("plotSeries")).toList();
      const auto trace =
          std::find_if(plots.cbegin(), plots.cend(), [](const QVariant &entry) {
            const QString name =
                entry.toMap().value(QStringLiteral("name")).toString();
            return name.startsWith(QStringLiteral("Current RMS · A · ")) &&
                   name.contains(QStringLiteral("Current source"));
          });
      if (trace == plots.cend())
        throw std::runtime_error(
            (domain.toStdString() + " SSN current-source RMS trace is missing.")
                .c_str());
      const QVariantList values =
          trace->toMap().value(QStringLiteral("values")).toList();
      if (values.isEmpty())
        throw std::runtime_error(
            QStringLiteral("%1 SSN current-source trace has no values.")
                .arg(domain)
                .toStdString());
      double sum = 0.0;
      int count = 0;
      for (const QVariant &value : values) {
        const double current = value.toDouble();
        if (!std::isfinite(current) || std::abs(current) > 1e6)
          throw std::runtime_error(
              (domain.toStdString() + " SSN current-source result is invalid.")
                  .c_str());
        if (std::abs(current) > 1e-6) {
          sum += std::abs(current);
          ++count;
        }
      }
      if (count == 0)
        throw std::runtime_error(
            (domain.toStdString() + " SSN current-source trace is empty.")
                .c_str());
      return sum / count;
    };
    const double dpRms = findCurrent(dp, QStringLiteral("DP"));
    const double emtRms = findCurrent(emt, QStringLiteral("EMT"));
    const double controlledDpRms = findCurrent(run(QStringLiteral("DP"), true),
                                               QStringLiteral("DP controlled"));
    const double controlledEmtRms = findCurrent(
        run(QStringLiteral("EMT"), true), QStringLiteral("EMT controlled"));
    const double controlledDpSetpointRms = findCurrent(
        run(QStringLiteral("DP"), true, true), QStringLiteral("DP controlled"));
    const double controlledEmtSetpointRms =
        findCurrent(run(QStringLiteral("EMT"), true, true),
                    QStringLiteral("EMT controlled"));
    const double controlledDpReactiveSetpointRms =
        findCurrent(run(QStringLiteral("DP"), true, true, true),
                    QStringLiteral("DP controlled"));
    const double controlledEmtReactiveSetpointRms =
        findCurrent(run(QStringLiteral("EMT"), true, true, true),
                    QStringLiteral("EMT controlled"));
    const double expectedThreePhaseRms = std::hypot(500.0, 100.0) / 400.0;
    const double relativeError =
        std::abs(dpRms - emtRms) / std::max({1.0, dpRms, emtRms});
    if (relativeError > 0.02 ||
        std::abs(dpRms - expectedThreePhaseRms) / expectedThreePhaseRms >
            0.02 ||
        std::abs(emtRms - expectedThreePhaseRms) / expectedThreePhaseRms >
            0.02 ||
        std::abs(controlledDpRms - expectedThreePhaseRms) /
                expectedThreePhaseRms >
            0.02 ||
        std::abs(controlledEmtRms - expectedThreePhaseRms) /
                expectedThreePhaseRms >
            0.02 ||
        controlledDpSetpointRms < controlledDpRms * 1.15 ||
        controlledEmtSetpointRms < controlledEmtRms * 1.15 ||
        controlledDpReactiveSetpointRms < controlledDpSetpointRms * 1.04 ||
        controlledEmtReactiveSetpointRms < controlledEmtSetpointRms * 1.04)
      throw std::runtime_error(
          QStringLiteral("DP/EMT SSN source RMS mismatch or controlled "
                         "P/Q setpoint was ignored: %1 A / %2 A, expected "
                         "%3 A; controlled baseline %4 A / %5 A, P step "
                         "%6 A / %7 A, P/Q steps %8 A / %9 A.")
              .arg(dpRms)
              .arg(emtRms)
              .arg(expectedThreePhaseRms)
              .arg(controlledDpRms)
              .arg(controlledEmtRms)
              .arg(controlledDpSetpointRms)
              .arg(controlledEmtSetpointRms)
              .arg(controlledDpReactiveSetpointRms)
              .arg(controlledEmtReactiveSetpointRms)
              .toStdString());
    std::cout << "DP and EMT SSN three-phase current-source and controlled "
                 "current-source RMS checks passed ("
              << dpRms << " A / " << emtRms << " A; controlled baseline "
              << controlledDpRms << " A / " << controlledEmtRms
              << " A; after P step " << controlledDpSetpointRms << " A / "
              << controlledEmtSetpointRms << " A; after P/Q steps "
              << controlledDpReactiveSetpointRms << " A / "
              << controlledEmtReactiveSetpointRms << " A).\n";
    return EXIT_SUCCESS;
  } catch (const std::exception &error) {
    std::cerr << "DP/EMT SSN current-source check failed: " << error.what()
              << '\n';
    return EXIT_FAILURE;
  }
}
