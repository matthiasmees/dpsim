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
  if (m_longOperations.resultsExporting) {
    appendLog(
        QStringLiteral("Wait for the current results CSV export to finish."));
    return;
  }
  if (m_simulationRun.running || m_longOperations.topologyPreviewing ||
      m_simulationRun.preflighting)
    return;
  // Remove the previous run from the result dock immediately. The new results
  // are published together when the current run completes, so old curves are
  // never mistaken for this run while it is computing.
  invalidateResults();
  const QString mode = m_model.mode;
  const QString templateId = m_model.templateId;
  const QVariantMap sourceConfiguration = m_model.configuration;
  const QVariantMap loggingOptions = m_uiPreferences.loggingOptions;
  const quint64 caseRevision = m_documentSession.revision;
  const auto stopRequested = std::make_shared<std::atomic_bool>(false);
  m_simulationRun.running = true;
  m_simulationRun.progress = 0.0;
  m_simulationRun.progressIndeterminate = true;
  m_simulationRun.stopRequested = stopRequested;
  m_simulationRun.preflighting = true;
  m_feedback.status = QStringLiteral("Preparing simulation…");
  emit runningChanged();
  emit progressChanged();
  emit simulationPreflightingChanged();
  emit statusChanged();

  auto *preflightWatcher =
      new QFutureWatcher<GuiSimulationPreflight::Result>(this);
  connect(
      preflightWatcher,
      &QFutureWatcher<GuiSimulationPreflight::Result>::finished, this,
      [this, preflightWatcher, mode, templateId, sourceConfiguration,
       loggingOptions, caseRevision, stopRequested]() {
        m_simulationRun.preflighting = false;
        emit simulationPreflightingChanged();
        const auto finishPreparation = [this]() {
          m_simulationRun.running = false;
          m_simulationRun.progressIndeterminate = false;
          emit runningChanged();
          emit progressChanged();
        };
        if (stopRequested->load()) {
          preflightWatcher->deleteLater();
          finishPreparation();
          m_feedback.status =
              QStringLiteral("Simulation preparation cancelled");
          emit statusChanged();
          appendLog(QStringLiteral("Simulation preparation was cancelled."));
          return;
        }
        // Every model/template/mode mutation emits the controller signal
        // that advances this revision. Use the generation check instead
        // of deep-comparing a potentially large QVariant network map on
        // the GUI thread when the worker finishes.
        if (mode != m_model.mode || templateId != m_model.templateId ||
            loggingOptions != m_uiPreferences.loggingOptions ||
            caseRevision != m_documentSession.revision) {
          preflightWatcher->deleteLater();
          finishPreparation();
          m_feedback.status = QStringLiteral(
              "Simulation preparation cancelled because the case changed");
          emit statusChanged();
          appendLog(QStringLiteral(
              "Skipped simulation preparation because the case changed."));
          return;
        }
        try {
          const GuiSimulationPreflight::Result result =
              preflightWatcher->result();
          preflightWatcher->deleteLater();
          startPreparedSimulation(result);
        } catch (const std::exception &error) {
          preflightWatcher->deleteLater();
          finishPreparation();
          reportError(QStringLiteral("Simulation preparation failed"),
                      QString::fromUtf8(error.what()),
                      QStringLiteral("Check the network and its simulation "
                                     "settings, then try again."));
        } catch (...) {
          preflightWatcher->deleteLater();
          finishPreparation();
          reportError(
              QStringLiteral("Simulation preparation failed"),
              QStringLiteral(
                  "The preparation worker raised a non-standard exception."),
              QStringLiteral("Check the network and its simulation settings, "
                             "then try again."));
        }
      });
  preflightWatcher->setFuture(QtConcurrent::run(
      [mode, templateId, sourceConfiguration, loggingOptions]() {
        return GuiSimulationPreflight::prepare(
            mode, templateId, sourceConfiguration, loggingOptions);
      }));
}

