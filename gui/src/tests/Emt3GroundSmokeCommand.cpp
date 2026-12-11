// SPDX-License-Identifier: MPL-2.0

#include "Emt3GroundSmokeCommand.h"

#include "DpsimCanvasNetworkAdapter.h"
#include "DpsimEmt3CaseGenerator.h"
#include "SimulationAdapter.h"

#include <QDebug>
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

int runEmt3GroundSmoke() {
  const auto component = [](const QString &id, const QString &kind,
                            const QStringList &connections,
                            const QVariantMap &parameters) {
    return QVariantMap{{QStringLiteral("id"), id},
                       {QStringLiteral("kind"), kind},
                       {QStringLiteral("terminalCount"), connections.size()},
                       {QStringLiteral("connections"), connections},
                       {QStringLiteral("parameters"), parameters}};
  };
  const QVariantList components{
      component(QStringLiteral("source"), QStringLiteral("voltage-source"),
                {QStringLiteral("bus1")},
                {{QStringLiteral("voltageV"), 400.0}}),
      component(QStringLiteral("load_resistor"), QStringLiteral("resistor"),
                {QStringLiteral("bus1"), QString()},
                {{QStringLiteral("resistanceOhm"), 100.0}}),
      component(QStringLiteral("load_step"), QStringLiteral("pq-load"),
                {QStringLiteral("bus1")},
                {{QStringLiteral("activePowerW"), 10000.0},
                 {QStringLiteral("reactivePowerVar"), 1000.0}}),
      component(QStringLiteral("rx_load_step"), QStringLiteral("rx-load"),
                {QStringLiteral("bus1")},
                {{QStringLiteral("activePowerW"), 10000.0},
                 {QStringLiteral("reactivePowerVar"), 1000.0}}),
      component(QStringLiteral("ground_switch"), QStringLiteral("switch"),
                {QStringLiteral("bus1"), QString()},
                {{QStringLiteral("closed"), true}})};
  const QVariantList events{
      QVariantMap{{QStringLiteral("type"), QStringLiteral("load-step")},
                  {QStringLiteral("timeSeconds"), 1e-4},
                  {QStringLiteral("target"), QStringLiteral("load_step")},
                  {QStringLiteral("parameter"), QStringLiteral("activePowerW")},
                  {QStringLiteral("value"), 30000.0}},
      QVariantMap{{QStringLiteral("type"), QStringLiteral("load-step")},
                  {QStringLiteral("timeSeconds"), 1e-4},
                  {QStringLiteral("target"), QStringLiteral("rx_load_step")},
                  {QStringLiteral("parameter"), QStringLiteral("activePowerW")},
                  {QStringLiteral("value"), 30000.0}},
      QVariantMap{{QStringLiteral("type"), QStringLiteral("switch")},
                  {QStringLiteral("timeSeconds"), 1.5e-4},
                  {QStringLiteral("target"), QStringLiteral("ground_switch")},
                  {QStringLiteral("parameter"), QStringLiteral("closed")},
                  {QStringLiteral("value"), false}}};
  QVariantMap configuration{
      {QStringLiteral("frequencyHz"), 50.0},
      {QStringLiteral("timeStepSeconds"), 50e-6},
      {QStringLiteral("simulationTimeSeconds"), 2e-4},
      {QStringLiteral("nominalVoltageV"), 400.0},
      {QStringLiteral("buses"),
       QVariantList{
           QVariantMap{{QStringLiteral("id"), QStringLiteral("bus1")}}}},
      {QStringLiteral("emt3Components"), components},
      {QStringLiteral("events"), events}};
  QVariantMap generated = DpsimEmt3CaseGenerator::generate(configuration);
  const QStringList errors =
      generated.value(QStringLiteral("errors")).toStringList();
  if (!errors.isEmpty()) {
    qCritical().noquote() << "Grounded-branch model validation failed:"
                          << errors.join(QLatin1Char('\n'));
    return EXIT_FAILURE;
  }
  configuration.insert(QStringLiteral("_generatedCppSource"),
                       generated.value(QStringLiteral("source")));
  try {
    DpsimSimulationAdapter adapter;
    auto stop = std::make_shared<std::atomic_bool>(false);
    const QVariantMap inProcessGroundFault{
        {QStringLiteral("frequencyHz"), 50.0},
        {QStringLiteral("timeStepSeconds"), 50e-6},
        {QStringLiteral("simulationTimeSeconds"), 2e-4},
        {QStringLiteral("nominalVoltageV"), 400.0},
        {QStringLiteral("buses"),
         QVariantList{
             QVariantMap{{QStringLiteral("id"), QStringLiteral("bus1")},
                         {QStringLiteral("name"), QStringLiteral("Source")}},
             QVariantMap{
                 {QStringLiteral("id"), QStringLiteral("bus2")},
                 {QStringLiteral("name"), QStringLiteral("Fault bus")}}}},
        {QStringLiteral("emt3Components"),
         QVariantList{
             component(QStringLiteral("source"),
                       QStringLiteral("network-injection"),
                       {QStringLiteral("bus1")},
                       {{QStringLiteral("voltageV"), 400.0}}),
             component(QStringLiteral("feeder"), QStringLiteral("pi-line"),
                       {QStringLiteral("bus1"), QStringLiteral("bus2")},
                       {{QStringLiteral("resistanceOhm"), 1.0},
                        {QStringLiteral("inductanceH"), 1e-3},
                        {QStringLiteral("capacitanceF"), 1e-6}}),
             component(QStringLiteral("ground_fault"), QStringLiteral("switch"),
                       {QStringLiteral("bus2"), QString{}},
                       {{QStringLiteral("openResistanceOhm"), 1e6},
                        {QStringLiteral("closedResistanceOhm"), 0.05},
                        {QStringLiteral("closed"), false}}),
             component(QStringLiteral("load"), QStringLiteral("pq-load"),
                       {QStringLiteral("bus2")},
                       {{QStringLiteral("activePowerW"), 10000.0},
                        {QStringLiteral("reactivePowerVar"), 5000.0}})}},
        {QStringLiteral("events"),
         QVariantList{QVariantMap{
             {QStringLiteral("type"), QStringLiteral("switch")},
             {QStringLiteral("timeSeconds"), 1e-4},
             {QStringLiteral("target"), QStringLiteral("ground_fault")},
             {QStringLiteral("parameter"), QStringLiteral("closed")},
             {QStringLiteral("value"), true}}}}};
    const QVariantMap pfDpTranslation =
        DpsimCanvasNetworkAdapter::toNetworkConfiguration(inProcessGroundFault);
    const QStringList pfDpErrors =
        pfDpTranslation.value(QStringLiteral("errors")).toStringList();
    if (!pfDpErrors.isEmpty())
      throw std::runtime_error(
          QStringLiteral("Ground-fault PF/DP translation failed: %1")
              .arg(pfDpErrors.join(QLatin1Char('\n')))
              .toStdString());
    QVariantMap inProcessNetworkConfiguration = inProcessGroundFault;
    inProcessNetworkConfiguration.insert(
        QStringLiteral("_canvasNetworkConfiguration"),
        pfDpTranslation.value(QStringLiteral("configuration")));
    const auto hasGroundFaultResponse = [](const QVariantMap &result) {
      double preFaultPeak = 0.0;
      double postFaultPeak = 0.0;
      for (const QVariant &entry :
           result.value(QStringLiteral("plotSeries")).toList()) {
        const QVariantMap signal = entry.toMap();
        if (!signal.value(QStringLiteral("name"))
                 .toString()
                 .startsWith(QStringLiteral("Voltage at Fault bus")))
          continue;
        const QVariantList times =
            signal.value(QStringLiteral("times")).toList();
        const QVariantList values =
            signal.value(QStringLiteral("values")).toList();
        for (qsizetype i = 0; i < qMin(times.size(), values.size()); ++i) {
          const double magnitude = std::abs(values[i].toDouble());
          if (times[i].toDouble() < 1e-4)
            preFaultPeak = std::max(preFaultPeak, magnitude);
          else
            postFaultPeak = std::max(postFaultPeak, magnitude);
        }
      }
      return result.value(QStringLiteral("sampleCount")).toInt() >= 3 &&
             preFaultPeak >= 100.0 && postFaultPeak < preFaultPeak * 0.5;
    };
    for (const QString &mode : {QStringLiteral("DP"), QStringLiteral("EMT")}) {
      const QVariantMap result =
          adapter.run(mode, QStringLiteral("emt3-canvas"),
                      inProcessNetworkConfiguration, stop);
      if (!hasGroundFaultResponse(result))
        throw std::runtime_error(
            QStringLiteral("The in-process %1 runner did not apply a "
                           "switch-to-ground fault to the connected bus "
                           "voltage.")
                .arg(mode)
                .toStdString());
    }

    const auto runGeneratedEmt = [&adapter, &stop](QVariantMap caseConfig) {
      caseConfig.insert(QStringLiteral("_guiForceGeneratedEmtForVerification"),
                        true);
      return adapter.run(QStringLiteral("EMT"), QStringLiteral("emt3-canvas"),
                         caseConfig, stop);
    };
    const QVariantMap result = runGeneratedEmt(configuration);
    const int samples = result.value(QStringLiteral("sampleCount")).toInt();
    const QVariantList series =
        result.value(QStringLiteral("plotSeries")).toList();
    const auto signalByName = [&](const QString &name) -> QVariantMap {
      for (const QVariant &value : series) {
        const QVariantMap signal = value.toMap();
        if (signal.value(QStringLiteral("name")).toString() == name)
          return signal;
      }
      return {};
    };
    const QVariantMap activePower = signalByName(QStringLiteral("p_load1"));
    const QVariantMap switchState = signalByName(QStringLiteral("state_line2"));
    const QVariantList powerValues =
        activePower.value(QStringLiteral("values")).toList();
    const QVariantList powerTimes =
        activePower.value(QStringLiteral("times")).toList();
    const QVariantList switchValues =
        switchState.value(QStringLiteral("values")).toList();
    const QVariantList switchTimes =
        switchState.value(QStringLiteral("times")).toList();
    bool sawOldPower = false, sawNewPower = false, sawClosed = false,
         sawOpen = false;
    for (qsizetype i = 0; i < qMin(powerValues.size(), powerTimes.size());
         ++i) {
      const double time = powerTimes[i].toDouble();
      const double value = powerValues[i].toDouble();
      if (time < 1e-4 && qAbs(value - 10000.0) < 1.0)
        sawOldPower = true;
      if (time >= 1e-4 && qAbs(value - 30000.0) < 1.0)
        sawNewPower = true;
    }
    for (qsizetype i = 0; i < qMin(switchValues.size(), switchTimes.size());
         ++i) {
      const double time = switchTimes[i].toDouble();
      const double value = switchValues[i].toDouble();
      if (time < 1.5e-4 && value > 0.5)
        sawClosed = true;
      if (time >= 1.5e-4 && value < 0.5)
        sawOpen = true;
    }
    bool sawRxOldPower = false, sawRxNewPower = false;
    for (const QVariant &value : series) {
      const QVariantMap signal = value.toMap();
      if (!signal.value(QStringLiteral("name"))
               .toString()
               .startsWith(QStringLiteral("p_load2_")))
        continue;
      const QVariantList values =
          signal.value(QStringLiteral("values")).toList();
      const QVariantList times = signal.value(QStringLiteral("times")).toList();
      for (qsizetype i = 0; i < qMin(values.size(), times.size()); ++i) {
        const double time = times[i].toDouble();
        const double power = values[i].toDouble();
        if (time < 1e-4 && qAbs(power - 10000.0 / 3.0) < 1.0)
          sawRxOldPower = true;
        if (time >= 1e-4 && qAbs(power - 30000.0 / 3.0) < 1.0)
          sawRxNewPower = true;
      }
    }
    if (samples < 2 || !sawOldPower || !sawNewPower || !sawRxOldPower ||
        !sawRxNewPower || !sawClosed || !sawOpen) {
      qCritical() << "Grounded-branch event smoke did not observe the "
                     "scheduled power and switch changes."
                  << "samples:" << samples << "P samples:" << powerValues.size()
                  << "switch samples:" << switchValues.size()
                  << "RX power events:" << sawRxOldPower << sawRxNewPower;
      return EXIT_FAILURE;
    }
    QVariantMap singleBusConfiguration;
    singleBusConfiguration.insert(QStringLiteral("frequencyHz"), 50.0);
    singleBusConfiguration.insert(QStringLiteral("timeStepSeconds"), 50e-6);
    singleBusConfiguration.insert(QStringLiteral("simulationTimeSeconds"),
                                  2e-4);
    singleBusConfiguration.insert(QStringLiteral("nominalVoltageV"), 400.0);
    singleBusConfiguration.insert(
        QStringLiteral("buses"),
        QVariantList{
            QVariantMap{{QStringLiteral("id"), QStringLiteral("bus1")}}});
    singleBusConfiguration.insert(
        QStringLiteral("emt3Components"),
        QVariantList{
            component(QStringLiteral("source"),
                      QStringLiteral("voltage-source"),
                      {QStringLiteral("bus1")},
                      {{QStringLiteral("voltageV"), 400.0}}),
            component(QStringLiteral("load"), QStringLiteral("pq-load"),
                      {QStringLiteral("bus1")},
                      {{QStringLiteral("activePowerW"), 30000.0},
                       {QStringLiteral("reactivePowerVar"), 15000.0}})});
    const QVariantMap singleBusGenerated =
        DpsimEmt3CaseGenerator::generate(singleBusConfiguration);
    const QStringList singleBusErrors =
        singleBusGenerated.value(QStringLiteral("errors")).toStringList();
    if (!singleBusErrors.isEmpty()) {
      qCritical().noquote() << "Single-bus EMT validation failed:"
                            << singleBusErrors.join(QLatin1Char('\n'));
      return EXIT_FAILURE;
    }
    singleBusConfiguration.insert(
        QStringLiteral("_generatedCppSource"),
        singleBusGenerated.value(QStringLiteral("source")));
    const QVariantMap singleBusResult = runGeneratedEmt(singleBusConfiguration);
    if (singleBusResult.value(QStringLiteral("sampleCount")).toInt() < 2) {
      qCritical() << "Single-bus source/load EMT smoke returned no samples.";
      return EXIT_FAILURE;
    }
    QVariantMap gfmConfiguration = singleBusConfiguration;
    gfmConfiguration.insert(
        QStringLiteral("emt3Components"),
        QVariantList{
            component(QStringLiteral("gfm"), QStringLiteral("ssn-gfm"),
                      {QStringLiteral("bus1")},
                      {{QStringLiteral("ratedApparentPowerVA"), 100000.0},
                       {QStringLiteral("activePowerW"), 30000.0},
                       {QStringLiteral("reactivePowerVar"), 15000.0},
                       {QStringLiteral("voltageV"), 400.0}}),
            component(QStringLiteral("load"), QStringLiteral("pq-load"),
                      {QStringLiteral("bus1")},
                      {{QStringLiteral("activePowerW"), 10000.0},
                       {QStringLiteral("reactivePowerVar"), 3000.0}})});
    const QVariantMap gfmGenerated =
        DpsimEmt3CaseGenerator::generate(gfmConfiguration);
    const QStringList gfmErrors =
        gfmGenerated.value(QStringLiteral("errors")).toStringList();
    if (!gfmErrors.isEmpty()) {
      qCritical().noquote() << "GFM-slack EMT validation failed:"
                            << gfmErrors.join(QLatin1Char('\n'));
      return EXIT_FAILURE;
    }
    const QString gfmSource =
        gfmGenerated.value(QStringLiteral("source")).toString();
    if (!gfmSource.contains(QStringLiteral(
            "generator1PF->modifyPowerFlowBusType(PowerflowBusType::VD)"))) {
      qCritical() << "GFM was not selected as the PF initialization slack.";
      return EXIT_FAILURE;
    }
    gfmConfiguration.insert(QStringLiteral("_generatedCppSource"), gfmSource);
    const QVariantMap gfmResult = runGeneratedEmt(gfmConfiguration);
    if (gfmResult.value(QStringLiteral("sampleCount")).toInt() < 2) {
      qCritical() << "GFM-slack EMT smoke returned no samples.";
      return EXIT_FAILURE;
    }
    QVariantMap generatorEventConfiguration = singleBusConfiguration;
    generatorEventConfiguration.insert(QStringLiteral("simulationTimeSeconds"),
                                       0.01);
    generatorEventConfiguration.insert(
        QStringLiteral("emt3Components"),
        QVariantList{
            component(
                QStringLiteral("machine"),
                QStringLiteral("synchronous-generator-transient-stability"),
                {QStringLiteral("bus1")},
                {{QStringLiteral("ratedApparentPowerVA"), 100000.0},
                 {QStringLiteral("activePowerW"), 30000.0},
                 {QStringLiteral("voltageV"), 400.0},
                 {QStringLiteral("inertiaSeconds"), 3.5},
                 {QStringLiteral("resistancePu"), 0.003},
                 {QStringLiteral("transientReactancePu"), 0.3},
                 {QStringLiteral("dampingPu"), 1.0}}),
            component(QStringLiteral("machine_load"), QStringLiteral("pq-load"),
                      {QStringLiteral("bus1")},
                      {{QStringLiteral("activePowerW"), 30000.0},
                       {QStringLiteral("reactivePowerVar"), 5000.0}})});
    generatorEventConfiguration.insert(
        QStringLiteral("events"),
        QVariantList{QVariantMap{
            {QStringLiteral("type"), QStringLiteral("setpoint")},
            {QStringLiteral("timeSeconds"), 0.005},
            {QStringLiteral("target"), QStringLiteral("machine")},
            {QStringLiteral("parameter"), QStringLiteral("activePowerW")},
            {QStringLiteral("value"), 40000.0}}});
    const QVariantMap generatorEventGenerated =
        DpsimEmt3CaseGenerator::generate(generatorEventConfiguration);
    const QStringList generatorEventErrors =
        generatorEventGenerated.value(QStringLiteral("errors")).toStringList();
    if (!generatorEventErrors.isEmpty()) {
      qCritical().noquote() << "Generator-setpoint EMT validation failed:"
                            << generatorEventErrors.join(QLatin1Char('\n'));
      return EXIT_FAILURE;
    }
    generatorEventConfiguration.insert(
        QStringLiteral("_generatedCppSource"),
        generatorEventGenerated.value(QStringLiteral("source")));
    const QVariantMap generatorEventResult =
        runGeneratedEmt(generatorEventConfiguration);
    bool sawOldMechanicalPower = false;
    bool sawNewMechanicalPower = false;
    for (const QVariant &signalValue :
         generatorEventResult.value(QStringLiteral("plotSeries")).toList()) {
      const QVariantMap signal = signalValue.toMap();
      if (signal.value(QStringLiteral("name")).toString() !=
          QStringLiteral("p_mech_generator1"))
        continue;
      const QVariantList times = signal.value(QStringLiteral("times")).toList();
      const QVariantList values =
          signal.value(QStringLiteral("values")).toList();
      for (qsizetype i = 0; i < qMin(times.size(), values.size()); ++i) {
        const double time = times[i].toDouble();
        const double value = values[i].toDouble();
        if (time < 0.005 && qAbs(value - 30000.0) < 1.0)
          sawOldMechanicalPower = true;
        if (time >= 0.005 && qAbs(value - 40000.0) < 1.0)
          sawNewMechanicalPower = true;
      }
    }
    if (generatorEventResult.value(QStringLiteral("sampleCount")).toInt() < 2 ||
        !sawOldMechanicalPower || !sawNewMechanicalPower) {
      qCritical() << "Generator active-power event did not change the logged "
                     "mechanical-power setpoint."
                  << "samples:"
                  << generatorEventResult.value(QStringLiteral("sampleCount"))
                  << "old/new observed:" << sawOldMechanicalPower
                  << sawNewMechanicalPower;
      return EXIT_FAILURE;
    }
    QVariantMap ratingConfiguration = gfmConfiguration;
    ratingConfiguration.insert(
        QStringLiteral("buses"),
        QVariantList{
            QVariantMap{{QStringLiteral("id"), QStringLiteral("bus1")}},
            QVariantMap{{QStringLiteral("id"), QStringLiteral("bus2")}}});
    ratingConfiguration.insert(
        QStringLiteral("emt3Components"),
        QVariantList{
            component(QStringLiteral("gfm"), QStringLiteral("ssn-gfm"),
                      {QStringLiteral("bus1")},
                      {{QStringLiteral("ratedApparentPowerVA"), 100000.0},
                       {QStringLiteral("activePowerW"), 10000.0},
                       {QStringLiteral("reactivePowerVar"), 3000.0},
                       {QStringLiteral("voltageV"), 400.0}}),
            component(QStringLiteral("feeder"), QStringLiteral("pi-line"),
                      {QStringLiteral("bus1"), QStringLiteral("bus2")},
                      {{QStringLiteral("resistanceOhm"), 0.01},
                       {QStringLiteral("inductanceH"), 1e-4},
                       {QStringLiteral("capacitanceF"), 1e-6}}),
            component(QStringLiteral("large_generator"),
                      QStringLiteral("synchronous-generator-ideal"),
                      {QStringLiteral("bus2")},
                      {{QStringLiteral("ratedApparentPowerVA"), 500000.0},
                       {QStringLiteral("activePowerW"), 20000.0},
                       {QStringLiteral("voltageV"), 400.0}}),
            component(QStringLiteral("load"), QStringLiteral("pq-load"),
                      {QStringLiteral("bus2")},
                      {{QStringLiteral("activePowerW"), 10000.0},
                       {QStringLiteral("reactivePowerVar"), 3000.0}})});
    const QVariantMap ratingGenerated =
        DpsimEmt3CaseGenerator::generate(ratingConfiguration);
    const QStringList ratingErrors =
        ratingGenerated.value(QStringLiteral("errors")).toStringList();
    const QString ratingSource =
        ratingGenerated.value(QStringLiteral("source")).toString();
    if (!ratingErrors.isEmpty() ||
        !ratingSource.contains(
            QStringLiteral("generator2PF->modifyPowerFlowBusType("
                           "PowerflowBusType::VD)")) ||
        !ratingSource.contains(QStringLiteral(
            "generator1PF->modifyPowerFlowBusType(PowerflowBusType::PV)"))) {
      qCritical().noquote() << "The highest-rated voltage-forming component "
                               "was not selected as the PF slack."
                            << ratingErrors.join(QLatin1Char('\n'));
      return EXIT_FAILURE;
    }
    qInfo().noquote()
        << "Grounded resistor PF-init/EMT smoke passed with" << samples
        << "samples and verified load-step and switch events; "
           "single-bus source/load, source-free GFM, and generator "
           "setpoint-event PF-init/EMT passed; "
           "the strongest generator was selected as VD slack.";
    return EXIT_SUCCESS;
  } catch (const std::exception &error) {
    qCritical().noquote() << "Grounded resistor PF-init/EMT smoke failed:"
                          << error.what();
    return EXIT_FAILURE;
  }
}
