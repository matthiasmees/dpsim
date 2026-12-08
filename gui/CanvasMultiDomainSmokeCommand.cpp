// SPDX-License-Identifier: MPL-2.0

#include "CanvasMultiDomainSmokeCommand.h"

#include "DpsimCanvasInProcessEmtAdapter.h"
#include "DpsimCanvasNetworkAdapter.h"
#include "DpsimNetworkRunner.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <utility>

int runCanvasMultiDomainSmoke() {
  const auto component = [](const QString &id, const QString &kind,
                            const QStringList &connections,
                            const QVariantMap &parameters,
                            const QString &displayName = QString()) {
    QVariantMap result{{QStringLiteral("id"), id},
                       {QStringLiteral("kind"), kind},
                       {QStringLiteral("connections"), connections},
                       {QStringLiteral("parameters"), parameters}};
    if (!displayName.isEmpty())
      result.insert(QStringLiteral("displayName"), displayName);
    return result;
  };
  QVariantMap canvas{
      {QStringLiteral("frequencyHz"), 50.0},
      {QStringLiteral("timeStepSeconds"), 1e-5},
      {QStringLiteral("simulationTimeSeconds"), 0.06},
      {QStringLiteral("nominalVoltageV"), 400.0},
      {QStringLiteral("buses"),
       QVariantList{
           QVariantMap{{QStringLiteral("id"), QStringLiteral("bus1")},
                       {QStringLiteral("name"), QStringLiteral("Bus 1")}},
           QVariantMap{{QStringLiteral("id"), QStringLiteral("bus2")},
                       {QStringLiteral("name"), QStringLiteral("Bus 2")}},
           QVariantMap{{QStringLiteral("id"), QStringLiteral("bus3")},
                       {QStringLiteral("name"), QStringLiteral("Bus 3")}}}},
      {QStringLiteral("emt3Components"),
       QVariantList{
           component(QStringLiteral("slack"), QStringLiteral("voltage-source"),
                     {QStringLiteral("bus1")},
                     {{QStringLiteral("voltageV"), 400.0}}),
           component(QStringLiteral("ideal_generator"),
                     QStringLiteral("synchronous-generator-ideal"),
                     {QStringLiteral("bus2")},
                     {{QStringLiteral("ratedApparentPowerVA"), 50000.0},
                      {QStringLiteral("activePowerW"), 5000.0},
                      {QStringLiteral("voltageV"), 400.0}}),
           component(QStringLiteral("ssn_generator"),
                     QStringLiteral("ssn-synchronous-generator"),
                     {QStringLiteral("bus3")},
                     {{QStringLiteral("ratedApparentPowerVA"), 50000.0},
                      {QStringLiteral("activePowerW"), 5000.0},
                      {QStringLiteral("voltageV"), 230.0},
                      {QStringLiteral("inertiaSeconds"), 3.5},
                      {QStringLiteral("resistancePu"), 0.003},
                      {QStringLiteral("xdTransientPu"), 0.3},
                      {QStringLiteral("xqTransientPu"), 0.55},
                      {QStringLiteral("xdPu"), 1.8},
                      {QStringLiteral("xqPu"), 1.7},
                      {QStringLiteral("td0TransientSeconds"), 8.0},
                      {QStringLiteral("tq0TransientSeconds"), 0.4},
                      {QStringLiteral("dampingPu"), 1.0}},
                     QStringLiteral("SSN synchronous generator")),
           component(QStringLiteral("line1"), QStringLiteral("rx-line"),
                     {QStringLiteral("bus1"), QStringLiteral("bus2")},
                     {{QStringLiteral("resistanceOhm"), 0.05},
                      {QStringLiteral("inductanceH"), 1e-3},
                      {QStringLiteral("capacitanceF"), 1e-6}}),
           component(QStringLiteral("ssn_pi_line"),
                     QStringLiteral("ssn-pi-line"),
                     {QStringLiteral("bus1"), QStringLiteral("bus2")},
                     {{QStringLiteral("resistanceOhm"), 0.05},
                      {QStringLiteral("inductanceH"), 1e-3},
                      {QStringLiteral("capacitanceF"), 1e-6}},
                     QStringLiteral("SSN PiLine")),
           component(QStringLiteral("ssn_series_rlc"),
                     QStringLiteral("ssn-rlc"),
                     {QStringLiteral("bus1"), QStringLiteral("bus2")},
                     {{QStringLiteral("resistanceOhm"), 0.05},
                      {QStringLiteral("inductanceH"), 1e-3},
                      {QStringLiteral("capacitanceF"), 1e-6}},
                     QStringLiteral("SSN Series RLC")),
           component(QStringLiteral("half_line"),
                     QStringLiteral("half-decoupling-line"),
                     {QStringLiteral("bus1"), QStringLiteral("bus2")},
                     {{QStringLiteral("resistanceOhm"), 0.05},
                      {QStringLiteral("inductanceH"), 1e-3},
                      {QStringLiteral("capacitanceF"), 1e-6}}),
           component(QStringLiteral("transformer1"),
                     QStringLiteral("transformer"),
                     {QStringLiteral("bus2"), QStringLiteral("bus3")},
                     {{QStringLiteral("nominalVoltagePrimaryV"), 400.0},
                      {QStringLiteral("nominalVoltageSecondaryV"), 230.0},
                      {QStringLiteral("ratedPowerVA"), 100000.0},
                      {QStringLiteral("ratioAbs"), 400.0 / 230.0},
                      {QStringLiteral("resistanceOhm"), 0.05},
                      {QStringLiteral("inductanceH"), 1e-3}}),
           component(QStringLiteral("load1"), QStringLiteral("pq-load"),
                     {QStringLiteral("bus3")},
                     {{QStringLiteral("activePowerW"), 10000.0},
                      {QStringLiteral("reactivePowerVar"), 2000.0}}),
           component(QStringLiteral("ssn_impedance_load"),
                     QStringLiteral("ssn-impedance-load"),
                     {QStringLiteral("bus3")},
                     {{QStringLiteral("activePowerW"), 1000.0},
                      {QStringLiteral("reactivePowerVar"), 200.0}},
                     QStringLiteral("SSN impedance load")),
           component(
               QStringLiteral("ssn_induction_motor"),
               QStringLiteral("ssn-induction-motor"), {QStringLiteral("bus1")},
               {{QStringLiteral("activePowerW"), 2818.25588286459},
                {QStringLiteral("reactivePowerVar"), 3282.7396512536484},
                {QStringLiteral("polePairs"), 2},
                {QStringLiteral("statorResistanceOhm"), 2.0},
                {QStringLiteral("rotorResistanceOhm"), 1.5},
                {QStringLiteral("statorInductanceH"), 0.16},
                {QStringLiteral("rotorInductanceH"), 0.16},
                {QStringLiteral("mutualInductanceH"), 0.15},
                {QStringLiteral("rotorInertiaKgM2"), 0.05},
                {QStringLiteral("mechanicalDampingNmS"), 0.003183098861837907}},
               QStringLiteral("SSN induction motor")),
           component(QStringLiteral("gfl_injection"), QStringLiteral("gfl"),
                     {QStringLiteral("bus3")},
                     {{QStringLiteral("activePowerW"), 1000.0},
                      {QStringLiteral("reactivePowerVar"), 200.0}}),
           component(QStringLiteral("ssn_gfl_injection"),
                     QStringLiteral("ssn-gfl"), {QStringLiteral("bus3")},
                     {{QStringLiteral("activePowerW"), 1500.0},
                      {QStringLiteral("reactivePowerVar"), 300.0}}),
           component(QStringLiteral("state_space_injection"),
                     QStringLiteral("vsi-state-space"),
                     {QStringLiteral("bus3")},
                     {{QStringLiteral("activePowerW"), 1000.0},
                      {QStringLiteral("reactivePowerVar"), 200.0},
                      {QStringLiteral("couplingResistanceOhm"), 0.2}},
                     QStringLiteral("State-space VSI")),
           component(QStringLiteral("ideal_current_load"),
                     QStringLiteral("current-source"), {QStringLiteral("bus3")},
                     {{QStringLiteral("activePowerW"), 100.0},
                      {QStringLiteral("reactivePowerVar"), 20.0}}),
           component(QStringLiteral("controlled_current_load"),
                     QStringLiteral("controlled-current-source"),
                     {QStringLiteral("bus3")},
                     {{QStringLiteral("activePowerW"), 100.0},
                      {QStringLiteral("reactivePowerVar"), 20.0}}),
           component(QStringLiteral("grounded_resistor"),
                     QStringLiteral("resistor"),
                     {QStringLiteral("bus3"), QString()},
                     {{QStringLiteral("resistanceOhm"), 100.0}}),
           component(QStringLiteral("bus_resistor"), QStringLiteral("resistor"),
                     {QStringLiteral("bus1"), QStringLiteral("bus2")},
                     {{QStringLiteral("resistanceOhm"), 1000.0}}),
           component(QStringLiteral("grounded_capacitor"),
                     QStringLiteral("capacitor"),
                     {QString(), QStringLiteral("bus3")},
                     {{QStringLiteral("capacitanceF"), 1e-6}}),
           component(QStringLiteral("grounded_inductor"),
                     QStringLiteral("inductor"),
                     {QStringLiteral("bus3"), QString()},
                     {{QStringLiteral("inductanceH"), 0.1}}),
           component(QStringLiteral("ssn_grounded_capacitor"),
                     QStringLiteral("ssn-capacitor"), {QStringLiteral("bus3")},
                     {{QStringLiteral("capacitanceF"), 10e-6}}),
           component(QStringLiteral("ssn_grounded_inductor"),
                     QStringLiteral("ssn-inductor"), {QStringLiteral("bus3")},
                     {{QStringLiteral("inductanceH"), 0.1}}),
           component(QStringLiteral("piecewise_inductor"),
                     QStringLiteral("piecewise-linear-inductor"),
                     {QStringLiteral("bus3")},
                     {{QStringLiteral("inductanceH"), 0.01},
                      {QStringLiteral("kneeCurrentA"), 50.0},
                      {QStringLiteral("saturationCurrentA"), 100.0},
                      {QStringLiteral("saturationInductanceH"), 0.001}}),
           component(QStringLiteral("grounded_shunt"), QStringLiteral("shunt"),
                     {QStringLiteral("bus3")},
                     {{QStringLiteral("conductanceS"), 1e-6},
                      {QStringLiteral("susceptanceS"), 1e-5}}),
           component(QStringLiteral("tie_switch"), QStringLiteral("switch"),
                     {QStringLiteral("bus1"), QStringLiteral("bus2")},
                     {{QStringLiteral("openResistanceOhm"), 1e6},
                      {QStringLiteral("closedResistanceOhm"), 1e-3},
                      {QStringLiteral("closed"), true}}),
           component(QStringLiteral("series_tie"),
                     QStringLiteral("series-switch"),
                     {QStringLiteral("bus1"), QStringLiteral("bus2")},
                     {{QStringLiteral("openResistanceOhm"), 1e6},
                      {QStringLiteral("closedResistanceOhm"), 1e-3},
                      {QStringLiteral("closed"), false}})}}};
  const QVariantMap translated =
      DpsimCanvasNetworkAdapter::toNetworkConfiguration(canvas);
  const QStringList errors =
      translated.value(QStringLiteral("errors")).toStringList();
  if (!errors.isEmpty()) {
    std::cerr << "Canvas domain translation failed:\n"
              << errors.join(QLatin1Char('\n')).toStdString() << '\n';
    return EXIT_FAILURE;
  }
  const QVariantList translatedSwitches =
      translated.value(QStringLiteral("configuration"))
          .toMap()
          .value(QStringLiteral("switches"))
          .toList();
  const bool seriesSwitchPreserved =
      std::any_of(translatedSwitches.cbegin(), translatedSwitches.cend(),
                  [](const QVariant &value) {
                    const QVariantMap sw = value.toMap();
                    return sw.value(QStringLiteral("id")).toString() ==
                               QStringLiteral("series_tie") &&
                           !sw.value(QStringLiteral("closed"), true).toBool();
                  });
  if (!seriesSwitchPreserved) {
    std::cerr << "Canvas domain translation did not preserve the open "
                 "series-switch state.\n";
    return EXIT_FAILURE;
  }
  const QVariantList translatedLines =
      translated.value(QStringLiteral("configuration"))
          .toMap()
          .value(QStringLiteral("lines"))
          .toList();
  if (std::none_of(
          translatedLines.cbegin(), translatedLines.cend(),
          [](const QVariant &value) {
            return value.toMap().value(QStringLiteral("id")).toString() ==
                   QStringLiteral("half_line");
          })) {
    std::cerr << "Canvas domain translation did not include the "
                 "half-decoupling line's PF/DP equivalent.\n";
    return EXIT_FAILURE;
  }
  const QVariantList translatedGenerators =
      translated.value(QStringLiteral("configuration"))
          .toMap()
          .value(QStringLiteral("generators"))
          .toList();
  if (std::none_of(
          translatedGenerators.cbegin(), translatedGenerators.cend(),
          [](const QVariant &value) {
            return value.toMap().value(QStringLiteral("id")).toString() ==
                       QStringLiteral("ideal_generator") &&
                   value.toMap()
                           .value(QStringLiteral("activePowerW"))
                           .toDouble() == 5000.0;
          })) {
    std::cerr << "Canvas domain translation did not preserve the ideal "
                 "generator's PV setpoint.\n";
    return EXIT_FAILURE;
  }
  const bool translatedSsnGenerator = std::any_of(
      translatedGenerators.cbegin(), translatedGenerators.cend(),
      [](const QVariant &value) {
        const QVariantMap generator = value.toMap();
        return generator.value(QStringLiteral("id")).toString() ==
                   QStringLiteral("ssn_generator") &&
               generator.value(QStringLiteral("modelKind")).toString() ==
                   QStringLiteral("ssn-synchronous-generator");
      });
  if (!translatedSsnGenerator) {
    QStringList generatorSummary;
    for (const QVariant &value : translatedGenerators) {
      const QVariantMap generator = value.toMap();
      generatorSummary
          << generator.value(QStringLiteral("id")).toString() +
                 QLatin1Char('[') +
                 generator.value(QStringLiteral("modelKind")).toString() +
                 QLatin1Char(']');
    }
    std::cerr << "Canvas domain translation did not preserve the DP SSN "
                 "synchronous-generator model selection; translated: "
              << generatorSummary.join(QStringLiteral(", ")).toStdString()
              << '\n';
    return EXIT_FAILURE;
  }
  const QVariantList translatedCurrentSources =
      translated.value(QStringLiteral("configuration"))
          .toMap()
          .value(QStringLiteral("currentSources"))
          .toList();
  const auto hasCurrentSourceType =
      [&translatedCurrentSources](const QString &id, bool controlled) {
        return std::any_of(
            translatedCurrentSources.cbegin(), translatedCurrentSources.cend(),
            [&id, controlled](const QVariant &value) {
              const QVariantMap source = value.toMap();
              return source.value(QStringLiteral("id")).toString() == id &&
                     source.value(QStringLiteral("controlled")).toBool() ==
                         controlled;
            });
      };
  if (!hasCurrentSourceType(QStringLiteral("ideal_current_load"), false) ||
      !hasCurrentSourceType(QStringLiteral("controlled_current_load"), true)) {
    std::cerr << "Canvas domain translation did not preserve the two "
                 "current-source model types.\n";
    return EXIT_FAILURE;
  }
  const QVariantList translatedLoads =
      translated.value(QStringLiteral("configuration"))
          .toMap()
          .value(QStringLiteral("loads"))
          .toList();
  const auto hasNegativeInjection = [&translatedLoads](const QString &id) {
    return std::any_of(
        translatedLoads.cbegin(), translatedLoads.cend(),
        [&id](const QVariant &value) {
          const QVariantMap load = value.toMap();
          return load.value(QStringLiteral("id")).toString() == id &&
                 load.value(QStringLiteral("activePowerKw")).toDouble() < 0.0 &&
                 load.value(QStringLiteral("reactivePowerKvar")).toDouble() <
                     0.0;
        });
  };
  const bool stateSpaceTranslatedAsGenerator = std::any_of(
      translatedGenerators.cbegin(), translatedGenerators.cend(),
      [](const QVariant &value) {
        const QVariantMap generator = value.toMap();
        return generator.value(QStringLiteral("id")).toString() ==
                   QStringLiteral("state_space_injection") &&
               generator.value(QStringLiteral("modelKind")).toString() ==
                   QStringLiteral("vsi-state-space") &&
               generator.value(QStringLiteral("activePowerW")).toDouble() >
                   0.0 &&
               generator.value(QStringLiteral("reactivePowerVar")).toDouble() >
                   0.0 &&
               generator.value(QStringLiteral("modelParameters"))
                       .toMap()
                       .value(QStringLiteral("powerFlowRole"))
                       .toString() == QStringLiteral("PQ");
      });
  const bool stateSpaceNotDuplicatedAsLoad = std::none_of(
      translatedLoads.cbegin(), translatedLoads.cend(),
      [](const QVariant &value) {
        return value.toMap().value(QStringLiteral("id")).toString() ==
               QStringLiteral("state_space_injection");
      });
  const bool ssnGflTranslatedAsPqGenerator = std::any_of(
      translatedGenerators.cbegin(), translatedGenerators.cend(),
      [](const QVariant &value) {
        const QVariantMap generator = value.toMap();
        return generator.value(QStringLiteral("id")).toString() ==
                   QStringLiteral("ssn_gfl_injection") &&
               generator.value(QStringLiteral("modelKind")).toString() ==
                   QStringLiteral("ssn-gfl") &&
               generator.value(QStringLiteral("modelParameters"))
                       .toMap()
                       .value(QStringLiteral("powerFlowRole"))
                       .toString() == QStringLiteral("PQ");
      });
  const bool ssnGflNotDuplicatedAsLoad = std::none_of(
      translatedLoads.cbegin(), translatedLoads.cend(),
      [](const QVariant &value) {
        return value.toMap().value(QStringLiteral("id")).toString() ==
               QStringLiteral("ssn_gfl_injection");
      });
  if (!hasNegativeInjection(QStringLiteral("gfl_injection")) ||
      !ssnGflTranslatedAsPqGenerator || !ssnGflNotDuplicatedAsLoad ||
      !stateSpaceTranslatedAsGenerator || !stateSpaceNotDuplicatedAsLoad) {
    std::cerr << "Canvas domain translation did not preserve the converter "
                 "P/Q injection models.\n";
    return EXIT_FAILURE;
  }
  const QVariantMap ssnGflEmtCanvas{
      {QStringLiteral("frequencyHz"), 50.0},
      {QStringLiteral("timeStepSeconds"), 1e-5},
      {QStringLiteral("simulationTimeSeconds"), 1e-3},
      {QStringLiteral("nominalVoltageV"), 400.0},
      {QStringLiteral("buses"),
       QVariantList{
           QVariantMap{{QStringLiteral("id"), QStringLiteral("gfl_ref")}},
           QVariantMap{{QStringLiteral("id"), QStringLiteral("gfl_bus")}}}},
      {QStringLiteral("emt3Components"),
       QVariantList{
           component(QStringLiteral("gfl_slack"),
                     QStringLiteral("ssn-synchronous-generator"),
                     {QStringLiteral("gfl_ref")},
                     {{QStringLiteral("ratedApparentPowerVA"), 100e3},
                      {QStringLiteral("activePowerW"), 10e3},
                      {QStringLiteral("voltageV"), 400.0},
                      {QStringLiteral("inertiaSeconds"), 3.5},
                      {QStringLiteral("resistancePu"), 0.003},
                      {QStringLiteral("xdTransientPu"), 0.3},
                      {QStringLiteral("xqTransientPu"), 0.55},
                      {QStringLiteral("xdPu"), 1.8},
                      {QStringLiteral("xqPu"), 1.7},
                      {QStringLiteral("td0TransientSeconds"), 8.0},
                      {QStringLiteral("tq0TransientSeconds"), 0.4},
                      {QStringLiteral("dampingPu"), 1.0}}),
           component(QStringLiteral("gfl_line"), QStringLiteral("ssn-pi-line"),
                     {QStringLiteral("gfl_ref"), QStringLiteral("gfl_bus")},
                     {{QStringLiteral("resistanceOhm"), 0.05},
                      {QStringLiteral("inductanceH"), 1e-3},
                      {QStringLiteral("capacitanceF"), 1e-6}}),
           component(QStringLiteral("ssn_gfl_injection"),
                     QStringLiteral("ssn-gfl"), {QStringLiteral("gfl_bus")},
                     {{QStringLiteral("activePowerW"), 1500.0},
                      {QStringLiteral("reactivePowerVar"), 300.0}})}}};
  const QVariantMap inProcessEmtTranslation =
      DpsimCanvasInProcessEmtAdapter::toNetworkConfiguration(ssnGflEmtCanvas);
  const QVariantMap inProcessEmtConfiguration =
      inProcessEmtTranslation.value(QStringLiteral("configuration")).toMap();
  const QVariantList inProcessEmtGenerators =
      inProcessEmtConfiguration.value(QStringLiteral("generators")).toList();
  if (!inProcessEmtTranslation.value(QStringLiteral("errors"))
           .toStringList()
           .isEmpty() ||
      std::none_of(
          inProcessEmtGenerators.cbegin(), inProcessEmtGenerators.cend(),
          [](const QVariant &value) {
            const QVariantMap generator = value.toMap();
            return generator.value(QStringLiteral("id")).toString() ==
                       QStringLiteral("ssn_gfl_injection") &&
                   generator.value(QStringLiteral("modelKind")).toString() ==
                       QStringLiteral("ssn-gfl") &&
                   generator.value(QStringLiteral("modelParameters"))
                           .toMap()
                           .value(QStringLiteral("powerFlowRole"))
                           .toString() == QStringLiteral("PQ");
          }))
    throw std::runtime_error(
        ("Canvas EMT translation did not preserve the SSN grid-following "
         "inverter as a PQ-initialized dynamic generator. Errors: " +
         inProcessEmtTranslation.value(QStringLiteral("errors"))
             .toStringList()
             .join(QStringLiteral(" | ")))
            .toStdString());
  const QVariantList translatedPassives =
      translated.value(QStringLiteral("configuration"))
          .toMap()
          .value(QStringLiteral("passives"))
          .toList();
  if (std::none_of(
          translatedPassives.cbegin(), translatedPassives.cend(),
          [](const QVariant &value) {
            const QVariantMap passive = value.toMap();
            return passive.value(QStringLiteral("id")).toString() ==
                       QStringLiteral("piecewise_inductor") &&
                   passive.value(QStringLiteral("kind")).toString() ==
                       QStringLiteral("piecewise-linear-inductor") &&
                   std::abs(passive.value(QStringLiteral("value")).toDouble() -
                            0.01) < 1e-12 &&
                   passive.value(QStringLiteral("modelParameters"))
                           .toMap()
                           .value(QStringLiteral("kneeCurrentA"))
                           .toDouble() == 50.0;
          })) {
    std::cerr << "Canvas domain translation did not preserve the piecewise "
                 "inductor model and saturation parameters.\n";
    return EXIT_FAILURE;
  }
  for (const auto &expected :
       {std::pair{QStringLiteral("ssn_grounded_capacitor"),
                  QStringLiteral("ssn-capacitor")},
        std::pair{QStringLiteral("ssn_grounded_inductor"),
                  QStringLiteral("ssn-inductor")}}) {
    if (std::none_of(
            translatedPassives.cbegin(), translatedPassives.cend(),
            [&expected](const QVariant &value) {
              const QVariantMap passive = value.toMap();
              return passive.value(QStringLiteral("id")).toString() ==
                         expected.first &&
                     passive.value(QStringLiteral("kind")).toString() ==
                         expected.second;
            }))
      throw std::runtime_error(
          "Canvas translation did not preserve the SSN passive model kind.");
  }
  try {
    DpsimNetworkRunner runner;
    QVariantMap runnerConfiguration =
        translated.value(QStringLiteral("configuration")).toMap();
    const auto removeById = [](QVariantMap &configuration, const QString &key,
                               const QSet<QString> &ids) {
      QVariantList retained;
      for (const QVariant &entry : configuration.value(key).toList()) {
        const QVariantMap item = entry.toMap();
        if (!ids.contains(item.value(QStringLiteral("id")).toString()))
          retained.push_back(entry);
      }
      configuration.insert(key, retained);
    };
    // The translation assertions above cover legacy canvas objects for PF.
    // Dynamic checks deliberately use only components with registered SSN
    // models; unsupported physical devices are rejected by the runner.
    removeById(runnerConfiguration, QStringLiteral("lines"),
               {QStringLiteral("half_line")});
    removeById(runnerConfiguration, QStringLiteral("generators"),
               {QStringLiteral("ideal_generator")});
    removeById(runnerConfiguration, QStringLiteral("loads"),
               {QStringLiteral("gfl_injection"),
                QStringLiteral("state_space_injection")});
    runnerConfiguration.insert(QStringLiteral("switches"), QVariantList{});
    runnerConfiguration.insert(QStringLiteral("currentSources"),
                               QVariantList{});
    const QVariantMap unsupportedResult = [&runner, &translated]() {
      QVariantMap unsupported =
          translated.value(QStringLiteral("configuration")).toMap();
      try {
        runner.run(QStringLiteral("DP"), unsupported);
      } catch (const std::exception &error) {
        return QVariantMap{
            {QStringLiteral("rejected"), true},
            {QStringLiteral("message"), QString::fromUtf8(error.what())}};
      }
      return QVariantMap{{QStringLiteral("rejected"), false}};
    }();
    if (!unsupportedResult.value(QStringLiteral("rejected")).toBool() ||
        !unsupportedResult.value(QStringLiteral("message"))
             .toString()
             .contains(QStringLiteral("SSN models only")))
      throw std::runtime_error("DP accepted a canvas containing a component "
                               "without an SSN model.");
    const auto runMode = [&runner, &runnerConfiguration](const QString &mode) {
      try {
        return runner.run(mode, runnerConfiguration);
      } catch (const std::exception &error) {
        throw std::runtime_error((mode +
                                  QStringLiteral(" canvas run failed: ") +
                                  QString::fromUtf8(error.what()))
                                     .toStdString());
      }
    };
    const QVariantMap pf = runMode(QStringLiteral("PF"));
    const QVariantList pfVoltages =
        pf.value(QStringLiteral("voltagePu")).toList();
    if (pfVoltages.size() != 3)
      throw std::runtime_error("PF did not return all three bus voltages.");
    if (std::abs(pfVoltages[0].toDouble() - 1.0) > 0.01 ||
        std::abs(pfVoltages[2].toDouble() - 1.0) > 0.05)
      throw std::runtime_error(
          "PF transformer initialization did not preserve the expected "
          "per-unit voltage bases.");
    const QVariantMap dp = runMode(QStringLiteral("DP"));
    const int samples = dp.value(QStringLiteral("sampleCount")).toInt();
    if (samples < 5000)
      throw std::runtime_error(
          "DP did not return enough samples for a multi-cycle waveform.");
    const qsizetype displayedSamples =
        dp.value(QStringLiteral("time")).toList().size();
    const QVariantList rawDataSources =
        dp.value(QStringLiteral("rawDataSources")).toList();
    if (displayedSamples > 2000 || displayedSamples < 2 ||
        dp.value(QStringLiteral("rawSampleCount")).toInt() != samples ||
        dp.value(QStringLiteral("frequency")).toList().size() !=
            displayedSamples ||
        rawDataSources.isEmpty() ||
        rawDataSources.first()
                .toMap()
                .value(QStringLiteral("sampleCount"))
                .toInt() != samples)
      throw std::runtime_error(
          "DP results did not keep display arrays bounded while preserving "
          "the complete raw sample count and CSV source.");
    const auto hasPassiveTrace = [](const QVariantMap &result,
                                    const QString &componentId) {
      const QVariantList series =
          result.value(QStringLiteral("plotSeries")).toList();
      return std::any_of(series.cbegin(), series.cend(),
                         [&componentId](const QVariant &value) {
                           return value.toMap()
                               .value(QStringLiteral("name"))
                               .toString()
                               .contains(componentId);
                         });
    };
    const auto hasMotorPower = [](const QVariantMap &result,
                                  const QString &signalName, double expected) {
      const QVariantList series =
          result.value(QStringLiteral("plotSeries")).toList();
      const auto signal = std::find_if(
          series.cbegin(), series.cend(), [&signalName](const QVariant &value) {
            return value.toMap().value(QStringLiteral("name")).toString() ==
                   signalName;
          });
      if (signal == series.cend())
        return false;
      const QVariantList values =
          signal->toMap().value(QStringLiteral("values")).toList();
      return !values.isEmpty() && std::isfinite(values.front().toDouble()) &&
             std::abs(values.front().toDouble() - expected) < 0.1;
    };
    const auto firstMotorSpeed = [](const QVariantMap &result, double &speed) {
      const QVariantList series =
          result.value(QStringLiteral("plotSeries")).toList();
      const auto signal = std::find_if(
          series.cbegin(), series.cend(), [](const QVariant &value) {
            return value.toMap().value(QStringLiteral("name")).toString() ==
                   QStringLiteral("Mechanical speed · SSN induction motor");
          });
      if (signal == series.cend())
        return false;
      const QVariantList values =
          signal->toMap().value(QStringLiteral("values")).toList();
      if (values.isEmpty() || !std::isfinite(values.front().toDouble()))
        return false;
      speed = values.front().toDouble();
      return true;
    };
    if (!hasPassiveTrace(dp, QStringLiteral("Capacitor at Bus 3")) ||
        !hasPassiveTrace(dp, QStringLiteral("Inductor at Bus 3"))) {
      QStringList signalNames;
      for (const QVariant &signal :
           dp.value(QStringLiteral("plotSeries")).toList())
        signalNames.push_back(
            signal.toMap().value(QStringLiteral("name")).toString());
      throw std::runtime_error(
          ("DP run did not log both registry-selected SSN passive models; " +
           signalNames.join(QStringLiteral(", ")).toStdString())
              .c_str());
    }
    if (!hasPassiveTrace(dp, QStringLiteral("Saturable inductor at Bus 3")))
      throw std::runtime_error(
          "DP run did not log the registered saturable SSN inductor.");
    const auto signalPeak = [](const QVariantMap &result,
                               const QString &nameFragment, double &peak,
                               double &minimum, double &maximum) {
      const QVariantList series =
          result.value(QStringLiteral("plotSeries")).toList();
      const auto signal = std::find_if(series.cbegin(), series.cend(),
                                       [&nameFragment](const QVariant &v) {
                                         return v.toMap()
                                             .value(QStringLiteral("name"))
                                             .toString()
                                             .contains(nameFragment);
                                       });
      if (signal == series.cend())
        return false;
      const QVariantMap map = signal->toMap();
      const QVariantList values = map.value(QStringLiteral("values")).toList();
      if (map.value(QStringLiteral("unit")).toString() != QStringLiteral("A") ||
          values.size() < 100)
        return false;
      minimum = std::numeric_limits<double>::infinity();
      maximum = -std::numeric_limits<double>::infinity();
      for (const QVariant &value : values) {
        const double sample = value.toDouble();
        if (!std::isfinite(sample))
          return false;
        minimum = std::min(minimum, sample);
        maximum = std::max(maximum, sample);
      }
      peak = std::max(std::abs(minimum), std::abs(maximum));
      return std::isfinite(peak);
    };
    double dpSaturablePeak = 0.0, dpSaturableMinimum = 0.0,
           dpSaturableMaximum = 0.0;
    if (!signalPeak(
            dp, QStringLiteral("Current through Saturable inductor at Bus 3"),
            dpSaturablePeak, dpSaturableMinimum, dpSaturableMaximum) ||
        dpSaturablePeak < 1.0 || dpSaturablePeak > 5000.0 ||
        dpSaturableMaximum - dpSaturableMinimum < 1.0)
      throw std::runtime_error(
          "DP saturable-inductor trace is missing, non-finite, flat, or "
          "outside the expected bounded current range.");
    if (!hasPassiveTrace(dp, QStringLiteral("SSN impedance load")))
      throw std::runtime_error(
          "DP run did not emit an SSN impedance-load component trace.");
    if (!hasPassiveTrace(dp, QStringLiteral("SSN PiLine")))
      throw std::runtime_error(
          "DP run did not emit a registry-selected SSN PiLine trace.");
    if (!hasPassiveTrace(dp, QStringLiteral("SSN Series RLC")))
      throw std::runtime_error(
          "DP run did not emit a registry-selected SSN series RLC trace.");
    if (!hasPassiveTrace(dp, QStringLiteral("SSN synchronous generator")))
      throw std::runtime_error(
          "DP run did not emit a PF-initialized Ph3 SSN generator trace.");
    if (!hasPassiveTrace(dp, QStringLiteral("SSN induction motor")))
      throw std::runtime_error("DP run did not emit a PF-initialized Ph3 SSN "
                               "induction-motor trace.");
    if (!hasMotorPower(
            dp, QStringLiteral("Measured active power · SSN induction motor"),
            2818.25588286459) ||
        !hasMotorPower(
            dp, QStringLiteral("Measured reactive power · SSN induction motor"),
            3282.7396512536484))
      throw std::runtime_error("DP induction-motor P/Q did not initialize to "
                               "the solved PF point.");
    const QVariantMap emt = runMode(QStringLiteral("EMT"));
    if (emt.value(QStringLiteral("sampleCount")).toInt() < 5000)
      throw std::runtime_error(
          "EMT did not return enough samples for a multi-cycle waveform.");
    if (!hasPassiveTrace(emt, QStringLiteral("Capacitor at Bus 3")) ||
        !hasPassiveTrace(emt, QStringLiteral("Inductor at Bus 3")))
      throw std::runtime_error("EMT run did not log both SSN passive models.");
    if (!hasPassiveTrace(emt, QStringLiteral("Saturable inductor at Bus 3")))
      throw std::runtime_error(
          "EMT run did not log the registered saturable SSN inductor.");
    double emtSaturablePeak = 0.0, emtSaturableMinimum = 0.0,
           emtSaturableMaximum = 0.0;
    if (!signalPeak(
            emt,
            QStringLiteral("Current RMS · A · Current through Saturable "
                           "inductor at Bus 3"),
            emtSaturablePeak, emtSaturableMinimum, emtSaturableMaximum) ||
        emtSaturablePeak < 1.0 || emtSaturablePeak > 5000.0 ||
        emtSaturableMinimum <= 0.0 ||
        emtSaturableMaximum - emtSaturableMinimum > 0.05 * emtSaturablePeak)
      throw std::runtime_error(
          ("EMT saturable-inductor three-phase RMS trace is missing, "
           "non-finite, "
           "or outside the expected bounded current range (peak=" +
           std::to_string(emtSaturablePeak) +
           ", min=" + std::to_string(emtSaturableMinimum) +
           ", max=" + std::to_string(emtSaturableMaximum) + ").")
              .c_str());
    double emtSaturablePhasePeak = 0.0, emtSaturablePhaseMinimum = 0.0,
           emtSaturablePhaseMaximum = 0.0;
    if (!signalPeak(
            emt,
            QStringLiteral("Current through Saturable inductor at Bus 3 · "
                           "phase A"),
            emtSaturablePhasePeak, emtSaturablePhaseMinimum,
            emtSaturablePhaseMaximum) ||
        emtSaturablePhasePeak < 1.0 || emtSaturablePhasePeak > 5000.0 ||
        emtSaturablePhaseMaximum - emtSaturablePhaseMinimum < 1.0) {
      QStringList matchingSignals;
      for (const QVariant &entry :
           emt.value(QStringLiteral("plotSeries")).toList()) {
        const QVariantMap signal = entry.toMap();
        const QString name = signal.value(QStringLiteral("name")).toString();
        if (name.contains(QStringLiteral("Saturable"), Qt::CaseInsensitive))
          matchingSignals
              << QStringLiteral("%1 [%2; %3 samples]")
                     .arg(name, signal.value(QStringLiteral("unit")).toString(),
                          QString::number(signal.value(QStringLiteral("values"))
                                              .toList()
                                              .size()));
      }
      throw std::runtime_error(
          ("EMT saturable-inductor phase-A waveform is missing, non-finite, "
           "flat, or outside the expected bounded current range. Signals: " +
           matchingSignals.join(QStringLiteral("; ")).toStdString())
              .c_str());
    }
    if (!hasPassiveTrace(emt, QStringLiteral("SSN impedance load")))
      throw std::runtime_error(
          "EMT run did not emit an SSN impedance-load component trace.");
    if (!hasPassiveTrace(emt, QStringLiteral("SSN PiLine")))
      throw std::runtime_error("EMT run did not emit an SSN PiLine trace.");
    if (!hasPassiveTrace(emt, QStringLiteral("SSN Series RLC")))
      throw std::runtime_error("EMT run did not emit an SSN series RLC trace.");
    if (!hasPassiveTrace(emt, QStringLiteral("SSN induction motor")))
      throw std::runtime_error("EMT run did not emit a PF-initialized Ph3 "
                               "SSN induction-motor trace.");
    if (!hasMotorPower(
            emt, QStringLiteral("Measured active power · SSN induction motor"),
            2818.25588286459) ||
        !hasMotorPower(
            emt,
            QStringLiteral("Measured reactive power · SSN induction motor"),
            3282.7396512536484))
      throw std::runtime_error("EMT induction-motor P/Q did not initialize "
                               "to the solved PF point.");
    QVariantMap stateSpaceEventConfiguration = runnerConfiguration;
    stateSpaceEventConfiguration.insert(QStringLiteral("simulationTimeSeconds"),
                                        0.08);
    stateSpaceEventConfiguration.insert(
        QStringLiteral("events"),
        QVariantList{
            QVariantMap{
                {QStringLiteral("type"), QStringLiteral("setpoint")},
                {QStringLiteral("target"),
                 QStringLiteral("state_space_injection")},
                {QStringLiteral("parameter"), QStringLiteral("activePowerW")},
                {QStringLiteral("value"), 3000.0},
                {QStringLiteral("timeSeconds"), 0.04}},
            QVariantMap{{QStringLiteral("type"), QStringLiteral("setpoint")},
                        {QStringLiteral("target"),
                         QStringLiteral("state_space_injection")},
                        {QStringLiteral("parameter"),
                         QStringLiteral("reactivePowerVar")},
                        {QStringLiteral("value"), 1000.0},
                        {QStringLiteral("timeSeconds"), 0.04}}});
    const auto windowMean = [](const QVariantMap &result,
                               const QString &signalName, double start,
                               double end) {
      const QVariantList series =
          result.value(QStringLiteral("plotSeries")).toList();
      const auto signal = std::find_if(
          series.cbegin(), series.cend(), [&signalName](const QVariant &entry) {
            return entry.toMap().value(QStringLiteral("name")).toString() ==
                   signalName;
          });
      if (signal == series.cend())
        return std::numeric_limits<double>::quiet_NaN();
      const QVariantMap signalMap = signal->toMap();
      const QVariantList times =
          signalMap.value(QStringLiteral("times")).toList();
      const QVariantList values =
          signalMap.value(QStringLiteral("values")).toList();
      if (values.size() != times.size())
        return std::numeric_limits<double>::quiet_NaN();
      double sum = 0.0;
      qsizetype count = 0;
      for (qsizetype i = 0; i < times.size(); ++i) {
        const double time = times[i].toDouble();
        const double value = values[i].toDouble();
        if (time < start || time >= end)
          continue;
        if (!std::isfinite(value))
          return std::numeric_limits<double>::quiet_NaN();
        sum += value;
        ++count;
      }
      return count > 0 ? sum / static_cast<double>(count)
                       : std::numeric_limits<double>::quiet_NaN();
    };
    for (const QString &mode : {QStringLiteral("DP"), QStringLiteral("EMT")}) {
      QVariantMap eventResult;
      try {
        eventResult = runner.run(mode, stateSpaceEventConfiguration);
      } catch (const std::exception &error) {
        throw std::runtime_error(
            (mode + QStringLiteral(" state-space VSI setpoint run failed: ") +
             QString::fromUtf8(error.what()))
                .toStdString());
      }
      const double activeBefore =
          windowMean(eventResult,
                     QStringLiteral("Measured active power · State-space VSI"),
                     0.02, 0.038);
      const double activeAfter =
          windowMean(eventResult,
                     QStringLiteral("Measured active power · State-space VSI"),
                     0.065, 0.079);
      const double reactiveBefore = windowMean(
          eventResult,
          QStringLiteral("Measured reactive power · State-space VSI"), 0.02,
          0.038);
      const double reactiveAfter = windowMean(
          eventResult,
          QStringLiteral("Measured reactive power · State-space VSI"), 0.065,
          0.079);
      if (!std::isfinite(activeBefore) || !std::isfinite(activeAfter) ||
          !std::isfinite(reactiveBefore) || !std::isfinite(reactiveAfter) ||
          std::abs(activeAfter - activeBefore) < 100.0 ||
          std::abs(reactiveAfter - reactiveBefore) < 25.0) {
        QStringList observedSignals;
        for (const QVariant &entry :
             eventResult.value(QStringLiteral("plotSeries")).toList())
          observedSignals.push_back(
              entry.toMap().value(QStringLiteral("name")).toString());
        throw std::runtime_error(
            (mode + QStringLiteral(
                        " state-space VSI setpoint events did not change both "
                        "active and reactive output power (P %1 -> %2 W, "
                        "Q %3 -> %4 var; traces: %5).")
                        .arg(activeBefore)
                        .arg(activeAfter)
                        .arg(reactiveBefore)
                        .arg(reactiveAfter)
                        .arg(observedSignals.join(QStringLiteral("; "))))
                .toStdString());
      }
    }
    double dpMotorSpeed = 0.0, emtMotorSpeed = 0.0;
    if (!firstMotorSpeed(dp, dpMotorSpeed) ||
        !firstMotorSpeed(emt, emtMotorSpeed) ||
        std::abs(dpMotorSpeed - emtMotorSpeed) > 1e-5)
      throw std::runtime_error(
          "DP and EMT induction-motor speeds differ at PF initialization.");

    QVariantMap generatorReferenceCanvas{
        {QStringLiteral("frequencyHz"), 50.0},
        {QStringLiteral("timeStepSeconds"), 1e-5},
        {QStringLiteral("simulationTimeSeconds"), 5e-5},
        {QStringLiteral("nominalVoltageV"), 400.0},
        {QStringLiteral("buses"),
         QVariantList{
             QVariantMap{{QStringLiteral("id"), QStringLiteral("ref_bus")},
                         {QStringLiteral("name"), QStringLiteral("Reference")}},
             QVariantMap{{QStringLiteral("id"), QStringLiteral("load_bus")},
                         {QStringLiteral("name"), QStringLiteral("Load")}}}},
        {QStringLiteral("emt3Components"),
         QVariantList{
             component(QStringLiteral("forming_generator"),
                       QStringLiteral("ssn-synchronous-generator"),
                       {QStringLiteral("ref_bus")},
                       {{QStringLiteral("ratedApparentPowerVA"), 50000.0},
                        {QStringLiteral("activePowerW"), 5000.0},
                        {QStringLiteral("voltageV"), 400.0},
                        {QStringLiteral("inertiaSeconds"), 3.5},
                        {QStringLiteral("resistancePu"), 0.003},
                        {QStringLiteral("xdTransientPu"), 0.3},
                        {QStringLiteral("xqTransientPu"), 0.55},
                        {QStringLiteral("xdPu"), 1.8},
                        {QStringLiteral("xqPu"), 1.7},
                        {QStringLiteral("td0TransientSeconds"), 8.0},
                        {QStringLiteral("tq0TransientSeconds"), 0.4},
                        {QStringLiteral("dampingPu"), 1.0}}),
             component(QStringLiteral("reference_line"),
                       QStringLiteral("rx-line"),
                       {QStringLiteral("ref_bus"), QStringLiteral("load_bus")},
                       {{QStringLiteral("resistanceOhm"), 0.05},
                        {QStringLiteral("inductanceH"), 1e-3},
                        {QStringLiteral("capacitanceF"), 1e-6}}),
             component(QStringLiteral("reference_load"),
                       QStringLiteral("pq-load"), {QStringLiteral("load_bus")},
                       {{QStringLiteral("activePowerW"), 1000.0},
                        {QStringLiteral("reactivePowerVar"), 200.0}})}}};
    const QVariantMap sourceFreePfTranslation =
        DpsimCanvasNetworkAdapter::toNetworkConfiguration(
            generatorReferenceCanvas);
    const QStringList sourceFreePfErrors =
        sourceFreePfTranslation.value(QStringLiteral("errors")).toStringList();
    const QVariantMap sourceFreePfConfiguration =
        sourceFreePfTranslation.value(QStringLiteral("configuration")).toMap();
    if (!sourceFreePfErrors.isEmpty() ||
        sourceFreePfConfiguration.value(QStringLiteral("sourceId"))
                .toString() != QStringLiteral("forming_generator") ||
        sourceFreePfConfiguration.value(QStringLiteral("sourceKind"))
                .toString() != QStringLiteral("ssn-synchronous-generator"))
      throw std::runtime_error(
          "Canvas PF/DP translation did not select the synchronous generator "
          "as its reference source.");
    const QVariantMap sourceFreeEmtTranslation =
        DpsimCanvasInProcessEmtAdapter::toNetworkConfiguration(
            generatorReferenceCanvas);
    const QStringList sourceFreeEmtErrors =
        sourceFreeEmtTranslation.value(QStringLiteral("errors")).toStringList();
    const QVariantMap sourceFreeEmtConfiguration =
        sourceFreeEmtTranslation.value(QStringLiteral("configuration")).toMap();
    if (!sourceFreeEmtErrors.isEmpty() ||
        sourceFreeEmtConfiguration.value(QStringLiteral("sourceId"))
                .toString() != QStringLiteral("forming_generator") ||
        sourceFreeEmtConfiguration.value(QStringLiteral("sourceKind"))
                .toString() != QStringLiteral("ssn-synchronous-generator"))
      throw std::runtime_error(
          "Canvas EMT translation did not select the synchronous generator "
          "as its reference source.");
    const QVariantMap sourceFreePf =
        runner.run(QStringLiteral("PF"), sourceFreePfConfiguration);
    const bool sourceFreePfConverged =
        sourceFreePf.value(QStringLiteral("converged")).toBool();
    if (!sourceFreePfConverged)
      throw std::runtime_error(
          "Power flow did not converge with a synchronous-generator slack "
          "and no network injection.");
    const QVariantMap sourceFreeDp =
        runner.run(QStringLiteral("DP"), sourceFreePfConfiguration);
    const QVariantMap sourceFreeEmt =
        runner.run(QStringLiteral("EMT"), sourceFreeEmtConfiguration);
    if (sourceFreeDp.value(QStringLiteral("sampleCount")).toInt() < 2 ||
        sourceFreeEmt.value(QStringLiteral("sampleCount")).toInt() < 2)
      throw std::runtime_error(
          "DP or EMT did not produce samples with a synchronous-generator "
          "slack and no network injection.");
    QVariantMap gfmReferenceCanvas = generatorReferenceCanvas;
    QVariantList gfmComponents =
        gfmReferenceCanvas.value(QStringLiteral("emt3Components")).toList();
    gfmComponents[0] =
        component(QStringLiteral("forming_gfm"), QStringLiteral("ssn-gfm"),
                  {QStringLiteral("ref_bus")},
                  {{QStringLiteral("ratedApparentPowerVA"), 100000.0},
                   {QStringLiteral("activePowerW"), 10000.0},
                   {QStringLiteral("reactivePowerVar"), 3000.0},
                   {QStringLiteral("voltageV"), 400.0}});
    gfmReferenceCanvas.insert(QStringLiteral("emt3Components"), gfmComponents);
    const QVariantMap sourceFreeGfmPfTranslation =
        DpsimCanvasNetworkAdapter::toNetworkConfiguration(gfmReferenceCanvas);
    const QVariantMap sourceFreeGfmPfConfiguration =
        sourceFreeGfmPfTranslation.value(QStringLiteral("configuration"))
            .toMap();
    const QVariantMap sourceFreeGfmEmtTranslation =
        DpsimCanvasInProcessEmtAdapter::toNetworkConfiguration(
            gfmReferenceCanvas);
    const QVariantMap sourceFreeGfmEmtConfiguration =
        sourceFreeGfmEmtTranslation.value(QStringLiteral("configuration"))
            .toMap();
    if (!sourceFreeGfmPfTranslation.value(QStringLiteral("errors"))
             .toStringList()
             .isEmpty() ||
        sourceFreeGfmPfConfiguration.value(QStringLiteral("sourceId"))
                .toString() != QStringLiteral("forming_gfm") ||
        !sourceFreeGfmEmtTranslation.value(QStringLiteral("errors"))
             .toStringList()
             .isEmpty() ||
        sourceFreeGfmEmtConfiguration.value(QStringLiteral("sourceId"))
                .toString() != QStringLiteral("forming_gfm"))
      throw std::runtime_error(
          "Canvas PF/DP or EMT translation did not select the grid-forming "
          "inverter as its reference source.");
    if (!runner.run(QStringLiteral("PF"), sourceFreeGfmPfConfiguration)
             .value(QStringLiteral("converged"))
             .toBool())
      throw std::runtime_error(
          "Power flow did not converge with a grid-forming inverter slack "
          "and no network injection.");

    QVariantMap gfmPvCanvas = generatorReferenceCanvas;
    QVariantList gfmPvComponents =
        gfmPvCanvas.value(QStringLiteral("emt3Components")).toList();
    gfmPvComponents[0] = component(
        QStringLiteral("pv_grid_source"), QStringLiteral("voltage-source"),
        {QStringLiteral("ref_bus")}, {{QStringLiteral("voltageV"), 400.0}});
    gfmPvComponents.push_back(
        component(QStringLiteral("pv_gfm"), QStringLiteral("ssn-gfm"),
                  {QStringLiteral("load_bus")},
                  {{QStringLiteral("ratedApparentPowerVA"), 100e3},
                   {QStringLiteral("activePowerW"), 4e3},
                   {QStringLiteral("reactivePowerVar"), 0.0},
                   {QStringLiteral("voltageV"), 420.0}}));
    gfmPvCanvas.insert(QStringLiteral("emt3Components"), gfmPvComponents);
    const QVariantMap gfmPvTranslation =
        DpsimCanvasNetworkAdapter::toNetworkConfiguration(gfmPvCanvas);
    const QVariantMap gfmPvConfiguration =
        gfmPvTranslation.value(QStringLiteral("configuration")).toMap();
    const QVariantList gfmPvGenerators =
        gfmPvConfiguration.value(QStringLiteral("generators")).toList();
    const auto gfmPvEntry = std::find_if(
        gfmPvGenerators.cbegin(), gfmPvGenerators.cend(),
        [](const QVariant &entry) {
          return entry.toMap().value(QStringLiteral("id")).toString() ==
                 QStringLiteral("pv_gfm");
        });
    if (!gfmPvTranslation.value(QStringLiteral("errors"))
             .toStringList()
             .isEmpty() ||
        gfmPvEntry == gfmPvGenerators.cend() ||
        gfmPvEntry->toMap()
            .value(QStringLiteral("modelParameters"))
            .toMap()
            .contains(QStringLiteral("powerFlowRole")))
      throw std::runtime_error(
          "Canvas PF translation did not preserve the default GFM PV role.");
    const QVariantMap gfmPvResult =
        runner.run(QStringLiteral("PF"), gfmPvConfiguration);
    const QVariantList gfmPvVoltages =
        gfmPvResult.value(QStringLiteral("voltagePu")).toList();
    if (!gfmPvResult.value(QStringLiteral("converged")).toBool() ||
        gfmPvVoltages.size() != 2 ||
        std::abs(gfmPvVoltages[1].toDouble() - 1.05) > 1e-3)
      throw std::runtime_error(
          "Power flow did not hold the grid-forming inverter at its PV "
          "voltage setpoint.");

    QVariantMap gflPqCanvas = gfmPvCanvas;
    QVariantList gflPqComponents =
        gflPqCanvas.value(QStringLiteral("emt3Components")).toList();
    gflPqComponents.back() =
        component(QStringLiteral("pq_gfl"), QStringLiteral("ssn-gfl"),
                  {QStringLiteral("load_bus")},
                  {{QStringLiteral("ratedApparentPowerVA"), 100e3},
                   {QStringLiteral("activePowerW"), 4e3},
                   {QStringLiteral("reactivePowerVar"), 0.0},
                   {QStringLiteral("voltageV"), 420.0}});
    gflPqCanvas.insert(QStringLiteral("emt3Components"), gflPqComponents);
    const QVariantMap gflPqTranslation =
        DpsimCanvasNetworkAdapter::toNetworkConfiguration(gflPqCanvas);
    QVariantMap gflPqConfiguration =
        gflPqTranslation.value(QStringLiteral("configuration")).toMap();
    QVariantList gflPqGenerators =
        gflPqConfiguration.value(QStringLiteral("generators")).toList();
    for (QVariant &entry : gflPqGenerators) {
      QVariantMap generator = entry.toMap();
      if (generator.value(QStringLiteral("id")).toString() !=
          QStringLiteral("pq_gfl"))
        continue;
      QVariantMap modelParameters =
          generator.value(QStringLiteral("modelParameters")).toMap();
      modelParameters.remove(QStringLiteral("powerFlowRole"));
      generator.insert(QStringLiteral("modelParameters"), modelParameters);
      entry = generator;
    }
    gflPqConfiguration.insert(QStringLiteral("generators"), gflPqGenerators);
    const QVariantMap gflPqResult =
        runner.run(QStringLiteral("PF"), gflPqConfiguration);
    const QVariantList gflPqVoltages =
        gflPqResult.value(QStringLiteral("voltagePu")).toList();
    if (!gflPqTranslation.value(QStringLiteral("errors"))
             .toStringList()
             .isEmpty() ||
        !gflPqResult.value(QStringLiteral("converged")).toBool() ||
        gflPqVoltages.size() != 2 || gflPqVoltages[1].toDouble() < 0.97 ||
        gflPqVoltages[1].toDouble() > 1.03)
      throw std::runtime_error(
          "Power flow did not default a grid-following inverter to PQ when "
          "no explicit role was supplied.");
    const QVariantMap sourceFreeGfmDp =
        runner.run(QStringLiteral("DP"), sourceFreeGfmPfConfiguration);
    const QVariantMap sourceFreeGfmEmt =
        runner.run(QStringLiteral("EMT"), sourceFreeGfmEmtConfiguration);
    if (sourceFreeGfmDp.value(QStringLiteral("sampleCount")).toInt() < 2 ||
        sourceFreeGfmEmt.value(QStringLiteral("sampleCount")).toInt() < 2)
      throw std::runtime_error(
          "DP or EMT did not produce samples with a grid-forming inverter "
          "slack and no network injection.");
    std::cout
        << "SSN-only canvas transformer, line, resistor, generator, and "
           "induction-motor PF/DP/EMT smoke passed with "
           "correct bus voltage bases; source-free synchronous-generator and "
           "GFM PF/DP/EMT passed, with "
        << samples << " DP samples.\n";
    return EXIT_SUCCESS;
  } catch (const std::exception &error) {
    std::cerr << "Canvas PF/DP smoke failed: " << error.what() << '\n';
    return EXIT_FAILURE;
  }
}
