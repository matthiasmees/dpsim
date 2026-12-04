// SPDX-License-Identifier: MPL-2.0

#include "DpsimExternalSimulationRunner.h"

#include "DpsimTopologyLayout.h"
#include "GuiCppExamplePreviewWorkspace.h"
#include "GuiPaths.h"
#include "GuiProcessControl.h"
#include "GuiProcessOutputCapture.h"
#include "GuiTimeSeriesCsvReader.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QSaveFile>
#include <QTemporaryDir>
#include <QUuid>

#include <stdexcept>

namespace DpsimExternalSimulationRunner {
namespace {
QString resolveExecutablePath(const QVariantMap &entry) {
  const QString buildExecutable =
      entry.value(QStringLiteral("executable")).toString();
  const QString installedExecutable = GuiPaths::installedCppExecutablePath(
      entry.value(QStringLiteral("installedExecutable")).toString());
  const QString resolved = GuiPaths::preferredPath(
      buildExecutable, installedExecutable, GuiPaths::runningFromBuildTree());
  return QFileInfo::exists(resolved) ? resolved : QString{};
}

QString resolveSymbolDirectory() { return GuiPaths::symbolDirectory(); }

QString graphvizPluginDirectory(const QString &buildDirectory) {
  QFile cache(QDir(buildDirectory).filePath(QStringLiteral("CMakeCache.txt")));
  if (!cache.open(QIODevice::ReadOnly | QIODevice::Text))
    return {};
  const QRegularExpression libraryExpression(
      QStringLiteral("^GVC_LIBRARY:[^=]*=(.+)$"),
      QRegularExpression::MultilineOption);
  const QRegularExpressionMatch libraryMatch =
      libraryExpression.match(QString::fromUtf8(cache.readAll()));
  if (!libraryMatch.hasMatch())
    return {};
  const QString libraryPath =
      QFileInfo(libraryMatch.captured(1).trimmed()).canonicalFilePath();
  if (libraryPath.isEmpty())
    return {};
  const QString pluginDirectory =
      QDir(QFileInfo(libraryPath).absolutePath())
          .absoluteFilePath(QStringLiteral("graphviz"));
  return QFileInfo(QDir(pluginDirectory).filePath(QStringLiteral("config8")))
                 .isFile()
             ? pluginDirectory
             : QString{};
}

} // namespace

QVariantMap
runGeneratedEmtCase(const QString &source, const QVariantMap &configuration,
                    const std::shared_ptr<std::atomic_bool> &stopRequested,
                    const std::function<void(double)> &progress) {
  QSaveFile generatedFile(QStringLiteral(DPSIM_GUI_GENERATED_CASE_SOURCE));
  if (!generatedFile.open(QIODevice::WriteOnly | QIODevice::Text) ||
      generatedFile.write(source.toUtf8()) != source.toUtf8().size() ||
      !generatedFile.commit())
    throw std::runtime_error(
        QStringLiteral("Could not write the generated C++ case: %1")
            .arg(generatedFile.errorString())
            .toStdString());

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
  child.setProgram(QStringLiteral(DPSIM_GUI_GENERATED_CASE_EXECUTABLE));
  child.setWorkingDirectory(runDirectory);
  child.setProcessChannelMode(QProcess::MergedChannels);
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

QVariantMap
runCppExample(const QVariantList &availableTemplates, const QString &templateId,
              const QVariantMap &configuration,
              const std::shared_ptr<std::atomic_bool> &stopRequested) {
  if (templateId.startsWith(QStringLiteral("cpp-"))) {
    QVariantMap entry;
    for (const QVariant &value : availableTemplates) {
      const QVariantMap candidate = value.toMap();
      if (candidate.value(QStringLiteral("id")).toString() == templateId) {
        entry = candidate;
        break;
      }
    }
    if (entry.isEmpty())
      throw std::invalid_argument(
          "C++ example is not present in the generated build catalog.");
    const bool previewOnly =
        configuration.value(QStringLiteral("_previewOnly")).toBool();
    if (previewOnly &&
        !entry.value(QStringLiteral("hasSystemTopology")).toBool())
      return {{QStringLiteral("caseName"), entry.value(QStringLiteral("name"))},
              {QStringLiteral("executionKind"),
               QStringLiteral("standalone-cxx-preview")},
              {QStringLiteral("topology"), QVariantMap{}},
              {QStringLiteral("previewSkipped"), true}};

    QString executable = resolveExecutablePath(entry);
    const QString target = entry.value(QStringLiteral("target")).toString();
    if (executable.isEmpty() && target.isEmpty())
      throw std::invalid_argument(
          "C++ example catalog entry has no executable or build target.");
    QString buildDirectory =
        entry.value(QStringLiteral("buildDirectory")).toString();
    if (buildDirectory.isEmpty() && GuiPaths::runningFromBuildTree())
      buildDirectory = QStringLiteral(DPSIM_GUI_BUILD_DIR);
    const bool canBuildFromRegisteredSource =
        !entry.value(QStringLiteral("sourceRoot")).toString().isEmpty() &&
        !buildDirectory.isEmpty();
    const bool canBuildInDevelopmentTree =
        (GuiPaths::runningFromBuildTree() || canBuildFromRegisteredSource) &&
        !target.isEmpty();
    // The build tree already carries one executable per catalog entry. Avoid
    // invoking `cmake --build` for every import: even an up-to-date build
    // performs substantial CMake work, which makes large catalogs feel frozen.
    // Build on demand only when this target has not been built yet.
    if (canBuildInDevelopmentTree && !QFileInfo::exists(executable)) {
      if (!QFileInfo::exists(
              QDir(buildDirectory).filePath(QStringLiteral("CMakeCache.txt"))))
        throw std::runtime_error(
            QStringLiteral("C++ example %1 is not installed and no development "
                           "build is available.")
                .arg(entry.value(QStringLiteral("name")).toString())
                .toStdString());
      QProcess builder;
      builder.setProgram(QStringLiteral(DPSIM_GUI_CMAKE_COMMAND));
      QStringList buildArguments{QStringLiteral("--build"), buildDirectory,
                                 QStringLiteral("--target"), target};
      const QString buildConfig = QStringLiteral(DPSIM_GUI_BUILD_CONFIG);
      if (!buildConfig.isEmpty())
        buildArguments << QStringLiteral("--config") << buildConfig;
      builder.setArguments(buildArguments);
      builder.setWorkingDirectory(buildDirectory);
      builder.setProcessChannelMode(QProcess::MergedChannels);
      builder.start();
      if (!builder.waitForStarted(10000))
        throw std::runtime_error(
            QStringLiteral("Could not build C++ example %1: %2")
                .arg(target, builder.errorString())
                .toStdString());
      GuiProcessOutputCapture buildOutput;
      const auto drainBuildOutput = [&]() {
        buildOutput.append(builder.readAll());
      };
      while (!builder.waitForFinished(100)) {
        drainBuildOutput();
        if (stopRequested && stopRequested->load()) {
          if (!GuiProcessControl::terminateAndWait(builder, 2500, 2500))
            throw std::runtime_error(
                QStringLiteral("Could not stop the C++ example build process "
                               "for %1.")
                    .arg(target)
                    .toStdString());
          drainBuildOutput();
          return {
              {QStringLiteral("caseName"), entry.value(QStringLiteral("name"))},
              {QStringLiteral("executionKind"),
               QStringLiteral("standalone-cxx")},
              {QStringLiteral("externalLog"), buildOutput.text()},
              {QStringLiteral("cancelled"), true}};
        }
      }
      drainBuildOutput();
      const QString buildLog = buildOutput.text();
      if (builder.exitStatus() != QProcess::NormalExit ||
          builder.exitCode() != 0)
        throw std::runtime_error(
            QStringLiteral("Building C++ example %1 failed:\n%2")
                .arg(target, buildLog)
                .toStdString());
      executable = entry.value(QStringLiteral("executable")).toString();
    }
    if (!QFileInfo::exists(executable))
      throw std::runtime_error(
          QStringLiteral("C++ example executable is missing: %1")
              .arg(executable)
              .toStdString());
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    const QString symbolDir = resolveSymbolDirectory();
    environment.insert(QStringLiteral("DPSIM_GUI_SYMBOL_DIR"), symbolDir);
    QTemporaryDir topologyTemporaryDirectory(QDir::temp().filePath(
        QStringLiteral("dpsim-gui-%1-XXXXXX").arg(target)));
    if (!topologyTemporaryDirectory.isValid())
      throw std::runtime_error(
          "Could not create a temporary topology output directory.");
    const QString svgPath =
        topologyTemporaryDirectory.filePath(QStringLiteral("topology.svg"));
    const QString readyPath = svgPath + QStringLiteral(".ready");
    if (previewOnly) {
      environment.insert(QStringLiteral("DPSIM_GUI_TOPOLOGY_SVG"), svgPath);
      environment.insert(QStringLiteral("DPSIM_GUI_TOPOLOGY_READY"), readyPath);
      const QString graphvizDirectory = graphvizPluginDirectory(buildDirectory);
      if (!graphvizDirectory.isEmpty())
        environment.insert(QStringLiteral("GVBINDIR"), graphvizDirectory);
    } else {
      // Topology rendering is only needed for the import preview. Keep normal
      // authored simulations independent of Graphviz/plugin setup.
      environment.remove(QStringLiteral("DPSIM_GUI_TOPOLOGY_SVG"));
      environment.remove(QStringLiteral("DPSIM_GUI_TOPOLOGY_READY"));
    }
    const QString runRoot = previewOnly ? QStringLiteral("cxx-previews")
                                        : QStringLiteral("cxx-runs");
    const QString runDirectory =
        QDir(GuiPaths::appDataDirectory())
            .filePath(
                QStringLiteral("%1/%2-%3")
                    .arg(runRoot, target,
                         QUuid::createUuid().toString(QUuid::WithoutBraces)));
    if (!QDir().mkpath(runDirectory))
      throw std::runtime_error(
          "Could not create an isolated run directory for the C++ example.");

    if (previewOnly) {
      // Run previews from an isolated writable directory, while preserving
      // the repository-relative input paths used by some bundled examples.
      const QDir sourceRoot(QDir(QStringLiteral(DPSIM_GUI_DATA_DIR))
                                .absoluteFilePath(QStringLiteral("../..")));
      QString workspaceError;
      if (!GuiCppExamplePreviewWorkspace::prepare(
              runDirectory, sourceRoot.absolutePath(), &workspaceError)) {
        QDir(runDirectory).removeRecursively();
        throw std::runtime_error(workspaceError.toStdString());
      }
    }

    QProcess child;
    child.setProcessEnvironment(environment);
    child.setProgram(executable);
    if (previewOnly) {
      // These examples require explicit runtime choices; their library
      // defaults are intentionally unset, which makes standalone execution
      // fail before the topology is rendered.
      if (target == QStringLiteral("DP_Multimachine_DQ_Parallel"))
        child.setArguments({QStringLiteral("-o"), QStringLiteral("gen=2"),
                            QStringLiteral("-o"), QStringLiteral("threads=0"),
                            QStringLiteral("-o"), QStringLiteral("seq=0")});
      else if (target ==
                   QStringLiteral("DP_Inverter_Grid_Parallel_FreqSplit") ||
               target ==
                   QStringLiteral("DP_Inverter_Grid_Sequential_FreqSplit"))
        child.setArguments({QStringLiteral("-o"), QStringLiteral("threads=0"),
                            QStringLiteral("-o"), QStringLiteral("seq=0")});
    }
    child.setWorkingDirectory(runDirectory);
    child.setProcessChannelMode(QProcess::MergedChannels);
    child.start();
    if (!child.waitForStarted(10000))
      throw std::runtime_error(
          QStringLiteral("Could not launch C++ example %1: %2")
              .arg(target, child.errorString())
              .toStdString());
    GuiProcessOutputCapture childOutput;
    const auto drainChildOutput = [&]() {
      childOutput.append(child.readAll());
    };
    QByteArray usableSvgSnapshot;
    auto snapshotUsableTopology = [&]() {
      QFile candidateFile(svgPath);
      if (!candidateFile.open(QIODevice::ReadOnly))
        return false;
      const QByteArray candidate = candidateFile.readAll();
      if (!candidate.contains("<svg") ||
          !candidate.trimmed().endsWith("</svg>"))
        return false;
      const QVariantMap topology =
          DpsimTopologyLayout{}.parseRenderedTopology(svgPath, 1600.0, 900.0);
      if (topology.value(QStringLiteral("buses")).toList().isEmpty() ||
          topology.value(QStringLiteral("components")).toList().isEmpty())
        return false;
      usableSvgSnapshot = candidate;
      return true;
    };
    if (previewOnly) {
      const auto previewCancelled = [&stopRequested]() {
        return stopRequested && stopRequested->load();
      };
      QElapsedTimer previewTimer;
      previewTimer.start();
      while (child.state() != QProcess::NotRunning && !previewCancelled() &&
             !QFileInfo::exists(readyPath) && previewTimer.elapsed() < 30000) {
        child.waitForFinished(50);
        drainChildOutput();
      }
      // C++ examples can call setSystem repeatedly while sweeping parameters.
      // Import the first complete, usable topology rather than waiting for
      // the whole simulation sweep; the process may rewrite the same SVG for
      // each subsequent run.
      if (child.state() != QProcess::NotRunning &&
          QFileInfo::exists(readyPath)) {
        QElapsedTimer settleTimer;
        settleTimer.start();
        while (child.state() != QProcess::NotRunning && !previewCancelled() &&
               settleTimer.elapsed() < 10000) {
          if (snapshotUsableTopology())
            break;
          child.waitForFinished(25);
          drainChildOutput();
        }
      }
      if (child.state() != QProcess::NotRunning) {
        if (!GuiProcessControl::terminateAndWait(child, 1000, 1000))
          throw std::runtime_error(
              "Could not stop the C++ example preview process.");
      }
      drainChildOutput();
      if (previewCancelled()) {
        QDir(runDirectory).removeRecursively();
        return {};
      }
      if (usableSvgSnapshot.isEmpty())
        snapshotUsableTopology();
      if (!usableSvgSnapshot.isEmpty()) {
        QFile snapshotFile(svgPath);
        if (snapshotFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
          snapshotFile.write(usableSvgSnapshot);
          snapshotFile.close();
        }
      }
      QVariantMap preview{
          {QStringLiteral("caseName"), entry.value(QStringLiteral("name"))},
          {QStringLiteral("executionKind"),
           QStringLiteral("standalone-cxx-preview")},
          {QStringLiteral("externalLog"), childOutput.text()}};
      if (QFileInfo::exists(svgPath)) {
        preview.insert(QStringLiteral("topology"),
                       DpsimTopologyLayout{}.parseRenderedTopology(
                           svgPath, 1600.0, 900.0));
      }
      QDir(runDirectory).removeRecursively();
      return preview;
    }
    while (!child.waitForFinished(100)) {
      drainChildOutput();
      if (stopRequested && stopRequested->load()) {
        if (!GuiProcessControl::terminateAndWait(child, 2500, 2500))
          throw std::runtime_error(
              QStringLiteral("Could not stop C++ example %1.")
                  .arg(target)
                  .toStdString());
        drainChildOutput();
        const GuiTimeSeriesCsvSamples partial =
            GuiTimeSeriesCsvReader::read(runDirectory);
        QVariantMap stopped{
            {QStringLiteral("caseName"), entry.value(QStringLiteral("name"))},
            {QStringLiteral("executionKind"), QStringLiteral("standalone-cxx")},
            {QStringLiteral("externalLog"), childOutput.text()},
            {QStringLiteral("cancelled"), true},
            {QStringLiteral("time"), partial.times},
            {QStringLiteral("plotSeries"), partial.series},
            {QStringLiteral("rawDataSources"), partial.rawDataSources},
            {QStringLiteral("rawSampleCount"), partial.rawSampleCount},
            {QStringLiteral("sampleCount"), partial.sampleCount}};
        if (QFileInfo::exists(svgPath)) {
          stopped.insert(QStringLiteral("topology"),
                         DpsimTopologyLayout{}.parseRenderedTopology(
                             svgPath, 1600.0, 900.0));
        }
        return stopped;
      }
    }
    drainChildOutput();
    const QString output = childOutput.text();
    if (child.exitStatus() != QProcess::NormalExit || child.exitCode() != 0)
      throw std::runtime_error(
          QStringLiteral("C++ example %1 failed (exit %2):\n%3")
              .arg(target)
              .arg(child.exitCode())
              .arg(output)
              .toStdString());
    const GuiTimeSeriesCsvSamples logged =
        GuiTimeSeriesCsvReader::read(runDirectory);
    QVariantMap completed{
        {QStringLiteral("caseName"), entry.value(QStringLiteral("name"))},
        {QStringLiteral("executionKind"), QStringLiteral("standalone-cxx")},
        {QStringLiteral("externalLog"), output},
        {QStringLiteral("cancelled"), false},
        {QStringLiteral("time"), logged.times},
        {QStringLiteral("plotSeries"), logged.series},
        {QStringLiteral("rawDataSources"), logged.rawDataSources},
        {QStringLiteral("rawSampleCount"), logged.rawSampleCount},
        {QStringLiteral("sampleCount"), logged.sampleCount},
        {QStringLiteral("mode"), QStringLiteral("As authored")}};
    if (QFileInfo::exists(svgPath)) {
      completed.insert(
          QStringLiteral("topology"),
          DpsimTopologyLayout{}.parseRenderedTopology(svgPath, 1600.0, 900.0));
    }
    return completed;
  }
  throw std::invalid_argument("Unsupported external C++ example request.");
}

} // namespace DpsimExternalSimulationRunner
