// SPDX-License-Identifier: MPL-2.0

#include "DpsimExternalSimulationRunner.h"

#include "GuiPaths.h"
#include "GuiProcessControl.h"
#include "GuiProcessEnvironment.h"
#include "GuiProcessOutputCapture.h"
#include "GuiTimeSeriesCsvReader.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QProcessEnvironment>
#include <QSaveFile>
#include <QUuid>

#include <stdexcept>

namespace DpsimExternalSimulationRunner {
QVariantMap
runGeneratedEmtCase(const QString &source, const QVariantMap &configuration,
                    const std::shared_ptr<std::atomic_bool> &stopRequested,
                    const std::function<void(double)> &progress) {
  const QString generatedSourcePath =
      QStringLiteral(DPSIM_GUI_GENERATED_CASE_SOURCE);
  const QByteArray generatedSource = source.toUtf8();
  QFile existingSource(generatedSourcePath);
  const bool sourceUnchanged = existingSource.open(QIODevice::ReadOnly) &&
                               existingSource.readAll() == generatedSource;
  if (!sourceUnchanged) {
    QSaveFile generatedFile(generatedSourcePath);
    if (!generatedFile.open(QIODevice::WriteOnly | QIODevice::Text) ||
        generatedFile.write(generatedSource) != generatedSource.size() ||
        !generatedFile.commit())
      throw std::runtime_error(
          QStringLiteral("Could not write the generated C++ case: %1")
              .arg(generatedFile.errorString())
              .toStdString());

    // Some supported filesystems have coarse modification-time resolution.
    // If a generated case changes immediately after another build, make its
    // source timestamp unambiguously newer than the existing executable so
    // the CMake build cannot reuse the previous case by accident.
    const QFileInfo executableInfo(
        QStringLiteral(DPSIM_GUI_GENERATED_CASE_EXECUTABLE));
    const QFileInfo sourceInfo(generatedSourcePath);
    if (executableInfo.exists() &&
        sourceInfo.lastModified() <= executableInfo.lastModified()) {
      QFile timestampedSource(generatedSourcePath);
      const QDateTime rebuildAfter = executableInfo.lastModified().addSecs(2);
      if (!timestampedSource.open(QIODevice::ReadWrite) ||
          !timestampedSource.setFileTime(rebuildAfter,
                                         QFileDevice::FileModificationTime))
        throw std::runtime_error(
            "Could not mark the changed generated C++ case newer than its "
            "previous executable.");
    }
  }

  QProcess builder;
  builder.setProgram(QStringLiteral(DPSIM_GUI_CMAKE_COMMAND));
  QStringList buildArguments{QStringLiteral("--build"),
                             QStringLiteral(DPSIM_GUI_BUILD_DIR),
                             QStringLiteral("--target"),
                             QStringLiteral(DPSIM_GUI_GENERATED_CASE_TARGET)};
  const QString buildConfig = QStringLiteral(DPSIM_GUI_BUILD_CONFIG);
  if (!buildConfig.isEmpty())
    buildArguments << QStringLiteral("--config") << buildConfig;
  builder.setArguments(buildArguments);
  builder.setWorkingDirectory(QStringLiteral(DPSIM_GUI_BUILD_DIR));
  builder.setProcessChannelMode(QProcess::MergedChannels);
  GuiProcessControl::prepareForLaunch(builder);
  builder.start();
  if (!builder.waitForStarted(10000))
    throw std::runtime_error(
        QStringLiteral("Could not build the generated EMT case: %1")
            .arg(builder.errorString())
            .toStdString());
  GuiProcessOutputCapture buildOutput;
  const auto drainBuildOutput = [&]() {
    buildOutput.append(builder.readAll());
  };
  while (!builder.waitForFinished(100)) {
    drainBuildOutput();
    if (stopRequested && stopRequested->load()) {
      if (!GuiProcessControl::terminateAndWait(builder))
        throw std::runtime_error(
            "Could not stop the generated EMT case build process.");
      drainBuildOutput();
      return {
          {QStringLiteral("executionKind"), QStringLiteral("generated-emt3")},
          {QStringLiteral("cancelled"), true},
          {QStringLiteral("externalLog"), buildOutput.text()}};
    }
  }
  drainBuildOutput();
  const QString buildLog = buildOutput.text();
  if (builder.exitStatus() != QProcess::NormalExit || builder.exitCode() != 0)
    throw std::runtime_error(
        QStringLiteral("Building the generated EMT case failed:\n%1")
            .arg(buildLog)
            .toStdString());

  const QString runDirectory =
      QDir(GuiPaths::appDataDirectory())
          .filePath(
              QStringLiteral("emt3-canvas/%1")
                  .arg(QUuid::createUuid().toString(QUuid::WithoutBraces)));
  if (!QDir().mkpath(runDirectory))
    throw std::runtime_error(
        "Could not create an isolated generated EMT run directory.");
  QProcess child;
  QProcessEnvironment childEnvironment =
      QProcessEnvironment::systemEnvironment();
  GuiProcessEnvironment::prepareForExecutable(
      childEnvironment, QCoreApplication::applicationDirPath(),
      GuiPaths::currentPlatformBuildName());
  child.setProcessEnvironment(childEnvironment);
  child.setProgram(QStringLiteral(DPSIM_GUI_GENERATED_CASE_EXECUTABLE));
  child.setWorkingDirectory(runDirectory);
  child.setProcessChannelMode(QProcess::MergedChannels);
  GuiProcessControl::prepareForLaunch(child);
  child.start();
  if (!child.waitForStarted(10000))
    throw std::runtime_error(
        QStringLiteral("Could not start the generated EMT case: %1")
            .arg(child.errorString())
            .toStdString());
  bool cancelled = false;
  GuiProcessOutputCapture simulationOutput;
  QByteArray pendingProgressOutput;
  const auto drainSimulationOutput = [&]() {
    const QByteArray chunk = child.readAll();
    if (chunk.isEmpty())
      return;
    simulationOutput.append(chunk);
    pendingProgressOutput += chunk;
    qsizetype lineEnd = -1;
    while ((lineEnd = pendingProgressOutput.indexOf('\n')) >= 0) {
      const QByteArray line = pendingProgressOutput.left(lineEnd).trimmed();
      pendingProgressOutput.remove(0, lineEnd + 1);
      constexpr char progressPrefix[] = "DPsimGUI_PROGRESS=";
      if (!line.startsWith(progressPrefix) || !progress)
        continue;
      bool ok = false;
      const int percent = line.mid(sizeof(progressPrefix) - 1).toInt(&ok);
      if (ok)
        progress(qBound(0, percent, 100) / 100.0);
    }
    constexpr qsizetype maxPendingProgressBytes = 64 * 1024;
    if (pendingProgressOutput.size() > maxPendingProgressBytes)
      pendingProgressOutput.remove(0, pendingProgressOutput.size() -
                                          maxPendingProgressBytes);
  };
  while (!child.waitForFinished(100)) {
    drainSimulationOutput();
    if (stopRequested && stopRequested->load()) {
      cancelled = true;
      if (!GuiProcessControl::terminateAndWait(child))
        throw std::runtime_error(
            "Could not stop the generated EMT simulation process.");
      break;
    }
  }
  drainSimulationOutput();
  const QString simulationLog = simulationOutput.text();
  if (!cancelled &&
      (child.exitStatus() != QProcess::NormalExit || child.exitCode() != 0))
    throw std::runtime_error(
        QStringLiteral("Generated EMT simulation failed:\n%1")
            .arg(simulationLog)
            .toStdString());
  GuiTimeSeriesCsvSamples samples =
      GuiTimeSeriesCsvReader::read(runDirectory, configuration);
  return {{QStringLiteral("caseName"), QStringLiteral("Canvas EMT case")},
          {QStringLiteral("executionKind"), QStringLiteral("generated-emt3")},
          {QStringLiteral("externalLog"),
           buildLog + QLatin1Char('\n') + simulationLog},
          {QStringLiteral("cancelled"), cancelled},
          {QStringLiteral("time"), samples.times},
          {QStringLiteral("plotSeries"), samples.series},
          {QStringLiteral("rawDataSources"), samples.rawDataSources},
          {QStringLiteral("rawSampleCount"), samples.rawSampleCount},
          {QStringLiteral("sampleCount"), samples.sampleCount}};
}

} // namespace DpsimExternalSimulationRunner
