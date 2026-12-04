// SPDX-License-Identifier: MPL-2.0

#include "GuiController.h"

#include "GuiModelIdentifiers.h"
#include "GuiSimulationPreflight.h"
#include "NetworkLibraryStore.h"
#include "SimulationErrorDetails.h"

#include <QFutureWatcher>
#include <QSet>
#include <QTimer>
#include <QUuid>
#include <QtConcurrent/QtConcurrentRun>

#include <exception>
#include <memory>

void GuiController::runSimulation() {
  if (m_resultsExportInProgress) {
    appendLog(
        QStringLiteral("Wait for the current results CSV export to finish."));
    return;
  }
  if (m_running || m_previewing)
    return;
  // Remove the previous run from the result dock immediately. The new results
  // are published together when the current run completes, so old curves are
  // never mistaken for this run while it is computing.
  invalidateResults();
  const GuiSimulationPreflight::Result preflight =
      GuiSimulationPreflight::prepare(m_mode, m_templateId, m_configuration,
                                      m_loggingOptions);
  QVariantMap configuration = preflight.configuration;
  const QVariantMap validation = preflight.validation;
  const QStringList validationErrors = preflight.errors;
  for (const QString &warning : preflight.warnings)
    appendLog(QStringLiteral("Warning: %1").arg(warning));

  const QStringList errorComponentIds =
      validation.value(QStringLiteral("errorComponentIds")).toStringList();
  if (m_validationComponentIds != errorComponentIds) {
    m_validationComponentIds = errorComponentIds;
    emit validationChanged();
  }
  const auto highlightComponentsForErrors =
      [this, &configuration](const QStringList &issues) {
        QSet<QString> componentIds(m_validationComponentIds.cbegin(),
                                   m_validationComponentIds.cend());
        const QStringList modelIds =
            GuiModelIdentifiers::fromConfiguration(configuration);
        for (const QString &id : modelIds)
          for (const QString &issue : issues)
            if (issue.contains(id, Qt::CaseInsensitive)) {
              componentIds.insert(id);
              break;
            }
        QStringList updatedIds = componentIds.values();
        updatedIds.sort(Qt::CaseInsensitive);
        if (m_validationComponentIds != updatedIds) {
          m_validationComponentIds = updatedIds;
          emit validationChanged();
        }
      };

  switch (preflight.failureKind) {
  case GuiSimulationPreflight::FailureKind::NetworkValidation: {
    m_status = QStringLiteral("Model needs correction before simulation");
    NetworkLibraryStore::rememberValidation(m_projectPath, m_templateId, m_mode,
                                            QStringLiteral("Failed"));
    emit statusChanged();
    const double timeStep =
        configuration.value(QStringLiteral("timeStepSeconds"), 0.0).toDouble();
    const double duration =
        configuration.value(QStringLiteral("simulationTimeSeconds"), 0.0)
            .toDouble();
    reportError(
        QStringLiteral("Check the model before running"),
        QStringLiteral("Pre-run checks found %1 issue(s).\n\n%2\n\nModel: "
                       "%3\nMode: %4\nTimestep: %5 s\nRuntime: %6 s")
            .arg(validationErrors.size())
            .arg(validationErrors.join(QLatin1Char('\n')))
            .arg(m_templateId, m_mode)
            .arg(timeStep)
            .arg(duration),
        QStringLiteral("Correct the listed issue and run the simulation "
                       "again. Component IDs are included when an issue can "
                       "be tied to a component."));
    return;
  }
  case GuiSimulationPreflight::FailureKind::CanvasEmtTranslation:
    highlightComponentsForErrors(validationErrors);
    m_status = QStringLiteral("Canvas case needs correction");
    NetworkLibraryStore::rememberValidation(m_projectPath, m_templateId, m_mode,
                                            QStringLiteral("Failed"));
    emit statusChanged();
    reportError(
        QStringLiteral("The model needs a correction"),
        validationErrors.join(QLatin1Char('\n')),
        QStringLiteral("Check the highlighted component connections and "
                       "parameters, then run again."));
    return;
  case GuiSimulationPreflight::FailureKind::CanvasNetworkTranslation:
    highlightComponentsForErrors(validationErrors);
    reportError(
        QStringLiteral("This model needs PF/DP compatible blocks"),
        validationErrors.join(QLatin1Char('\n')),
        QStringLiteral(
            "Use one slack source, supported PiLine/RX/half-decoupling "
            "branches and transformers, PV ideal synchronous generators, "
            "R/L passives, grounded capacitors and shunts, switches, P/Q "
            "loads, current sources, or supported P/Q inverter blocks. "
            "Bus-to-bus resistors are supported."));
    return;
  case GuiSimulationPreflight::FailureKind::BenchmarkNetworkTranslation:
    highlightComponentsForErrors(validationErrors);
    reportError(
        QStringLiteral("Benchmark components need correction"),
        validationErrors.join(QLatin1Char('\n')),
        QStringLiteral("Connect each added component to compatible "
                       "buses and check its parameters, then run again."));
    return;
  case GuiSimulationPreflight::FailureKind::None:
    break;
  }

  if (preflight.benchmarkNetworkTranslated)
    appendLog(QStringLiteral(
                  "Included %1 added library component(s) in the benchmark run "
                  "using supported network equivalents.")
                  .arg(preflight.benchmarkComponentCount));
  m_running = true;
  m_activeRunId = QUuid::createUuid().toString(QUuid::WithoutBraces);
  const QString runId = m_activeRunId;
  const quint64 runSequence = ++m_runSequence;
  m_progress = 0.0;
  m_progressIndeterminate =
      m_mode == QStringLiteral("PF") || m_templateId.startsWith("cpp-");
  m_status = QStringLiteral("Running %1 simulation…").arg(m_mode);
  emit runningChanged();
  emit progressChanged();
  emit statusChanged();
  appendLog(QStringLiteral("Starting run %1 (%2) with template %3.")
                .arg(runSequence)
                .arg(m_mode, m_templateId));
  const QString mode = m_mode;
  const QString templateId = m_templateId;
  const quint64 caseRevision = m_caseRevision;
  configuration.insert(QStringLiteral("_guiTopologyLayout"),
                       m_topologyLayoutName);
  m_stopRequested = std::make_shared<std::atomic_bool>(false);
  const auto stopRequested = m_stopRequested;
  const auto pendingProgress = std::make_shared<std::atomic<double>>(0.0);
  auto *watcher = new QFutureWatcher<QVariantMap>(this);
  // Sample worker progress at UI cadence. Workers never call into the
  // controller, and slow rendering cannot accumulate progress notifications.
  auto *progressTimer = new QTimer(watcher);
  progressTimer->setInterval(33);
  connect(progressTimer, &QTimer::timeout, this, [this, pendingProgress]() {
    setProgress(pendingProgress->load(std::memory_order_relaxed));
  });
  if (!m_progressIndeterminate)
    progressTimer->start();
  connect(
      watcher, &QFutureWatcher<QVariantMap>::finished, this,
      [this, watcher, mode, templateId, caseRevision, runId, runSequence,
       configuration, progressTimer, pendingProgress]() {
        progressTimer->stop();
        try {
          const QVariantMap completedResults = watcher->result();
          if (completedResults.contains(QStringLiteral("_adapterException")))
            throw std::runtime_error(
                completedResults.value(QStringLiteral("_adapterException"))
                    .toString()
                    .toStdString());
          if (caseRevision != m_caseRevision || runId != m_activeRunId ||
              mode != m_mode || templateId != m_templateId) {
            m_status = QStringLiteral("Case changed · run to refresh results");
            appendLog(QStringLiteral(
                "Discarded results for an earlier case configuration."));
            m_running = false;
            emit runningChanged();
            emit statusChanged();
            watcher->deleteLater();
            return;
          }
          m_results = completedResults;
          m_results.insert(QStringLiteral("runId"), runId);
          m_results.insert(QStringLiteral("runSequence"), runSequence);
          const QVariantMap renderedTopology =
              m_results.value(QStringLiteral("topology")).toMap();
          if (!renderedTopology.value(QStringLiteral("buses"))
                   .toList()
                   .isEmpty() &&
              m_configuration.value(QStringLiteral("genericTopology"))
                  .toMap()
                  .value(QStringLiteral("buses"))
                  .toList()
                  .isEmpty())
            m_configuration.insert(QStringLiteral("genericTopology"),
                                   renderedTopology);
          const int samples =
              m_results.value(QStringLiteral("sampleCount")).toInt();
          const bool stopped =
              m_results.value(QStringLiteral("cancelled")).toBool();
          if (!stopped) {
            const bool validationSucceeded =
                mode == QStringLiteral("PF")
                    ? m_results.value(QStringLiteral("converged"), true)
                              .toBool() &&
                          !m_results.value(QStringLiteral("voltagePu"))
                               .toList()
                               .isEmpty()
                    : samples > 0;
            NetworkLibraryStore::rememberValidation(
                m_projectPath, m_templateId, mode,
                validationSucceeded ? QStringLiteral("Validated")
                                    : QStringLiteral("Failed"));
          } else {
            NetworkLibraryStore::rememberValidation(
                m_projectPath, m_templateId, mode, QStringLiteral("Stopped"));
          }
          if (!m_progressIndeterminate)
            setProgress(stopped
                            ? pendingProgress->load(std::memory_order_relaxed)
                            : 1.0);
          if (m_results.value(QStringLiteral("executionKind")).toString() ==
              QStringLiteral("generated-emt3")) {
            const QString output =
                m_results.value(QStringLiteral("externalLog")).toString();
            const QStringList lines =
                output.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
            const qsizetype firstLine = qMax<qsizetype>(0, lines.size() - 30);
            for (qsizetype i = firstLine; i < lines.size(); ++i) {
              const QString line = lines[i].trimmed();
              if (!line.startsWith(QStringLiteral("DPsimGUI_PROGRESS=")))
                appendLog(line);
            }
            m_status =
                stopped
                    ? QStringLiteral(
                          "Generated EMT case stopped · %1 samples retained")
                          .arg(samples)
                    : QStringLiteral(
                          "Generated EMT case completed · %1 plotted samples")
                          .arg(samples);
            appendLog(QStringLiteral("Built and ran the generated three-phase "
                                     "EMT C++ case; parsed %1 signals.")
                          .arg(m_results.value(QStringLiteral("plotSeries"))
                                   .toList()
                                   .size()));
            m_running = false;
            emit runningChanged();
            emit resultsChanged();
            emit statusChanged();
            watcher->deleteLater();
            return;
          }
          if (m_results.value(QStringLiteral("executionKind")).toString() ==
              QStringLiteral("standalone-cxx")) {
            const QString output =
                m_results.value(QStringLiteral("externalLog")).toString();
            const QStringList lines =
                output.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
            const qsizetype firstLine = qMax<qsizetype>(0, lines.size() - 40);
            for (qsizetype i = firstLine; i < lines.size(); ++i)
              appendLog(lines[i].trimmed());
            const int genericSamples =
                m_results.value(QStringLiteral("sampleCount")).toInt();
            m_status =
                stopped
                    ? QStringLiteral(
                          "C++ example stopped · %1 samples retained")
                          .arg(genericSamples)
                    : (genericSamples > 0
                           ? QStringLiteral(
                                 "C++ example completed · %1 plotted samples")
                                 .arg(genericSamples)
                           : QStringLiteral("C++ example completed as authored "
                                            "· no time-series CSV found"));
            if (output.isEmpty())
              appendLog(QStringLiteral(
                  "The C++ example produced no console output."));
            appendLog(
                stopped ? QStringLiteral("Stopped the standalone C++ example.")
                        : QStringLiteral("Parsed %1 plotted signals from the "
                                         "example's time-series CSV files.")
                              .arg(m_results.value(QStringLiteral("plotSeries"))
                                       .toList()
                                       .size()));
            m_running = false;
            emit runningChanged();
            emit resultsChanged();
            emit statusChanged();
            watcher->deleteLater();
            return;
          }
          const bool powerFlowConverged =
              !m_results.contains(QStringLiteral("converged")) ||
              m_results.value(QStringLiteral("converged")).toBool();
          m_status =
              stopped
                  ? QStringLiteral("Simulation stopped · %1 samples retained")
                        .arg(samples)
                  : (mode == QStringLiteral("PF")
                         ? (powerFlowConverged
                                ? QStringLiteral(
                                      "Power flow converged · results plotted")
                                : QStringLiteral(
                                      "Power flow did not converge · "
                                      "last iterate plotted"))
                         : QStringLiteral(
                               "%1 run complete · %2 plotted samples")
                               .arg(mode)
                               .arg(samples));
          if (mode == QStringLiteral("PF") && !powerFlowConverged)
            appendLog(QStringLiteral(
                "Warning: the power-flow solver did not converge; plots show "
                "its last iterate. Check reference selection, voltage bases, "
                "transformer data, and load/generator setpoints."));
          appendLog(
              stopped
                  ? QStringLiteral(
                        "Run stopped; %1 partial result samples are ready.")
                        .arg(samples)
                  : QStringLiteral(
                        "%1 run complete; %2 result samples are ready.")
                        .arg(mode)
                        .arg(mode == QStringLiteral("PF")
                                 ? m_results.value(QStringLiteral("voltagePu"))
                                       .toList()
                                       .size()
                                 : samples));
          emit resultsChanged();
        } catch (const std::exception &error) {
          m_status = QStringLiteral("Simulation failed");
          NetworkLibraryStore::rememberValidation(
              m_projectPath, m_templateId, mode, QStringLiteral("Failed"));
          const QString cause = SimulationErrorDetails::format(error);
          appendLog(
              QStringLiteral("Run %1 failed: %2").arg(runSequence).arg(cause));
          const QStringList identifiers =
              GuiModelIdentifiers::fromConfiguration(configuration);
          QString failedIdentifier;
          for (const QString &identifier : identifiers) {
            if (cause.contains(identifier, Qt::CaseInsensitive)) {
              failedIdentifier = identifier;
              break;
            }
          }
          const QString summary =
              failedIdentifier.isEmpty()
                  ? QStringLiteral("%1 simulation failed for %2.")
                        .arg(mode, templateId)
                  : QStringLiteral("%1 simulation failed near component %2.")
                        .arg(mode, failedIdentifier);
          const QString backend =
              templateId == QStringLiteral("emt3-canvas") &&
                      mode == QStringLiteral("EMT")
                  ? QStringLiteral("Generated three-phase EMT C++ backend with "
                                   "power-flow initialization")
                  : QStringLiteral("DPsim %1 backend").arg(mode);
          const QString timestep = QString::number(
              configuration
                  .value(QStringLiteral("timeStepSeconds"),
                         mode == QStringLiteral("DP") ? 0.001 : 0.00005)
                  .toDouble(),
              'g', 12);
          const QString duration = QString::number(
              configuration.value(QStringLiteral("simulationTimeSeconds"), 0.1)
                  .toDouble(),
              'g', 12);
          const QString details =
              QStringLiteral(
                  "Summary: %1\n\nCause:\n%2\n\nTechnical "
                  "context:\nModel/template: %3\nSimulation mode: %4\nTime "
                  "step: %5 s\nDuration: %6 s\nBackend/initialization: "
                  "%7\nComponent and bus identifiers: %8")
                  .arg(summary, cause, templateId, mode, timestep, duration,
                       backend,
                       identifiers.isEmpty()
                           ? QStringLiteral("none reported")
                           : identifiers.join(QStringLiteral(", ")));
          const bool cimTransformerVoltageMismatch =
              templateId == QStringLiteral("cim-import") &&
              cause.contains(QStringLiteral("transformer"),
                             Qt::CaseInsensitive) &&
              cause.contains(QStringLiteral("configured for"),
                             Qt::CaseInsensitive);
          const QString guidance =
              cimTransformerVoltageMismatch
                  ? QStringLiteral(
                        "Import all related CGMES files together, including "
                        "the EQ, SSH, TP, SV and available "
                        "boundary/common-data "
                        "profiles. Then check the transformer-end → terminal → "
                        "connectivity-node mapping and confirm both bus "
                        "voltage "
                        "bases match the winding nameplates.")
              : failedIdentifier.isEmpty()
                  ? QStringLiteral(
                        "Check the component connections and required values "
                        "named in the details. Confirm the selected simulation "
                        "mode, time step and duration, and verify that "
                        "power-flow initialization can establish a valid "
                        "operating point.")
                  : QStringLiteral("Inspect component %1 on the canvas. Check "
                                   "its connections and required values, then "
                                   "verify that power-flow initialization can "
                                   "establish a valid operating point.")
                        .arg(failedIdentifier);
          reportError(summary, details, guidance);
        } catch (...) {
          m_status = QStringLiteral("Simulation failed");
          NetworkLibraryStore::rememberValidation(
              m_projectPath, m_templateId, mode, QStringLiteral("Failed"));
          const QString details =
              QStringLiteral(
                  "Summary: %1 simulation failed for %2.\n\nCause: a "
                  "non-standard exception was raised.\n\nTechnical "
                  "context:\nModel/template: %2\nSimulation mode: %1\nTime "
                  "step: %3 s\nDuration: %4 s\nBackend/initialization: "
                  "%5\nComponent and bus identifiers: %6")
                  .arg(
                      mode, templateId,
                      QString::number(
                          configuration
                              .value(QStringLiteral("timeStepSeconds"), 0.00005)
                              .toDouble(),
                          'g', 12),
                      QString::number(
                          configuration
                              .value(QStringLiteral("simulationTimeSeconds"),
                                     0.1)
                              .toDouble(),
                          'g', 12),
                      templateId == QStringLiteral("emt3-canvas")
                          ? QStringLiteral("Generated EMT backend with "
                                           "power-flow initialization")
                          : QStringLiteral("DPsim backend"),
                      GuiModelIdentifiers::fromConfiguration(configuration)
                          .join(QStringLiteral(", ")));
          reportError(
              QStringLiteral("%1 simulation failed for %2.")
                  .arg(mode, templateId),
              details,
              QStringLiteral(
                  "Check component connections and initial values, then verify "
                  "the selected domain and simulation settings."));
        }
        m_running = false;
        emit runningChanged();
        emit statusChanged();
        watcher->deleteLater();
      });
  watcher->setFuture(
      QtConcurrent::run([adapter = m_adapter, mode, templateId, configuration,
                         stopRequested, pendingProgress]() mutable {
        try {
          const SimulationAdapter::ProgressCallback progress =
              [pendingProgress](double value) {
                pendingProgress->store(value, std::memory_order_relaxed);
              };
          return adapter.run(mode, templateId, configuration, stopRequested,
                             progress);
        } catch (const std::exception &error) {
          return QVariantMap{{QStringLiteral("_adapterException"),
                              SimulationErrorDetails::format(error)}};
        } catch (...) {
          return QVariantMap{
              {QStringLiteral("_adapterException"),
               QStringLiteral("The backend raised a non-standard exception.")}};
        }
      }));
}

void GuiController::stopPreview() {
  if (!m_running)
    return;
  if (m_stopRequested)
    m_stopRequested->store(true);
  m_status = QStringLiteral("Stopping simulation at the next time step…");
  emit statusChanged();
  appendLog(QStringLiteral("Stop requested; DPsim will retain samples through "
                           "the current time step."));
}
