// SPDX-License-Identifier: MPL-2.0

#include "DpsimCppExampleRunner.h"

#include "DpsimCppExamplePreviewRunner.h"
#include "GuiPaths.h"
#include "GuiProcessControl.h"
#include "GuiProcessEnvironment.h"
#include "GuiProcessOutputCapture.h"
#include "GuiTimeSeriesCsvReader.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QProcessEnvironment>
#include <QUuid>

#include <cmath>
#include <stdexcept>

namespace DpsimCppExampleRunner {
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

QString findBuildDirectoryForExecutable(const QString &executable) {
  QDir directory(QFileInfo(executable).absolutePath());
  while (directory.exists()) {
    if (QFileInfo::exists(directory.filePath(QStringLiteral("CMakeCache.txt"))))
      return directory.absolutePath();
    if (!directory.cdUp())
      break;
  }
  return {};
}

} // namespace

QVariantMap run(const QVariantList &availableTemplates,
                const QString &templateId, const QVariantMap &configuration,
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
    QStringList runArguments;
    for (const QVariant &bindingValue :
         entry.value(QStringLiteral("argumentBindings")).toList()) {
      const QVariantMap binding = bindingValue.toMap();
      const QString key =
          binding.value(QStringLiteral("configurationKey")).toString();
      bool valid = false;
      const double configuredValue = configuration.value(key).toDouble(&valid);
      const double value =
          valid
              ? configuredValue
              : binding.value(QStringLiteral("defaultValue")).toDouble(&valid);
      if (!valid || !std::isfinite(value) || value <= 0.0)
        throw std::invalid_argument(
            QStringLiteral("C++ example argument '%1' must be positive and "
                           "finite.")
                .arg(key)
                .toStdString());
      runArguments.push_back(QString::number(value, 'g', 17));
    }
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
    const QString canonicalBuildExecutable =
        QFileInfo(entry.value(QStringLiteral("executable")).toString())
            .canonicalFilePath();
    const bool useBuildExecutable =
        !canonicalBuildExecutable.isEmpty() &&
        canonicalBuildExecutable == QFileInfo(executable).canonicalFilePath();
    if (buildDirectory.isEmpty() && useBuildExecutable)
      buildDirectory = findBuildDirectoryForExecutable(executable);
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
      GuiProcessControl::prepareForLaunch(builder);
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
    GuiProcessEnvironment::prepareForExecutable(
        environment, QCoreApplication::applicationDirPath(),
        GuiPaths::currentPlatformBuildName());
    if (previewOnly)
      return DpsimCppExamplePreviewRunner::run(
          entry, target, executable, symbolDir, buildDirectory,
          useBuildExecutable, stopRequested);

    const QString requestedRunDirectory =
        configuration.value(QStringLiteral("_runDirectory")).toString();
    const QString runDirectory =
        requestedRunDirectory.isEmpty()
            ? QDir(GuiPaths::appDataDirectory())
                  .filePath(QStringLiteral("cxx-runs/%1-%2")
                                .arg(target, QUuid::createUuid().toString(
                                                 QUuid::WithoutBraces)))
            : QFileInfo(requestedRunDirectory).absoluteFilePath();
    if (!QDir().mkpath(runDirectory))
      throw std::runtime_error(
          "Could not create an isolated run directory for the C++ example.");

    QProcess child;
    child.setProcessEnvironment(environment);
    child.setProgram(executable);
    child.setArguments(runArguments);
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
    const auto drainChildOutput = [&]() {
      childOutput.append(child.readAll());
    };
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
    return completed;
  }
  throw std::invalid_argument("Unsupported external C++ example request.");
}

} // namespace DpsimCppExampleRunner
