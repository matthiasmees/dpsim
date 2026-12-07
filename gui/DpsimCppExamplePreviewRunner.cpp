// SPDX-License-Identifier: MPL-2.0

#include "DpsimCppExamplePreviewRunner.h"

#include "DpsimTopologyLayout.h"
#include "GuiCppExamplePreviewWorkspace.h"
#include "GuiPaths.h"
#include "GuiProcessControl.h"
#include "GuiProcessEnvironment.h"
#include "GuiProcessOutputCapture.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QUuid>

#include <stdexcept>

namespace DpsimCppExamplePreviewRunner {
namespace {

QString graphvizPluginDirectory(const QString &buildDirectory,
                                bool preferBuildPluginDirectory) {
  QString buildPluginDirectory;
  QFile cache(QDir(buildDirectory).filePath(QStringLiteral("CMakeCache.txt")));
  if (cache.open(QIODevice::ReadOnly | QIODevice::Text)) {
    const QRegularExpression libraryExpression(
        QStringLiteral("^GVC_LIBRARY:[^=]*=(.+)$"),
        QRegularExpression::MultilineOption);
    const QRegularExpressionMatch libraryMatch =
        libraryExpression.match(QString::fromUtf8(cache.readAll()));
    if (libraryMatch.hasMatch()) {
      const QString libraryPath =
          QFileInfo(libraryMatch.captured(1).trimmed()).canonicalFilePath();
      if (!libraryPath.isEmpty())
        buildPluginDirectory =
            QDir(QFileInfo(libraryPath).absolutePath())
                .absoluteFilePath(QStringLiteral("graphviz"));
    }
  }
  return GuiPaths::resolveGraphvizPluginDirectory(
      QCoreApplication::applicationDirPath(), buildPluginDirectory,
      preferBuildPluginDirectory, GuiPaths::currentPlatformBuildName());
}

} // namespace

QVariantMap run(const QVariantMap &entry, const QString &target,
                const QString &executable, const QString &symbolDirectory,
                const QString &buildDirectory, bool useBuildExecutable,
                const std::shared_ptr<std::atomic_bool> &stopRequested) {
  QTemporaryDir topologyTemporaryDirectory(
      QDir::temp().filePath(QStringLiteral("dpsim-gui-%1-XXXXXX").arg(target)));
  if (!topologyTemporaryDirectory.isValid())
    throw std::runtime_error(
        "Could not create a temporary topology output directory.");
  const QString svgPath =
      topologyTemporaryDirectory.filePath(QStringLiteral("topology.svg"));
  const QString readyPath = svgPath + QStringLiteral(".ready");
  QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
  GuiProcessEnvironment::prepareForExecutable(
      environment, QCoreApplication::applicationDirPath(),
      GuiPaths::currentPlatformBuildName());
  environment.insert(QStringLiteral("DPSIM_GUI_SYMBOL_DIR"), symbolDirectory);
  environment.insert(QStringLiteral("DPSIM_GUI_TOPOLOGY_SVG"), svgPath);
  environment.insert(QStringLiteral("DPSIM_GUI_TOPOLOGY_READY"), readyPath);
  const QString graphvizDirectory =
      graphvizPluginDirectory(buildDirectory, useBuildExecutable);
  if (!graphvizDirectory.isEmpty())
    environment.insert(QStringLiteral("GVBINDIR"), graphvizDirectory);

  const QString runDirectory =
      QDir(GuiPaths::appDataDirectory())
          .filePath(QStringLiteral("cxx-previews/%1-%2")
                        .arg(target, QUuid::createUuid().toString(
                                         QUuid::WithoutBraces)));
  if (!QDir().mkpath(runDirectory))
    throw std::runtime_error(
        "Could not create an isolated run directory for the C++ example.");
  const QDir sourceRoot(QDir(QStringLiteral(DPSIM_GUI_DATA_DIR))
                            .absoluteFilePath(QStringLiteral("../..")));
  QString workspaceError;
  if (!GuiCppExamplePreviewWorkspace::prepare(
          runDirectory, sourceRoot.absolutePath(), &workspaceError)) {
    QDir(runDirectory).removeRecursively();
    throw std::runtime_error(workspaceError.toStdString());
  }

  QProcess child;
  child.setProcessEnvironment(environment);
  child.setProgram(executable);
  // These examples require explicit runtime choices; their library defaults
  // are intentionally unset, which makes standalone execution fail before
  // the topology is rendered.
  if (target == QStringLiteral("DP_Multimachine_DQ_Parallel"))
    child.setArguments({QStringLiteral("-o"), QStringLiteral("gen=2"),
                        QStringLiteral("-o"), QStringLiteral("threads=0"),
                        QStringLiteral("-o"), QStringLiteral("seq=0")});
  else if (target == QStringLiteral("DP_Inverter_Grid_Parallel_FreqSplit") ||
           target == QStringLiteral("DP_Inverter_Grid_Sequential_FreqSplit"))
    child.setArguments({QStringLiteral("-o"), QStringLiteral("threads=0"),
                        QStringLiteral("-o"), QStringLiteral("seq=0")});
  child.setWorkingDirectory(runDirectory);
  child.setProcessChannelMode(QProcess::MergedChannels);
  GuiProcessControl::prepareForLaunch(child);
  child.start();
  if (!child.waitForStarted(10000))
    throw std::runtime_error(
        QStringLiteral("Could not launch C++ example %1: %2")
            .arg(target, child.errorString())
            .toStdString());

  GuiProcessOutputCapture childOutput;
  const auto drainChildOutput = [&]() { childOutput.append(child.readAll()); };
  QByteArray usableSvgSnapshot;
  const auto snapshotUsableTopology = [&]() {
    QFile candidateFile(svgPath);
    if (!candidateFile.open(QIODevice::ReadOnly))
      return false;
    const QByteArray candidate = candidateFile.readAll();
    if (!candidate.contains("<svg") || !candidate.trimmed().endsWith("</svg>"))
      return false;
    const QVariantMap topology =
        DpsimTopologyLayout{}.parseRenderedTopology(svgPath, 1600.0, 900.0);
    if (topology.value(QStringLiteral("buses")).toList().isEmpty() ||
        topology.value(QStringLiteral("components")).toList().isEmpty())
      return false;
    usableSvgSnapshot = candidate;
    return true;
  };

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
  // Import the first complete, usable topology rather than waiting for the
  // whole simulation sweep; the process may rewrite the same SVG each time.
  if (child.state() != QProcess::NotRunning && QFileInfo::exists(readyPath)) {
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
  if (child.state() != QProcess::NotRunning &&
      !GuiProcessControl::terminateAndWait(child, 1000, 1000))
    throw std::runtime_error("Could not stop the C++ example preview process.");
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
  if (QFileInfo::exists(svgPath))
    preview.insert(
        QStringLiteral("topology"),
        DpsimTopologyLayout{}.parseRenderedTopology(svgPath, 1600.0, 900.0));
  QDir(runDirectory).removeRecursively();
  return preview;
}

} // namespace DpsimCppExamplePreviewRunner