void GuiController::startPreparedSimulation(
    const GuiSimulationPreflight::Result &preflight) {
  const auto rejectPreparedSimulation = [this]() {
    m_simulationRun.running = false;
    m_simulationRun.progressIndeterminate = false;
    emit runningChanged();
    emit progressChanged();
  };
  QVariantMap configuration = preflight.configuration;
  const QVariantMap validation = preflight.validation;
  const QStringList validationErrors = preflight.errors;
  for (const QString &warning : preflight.warnings)
    appendLog(QStringLiteral("Warning: %1").arg(warning));

  const QStringList errorComponentIds =
      validation.value(QStringLiteral("errorComponentIds")).toStringList();
  if (m_simulationResult.validationComponentIds != errorComponentIds) {
    m_simulationResult.validationComponentIds = errorComponentIds;
    emit validationChanged();
  }
  const auto highlightComponentsForErrors =
      [this, &configuration](const QStringList &issues) {
        QSet<QString> componentIds(
            m_simulationResult.validationComponentIds.cbegin(),
            m_simulationResult.validationComponentIds.cend());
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
        if (m_simulationResult.validationComponentIds != updatedIds) {
          m_simulationResult.validationComponentIds = updatedIds;
          emit validationChanged();
        }
      };

  switch (preflight.failureKind) {
  case GuiSimulationPreflight::FailureKind::NetworkValidation: {
    m_feedback.status =
        QStringLiteral("Model needs correction before simulation");
    NetworkLibraryStore::rememberValidation(m_documentSession.path,
                                            m_model.templateId, m_model.mode,
                                            QStringLiteral("Failed"));
    emit statusChanged();
    rejectPreparedSimulation();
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
            .arg(m_model.templateId, m_model.mode)
            .arg(timeStep)
            .arg(duration),
        QStringLiteral("Correct the listed issue and run the simulation "
                       "again. Component IDs are included when an issue can "
                       "be tied to a component."));
    return;
  }
  case GuiSimulationPreflight::FailureKind::CanvasEmtTranslation:
    highlightComponentsForErrors(validationErrors);
    rejectPreparedSimulation();
    m_feedback.status = QStringLiteral("Canvas case needs correction");
    NetworkLibraryStore::rememberValidation(m_documentSession.path,
                                            m_model.templateId, m_model.mode,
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
    rejectPreparedSimulation();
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
    rejectPreparedSimulation();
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
  m_simulationRun.activeRunId =
      QUuid::createUuid().toString(QUuid::WithoutBraces);
  const QString runId = m_simulationRun.activeRunId;
  const quint64 runSequence = ++m_simulationRun.sequence;
  m_simulationRun.progress = 0.0;
  m_simulationRun.progressIndeterminate =
      m_model.mode == QStringLiteral("PF") ||
      m_model.mode == QStringLiteral("SP") ||
      m_model.templateId.startsWith("cpp-");
  m_feedback.status =
      QStringLiteral("Running %1 simulation…").arg(m_model.mode);
  emit progressChanged();
  emit statusChanged();
  appendLog(QStringLiteral("Starting run %1 (%2) with template %3.")
                .arg(runSequence)
                .arg(m_model.mode, m_model.templateId));
  const QString mode = m_model.mode;
  const QString templateId = m_model.templateId;
  const quint64 caseRevision = m_documentSession.revision;
  configuration.insert(QStringLiteral("_guiTopologyLayout"),
                       m_topologyLayout.layoutName);
  const auto stopRequested = m_simulationRun.stopRequested;
  const auto pendingProgress = std::make_shared<std::atomic<double>>(0.0);
  auto *watcher = new QFutureWatcher<QVariantMap>(this);
  // Sample worker progress at UI cadence. Workers never call into the
  // controller, and slow rendering cannot accumulate progress notifications.
  auto *progressTimer = new QTimer(watcher);
  progressTimer->setInterval(33);
  connect(progressTimer, &QTimer::timeout, this, [this, pendingProgress]() {
    setProgress(pendingProgress->load(std::memory_order_relaxed));
  });
  if (!m_simulationRun.progressIndeterminate)
    progressTimer->start();
  connect(watcher, &QFutureWatcher<QVariantMap>::finished, this,
          [this, watcher, mode, templateId, caseRevision, runId, runSequence,
           configuration, progressTimer, pendingProgress]() {
            finishSimulation(watcher, mode, templateId, caseRevision, runId,
                             runSequence, configuration, progressTimer,
                             pendingProgress);
          });
  watcher->setFuture(QtConcurrent::run(
      [adapter = m_sourceCatalog.adapter, mode, templateId, configuration,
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
  if (!m_simulationRun.running)
    return;
  if (m_simulationRun.stopRequested)
    m_simulationRun.stopRequested->store(true);
  if (m_simulationRun.preflighting) {
    m_feedback.status = QStringLiteral("Cancelling simulation preparation…");
    emit statusChanged();
    appendLog(QStringLiteral(
        "Cancellation requested during simulation preparation."));
    return;
  }
  m_feedback.status =
      QStringLiteral("Stopping simulation at the next time step…");
  emit statusChanged();
  appendLog(QStringLiteral("Stop requested; DPsim will retain samples through "
                           "the current time step."));
}
