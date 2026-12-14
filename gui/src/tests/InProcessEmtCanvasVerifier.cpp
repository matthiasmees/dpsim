// SPDX-License-Identifier: MPL-2.0

#include "InProcessEmtCanvasVerifier.h"

#include "DpsimCanvasInProcessEmtAdapter.h"
#include "DpsimCanvasNetworkAdapter.h"
#include "GuiController.h"
#include "SimulationAdapter.h"

#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QFileInfo>
#include <QTextStream>
#include <QTimer>

#include <atomic>
#include <cmath>
#include <cstdlib>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

namespace InProcessEmtCanvasVerifier {
int run(const QStringList &arguments) {
  if (arguments.contains(QStringLiteral("--verify-inprocess-emt-canvas"))) {
    const auto runCase = [](const QString &sourceKind, const QString &loadKind,
                            bool withLoadStep,
                            const QVariantMap &loggingOptions = {},
                            const QString &mode = QStringLiteral("EMT")) {
      QVariantMap sourceParameters{{QStringLiteral("voltageV"), 400.0}};
      if (sourceKind == QStringLiteral("voltage-source-norton"))
        sourceParameters.insert(QStringLiteral("resistanceOhm"), 0.2);
      const QVariantMap source{
          {QStringLiteral("id"), QStringLiteral("source_1")},
          {QStringLiteral("kind"), sourceKind},
          {QStringLiteral("connections"), QVariantList{QStringLiteral("bus1")}},
          {QStringLiteral("parameters"), sourceParameters}};
      const QVariantMap line{
          {QStringLiteral("id"), QStringLiteral("pi_line_1")},
          {QStringLiteral("kind"), QStringLiteral("pi-line")},
          {QStringLiteral("connections"),
           QVariantList{QStringLiteral("bus1"), QStringLiteral("bus2")}},
          {QStringLiteral("parameters"),
           QVariantMap{{QStringLiteral("resistanceOhm"), 0.2},
                       {QStringLiteral("inductanceH"), 0.002},
                       {QStringLiteral("capacitanceF"), 10e-6}}}};
      const QVariantMap load{
          {QStringLiteral("id"), QStringLiteral("load_1")},
          {QStringLiteral("kind"), loadKind},
          {QStringLiteral("connections"), QVariantList{QStringLiteral("bus2")}},
          {QStringLiteral("parameters"),
           QVariantMap{{QStringLiteral("activePowerW"), 25e3},
                       {QStringLiteral("reactivePowerVar"), 5e3}}}};
      QVariantMap config{
          {QStringLiteral("buses"),
           QVariantList{
               QVariantMap{{QStringLiteral("id"), QStringLiteral("bus1")},
                           {QStringLiteral("name"), QStringLiteral("Bus 1")},
                           {QStringLiteral("nominalVoltageV"), 400.0}},
               QVariantMap{{QStringLiteral("id"), QStringLiteral("bus2")},
                           {QStringLiteral("name"), QStringLiteral("Bus 2")},
                           {QStringLiteral("nominalVoltageV"), 400.0}}}},
          {QStringLiteral("emt3Components"), QVariantList{source, line, load}},
          {QStringLiteral("frequencyHz"), 50.0},
          {QStringLiteral("timeStepSeconds"), 50e-6},
          {QStringLiteral("simulationTimeSeconds"), 0.02},
          {QStringLiteral("nominalVoltageV"), 400.0}};
      if (!loggingOptions.isEmpty())
        config.insert(QStringLiteral("guiLoggingOptions"), loggingOptions);
      if (withLoadStep)
        config.insert(
            QStringLiteral("events"),
            QVariantList{QVariantMap{
                {QStringLiteral("type"), QStringLiteral("load-step")},
                {QStringLiteral("target"), QStringLiteral("load_1")},
                {QStringLiteral("parameter"), QStringLiteral("activePowerW")},
                {QStringLiteral("timeSeconds"), 0.01},
                {QStringLiteral("value"), 50e3}}});
      if (mode == QStringLiteral("PF") || mode == QStringLiteral("DP"))
        config.insert(
            QStringLiteral("_canvasNetworkConfiguration"),
            DpsimCanvasNetworkAdapter::toNetworkConfiguration(config));
      return DpsimSimulationAdapter{}.run(
          mode, QStringLiteral("emt3-canvas"), config,
          std::make_shared<std::atomic_bool>(false));
    };
    try {
      const QVariantMap networkSourceResult =
          runCase(QStringLiteral("network-injection"),
                  QStringLiteral("pq-load"), false);
      const QVariantMap pqStepResult = runCase(
          QStringLiteral("network-injection"), QStringLiteral("pq-load"), true);
      const QVariantMap rxStepResult = runCase(
          QStringLiteral("network-injection"), QStringLiteral("rx-load"), true);
      const QVariantMap noOptionalLoggingResult = runCase(
          QStringLiteral("network-injection"), QStringLiteral("pq-load"), false,
          {{QStringLiteral("busVoltages"), false},
           {QStringLiteral("componentCurrents"), false},
           {QStringLiteral("power"), false},
           {QStringLiteral("deviceState"), false},
           {QStringLiteral("controllerStates"), false},
           {QStringLiteral("voltageRms"), false},
           {QStringLiteral("voltagePhases"), false},
           {QStringLiteral("currentRms"), false},
           {QStringLiteral("currentPhases"), false}});
      const QVariantMap powerLoggingResult = runCase(
          QStringLiteral("network-injection"), QStringLiteral("pq-load"),
          false,
          {{QStringLiteral("busVoltages"), false},
           {QStringLiteral("componentCurrents"), false},
           {QStringLiteral("power"), true},
           {QStringLiteral("powerSetpoints"), true},
           {QStringLiteral("powerMeasurements"), true},
           {QStringLiteral("deviceState"), false},
           {QStringLiteral("controllerStates"), false},
           {QStringLiteral("voltageRms"), false},
           {QStringLiteral("voltagePhases"), false},
           {QStringLiteral("currentRms"), false},
           {QStringLiteral("currentPhases"), false}});
      const QVariantMap rmsOnlyResult = runCase(
          QStringLiteral("network-injection"), QStringLiteral("pq-load"), false,
          {{QStringLiteral("busVoltages"), true},
           {QStringLiteral("componentCurrents"), true},
           {QStringLiteral("power"), false},
           {QStringLiteral("deviceState"), false},
           {QStringLiteral("controllerStates"), false},
           {QStringLiteral("voltageRms"), true},
           {QStringLiteral("voltagePhases"), false},
           {QStringLiteral("currentRms"), true},
           {QStringLiteral("currentPhases"), false}});
      const QVariantMap phaseOnlyResult = runCase(
          QStringLiteral("network-injection"), QStringLiteral("pq-load"), false,
          {{QStringLiteral("busVoltages"), true},
           {QStringLiteral("componentCurrents"), true},
           {QStringLiteral("power"), false},
           {QStringLiteral("deviceState"), false},
           {QStringLiteral("controllerStates"), false},
           {QStringLiteral("voltageRms"), false},
           {QStringLiteral("voltagePhases"), true},
           {QStringLiteral("currentRms"), false},
           {QStringLiteral("currentPhases"), true}});
      const QVariantMap dpPhasesOnResult = runCase(
          QStringLiteral("network-injection"), QStringLiteral("pq-load"), false,
          {{QStringLiteral("busVoltages"), true},
           {QStringLiteral("componentCurrents"), true},
           {QStringLiteral("power"), false},
           {QStringLiteral("deviceState"), false},
           {QStringLiteral("controllerStates"), false},
           {QStringLiteral("voltageRms"), false},
           {QStringLiteral("voltagePhases"), true},
           {QStringLiteral("currentRms"), false},
           {QStringLiteral("currentPhases"), true}},
          QStringLiteral("DP"));
      const QVariantMap dpPhasesOffResult = runCase(
          QStringLiteral("network-injection"), QStringLiteral("pq-load"), false,
          {{QStringLiteral("busVoltages"), true},
           {QStringLiteral("componentCurrents"), true},
           {QStringLiteral("power"), false},
           {QStringLiteral("deviceState"), false},
           {QStringLiteral("controllerStates"), false},
           {QStringLiteral("voltageRms"), false},
           {QStringLiteral("voltagePhases"), false},
           {QStringLiteral("currentRms"), false},
           {QStringLiteral("currentPhases"), false}},
          QStringLiteral("DP"));
      const auto samples = [](const QVariantMap &result) {
        return result.value(QStringLiteral("sampleCount")).toInt();
      };
      const auto hasLoggedSamples = [](const QVariantMap &result) {
        const QVariantList series =
            result.value(QStringLiteral("plotSeries")).toList();
        return std::any_of(
            series.cbegin(), series.cend(), [](const QVariant &value) {
              const QVariantMap entry = value.toMap();
              return entry.value(QStringLiteral("times")).toList().size() >
                         10 &&
                     entry.value(QStringLiteral("values")).toList().size() > 10;
            });
      };
      const auto hasPowerFlowInitialization = [](const QVariantMap &result) {
        const QVariantMap pf =
            result.value(QStringLiteral("powerFlowInitialization")).toMap();
        const QVariantList labels = pf.value(QStringLiteral("labels")).toList();
        const QVariantList voltage =
            pf.value(QStringLiteral("voltagePu")).toList();
        const QVariantList active =
            pf.value(QStringLiteral("activePowerMw")).toList();
        const QVariantList reactive =
            pf.value(QStringLiteral("reactivePowerMvar")).toList();
        return pf.value(QStringLiteral("converged")).toBool() &&
               labels.size() == 2 && voltage.size() == labels.size() &&
               active.size() == labels.size() &&
               reactive.size() == labels.size() &&
               std::all_of(voltage.cbegin(), voltage.cend(),
                           [](const QVariant &value) {
                             return std::isfinite(value.toDouble());
                           }) &&
               std::all_of(active.cbegin(), active.cend(),
                           [](const QVariant &value) {
                             return std::isfinite(value.toDouble());
                           }) &&
               std::all_of(reactive.cbegin(), reactive.cend(),
                           [](const QVariant &value) {
                             return std::isfinite(value.toDouble());
                           });
      };
      for (const QVariantMap *result :
           {&networkSourceResult, &pqStepResult, &rxStepResult})
        if (samples(*result) < 300 || !hasLoggedSamples(*result) ||
            !hasPowerFlowInitialization(*result))
          throw std::runtime_error(
              "An installed-runner EMT case did not produce time-series data "
              "and finite PF initialization P/Q/V values.");

      bool measuredActivePower = false;
      bool measuredReactivePower = false;
      bool activePowerSetpoint = false;
      bool reactivePowerSetpoint = false;
      for (const QVariant &entry :
           powerLoggingResult.value(QStringLiteral("plotSeries")).toList()) {
        const QString name =
            entry.toMap().value(QStringLiteral("name")).toString();
        measuredActivePower =
            measuredActivePower ||
            name.startsWith(QStringLiteral("Measured active power · "));
        measuredReactivePower =
            measuredReactivePower ||
            name.startsWith(QStringLiteral("Measured reactive power · "));
        activePowerSetpoint =
            activePowerSetpoint ||
            (name.startsWith(QStringLiteral("Active power · ")) &&
             name.contains(QStringLiteral("setpoint")));
        reactivePowerSetpoint =
            reactivePowerSetpoint ||
            (name.startsWith(QStringLiteral("Reactive power · ")) &&
             name.contains(QStringLiteral("setpoint")));
      }
      if (!measuredActivePower || !measuredReactivePower ||
          !activePowerSetpoint || !reactivePowerSetpoint)
        throw std::runtime_error(
            "The self-created EMT canvas did not log active/reactive power "
            "measurements and setpoints.");

      const QVariantList reducedLoggingSeries =
          noOptionalLoggingResult.value(QStringLiteral("plotSeries")).toList();
      QStringList reducedLoggingNames;
      for (const QVariant &entry : reducedLoggingSeries)
        reducedLoggingNames.push_back(
            entry.toMap().value(QStringLiteral("name")).toString());
      bool unexpectedDisabledSignal = false;
      for (const QString &name : reducedLoggingNames)
        unexpectedDisabledSignal =
            unexpectedDisabledSignal ||
            name.startsWith(QStringLiteral("Voltage at ")) ||
            name.startsWith(QStringLiteral("Current in ")) ||
            name.startsWith(QStringLiteral("Current through "));
      if (unexpectedDisabledSignal)
        throw std::runtime_error(
            "Disabling bus-voltage and component-current logging still "
            "exposed those signals: " +
            reducedLoggingNames.join(QStringLiteral(", ")).toStdString());
      if (!reducedLoggingSeries.isEmpty() ||
          !noOptionalLoggingResult.value(QStringLiteral("voltage"))
               .toList()
               .isEmpty() ||
          !noOptionalLoggingResult.value(QStringLiteral("current"))
               .toList()
               .isEmpty() ||
          !noOptionalLoggingResult.value(QStringLiteral("activePower"))
               .toList()
               .isEmpty() ||
          !noOptionalLoggingResult.value(QStringLiteral("frequency"))
               .toList()
               .isEmpty())
        throw std::runtime_error("Disabling every logging option still "
                                 "produced optional signal data.");
      QTextStream(stdout) << "Disabled EMT voltage/current logging removes "
                             "those signals: passed\n";
      const auto countNamed = [](const QVariantMap &result,
                                 const QString &prefix) {
        const QVariantList series =
            result.value(QStringLiteral("plotSeries")).toList();
        return std::count_if(series.cbegin(), series.cend(),
                             [&prefix](const QVariant &entry) {
                               return entry.toMap()
                                   .value(QStringLiteral("name"))
                                   .toString()
                                   .startsWith(prefix);
                             });
      };
      const auto containsPhase = [](const QVariantMap &result) {
        const QVariantList series =
            result.value(QStringLiteral("plotSeries")).toList();
        return std::any_of(
            series.cbegin(), series.cend(), [](const QVariant &entry) {
              const QString name =
                  entry.toMap().value(QStringLiteral("name")).toString();
              return !name.startsWith(QStringLiteral("Voltage RMS ")) &&
                     !name.startsWith(QStringLiteral("Current RMS ")) &&
                     name.contains(QStringLiteral(" · phase "));
            });
      };
      const auto containsAllPhasesForPrefix =
          [](const QVariantMap &result, const QString &prefix) {
            const QVariantList series =
                result.value(QStringLiteral("plotSeries")).toList();
            for (const QString &phase : {QStringLiteral("A"),
                                          QStringLiteral("B"),
                                          QStringLiteral("C")}) {
              const QString suffix =
                  QStringLiteral(" · phase %1").arg(phase);
              const bool found = std::any_of(
                  series.cbegin(), series.cend(),
                  [&prefix, &suffix](const QVariant &entry) {
                    const QString name =
                        entry.toMap().value(QStringLiteral("name")).toString();
                    return name.startsWith(prefix) && name.endsWith(suffix);
                  });
              if (!found)
                return false;
            }
            return true;
          };
      const auto seriesNames = [](const QVariantMap &result) {
        QStringList names;
        for (const QVariant &entry :
             result.value(QStringLiteral("plotSeries")).toList())
          names.push_back(
              entry.toMap().value(QStringLiteral("name")).toString());
        return names;
      };
      if (countNamed(rmsOnlyResult, QStringLiteral("Voltage RMS ")) == 0 ||
          countNamed(rmsOnlyResult, QStringLiteral("Current RMS ")) == 0 ||
          containsPhase(rmsOnlyResult) ||
          countNamed(phaseOnlyResult, QStringLiteral("Voltage RMS ")) != 0 ||
          countNamed(phaseOnlyResult, QStringLiteral("Current RMS ")) != 0 ||
          !containsPhase(phaseOnlyResult) ||
          !containsAllPhasesForPrefix(phaseOnlyResult,
                                      QStringLiteral("Voltage at Bus ")) ||
          !containsAllPhasesForPrefix(phaseOnlyResult,
                                      QStringLiteral("Voltage at Load ")) ||
          !containsAllPhasesForPrefix(phaseOnlyResult,
                                      QStringLiteral("Current in Load ")) ||
          !containsAllPhasesForPrefix(phaseOnlyResult,
                                      QStringLiteral("Current in Line ")))
        throw std::runtime_error(
            QStringLiteral(
                "EMT RMS-only and phase-only logging settings were not honored "
                "(RMS: %1; phases: %2).")
                .arg(seriesNames(rmsOnlyResult).join(QStringLiteral(", ")),
                     seriesNames(phaseOnlyResult).join(QStringLiteral(", ")))
                .toStdString());
      if (!containsPhase(dpPhasesOnResult) || containsPhase(dpPhasesOffResult))
        throw std::runtime_error(
            QStringLiteral(
                "DP complex phase logging settings were not honored (on: %1; "
                "off: %2).")
                .arg(seriesNames(dpPhasesOnResult).join(QStringLiteral(", ")),
                     seriesNames(dpPhasesOffResult).join(QStringLiteral(", ")))
                .toStdString());
      QTextStream(stdout)
          << "EMT all-off, RMS-only, phase-only and DP complex-phase logging "
             "combinations: passed\n";

      const auto changedPower = [](const QVariantMap &result) {
        const QVariantList power =
            result.value(QStringLiteral("activePower")).toList();
        if (power.size() < 100)
          return false;
        const qsizetype split = power.size() / 2;
        double before = 0.0, after = 0.0;
        for (qsizetype i = 0; i < split; ++i)
          before += power[i].toDouble();
        for (qsizetype i = split; i < power.size(); ++i)
          after += power[i].toDouble();
        before /= split;
        after /= power.size() - split;
        QTextStream(stdout) << "load active-power window: " << before << " -> "
                            << after << " MW\n";
        return std::isfinite(before) && std::isfinite(after) &&
               std::abs(after - before) > 0.01;
      };
      if (!changedPower(pqStepResult) || !changedPower(rxStepResult))
        throw std::runtime_error(
            "An EMT load-step event did not change the logged load power for "
            "both PQ and RX load models.");

      const QString buildTreeGuiExecutable =
          QDir(QStringLiteral(DPSIM_GUI_BUILD_DIR))
              .filePath(QStringLiteral("gui/dpsim-gui"));
      const bool runningFromBuildTree =
          QFileInfo(QCoreApplication::applicationFilePath())
              .canonicalFilePath() ==
          QFileInfo(buildTreeGuiExecutable).canonicalFilePath();
      if (runningFromBuildTree) {
        GuiController generatedController;
        generatedController.createStarterModel();
        generatedController.setConfigurationValue(
            QStringLiteral("simulationTimeSeconds"), 0.002);
        std::vector<double> generatedProgressUpdates;
        generatedController.setConfigurationValue(
            QStringLiteral("_guiForceGeneratedEmtForVerification"), true);
        QObject::connect(&generatedController, &GuiController::progressChanged,
                         [&generatedController, &generatedProgressUpdates]() {
                           if (generatedController.running() &&
                               !generatedController.progressIndeterminate())
                             generatedProgressUpdates.push_back(
                                 generatedController.progress());
                         });
        QEventLoop generatedLoop;
        QObject::connect(&generatedController, &GuiController::runningChanged,
                         &generatedLoop,
                         [&generatedController, &generatedLoop]() {
                           if (!generatedController.running())
                             generatedLoop.quit();
                         });
        QTimer::singleShot(120000, &generatedLoop, &QEventLoop::quit);
        generatedController.runSimulation();
        if (generatedController.running())
          generatedLoop.exec();
        const QVariantMap generatedProgressResult =
            generatedController.results();
        const QStringList generatedActivity = generatedController.logs();
        if (generatedProgressUpdates.size() < 2 ||
            generatedProgressUpdates.back() < 0.999 ||
            generatedController.progressIndeterminate() ||
            generatedController.running() ||
            !generatedController.errorTitle().isEmpty() ||
            generatedProgressResult.value(QStringLiteral("sampleCount"))
                    .toInt() < 2 ||
            !generatedProgressResult.value(QStringLiteral("externalLog"))
                 .toString()
                 .contains(QStringLiteral("DPsimGUI_PROGRESS=100")) ||
            std::any_of(generatedActivity.cbegin(), generatedActivity.cend(),
                        [](const QString &line) {
                          return line.startsWith(
                              QStringLiteral("DPsimGUI_PROGRESS="));
                        }))
          throw std::runtime_error(
              "The generated EMT executable did not report percentage "
              "progress through the GUI without polluting Activity.");
      }

      QVariantMap unsupportedConfig;
      unsupportedConfig.insert(
          QStringLiteral("buses"),
          QVariantList{
              QVariantMap{{QStringLiteral("id"), QStringLiteral("b1")}},
              QVariantMap{{QStringLiteral("id"), QStringLiteral("b2")}}});
      unsupportedConfig.insert(
          QStringLiteral("emt3Components"),
          QVariantList{QVariantMap{
              {QStringLiteral("id"), QStringLiteral("unsupported_gfl")},
              {QStringLiteral("kind"), QStringLiteral("gfl")}}});
      const QStringList unsupportedErrors =
          DpsimCanvasInProcessEmtAdapter::toNetworkConfiguration(
              unsupportedConfig)
              .value(QStringLiteral("errors"))
              .toStringList();
      if (unsupportedErrors.join(QLatin1Char('\n'))
                  .contains(QStringLiteral("approximation"),
                            Qt::CaseInsensitive) == false ||
          !unsupportedErrors.join(QLatin1Char('\n'))
               .contains(QStringLiteral("unsupported_gfl")))
        throw std::runtime_error(
            "Unsupported EMT models must identify the component and state that "
            "no approximation was substituted.");
      const QString applicationDirectory =
          QDir::cleanPath(QCoreApplication::applicationDirPath());
      const QString buildGuiDirectory =
          QDir::cleanPath(QDir(QStringLiteral(DPSIM_GUI_BUILD_DIR))
                              .filePath(QStringLiteral("gui")));
      if (applicationDirectory != buildGuiDirectory) {
        QVariantMap runnableUnsupportedConfig = unsupportedConfig;
        runnableUnsupportedConfig.insert(QStringLiteral("nominalVoltageV"),
                                         400.0);
        const QVariantMap installedSource{
            {QStringLiteral("id"), QStringLiteral("source_1")},
            {QStringLiteral("kind"), QStringLiteral("network-injection")},
            {QStringLiteral("connections"), QVariantList{QStringLiteral("b1")}},
            {QStringLiteral("parameters"),
             QVariantMap{{QStringLiteral("voltageV"), 400.0}}}};
        const QVariantMap installedLine{
            {QStringLiteral("id"), QStringLiteral("pi_line_1")},
            {QStringLiteral("kind"), QStringLiteral("pi-line")},
            {QStringLiteral("connections"),
             QVariantList{QStringLiteral("b1"), QStringLiteral("b2")}},
            {QStringLiteral("parameters"), QVariantMap{}}};
        const QVariantMap installedUnsupported{
            {QStringLiteral("id"), QStringLiteral("unsupported_gfl")},
            {QStringLiteral("kind"), QStringLiteral("gfl")},
            {QStringLiteral("connections"),
             QVariantList{QStringLiteral("b2")}}};
        runnableUnsupportedConfig.insert(
            QStringLiteral("emt3Components"),
            QVariantList{installedSource, installedLine, installedUnsupported});
        bool rejectedByInstalledAdapter = false;
        QString installedAdapterError;
        try {
          DpsimSimulationAdapter{}.run(
              QStringLiteral("EMT"), QStringLiteral("emt3-canvas"),
              runnableUnsupportedConfig,
              std::make_shared<std::atomic_bool>(false));
        } catch (const std::invalid_argument &error) {
          installedAdapterError = QString::fromUtf8(error.what());
          rejectedByInstalledAdapter =
              installedAdapterError.contains(
                  QStringLiteral("unsupported_gfl")) &&
              installedAdapterError.contains(QStringLiteral("SSN")) &&
              (installedAdapterError.contains(QStringLiteral("fallback")) ||
               installedAdapterError.contains(QStringLiteral("approximation")));
        }
        if (!rejectedByInstalledAdapter)
          throw std::runtime_error(
              ("The installed adapter did not report the unsupported model "
               "without substituting another component: " +
               installedAdapterError.toStdString())
                  .c_str());
      }
      QTextStream(stdout)
          << "Installed EMT canvas runner: SSN network source, SSN impedance "
             "load P/Q events, plotted samples, "
          << (runningFromBuildTree ? "generated-run progress, " : "")
          << "explicit unsupported-model diagnostics passed\n";
      return EXIT_SUCCESS;
    } catch (const std::exception &error) {
      QTextStream(stderr) << "Installed EMT canvas verification failed: "
                          << error.what() << '\n';
      return EXIT_FAILURE;
    }
  }
  return EXIT_FAILURE;
}
} // namespace InProcessEmtCanvasVerifier
