// SPDX-License-Identifier: MPL-2.0

#include "GuiController.h"

#include "GuiModelIdentifiers.h"
#include "NetworkLibraryStore.h"
#include "SimulationErrorDetails.h"

#include <QFutureWatcher>
#include <QTimer>

#include <exception>

void GuiController::finishSimulation(
    QFutureWatcher<QVariantMap> *watcher, const QString &mode,
    const QString &templateId, quint64 caseRevision, const QString &runId,
    quint64 runSequence, const QVariantMap &configuration,
    QTimer *progressTimer,
    const std::shared_ptr<std::atomic<double>> &pendingProgress) {
  progressTimer->stop();
  try {
    const QVariantMap completedResults = watcher->result();
    if (completedResults.contains(QStringLiteral("_adapterException")))
      throw std::runtime_error(
          completedResults.value(QStringLiteral("_adapterException"))
              .toString()
              .toStdString());
    if (caseRevision != m_documentSession.revision ||
        runId != m_simulationRun.activeRunId || mode != m_model.mode ||
        templateId != m_model.templateId) {
      m_feedback.status =
          QStringLiteral("Case changed · run to refresh results");
      appendLog(QStringLiteral(
          "Discarded results for an earlier case configuration."));
      m_simulationRun.running = false;
      emit runningChanged();
      emit statusChanged();
      watcher->deleteLater();
      return;
    }
    m_simulationResult.values = completedResults;
    m_simulationResult.values.insert(QStringLiteral("runId"), runId);
    m_simulationResult.values.insert(QStringLiteral("runSequence"),
                                     runSequence);
    const QVariantMap renderedTopology =
        m_simulationResult.values.value(QStringLiteral("topology")).toMap();
    if (!renderedTopology.value(QStringLiteral("buses")).toList().isEmpty() &&
        m_model.configuration.value(QStringLiteral("genericTopology"))
            .toMap()
            .value(QStringLiteral("buses"))
            .toList()
            .isEmpty())
      m_model.configuration.insert(QStringLiteral("genericTopology"),
                                   renderedTopology);
    const int samples =
        m_simulationResult.values.value(QStringLiteral("sampleCount")).toInt();
    const bool stopped =
        m_simulationResult.values.value(QStringLiteral("cancelled")).toBool();
    if (!stopped) {
      const bool validationSucceeded =
          (mode == QStringLiteral("PF") || mode == QStringLiteral("SP"))
              ? m_simulationResult.values
                        .value(QStringLiteral("converged"), true)
                        .toBool() &&
                    !m_simulationResult.values
                         .value(QStringLiteral("voltagePu"))
                         .toList()
                         .isEmpty()
              : samples > 0;
      NetworkLibraryStore::rememberValidation(
          m_documentSession.path, m_model.templateId, mode,
          validationSucceeded ? QStringLiteral("Validated")
                              : QStringLiteral("Failed"));
    } else {
      NetworkLibraryStore::rememberValidation(m_documentSession.path,
                                              m_model.templateId, mode,
                                              QStringLiteral("Stopped"));
    }
    if (!m_simulationRun.progressIndeterminate)
      setProgress(stopped ? pendingProgress->load(std::memory_order_relaxed)
                          : 1.0);
    if (m_simulationResult.values.value(QStringLiteral("executionKind"))
            .toString() == QStringLiteral("generated-emt3")) {
      const QString output =
          m_simulationResult.values.value(QStringLiteral("externalLog"))
              .toString();
      const QStringList lines =
          output.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
      const qsizetype firstLine = qMax<qsizetype>(0, lines.size() - 30);
      for (qsizetype i = firstLine; i < lines.size(); ++i) {
        const QString line = lines[i].trimmed();
        if (!line.startsWith(QStringLiteral("DPsimGUI_PROGRESS=")))
          appendLog(line);
      }
      m_feedback.status =
          stopped ? QStringLiteral(
                        "Generated EMT case stopped · %1 samples retained")
                        .arg(samples)
                  : QStringLiteral(
                        "Generated EMT case completed · %1 plotted samples")
                        .arg(samples);
      appendLog(
          QStringLiteral("Built and ran the generated three-phase "
                         "EMT C++ case; parsed %1 signals.")
              .arg(m_simulationResult.values.value(QStringLiteral("plotSeries"))
                       .toList()
                       .size()));
      m_simulationRun.running = false;
      emit runningChanged();
      emit resultsChanged();
      emit statusChanged();
      watcher->deleteLater();
      return;
    }
    if (m_simulationResult.values.value(QStringLiteral("executionKind"))
            .toString() == QStringLiteral("standalone-cxx")) {
      const QString output =
          m_simulationResult.values.value(QStringLiteral("externalLog"))
              .toString();
      const QStringList lines =
          output.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
      const qsizetype firstLine = qMax<qsizetype>(0, lines.size() - 40);
      for (qsizetype i = firstLine; i < lines.size(); ++i)
        appendLog(lines[i].trimmed());
      const int genericSamples =
          m_simulationResult.values.value(QStringLiteral("sampleCount"))
              .toInt();
      m_feedback.status =
          stopped ? QStringLiteral("C++ example stopped · %1 samples retained")
                        .arg(genericSamples)
                  : (genericSamples > 0
                         ? QStringLiteral(
                               "C++ example completed · %1 plotted samples")
                               .arg(genericSamples)
                         : QStringLiteral("C++ example completed as authored "
                                          "· no time-series CSV found"));
      if (output.isEmpty())
        appendLog(
            QStringLiteral("The C++ example produced no console output."));
      appendLog(stopped ? QStringLiteral("Stopped the standalone C++ example.")
                        : QStringLiteral("Parsed %1 plotted signals from the "
                                         "example's time-series CSV files.")
                              .arg(m_simulationResult.values
                                       .value(QStringLiteral("plotSeries"))
                                       .toList()
                                       .size()));
      m_simulationRun.running = false;
      emit runningChanged();
      emit resultsChanged();
      emit statusChanged();
      watcher->deleteLater();
      return;
    }
    const bool powerFlowConverged =
        !m_simulationResult.values.contains(QStringLiteral("converged")) ||
        m_simulationResult.values.value(QStringLiteral("converged")).toBool();
    m_feedback.status =
        stopped
            ? QStringLiteral("Simulation stopped · %1 samples retained")
                  .arg(samples)
            : ((mode == QStringLiteral("PF") || mode == QStringLiteral("SP"))
                   ? (powerFlowConverged
                          ? (mode == QStringLiteral("PF")
                                 ? QStringLiteral("Power flow converged · "
                                                  "results plotted")
                                 : QStringLiteral("SP phasor solution "
                                                  "converged · results "
                                                  "plotted"))
                          : (mode == QStringLiteral("PF")
                                 ? QStringLiteral(
                                       "Power flow did not converge · "
                                       "last iterate plotted")
                                 : QStringLiteral("SP phasor solution did not "
                                                  "converge")))
                   : QStringLiteral("%1 run complete · %2 plotted samples")
                         .arg(mode)
                         .arg(samples));
    if ((mode == QStringLiteral("PF") || mode == QStringLiteral("SP")) &&
        !powerFlowConverged)
      appendLog(QStringLiteral(
          "Warning: the steady-state solver did not converge; plots show its "
          "last iterate. Check reference selection, voltage bases, "
          "transformer data, and load/generator setpoints."));
    appendLog(stopped ? QStringLiteral(
                            "Run stopped; %1 partial result samples are ready.")
                            .arg(samples)
                      : QStringLiteral(
                            "%1 run complete; %2 result samples are ready.")
                            .arg(mode)
                            .arg(mode == QStringLiteral("PF") ||
                                         mode == QStringLiteral("SP")
                                     ? m_simulationResult.values
                                           .value(QStringLiteral("voltagePu"))
                                           .toList()
                                           .size()
                                     : samples));
    emit resultsChanged();
  } catch (const std::exception &error) {
    m_feedback.status = QStringLiteral("Simulation failed");
    NetworkLibraryStore::rememberValidation(m_documentSession.path,
                                            m_model.templateId, mode,
                                            QStringLiteral("Failed"));
    const QString cause = SimulationErrorDetails::format(error);
    appendLog(QStringLiteral("Run %1 failed: %2").arg(runSequence).arg(cause));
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
            .arg(summary, cause, templateId, mode, timestep, duration, backend,
                 identifiers.isEmpty()
                     ? QStringLiteral("none reported")
                     : identifiers.join(QStringLiteral(", ")));
    const bool cimTransformerVoltageMismatch =
        templateId == QStringLiteral("cim-import") &&
        cause.contains(QStringLiteral("transformer"), Qt::CaseInsensitive) &&
        cause.contains(QStringLiteral("configured for"), Qt::CaseInsensitive);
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
    m_feedback.status = QStringLiteral("Simulation failed");
    NetworkLibraryStore::rememberValidation(m_documentSession.path,
                                            m_model.templateId, mode,
                                            QStringLiteral("Failed"));
    const QString details =
        QStringLiteral(
            "Summary: %1 simulation failed for %2.\n\nCause: a "
            "non-standard exception was raised.\n\nTechnical "
            "context:\nModel/template: %2\nSimulation mode: %1\nTime "
            "step: %3 s\nDuration: %4 s\nBackend/initialization: "
            "%5\nComponent and bus identifiers: %6")
            .arg(mode, templateId,
                 QString::number(
                     configuration
                         .value(QStringLiteral("timeStepSeconds"), 0.00005)
                         .toDouble(),
                     'g', 12),
                 QString::number(
                     configuration
                         .value(QStringLiteral("simulationTimeSeconds"), 0.1)
                         .toDouble(),
                     'g', 12),
                 templateId == QStringLiteral("emt3-canvas")
                     ? QStringLiteral("Generated EMT backend with "
                                      "power-flow initialization")
                     : QStringLiteral("DPsim backend"),
                 GuiModelIdentifiers::fromConfiguration(configuration)
                     .join(QStringLiteral(", ")));
    reportError(
        QStringLiteral("%1 simulation failed for %2.").arg(mode, templateId),
        details,
        QStringLiteral(
            "Check component connections and initial values, then verify "
            "the selected domain and simulation settings."));
  }
  m_simulationRun.running = false;
  emit runningChanged();
  emit statusChanged();
  watcher->deleteLater();
}
