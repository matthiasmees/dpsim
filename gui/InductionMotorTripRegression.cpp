// SPDX-License-Identifier: MPL-2.0

#include "InductionMotorTripRegression.h"

#include "DpsimNetworkRunner.h"

#include <QVariantList>
#include <QVariantMap>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>

int runInductionMotorTripRegression() {
  const auto finiteIeeeDouble = [](double value) {
    return std::isfinite(value);
  };
  const QVariantMap motorParameters{
      {QStringLiteral("polePairs"), 2},
      {QStringLiteral("statorResistanceOhm"), 2.0},
      {QStringLiteral("rotorResistanceOhm"), 1.5},
      {QStringLiteral("statorInductanceH"), 0.16},
      {QStringLiteral("rotorInductanceH"), 0.16},
      {QStringLiteral("mutualInductanceH"), 0.15},
      {QStringLiteral("rotorInertiaKgM2"), 0.05},
      {QStringLiteral("mechanicalDampingNmS"), 0.003183098861837907}};
  const QVariantMap configuration{
      {QStringLiteral("sourceVoltageKv"), 0.4},
      {QStringLiteral("sourceBus"), QStringLiteral("bus1")},
      {QStringLiteral("sourceId"), QStringLiteral("slack")},
      {QStringLiteral("sourceKind"), QStringLiteral("network-injection")},
      {QStringLiteral("frequencyHz"), 50.0},
      {QStringLiteral("timeStepSeconds"), 5e-5},
      {QStringLiteral("simulationTimeSeconds"), 0.08},
      {QStringLiteral("plotBus"), QStringLiteral("bus3")},
      {QStringLiteral("buses"),
       QVariantList{
           QVariantMap{{QStringLiteral("id"), QStringLiteral("bus1")},
                       {QStringLiteral("name"), QStringLiteral("Source")},
                       {QStringLiteral("nominalVoltageV"), 400.0}},
           QVariantMap{{QStringLiteral("id"), QStringLiteral("bus2")},
                       {QStringLiteral("name"), QStringLiteral("Switch")},
                       {QStringLiteral("nominalVoltageV"), 400.0}},
           QVariantMap{{QStringLiteral("id"), QStringLiteral("bus3")},
                       {QStringLiteral("name"), QStringLiteral("Motor")},
                       {QStringLiteral("nominalVoltageV"), 400.0}}}},
      {QStringLiteral("lines"),
       QVariantList{
           QVariantMap{{QStringLiteral("id"), QStringLiteral("line1")},
                       {QStringLiteral("from"), QStringLiteral("bus1")},
                       {QStringLiteral("to"), QStringLiteral("bus2")},
                       {QStringLiteral("modelKind"), QStringLiteral("rx-line")},
                       {QStringLiteral("resistanceOhm"), 1e-6},
                       {QStringLiteral("inductanceH"), 1e-6},
                       {QStringLiteral("capacitanceF"), 1e-12}}}},
      {QStringLiteral("switches"),
       QVariantList{
           QVariantMap{{QStringLiteral("id"), QStringLiteral("trip_switch")},
                       {QStringLiteral("from"), QStringLiteral("bus2")},
                       {QStringLiteral("to"), QStringLiteral("bus3")},
                       {QStringLiteral("closed"), true}}}},
      {QStringLiteral("loads"),
       QVariantList{QVariantMap{
           {QStringLiteral("id"), QStringLiteral("motor")},
           {QStringLiteral("bus"), QStringLiteral("bus3")},
           {QStringLiteral("modelKind"), QStringLiteral("ssn-induction-motor")},
           {QStringLiteral("activePowerKw"), 2.81825588286459},
           {QStringLiteral("reactivePowerKvar"), 3.2827396512536484},
           {QStringLiteral("modelParameters"), motorParameters}}}},
      {QStringLiteral("events"),
       QVariantList{QVariantMap{
           {QStringLiteral("type"), QStringLiteral("switch")},
           {QStringLiteral("target"), QStringLiteral("trip_switch")},
           {QStringLiteral("parameter"), QStringLiteral("closed")},
           {QStringLiteral("timeSeconds"), 0.02},
           {QStringLiteral("value"), false}}}}};
  const auto readMotorSpeed = [](const QVariantMap &result, QVariantList &times,
                                 QVariantList &speeds) {
    const QVariantList series =
        result.value(QStringLiteral("plotSeries")).toList();
    const auto signal =
        std::find_if(series.cbegin(), series.cend(), [](const QVariant &entry) {
          return entry.toMap()
              .value(QStringLiteral("name"))
              .toString()
              .startsWith(QStringLiteral("Mechanical speed · "));
        });
    if (signal == series.cend())
      return false;
    times = signal->toMap().value(QStringLiteral("times")).toList();
    speeds = signal->toMap().value(QStringLiteral("values")).toList();
    return times.size() > 2 && times.size() == speeds.size() &&
           times.back().toDouble() >= 0.08 - 5e-5 &&
           std::all_of(speeds.cbegin(), speeds.cend(), [](const QVariant &v) {
             return std::isfinite(v.toDouble());
           });
  };
  try {
    DpsimNetworkRunner runner;
    const QVariantMap dp = runner.run(QStringLiteral("DP"), configuration);
    const QVariantMap emt = runner.run(QStringLiteral("EMT"), configuration);
    QVariantList dpTimes, dpSpeeds, emtTimes, emtSpeeds;
    if (!readMotorSpeed(dp, dpTimes, dpSpeeds) ||
        !readMotorSpeed(emt, emtTimes, emtSpeeds))
      throw std::runtime_error("The induction-motor trip run did not produce "
                               "finite speed traces.");
    const auto indexAt = [](const QVariantList &times, double requested) {
      const auto it = std::lower_bound(times.cbegin(), times.cend(), requested,
                                       [](const QVariant &time, double value) {
                                         return time.toDouble() < value;
                                       });
      return std::min(static_cast<qsizetype>(it - times.cbegin()),
                      static_cast<qsizetype>(times.size() - 1));
    };
    const qsizetype dpTrip = indexAt(dpTimes, 0.021);
    const qsizetype emtTrip = indexAt(emtTimes, 0.021);
    const double dpInitial = dpSpeeds.front().toDouble();
    const double emtInitial = emtSpeeds.front().toDouble();
    const double dpAtTrip = dpSpeeds[dpTrip].toDouble();
    const double emtAtTrip = emtSpeeds[emtTrip].toDouble();
    const double dpFinal = dpSpeeds.back().toDouble();
    const double emtFinal = emtSpeeds.back().toDouble();
    const double speedDifference = dpFinal - emtFinal;
    if (!finiteIeeeDouble(dpInitial) || !finiteIeeeDouble(emtInitial) ||
        !finiteIeeeDouble(dpAtTrip) || !finiteIeeeDouble(emtAtTrip) ||
        !finiteIeeeDouble(dpFinal) || !finiteIeeeDouble(emtFinal) ||
        !finiteIeeeDouble(speedDifference) ||
        std::abs(dpInitial - emtInitial) > 1e-5 || dpFinal >= dpAtTrip - 1.0 ||
        emtFinal >= emtAtTrip - 1.0 || std::abs(dpFinal - emtFinal) > 1.0)
      throw std::runtime_error(
          "DP and EMT induction-motor trip responses did not show matching "
          "shaft deceleration.");
    std::cout << "Ph3 DP/EMT induction-motor trip regression passed: DP/EMT "
                 "shaft-speed difference at end = "
              << std::abs(speedDifference) << " rad/s.\n";
    return EXIT_SUCCESS;
  } catch (const std::exception &error) {
    std::cerr << "Ph3 induction-motor trip regression failed: " << error.what()
              << '\n';
    return EXIT_FAILURE;
  }
}
