#include "GuiController.h"
#include "DpsimEmt3CaseGenerator.h"
#include "DpsimPowerFlow.h"
#include "ComponentGeometry.h"
#include "GuiPaths.h"
#include "GuiZipArchive.h"
#include "NetworkValidator.h"
#include "SimulationErrorDetails.h"

#include <QBuffer>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QPageSize>
#include <QPainter>
#include <QPair>
#include <QPdfWriter>
#include <QPointF>
#include <QPointer>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QSettings>
#include <QSizeF>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTextStream>
#include <QTimer>
#include <QUndoCommand>
#include <QUuid>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QtConcurrent/QtConcurrentRun>

#include <algorithm>
#include <cmath>
#include <exception>
#include <limits>
#include <memory>
#include <utility>

namespace {
constexpr int CurrentProjectSchemaVersion = 4;
constexpr int FirstProjectSchemaVersion = 1;
constexpr quint32 MaximumEmbeddedArtifactBytes = 128u * 1024u * 1024u;
constexpr quint64 MaximumEmbeddedProjectBytes = 256ull * 1024ull * 1024ull;
constexpr qint64 MaximumProjectFileBytes = 512ll * 1024ll * 1024ll;
const QString ProjectFormatId = QStringLiteral("org.dpsim.gui.project");

QString cppExampleSourcePath(const QString &relativeSource) {
  const QDir sourceRoot(QDir(QStringLiteral(DPSIM_GUI_DATA_DIR))
                            .absoluteFilePath(QStringLiteral("../..")));
  const QString buildPath =
      QFileInfo(sourceRoot.absoluteFilePath(relativeSource)).canonicalFilePath();
  if (!buildPath.isEmpty())
    return buildPath;

  const QString sourcePrefix = QStringLiteral("dpsim/examples/cxx/");
  if (!relativeSource.startsWith(sourcePrefix))
    return {};
  const QString sourceSuffix = relativeSource.mid(sourcePrefix.size());
#ifdef Q_OS_MACOS
  const QDir installedRoot(
      QDir(QCoreApplication::applicationDirPath())
          .absoluteFilePath(QStringLiteral("../Resources/dpsim/cxx")));
#else
  const QDir installedRoot(
      QDir(QCoreApplication::applicationDirPath())
          .absoluteFilePath(QStringLiteral(DPSIM_GUI_INSTALL_DATADIR_FROM_BINDIR) +
                            QStringLiteral("/cxx")));
#endif
  return QFileInfo(installedRoot.absoluteFilePath(sourceSuffix))
      .canonicalFilePath();
}

bool isDpsimSourceRoot(const QString &path) {
  const QDir root(path);
  return QFileInfo(root.filePath(QStringLiteral("CMakeLists.txt"))).isFile() &&
         QFileInfo(root.filePath(
                       QStringLiteral("dpsim/examples/cxx/CMakeLists.txt")))
             .isFile();
}

QString findDpsimBuildDirectory(const QString &sourceRootPath) {
  const QString canonicalRoot = QFileInfo(sourceRootPath).canonicalFilePath();
  if (canonicalRoot.isEmpty())
    return {};
  QStringList candidates;
  const QString compiledBuild = QStringLiteral(DPSIM_GUI_BUILD_DIR);
  if (QFileInfo(QDir(compiledBuild).filePath(QStringLiteral("CMakeCache.txt")))
          .isFile())
    candidates.push_back(compiledBuild);
  const QDir root(canonicalRoot);
  for (const QString &directoryName :
       root.entryList(QStringList{QStringLiteral("build*")}, QDir::Dirs,
                      QDir::Name))
    candidates.push_back(root.filePath(directoryName));
  candidates.removeDuplicates();
  std::stable_sort(candidates.begin(), candidates.end(),
                   [](const QString &left, const QString &right) {
                     const bool leftPreferred =
                         left.endsWith(QStringLiteral("build-macos-gui"));
                     const bool rightPreferred =
                         right.endsWith(QStringLiteral("build-macos-gui"));
                     return leftPreferred && !rightPreferred;
                   });
  const QRegularExpression sourceDirectoryExpression(
      QStringLiteral("CMAKE_HOME_DIRECTORY:[^=]*=(.+)"));
  for (const QString &candidate : candidates) {
    QFile cache(QDir(candidate).filePath(QStringLiteral("CMakeCache.txt")));
    if (!cache.open(QIODevice::ReadOnly | QIODevice::Text))
      continue;
    const QByteArray contents = cache.readAll();
    const QRegularExpressionMatch sourceMatch =
        sourceDirectoryExpression.match(QString::fromUtf8(contents));
    if (!sourceMatch.hasMatch() ||
        QFileInfo(sourceMatch.captured(1).trimmed()).canonicalFilePath() !=
            canonicalRoot ||
        !QRegularExpression(QStringLiteral(
                                "DPSIM_BUILD_EXAMPLES:(BOOL|UNINITIALIZED)=ON"))
             .match(QString::fromUtf8(contents))
             .hasMatch())
      continue;
    return QFileInfo(candidate).canonicalFilePath();
  }
  return {};
}

QVariantMap importedCppRegistration(const QString &sourceRootPath,
                                    const QString &sourcePath,
                                    const QString &originalSourcePath = {}) {
  const QFileInfo sourceInfo(sourcePath);
  const QString buildDirectory =
      findDpsimBuildDirectory(sourceRootPath);
  if (!sourceInfo.isFile() || buildDirectory.isEmpty())
    return {};
  QString targetSuffix = sourceInfo.completeBaseName();
  targetSuffix.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_]+")),
                       QStringLiteral("_"));
  targetSuffix.remove(QRegularExpression(QStringLiteral("^_+|_+$")));
  if (targetSuffix.isEmpty())
    targetSuffix = QStringLiteral("Example");
  const QString targetName = QStringLiteral("Imported_%1").arg(targetSuffix);
  QFile sourceFile(sourcePath);
  if (!sourceFile.open(QIODevice::ReadOnly))
    return {};
  const QByteArray source = sourceFile.readAll();
  const bool hasTopology =
      QRegularExpression(QStringLiteral("(\\.|->)\\s*setSystem\\s*\\("))
          .match(QString::fromUtf8(source))
          .hasMatch();
  if (!hasTopology)
    return {};
  const QString fileName = sourceInfo.fileName();
  return {{QStringLiteral("id"), QStringLiteral("cpp-%1").arg(targetName)},
          {QStringLiteral("name"), targetName},
          {QStringLiteral("target"), targetName},
          {QStringLiteral("source"),
           QStringLiteral("dpsim/examples/cxx/Imported/") + fileName},
          {QStringLiteral("sourcePath"), sourceInfo.canonicalFilePath()},
          {QStringLiteral("originalSourcePath"), originalSourcePath},
          {QStringLiteral("sourceRoot"),
           QFileInfo(sourceRootPath).canonicalFilePath()},
          {QStringLiteral("buildDirectory"), buildDirectory},
          {QStringLiteral("executable"),
           QDir(buildDirectory).filePath(
               QStringLiteral("dpsim/examples/cxx/Imported/") + targetName)},
          {QStringLiteral("hasSystemTopology"), true},
          {QStringLiteral("modes"), QStringList{QStringLiteral("As authored")}},
          {QStringLiteral("pickerVisible"), false},
          {QStringLiteral("executionKind"), QStringLiteral("standalone-cxx")}};
}

bool writeTextFileAtomically(const QString &path, const QByteArray &contents,
                             QString *error) {
  QSaveFile file(path);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Text) ||
      file.write(contents) != contents.size() || !file.commit()) {
    if (error)
      *error = file.errorString();
    return false;
  }
  return true;
}

bool integrateCppExportIntoDpsim(const QString &sourceRootPath,
                                 const QString &exportPath,
                                 const QByteArray &source,
                                 QVariantMap *registration, QString *error) {
  const QDir sourceRoot(sourceRootPath);
  const QString cxxDirectory =
      sourceRoot.absoluteFilePath(QStringLiteral("dpsim/examples/cxx"));
  const QString parentCmakePath =
      QDir(cxxDirectory).absoluteFilePath(QStringLiteral("CMakeLists.txt"));
  QFile parentCmake(parentCmakePath);
  if (!parentCmake.open(QIODevice::ReadOnly | QIODevice::Text)) {
    if (error)
      *error = QStringLiteral("DPsim source examples were not found at %1.")
                   .arg(cxxDirectory);
    return false;
  }
  const QString buildDirectory =
      findDpsimBuildDirectory(sourceRoot.absolutePath());
  if (buildDirectory.isEmpty()) {
    if (error)
      *error = QStringLiteral(
          "No configured DPsim build with examples enabled was found for %1.")
                   .arg(sourceRoot.absolutePath());
    return false;
  }
  QByteArray parentContents = parentCmake.readAll();

  const QFileInfo exportInfo(exportPath);
  const QString fileName = exportInfo.fileName();
  if (fileName.isEmpty() ||
      fileName.contains(QRegularExpression(QStringLiteral("[\";\\\\\\r\\n]")))) {
    if (error)
      *error = QStringLiteral(
          "Choose a .cpp filename without quotes, semicolons, or line breaks.");
    return false;
  }
  QString targetSuffix = exportInfo.completeBaseName();
  targetSuffix.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_]+")),
                       QStringLiteral("_"));
  targetSuffix.remove(QRegularExpression(QStringLiteral("^_+|_+$")));
  if (targetSuffix.isEmpty())
    targetSuffix = QStringLiteral("Example");
  const QString targetName = QStringLiteral("Imported_%1").arg(targetSuffix);

  const QString importedDirectory =
      QDir(cxxDirectory).absoluteFilePath(QStringLiteral("Imported"));
  if (!QDir().mkpath(importedDirectory)) {
    if (error)
      *error = QStringLiteral("Could not create %1.").arg(importedDirectory);
    return false;
  }
  const QString importedSourcePath =
      QDir(importedDirectory).absoluteFilePath(fileName);
  const QString importedCmakePath =
      QDir(importedDirectory).absoluteFilePath(QStringLiteral("CMakeLists.txt"));

  QByteArray importedContents;
  QFile importedCmake(importedCmakePath);
  if (importedCmake.exists()) {
    if (!importedCmake.open(QIODevice::ReadOnly | QIODevice::Text)) {
      if (error)
        *error = QStringLiteral("Could not read %1.").arg(importedCmakePath);
      return false;
    }
    importedContents = importedCmake.readAll();
  } else {
    importedContents = QByteArrayLiteral(
        "# C++ examples exported from DPsim Power System Studio.\n");
  }

  const QString targetMarker =
      QStringLiteral("# DPsim GUI imported target: %1").arg(targetName);
  const int existingEntry = importedContents.indexOf(targetMarker.toUtf8());
  if (existingEntry >= 0) {
    const int nextMarker = importedContents.indexOf(
        QByteArrayLiteral("\n# DPsim GUI imported target: "), existingEntry + 1);
    const int end = nextMarker >= 0 ? nextMarker + 1 : importedContents.size();
    const QByteArray oldEntry = importedContents.mid(existingEntry, end - existingEntry);
    if (!oldEntry.contains(QStringLiteral("\"%1\"").arg(fileName).toUtf8())) {
      if (error)
        *error = QStringLiteral(
                     "The name %1 is already used by a different imported example.")
                     .arg(targetName);
      return false;
    }
    importedContents.remove(existingEntry, end - existingEntry);
  }
  if (!importedContents.isEmpty() && !importedContents.endsWith('\n'))
    importedContents.append('\n');
  importedContents += QStringLiteral(
      "%1\nadd_executable(%2 \"%3\")\ntarget_link_libraries(%2 PRIVATE dpsim)\n"
      "target_include_directories(%2 PRIVATE ${DPSIM_INCLUDE_DIRS})\n"
      "target_compile_options(%2 PRIVATE ${DPSIM_CXX_FLAGS})\n"
      "set_property(TARGET %2 PROPERTY DPSIM_GUI_SOURCE \"Imported/%3\")\n"
      "list(APPEND DPSIM_GUI_CXX_TARGETS %2)\n"
      "set(DPSIM_GUI_CXX_TARGETS ${DPSIM_GUI_CXX_TARGETS} PARENT_SCOPE)\n")
                          .arg(targetMarker, targetName, fileName)
                          .toUtf8();

  if (!parentContents.contains(QByteArrayLiteral("add_subdirectory(Imported)"))) {
    const QByteArray anchor = QByteArrayLiteral("add_subdirectory(signals)");
    const int anchorPosition = parentContents.indexOf(anchor);
    if (anchorPosition >= 0) {
      const int lineEnd = parentContents.indexOf('\n', anchorPosition);
      parentContents.insert(lineEnd < 0 ? parentContents.size() : lineEnd + 1,
                            QByteArrayLiteral("add_subdirectory(Imported)\n"));
    } else {
      // Older DPsim branches do not have a signals subdirectory. Add the
      // imported examples after the existing C++ targets so integration
      // works across the supported source tree layouts.
      if (!parentContents.isEmpty() && !parentContents.endsWith('\n'))
        parentContents.append('\n');
      parentContents.append(QByteArrayLiteral("\nadd_subdirectory(Imported)\n"));
    }
  }

  QString writeError;
  if (!writeTextFileAtomically(importedSourcePath, source, &writeError) ||
      !writeTextFileAtomically(importedCmakePath, importedContents, &writeError) ||
      !writeTextFileAtomically(parentCmakePath, parentContents, &writeError)) {
    if (error)
      *error = QStringLiteral("Could not register the C++ example: %1")
                   .arg(writeError);
    return false;
  }
  if (registration)
    *registration = importedCppRegistration(sourceRootPath,
                                            importedSourcePath, exportPath);
  return true;
}

QVariantMap canvasConfigurationForNetworkCppExport(
    const QVariantMap &network) {
  QVariantMap canvas;
  QVariantList buses = network.value(QStringLiteral("buses")).toList();
  if (buses.isEmpty())
    buses = network.value(QStringLiteral("layoutBuses")).toList();
  if (buses.isEmpty())
    return {};
  canvas.insert(QStringLiteral("buses"), buses);
  canvas.insert(QStringLiteral("frequencyHz"),
                 network.value(QStringLiteral("frequencyHz"), 50.0));
  canvas.insert(QStringLiteral("timeStepSeconds"),
                 network.value(QStringLiteral("timeStepSeconds"), 50e-6));
  canvas.insert(QStringLiteral("simulationTimeSeconds"),
                 network.value(QStringLiteral("simulationTimeSeconds"), 0.1));
  double nominalVoltage = 400.0;
  if (!buses.isEmpty())
    nominalVoltage = buses.first().toMap()
                         .value(QStringLiteral("nominalVoltageV"), nominalVoltage)
                         .toDouble();
  canvas.insert(QStringLiteral("nominalVoltageV"), nominalVoltage);

  QString sourceBus = network.value(QStringLiteral("sourceBus")).toString();
  double sourceVoltage =
      network.value(QStringLiteral("sourceVoltageKv"), nominalVoltage / 1000.0)
          .toDouble() *
      1000.0;
  const QVariantList baseComponents =
      network.value(QStringLiteral("baseComponents")).toList();
  if (sourceBus.isEmpty()) {
    for (const QVariant &value : baseComponents) {
      const QVariantMap component = value.toMap();
      if (component.value(QStringLiteral("kind")).toString() !=
              QStringLiteral("source") ||
          component.value(QStringLiteral("busType")).toString() !=
              QStringLiteral("Slack"))
        continue;
      sourceBus = component.value(QStringLiteral("bus")).toString();
      sourceVoltage = component.value(QStringLiteral("voltageV"),
                                      sourceVoltage).toDouble();
      break;
    }
  }
  if (!sourceBus.isEmpty()) {
    for (const QVariant &value : buses) {
      const QVariantMap bus = value.toMap();
      if (bus.value(QStringLiteral("id")).toString() != sourceBus)
        continue;
      // The C++ generator uses the VD voltage to establish bus voltage bases.
      // CIM carries the solved slack magnitude separately, so export the
      // nominal base here and retain the operating point in the imported CIM
      // data rather than creating inconsistent transformer bases.
      sourceVoltage = bus.value(QStringLiteral("nominalVoltageV"),
                                sourceVoltage)
                          .toDouble();
      break;
    }
  }

  QVariantList components;
  const auto appendComponent = [&components](const QString &id,
                                              const QString &kind,
                                              const QVariantList &connections,
                                              const QVariantMap &parameters) {
    if (id.isEmpty())
      return;
    components.push_back(QVariantMap{
        {QStringLiteral("id"), id},
        {QStringLiteral("kind"), kind},
        {QStringLiteral("terminalCount"), connections.size()},
        {QStringLiteral("connections"), connections},
        {QStringLiteral("parameters"), parameters}});
  };
  if (!sourceBus.isEmpty()) {
    appendComponent(QStringLiteral("grid_reference"),
                    QStringLiteral("network-injection"),
                    QVariantList{sourceBus},
                    {{QStringLiteral("voltageV"), sourceVoltage}});
  }

  QHash<QString, double> busVoltageById;
  for (const QVariant &value : buses) {
    const QVariantMap bus = value.toMap();
    busVoltageById.insert(bus.value(QStringLiteral("id")).toString(),
                          bus.value(QStringLiteral("nominalVoltageV"),
                                    nominalVoltage)
                              .toDouble());
  }
  const auto branchComponents = [&appendComponent, &busVoltageById](
                                    const QVariantList &branches,
                                    const QString &kind) {
    for (const QVariant &value : branches) {
      const QVariantMap branch = value.toMap();
      QVariantMap parameters;
      for (const QString &key :
           {QStringLiteral("resistanceOhm"), QStringLiteral("inductanceH"),
            QStringLiteral("capacitanceF"),
            QStringLiteral("nominalVoltagePrimaryV"),
            QStringLiteral("nominalVoltageSecondaryV"),
            QStringLiteral("ratedPowerVA"), QStringLiteral("ratioAbs"),
            QStringLiteral("phaseShiftRad"),
            QStringLiteral("noLoadCurrentPu"),
            QStringLiteral("noLoadLossPu")})
        if (branch.contains(key))
          parameters.insert(key, branch.value(key));
      if (kind == QStringLiteral("transformer")) {
        const QString fromBus = branch.value(QStringLiteral("from")).toString();
        const QString toBus = branch.value(QStringLiteral("to")).toString();
        const double primary = busVoltageById.value(
            fromBus, branch.value(QStringLiteral("nominalVoltagePrimaryV"),
                                  0.0)
                         .toDouble());
        const double secondary = busVoltageById.value(
            toBus, branch.value(QStringLiteral("nominalVoltageSecondaryV"),
                                primary)
                           .toDouble());
        if (primary > 0.0 && secondary > 0.0) {
          parameters.insert(QStringLiteral("nominalVoltagePrimaryV"), primary);
          parameters.insert(QStringLiteral("nominalVoltageSecondaryV"),
                            secondary);
          parameters.insert(QStringLiteral("ratioAbs"), primary / secondary);
        }
      }
      appendComponent(
          branch.value(QStringLiteral("id")).toString(), kind,
          QVariantList{branch.value(QStringLiteral("from")),
                       branch.value(QStringLiteral("to"))},
          parameters);
    }
  };
  branchComponents(network.value(QStringLiteral("lines")).toList(),
                   QStringLiteral("pi-line"));
  branchComponents(network.value(QStringLiteral("transformers")).toList(),
                   QStringLiteral("transformer"));

  QVariantList loads = network.value(QStringLiteral("loads")).toList();
  for (const QVariant &value : baseComponents) {
    const QVariantMap component = value.toMap();
    if (component.value(QStringLiteral("kind")).toString() ==
            QStringLiteral("load") &&
        !component.value(QStringLiteral("bus")).toString().isEmpty())
      loads.push_back(component);
  }
  for (const QVariant &value : loads) {
    const QVariantMap load = value.toMap();
    const double activePowerW =
        load.value(QStringLiteral("activePowerW"),
                   load.value(QStringLiteral("activePowerKw"),
                              load.value(QStringLiteral("activePowerMw"), 0.0)
                                         .toDouble() *
                                     1000.0))
            .toDouble() *
        (load.contains(QStringLiteral("activePowerW")) ? 1.0 : 1000.0);
    const double reactivePowerVar =
        load.value(QStringLiteral("reactivePowerVar"),
                   load.value(QStringLiteral("reactivePowerKvar"),
                              load.value(QStringLiteral("reactivePowerMvar"),
                                         0.0)
                                      .toDouble() *
                                  1000.0))
            .toDouble() *
        (load.contains(QStringLiteral("reactivePowerVar")) ? 1.0 : 1000.0);
    appendComponent(
        load.value(QStringLiteral("id")).toString(),
        QStringLiteral("pq-load"),
        QVariantList{load.value(QStringLiteral("bus"))},
        {{QStringLiteral("activePowerW"), activePowerW},
         {QStringLiteral("reactivePowerVar"), reactivePowerVar}});
  }

  QVariantList generators = network.value(QStringLiteral("generators")).toList();
  for (const QVariant &value : baseComponents) {
    const QVariantMap component = value.toMap();
    if (component.value(QStringLiteral("kind")).toString() ==
            QStringLiteral("source") &&
        component.value(QStringLiteral("busType")).toString() !=
            QStringLiteral("Slack"))
      generators.push_back(component);
  }
  for (const QVariant &value : generators) {
    const QVariantMap generator = value.toMap();
    const double ratedPowerVA =
        generator.value(QStringLiteral("ratedPowerVA"),
                        generator.value(QStringLiteral("ratedPowerKVA"),
                                        100000.0)
                                .toDouble() *
                            1000.0)
            .toDouble();
    const double activePowerW =
        generator.value(QStringLiteral("activePowerW"),
                        generator.value(QStringLiteral("activePowerKw"), 0.0)
                            .toDouble() *
                            1000.0)
            .toDouble();
    const double reactivePowerVar =
        generator.value(QStringLiteral("reactivePowerVar"),
                        generator.value(QStringLiteral("reactivePowerKvar"), 0.0)
                            .toDouble() *
                            1000.0)
            .toDouble();
    QVariantMap parameters{
        {QStringLiteral("ratedApparentPowerVA"), ratedPowerVA},
        {QStringLiteral("activePowerW"), activePowerW},
        {QStringLiteral("reactivePowerVar"), reactivePowerVar},
        {QStringLiteral("voltageV"),
         generator.value(QStringLiteral("voltageV"), nominalVoltage)},
        {QStringLiteral("powerFlowRole"), QStringLiteral("PV")}};
    appendComponent(generator.value(QStringLiteral("id")).toString(),
                    QStringLiteral("synchronous-generator-ideal"),
                    QVariantList{generator.value(QStringLiteral("bus"))},
                    parameters);
  }

  for (const QVariant &value : network.value(QStringLiteral("shunts")).toList()) {
    const QVariantMap shunt = value.toMap();
    appendComponent(
        shunt.value(QStringLiteral("id")).toString(), QStringLiteral("shunt"),
        QVariantList{shunt.value(QStringLiteral("bus"))},
        {{QStringLiteral("conductanceS"),
          shunt.value(QStringLiteral("conductanceS"), 0.0)},
         {QStringLiteral("susceptanceS"),
          shunt.value(QStringLiteral("susceptanceS"), 0.0)}});
  }
  if (components.isEmpty() || sourceBus.isEmpty())
    return {};
  canvas.insert(QStringLiteral("emt3Components"), components);
  canvas.insert(QStringLiteral("events"), network.value(QStringLiteral("events")));
  return canvas;
}

QVariantMap autoLayoutInputSignature(const QVariantMap &configuration) {
  QVariantMap signature = configuration;
  for (const QString &key :
       {QStringLiteral("diagramPositions"), QStringLiteral("diagramRoutes"),
        QStringLiteral("diagramCanvasWidth"),
        QStringLiteral("diagramCanvasHeight")})
    signature.remove(key);
  for (const QString &key :
       {QStringLiteral("buses"), QStringLiteral("layoutBuses")}) {
    QVariantList buses = signature.value(key).toList();
    for (QVariant &value : buses) {
      QVariantMap bus = value.toMap();
      bus.remove(QStringLiteral("x"));
      bus.remove(QStringLiteral("y"));
      bus.remove(QStringLiteral("rotationDeg"));
      value = bus;
    }
    if (!buses.isEmpty())
      signature.insert(key, buses);
  }
  return signature;
}

QString layoutBusListKey(const QVariantMap &configuration,
                         const QString &templateId) {
  if (templateId == QStringLiteral("ieee9-pf") &&
      !configuration.value(QStringLiteral("layoutBuses")).toList().isEmpty())
    return QStringLiteral("layoutBuses");
  return configuration.value(QStringLiteral("buses")).toList().isEmpty() &&
                 !configuration.value(QStringLiteral("layoutBuses"))
                      .toList()
                      .isEmpty()
             ? QStringLiteral("layoutBuses")
             : QStringLiteral("buses");
}

QString compressedBase64(const QByteArray &bytes) {
  return QString::fromLatin1(qCompress(bytes, 6).toBase64());
}

bool decompressBase64(const QString &encoded, QByteArray *bytes,
                      QString *error) {
  const QByteArray base64 = encoded.toLatin1();
  const QByteArray compressed = QByteArray::fromBase64(base64);
  if (compressed.size() < 4 || compressed.toBase64() != base64) {
    *error =
        QStringLiteral("An embedded result attachment is not valid base64.");
    return false;
  }
  const auto byte = [&compressed](qsizetype index) {
    return static_cast<quint32>(
        static_cast<unsigned char>(compressed.at(index)));
  };
  const quint32 expectedSize =
      (byte(0) << 24) | (byte(1) << 16) | (byte(2) << 8) | byte(3);
  if (expectedSize > MaximumEmbeddedArtifactBytes) {
    *error = QStringLiteral("An embedded result attachment exceeds the "
                            "128 MiB project limit.");
    return false;
  }
  *bytes = qUncompress(compressed);
  if (bytes->size() != static_cast<qsizetype>(expectedSize)) {
    *error = QStringLiteral("An embedded result attachment is truncated or "
                            "corrupt.");
    return false;
  }
  return true;
}

bool supportsMechanicalPowerEvent(const QString &kind) {
  static const QSet<QString> supported{
      QStringLiteral("synchronous-generator-ideal"),
      QStringLiteral("synchronous-generator-transient-stability"),
      QStringLiteral("synchronous-generator-3vbr"),
      QStringLiteral("synchronous-generator-4vbr"),
      QStringLiteral("synchronous-generator-5vbr"),
      QStringLiteral("synchronous-generator-6avbr"),
      QStringLiteral("synchronous-generator-6bvbr"),
      QStringLiteral("synchronous-generator-vbr"),
      QStringLiteral("synchronous-generator-dq-ode"),
      QStringLiteral("synchronous-generator-dq-trapezoidal"),
      QStringLiteral("synchronous-generator-4pcm"),
      QStringLiteral("ssn-synchronous-generator")};
  return supported.contains(kind);
}

QString validateProjectCollections(const QJsonObject &configuration,
                                   const QJsonObject &workspace,
                                   const QJsonObject &appearance) {
  static const QSet<QString> collectionKeys{
      QStringLiteral("baseComponents"), QStringLiteral("buses"),
      QStringLiteral("emt3Components"), QStringLiteral("events"),
      QStringLiteral("extraBuses"),     QStringLiteral("extraLines"),
      QStringLiteral("extraLoads"),     QStringLiteral("extraTransformers"),
      QStringLiteral("generators"),     QStringLiteral("layoutBuses"),
      QStringLiteral("lines"),          QStringLiteral("loads"),
      QStringLiteral("switches"),       QStringLiteral("transformers")};
  for (const QString &key : collectionKeys) {
    if (!configuration.contains(key))
      continue;
    const QJsonValue value = configuration.value(key);
    if (!value.isArray())
      return QStringLiteral("configuration.%1 must be an array.").arg(key);
    const QJsonArray entries = value.toArray();
    QSet<QString> identifiers;
    for (qsizetype index = 0; index < entries.size(); ++index) {
      const QJsonValue entry = entries.at(index);
      if (!entry.isObject())
        return QStringLiteral("configuration.%1[%2] must be an object.")
            .arg(key)
            .arg(index);
      const QJsonObject object = entry.toObject();
      const QJsonValue idValue = object.value(QStringLiteral("id"));
      if (key != QStringLiteral("events") &&
          (!idValue.isString() || idValue.toString().trimmed().isEmpty()))
        return QStringLiteral("configuration.%1[%2].id must be a non-empty "
                              "string.")
            .arg(key)
            .arg(index);
      if (idValue.isString()) {
        const QString id = idValue.toString().trimmed();
        if (!id.isEmpty() && identifiers.contains(id))
          return QStringLiteral("configuration.%1 contains duplicate id "
                                "'%2'.")
              .arg(key, id);
        if (!id.isEmpty())
          identifiers.insert(id);
      }
    }
  }

  for (const QString &key :
       {QStringLiteral("genericTopology"), QStringLiteral("diagramPositions"),
        QStringLiteral("diagramRoutes")}) {
    if (configuration.contains(key) && !configuration.value(key).isObject())
      return QStringLiteral("configuration.%1 must be an object.").arg(key);
  }

  if (workspace.contains(QStringLiteral("plotRuns"))) {
    const QJsonValue runsValue = workspace.value(QStringLiteral("plotRuns"));
    if (!runsValue.isArray())
      return QStringLiteral("workspace.plotRuns must be an array.");
    const QJsonArray runs = runsValue.toArray();
    for (qsizetype index = 0; index < runs.size(); ++index) {
      if (!runs.at(index).isObject())
        return QStringLiteral("workspace.plotRuns[%1] must be an object.")
            .arg(index);
      const QJsonObject run = runs.at(index).toObject();
      if (run.contains(QStringLiteral("embeddedSnapshotZ")) &&
          (!run.value(QStringLiteral("embeddedSnapshotZ")).isString() ||
           run.value(QStringLiteral("embeddedSnapshotZ")).toString().isEmpty()))
        return QStringLiteral(
                   "workspace.plotRuns[%1].embeddedSnapshotZ must be a "
                   "non-empty string.")
            .arg(index);
      if (run.contains(QStringLiteral("embeddedRawFiles")) &&
          !run.value(QStringLiteral("embeddedRawFiles")).isArray())
        return QStringLiteral(
                   "workspace.plotRuns[%1].embeddedRawFiles must be an "
                   "array.")
            .arg(index);
      if (run.contains(QStringLiteral("embeddedRawFiles")) &&
          !run.contains(QStringLiteral("embeddedSnapshotZ")))
        return QStringLiteral(
                   "workspace.plotRuns[%1] has raw result files without an "
                   "embedded plot snapshot.")
            .arg(index);
    }
  }
  if (workspace.contains(QStringLiteral("tiles"))) {
    const QJsonValue tilesValue = workspace.value(QStringLiteral("tiles"));
    if (!tilesValue.isArray())
      return QStringLiteral("workspace.tiles must be an array.");
    const QJsonArray tiles = tilesValue.toArray();
    for (qsizetype index = 0; index < tiles.size(); ++index) {
      if (!tiles.at(index).isObject() && !tiles.at(index).isNull())
        return QStringLiteral("workspace.tiles[%1] must be an object or null.")
            .arg(index);
    }
  }
  if (appearance.contains(QStringLiteral("canvasSymbolStyle"))) {
    const QString style =
        appearance.value(QStringLiteral("canvasSymbolStyle")).toString();
    if (style != QStringLiteral("Rectangle") &&
        style != QStringLiteral("IEC") && style != QStringLiteral("IEEE"))
      return QStringLiteral("appearance.canvasSymbolStyle is unsupported.");
  }
  return {};
}

QStringList modelIdentifiers(const QVariantMap &configuration) {
  QStringList identifiers;
  for (const QString &key :
       {QStringLiteral("emt3Components"), QStringLiteral("buses"),
        QStringLiteral("lines"), QStringLiteral("loads"),
        QStringLiteral("extraLines"), QStringLiteral("extraLoads"),
        QStringLiteral("extraTransformers")}) {
    for (const QVariant &value : configuration.value(key).toList()) {
      const QVariantMap item = value.toMap();
      const QString id = item.value(QStringLiteral("id")).toString();
      if (!id.isEmpty() && !identifiers.contains(id))
        identifiers.push_back(id);
    }
  }
  const QVariantMap topology =
      configuration.value(QStringLiteral("genericTopology")).toMap();
  for (const QString &key :
       {QStringLiteral("buses"), QStringLiteral("components")}) {
    for (const QVariant &value : topology.value(key).toList()) {
      const QString id = value.toMap().value(QStringLiteral("id")).toString();
      if (!id.isEmpty() && !identifiers.contains(id))
        identifiers.push_back(id);
    }
  }
  return identifiers;
}

QString nextId(const QVariantList &entries, const QString &prefix) {
  int candidate = 1;
  for (;;) {
    const QString id = prefix + QString::number(candidate);
    bool exists = false;
    for (const auto &entry : entries)
      if (entry.toMap().value(QStringLiteral("id")).toString() == id) {
        exists = true;
        break;
      }
    if (!exists)
      return id;
    ++candidate;
  }
}

QStringList changedSnapshotPaths(const QVariant &before, const QVariant &after,
                                 const QString &path = QString{}) {
  if (before == after)
    return {};
  if (before.metaType().id() == QMetaType::QVariantMap &&
      after.metaType().id() == QMetaType::QVariantMap) {
    const QVariantMap beforeMap = before.toMap();
    const QVariantMap afterMap = after.toMap();
    QSet<QString> keys;
    for (auto it = beforeMap.cbegin(); it != beforeMap.cend(); ++it)
      keys.insert(it.key());
    for (auto it = afterMap.cbegin(); it != afterMap.cend(); ++it)
      keys.insert(it.key());
    QStringList paths;
    for (const QString &key : keys) {
      if (!beforeMap.contains(key) || !afterMap.contains(key))
        return {path + QLatin1Char('.') + key + QStringLiteral("[structure]")};
      paths.append(changedSnapshotPaths(
          beforeMap.value(key), afterMap.value(key),
          path.isEmpty() ? key : path + QLatin1Char('.') + key));
      if (paths.size() > 1)
        return paths;
    }
    return paths;
  }
  if (before.metaType().id() == QMetaType::QVariantList &&
      after.metaType().id() == QMetaType::QVariantList) {
    const QVariantList beforeList = before.toList();
    const QVariantList afterList = after.toList();
    if (beforeList.size() != afterList.size())
      return {path + QStringLiteral("[structure]")};
    QStringList paths;
    for (qsizetype i = 0; i < beforeList.size(); ++i) {
      const QVariantMap item = beforeList[i].toMap();
      const QString id = item.value(QStringLiteral("id")).toString();
      const QString itemPath = path + QLatin1Char('[') +
                               (id.isEmpty() ? QString::number(i) : id) +
                               QLatin1Char(']');
      paths.append(changedSnapshotPaths(beforeList[i], afterList[i], itemPath));
      if (paths.size() > 1)
        return paths;
    }
    return paths;
  }
  return {path};
}

void annotateRenderedOrientations(QVariantMap &positions,
                                  const QVariantMap &configuration,
                                  double canvasWidth, double canvasHeight) {
  QMap<QString, QVariantMap> components;
  const auto collect = [&components](const QVariantList &items,
                                     const QString &kind = QString()) {
    for (const QVariant &value : items) {
      QVariantMap item = value.toMap();
      if (!item.contains(QStringLiteral("kind")) && !kind.isEmpty())
        item.insert(QStringLiteral("kind"), kind);
      const QVariantList connections =
          item.value(QStringLiteral("connections")).toList();
      if (item.value(QStringLiteral("from")).toString().isEmpty() &&
          connections.size() > 1)
        item.insert(QStringLiteral("from"), connections[0].toString());
      if (item.value(QStringLiteral("to")).toString().isEmpty() &&
          connections.size() > 1)
        item.insert(QStringLiteral("to"), connections[1].toString());
      if (item.value(QStringLiteral("bus")).toString().isEmpty() &&
          connections.size() == 1)
        item.insert(QStringLiteral("bus"), connections.front().toString());
      const QString id = item.value(QStringLiteral("id")).toString();
      if (!id.isEmpty())
        components.insert(id, item);
    }
  };
  collect(configuration.value(QStringLiteral("baseComponents")).toList());
  collect(configuration.value(QStringLiteral("emt3Components")).toList(),
          QStringLiteral("component"));
  collect(configuration.value(QStringLiteral("lines")).toList(),
          QStringLiteral("line"));
  collect(configuration.value(QStringLiteral("transformers")).toList(),
          QStringLiteral("transformer"));
  collect(configuration.value(QStringLiteral("generators")).toList(),
          QStringLiteral("generator"));
  collect(configuration.value(QStringLiteral("loads")).toList(),
          QStringLiteral("load"));
  collect(configuration.value(QStringLiteral("extraLines")).toList(),
          QStringLiteral("line"));
  collect(configuration.value(QStringLiteral("extraTransformers")).toList(),
          QStringLiteral("transformer"));
  collect(configuration.value(QStringLiteral("extraLoads")).toList(),
          QStringLiteral("load"));

  QMap<QString, QPointF> busCenters;
  for (auto it = positions.cbegin(); it != positions.cend(); ++it) {
    if (!it.key().startsWith(QStringLiteral("bus:")))
      continue;
    const QVariantMap point = it.value().toMap();
    busCenters.insert(it.key().mid(4),
                      QPointF(point.value(QStringLiteral("x")).toDouble(),
                              point.value(QStringLiteral("y")).toDouble()));
  }
  struct BusAxisEvidence {
    double xx = 0.0;
    double xy = 0.0;
    double yy = 0.0;
  };
  QMap<QString, BusAxisEvidence> busAxes;
  const auto busPoint = [&busCenters](const QString &id) {
    const auto found = busCenters.constFind(id);
    return found == busCenters.cend() ? QPointF(0.5, 0.5) : found.value();
  };
  for (auto it = components.cbegin(); it != components.cend(); ++it) {
    const QVariantMap component = it.value();
    const QString fromId = component.value(QStringLiteral("from")).toString();
    const QString toId = component.value(QStringLiteral("to")).toString();
    const QString busId = component.value(QStringLiteral("bus")).toString();
    const QString kind = component.value(QStringLiteral("kind")).toString();
    const bool oneTerminal =
        !busId.isEmpty() || kind == QStringLiteral("load") ||
        kind == QStringLiteral("generator") || kind == QStringLiteral("source");
    if (!oneTerminal && !fromId.isEmpty() && !toId.isEmpty()) {
      const QPointF from = busPoint(fromId);
      const QPointF to = busPoint(toId);
      const double dx = (to.x() - from.x()) * canvasWidth;
      const double dy = (to.y() - from.y()) * canvasHeight;
      busAxes[fromId].xx += dx * dx;
      busAxes[fromId].xy += dx * dy;
      busAxes[fromId].yy += dy * dy;
      busAxes[toId].xx += dx * dx;
      busAxes[toId].xy += dx * dy;
      busAxes[toId].yy += dy * dy;
    }

    QVariantMap point =
        positions.value(QStringLiteral("component:") + it.key()).toMap();
    if (point.isEmpty())
      continue;
    bool verticalBranch = false;
    if (oneTerminal) {
      QString attachedBus = busId;
      if (attachedBus.isEmpty())
        attachedBus =
            configuration.value(QStringLiteral("sourceBus")).toString();
      const QPointF center(point.value(QStringLiteral("x")).toDouble(),
                           point.value(QStringLiteral("y")).toDouble());
      const QPointF bus = busPoint(attachedBus);
      verticalBranch = std::abs((bus.y() - center.y()) * canvasHeight) >
                       std::abs((bus.x() - center.x()) * canvasWidth);
    } else {
      const QPointF from = busPoint(fromId);
      const QPointF to = busPoint(toId);
      verticalBranch = std::abs((to.y() - from.y()) * canvasHeight) >
                       std::abs((to.x() - from.x()) * canvasWidth);
    }
    const bool symbolVertical =
        kind == QStringLiteral("source") || kind == QStringLiteral("generator");
    point.insert(QStringLiteral("rotationDeg"),
                 verticalBranch == symbolVertical ? 0 : 90);
    positions.insert(QStringLiteral("component:") + it.key(), point);
  }

  for (auto it = busAxes.cbegin(); it != busAxes.cend(); ++it) {
    const double angle = 0.5 * std::atan2(2.0 * it->xy, it->xx - it->yy);
    const bool branchHorizontal =
        std::abs(std::cos(angle)) >= std::abs(std::sin(angle));
    QVariantMap point =
        positions.value(QStringLiteral("bus:") + it.key()).toMap();
    if (!point.isEmpty()) {
      // Orient the busbar across the dominant branch flow so the wires
      // pass through the bar and attach at the midpoint of its long edges.
      point.insert(QStringLiteral("rotationDeg"), branchHorizontal ? 90 : 0);
      positions.insert(QStringLiteral("bus:") + it.key(), point);
    }
  }
}

QString undoMergeKey(const QVariantMap &before, const QVariantMap &after) {
  const QStringList paths = changedSnapshotPaths(before, after);
  if (paths.size() != 1 ||
      paths.first().contains(QStringLiteral("[structure]")))
    return {};
  return paths.first();
}

QString networkLibraryCategory(const QString &templateId) {
  return templateId == QStringLiteral("cim-import")
             ? QStringLiteral("Imported Networks")
             : QStringLiteral("My Networks");
}

void rememberNetworkLibraryProject(const QString &path,
                                   const QString &templateId,
                                   const QVariantMap &configuration) {
  if (path.isEmpty() || templateId.isEmpty())
    return;
  QSettings settings;
  QVariantList projects =
      settings.value(QStringLiteral("networkLibrary/projects")).toList();
  QVariantMap record;
  for (const QVariant &value : std::as_const(projects)) {
    const QVariantMap existing = value.toMap();
    if (existing.value(QStringLiteral("path")).toString() == path) {
      record = existing;
      break;
    }
  }
  record.insert(QStringLiteral("path"), path);
  record.insert(QStringLiteral("templateId"), templateId);
  record.insert(QStringLiteral("category"), networkLibraryCategory(templateId));
  record.insert(QStringLiteral("name"), QFileInfo(path).completeBaseName());
  QVariantList buses = configuration.value(QStringLiteral("buses")).toList();
  if (buses.isEmpty())
    buses = configuration.value(QStringLiteral("layoutBuses")).toList();
  int componentCount = 0;
  for (const QString &key :
       {QStringLiteral("lines"), QStringLiteral("transformers"),
        QStringLiteral("loads"), QStringLiteral("generators"),
        QStringLiteral("currentSources"), QStringLiteral("resistors"),
        QStringLiteral("shunts"), QStringLiteral("switches"),
        QStringLiteral("passives"), QStringLiteral("emt3Components")})
    componentCount += configuration.value(key).toList().size();
  if (componentCount == 0)
    componentCount =
        configuration.value(QStringLiteral("baseComponents")).toList().size();
  record.insert(QStringLiteral("busCount"), buses.size());
  record.insert(QStringLiteral("componentCount"), componentCount);
  record.insert(QStringLiteral("previewBuses"), buses);
  record.insert(QStringLiteral("previewLines"),
                configuration.value(QStringLiteral("lines")));
  record.insert(QStringLiteral("previewTransformers"),
                configuration.value(QStringLiteral("transformers")));
  record.remove(QStringLiteral("configuration"));
  if (!record.contains(QStringLiteral("validatedModes")))
    record.insert(QStringLiteral("validatedModes"), QStringList{});
  if (!record.contains(QStringLiteral("validationStatus")))
    record.insert(QStringLiteral("validationStatus"),
                  QStringLiteral("Not run"));
  projects.erase(
      std::remove_if(
          projects.begin(), projects.end(),
          [&path](const QVariant &value) {
            return value.toMap().value(QStringLiteral("path")).toString() ==
                   path;
          }),
      projects.end());
  projects.prepend(record);
  while (projects.size() > 50)
    projects.removeLast();
  settings.setValue(QStringLiteral("networkLibrary/projects"), projects);
}

void rememberNetworkLibraryValidation(const QString &path,
                                      const QString &templateId,
                                      const QString &mode,
                                      const QString &status) {
  QSettings settings;
  const QString key = path.isEmpty() ? templateId : path;
  if (key.isEmpty())
    return;
  QVariantMap validation =
      settings.value(QStringLiteral("networkLibrary/validation/") + key)
          .toMap();
  QStringList modes =
      validation.value(QStringLiteral("validatedModes")).toStringList();
  if (!mode.isEmpty() && status == QStringLiteral("Validated") &&
      !modes.contains(mode))
    modes.push_back(mode);
  validation.insert(QStringLiteral("validatedModes"), modes);
  validation.insert(QStringLiteral("lastMode"), mode);
  validation.insert(QStringLiteral("lastStatus"), status);
  validation.insert(QStringLiteral("checkedAt"),
                    QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
  settings.setValue(QStringLiteral("networkLibrary/validation/") + key,
                    validation);
  if (path.isEmpty())
    return;
  QVariantList projects =
      settings.value(QStringLiteral("networkLibrary/projects")).toList();
  for (QVariant &value : projects) {
    QVariantMap record = value.toMap();
    if (record.value(QStringLiteral("path")).toString() != path)
      continue;
    record.insert(QStringLiteral("validatedModes"), modes);
    record.insert(QStringLiteral("validationStatus"), status);
    record.insert(QStringLiteral("lastValidatedMode"), mode);
    value = record;
    break;
  }
  settings.setValue(QStringLiteral("networkLibrary/projects"), projects);
}

QVariantMap graphvizInputForTemplate(const QString &templateId,
                                     const QVariantMap &configuration) {
  if (!templateId.startsWith(QStringLiteral("cpp-")))
    return configuration;
  QVariantMap input = configuration;
  const QVariantMap topology =
      configuration.value(QStringLiteral("genericTopology")).toMap();
  input.insert(QStringLiteral("buses"),
               topology.value(QStringLiteral("buses")));
  input.insert(QStringLiteral("baseComponents"),
               topology.value(QStringLiteral("components")));
  return input;
}

void applyRenderedCppLayout(QVariantMap &configuration,
                            const QVariantMap &rendered) {
  QVariantMap topology =
      configuration.value(QStringLiteral("genericTopology")).toMap();
  QVariantMap positions = rendered.value(QStringLiteral("positions")).toMap();
  QVariantList buses = topology.value(QStringLiteral("buses")).toList();
  for (QVariant &value : buses) {
    QVariantMap bus = value.toMap();
    const QString key =
        QStringLiteral("bus:") + bus.value(QStringLiteral("id")).toString();
    if (!positions.contains(key))
      continue;
    const QVariantMap point = positions.take(key).toMap();
    for (const QString &field :
         {QStringLiteral("x"), QStringLiteral("y"),
          QStringLiteral("rotationDeg"), QStringLiteral("busbarLength")})
      if (point.contains(field))
        bus.insert(field, point.value(field));
    value = bus;
  }
  QVariantList components =
      topology.value(QStringLiteral("components")).toList();
  const QVariantMap connectionPorts =
      rendered.value(QStringLiteral("connectionPorts")).toMap();
  for (QVariant &value : components) {
    QVariantMap component = value.toMap();
    const QString key = QStringLiteral("component:") +
                        component.value(QStringLiteral("id")).toString();
    if (!positions.contains(key))
      continue;
    const QVariantMap point = positions.value(key).toMap();
    for (const QString &field : {QStringLiteral("x"), QStringLiteral("y"),
                                 QStringLiteral("rotationDeg")})
      if (point.contains(field))
        component.insert(field, point.value(field));
    const QString id = component.value(QStringLiteral("id")).toString();
    const QString from = component.value(QStringLiteral("from")).toString();
    const QString to = component.value(QStringLiteral("to")).toString();
    const QString bus = component.value(QStringLiteral("bus")).toString();
    const auto applyPort = [&](const QString &busId,
                               const QString &busPortField,
                               const QString &componentPortField) {
      const QVariantMap ports =
          connectionPorts.value(id + QLatin1Char('|') + busId).toMap();
      if (ports.isEmpty())
        return;
      component.insert(busPortField, ports.value(QStringLiteral("busPort")));
      component.insert(componentPortField,
                       ports.value(QStringLiteral("componentPort")));
    };
    if (!from.isEmpty() && !to.isEmpty()) {
      applyPort(from, QStringLiteral("fromBusPort"),
                QStringLiteral("fromComponentPortSide"));
      applyPort(to, QStringLiteral("toBusPort"),
                QStringLiteral("toComponentPortSide"));
    } else if (!bus.isEmpty()) {
      applyPort(bus, QStringLiteral("busPort"),
                QStringLiteral("componentPortSide"));
    }
    value = component;
  }
  topology.insert(QStringLiteral("buses"), buses);
  topology.insert(QStringLiteral("components"), components);
  // Store the shortest chosen terminal/side assignments, then let the canvas
  // draw those ports live. Reusing the precomputed polylines here makes the
  // first post-layout frame disagree with the correct live redraw after drag.
  topology.insert(QStringLiteral("routes"),
                  rendered.value(QStringLiteral("routes")));
  topology.insert(QStringLiteral("connectionPorts"), connectionPorts);
  topology.insert(QStringLiteral("routesUseIecPorts"), false);
  topology.insert(QStringLiteral("canvasWidth"),
                  rendered.value(QStringLiteral("canvasWidth")));
  topology.insert(QStringLiteral("canvasHeight"),
                  rendered.value(QStringLiteral("canvasHeight")));
  configuration.insert(QStringLiteral("genericTopology"), topology);
}

void clearCppLayoutConnectionPorts(QVariantMap &topology) {
  topology.insert(QStringLiteral("connectionPorts"), QVariantMap{});
  QVariantList components =
      topology.value(QStringLiteral("components")).toList();
  for (QVariant &value : components) {
    QVariantMap component = value.toMap();
    for (const QString &field :
         {QStringLiteral("busPort"), QStringLiteral("fromBusPort"),
          QStringLiteral("toBusPort"), QStringLiteral("componentPortSide"),
          QStringLiteral("fromComponentPortSide"),
          QStringLiteral("toComponentPortSide")})
      component.remove(field);
    value = component;
  }
  topology.insert(QStringLiteral("components"), components);
}
} // namespace

class SnapshotUndoCommand final : public QUndoCommand {
public:
  SnapshotUndoCommand(GuiController *controller, QVariantMap before,
                      QVariantMap after, QString mergeKey, quint64 mergeEpoch)
      : QUndoCommand(mergeKey.isEmpty()
                         ? QStringLiteral("Edit network")
                         : QStringLiteral("Edit %1").arg(mergeKey)),
        m_controller(controller), m_before(std::move(before)),
        m_after(std::move(after)), m_mergeKey(std::move(mergeKey)),
        m_mergeEpoch(mergeEpoch) {
    m_mergeTimer.start();
  }

  int id() const override { return 1; }

  bool mergeWith(const QUndoCommand *command) override {
    const auto *other = dynamic_cast<const SnapshotUndoCommand *>(command);
    if (!other || m_mergeKey.isEmpty() || other->m_mergeKey != m_mergeKey ||
        other->m_controller != m_controller ||
        other->m_mergeEpoch != m_mergeEpoch || m_mergeTimer.elapsed() > 1500)
      return false;
    m_after = other->m_after;
    m_mergeTimer.restart();
    setText(QStringLiteral("Edit %1").arg(m_mergeKey));
    return true;
  }

  void undo() override {
    if (m_controller)
      m_controller->restoreUndoSnapshot(m_before);
  }

  void redo() override {
    if (m_firstRedo) {
      m_firstRedo = false;
      return;
    }
    if (m_controller)
      m_controller->restoreUndoSnapshot(m_after);
  }

private:
  QPointer<GuiController> m_controller;
  QVariantMap m_before;
  QVariantMap m_after;
  QString m_mergeKey;
  quint64 m_mergeEpoch = 0;
  QElapsedTimer m_mergeTimer;
  bool m_firstRedo = true;
};

GuiController::GuiController(QObject *parent) : QObject(parent) {
  QString appDataDirectory =
      QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
  if (appDataDirectory.isEmpty())
    appDataDirectory =
        QDir::homePath() + QStringLiteral("/.local/share/dpsim-gui");
  m_recoverySnapshotPath =
      QDir(appDataDirectory)
          .filePath(QStringLiteral("recovery/unsaved-project.sim"));
  m_recoveryAvailable = QFileInfo::exists(m_recoverySnapshotPath);
  m_recoveryDecisionMade = !m_recoveryAvailable;
  QSettings settings;
  QString sourceRootPath =
      settings.value(QStringLiteral("integration/dpsimSourceRoot")).toString();
  if (sourceRootPath.isEmpty())
    sourceRootPath = qEnvironmentVariable("DPSIM_SOURCE_DIR");
  if (sourceRootPath.isEmpty())
    sourceRootPath =
        QDir(QStringLiteral(DPSIM_GUI_DATA_DIR))
            .absoluteFilePath(QStringLiteral("../.."));
  if (!isDpsimSourceRoot(sourceRootPath))
    sourceRootPath =
        QDir(QStringLiteral(DPSIM_GUI_DATA_DIR))
            .absoluteFilePath(QStringLiteral("../.."));
  m_dpsimSourceRoot = QFileInfo(sourceRootPath).canonicalFilePath();
  if (!m_dpsimSourceRoot.isEmpty())
    loadIntegratedCppExamples();
  m_loggingOptions = {
      {QStringLiteral("busVoltages"),
       settings.value(QStringLiteral("logging/busVoltages"), true)},
      {QStringLiteral("componentCurrents"),
       settings.value(QStringLiteral("logging/componentCurrents"), true)},
      {QStringLiteral("power"),
       settings.value(QStringLiteral("logging/power"), true)},
      {QStringLiteral("deviceState"),
       settings.value(QStringLiteral("logging/deviceState"), true)},
      {QStringLiteral("controllerStates"),
       settings.value(QStringLiteral("logging/controllerStates"), false)},
      {QStringLiteral("voltageRms"),
       settings.value(QStringLiteral("logging/voltageRms"), true)},
      {QStringLiteral("voltagePhases"),
       settings.value(QStringLiteral("logging/voltagePhases"), true)},
      {QStringLiteral("currentRms"),
       settings.value(QStringLiteral("logging/currentRms"), false)},
      {QStringLiteral("currentPhases"),
       settings.value(QStringLiteral("logging/currentPhases"), false)}};
  for (const auto &parentAndChildren :
       {qMakePair(QStringLiteral("busVoltages"),
                  QStringList{QStringLiteral("voltageRms"),
                              QStringLiteral("voltagePhases")}),
        qMakePair(QStringLiteral("componentCurrents"),
                  QStringList{QStringLiteral("currentRms"),
                              QStringLiteral("currentPhases")})}) {
    if (m_loggingOptions.value(parentAndChildren.first).toBool())
      continue;
    for (const QString &child : parentAndChildren.second) {
      m_loggingOptions.insert(child, false);
      settings.setValue(QStringLiteral("logging/") + child, false);
    }
  }
  const double storedFontScale =
      settings.value(QStringLiteral("canvas/fontScale"), 1.0).toDouble();
  const double storedBlockScale =
      settings.value(QStringLiteral("canvas/blockScale"), 1.0).toDouble();
  if (std::isfinite(storedFontScale))
    m_canvasFontScale = std::clamp(storedFontScale, 0.75, 1.5);
  if (std::isfinite(storedBlockScale))
    m_blockSizeScale = std::clamp(storedBlockScale, 0.75, 1.5);
  const QString storedSymbolStyle =
      settings.value(QStringLiteral("canvas/symbolStyle"), m_symbolStyle)
          .toString();
  if (storedSymbolStyle == QStringLiteral("Rectangle"))
    m_symbolStyle = storedSymbolStyle;
  else if (storedSymbolStyle == QStringLiteral("IEC") ||
           storedSymbolStyle == QStringLiteral("IEEE"))
    m_symbolStyle = QStringLiteral("IEC");
  const auto invalidate = [this]() { invalidateResults(); };
  connect(this, &GuiController::modeChanged, this, invalidate);
  connect(this, &GuiController::templateChanged, this, invalidate);
  connect(this, &GuiController::configurationChanged, this, invalidate);
  connect(this, &GuiController::modeChanged, this,
          [this]() { updateProjectModified(); });
  connect(this, &GuiController::templateChanged, this,
          [this]() { updateProjectModified(); });
  connect(this, &GuiController::configurationChanged, this,
          [this]() { updateProjectModified(); });
  connect(this, &GuiController::modeChanged, this,
          [this]() { recordUndoSnapshot(); });
  connect(this, &GuiController::templateChanged, this,
          [this]() { recordUndoSnapshot(); });
  connect(this, &GuiController::configurationChanged, this,
          [this]() { recordUndoSnapshot(); });
  connect(&m_undoStack, &QUndoStack::canUndoChanged, this,
          [this]() { emit undoStateChanged(); });
  connect(&m_undoStack, &QUndoStack::canRedoChanged, this,
          [this]() { emit undoStateChanged(); });
  connect(this, &GuiController::configurationChanged, this, [this]() {
    if (m_validationComponentIds.isEmpty())
      return;
    m_validationComponentIds.clear();
    emit validationChanged();
  });
  m_configuration.insert(
      QStringLiteral("buses"),
      QVariantList{
          QVariantMap{
              {"id", "bus1"}, {"name", "Bus 1"}, {"x", 0.18}, {"y", 0.5}},
          QVariantMap{
              {"id", "bus2"}, {"name", "Bus 2"}, {"x", 0.82}, {"y", 0.5}}});
  m_configuration.insert(
      QStringLiteral("lines"),
      QVariantList{
          QVariantMap{{"id", "line1"}, {"from", "bus1"}, {"to", "bus2"}}});
  m_configuration.insert(
      QStringLiteral("loads"),
      QVariantList{QVariantMap{{"id", "load1"}, {"bus", "bus2"}}});
  m_configuration.insert(QStringLiteral("extraLoads"), QVariantList{});
  m_configuration.insert(QStringLiteral("extraLines"), QVariantList{});
  m_configuration.insert(QStringLiteral("extraTransformers"), QVariantList{});
  m_configuration.insert(QStringLiteral("diagramRoutes"), QVariantMap{});
  m_configuration.insert(QStringLiteral("extraBuses"), QVariantList{});
  m_configuration.insert(QStringLiteral("baseComponents"),
                         DpsimPowerFlow{}.ieee9BaseComponents());
  m_configuration.insert(
      QStringLiteral("layoutBuses"),
      QVariantList{
          QVariantMap{
              {"id", "BUS1"}, {"name", "Bus 1"}, {"x", 0.12}, {"y", 0.26}},
          QVariantMap{
              {"id", "BUS2"}, {"name", "Bus 2"}, {"x", 0.35}, {"y", 0.26}},
          QVariantMap{
              {"id", "BUS3"}, {"name", "Bus 3"}, {"x", 0.62}, {"y", 0.26}},
          QVariantMap{
              {"id", "BUS4"}, {"name", "Bus 4"}, {"x", 0.23}, {"y", 0.51}},
          QVariantMap{
              {"id", "BUS5"}, {"name", "Bus 5"}, {"x", 0.49}, {"y", 0.51}},
          QVariantMap{
              {"id", "BUS6"}, {"name", "Bus 6"}, {"x", 0.76}, {"y", 0.51}},
          QVariantMap{
              {"id", "BUS7"}, {"name", "Bus 7"}, {"x", 0.12}, {"y", 0.76}},
          QVariantMap{
              {"id", "BUS8"}, {"name", "Bus 8"}, {"x", 0.49}, {"y", 0.76}},
          QVariantMap{
              {"id", "BUS9"}, {"name", "Bus 9"}, {"x", 0.82}, {"y", 0.76}}});
  m_ieee9BaseConfiguration = m_configuration;
  // Start with an empty editable canvas. Built-in grids are loaded explicitly
  // from Simulation → Load built-in, so opening the application never builds
  // or lays out a benchmark network before the user asks for one.
  setTemplateId(QStringLiteral("emt3-canvas"));
  m_initializing = false;
  m_savedProjectFingerprint = projectFingerprint();
  m_lastUndoSnapshot = editorSnapshot();
}

QByteArray GuiController::projectFingerprint() const {
  QJsonObject configuration = QJsonObject::fromVariantMap(m_configuration);
  // Runtime topology snapshots and prebuilt backend payloads are caches rather
  // than edits to the user's model.
  configuration.remove(QStringLiteral("genericTopology"));
  configuration.remove(QStringLiteral("_generatedCppSource"));
  configuration.remove(QStringLiteral("_canvasNetworkConfiguration"));
  configuration.remove(QStringLiteral("_guiTopologyLayout"));
  QJsonObject state{
      {QStringLiteral("formatId"), ProjectFormatId},
      {QStringLiteral("schemaVersion"), CurrentProjectSchemaVersion},
      {QStringLiteral("templateId"), m_templateId},
      {QStringLiteral("mode"), m_mode},
      {QStringLiteral("configuration"), configuration},
      {QStringLiteral("workspace"),
       QJsonObject::fromVariantMap(m_workspaceState)},
      {QStringLiteral("appearance"),
       QJsonObject{{QStringLiteral("canvasSymbolStyle"), m_symbolStyle}}}};
  return QJsonDocument(state).toJson(QJsonDocument::Compact);
}

void GuiController::updateProjectModified() {
  if (m_initializing)
    return;
  const bool modified = projectFingerprint() != m_savedProjectFingerprint;
  if (modified == m_modified)
    return;
  m_modified = modified;
  emit modifiedChanged();
}

void GuiController::setProjectSaved(const QString &path) {
  const bool pathChanged = m_projectPath != path;
  m_projectPath = path;
  m_savedProjectFingerprint = projectFingerprint();
  if (m_modified) {
    m_modified = false;
    emit modifiedChanged();
  }
  if (pathChanged)
    emit projectPathChanged();
}

QVariantList GuiController::networkLibraryEntries() const {
  const auto countsFor = [](const QVariantMap &configuration) {
    QVariantList buses = configuration.value(QStringLiteral("buses")).toList();
    if (buses.isEmpty())
      buses = configuration.value(QStringLiteral("layoutBuses")).toList();
    int components = 0;
    for (const QString &key :
         {QStringLiteral("lines"), QStringLiteral("transformers"),
          QStringLiteral("loads"), QStringLiteral("generators"),
          QStringLiteral("currentSources"), QStringLiteral("resistors"),
          QStringLiteral("shunts"), QStringLiteral("switches"),
          QStringLiteral("passives"), QStringLiteral("emt3Components")})
      components += configuration.value(key).toList().size();
    if (components == 0)
      components =
          configuration.value(QStringLiteral("baseComponents")).toList().size();
    return qMakePair(buses, components);
  };
  QVariantList entries;
  QSettings settings;
  const QVariantList availableTemplates = m_adapter.templates();
  for (const QVariant &templateValue : availableTemplates) {
    const QVariantMap item = templateValue.toMap();
    const QString id = item.value(QStringLiteral("id")).toString();
    if (id.startsWith(QStringLiteral("cpp-")) ||
        id == QStringLiteral("cim-import"))
      continue;
    QVariantMap configuration =
        item.value(QStringLiteral("initialConfiguration")).toMap();
    const bool current = id == m_templateId;
    if (current)
      configuration = m_configuration;
    const auto [buses, components] = countsFor(configuration);
    const QVariantMap validation =
        settings.value(QStringLiteral("networkLibrary/validation/") + id)
            .toMap();
    entries.push_back(QVariantMap{
        {QStringLiteral("id"), id},
        {QStringLiteral("templateId"), id},
        {QStringLiteral("name"), item.value(QStringLiteral("name"))},
        {QStringLiteral("category"), QStringLiteral("Examples")},
        {QStringLiteral("description"), item.value(QStringLiteral("source"))},
        {QStringLiteral("path"), QString{}},
        {QStringLiteral("current"), current},
        {QStringLiteral("busCount"), buses.size()},
        {QStringLiteral("componentCount"), components},
        {QStringLiteral("availableModes"), item.value(QStringLiteral("modes"))},
        {QStringLiteral("validatedModes"),
         validation.value(QStringLiteral("validatedModes"))},
        {QStringLiteral("validationStatus"),
         validation.value(QStringLiteral("lastStatus"),
                          QStringLiteral("Not run"))},
        {QStringLiteral("previewBuses"), buses},
        {QStringLiteral("previewLines"),
         configuration.value(QStringLiteral("lines"))},
        {QStringLiteral("previewTransformers"),
         configuration.value(QStringLiteral("transformers"))}});
  }
  QVariantList projects =
      settings.value(QStringLiteral("networkLibrary/projects")).toList();
  for (const QVariant &value : std::as_const(projects)) {
    const QVariantMap record = value.toMap();
    const QString path = record.value(QStringLiteral("path")).toString();
    if (path.isEmpty() || !QFileInfo::exists(path))
      continue;
    QVariantList buses = record.value(QStringLiteral("previewBuses")).toList();
    if (buses.isEmpty())
      buses = record.value(QStringLiteral("configuration"))
                  .toMap()
                  .value(QStringLiteral("buses"))
                  .toList();
    const int components =
        record.value(QStringLiteral("componentCount")).toInt();
    const QString templateId =
        record.value(QStringLiteral("templateId")).toString();
    QStringList availableModes;
    for (const QVariant &templateValue : availableTemplates) {
      const QVariantMap templateEntry = templateValue.toMap();
      if (templateEntry.value(QStringLiteral("id")).toString() == templateId) {
        availableModes =
            templateEntry.value(QStringLiteral("modes")).toStringList();
        break;
      }
    }
    if (availableModes.isEmpty())
      availableModes = {QStringLiteral("PF"), QStringLiteral("DP"),
                        QStringLiteral("EMT")};
    QVariantMap entry = record;
    entry.insert(QStringLiteral("id"), path);
    entry.insert(QStringLiteral("fileUrl"), QUrl::fromLocalFile(path));
    entry.insert(QStringLiteral("category"),
                 networkLibraryCategory(templateId));
    entry.insert(QStringLiteral("description"), path);
    entry.insert(QStringLiteral("current"), path == m_projectPath);
    entry.insert(QStringLiteral("busCount"),
                 record.value(QStringLiteral("busCount"), buses.size()));
    entry.insert(QStringLiteral("componentCount"), components);
    entry.insert(QStringLiteral("availableModes"), availableModes);
    entry.insert(QStringLiteral("previewBuses"), buses);
    entry.insert(QStringLiteral("previewLines"),
                 record.value(QStringLiteral("previewLines")));
    entry.insert(QStringLiteral("previewTransformers"),
                 record.value(QStringLiteral("previewTransformers")));
    entries.push_back(entry);
  }
  if (m_templateId == QStringLiteral("cim-import") && m_projectPath.isEmpty()) {
    const auto [buses, components] = countsFor(m_configuration);
    const bool currentImportValidated =
        m_status.contains(QStringLiteral("run complete"),
                          Qt::CaseInsensitive) ||
        m_status.startsWith(QStringLiteral("Power flow converged"));
    const bool currentImportFailed =
        m_status.contains(QStringLiteral("failed"), Qt::CaseInsensitive) ||
        m_status.contains(QStringLiteral("did not converge"),
                          Qt::CaseInsensitive);
    QStringList validatedModes;
    if (currentImportValidated && !m_results.isEmpty())
      validatedModes.push_back(
          m_results.value(QStringLiteral("mode")).toString());
    entries.push_back(QVariantMap{
        {QStringLiteral("id"), QStringLiteral("current-import")},
        {QStringLiteral("templateId"), m_templateId},
        {QStringLiteral("name"),
         m_configuration.value(QStringLiteral("demoName"),
                               QStringLiteral("Current imported network"))},
        {QStringLiteral("category"), QStringLiteral("Imported Networks")},
        {QStringLiteral("description"),
         QStringLiteral("Current unsaved CGMES import")},
        {QStringLiteral("path"), QString{}},
        {QStringLiteral("current"), true},
        {QStringLiteral("busCount"), buses.size()},
        {QStringLiteral("componentCount"), components},
        {QStringLiteral("availableModes"),
         QStringList{QStringLiteral("PF"), QStringLiteral("DP"),
                     QStringLiteral("EMT")}},
        {QStringLiteral("validatedModes"), validatedModes},
        {QStringLiteral("validationStatus"),
         currentImportValidated
             ? QStringLiteral("Validated")
             : (currentImportFailed ? QStringLiteral("Failed")
                                    : QStringLiteral("Not run"))},
        {QStringLiteral("previewBuses"), buses},
        {QStringLiteral("previewLines"),
         m_configuration.value(QStringLiteral("lines"))},
        {QStringLiteral("previewTransformers"),
         m_configuration.value(QStringLiteral("transformers"))}});
  }
  return entries;
}

void GuiController::setProgress(double progress) {
  const double bounded = std::clamp(progress, 0.0, 1.0);
  if (bounded <= m_progress + 1e-6)
    return;
  m_progress = bounded;
  emit progressChanged();
}

QVariantMap GuiController::editorSnapshot() const {
  return {{QStringLiteral("templateId"), m_templateId},
          {QStringLiteral("mode"), m_mode},
          {QStringLiteral("configuration"), m_configuration}};
}

void GuiController::recordUndoSnapshot() {
  if (m_initializing || m_restoringEdit || m_batchEditing)
    return;
  const QVariantMap current = editorSnapshot();
  if (current == m_lastUndoSnapshot)
    return;
  const QVariantMap previous = m_lastUndoSnapshot;
  m_lastUndoSnapshot = current;
  m_undoStack.push(new SnapshotUndoCommand(
      this, previous, current, undoMergeKey(previous, current), m_undoEpoch));
}

void GuiController::restoreUndoSnapshot(const QVariantMap &snapshot) {
  if (snapshot == editorSnapshot())
    return;
  const QString previousMode = m_mode;
  const QString previousTemplate = m_templateId;
  m_restoringEdit = true;
  m_mode = snapshot.value(QStringLiteral("mode")).toString();
  m_templateId = snapshot.value(QStringLiteral("templateId")).toString();
  m_configuration = snapshot.value(QStringLiteral("configuration")).toMap();
  m_lastUndoSnapshot = snapshot;
  invalidateResults();
  if (previousMode != m_mode)
    emit modeChanged();
  if (previousTemplate != m_templateId)
    emit templateChanged();
  emit configurationChanged();
  appendLog(QStringLiteral("Restored an earlier network edit."));
  m_restoringEdit = false;
}

void GuiController::undo() {
  ++m_undoEpoch;
  m_undoStack.undo();
}

void GuiController::redo() {
  ++m_undoEpoch;
  m_undoStack.redo();
}

void GuiController::invalidateResults() {
  ++m_caseRevision;
  if (!m_results.isEmpty()) {
    m_results.clear();
    emit resultsChanged();
  }
  m_status =
      m_running ? QStringLiteral("Case changed · current run will be discarded")
                : QStringLiteral("Case changed · run to refresh results");
  emit statusChanged();
}

void GuiController::setMode(const QString &mode) {
  if (m_mode == mode)
    return;
  m_mode = mode;
  emit modeChanged();
  appendLog(QStringLiteral("Mode selected: %1").arg(mode));
}

void GuiController::setCanvasFontScale(double value) {
  if (!std::isfinite(value))
    return;
  const double scale = std::clamp(value, 0.75, 1.5);
  if (std::abs(m_canvasFontScale - scale) < 1e-9)
    return;
  m_canvasFontScale = scale;
  QSettings().setValue(QStringLiteral("canvas/fontScale"), scale);
  emit canvasAppearanceChanged();
}

void GuiController::setBlockSizeScale(double value) {
  if (!std::isfinite(value))
    return;
  const double scale = std::clamp(value, 0.75, 1.5);
  if (std::abs(m_blockSizeScale - scale) < 1e-9)
    return;
  m_blockSizeScale = scale;
  QSettings().setValue(QStringLiteral("canvas/blockScale"), scale);
  emit canvasAppearanceChanged();
}

int GuiController::rotationSteps(double rotationDegrees) const {
  return ComponentGeometry::rotationSteps(rotationDegrees);
}

int GuiController::rotatePortSide(int side, double rotationDegrees) const {
  return ComponentGeometry::rotatePortSide(side, rotationDegrees);
}

bool GuiController::componentPortsAreVertical(bool verticalArtwork,
                                              double rotationDegrees) const {
  return ComponentGeometry::componentPortsAreVertical(verticalArtwork,
                                                       rotationDegrees);
}

QPointF GuiController::componentPortOffset(bool iecStyle, bool orientedAsset,
                                           double rotationDegrees, int side,
                                           double additionalScale) const {
  return ComponentGeometry::componentPortOffset(
      iecStyle, orientedAsset, rotationDegrees, side, m_blockSizeScale,
      additionalScale);
}

QPointF GuiController::busbarPortOffset(int side, double rotationDegrees,
                                        double additionalScale) const {
  return ComponentGeometry::busbarPortOffset(
      side, rotationDegrees, m_blockSizeScale, additionalScale);
}

void GuiController::setSymbolStyle(const QString &style) {
  const QString normalizedStyle =
      style == QStringLiteral("IEEE") ? QStringLiteral("IEC") : style;
  if (normalizedStyle != QStringLiteral("Rectangle") &&
      normalizedStyle != QStringLiteral("IEC"))
    return;
  if (m_symbolStyle == normalizedStyle)
    return;
  m_symbolStyle = normalizedStyle;
  QSettings().setValue(QStringLiteral("canvas/symbolStyle"), normalizedStyle);
  emit canvasAppearanceChanged();
  updateProjectModified();
}

bool GuiController::loggingOptionEnabled(const QString &key) const {
  return m_loggingOptions.value(key, true).toBool();
}

void GuiController::setLoggingOption(const QString &key, bool enabled) {
  if (!m_loggingOptions.contains(key) ||
      m_loggingOptions.value(key).toBool() == enabled)
    return;
  m_loggingOptions.insert(key, enabled);
  QSettings().setValue(QStringLiteral("logging/") + key, enabled);
  if (!enabled &&
      (key == QStringLiteral("busVoltages") ||
       key == QStringLiteral("componentCurrents"))) {
    const QStringList children =
        key == QStringLiteral("busVoltages")
            ? QStringList{QStringLiteral("voltageRms"),
                          QStringLiteral("voltagePhases")}
            : QStringList{QStringLiteral("currentRms"),
                          QStringLiteral("currentPhases")};
    for (const QString &child : children) {
      m_loggingOptions.insert(child, false);
      QSettings().setValue(QStringLiteral("logging/") + child, false);
    }
  }
  emit loggingOptionsChanged();
}

void GuiController::setTemplateId(const QString &templateId) {
  if (m_templateId == templateId)
    return;
  if (!m_topologyToRestoreTemplateId.isEmpty() &&
      m_topologyToRestoreTemplateId != templateId) {
    m_topologyToRestoreTemplateId.clear();
    m_topologyToRestore.clear();
  }
  m_templateId = templateId;
  if (templateId == QStringLiteral("ieee9-pf"))
    setMode(QStringLiteral("PF"));
  if (templateId == QStringLiteral("emt3-canvas")) {
    m_configuration.clear();
    m_configuration.insert(QStringLiteral("buses"), QVariantList{});
    m_configuration.insert(QStringLiteral("emt3Components"), QVariantList{});
    m_configuration.insert(QStringLiteral("events"), QVariantList{});
    m_configuration.insert(QStringLiteral("frequencyHz"), 50.0);
    m_configuration.insert(QStringLiteral("timeStepSeconds"), 50e-6);
    m_configuration.insert(QStringLiteral("simulationTimeSeconds"), 0.1);
    m_configuration.insert(QStringLiteral("nominalVoltageV"), 400.0);
    setMode(QStringLiteral("EMT"));
    emit configurationChanged();
    emit templateChanged();
    appendLog(QStringLiteral("Started a blank three-phase EMT case."));
    return;
  }
  for (const QVariant &value : m_adapter.templates()) {
    const QVariantMap entry = value.toMap();
    if (entry.value(QStringLiteral("id")).toString() != templateId)
      continue;
    const QVariantMap initial =
        entry.value(QStringLiteral("initialConfiguration")).toMap();
    if (!initial.isEmpty()) {
      m_configuration = initial;
      m_configuration.insert(QStringLiteral("diagramPositions"), QVariantMap{});
      const QVariantList buses =
          m_configuration.value(QStringLiteral("buses")).toList();
      if (!buses.isEmpty()) {
        const QString firstBus =
            buses.first().toMap().value(QStringLiteral("id")).toString();
        m_configuration.insert(QStringLiteral("plotBus"), firstBus);
      }
      const QVariantList lines =
          m_configuration.value(QStringLiteral("lines")).toList();
      if (!lines.isEmpty())
        m_configuration.insert(
            QStringLiteral("plotLine"),
            lines.first().toMap().value(QStringLiteral("id")));
      emit configurationChanged();
      emit templateChanged();
      appendLog(QStringLiteral("Loaded benchmark network: %1")
                    .arg(entry.value(QStringLiteral("name")).toString()));
      return;
    }
  }
  if (templateId.startsWith(QStringLiteral("cpp-"))) {
    m_configuration.remove(QStringLiteral("genericTopology"));
    // Clear the old example's canvas immediately while the new native
    // topology preview is being prepared asynchronously.
    emit configurationChanged();
    const QVariantMap cachedLayouts =
        m_genericTopologyLayouts.value(templateId);
    if (cachedLayouts.contains(m_topologyLayoutName))
      m_configuration.insert(QStringLiteral("genericTopology"),
                             cachedLayouts.value(m_topologyLayoutName));
    emit templateChanged();
    appendLog(QStringLiteral("C++ executable example selected: %1")
                  .arg(templateId.mid(4)));
    if (cachedLayouts.contains(m_topologyLayoutName)) {
      emit configurationChanged();
    } else {
      QTimer::singleShot(0, this, &GuiController::previewTopology);
    }
    return;
  }
  if (templateId == QStringLiteral("slack-piline-load")) {
    // The application now starts with a blank EMT canvas. Restore the built-in
    // editable two-bus case when the user explicitly selects its template.
    // The constructor's initial configuration also contains IEEE9 layout
    // metadata, which does not belong to this generic network.
    m_configuration = m_ieee9BaseConfiguration;
    m_configuration.remove(QStringLiteral("layoutBuses"));
    m_configuration.remove(QStringLiteral("baseComponents"));
  }
  if (templateId == QStringLiteral("ieee9-pf")) {
    m_configuration = m_ieee9BaseConfiguration;
    m_configuration.insert(QStringLiteral("plotBus"), QStringLiteral("BUS5"));
    m_configuration.insert(QStringLiteral("plotLine"),
                           QStringLiteral("baseLine54"));
    QVariantList layout =
        m_configuration.value(QStringLiteral("layoutBuses")).toList();
    while (layout.size() > 9)
      layout.removeLast();
    m_configuration.insert(QStringLiteral("layoutBuses"), layout);
  } else if (!m_configuration.value(QStringLiteral("plotBus"))
                  .toString()
                  .startsWith(QStringLiteral("bus")))
    m_configuration.insert(QStringLiteral("plotBus"), QStringLiteral("bus2"));
  if (templateId != QStringLiteral("ieee9-pf"))
    m_configuration.insert(QStringLiteral("plotLine"), QStringLiteral("line1"));
  m_configuration.insert(QStringLiteral("extraLoads"), QVariantList{});
  m_configuration.insert(QStringLiteral("extraLines"), QVariantList{});
  m_configuration.insert(QStringLiteral("extraTransformers"), QVariantList{});
  m_configuration.insert(QStringLiteral("extraBuses"), QVariantList{});
  emit configurationChanged();
  emit templateChanged();
  appendLog(QStringLiteral("C++ case template selected: %1").arg(templateId));
}

void GuiController::createNewModel() {
  setProjectSaved(QString{});
  if (m_templateId != QStringLiteral("emt3-canvas")) {
    setTemplateId(QStringLiteral("emt3-canvas"));
    m_undoStack.clear();
    m_lastUndoSnapshot = editorSnapshot();
    return;
  }
  m_configuration.clear();
  m_configuration.insert(QStringLiteral("buses"), QVariantList{});
  m_configuration.insert(QStringLiteral("emt3Components"), QVariantList{});
  m_configuration.insert(QStringLiteral("events"), QVariantList{});
  m_configuration.insert(QStringLiteral("frequencyHz"), 50.0);
  m_configuration.insert(QStringLiteral("timeStepSeconds"), 50e-6);
  m_configuration.insert(QStringLiteral("simulationTimeSeconds"), 0.1);
  m_configuration.insert(QStringLiteral("nominalVoltageV"), 400.0);
  emit configurationChanged();
  m_undoStack.clear();
  m_lastUndoSnapshot = editorSnapshot();
  appendLog(QStringLiteral("Created a new blank three-phase EMT model."));
}

void GuiController::createStarterModel() {
  setProjectSaved(QString{});
  setTemplateId(QStringLiteral("emt3-canvas"));
  setMode(QStringLiteral("EMT"));
  const auto bus = [](const QString &id, const QString &name, double x) {
    return QVariantMap{{QStringLiteral("id"), id},
                       {QStringLiteral("name"), name},
                       {QStringLiteral("x"), x},
                       {QStringLiteral("y"), 0.5}};
  };
  QVariantList components{
      QVariantMap{
          {QStringLiteral("id"), QStringLiteral("voltage-source_1")},
          {QStringLiteral("kind"), QStringLiteral("network-injection")},
          {QStringLiteral("title"), QStringLiteral("Grid source")},
          {QStringLiteral("terminalCount"), 1},
          {QStringLiteral("connections"), QVariantList{QStringLiteral("bus1")}},
          {QStringLiteral("parameters"),
           QVariantMap{{QStringLiteral("voltageV"), 400.0}}},
          {QStringLiteral("x"), 0.2},
          {QStringLiteral("y"), 0.5}},
      QVariantMap{
          {QStringLiteral("id"), QStringLiteral("pi-line_1")},
          {QStringLiteral("kind"), QStringLiteral("pi-line")},
          {QStringLiteral("title"), QStringLiteral("Feeder line")},
          {QStringLiteral("terminalCount"), 2},
          {QStringLiteral("connections"),
           QVariantList{QStringLiteral("bus1"), QStringLiteral("bus2")}},
          {QStringLiteral("parameters"),
           QVariantMap{{QStringLiteral("resistanceOhm"), 0.01},
                       {QStringLiteral("inductanceH"), 0.0001},
                       {QStringLiteral("capacitanceF"), 1e-6}}},
          {QStringLiteral("x"), 0.5},
          {QStringLiteral("y"), 0.5}},
      QVariantMap{
          {QStringLiteral("id"), QStringLiteral("pq-load_1")},
          {QStringLiteral("kind"), QStringLiteral("pq-load")},
          {QStringLiteral("title"), QStringLiteral("PQ load")},
          {QStringLiteral("terminalCount"), 1},
          {QStringLiteral("connections"), QVariantList{QStringLiteral("bus2")}},
          {QStringLiteral("parameters"),
           QVariantMap{{QStringLiteral("activePowerW"), 30000.0},
                       {QStringLiteral("reactivePowerVar"), 10000.0}}},
          {QStringLiteral("x"), 0.8},
          {QStringLiteral("y"), 0.5}}};
  QVariantList buses{
      bus(QStringLiteral("bus1"), QStringLiteral("Source bus"), 0.2),
      bus(QStringLiteral("bus2"), QStringLiteral("Load bus"), 0.8)};
  m_configuration.insert(QStringLiteral("buses"), buses);
  m_configuration.insert(QStringLiteral("emt3Components"), components);
  m_configuration.insert(QStringLiteral("events"), QVariantList{});
  m_configuration.insert(QStringLiteral("timeStepSeconds"), 50e-6);
  m_configuration.insert(QStringLiteral("simulationTimeSeconds"), 0.02);
  m_configuration.insert(QStringLiteral("frequencyHz"), 50.0);
  m_configuration.insert(QStringLiteral("nominalVoltageV"), 400.0);
  m_configuration.insert(QStringLiteral("plotBus"), QStringLiteral("bus2"));
  emit configurationChanged();
  m_undoStack.clear();
  m_lastUndoSnapshot = editorSnapshot();
  appendLog(QStringLiteral("Created a guided EMT starter case: voltage source, "
                           "PiLine, and PQ load with power-flow setpoints."));
}

void GuiController::setComponentName(const QString &componentId,
                                     const QString &name) {
  const QString cleanName = name.trimmed();
  if (componentId.isEmpty() || cleanName.isEmpty())
    return;
  QVariantList components =
      m_configuration.value(QStringLiteral("emt3Components")).toList();
  for (QVariant &value : components) {
    QVariantMap component = value.toMap();
    if (component.value(QStringLiteral("id")).toString() != componentId)
      continue;
    if (component.value(QStringLiteral("title")).toString() == cleanName)
      return;
    component.insert(QStringLiteral("title"), cleanName);
    value = component;
    m_configuration.insert(QStringLiteral("emt3Components"), components);
    emit configurationChanged();
    appendLog(QStringLiteral("Renamed %1 to %2.").arg(componentId, cleanName));
    return;
  }
  for (const QString &listKey :
       {QStringLiteral("buses"), QStringLiteral("extraBuses"),
        QStringLiteral("layoutBuses"), QStringLiteral("baseComponents"),
        QStringLiteral("lines"), QStringLiteral("extraLines"),
        QStringLiteral("loads"), QStringLiteral("extraLoads"),
        QStringLiteral("generators"), QStringLiteral("transformers"),
        QStringLiteral("extraTransformers"), QStringLiteral("switches")}) {
    QVariantList items = m_configuration.value(listKey).toList();
    for (QVariant &value : items) {
      QVariantMap item = value.toMap();
      if (item.value(QStringLiteral("id")).toString() != componentId)
        continue;
      const QString nameKey = item.contains(QStringLiteral("title"))
                                  ? QStringLiteral("title")
                                  : QStringLiteral("name");
      if (item.value(nameKey).toString() == cleanName)
        return;
      item.insert(nameKey, cleanName);
      value = item;
      m_configuration.insert(listKey, items);
      emit configurationChanged();
      appendLog(
          QStringLiteral("Renamed %1 to %2.").arg(componentId, cleanName));
      return;
    }
  }
}

void GuiController::previewTopology() {
  if (m_running || m_previewing ||
      !m_templateId.startsWith(QStringLiteral("cpp-")))
    return;
  m_previewing = true;
  emit previewingChanged();
  const QString templateId = m_templateId;
  QVariantMap configuration = m_configuration;
  configuration.insert(QStringLiteral("_guiTopologyLayout"),
                       m_topologyLayoutName);
  configuration.insert(QStringLiteral("_previewOnly"), true);
  appendLog(QStringLiteral("Preparing the native topology preview for %1.")
                .arg(templateId.mid(4)));
  auto *watcher = new QFutureWatcher<QVariantMap>(this);
  connect(
      watcher, &QFutureWatcher<QVariantMap>::finished, this,
      [this, watcher, templateId]() {
        try {
          const QVariantMap preview = watcher->result();
          if (templateId == m_templateId) {
            const QVariantMap topologyLayouts =
                preview.value(QStringLiteral("topologyLayouts")).toMap();
            if (!topologyLayouts.isEmpty())
              m_genericTopologyLayouts.insert(templateId, topologyLayouts);
            QVariantMap topology;
            if (m_topologyToRestoreTemplateId == templateId) {
              topology = m_topologyToRestore;
              m_topologyToRestoreTemplateId.clear();
              m_topologyToRestore.clear();
            }
            if (topology.isEmpty()) {
              topology = topologyLayouts.value(m_topologyLayoutName).toMap();
              if (topology.isEmpty())
                topology = preview.value(QStringLiteral("topology")).toMap();
            }
            if (!topology.value(QStringLiteral("buses")).toList().isEmpty()) {
              m_genericTopologyLayouts.insert(
                  templateId,
                  QVariantMap{{QStringLiteral("Quadratic"), topology}});
              m_configuration.insert(QStringLiteral("genericTopology"),
                                     topology);
              emit configurationChanged();
              appendLog(
                  QStringLiteral(
                      "Rendered %1 buses and %2 components as native blocks.")
                      .arg(topology.value(QStringLiteral("buses"))
                               .toList()
                               .size())
                      .arg(topology.value(QStringLiteral("components"))
                               .toList()
                               .size()));
            } else {
              appendLog(QStringLiteral(
                  "This example does not expose a renderable SystemTopology."));
            }
          }
        } catch (const std::exception &error) {
          if (templateId == m_templateId)
            reportError(
                QStringLiteral("Topology preview failed"),
                QString::fromUtf8(error.what()),
                QStringLiteral(
                    "The selected example could not provide a renderable "
                    "topology. You can still try running it as authored."));
        }
        m_previewing = false;
        emit previewingChanged();
        watcher->deleteLater();
        if (templateId != m_templateId &&
            m_templateId.startsWith(QStringLiteral("cpp-")) &&
            !m_genericTopologyLayouts.contains(m_templateId))
          QTimer::singleShot(0, this, &GuiController::previewTopology);
      });
  watcher->setFuture(QtConcurrent::run([this, templateId, configuration]() {
    return m_adapter.run(QStringLiteral("Preview"), templateId, configuration,
                         {});
  }));
}

void GuiController::setGenericTopologyLayout() {
  m_topologyLayoutName = QStringLiteral("Quadratic");
  if (!m_templateId.startsWith(QStringLiteral("cpp-")))
    return;
  const QVariantMap layouts = m_genericTopologyLayouts.value(m_templateId);
  const QVariantMap topology = layouts.value(m_topologyLayoutName).toMap();
  if (!topology.value(QStringLiteral("buses")).toList().isEmpty()) {
    m_configuration.insert(QStringLiteral("genericTopology"), topology);
    emit configurationChanged();
    appendLog(QStringLiteral("Applied the cached auto layout."));
    return;
  }
  if (!m_previewing && !m_running)
    previewTopology();
}

void GuiController::setConfigurationValue(const QString &key, double value) {
  if (!std::isfinite(value))
    return;
  if (m_configuration.value(key).toDouble() == value)
    return;
  m_configuration.insert(key, value);
  emit configurationChanged();
  appendLog(
      QStringLiteral("Case parameter changed: %1 = %2").arg(key).arg(value));
}

int GuiController::addCanvasEvent(const QString &type) {
  const QSet<QString> supportedTemplates{
      QStringLiteral("emt3-canvas"), QStringLiteral("ieee9-pf"),
      QStringLiteral("ieee39"),      QStringLiteral("ieee118"),
      QStringLiteral("cim-import"),  QStringLiteral("slack-piline-load")};
  if (!supportedTemplates.contains(m_templateId))
    return -1;
  const bool switchEvent = type == QStringLiteral("switch");
  if (!switchEvent && type != QStringLiteral("load-step") &&
      type != QStringLiteral("setpoint"))
    return -1;
  QVariantList targets;
  QSet<QString> seen;
  QSet<QString> buses;
  const bool generatorEventWorkflow =
      m_templateId == QStringLiteral("emt3-canvas") ||
      m_templateId == QStringLiteral("ieee39") ||
      m_templateId == QStringLiteral("ieee118") ||
      m_templateId == QStringLiteral("cim-import");
  for (const QVariant &value :
       m_configuration.value(QStringLiteral("buses")).toList())
    buses.insert(value.toMap().value(QStringLiteral("id")).toString());
  auto appendTarget = [&targets, &seen, &buses, type, generatorEventWorkflow,
                       this](const QString &id, const QString &kind,
                             const QString &bus, double activePowerW,
                             double ratedPowerVA = 0.0) {
    const bool isSwitch = kind == QStringLiteral("switch") ||
                          kind == QStringLiteral("series-switch");
    const bool isLoad = kind == QStringLiteral("load") ||
                        kind == QStringLiteral("pq-load") ||
                        kind == QStringLiteral("rx-load");
    const bool isSetpointInverter = m_mode == QStringLiteral("EMT") &&
                                    (kind == QStringLiteral("vsi-average-dq") ||
                                     kind == QStringLiteral("ssn-gfm"));
    const bool isSetpointGenerator =
        (m_mode == QStringLiteral("DP") || m_mode == QStringLiteral("EMT")) &&
        supportsMechanicalPowerEvent(kind);
    const bool typeAllows = (type == QStringLiteral("switch") && isSwitch) ||
                            (type == QStringLiteral("load-step") && isLoad) ||
                            (type == QStringLiteral("setpoint") &&
                             (isLoad || isSetpointInverter ||
                              (generatorEventWorkflow && isSetpointGenerator)));
    if (id.isEmpty() || seen.contains(id) || !typeAllows ||
        (!buses.isEmpty() &&
         ((isLoad || isSwitch || isSetpointInverter || isSetpointGenerator) &&
          bus.isEmpty())) ||
        (!buses.isEmpty() && !bus.isEmpty() && !buses.contains(bus)))
      return;
    seen.insert(id);
    targets.push_back(QVariantMap{
        {QStringLiteral("id"), id},
        {QStringLiteral("kind"),
         isSwitch ? QStringLiteral("switch")
                  : (isSetpointGenerator
                         ? QStringLiteral("generator")
                         : (isSetpointInverter ? QStringLiteral("inverter")
                                               : QStringLiteral("load")))},
        {QStringLiteral("activePowerW"), std::max(0.0, activePowerW)},
        {QStringLiteral("ratedPowerVA"), ratedPowerVA}});
  };
  for (const QVariant &value :
       m_configuration.value(QStringLiteral("baseComponents")).toList()) {
    const QVariantMap component = value.toMap();
    appendTarget(component.value(QStringLiteral("id")).toString(),
                 component.value(QStringLiteral("kind")).toString(),
                 component.value(QStringLiteral("bus")).toString(),
                 component.value(QStringLiteral("activePowerMw")).toDouble() *
                     1e6);
  }
  QStringList loadKeys{QStringLiteral("loads")};
  if (m_templateId == QStringLiteral("ieee9-pf"))
    loadKeys.push_back(QStringLiteral("extraLoads"));
  for (const QString &listKey : loadKeys) {
    for (const QVariant &value : m_configuration.value(listKey).toList()) {
      const QVariantMap component = value.toMap();
      const double activePowerW =
          component
              .value(QStringLiteral("activePowerW"),
                     component.value(QStringLiteral("activePowerMw"), 0.0)
                             .toDouble() *
                         1e6)
              .toDouble() +
          component.value(QStringLiteral("activePowerKw"), 0.0).toDouble() *
              1e3;
      appendTarget(component.value(QStringLiteral("id")).toString(),
                   QStringLiteral("load"),
                   component.value(QStringLiteral("bus")).toString(),
                   activePowerW);
    }
  }
  for (const QVariant &value :
       m_configuration.value(QStringLiteral("switches")).toList()) {
    const QVariantMap component = value.toMap();
    appendTarget(component.value(QStringLiteral("id")).toString(),
                 QStringLiteral("switch"),
                 component.value(QStringLiteral("from")).toString(), 0.0);
  }
  if (type == QStringLiteral("setpoint") &&
      (m_mode == QStringLiteral("DP") || m_mode == QStringLiteral("EMT")) &&
      generatorEventWorkflow) {
    for (const QVariant &value :
         m_configuration.value(QStringLiteral("generators")).toList()) {
      const QVariantMap component = value.toMap();
      QString kind = component.value(QStringLiteral("modelKind")).toString();
      if (kind.isEmpty())
        kind = QStringLiteral("synchronous-generator-ideal");
      const bool isGridFormingInverter = kind == QStringLiteral("ssn-gfm");
      if ((isGridFormingInverter && m_mode != QStringLiteral("EMT")) ||
          (!isGridFormingInverter && !supportsMechanicalPowerEvent(kind)))
        continue;
      const double activePowerW =
          component
              .value(QStringLiteral("activePowerW"),
                     component.value(QStringLiteral("activePowerKw"), 0.0)
                             .toDouble() *
                         1000.0)
              .toDouble();
      const double ratedPowerVA =
          component
              .value(QStringLiteral("ratedPowerVA"),
                     component.value(QStringLiteral("ratedPowerKVA"), 0.0)
                             .toDouble() *
                         1000.0)
              .toDouble();
      appendTarget(component.value(QStringLiteral("id")).toString(), kind,
                   component.value(QStringLiteral("bus")).toString(),
                   activePowerW, ratedPowerVA);
    }
  }
  for (const QVariant &value :
       m_configuration.value(QStringLiteral("emt3Components")).toList()) {
    const QVariantMap component = value.toMap();
    const QVariantMap parameters =
        component.value(QStringLiteral("parameters")).toMap();
    QString bus = component
                      .value(QStringLiteral("bus"),
                             component.value(QStringLiteral("busId")))
                      .toString();
    if (bus.isEmpty())
      bus = component.value(QStringLiteral("connections"))
                .toList()
                .value(0)
                .toString();
    appendTarget(
        component.value(QStringLiteral("id")).toString(),
        component.value(QStringLiteral("kind")).toString(), bus,
        parameters.value(QStringLiteral("activePowerW"), 0.0).toDouble(),
        parameters.value(QStringLiteral("ratedApparentPowerVA"), 0.0)
            .toDouble());
  }
  if (targets.isEmpty()) {
    appendLog(
        switchEvent
            ? QStringLiteral(
                  "Add a switch with two bus connections before scheduling a "
                  "switch event.")
            : (type == QStringLiteral("setpoint")
                   ? QStringLiteral(
                         "Connect a load or supported inverter; DP and EMT "
                         "also support mechanical-power steps on three-phase "
                         "SSN synchronous generators.")
                   : QStringLiteral("Add a load with an existing bus "
                                    "connection before scheduling a load "
                                    "step.")));
    return -1;
  }
  const QVariantMap defaultTarget = targets.first().toMap();
  double defaultSetpoint =
      defaultTarget.value(QStringLiteral("activePowerW")).toDouble() * 1.1;
  if (defaultTarget.value(QStringLiteral("kind")).toString() ==
      QStringLiteral("generator")) {
    const double ratedPower =
        defaultTarget.value(QStringLiteral("ratedPowerVA")).toDouble();
    if (ratedPower > 0.0)
      defaultSetpoint = std::min(defaultSetpoint, ratedPower);
  }
  const double duration =
      m_configuration.value(QStringLiteral("simulationTimeSeconds"), 0.1)
          .toDouble();
  const QString defaultPowerUnit = defaultSetpoint >= 1e6 ? QStringLiteral("MW")
                                   : defaultSetpoint >= 1e3
                                       ? QStringLiteral("kW")
                                       : QStringLiteral("W");
  QVariantMap event{
      {QStringLiteral("timeSeconds"), std::min(0.05, duration * 0.5)},
      {QStringLiteral("type"), type},
      {QStringLiteral("target"), defaultTarget.value(QStringLiteral("id"))},
      {QStringLiteral("parameter"), QStringLiteral("activePowerW")},
      {QStringLiteral("displayUnit"), defaultPowerUnit},
      {QStringLiteral("value"), defaultSetpoint}};
  if (switchEvent) {
    event.insert(QStringLiteral("parameter"), QStringLiteral("closed"));
    event.remove(QStringLiteral("displayUnit"));
    event.insert(QStringLiteral("value"), false);
  }
  QVariantList events =
      m_configuration.value(QStringLiteral("events")).toList();
  events.push_back(event);
  m_configuration.insert(QStringLiteral("events"), events);
  invalidateResults();
  emit configurationChanged();
  appendLog(QStringLiteral("Added a scheduled %1 event at %2 s for %3.")
                .arg(type)
                .arg(event.value(QStringLiteral("timeSeconds")).toDouble())
                .arg(event.value(QStringLiteral("target")).toString()));
  return events.size() - 1;
}

void GuiController::updateCanvasEvent(int index, const QString &key,
                                      const QVariant &value) {
  QVariantList events =
      m_configuration.value(QStringLiteral("events")).toList();
  if (index < 0 || index >= events.size() ||
      !QSet<QString>{QStringLiteral("timeSeconds"), QStringLiteral("target"),
                     QStringLiteral("parameter"), QStringLiteral("value"),
                     QStringLiteral("displayUnit")}
           .contains(key))
    return;
  QVariantMap event = events[index].toMap();
  const QVariant previousValue = event.value(key);
  if (key == QStringLiteral("timeSeconds")) {
    const double time = value.toDouble();
    const double duration =
        m_configuration.value(QStringLiteral("simulationTimeSeconds"), 0.1)
            .toDouble();
    if (!std::isfinite(time) || !std::isfinite(duration) || time <= 0.0 ||
        duration <= 0.0 || time >= duration)
      return;
    event.insert(key, time);
  } else if (key == QStringLiteral("value") &&
             event.value(QStringLiteral("type")).toString() !=
                 QStringLiteral("switch")) {
    const double numeric = value.toDouble();
    const bool activePower =
        event.value(QStringLiteral("parameter")).toString() ==
        QStringLiteral("activePowerW");
    if (!std::isfinite(numeric) || (activePower && numeric < 0.0))
      return;
    event.insert(key, numeric);
  } else if (key == QStringLiteral("displayUnit")) {
    const QString parameter =
        event.value(QStringLiteral("parameter")).toString();
    const QString unit = value.toString();
    const QSet<QString> expectedUnits =
        parameter == QStringLiteral("reactivePowerVar")
            ? QSet<QString>{QStringLiteral("var"), QStringLiteral("kvar"),
                            QStringLiteral("Mvar")}
        : parameter == QStringLiteral("voltageV")
            ? QSet<QString>{QStringLiteral("V")}
            : QSet<QString>{QStringLiteral("W"), QStringLiteral("kW"),
                            QStringLiteral("MW")};
    if (!expectedUnits.contains(unit))
      return;
    event.insert(key, unit);
  } else {
    event.insert(key, value);
  }
  if (previousValue == event.value(key))
    return;
  events[index] = event;
  m_configuration.insert(QStringLiteral("events"), events);
  invalidateResults();
  emit configurationChanged();
}

void GuiController::removeCanvasEvent(int index) {
  QVariantList events =
      m_configuration.value(QStringLiteral("events")).toList();
  if (index < 0 || index >= events.size())
    return;
  events.removeAt(index);
  m_configuration.insert(QStringLiteral("events"), events);
  invalidateResults();
  emit configurationChanged();
}

void GuiController::setComponentValue(const QString &kind,
                                      const QString &componentId,
                                      const QString &key, double value) {
  if (!std::isfinite(value))
    return;
  const QVariantList canvasComponents =
      m_configuration.value(QStringLiteral("emt3Components")).toList();
  const bool isCanvasComponent =
      m_templateId == QStringLiteral("emt3-canvas") ||
      std::any_of(canvasComponents.cbegin(), canvasComponents.cend(),
                  [&componentId](const QVariant &entry) {
                    return entry.toMap().value(QStringLiteral("id")) ==
                           componentId;
                  });
  if (isCanvasComponent) {
    const QSet<QString> supportedKeys =
        kind == QStringLiteral("pi-line") ||
                kind == QStringLiteral("ssn-pi-line") ||
                kind == QStringLiteral("ssn-rlc") ||
                kind == QStringLiteral("half-decoupling-line")
            ? QSet<QString>{QStringLiteral("resistanceOhm"),
                            QStringLiteral("inductanceH"),
                            QStringLiteral("capacitanceF")}
        : kind == QStringLiteral("rx-line")
            ? QSet<QString>{QStringLiteral("resistanceOhm"),
                            QStringLiteral("inductanceH")}
        : kind == QStringLiteral("resistor")
            ? QSet<QString>{QStringLiteral("resistanceOhm")}
        : kind == QStringLiteral("series-resistor")
            ? QSet<QString>{QStringLiteral("resistanceOhm")}
        : kind == QStringLiteral("transformer") ||
                kind == QStringLiteral("ssn-transformer")
            ? (kind == QStringLiteral("ssn-transformer")
                   ? QSet<QString>{QStringLiteral("nominalVoltagePrimaryV"),
                                   QStringLiteral("nominalVoltageSecondaryV"),
                                   QStringLiteral("ratedPowerVA"),
                                   QStringLiteral("ratioAbs"),
                                   QStringLiteral("phaseShiftRad"),
                                   QStringLiteral("resistanceOhm"),
                                   QStringLiteral("inductanceH"),
                                   QStringLiteral("noLoadCurrentPu"),
                                   QStringLiteral("noLoadLossPu")}
                   : QSet<QString>{QStringLiteral("nominalVoltagePrimaryV"),
                                   QStringLiteral("nominalVoltageSecondaryV"),
                                   QStringLiteral("ratedPowerVA"),
                                   QStringLiteral("ratioAbs"),
                                   QStringLiteral("phaseShiftRad"),
                                   QStringLiteral("resistanceOhm"),
                                   QStringLiteral("inductanceH")})
        : kind == QStringLiteral("inductor")
            ? QSet<QString>{QStringLiteral("inductanceH")}
        : kind == QStringLiteral("piecewise-linear-inductor")
            ? QSet<QString>{QStringLiteral("inductanceH"),
                            QStringLiteral("kneeCurrentA"),
                            QStringLiteral("saturationCurrentA"),
                            QStringLiteral("saturationInductanceH")}
        : kind == QStringLiteral("ssn-inductor")
            ? QSet<QString>{QStringLiteral("inductanceH")}
        : kind == QStringLiteral("ssn-capacitor")
            ? QSet<QString>{QStringLiteral("capacitanceF")}
        : kind == QStringLiteral("capacitor")
            ? QSet<QString>{QStringLiteral("capacitanceF")}
        : kind == QStringLiteral("shunt")
            ? QSet<QString>{QStringLiteral("conductanceS"),
                            QStringLiteral("susceptanceS")}
        : kind == QStringLiteral("series-switch") ||
                kind == QStringLiteral("switch")
            ? QSet<QString>{QStringLiteral("openResistanceOhm"),
                            QStringLiteral("closedResistanceOhm"),
                            QStringLiteral("closed")}
        : kind == QStringLiteral("synchronous-generator-ideal")
            ? QSet<QString>{QStringLiteral("ratedApparentPowerVA"),
                            QStringLiteral("activePowerW"),
                            QStringLiteral("voltageV")}
        : kind == QStringLiteral("synchronous-generator-transient-stability")
            ? QSet<QString>{QStringLiteral("ratedApparentPowerVA"),
                            QStringLiteral("activePowerW"),
                            QStringLiteral("voltageV"),
                            QStringLiteral("inertiaSeconds"),
                            QStringLiteral("resistancePu"),
                            QStringLiteral("transientReactancePu"),
                            QStringLiteral("dampingPu")}
        : kind.startsWith(QStringLiteral("synchronous-generator-")) &&
                (kind.endsWith(QStringLiteral("vbr")) ||
                 kind == QStringLiteral("synchronous-generator-4pcm") ||
                 kind ==
                     QStringLiteral("synchronous-generator-dq-trapezoidal") ||
                 kind == QStringLiteral("synchronous-generator-dq-ode"))
            ? ((kind ==
                    QStringLiteral("synchronous-generator-dq-trapezoidal") ||
                kind == QStringLiteral("synchronous-generator-dq-ode") ||
                kind == QStringLiteral("synchronous-generator-vbr"))
                   ? QSet<QString>{QStringLiteral("ratedApparentPowerVA"),
                                   QStringLiteral("activePowerW"),
                                   QStringLiteral("voltageV"),
                                   QStringLiteral("inertiaSeconds"),
                                   QStringLiteral("xdPu"),
                                   QStringLiteral("xqPu"),
                                   QStringLiteral("xdTransientPu"),
                                   QStringLiteral("xqTransientPu"),
                                   QStringLiteral("td0TransientSeconds"),
                                   QStringLiteral("tq0TransientSeconds"),
                                   QStringLiteral("xdSubtransientPu"),
                                   QStringLiteral("xqSubtransientPu"),
                                   QStringLiteral("td0SubtransientSeconds"),
                                   QStringLiteral("tq0SubtransientSeconds"),
                                   QStringLiteral("poleNumber"),
                                   QStringLiteral("nominalFieldCurrentA"),
                                   QStringLiteral("statorResistancePu"),
                                   QStringLiteral("leakageInductancePu")}
                   : QSet<QString>{QStringLiteral("ratedApparentPowerVA"),
                                   QStringLiteral("activePowerW"),
                                   QStringLiteral("voltageV"),
                                   QStringLiteral("inertiaSeconds"),
                                   QStringLiteral("xdPu"),
                                   QStringLiteral("xqPu"),
                                   QStringLiteral("x0Pu"),
                                   QStringLiteral("xdTransientPu"),
                                   QStringLiteral("xqTransientPu"),
                                   QStringLiteral("td0TransientSeconds"),
                                   QStringLiteral("tq0TransientSeconds"),
                                   QStringLiteral("xdSubtransientPu"),
                                   QStringLiteral("xqSubtransientPu"),
                                   QStringLiteral("td0SubtransientSeconds"),
                                   QStringLiteral("tq0SubtransientSeconds"),
                                   QStringLiteral("dampingPu")})
        : kind == QStringLiteral("ssn-gfm")
            ? QSet<QString>{QStringLiteral("ratedApparentPowerVA"),
                            QStringLiteral("activePowerW"),
                            QStringLiteral("voltageV"),
                            QStringLiteral("virtualInertia"),
                            QStringLiteral("dampingCoefficient"),
                            QStringLiteral("voltageDroopGain"),
                            QStringLiteral("reactiveIntegralGain"),
                            QStringLiteral("reactivePowerDroopGain"),
                            QStringLiteral("reactiveDroopCutoffHz")}
        : kind == QStringLiteral("vsi-state-space")
            ? QSet<QString>{QStringLiteral("activePowerW"),
                            QStringLiteral("reactivePowerVar"),
                            QStringLiteral("filterInductanceH"),
                            QStringLiteral("filterCapacitanceF"),
                            QStringLiteral("filterResistanceOhm"),
                            QStringLiteral("couplingResistanceOhm")}
        : kind == QStringLiteral("ssn-gfl") ||
                kind == QStringLiteral("ssn-gfl-split")
            ? QSet<QString>{QStringLiteral("activePowerW"),
                            QStringLiteral("reactivePowerVar"),
                            QStringLiteral("filterInductanceH"),
                            QStringLiteral("filterCapacitanceF"),
                            QStringLiteral("filterResistanceOhm"),
                            QStringLiteral("couplingResistanceOhm"),
                            QStringLiteral("pllKp"),
                            QStringLiteral("pllKi"),
                            QStringLiteral("powerFilterCutoffHz"),
                            QStringLiteral("powerKp"),
                            QStringLiteral("powerKi"),
                            QStringLiteral("currentKp"),
                            QStringLiteral("currentKi")}
        : kind == QStringLiteral("ssn-induction-motor")
            ? QSet<QString>{QStringLiteral("activePowerW"),
                            QStringLiteral("reactivePowerVar"),
                            QStringLiteral("polePairs"),
                            QStringLiteral("statorResistanceOhm"),
                            QStringLiteral("rotorResistanceOhm"),
                            QStringLiteral("statorInductanceH"),
                            QStringLiteral("rotorInductanceH"),
                            QStringLiteral("mutualInductanceH"),
                            QStringLiteral("rotorInertiaKgM2"),
                            QStringLiteral("mechanicalDampingNmS")}
        : kind == QStringLiteral("vsi-voltage-control-vco")
            ? QSet<QString>{QStringLiteral("ratedApparentPowerVA"),
                            QStringLiteral("activePowerW"),
                            QStringLiteral("voltageV"),
                            QStringLiteral("filterInductanceH"),
                            QStringLiteral("filterCapacitanceF"),
                            QStringLiteral("filterResistanceOhm"),
                            QStringLiteral("couplingResistanceOhm")}
        : kind == QStringLiteral("ssn-synchronous-generator")
            ? QSet<QString>{QStringLiteral("ratedApparentPowerVA"),
                            QStringLiteral("activePowerW"),
                            QStringLiteral("voltageV"),
                            QStringLiteral("inertiaSeconds"),
                            QStringLiteral("resistancePu"),
                            QStringLiteral("xdTransientPu"),
                            QStringLiteral("xqTransientPu"),
                            QStringLiteral("xdPu"),
                            QStringLiteral("xqPu"),
                            QStringLiteral("td0TransientSeconds"),
                            QStringLiteral("tq0TransientSeconds"),
                            QStringLiteral("dampingPu")}
        : kind == QStringLiteral("pq-load") ||
                kind == QStringLiteral("rx-load") ||
                kind == QStringLiteral("gfl") ||
                kind == QStringLiteral("ssn-gfl") ||
                kind == QStringLiteral("ssn-gfl-split") ||
                kind == QStringLiteral("vsi-average-dq") ||
                kind == QStringLiteral("current-source") ||
                kind == QStringLiteral("controlled-current-source") ||
                kind == QStringLiteral("ssn-impedance-load")
            ? QSet<QString>{QStringLiteral("activePowerW"),
                            QStringLiteral("reactivePowerVar")}
        : kind == QStringLiteral("network-injection") ||
                kind == QStringLiteral("voltage-source") ||
                kind == QStringLiteral("controlled-voltage-source") ||
                kind == QStringLiteral("voltage-source-norton")
            ? (kind == QStringLiteral("voltage-source-norton")
                   ? QSet<QString>{QStringLiteral("voltageV"),
                                   QStringLiteral("resistanceOhm")}
                   : QSet<QString>{QStringLiteral("voltageV")})
            : QSet<QString>{};
    bool hasEditableNativeParameter = false;
    for (const QVariant &entry : canvasComponents) {
      const QVariantMap component = entry.toMap();
      if (component.value(QStringLiteral("id")).toString() != componentId)
        continue;
      const QVariant parameter =
          component.value(QStringLiteral("parameters")).toMap().value(key);
      hasEditableNativeParameter =
          parameter.isValid() && parameter.metaType().id() != QMetaType::Bool &&
          parameter.canConvert<double>();
      break;
    }
    if ((!supportedKeys.contains(key) && !hasEditableNativeParameter) ||
        value > 1e12 ||
        (key != QStringLiteral("susceptanceS") && value < 0.0) || value < -1e12)
      return;
    QVariantList components =
        m_configuration.value(QStringLiteral("emt3Components")).toList();
    for (QVariant &entry : components) {
      QVariantMap component = entry.toMap();
      if (component.value(QStringLiteral("id")).toString() != componentId)
        continue;
      QVariantMap parameters =
          component.value(QStringLiteral("parameters")).toMap();
      const QVariant currentValue = parameters.value(key);
      if ((key == QStringLiteral("closed") &&
           currentValue.toBool() == (value != 0.0)) ||
          (key != QStringLiteral("closed") && currentValue.isValid() &&
           currentValue.toDouble() == value))
        return;
      if (key == QStringLiteral("closed"))
        parameters.insert(key, value != 0.0);
      else {
        parameters.insert(key, value);
        if ((kind == QStringLiteral("transformer") ||
             kind == QStringLiteral("ssn-transformer")) &&
            (key == QStringLiteral("nominalVoltagePrimaryV") ||
             key == QStringLiteral("nominalVoltageSecondaryV"))) {
          const double primary =
              parameters.value(QStringLiteral("nominalVoltagePrimaryV"), 0.0)
                  .toDouble();
          const double secondary =
              parameters.value(QStringLiteral("nominalVoltageSecondaryV"), 0.0)
                  .toDouble();
          if (primary > 0.0 && secondary > 0.0)
            parameters.insert(QStringLiteral("ratioAbs"), primary / secondary);
        }
      }
      component.insert(QStringLiteral("parameters"), parameters);
      entry = component;
      m_configuration.insert(QStringLiteral("emt3Components"), components);
      emit configurationChanged();
      appendLog(QStringLiteral("Updated %1 on %2.").arg(key, componentId));
      return;
    }
    return;
  }
  if (kind == QStringLiteral("load")) {
    const QSet<QString> supportedKeys = {QStringLiteral("activePowerW"),
                                         QStringLiteral("activePowerKw"),
                                         QStringLiteral("activePowerMw"),
                                         QStringLiteral("reactivePowerVar"),
                                         QStringLiteral("reactivePowerKvar"),
                                         QStringLiteral("reactivePowerMvar"),
                                         QStringLiteral("resistanceOhm"),
                                         QStringLiteral("reactanceOhm")};
    if (!supportedKeys.contains(key) || value < 0.0 || value > 1e12)
      return;
    QVariantList loads =
        m_configuration.value(QStringLiteral("loads")).toList();
    for (QVariant &entry : loads) {
      QVariantMap load = entry.toMap();
      if (load.value(QStringLiteral("id")).toString() != componentId)
        continue;
      if (load.contains(key) && load.value(key).toDouble() == value)
        return;
      load.insert(key, value);
      entry = load;
      m_configuration.insert(QStringLiteral("loads"), loads);
      emit configurationChanged();
      appendLog(QStringLiteral(
                    "Updated %1 on load %2; run the case to refresh results.")
                    .arg(key, componentId));
      return;
    }
    return;
  }
  if (kind == QStringLiteral("source") &&
      m_templateId != QStringLiteral("ieee9-pf")) {
    const QSet<QString> supportedKeys = {
        QStringLiteral("activePowerW"),
        QStringLiteral("activePowerKw"),
        QStringLiteral("activePowerMw"),
        QStringLiteral("reactivePowerVar"),
        QStringLiteral("reactivePowerKvar"),
        QStringLiteral("reactivePowerMvar"),
        QStringLiteral("activePowerSetpointW"),
        QStringLiteral("activePowerSetpointKw"),
        QStringLiteral("activePowerSetpointMw"),
        QStringLiteral("reactivePowerSetpointVar"),
        QStringLiteral("reactivePowerSetpointKvar"),
        QStringLiteral("reactivePowerSetpointMvar"),
        QStringLiteral("voltageV"),
        QStringLiteral("voltageSetpointV"),
        QStringLiteral("ratedPowerVA"),
        QStringLiteral("ratedPowerKVA"),
        QStringLiteral("ratedPowerMVA"),
        QStringLiteral("resistanceOhm"),
        QStringLiteral("reactanceOhm"),
        QStringLiteral("reactancePu")};
    if (!supportedKeys.contains(key) || value < 0.0 || value > 1e12 ||
        ((key.contains(QStringLiteral("voltage"), Qt::CaseInsensitive) ||
          key.startsWith(QStringLiteral("ratedPower"))) &&
         value <= 0.0))
      return;
    QVariantList generators =
        m_configuration.value(QStringLiteral("generators")).toList();
    for (QVariant &entry : generators) {
      QVariantMap generator = entry.toMap();
      if (generator.value(QStringLiteral("id")).toString() != componentId)
        continue;
      if (generator.contains(key) && generator.value(key).toDouble() == value)
        return;
      generator.insert(key, value);
      entry = generator;
      m_configuration.insert(QStringLiteral("generators"), generators);
      emit configurationChanged();
      appendLog(
          QStringLiteral(
              "Updated %1 on generator %2; run the case to refresh results.")
              .arg(key, componentId));
      return;
    }
    return;
  }
  if (m_templateId == QStringLiteral("ieee9-pf")) {
    QVariantList baseComponents =
        m_configuration.value(QStringLiteral("baseComponents")).toList();
    for (QVariant &entry : baseComponents) {
      QVariantMap component = entry.toMap();
      if (component.value(QStringLiteral("id")).toString() != componentId)
        continue;
      const QString componentKind =
          component.value(QStringLiteral("kind")).toString();
      const QSet<QString> supported =
          componentKind == QStringLiteral("load")
              ? QSet<QString>{QStringLiteral("activePowerMw"),
                              QStringLiteral("reactivePowerMvar")}
          : componentKind == QStringLiteral("line")
              ? QSet<QString>{QStringLiteral("resistanceOhm"),
                              QStringLiteral("inductanceH"),
                              QStringLiteral("capacitanceF"),
                              QStringLiteral("conductanceS")}
          : componentKind == QStringLiteral("transformer")
              ? QSet<QString>{QStringLiteral("nominalVoltagePrimaryV"),
                              QStringLiteral("nominalVoltageSecondaryV"),
                              QStringLiteral("ratioAbs"),
                              QStringLiteral("resistanceOhm"),
                              QStringLiteral("inductanceH")}
          : componentKind == QStringLiteral("source")
              ? QSet<QString>{QStringLiteral("activePowerKw"),
                              QStringLiteral("voltageV"),
                              QStringLiteral("ratedPowerKVA")}
              : QSet<QString>{};
      if (componentKind == QStringLiteral("source") &&
          key == QStringLiteral("activePowerKw") &&
          component.value(QStringLiteral("busType")).toString() ==
              QStringLiteral("Slack"))
        return;
      if (!supported.contains(key) || value < 0.0 || value > 1e12 ||
          ((key.contains(QStringLiteral("Voltage")) ||
            key == QStringLiteral("voltageV") ||
            key == QStringLiteral("inductanceH") ||
            key == QStringLiteral("resistanceOhm") ||
            key == QStringLiteral("ratioAbs")) &&
           value <= 0.0))
        return;
      if (component.contains(key) && component.value(key).toDouble() == value)
        return;
      component.insert(key, value);
      if (componentKind == QStringLiteral("transformer") &&
          (key == QStringLiteral("nominalVoltagePrimaryV") ||
           key == QStringLiteral("nominalVoltageSecondaryV"))) {
        const double primary =
            component.value(QStringLiteral("nominalVoltagePrimaryV"))
                .toDouble();
        const double secondary =
            component.value(QStringLiteral("nominalVoltageSecondaryV"))
                .toDouble();
        if (primary > 0.0 && secondary > 0.0)
          component.insert(QStringLiteral("ratioAbs"), primary / secondary);
      }
      entry = component;
      m_configuration.insert(QStringLiteral("baseComponents"), baseComponents);
      emit configurationChanged();
      appendLog(
          QStringLiteral("Updated %1 on %2; run the case to refresh results.")
              .arg(key, componentId));
      return;
    }
  }
  const bool ieee9 = m_templateId == QStringLiteral("ieee9-pf");
  const bool isLoad = kind == QStringLiteral("load");
  const bool isLine = kind == QStringLiteral("line");
  const bool isTransformer = kind == QStringLiteral("transformer");
  if ((isLoad && key != QStringLiteral("activePowerMw") &&
       key != QStringLiteral("reactivePowerMvar") &&
       key != QStringLiteral("activePowerKw") &&
       key != QStringLiteral("reactivePowerKvar")) ||
      (isLine && key != QStringLiteral("resistanceOhm") &&
       key != QStringLiteral("inductanceH") &&
       key != QStringLiteral("capacitanceF")) ||
      (isTransformer && (!ieee9 || (key != QStringLiteral("resistanceOhm") &&
                                    key != QStringLiteral("inductanceH")))) ||
      (!isLoad && !isLine && !isTransformer))
    return;
  if (isLoad) {
    const bool active = key == QStringLiteral("activePowerMw") ||
                        key == QStringLiteral("activePowerKw");
    if (value < 0.0 || value > (active ? (ieee9 ? 100000.0 : 100000000.0)
                                       : (ieee9 ? 100000.0 : 100000000.0)))
      return;
  } else if ((isLine && key != QStringLiteral("capacitanceF") &&
              value <= 0.0) ||
             (isLine && key == QStringLiteral("capacitanceF") && value < 0.0) ||
             (isTransformer && value < 0.0) || value > 1000.0) {
    return;
  }
  const QString listKey =
      isLoad ? (ieee9 ? QStringLiteral("extraLoads") : QStringLiteral("loads"))
             : (isTransformer ? QStringLiteral("extraTransformers")
                              : (ieee9 ? QStringLiteral("extraLines")
                                       : QStringLiteral("lines")));
  QVariantList items = m_configuration.value(listKey).toList();
  for (QVariant &entry : items) {
    QVariantMap item = entry.toMap();
    if (item.value(QStringLiteral("id")).toString() != componentId)
      continue;
    if (item.contains(key) && item.value(key).toDouble() == value)
      return;
    item.insert(key, value);
    entry = item;
    m_configuration.insert(listKey, items);
    emit configurationChanged();
    appendLog(QStringLiteral("Updated %1 on %2.").arg(key, componentId));
    return;
  }
}

bool GuiController::setComponentValues(const QVariantList &edits) {
  if (edits.isEmpty() || m_running || m_previewing)
    return false;

  const QVariantMap before = editorSnapshot();
  const QVariantMap beforeConfiguration = m_configuration;
  const auto findValue = [](const QVariantMap &configuration,
                            const QString &componentId,
                            const QString &key) -> QVariant {
    for (const QString &listKey :
         {QStringLiteral("emt3Components"), QStringLiteral("baseComponents"),
          QStringLiteral("generators"), QStringLiteral("loads"),
          QStringLiteral("extraLoads"), QStringLiteral("lines"),
          QStringLiteral("extraLines"), QStringLiteral("transformers"),
          QStringLiteral("extraTransformers")}) {
      for (const QVariant &entry : configuration.value(listKey).toList()) {
        const QVariantMap item = entry.toMap();
        if (item.value(QStringLiteral("id")).toString() != componentId)
          continue;
        const QVariantMap parameters =
            item.value(QStringLiteral("parameters")).toMap();
        if (parameters.contains(key))
          return parameters.value(key);
        return item.value(key);
      }
    }
    return {};
  };

  for (const QVariant &entry : edits) {
    const QVariantMap edit = entry.toMap();
    const QString id = edit.value(QStringLiteral("id")).toString();
    const QString key = edit.value(QStringLiteral("key")).toString();
    bool ok = false;
    const double value = edit.value(QStringLiteral("value")).toDouble(&ok);
    const QVariant current = findValue(beforeConfiguration, id, key);
    if (!ok || id.isEmpty() || key.isEmpty() || !current.isValid() ||
        current.metaType().id() == QMetaType::Bool || !std::isfinite(value) ||
        value > 1e12 || value < -1e12 ||
        (key != QStringLiteral("susceptanceS") && value < 0.0) ||
        ((key.endsWith(QStringLiteral("Ohm")) ||
          key.endsWith(QStringLiteral("H")) ||
          key == QStringLiteral("ratioAbs")) &&
         value <= 0.0))
      return false;
  }

  m_batchEditing = true;
  for (const QVariant &entry : edits) {
    const QVariantMap edit = entry.toMap();
    setComponentValue(edit.value(QStringLiteral("kind")).toString(),
                      edit.value(QStringLiteral("id")).toString(),
                      edit.value(QStringLiteral("key")).toString(),
                      edit.value(QStringLiteral("value")).toDouble());
  }
  m_batchEditing = false;

  for (const QVariant &entry : edits) {
    const QVariantMap edit = entry.toMap();
    const QString id = edit.value(QStringLiteral("id")).toString();
    const QString key = edit.value(QStringLiteral("key")).toString();
    const double requested = edit.value(QStringLiteral("value")).toDouble();
    const QVariant actual = findValue(m_configuration, id, key);
    if (!actual.isValid() || !actual.canConvert<double>() ||
        std::abs(actual.toDouble() - requested) >
            1e-9 * std::max(1.0, std::abs(requested))) {
      restoreUndoSnapshot(before);
      return false;
    }
  }

  if (editorSnapshot() == before)
    return true;
  recordUndoSnapshot();
  return true;
}

void GuiController::setConfigurationString(const QString &key,
                                           const QString &value) {
  if (m_configuration.value(key).toString() == value)
    return;
  m_configuration.insert(key, value);
  emit configurationChanged();
}

void GuiController::addBus() {
  QVariantList buses = m_configuration.value(QStringLiteral("buses")).toList();
  if (buses.size() >= 20)
    return;
  const int index = buses.size() + 1;
  const QString id = nextId(buses, QStringLiteral("bus"));
  const double angle =
      2.0 * 3.14159265358979323846 * (index - 1) / std::max(3, index);
  const double x = 0.5 + 0.34 * std::cos(angle),
               y = 0.5 + 0.34 * std::sin(angle);
  buses.push_back(QVariantMap{{"id", id},
                              {"name", QStringLiteral("Bus %1").arg(index)},
                              {"x", x},
                              {"y", y}});
  m_configuration.insert(QStringLiteral("buses"), buses);
  const QString previousBus =
      buses[index - 2].toMap().value(QStringLiteral("id")).toString();
  addLine(previousBus, id);
  emit configurationChanged();
  appendLog(QStringLiteral("Added %1 and connected it with a PiLine.")
                .arg(QStringLiteral("Bus %1").arg(index)));
}

void GuiController::removeBus(const QString &busId) {
  if (m_templateId == QStringLiteral("emt3-canvas")) {
    QVariantList buses =
        m_configuration.value(QStringLiteral("buses")).toList();
    for (qsizetype i = 0; i < buses.size(); ++i)
      if (buses[i].toMap().value(QStringLiteral("id")).toString() == busId) {
        buses.removeAt(i);
        m_configuration.insert(QStringLiteral("buses"), buses);
        QVariantList components =
            m_configuration.value(QStringLiteral("emt3Components")).toList();
        for (QVariant &value : components) {
          QVariantMap component = value.toMap();
          QVariantList connections =
              component.value(QStringLiteral("connections")).toList();
          for (QVariant &connection : connections)
            if (connection.toString() == busId)
              connection = QString{};
          component.insert(QStringLiteral("connections"), connections);
          value = component;
        }
        m_configuration.insert(QStringLiteral("emt3Components"), components);
        emit configurationChanged();
        appendLog(QStringLiteral("Removed bus %1 and cleared its connections.")
                      .arg(busId));
        return;
      }
    return;
  }
  if (m_templateId == QStringLiteral("ieee9-pf")) {
    QVariantList extraBuses =
        m_configuration.value(QStringLiteral("extraBuses")).toList();
    QVariantList remaining;
    for (const QVariant &value : extraBuses)
      if (value.toMap().value(QStringLiteral("id")).toString() != busId)
        remaining.push_back(value);
    if (remaining.size() == extraBuses.size())
      return;
    if (busId !=
        extraBuses.last().toMap().value(QStringLiteral("id")).toString()) {
      appendLog(QStringLiteral(
          "Remove added buses from the highest bus number down."));
      return;
    }
    QVariantList layout =
        m_configuration.value(QStringLiteral("layoutBuses")).toList();
    QVariantList remainingLayout;
    for (const QVariant &value : layout)
      if (value.toMap().value(QStringLiteral("id")).toString() != busId)
        remainingLayout.push_back(value);
    m_configuration.insert(QStringLiteral("extraBuses"), remaining);
    m_configuration.insert(QStringLiteral("layoutBuses"), remainingLayout);
    for (const QString &key :
         {QStringLiteral("extraLines"), QStringLiteral("extraTransformers")}) {
      QVariantList kept;
      for (const QVariant &value : m_configuration.value(key).toList()) {
        const QVariantMap item = value.toMap();
        if (item.value(QStringLiteral("from")).toString() != busId &&
            item.value(QStringLiteral("to")).toString() != busId)
          kept.push_back(value);
      }
      m_configuration.insert(key, kept);
    }
    QVariantList loads;
    for (const QVariant &value :
         m_configuration.value(QStringLiteral("extraLoads")).toList())
      if (value.toMap().value(QStringLiteral("bus")).toString() != busId)
        loads.push_back(value);
    m_configuration.insert(QStringLiteral("extraLoads"), loads);
    if (m_configuration.value(QStringLiteral("plotBus")).toString() == busId)
      m_configuration.insert(QStringLiteral("plotBus"), QStringLiteral("BUS5"));
    emit configurationChanged();
    appendLog(QStringLiteral("Removed the added bus and its attached blocks."));
    return;
  }
  if (busId == m_configuration.value(QStringLiteral("sourceBus")).toString())
    return;
  QVariantList buses = m_configuration.value(QStringLiteral("buses")).toList();
  if (buses.size() <= 2)
    return;
  QVariantList remainingBuses;
  for (const auto &value : buses)
    if (value.toMap().value(QStringLiteral("id")).toString() != busId)
      remainingBuses.push_back(value);
  if (remainingBuses.size() == buses.size())
    return;
  m_configuration.insert(QStringLiteral("buses"), remainingBuses);
  QVariantList lines;
  for (const auto &value :
       m_configuration.value(QStringLiteral("lines")).toList()) {
    const auto line = value.toMap();
    if (line.value(QStringLiteral("from")).toString() != busId &&
        line.value(QStringLiteral("to")).toString() != busId)
      lines.push_back(value);
  }
  m_configuration.insert(QStringLiteral("lines"), lines);
  QVariantList loads;
  for (const auto &value :
       m_configuration.value(QStringLiteral("loads")).toList())
    if (value.toMap().value(QStringLiteral("bus")).toString() != busId)
      loads.push_back(value);
  m_configuration.insert(QStringLiteral("loads"), loads);
  const auto activeBus =
      m_configuration.value(QStringLiteral("plotBus")).toString();
  if (activeBus == busId)
    m_configuration.insert(
        QStringLiteral("plotBus"),
        remainingBuses.last().toMap().value(QStringLiteral("id")));
  emit configurationChanged();
  appendLog(QStringLiteral("Removed bus and its attached lines and loads."));
}

void GuiController::moveBus(const QString &busId, double x, double y) {
  if (!std::isfinite(x) || !std::isfinite(y))
    return;
  const double newX = std::clamp(x, 0.06, 0.94);
  const double newY = std::clamp(y, 0.08, 0.92);
  if (m_templateId.startsWith(QStringLiteral("cpp-"))) {
    QVariantMap topology =
        m_configuration.value(QStringLiteral("genericTopology")).toMap();
    QVariantList buses = topology.value(QStringLiteral("buses")).toList();
    bool found = false;
    for (QVariant &value : buses) {
      QVariantMap bus = value.toMap();
      if (bus.value(QStringLiteral("id")).toString() != busId)
        continue;
      bus.insert(QStringLiteral("x"), newX);
      bus.insert(QStringLiteral("y"), newY);
      value = bus;
      found = true;
      break;
    }
    if (!found)
      return;
    topology.insert(QStringLiteral("buses"), buses);
    topology.insert(QStringLiteral("routes"), QVariantMap{});
    clearCppLayoutConnectionPorts(topology);
    m_configuration.insert(QStringLiteral("genericTopology"), topology);
    m_genericTopologyLayouts.insert(
        m_templateId, QVariantMap{{QStringLiteral("Quadratic"), topology}});
  } else {
    const QString key = m_templateId == QStringLiteral("ieee9-pf")
                            ? QStringLiteral("layoutBuses")
                            : QStringLiteral("buses");
    QVariantList buses = m_configuration.value(key).toList();
    bool found = false;
    for (QVariant &value : buses) {
      QVariantMap bus = value.toMap();
      if (bus.value(QStringLiteral("id")).toString() != busId)
        continue;
      bus.insert(QStringLiteral("x"), newX);
      bus.insert(QStringLiteral("y"), newY);
      value = bus;
      found = true;
      break;
    }
    if (!found)
      return;
    m_configuration.insert(key, buses);
  }
  // A bus drag changes only that bus. Connected components keep their own
  // positions; their wires are repainted from the new bus position.
  m_configuration.insert(QStringLiteral("diagramRoutes"), QVariantMap{});
  emit configurationChanged();
}

void GuiController::addLine(const QString &fromBus, const QString &toBus) {
  if (fromBus.isEmpty() || toBus.isEmpty() || fromBus == toBus)
    return;
  if (m_templateId == QStringLiteral("ieee9-pf")) {
    auto busNumber = [](const QString &id) {
      if (!id.startsWith(QStringLiteral("BUS"), Qt::CaseInsensitive))
        return 0;
      bool ok = false;
      const int n = id.mid(3).toInt(&ok);
      return ok ? n : 0;
    };
    const int from = busNumber(fromBus), to = busNumber(toBus);
    const int maxBus =
        9 + m_configuration.value(QStringLiteral("extraBuses")).toList().size();
    if (from < 4 || from > maxBus || to < 4 || to > maxBus)
      return;
    QVariantList lines =
        m_configuration.value(QStringLiteral("extraLines")).toList();
    if (lines.size() >= 32)
      return;
    const QString id = nextId(lines, QStringLiteral("extraLine"));
    lines.push_back(QVariantMap{{"id", id},
                                {"from", fromBus},
                                {"to", toBus},
                                {"resistanceOhm", 0.05},
                                {"inductanceH", 0.1},
                                {"capacitanceF", 0.1e-6}});
    m_configuration.insert(QStringLiteral("extraLines"), lines);
    emit configurationChanged();
    appendLog(QStringLiteral("Added IEEE 9-bus PiLine %1 between %2 and %3.")
                  .arg(id, fromBus, toBus));
    return;
  }
  const auto buses = m_configuration.value(QStringLiteral("buses")).toList();
  bool hasFrom = false, hasTo = false;
  for (const auto &bus : buses) {
    const QString id = bus.toMap().value(QStringLiteral("id")).toString();
    hasFrom = hasFrom || id == fromBus;
    hasTo = hasTo || id == toBus;
  }
  if (!hasFrom || !hasTo)
    return;
  QVariantList lines = m_configuration.value(QStringLiteral("lines")).toList();
  if (lines.size() >= 32)
    return;
  const QString id = nextId(lines, QStringLiteral("line"));
  lines.push_back(
      QVariantMap{{"id", id},
                  {"from", fromBus},
                  {"to", toBus},
                  {"resistanceOhm",
                   m_configuration.value(QStringLiteral("lineResistance"), 0.05)
                       .toDouble()}});
  m_configuration.insert(QStringLiteral("lines"), lines);
  emit configurationChanged();
  appendLog(
      QStringLiteral("Added PiLine %1 from %2 to %3.").arg(id, fromBus, toBus));
}

void GuiController::removeLine(const QString &lineId) {
  if (m_templateId == QStringLiteral("ieee9-pf")) {
    QVariantList lines,
        oldLines = m_configuration.value(QStringLiteral("extraLines")).toList();
    for (const auto &line : oldLines)
      if (line.toMap().value(QStringLiteral("id")).toString() != lineId)
        lines.push_back(line);
    if (lines.size() == oldLines.size())
      return;
    m_configuration.insert(QStringLiteral("extraLines"), lines);
    emit configurationChanged();
    appendLog(QStringLiteral("Removed IEEE 9-bus PiLine %1.").arg(lineId));
    return;
  }
  QVariantList lines,
      oldLines = m_configuration.value(QStringLiteral("lines")).toList();
  for (const auto &line : oldLines)
    if (line.toMap().value(QStringLiteral("id")).toString() != lineId)
      lines.push_back(line);
  if (lines.size() == oldLines.size())
    return;
  m_configuration.insert(QStringLiteral("lines"), lines);
  emit configurationChanged();
  appendLog(QStringLiteral("Removed PiLine %1.").arg(lineId));
}

void GuiController::addTransformer(const QString &fromBus,
                                   const QString &toBus) {
  if (m_templateId == QStringLiteral("ieee9-pf")) {
    if (fromBus == toBus)
      return;
    const int maxBus =
        9 + m_configuration.value(QStringLiteral("extraBuses")).toList().size();
    auto validBus = [maxBus](const QString &id) {
      if (!id.startsWith(QStringLiteral("BUS"), Qt::CaseInsensitive))
        return false;
      bool ok = false;
      const int n = id.mid(3).toInt(&ok);
      return ok && n >= 1 && n <= maxBus;
    };
    if (!validBus(fromBus) || !validBus(toBus))
      return;
    QVariantList transformers =
        m_configuration.value(QStringLiteral("extraTransformers")).toList();
    if (transformers.size() >= 16)
      return;
    const QString id = nextId(transformers, QStringLiteral("extraTransformer"));
    transformers.push_back(QVariantMap{{"id", id},
                                       {"from", fromBus},
                                       {"to", toBus},
                                       {"resistanceOhm", 0.0},
                                       {"inductanceH", 0.0808}});
    m_configuration.insert(QStringLiteral("extraTransformers"), transformers);
    emit configurationChanged();
    appendLog(
        QStringLiteral("Added IEEE 9-bus transformer %1 between %2 and %3.")
            .arg(id, fromBus, toBus));
  }
}

void GuiController::removeTransformer(const QString &transformerId) {
  if (m_templateId != QStringLiteral("ieee9-pf"))
    return;
  QVariantList transformers,
      old = m_configuration.value(QStringLiteral("extraTransformers")).toList();
  for (const auto &transformer : old)
    if (transformer.toMap().value(QStringLiteral("id")).toString() !=
        transformerId)
      transformers.push_back(transformer);
  if (transformers.size() == old.size())
    return;
  m_configuration.insert(QStringLiteral("extraTransformers"), transformers);
  emit configurationChanged();
  appendLog(
      QStringLiteral("Removed IEEE 9-bus transformer %1.").arg(transformerId));
}

void GuiController::addLoad(const QString &busId) {
  if (m_templateId == QStringLiteral("ieee9-pf")) {
    bool found = false;
    for (const QVariant &value :
         m_configuration.value(QStringLiteral("layoutBuses")).toList())
      found = found ||
              value.toMap().value(QStringLiteral("id")).toString() == busId;
    if (!found)
      return;
    QVariantList loads =
        m_configuration.value(QStringLiteral("extraLoads")).toList();
    if (loads.size() >= 32)
      return;
    const QString id = nextId(loads, QStringLiteral("extraLoad"));
    loads.push_back(QVariantMap{{"id", id},
                                {"bus", busId},
                                {"activePowerMw", 10.0},
                                {"reactivePowerMvar", 5.0}});
    m_configuration.insert(QStringLiteral("extraLoads"), loads);
    emit configurationChanged();
    appendLog(QStringLiteral("Added PQ load %1 at %2 to the IEEE 9-bus case.")
                  .arg(id, busId));
    return;
  }
  bool found = false;
  for (const auto &bus :
       m_configuration.value(QStringLiteral("buses")).toList())
    found =
        found || bus.toMap().value(QStringLiteral("id")).toString() == busId;
  if (!found)
    return;
  QVariantList loads = m_configuration.value(QStringLiteral("loads")).toList();
  if (loads.size() >= 32)
    return;
  const QString id = nextId(loads, QStringLiteral("load"));
  loads.push_back(QVariantMap{
      {"id", id},
      {"bus", busId},
      {"activePowerKw",
       m_configuration.value(QStringLiteral("loadActiveKw"), 100.0).toDouble()},
      {"reactivePowerKvar",
       m_configuration.value(QStringLiteral("loadReactiveKvar"), 50.0)
           .toDouble()}});
  m_configuration.insert(QStringLiteral("loads"), loads);
  emit configurationChanged();
  appendLog(QStringLiteral("Added PQ load %1 at %2.").arg(id, busId));
}

void GuiController::removeLoad(const QString &loadId) {
  if (m_templateId == QStringLiteral("ieee9-pf")) {
    QVariantList loads,
        oldLoads = m_configuration.value(QStringLiteral("extraLoads")).toList();
    for (const auto &load : oldLoads)
      if (load.toMap().value(QStringLiteral("id")).toString() != loadId)
        loads.push_back(load);
    if (loads.size() == oldLoads.size())
      return;
    m_configuration.insert(QStringLiteral("extraLoads"), loads);
    emit configurationChanged();
    appendLog(QStringLiteral("Removed IEEE 9-bus PQ load %1.").arg(loadId));
    return;
  }
  QVariantList loads,
      oldLoads = m_configuration.value(QStringLiteral("loads")).toList();
  for (const auto &load : oldLoads)
    if (load.toMap().value(QStringLiteral("id")).toString() != loadId)
      loads.push_back(load);
  if (loads.size() == oldLoads.size())
    return;
  m_configuration.insert(QStringLiteral("loads"), loads);
  emit configurationChanged();
  appendLog(QStringLiteral("Removed PQ load %1.").arg(loadId));
}

QString GuiController::createComponent(const QString &kind, double x,
                                       double y) {
  if (!std::isfinite(x) || !std::isfinite(y))
    return {};
  const bool ieee9 = m_templateId == QStringLiteral("ieee9-pf");
  if (kind == QStringLiteral("bus")) {
    const QString busKey =
        ieee9 ? QStringLiteral("layoutBuses") : QStringLiteral("buses");
    QVariantList buses = m_configuration.value(busKey).toList();
    const int busLimit = (m_templateId == QStringLiteral("ieee39") ||
                          m_templateId == QStringLiteral("ieee118") ||
                          m_templateId == QStringLiteral("cim-import"))
                             ? 200
                             : 20;
    if (buses.size() >= busLimit) {
      appendLog(
          QStringLiteral("This case supports up to %1 buses.").arg(busLimit));
      return {};
    }
    const QString id = ieee9 ? QStringLiteral("BUS%1").arg(buses.size() + 1)
                             : nextId(buses, QStringLiteral("bus"));
    const int number = buses.size() + 1;
    QVariantMap bus{{"id", id},
                    {"name", QStringLiteral("Bus %1").arg(number)},
                    {"x", std::clamp(x, 0.05, 0.95)},
                    {"y", std::clamp(y, 0.08, 0.92)}};
    if (!ieee9) {
      double nominalVoltageV =
          m_configuration.contains(QStringLiteral("nominalVoltageV"))
              ? m_configuration.value(QStringLiteral("nominalVoltageV"))
                    .toDouble()
              : m_configuration.value(QStringLiteral("sourceVoltageKv"), 230.0)
                        .toDouble() *
                    1000.0;
      double nearestDistance = std::numeric_limits<double>::infinity();
      for (const QVariant &existingValue : std::as_const(buses)) {
        const QVariantMap existing = existingValue.toMap();
        const double dx = existing.value(QStringLiteral("x")).toDouble() - x;
        const double dy = existing.value(QStringLiteral("y")).toDouble() - y;
        const double distance = dx * dx + dy * dy;
        if (distance < nearestDistance) {
          nearestDistance = distance;
          nominalVoltageV =
              existing.value(QStringLiteral("nominalVoltageV"), nominalVoltageV)
                  .toDouble();
        }
      }
      bus.insert(QStringLiteral("nominalVoltageV"), nominalVoltageV);
    }
    buses.push_back(bus);
    m_configuration.insert(busKey, buses);
    if (ieee9) {
      QVariantList electricalBuses =
          m_configuration.value(QStringLiteral("extraBuses")).toList();
      electricalBuses.push_back(
          QVariantMap{{"id", id}, {"baseVoltageKv", 230.0}});
      m_configuration.insert(QStringLiteral("extraBuses"), electricalBuses);
    }
    emit configurationChanged();
    appendLog(QStringLiteral("Dropped a bus block onto the diagram."));
    return id;
  }
  const bool benchmarkTemplate = m_templateId == QStringLiteral("ieee9-pf") ||
                                 m_templateId == QStringLiteral("ieee39") ||
                                 m_templateId == QStringLiteral("ieee118") ||
                                 m_templateId == QStringLiteral("cim-import");
  if (m_templateId == QStringLiteral("emt3-canvas") || benchmarkTemplate) {
    double defaultNominalVoltageV =
        m_configuration
            .value(QStringLiteral("nominalVoltageV"),
                   m_configuration.value(QStringLiteral("sourceVoltageKv"), 0.4)
                           .toDouble() *
                       1000.0)
            .toDouble();
    if (ieee9) {
      for (const QVariant &value :
           m_configuration.value(QStringLiteral("baseComponents")).toList()) {
        const QVariantMap component = value.toMap();
        if (component.value(QStringLiteral("kind")).toString() ==
            QStringLiteral("source")) {
          defaultNominalVoltageV =
              component
                  .value(QStringLiteral("voltageV"), defaultNominalVoltageV)
                  .toDouble();
          break;
        }
      }
    }
    QVariantMap descriptor;
    for (const QVariant &value : emt3ComponentCatalog()) {
      const QVariantMap candidate = value.toMap();
      if (candidate.value(QStringLiteral("kind")).toString() == kind) {
        descriptor = candidate;
        break;
      }
    }
    if (descriptor.isEmpty()) {
      appendLog(
          QStringLiteral("That component is not in the component library."));
      return {};
    }
    QVariantList components =
        m_configuration.value(QStringLiteral("emt3Components")).toList();
    if (components.size() >= 128) {
      appendLog(QStringLiteral("A canvas case supports up to 128 components."));
      return {};
    }
    const QString id = nextId(components, kind + QLatin1Char('_'));
    QVariantList connections;
    const int terminalCount =
        descriptor.value(QStringLiteral("terminalCount")).toInt();
    for (int port = 0; port < terminalCount; ++port)
      connections.push_back(QString{});
    QVariantMap parameters;
    if (kind == QStringLiteral("network-injection") ||
        kind == QStringLiteral("voltage-source") ||
        kind == QStringLiteral("controlled-voltage-source") ||
        kind == QStringLiteral("voltage-source-norton")) {
      parameters = {{"voltageV", defaultNominalVoltageV}};
      if (kind == QStringLiteral("voltage-source-norton"))
        parameters.insert(QStringLiteral("resistanceOhm"), 0.1);
    } else if (kind == QStringLiteral("pi-line") ||
               kind == QStringLiteral("ssn-pi-line"))
      parameters = {{"resistanceOhm", 0.01},
                    {"inductanceH", 0.1e-3},
                    {"capacitanceF", 1e-6}};
    else if (kind == QStringLiteral("half-decoupling-line"))
      parameters = {{"resistanceOhm", 0.5},
                    {"inductanceH", 0.01},
                    {"capacitanceF", 1e-4}};
    else if (kind == QStringLiteral("transformer") ||
             kind == QStringLiteral("ssn-transformer"))
      parameters = {{"nominalVoltagePrimaryV", defaultNominalVoltageV},
                    {"nominalVoltageSecondaryV", defaultNominalVoltageV},
                    {"ratedPowerVA", 100000.0},
                    {"ratioAbs", 1.0},
                    {"phaseShiftRad", 0.0},
                    {"resistanceOhm", 0.01},
                    {"inductanceH", 0.1e-3}};
    if (kind == QStringLiteral("ssn-transformer")) {
      parameters.insert(QStringLiteral("noLoadCurrentPu"), 0.01);
      parameters.insert(QStringLiteral("noLoadLossPu"), 0.001);
    } else if (kind == QStringLiteral("rx-line"))
      parameters = {{"resistanceOhm", 0.01}, {"inductanceH", 0.1e-3}};
    else if (kind == QStringLiteral("resistor"))
      parameters = {{"resistanceOhm", 10.0}};
    else if (kind == QStringLiteral("series-resistor"))
      parameters = {{"resistanceOhm", 10.0}};
    else if (kind == QStringLiteral("inductor"))
      parameters = {{"inductanceH", 0.01}};
    else if (kind == QStringLiteral("piecewise-linear-inductor"))
      parameters = {{"inductanceH", 0.01},
                    {"kneeCurrentA", 100.0},
                    {"saturationCurrentA", 200.0},
                    {"saturationInductanceH", 0.001}};
    else if (kind == QStringLiteral("ssn-inductor"))
      parameters = {{"inductanceH", 0.5}};
    else if (kind == QStringLiteral("ssn-capacitor"))
      parameters = {{"capacitanceF", 10e-6}};
    else if (kind == QStringLiteral("ssn-rlc"))
      parameters = {{"resistanceOhm", 0.01},
                    {"inductanceH", 0.01},
                    {"capacitanceF", 10e-6}};
    else if (kind == QStringLiteral("capacitor"))
      parameters = {{"capacitanceF", 1e-6}};
    else if (kind == QStringLiteral("shunt"))
      parameters = {{"conductanceS", 1e-6}, {"susceptanceS", 0.0}};
    else if (kind == QStringLiteral("series-switch") ||
             kind == QStringLiteral("switch"))
      parameters = {{"openResistanceOhm", 1e6},
                    {"closedResistanceOhm", 1e-3},
                    {"closed", true}};
    else if (kind == QStringLiteral("synchronous-generator-ideal"))
      parameters = {{"ratedApparentPowerVA", 100000.0},
                    {"activePowerW", 30000.0},
                    {"voltageV", defaultNominalVoltageV}};
    else if (kind ==
             QStringLiteral("synchronous-generator-transient-stability"))
      parameters = {{"ratedApparentPowerVA", 100000.0},
                    {"activePowerW", 30000.0},
                    {"voltageV", defaultNominalVoltageV},
                    {"inertiaSeconds", 3.5},
                    {"resistancePu", 0.003},
                    {"transientReactancePu", 0.3},
                    {"dampingPu", 1.0}};
    else if (kind == QStringLiteral("ssn-induction-motor"))
      parameters = {{"activePowerW", 2818.25588286459},
                    {"reactivePowerVar", 3282.7396512536484},
                    {"polePairs", 2},
                    {"statorResistanceOhm", 2.0},
                    {"rotorResistanceOhm", 1.5},
                    {"statorInductanceH", 0.16},
                    {"rotorInductanceH", 0.16},
                    {"mutualInductanceH", 0.15},
                    {"rotorInertiaKgM2", 0.05},
                    {"mechanicalDampingNmS", 0.003183098861837907}};
    else if (kind == QStringLiteral("ssn-gfm"))
      parameters = {{"ratedApparentPowerVA", 100000.0},
                    {"activePowerW", 30000.0},
                    {"voltageV", defaultNominalVoltageV},
                    {"virtualInertia", 0.2},
                    {"dampingCoefficient", 25.0},
                    {"voltageDroopGain", 1.0 / 15.0},
                    {"reactiveIntegralGain", 0.3},
                    {"reactivePowerDroopGain", 1.0 / 15.0},
                    {"reactiveDroopCutoffHz", 10.0}};
    else if (kind == QStringLiteral("synchronous-generator-dq-trapezoidal") ||
             kind == QStringLiteral("synchronous-generator-dq-ode") ||
             kind == QStringLiteral("synchronous-generator-vbr"))
      parameters = {{"ratedApparentPowerVA", 100000.0},
                    {"activePowerW", 30000.0},
                    {"voltageV", defaultNominalVoltageV},
                    {"inertiaSeconds", 3.7},
                    {"xdPu", 1.8099},
                    {"xqPu", 1.7600},
                    {"xdTransientPu", 0.2999},
                    {"xqTransientPu", 0.6500},
                    {"xdSubtransientPu", 0.2299},
                    {"xqSubtransientPu", 0.2500},
                    {"td0TransientSeconds", 8.0669},
                    {"tq0TransientSeconds", 0.9991},
                    {"td0SubtransientSeconds", 0.0300},
                    {"tq0SubtransientSeconds", 0.0700},
                    {"poleNumber", 2},
                    {"nominalFieldCurrentA", 1300.0},
                    {"statorResistancePu", 0.003},
                    {"leakageInductancePu", 0.15}};
    else if (kind.startsWith(QStringLiteral("synchronous-generator-")) ||
             kind == QStringLiteral("ssn-synchronous-generator"))
      parameters = {{"ratedApparentPowerVA", 100000.0},
                    {"activePowerW", 30000.0},
                    {"voltageV", defaultNominalVoltageV},
                    {"inertiaSeconds", 3.5},
                    {"xdPu", 1.8},
                    {"xqPu", 1.7},
                    {"x0Pu", 0.1},
                    {"xdTransientPu", 0.3},
                    {"xqTransientPu", 0.55},
                    {"td0TransientSeconds", 8.0},
                    {"tq0TransientSeconds", 0.4},
                    {"xdSubtransientPu", 0.2},
                    {"xqSubtransientPu", 0.2},
                    {"td0SubtransientSeconds", 0.03},
                    {"tq0SubtransientSeconds", 0.05},
                    {"dampingPu", 0.0}};
    else if (kind == QStringLiteral("vsi-average-dq") ||
             kind == QStringLiteral("gfl"))
      parameters = {{"activePowerW", 10000.0}, {"reactivePowerVar", 5000.0}};
    else if (kind == QStringLiteral("ssn-gfl") ||
             kind == QStringLiteral("ssn-gfl-split"))
      parameters = {{"activePowerW", 10000.0},
                    {"reactivePowerVar", 5000.0},
                    {"filterInductanceH", 2e-3},
                    {"filterCapacitanceF", 10e-6},
                    {"filterResistanceOhm", 0.2},
                    {"couplingResistanceOhm", 0.2},
                    {"pllKp", 0.1},
                    {"pllKi", 10.0},
                    {"powerFilterCutoffHz", 20.0},
                    {"powerKp", 1e-3},
                    {"powerKi", 0.1},
                    {"currentKp", 0.2},
                    {"currentKi", 100.0}};
    else if (kind == QStringLiteral("vsi-state-space"))
      parameters = {
          {"activePowerW", 10000.0},    {"reactivePowerVar", 5000.0},
          {"filterInductanceH", 2e-3},  {"filterCapacitanceF", 10e-6},
          {"filterResistanceOhm", 0.2}, {"couplingResistanceOhm", 0.2}};
    else if (kind == QStringLiteral("vsi-voltage-control-vco"))
      parameters = {{"ratedApparentPowerVA", 100000.0},
                    {"activePowerW", 10000.0},
                    {"voltageV", defaultNominalVoltageV},
                    {"filterInductanceH", 100e-6},
                    {"filterCapacitanceF", 2.5e-3},
                    {"filterResistanceOhm", 2.07e-3},
                    {"couplingResistanceOhm", 10e-6}};
    else if (kind == QStringLiteral("pq-load") ||
             kind == QStringLiteral("rx-load") ||
             kind == QStringLiteral("current-source") ||
             kind == QStringLiteral("controlled-current-source") ||
             kind == QStringLiteral("ssn-impedance-load") ||
             kind == QStringLiteral("vsi-average-dq"))
      parameters = {{"activePowerW", 30000.0}, {"reactivePowerVar", 15000.0}};
    QVariantMap component{{"id", id},
                          {"kind", kind},
                          {"title", descriptor.value(QStringLiteral("title"))},
                          {"terminalCount", terminalCount},
                          {"connections", connections},
                          {"parameters", parameters},
                          {"x", std::clamp(x, 0.05, 0.95)},
                          {"y", std::clamp(y, 0.08, 0.92)}};
    components.push_back(component);
    m_configuration.insert(QStringLiteral("emt3Components"), components);
    emit configurationChanged();
    appendLog(QStringLiteral("Dropped %1 onto the canvas.")
                  .arg(descriptor.value(QStringLiteral("title")).toString()));
    return id;
  }
  QString key, prefix;
  QVariantMap item;
  if (kind == QStringLiteral("load")) {
    key = ieee9 ? QStringLiteral("extraLoads") : QStringLiteral("loads");
    prefix = ieee9 ? QStringLiteral("extraLoad") : QStringLiteral("load");
    item = {{"bus", ""}};
    if (ieee9) {
      item.insert(QStringLiteral("activePowerMw"), 10.0);
      item.insert(QStringLiteral("reactivePowerMvar"), 5.0);
    } else {
      item.insert(QStringLiteral("activePowerKw"),
                  m_configuration.value(QStringLiteral("loadActiveKw"), 100.0)
                      .toDouble());
      item.insert(
          QStringLiteral("reactivePowerKvar"),
          m_configuration.value(QStringLiteral("loadReactiveKvar"), 50.0)
              .toDouble());
    }
  } else if (kind == QStringLiteral("line")) {
    key = ieee9 ? QStringLiteral("extraLines") : QStringLiteral("lines");
    prefix = ieee9 ? QStringLiteral("extraLine") : QStringLiteral("line");
    item = {{"from", ""},
            {"to", ""},
            {"resistanceOhm",
             ieee9
                 ? 0.05
                 : m_configuration.value(QStringLiteral("lineResistance"), 0.05)
                       .toDouble()},
            {"inductanceH", 0.1},
            {"capacitanceF", 0.1e-6}};
  } else if (kind == QStringLiteral("transformer") && ieee9) {
    key = QStringLiteral("extraTransformers");
    prefix = QStringLiteral("extraTransformer");
    item = {{"from", ""},
            {"to", ""},
            {"resistanceOhm", 0.0},
            {"inductanceH", 0.0808}};
  } else {
    appendLog(QStringLiteral("That component is not available in this case."));
    return {};
  }

  QVariantList items = m_configuration.value(key).toList();
  const int limit = kind == QStringLiteral("transformer") ? 16 : 32;
  if (items.size() >= limit) {
    appendLog(QStringLiteral("The case has reached its component limit."));
    return {};
  }
  const QString id = nextId(items, prefix);
  item.insert(QStringLiteral("id"), id);
  item.insert(QStringLiteral("x"), std::clamp(x, 0.05, 0.95));
  item.insert(QStringLiteral("y"), std::clamp(y, 0.08, 0.92));
  items.push_back(item);
  m_configuration.insert(key, items);
  m_configuration.insert(QStringLiteral("diagramRoutes"), QVariantMap{});
  emit configurationChanged();
  appendLog(QStringLiteral("Dropped a %1 block onto the diagram.").arg(kind));
  return id;
}

void GuiController::connectComponent(const QString &kind,
                                     const QString &componentId,
                                     const QString &busId, int port,
                                     int busPort) {
  const bool ieee9 = m_templateId == QStringLiteral("ieee9-pf");
  const QVariantList buses =
      ieee9 ? m_configuration.value(QStringLiteral("layoutBuses")).toList()
            : m_configuration.value(QStringLiteral("buses")).toList();
  bool busExists = false;
  for (const QVariant &value : buses)
    busExists = busExists ||
                value.toMap().value(QStringLiteral("id")).toString() == busId;
  if (!busExists) {
    appendLog(QStringLiteral("Connect to a bus on the diagram."));
    return;
  }

  const QVariantList canvasComponents =
      m_configuration.value(QStringLiteral("emt3Components")).toList();
  const bool isCanvasComponent =
      m_templateId == QStringLiteral("emt3-canvas") ||
      std::any_of(canvasComponents.cbegin(), canvasComponents.cend(),
                  [&componentId](const QVariant &value) {
                    return value.toMap().value(QStringLiteral("id")) ==
                           componentId;
                  });
  if (isCanvasComponent) {
    QVariantList components =
        m_configuration.value(QStringLiteral("emt3Components")).toList();
    for (QVariant &value : components) {
      QVariantMap component = value.toMap();
      if (component.value(QStringLiteral("id")).toString() != componentId ||
          component.value(QStringLiteral("kind")).toString() != kind)
        continue;
      QVariantList connections =
          component.value(QStringLiteral("connections")).toList();
      if (port < 0 || port >= connections.size()) {
        appendLog(QStringLiteral("That component port is not available."));
        return;
      }
      for (int other = 0; other < connections.size(); ++other) {
        if (other != port && connections[other].toString() == busId) {
          appendLog(QStringLiteral(
              "A component cannot connect both ends to the same bus."));
          return;
        }
      }
      connections[port] = busId;
      if (m_templateId != QStringLiteral("emt3-canvas")) {
        double connectedVoltage = 0.0;
        for (const QVariant &busValue : buses) {
          const QVariantMap bus = busValue.toMap();
          if (bus.value(QStringLiteral("id")).toString() == busId) {
            connectedVoltage =
                bus.value(QStringLiteral("nominalVoltageV")).toDouble();
            break;
          }
        }
        if (connectedVoltage <= 0.0 && ieee9) {
          for (const QVariant &baseValue :
               m_configuration.value(QStringLiteral("baseComponents"))
                   .toList()) {
            const QVariantMap base = baseValue.toMap();
            if (base.value(QStringLiteral("kind")).toString() ==
                QStringLiteral("source")) {
              if (base.value(QStringLiteral("bus")).toString() == busId)
                connectedVoltage =
                    base.value(QStringLiteral("voltageV")).toDouble();
            } else if (base.value(QStringLiteral("kind")).toString() ==
                       QStringLiteral("transformer")) {
              if (base.value(QStringLiteral("from")).toString() == busId)
                connectedVoltage =
                    base.value(QStringLiteral("nominalVoltagePrimaryV"))
                        .toDouble();
              else if (base.value(QStringLiteral("to")).toString() == busId)
                connectedVoltage =
                    base.value(QStringLiteral("nominalVoltageSecondaryV"))
                        .toDouble();
            }
          }
          for (const QVariant &extraValue :
               m_configuration.value(QStringLiteral("extraBuses")).toList()) {
            const QVariantMap extra = extraValue.toMap();
            if (extra.value(QStringLiteral("id")).toString() == busId)
              connectedVoltage =
                  extra.value(QStringLiteral("baseVoltageKv"), 230.0)
                      .toDouble() *
                  1000.0;
          }
          if (connectedVoltage <= 0.0)
            connectedVoltage = 230000.0;
        }
        QVariantMap parameters =
            component.value(QStringLiteral("parameters")).toMap();
        if (connectedVoltage > 0.0) {
          const bool generator =
              kind.startsWith(QStringLiteral("synchronous-generator-")) ||
              kind == QStringLiteral("ssn-synchronous-generator") ||
              kind == QStringLiteral("ssn-gfm") ||
              kind == QStringLiteral("vsi-voltage-control-vco") ||
              kind == QStringLiteral("network-injection") ||
              kind == QStringLiteral("voltage-source") ||
              kind == QStringLiteral("controlled-voltage-source") ||
              kind == QStringLiteral("voltage-source-norton");
          if (generator)
            parameters.insert(QStringLiteral("voltageV"), connectedVoltage);
          if ((kind == QStringLiteral("transformer") ||
               kind == QStringLiteral("ssn-transformer")) &&
              port < 2) {
            parameters.insert(port == 0
                                  ? QStringLiteral("nominalVoltagePrimaryV")
                                  : QStringLiteral("nominalVoltageSecondaryV"),
                              connectedVoltage);
            const double primary =
                parameters.value(QStringLiteral("nominalVoltagePrimaryV"))
                    .toDouble();
            const double secondary =
                parameters.value(QStringLiteral("nominalVoltageSecondaryV"))
                    .toDouble();
            if (primary > 0.0 && secondary > 0.0)
              parameters.insert(QStringLiteral("ratioAbs"),
                                primary / secondary);
          }
          component.insert(QStringLiteral("parameters"), parameters);
        }
      }
      component.insert(QStringLiteral("connections"), connections);
      value = component;
      m_configuration.insert(QStringLiteral("emt3Components"), components);
      emit configurationChanged();
      appendLog(QStringLiteral("Connected %1 port %2 to %3.")
                    .arg(componentId)
                    .arg(port + 1)
                    .arg(busId));
      return;
    }
    return;
  }

  const QString key =
      kind == QStringLiteral("load")
          ? (ieee9 ? QStringLiteral("extraLoads") : QStringLiteral("loads"))
          : (kind == QStringLiteral("line")
                 ? (ieee9 ? QStringLiteral("extraLines")
                          : QStringLiteral("lines"))
                 : QStringLiteral("extraTransformers"));
  QVariantList items = m_configuration.value(key).toList();
  bool found = false;
  for (QVariant &value : items) {
    QVariantMap item = value.toMap();
    if (item.value(QStringLiteral("id")).toString() != componentId)
      continue;
    if (kind == QStringLiteral("line") && ieee9) {
      auto busNumber = [](const QString &id) {
        if (!id.startsWith(QStringLiteral("BUS"), Qt::CaseInsensitive))
          return 0;
        bool ok = false;
        const int number = id.mid(3).toInt(&ok);
        return ok ? number : 0;
      };
      const int maxBus =
          9 +
          m_configuration.value(QStringLiteral("extraBuses")).toList().size();
      if (busNumber(busId) < 4 || busNumber(busId) > maxBus) {
        appendLog(
            QStringLiteral("IEEE9 PiLines connect existing 230 kV buses."));
        return;
      }
    }
    const QString field =
        kind == QStringLiteral("load")
            ? QStringLiteral("bus")
            : (port == 0 ? QStringLiteral("from") : QStringLiteral("to"));
    const QString other =
        item.value(field == QStringLiteral("from") ? QStringLiteral("to")
                                                   : QStringLiteral("from"))
            .toString();
    if (kind != QStringLiteral("load") && !other.isEmpty() && other == busId) {
      appendLog(QStringLiteral("A component needs two different bus ends."));
      return;
    }
    item.insert(field, busId);
    item.insert(kind == QStringLiteral("load")
                    ? QStringLiteral("busPort")
                    : (port == 0 ? QStringLiteral("fromBusPort")
                                 : QStringLiteral("toBusPort")),
                busPort >= 0 && busPort <= 3 ? busPort : -1);
    value = item;
    found = true;
    break;
  }
  if (!found)
    return;
  m_configuration.insert(key, items);
  m_configuration.insert(QStringLiteral("diagramRoutes"), QVariantMap{});
  emit configurationChanged();
  appendLog(QStringLiteral("Connected %1 to %2.").arg(componentId, busId));
}

void GuiController::moveComponent(const QString &kind,
                                  const QString &componentId, double x,
                                  double y) {
  if (!std::isfinite(x) || !std::isfinite(y))
    return;
  if (m_templateId.startsWith(QStringLiteral("cpp-"))) {
    QVariantMap topology =
        m_configuration.value(QStringLiteral("genericTopology")).toMap();
    QVariantList components =
        topology.value(QStringLiteral("components")).toList();
    for (QVariant &value : components) {
      QVariantMap component = value.toMap();
      if (component.value(QStringLiteral("id")).toString() != componentId)
        continue;
      component.insert(QStringLiteral("x"), std::clamp(x, 0.05, 0.95));
      component.insert(QStringLiteral("y"), std::clamp(y, 0.08, 0.92));
      value = component;
      topology.insert(QStringLiteral("components"), components);
      topology.insert(QStringLiteral("routes"), QVariantMap{});
      clearCppLayoutConnectionPorts(topology);
      m_configuration.insert(QStringLiteral("genericTopology"), topology);
      m_genericTopologyLayouts.insert(
          m_templateId, QVariantMap{{QStringLiteral("Quadratic"), topology}});
      emit configurationChanged();
      return;
    }
    return;
  }
  const QVariantList canvasComponents =
      m_configuration.value(QStringLiteral("emt3Components")).toList();
  const bool isCanvasComponent =
      m_templateId == QStringLiteral("emt3-canvas") ||
      std::any_of(canvasComponents.cbegin(), canvasComponents.cend(),
                  [&componentId](const QVariant &value) {
                    return value.toMap().value(QStringLiteral("id")) ==
                           componentId;
                  });
  if (isCanvasComponent) {
    QVariantList components =
        m_configuration.value(QStringLiteral("emt3Components")).toList();
    for (QVariant &value : components) {
      QVariantMap component = value.toMap();
      if (component.value(QStringLiteral("id")).toString() != componentId)
        continue;
      component.insert(QStringLiteral("x"), std::clamp(x, 0.05, 0.95));
      component.insert(QStringLiteral("y"), std::clamp(y, 0.08, 0.92));
      value = component;
      m_configuration.insert(QStringLiteral("emt3Components"), components);
      emit configurationChanged();
      return;
    }
    return;
  }
  const double px = std::clamp(x, 0.05, 0.95);
  const double py = std::clamp(y, 0.08, 0.92);
  // Keep all diagram movement overrides in one place. Writing x/y into an
  // equipment record is ineffective when diagramPositions also contains the
  // auto-layout location, and leaves the rendered object at its old position.
  Q_UNUSED(kind);
  QVariantMap positions =
      m_configuration.value(QStringLiteral("diagramPositions")).toMap();
  positions.insert(componentId, QVariantMap{{QStringLiteral("x"), px},
                                            {QStringLiteral("y"), py}});
  m_configuration.insert(QStringLiteral("diagramPositions"), positions);
  m_configuration.insert(QStringLiteral("diagramRoutes"), QVariantMap{});
  emit configurationChanged();
}

void GuiController::autoLayout(const QString &layoutName, double canvasWidth,
                               double canvasHeight) {
  Q_UNUSED(layoutName);
  const QString selectedLayout = QStringLiteral("Grid-aware Graphviz");
  m_topologyLayoutName = selectedLayout;
  if (m_lastAutoLayoutTemplateId == m_templateId &&
      m_lastAutoLayoutConfiguration ==
          autoLayoutInputSignature(m_configuration))
    return;
  const QVariantMap layoutConfiguration =
      graphvizInputForTemplate(m_templateId, m_configuration);
  if (m_templateId.startsWith(QStringLiteral("cpp-"))) {
    if (layoutConfiguration.value(QStringLiteral("buses")).toList().isEmpty())
      return;
    try {
      const QVariantMap rendered = m_topologyLayout.renderLayout(
          m_templateId, layoutConfiguration, selectedLayout, canvasWidth,
          canvasHeight);
      QVariantMap positions =
          rendered.value(QStringLiteral("positions")).toMap();
      annotateRenderedOrientations(
          positions, layoutConfiguration,
          rendered.value(QStringLiteral("canvasWidth"), canvasWidth).toDouble(),
          rendered.value(QStringLiteral("canvasHeight"), canvasHeight)
              .toDouble());
      QVariantMap adjusted = rendered;
      adjusted.insert(QStringLiteral("positions"), positions);
      applyRenderedCppLayout(m_configuration, adjusted);
      m_genericTopologyLayouts.insert(
          m_templateId,
          QVariantMap{{QStringLiteral("Quadratic"),
                       m_configuration.value(QStringLiteral("genericTopology"))
                           .toMap()}});
      m_lastAutoLayoutTemplateId = m_templateId;
      m_lastAutoLayoutConfiguration = autoLayoutInputSignature(m_configuration);
      ++m_caseRevision;
      emit configurationChanged();
      appendLog(
          QStringLiteral("Arranged imported C++ topology using the %1 layout.")
              .arg(selectedLayout));
    } catch (const std::exception &error) {
      reportError(QStringLiteral("Topology layout failed"),
                  QString::fromUtf8(error.what()),
                  QStringLiteral("Check that the imported example exposes a "
                                 "valid connected topology."));
    }
    return;
  }
  const QString busesKey = layoutBusListKey(layoutConfiguration, m_templateId);
  if (layoutConfiguration.value(busesKey).toList().isEmpty()) {
    m_lastAutoLayoutTemplateId = m_templateId;
    m_lastAutoLayoutConfiguration = autoLayoutInputSignature(m_configuration);
    return;
  }

  try {
    const QVariantMap rendered = m_topologyLayout.renderLayout(
        m_templateId, layoutConfiguration, selectedLayout, canvasWidth,
        canvasHeight);
    QVariantMap renderedPositions =
        rendered.value(QStringLiteral("positions")).toMap();
    if (renderedPositions.isEmpty())
      throw std::runtime_error("Graphviz returned no layout coordinates.");
    const double resultWidth =
        rendered.value(QStringLiteral("canvasWidth"), canvasWidth).toDouble();
    const double resultHeight =
        rendered.value(QStringLiteral("canvasHeight"), canvasHeight).toDouble();
    annotateRenderedOrientations(renderedPositions, m_configuration,
                                 resultWidth, resultHeight);
    const QString busesKey = layoutBusListKey(m_configuration, m_templateId);
    QVariantList buses = m_configuration.value(busesKey).toList();
    for (QVariant &value : buses) {
      QVariantMap bus = value.toMap();
      const QString key =
          QStringLiteral("bus:") + bus.value(QStringLiteral("id")).toString();
      if (!renderedPositions.contains(key))
        continue;
      const QVariantMap point = renderedPositions.take(key).toMap();
      bus.insert(QStringLiteral("x"), point.value(QStringLiteral("x")));
      bus.insert(QStringLiteral("y"), point.value(QStringLiteral("y")));
      bus.insert(QStringLiteral("rotationDeg"),
                 point.value(QStringLiteral("rotationDeg"), 0));
      bus.insert(QStringLiteral("busbarLength"),
                 point.value(QStringLiteral("busbarLength"), 100.0));
      value = bus;
    }
    QVariantMap positions =
        m_configuration.value(QStringLiteral("diagramPositions")).toMap();
    for (auto it = renderedPositions.cbegin(); it != renderedPositions.cend();
         ++it) {
      if (it.key().startsWith(QStringLiteral("component:")))
        positions.insert(it.key().mid(10), it.value());
    }
    m_configuration.insert(busesKey, buses);
    m_configuration.insert(QStringLiteral("diagramPositions"), positions);
    m_configuration.insert(QStringLiteral("diagramRoutes"),
                           rendered.value(QStringLiteral("routes")));
    m_configuration.insert(QStringLiteral("diagramCanvasWidth"), resultWidth);
    m_configuration.insert(QStringLiteral("diagramCanvasHeight"), resultHeight);
    m_lastAutoLayoutTemplateId = m_templateId;
    m_lastAutoLayoutConfiguration = autoLayoutInputSignature(m_configuration);
    emit configurationChanged();
    if (!m_initializing)
      appendLog(QStringLiteral("Arranged blocks using the %1 topology layout.")
                    .arg(selectedLayout));
  } catch (const std::exception &error) {
    reportError(QStringLiteral("Topology layout failed"),
                QString::fromUtf8(error.what()),
                QStringLiteral("Check that the selected network has valid bus "
                               "and component connections."));
  }
}

void GuiController::autoLayoutAsync(const QString &layoutName,
                                    double canvasWidth, double canvasHeight) {
  Q_UNUSED(layoutName);
  const QString selectedLayout = QStringLiteral("Grid-aware Graphviz");
  m_topologyLayoutName = selectedLayout;
  if (m_lastAutoLayoutTemplateId == m_templateId &&
      m_lastAutoLayoutConfiguration ==
          autoLayoutInputSignature(m_configuration))
    return;
  const QVariantMap layoutConfiguration =
      graphvizInputForTemplate(m_templateId, m_configuration);
  const QString busesKey = layoutBusListKey(layoutConfiguration, m_templateId);
  if (layoutConfiguration.value(busesKey).toList().isEmpty()) {
    m_lastAutoLayoutTemplateId = m_templateId;
    m_lastAutoLayoutConfiguration = autoLayoutInputSignature(m_configuration);
    return;
  }
  if (m_layouting && m_layoutWorkerActive) {
    const bool sameActiveRequest =
        m_pendingLayoutName == selectedLayout &&
        m_pendingLayoutTemplateId == m_templateId &&
        m_pendingLayoutConfiguration == m_configuration;
    const bool sameDeferredRequest =
        m_hasDeferredLayout && m_deferredLayoutTemplateId == m_templateId &&
        m_deferredLayoutConfiguration == m_configuration;
    if (sameDeferredRequest) {
      m_deferredLayoutCanvasWidth = canvasWidth;
      m_deferredLayoutCanvasHeight = canvasHeight;
      return;
    }
    if (sameActiveRequest && !m_hasDeferredLayout)
      return;

    // Keep only the newest changed input while Graphviz finishes the active
    // request. The active result becomes stale, and the newest layout starts
    // after that worker exits instead of queuing parallel layout jobs.
    m_hasDeferredLayout = true;
    m_deferredLayoutTemplateId = m_templateId;
    m_deferredLayoutConfiguration = m_configuration;
    m_deferredLayoutCanvasWidth = canvasWidth;
    m_deferredLayoutCanvasHeight = canvasHeight;
    ++m_layoutRequestId;
    return;
  }

  const QString templateId = m_templateId;
  const QVariantMap configuration = m_configuration;
  const QVariantMap inputConfiguration = layoutConfiguration;
  const quint64 requestId = ++m_layoutRequestId;
  m_pendingLayoutName = selectedLayout;
  m_pendingLayoutTemplateId = templateId;
  m_pendingLayoutConfiguration = configuration;
  m_layoutWorkerActive = true;
  if (!m_layouting) {
    m_layouting = true;
    m_maxConcurrentLayoutWorkers->store(0);
    emit layoutingChanged();
  }

  const DpsimTopologyLayout layout = m_topologyLayout;
  const auto activeLayoutWorkers = m_activeLayoutWorkers;
  const auto maxConcurrentLayoutWorkers = m_maxConcurrentLayoutWorkers;
  auto *watcher = new QFutureWatcher<QVariantMap>(this);
  connect(
      watcher, &QFutureWatcher<QVariantMap>::finished, this,
      [this, watcher, templateId, selectedLayout, configuration,
       inputConfiguration, requestId, canvasWidth, canvasHeight]() {
        m_layoutWorkerActive = false;
        if (requestId != m_layoutRequestId) {
          watcher->deleteLater();
          if (m_hasDeferredLayout) {
            const QString deferredTemplateId = m_deferredLayoutTemplateId;
            const QVariantMap deferredConfiguration =
                m_deferredLayoutConfiguration;
            const double deferredCanvasWidth = m_deferredLayoutCanvasWidth;
            const double deferredCanvasHeight = m_deferredLayoutCanvasHeight;
            m_hasDeferredLayout = false;
            m_deferredLayoutTemplateId.clear();
            m_deferredLayoutConfiguration.clear();
            if (deferredTemplateId == m_templateId &&
                deferredConfiguration == m_configuration) {
              autoLayoutAsync(QString{}, deferredCanvasWidth,
                              deferredCanvasHeight);
              if (!m_layoutWorkerActive && m_layouting) {
                m_layouting = false;
                emit layoutingChanged();
              }
            } else {
              m_layouting = false;
              emit layoutingChanged();
            }
          } else {
            m_layouting = false;
            emit layoutingChanged();
          }
          return;
        }

        m_layouting = false;
        emit layoutingChanged();
        if (templateId != m_templateId ||
            selectedLayout != m_topologyLayoutName ||
            configuration != m_configuration) {
          appendLog(QStringLiteral(
              "Skipped a stale auto layout because the case changed."));
          watcher->deleteLater();
          return;
        }

        try {
          const QVariantMap rendered = watcher->result();
          QVariantMap renderedPositions =
              rendered.value(QStringLiteral("positions")).toMap();
          annotateRenderedOrientations(
              renderedPositions, inputConfiguration,
              rendered.value(QStringLiteral("canvasWidth"), canvasWidth)
                  .toDouble(),
              rendered.value(QStringLiteral("canvasHeight"), canvasHeight)
                  .toDouble());
          if (!renderedPositions.isEmpty()) {
            if (templateId.startsWith(QStringLiteral("cpp-"))) {
              QVariantMap adjusted = rendered;
              adjusted.insert(QStringLiteral("positions"), renderedPositions);
              applyRenderedCppLayout(m_configuration, adjusted);
              m_genericTopologyLayouts.insert(
                  templateId,
                  QVariantMap{
                      {QStringLiteral("Quadratic"),
                       m_configuration.value(QStringLiteral("genericTopology"))
                           .toMap()}});
              m_lastAutoLayoutTemplateId = templateId;
              m_lastAutoLayoutConfiguration =
                  autoLayoutInputSignature(m_configuration);
              emit configurationChanged();
              appendLog(
                  QStringLiteral(
                      "Arranged imported C++ topology using the %1 layout.")
                      .arg(selectedLayout));
              watcher->deleteLater();
              return;
            }
            const QString busesKey = layoutBusListKey(m_configuration,
                                                      templateId);
            QVariantList buses = m_configuration.value(busesKey).toList();
            for (QVariant &value : buses) {
              QVariantMap bus = value.toMap();
              const QString positionKey =
                  QStringLiteral("bus:") +
                  bus.value(QStringLiteral("id")).toString();
              if (!renderedPositions.contains(positionKey))
                continue;
              const QVariantMap point =
                  renderedPositions.take(positionKey).toMap();
              bus.insert(QStringLiteral("x"), point.value(QStringLiteral("x")));
              bus.insert(QStringLiteral("y"), point.value(QStringLiteral("y")));
              bus.insert(QStringLiteral("rotationDeg"),
                         point.value(QStringLiteral("rotationDeg"), 0));
              bus.insert(QStringLiteral("busbarLength"),
                         point.value(QStringLiteral("busbarLength"), 100.0));
              value = bus;
            }
            QVariantMap positions =
                m_configuration.value(QStringLiteral("diagramPositions"))
                    .toMap();
            for (auto it = renderedPositions.cbegin();
                 it != renderedPositions.cend(); ++it) {
              if (!it.key().startsWith(QStringLiteral("component:")))
                continue;
              positions.insert(it.key().mid(10), it.value());
            }
            m_configuration.insert(busesKey, buses);
            m_configuration.insert(QStringLiteral("diagramPositions"),
                                   positions);
            m_configuration.insert(QStringLiteral("diagramRoutes"),
                                   rendered.value(QStringLiteral("routes")));
            m_configuration.insert(
                QStringLiteral("diagramCanvasWidth"),
                rendered.value(QStringLiteral("canvasWidth"), canvasWidth));
            m_configuration.insert(
                QStringLiteral("diagramCanvasHeight"),
                rendered.value(QStringLiteral("canvasHeight"), canvasHeight));
            m_lastAutoLayoutTemplateId = templateId;
            m_lastAutoLayoutConfiguration =
                autoLayoutInputSignature(m_configuration);
            emit configurationChanged();
            if (!m_initializing)
              appendLog(QStringLiteral(
                            "Arranged blocks using the %1 topology layout.")
                            .arg(selectedLayout));
          } else {
            reportError(
                QStringLiteral("Topology layout failed"),
                QStringLiteral("The layout engine returned no positions."),
                QStringLiteral("Check that the imported network contains buses "
                               "and valid connections."));
          }
        } catch (const std::exception &error) {
          reportError(QStringLiteral("Topology layout failed"),
                      QString::fromUtf8(error.what()),
                      QStringLiteral("Check that the selected example exposes "
                                     "a valid connected topology."));
        }
        watcher->deleteLater();
      });
  watcher->setFuture(QtConcurrent::run(
      [layout, templateId, inputConfiguration, selectedLayout, canvasWidth,
       canvasHeight, activeLayoutWorkers, maxConcurrentLayoutWorkers]() {
        const int activeCount = activeLayoutWorkers->fetch_add(1) + 1;
        int maxCount = maxConcurrentLayoutWorkers->load();
        while (activeCount > maxCount &&
               !maxConcurrentLayoutWorkers->compare_exchange_weak(
                   maxCount, activeCount)) {
        }
        try {
          QVariantMap rendered =
              layout.renderLayout(templateId, inputConfiguration,
                                  selectedLayout, canvasWidth, canvasHeight);
          activeLayoutWorkers->fetch_sub(1);
          return rendered;
        } catch (...) {
          activeLayoutWorkers->fetch_sub(1);
          throw;
        }
      }));
}

void GuiController::deleteComponent(const QString &kind,
                                    const QString &componentId) {
  QVariantList components =
      m_configuration.value(QStringLiteral("emt3Components")).toList();
  const bool isCanvasComponent =
      m_templateId == QStringLiteral("emt3-canvas") ||
      std::any_of(components.cbegin(), components.cend(),
                  [&componentId](const QVariant &entry) {
                    return entry.toMap().value(QStringLiteral("id")) ==
                           componentId;
                  });
  if (isCanvasComponent && kind != QStringLiteral("bus")) {
    for (qsizetype i = 0; i < components.size(); ++i) {
      if (components[i].toMap().value(QStringLiteral("id")).toString() ==
          componentId) {
        components.removeAt(i);
        m_configuration.insert(QStringLiteral("emt3Components"), components);
        emit configurationChanged();
        appendLog(QStringLiteral("Removed EMT component %1.").arg(componentId));
        return;
      }
    }
    return;
  }
  if (kind == QStringLiteral("load")) {
    removeLoad(componentId);
  } else if (kind == QStringLiteral("line")) {
    removeLine(componentId);
  } else if (kind == QStringLiteral("transformer")) {
    removeTransformer(componentId);
  } else if (kind == QStringLiteral("bus")) {
    removeBus(componentId);
  }
}

QString GuiController::duplicateComponent(const QString &componentId, double x,
                                          double y) {
  if (componentId.isEmpty() || !std::isfinite(x) || !std::isfinite(y))
    return {};
  QVariantList components =
      m_configuration.value(QStringLiteral("emt3Components")).toList();
  for (const QVariant &value : std::as_const(components)) {
    QVariantMap component = value.toMap();
    if (component.value(QStringLiteral("id")).toString() != componentId)
      continue;
    const QString kind = component.value(QStringLiteral("kind")).toString();
    const QString id = nextId(components, kind + QLatin1Char('_'));
    component.insert(QStringLiteral("id"), id);
    component.insert(QStringLiteral("title"),
                     component.value(QStringLiteral("title"), kind).toString() +
                         QStringLiteral(" copy"));
    component.insert(QStringLiteral("x"), std::clamp(x, 0.04, 0.96));
    component.insert(QStringLiteral("y"), std::clamp(y, 0.06, 0.94));
    components.push_back(component);
    m_configuration.insert(QStringLiteral("emt3Components"), components);
    emit configurationChanged();
    appendLog(QStringLiteral("Duplicated %1 as %2.").arg(componentId, id));
    return id;
  }
  appendLog(QStringLiteral("This component cannot be duplicated in the "
                           "current model."));
  return {};
}

void GuiController::rotateComponent(const QString &componentId) {
  QVariantList components =
      m_configuration.value(QStringLiteral("emt3Components")).toList();
  for (QVariant &value : components) {
    QVariantMap component = value.toMap();
    if (component.value(QStringLiteral("id")).toString() != componentId)
      continue;
    const int rotation =
        (component.value(QStringLiteral("rotationDeg")).toInt() + 90) % 360;
    component.insert(QStringLiteral("rotationDeg"), rotation);
    value = component;
    m_configuration.insert(QStringLiteral("emt3Components"), components);
    emit configurationChanged();
    appendLog(QStringLiteral("Rotated %1 to %2 degrees.")
                  .arg(componentId)
                  .arg(rotation));
    return;
  }
}

void GuiController::setComponentPowerFlowRole(const QString &componentId,
                                              const QString &role) {
  static const QSet<QString> roles{QStringLiteral("PQ"), QStringLiteral("PV"),
                                   QStringLiteral("VD")};
  if (!roles.contains(role))
    return;
  QVariantList components =
      m_configuration.value(QStringLiteral("emt3Components")).toList();
  for (QVariant &value : components) {
    QVariantMap component = value.toMap();
    if (component.value(QStringLiteral("id")).toString() != componentId)
      continue;
    const QString kind = component.value(QStringLiteral("kind")).toString();
    if (!kind.startsWith(QStringLiteral("synchronous-generator")) &&
        kind != QStringLiteral("ssn-synchronous-generator") &&
        kind != QStringLiteral("ssn-gfm"))
      return;
    QVariantMap parameters =
        component.value(QStringLiteral("parameters")).toMap();
    if (parameters.value(QStringLiteral("powerFlowRole"),
                          QStringLiteral("PV")).toString() == role)
      return;
    parameters.insert(QStringLiteral("powerFlowRole"), role);
    component.insert(QStringLiteral("parameters"), parameters);
    value = component;
    m_configuration.insert(QStringLiteral("emt3Components"), components);
    invalidateResults();
    emit configurationChanged();
    appendLog(QStringLiteral("Assigned %1 as the %2 power-flow node.")
                  .arg(componentId, role));
    return;
  }
}

bool GuiController::saveCase(const QUrl &fileUrl) {
  const QString path = fileUrl.toLocalFile();
  if (path.isEmpty()) {
    appendLog(QStringLiteral("Save cancelled: choose a local case file."));
    return false;
  }
  QVariantMap portableWorkspace = m_workspaceState;
  QVariantList plotRuns =
      portableWorkspace.value(QStringLiteral("plotRuns")).toList();
  quint64 embeddedBytes = 0;
  const auto includeAttachment = [&embeddedBytes](qint64 size, QString *error) {
    if (size < 0 || size > MaximumEmbeddedArtifactBytes) {
      *error = QStringLiteral("A result attachment exceeds the 128 MiB "
                              "per-file limit.");
      return false;
    }
    embeddedBytes += static_cast<quint64>(size);
    if (embeddedBytes > MaximumEmbeddedProjectBytes) {
      *error = QStringLiteral("Result attachments exceed the 256 MiB `.sim` "
                              "project limit.");
      return false;
    }
    return true;
  };
  for (QVariant &plotRunValue : plotRuns) {
    QVariantMap plotRun = plotRunValue.toMap();
    const QString runId = plotRun.value(QStringLiteral("runId")).toString();
    const QString reference =
        plotRun.value(QStringLiteral("resultReference")).toString();
    if (runId.isEmpty() || reference.isEmpty())
      continue;
    if (!QFileInfo::exists(reference)) {
      plotRun.remove(QStringLiteral("resultReference"));
      plotRunValue = plotRun;
      continue;
    }

    QFile snapshotFile(reference);
    if (!snapshotFile.open(QIODevice::ReadOnly)) {
      reportError(QStringLiteral("Could not package project results"),
                  snapshotFile.errorString(),
                  QStringLiteral("Check that the archived result file is "
                                 "readable, then save the project again."));
      return false;
    }
    QString attachmentError;
    const qint64 originalSnapshotSize = snapshotFile.size();
    if (!includeAttachment(originalSnapshotSize, &attachmentError)) {
      reportError(QStringLiteral("Could not package project results"),
                  attachmentError,
                  QStringLiteral("Reduce the retained run history or export "
                                 "the results separately before saving."));
      return false;
    }
    const QByteArray snapshotBytes = snapshotFile.readAll();
    if (snapshotBytes.size() != originalSnapshotSize) {
      reportError(QStringLiteral("Could not package project results"),
                  QStringLiteral("The archived plot snapshot changed while "
                                 "it was being read."),
                  QStringLiteral("Run the case again to create a stable plot "
                                 "snapshot before saving."));
      return false;
    }
    QJsonParseError snapshotParseError{};
    const QJsonDocument snapshotDocument =
        QJsonDocument::fromJson(snapshotBytes, &snapshotParseError);
    if (snapshotParseError.error != QJsonParseError::NoError ||
        !snapshotDocument.isObject() ||
        snapshotDocument.object().value(QStringLiteral("runId")).toString() !=
            runId) {
      reportError(QStringLiteral("Could not package project results"),
                  QStringLiteral("The saved plot snapshot does not match run "
                                 "%1.")
                      .arg(runId),
                  QStringLiteral("Run the case again to create a valid plot "
                                 "snapshot before saving."));
      return false;
    }

    QVariantMap snapshot = snapshotDocument.object().toVariantMap();
    QVariantList rawSources =
        snapshot.value(QStringLiteral("rawDataSources")).toList();
    QVariantList embeddedRawFiles;
    for (qsizetype sourceIndex = 0; sourceIndex < rawSources.size();
         ++sourceIndex) {
      QVariantMap source = rawSources[sourceIndex].toMap();
      const QString sourcePath =
          source.value(QStringLiteral("path")).toString();
      if (sourcePath.isEmpty())
        continue;
      if (!QFileInfo::exists(sourcePath)) {
        source.remove(QStringLiteral("path"));
        source.insert(QStringLiteral("unavailableAtSave"), true);
        rawSources[sourceIndex] = source;
        continue;
      }
      QFile rawFile(sourcePath);
      if (!rawFile.open(QIODevice::ReadOnly)) {
        reportError(QStringLiteral("Could not package project results"),
                    rawFile.errorString(),
                    QStringLiteral("Check that the full-resolution result "
                                   "file is readable, then save again."));
        return false;
      }
      const qint64 rawFileSize = rawFile.size();
      if (!includeAttachment(rawFileSize, &attachmentError)) {
        reportError(QStringLiteral("Could not package project results"),
                    attachmentError,
                    QStringLiteral("Reduce the retained run history or "
                                   "export the results separately before "
                                   "saving."));
        return false;
      }
      const QByteArray rawBytes = rawFile.readAll();
      if (rawBytes.size() != rawFileSize) {
        reportError(QStringLiteral("Could not package project results"),
                    QStringLiteral("A full-resolution result file changed "
                                   "while it was being read."),
                    QStringLiteral("Wait for the simulation output to stop "
                                   "changing, then save again."));
        return false;
      }
      embeddedRawFiles.push_back(QVariantMap{
          {QStringLiteral("sourceIndex"), sourceIndex},
          {QStringLiteral("fileName"), QFileInfo(sourcePath).fileName()},
          {QStringLiteral("contentsZ"), compressedBase64(rawBytes)}});
      source.remove(QStringLiteral("path"));
      source.insert(QStringLiteral("embeddedRawIndex"), sourceIndex);
      rawSources[sourceIndex] = source;
    }
    snapshot.insert(QStringLiteral("rawDataSources"), rawSources);
    const QByteArray portableSnapshotBytes =
        QJsonDocument(QJsonObject::fromVariantMap(snapshot))
            .toJson(QJsonDocument::Compact);
    embeddedBytes -= static_cast<quint64>(originalSnapshotSize);
    if (!includeAttachment(portableSnapshotBytes.size(), &attachmentError)) {
      reportError(QStringLiteral("Could not package project results"),
                  attachmentError,
                  QStringLiteral("Reduce the retained run history or export "
                                 "the results separately before saving."));
      return false;
    }
    plotRun.insert(QStringLiteral("embeddedSnapshotZ"),
                   compressedBase64(portableSnapshotBytes));
    plotRun.insert(QStringLiteral("embeddedRawFiles"), embeddedRawFiles);
    plotRun.remove(QStringLiteral("resultReference"));
    plotRunValue = plotRun;
  }
  portableWorkspace.insert(QStringLiteral("plotRuns"), plotRuns);

  QJsonObject document;
  document.insert(QStringLiteral("formatId"), ProjectFormatId);
  document.insert(QStringLiteral("schemaVersion"), CurrentProjectSchemaVersion);
  document.insert(QStringLiteral("templateId"), m_templateId);
  document.insert(QStringLiteral("mode"), m_mode);
  document.insert(QStringLiteral("configuration"),
                  QJsonObject::fromVariantMap(m_configuration));
  document.insert(QStringLiteral("workspace"),
                  QJsonObject::fromVariantMap(portableWorkspace));
  document.insert(
      QStringLiteral("appearance"),
      QJsonObject{{QStringLiteral("canvasSymbolStyle"), m_symbolStyle}});
  QSaveFile output(path);
  const QByteArray bytes =
      QJsonDocument(document).toJson(QJsonDocument::Indented);
  if (bytes.size() > MaximumProjectFileBytes) {
    reportError(QStringLiteral("Could not save model"),
                QStringLiteral("The `.sim` project exceeds the 512 MiB file "
                               "limit."),
                QStringLiteral("Reduce the retained run history or export "
                               "the results separately before saving."));
    return false;
  }
  if (!output.open(QIODevice::WriteOnly) ||
      output.write(bytes) != bytes.size() || !output.commit()) {
    reportError(QStringLiteral("Could not save model"), output.errorString(),
                QStringLiteral("Choose a writable local folder and check that "
                               "the file is not locked."));
    return false;
  }
  if (m_writingRecoverySnapshot) {
    if (!m_recoveryAvailable) {
      m_recoveryAvailable = true;
      emit recoveryChanged();
    }
    appendLog(QStringLiteral("Autosaved an unsaved recovery copy."));
  } else {
    setProjectSaved(path);
    rememberNetworkLibraryProject(path, m_templateId, m_configuration);
    discardRecoverySnapshot();
    appendLog(QStringLiteral("Saved case to %1").arg(path));
  }
  return true;
}

bool GuiController::saveCurrentProject() {
  if (m_projectPath.isEmpty())
    return false;
  return saveCase(QUrl::fromLocalFile(m_projectPath));
}

bool GuiController::autosaveRecoverySnapshot() {
  // Never replace a previous session's draft until the user has chosen to
  // restore or discard it from the startup dialog.
  if ((m_recoveryAvailable && !m_recoveryDecisionMade) || !m_modified)
    return false;
  if (m_running || m_previewing || m_layouting)
    return false;
  if (!QDir().mkpath(QFileInfo(m_recoverySnapshotPath).absolutePath())) {
    appendActivityLog(QStringLiteral("Could not create the recovery folder."),
                      QStringLiteral("error"));
    return false;
  }
  m_writingRecoverySnapshot = true;
  const bool saved = saveCase(QUrl::fromLocalFile(m_recoverySnapshotPath));
  m_writingRecoverySnapshot = false;
  if (saved)
    m_recoveryDecisionMade = true;
  return saved;
}

bool GuiController::restoreRecoverySnapshot() {
  if (!m_recoveryAvailable || !QFileInfo::exists(m_recoverySnapshotPath)) {
    reportError(QStringLiteral("No recovery copy found"),
                QStringLiteral("The autosaved draft is no longer available."),
                QStringLiteral("Continue with the current project."));
    return false;
  }
  m_restoringRecoverySnapshot = true;
  const bool loaded = loadCase(QUrl::fromLocalFile(m_recoverySnapshotPath));
  m_restoringRecoverySnapshot = false;
  if (!loaded)
    return false;
  if (!m_projectPath.isEmpty()) {
    m_projectPath.clear();
    emit projectPathChanged();
  }
  m_savedProjectFingerprint.clear();
  m_recoveryDecisionMade = true;
  if (!m_modified) {
    m_modified = true;
    emit modifiedChanged();
  }
  appendLog(QStringLiteral("Restored the autosaved draft as an unsaved "
                           "project."));
  return true;
}

void GuiController::discardRecoverySnapshot() {
  if (!m_recoverySnapshotPath.isEmpty() &&
      QFileInfo::exists(m_recoverySnapshotPath) &&
      !QFile::remove(m_recoverySnapshotPath)) {
    appendActivityLog(QStringLiteral("Could not remove the recovery copy."),
                      QStringLiteral("error"));
    return;
  }
  if (m_recoveryAvailable) {
    m_recoveryAvailable = false;
    emit recoveryChanged();
  }
  m_recoveryDecisionMade = true;
}

void GuiController::setWorkspaceState(const QVariantMap &state) {
  if (m_workspaceState == state)
    return;
  m_workspaceState = state;
  emit workspaceStateChanged();
  updateProjectModified();
}

QString GuiController::archivePlotRunSnapshot(const QString &runId,
                                              const QVariantMap &result) {
  if (runId.trimmed().isEmpty() || result.isEmpty())
    return {};
  QString dataDirectory =
      QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
  if (dataDirectory.isEmpty())
    dataDirectory =
        QDir::homePath() + QStringLiteral("/.local/share/dpsim-gui");
  const QString archiveDirectory =
      QDir(dataDirectory).filePath(QStringLiteral("plot-results"));
  if (!QDir().mkpath(archiveDirectory)) {
    appendLog(
        QStringLiteral("Could not create the plot result archive folder."));
    return {};
  }
  QString safeRunId = runId;
  safeRunId.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_-]")),
                    QStringLiteral("-"));
  const QString path =
      QDir(archiveDirectory).filePath(safeRunId + QStringLiteral(".json"));
  const QByteArray bytes = QJsonDocument(QJsonObject::fromVariantMap(result))
                               .toJson(QJsonDocument::Compact);
  QSaveFile output(path);
  if (!output.open(QIODevice::WriteOnly) ||
      output.write(bytes) != bytes.size() || !output.commit()) {
    appendLog(QStringLiteral("Could not archive plot data for run %1: %2")
                  .arg(runId, output.errorString()));
    return {};
  }
  return path;
}

QVariantMap GuiController::loadPlotRunSnapshot(const QString &filePath) {
  QFile input(filePath);
  if (!input.open(QIODevice::ReadOnly)) {
    appendLog(
        QStringLiteral("Saved plot data is unavailable at %1.").arg(filePath));
    return {};
  }
  QJsonParseError parseError{};
  const QJsonDocument document =
      QJsonDocument::fromJson(input.readAll(), &parseError);
  if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
    appendLog(QStringLiteral("Saved plot data at %1 is invalid: %2")
                  .arg(filePath, parseError.errorString()));
    return {};
  }
  const QVariantMap snapshot = document.object().toVariantMap();
  for (const QVariant &sourceValue :
       snapshot.value(QStringLiteral("rawDataSources")).toList()) {
    if (sourceValue.toMap()
            .value(QStringLiteral("unavailableAtSave"))
            .toBool()) {
      appendLog(QStringLiteral("Full-resolution CSV data was unavailable "
                               "when this project was saved; archived plot "
                               "samples are still available."));
      break;
    }
    const QString sourcePath =
        sourceValue.toMap().value(QStringLiteral("path")).toString();
    if (!sourcePath.isEmpty() && !QFileInfo::exists(sourcePath)) {
      appendLog(QStringLiteral("Full-resolution CSV data is unavailable at %1; "
                               "the archived plot samples are still available.")
                    .arg(sourcePath));
      break;
    }
  }
  return snapshot;
}

void GuiController::loadPlotRunSnapshotAsync(const QString &runId,
                                             const QString &filePath) {
  if (runId.trimmed().isEmpty() || filePath.trimmed().isEmpty()) {
    emit plotRunSnapshotLoaded(
        runId, {}, QStringLiteral("The saved plot reference is empty."));
    return;
  }
  auto *watcher = new QFutureWatcher<QVariantMap>(this);
  connect(watcher, &QFutureWatcher<QVariantMap>::finished, this,
          [this, watcher, runId]() {
            const QVariantMap response = watcher->result();
            emit plotRunSnapshotLoaded(
                runId, response.value(QStringLiteral("result")).toMap(),
                response.value(QStringLiteral("error")).toString());
            watcher->deleteLater();
          });
  watcher->setFuture(QtConcurrent::run([filePath]() {
    QFile input(filePath);
    if (!input.open(QIODevice::ReadOnly))
      return QVariantMap{
          {QStringLiteral("error"),
           QStringLiteral("Saved plot data is unavailable at %1.")
               .arg(filePath)}};
    QJsonParseError parseError{};
    const QJsonDocument document =
        QJsonDocument::fromJson(input.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject())
      return QVariantMap{{QStringLiteral("error"),
                          QStringLiteral("Saved plot data at %1 is invalid: %2")
                              .arg(filePath, parseError.errorString())}};
    const QVariantMap snapshot = document.object().toVariantMap();
    for (const QVariant &sourceValue :
         snapshot.value(QStringLiteral("rawDataSources")).toList()) {
      if (sourceValue.toMap()
              .value(QStringLiteral("unavailableAtSave"))
              .toBool()) {
        return QVariantMap{
            {QStringLiteral("result"), snapshot},
            {QStringLiteral("error"),
             QStringLiteral("Full-resolution CSV data was unavailable when "
                            "this project was saved; archived plot samples "
                            "are still available.")}};
      }
      const QString sourcePath =
          sourceValue.toMap().value(QStringLiteral("path")).toString();
      if (!sourcePath.isEmpty() && !QFileInfo::exists(sourcePath)) {
        return QVariantMap{
            {QStringLiteral("result"), snapshot},
            {QStringLiteral("error"),
             QStringLiteral("Full-resolution CSV data is unavailable at %1; "
                            "the archived plot samples are still available.")
                 .arg(sourcePath)}};
      }
    }
    return QVariantMap{{QStringLiteral("result"), snapshot}};
  }));
}

QString GuiController::saveResultsCsv() {
  if (m_running || m_results.isEmpty()) {
    appendLog(
        QStringLiteral("There is no completed simulation run to export."));
    return {};
  }

  QString downloads =
      QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
  if (downloads.isEmpty())
    downloads =
        QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
  if (downloads.isEmpty())
    downloads = QDir::homePath();
  if (!QDir().mkpath(downloads)) {
    appendLog(
        QStringLiteral("Could not create the Downloads folder for the CSV."));
    return {};
  }

  QString caseName = m_templateId;
  caseName.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_-]")),
                   QStringLiteral("-"));
  const QString fileName =
      QStringLiteral("dpsim-%1-%2.csv")
          .arg(caseName, QDateTime::currentDateTime().toString(
                             QStringLiteral("yyyyMMdd-HHmmss")));
  const QString path = QDir(downloads).filePath(fileName);
  QSaveFile output(path);
  if (!output.open(QIODevice::WriteOnly | QIODevice::Text)) {
    appendLog(QStringLiteral("Could not save results CSV: %1")
                  .arg(output.errorString()));
    return {};
  }

  // Network-run plot samples are display-decimated. Export the original
  // solver CSV when available so this action always preserves full resolution.
  if (m_mode != QStringLiteral("PF")) {
    const QVariantList sources =
        m_results.value(QStringLiteral("rawDataSources")).toList();
    if (!sources.isEmpty()) {
      const QString sourcePath =
          sources.first().toMap().value(QStringLiteral("path")).toString();
      QFile source(sourcePath);
      if (!sourcePath.isEmpty() && source.open(QIODevice::ReadOnly)) {
        while (!source.atEnd()) {
          const QByteArray chunk = source.read(1024 * 1024);
          if (chunk.isEmpty() && source.error() != QFileDevice::NoError) {
            output.cancelWriting();
            appendLog(QStringLiteral("Could not read the full-resolution run "
                                     "CSV: %1")
                          .arg(source.errorString()));
            return {};
          }
          if (output.write(chunk) != chunk.size()) {
            output.cancelWriting();
            appendLog(QStringLiteral("Could not write the full-resolution run "
                                     "CSV: %1")
                          .arg(output.errorString()));
            return {};
          }
        }
        if (!output.commit()) {
          appendLog(QStringLiteral("Could not finish results CSV: %1")
                        .arg(output.errorString()));
          return {};
        }
        m_status = QStringLiteral("Full-resolution run CSV saved to Downloads");
        appendLog(
            QStringLiteral("Saved full-resolution run CSV to %1").arg(path));
        emit statusChanged();
        return path;
      }
    }
  }

  QTextStream stream(&output);
  const auto csvField = [](QString value) {
    value.replace(QLatin1Char('"'), QStringLiteral("\"\""));
    if (value.contains(QLatin1Char(',')) || value.contains(QLatin1Char('"')) ||
        value.contains(QLatin1Char('\n')) || value.contains(QLatin1Char('\r')))
      value = QLatin1Char('"') + value + QLatin1Char('"');
    return value;
  };
  const auto csvNumber = [](const QVariant &value) {
    bool ok = false;
    const double number = value.toDouble(&ok);
    return ok && std::isfinite(number) ? QString::number(number, 'g', 16)
                                       : QString{};
  };

  const QVariantList labels =
      m_results.value(QStringLiteral("labels")).toList();
  if (m_mode == QStringLiteral("PF")) {
    const QVariantList voltage =
        m_results.value(QStringLiteral("voltagePu")).toList();
    const QVariantList active =
        m_results.value(QStringLiteral("activePowerMw")).toList();
    const QVariantList reactive =
        m_results.value(QStringLiteral("reactivePowerMvar")).toList();
    stream << "Bus,Voltage (pu),Active power (MW),Reactive power (Mvar)\n";
    for (qsizetype row = 0; row < voltage.size(); ++row) {
      const QString bus = row < labels.size()
                              ? labels[row].toString()
                              : QStringLiteral("Bus %1").arg(row + 1);
      stream << csvField(bus) << ',' << csvNumber(voltage[row]) << ','
             << (row < active.size() ? csvNumber(active[row]) : QString{})
             << ','
             << (row < reactive.size() ? csvNumber(reactive[row]) : QString{})
             << '\n';
    }
    if (voltage.isEmpty()) {
      appendLog(
          QStringLiteral("The latest PF run has no bus results to export."));
      return {};
    }
  } else {
    QVariantList times = m_results.value(QStringLiteral("time")).toList();
    QVariantList plotSeries =
        m_results.value(QStringLiteral("plotSeries")).toList();
    if (plotSeries.isEmpty()) {
      for (const QString &key :
           {QStringLiteral("voltage"), QStringLiteral("current"),
            QStringLiteral("activePower"), QStringLiteral("reactivePower"),
            QStringLiteral("frequency")}) {
        const QVariantList values = m_results.value(key).toList();
        if (values.isEmpty())
          continue;
        QString unit = QStringLiteral("value");
        if (key == QStringLiteral("voltage"))
          unit = m_mode == QStringLiteral("EMT") ? QStringLiteral("V")
                                                 : QStringLiteral("V rms");
        else if (key == QStringLiteral("current"))
          unit = m_mode == QStringLiteral("EMT") ? QStringLiteral("A")
                                                 : QStringLiteral("A rms");
        else if (key == QStringLiteral("activePower"))
          unit = QStringLiteral("MW");
        else if (key == QStringLiteral("reactivePower"))
          unit = QStringLiteral("Mvar");
        else if (key == QStringLiteral("frequency"))
          unit = QStringLiteral("Hz");
        plotSeries.push_back(QVariantMap{{QStringLiteral("name"), key},
                                         {QStringLiteral("unit"), unit},
                                         {QStringLiteral("values"), values}});
      }
    }
    if (plotSeries.isEmpty()) {
      appendLog(
          QStringLiteral("The latest run has no plotted signals to export."));
      return {};
    }
    if (times.isEmpty())
      times =
          plotSeries.first().toMap().value(QStringLiteral("times")).toList();
    stream << "Time (s)";
    QList<QVariantList> valuesBySeries;
    qsizetype rowCount = times.size();
    for (const QVariant &entry : plotSeries) {
      const QVariantMap series = entry.toMap();
      QString heading = series.value(QStringLiteral("name")).toString();
      const QString unit = series.value(QStringLiteral("unit")).toString();
      if (!unit.isEmpty())
        heading += QStringLiteral(" (%1)").arg(unit);
      stream << ',' << csvField(heading);
      const QVariantList values =
          series.value(QStringLiteral("values")).toList();
      valuesBySeries.push_back(values);
      rowCount = qMax(rowCount, values.size());
    }
    stream << '\n';
    for (qsizetype row = 0; row < rowCount; ++row) {
      stream << (row < times.size() ? csvNumber(times[row])
                                    : QString::number(row));
      for (const QVariantList &values : valuesBySeries)
        stream << ','
               << (row < values.size() ? csvNumber(values[row]) : QString{});
      stream << '\n';
    }
  }

  stream.flush();
  if (stream.status() != QTextStream::Ok || !output.commit()) {
    appendLog(QStringLiteral("Could not finish results CSV: %1")
                  .arg(output.errorString()));
    return {};
  }
  m_status = QStringLiteral("Results CSV saved to Downloads");
  appendLog(QStringLiteral("Saved current run results to %1").arg(path));
  emit statusChanged();
  return path;
}

bool GuiController::exportPlotWorkspaceCsv(const QString &path,
                                           const QVariantList &columns) {
  if (path.isEmpty() || columns.isEmpty()) {
    appendLog(QStringLiteral(
        "Choose a local CSV file and select at least one plotted signal."));
    return false;
  }
  QSaveFile output(path);
  if (!output.open(QIODevice::WriteOnly | QIODevice::Text)) {
    appendLog(QStringLiteral("Could not export Plot Workspace CSV: %1")
                  .arg(output.errorString()));
    return false;
  }
  QTextStream stream(&output);
  const auto csvField = [](QString value) {
    value.replace(QLatin1Char('"'), QStringLiteral("\"\""));
    if (value.contains(QLatin1Char(',')) || value.contains(QLatin1Char('"')) ||
        value.contains(QLatin1Char('\n')) || value.contains(QLatin1Char('\r')))
      value = QLatin1Char('"') + value + QLatin1Char('"');
    return value;
  };
  const auto csvNumber = [](const QVariant &value) {
    bool ok = false;
    const double number = value.toDouble(&ok);
    return ok && std::isfinite(number) ? QString::number(number, 'g', 16)
                                       : QString{};
  };
  stream << "Run,Plot,Time (s),Category,Value,Unit\n";
  for (const QVariant &columnValue : columns) {
    const QVariantMap column = columnValue.toMap();
    const QString run =
        csvField(column.value(QStringLiteral("run")).toString());
    const QString plot =
        csvField(column.value(QStringLiteral("plot")).toString());
    const QString unit =
        csvField(column.value(QStringLiteral("unit")).toString());
    const QVariantList values = column.value(QStringLiteral("values")).toList();
    const QVariantList times = column.value(QStringLiteral("times")).toList();
    const QVariantList labels = column.value(QStringLiteral("labels")).toList();
    for (qsizetype row = 0; row < values.size(); ++row) {
      const QString time =
          row < times.size() ? csvNumber(times[row]) : QString{};
      const QString category =
          row < labels.size() ? csvField(labels[row].toString()) : QString{};
      stream << run << ',' << plot << ',' << time << ',' << category << ','
             << csvNumber(values[row]) << ',' << unit << '\n';
    }
  }
  stream.flush();
  if (stream.status() != QTextStream::Ok || !output.commit()) {
    appendLog(QStringLiteral("Could not finish Plot Workspace CSV: %1")
                  .arg(output.errorString()));
    return false;
  }
  m_status = QStringLiteral("Plot Workspace CSV exported");
  appendLog(
      QStringLiteral("Exported selected Plot Workspace data to %1").arg(path));
  emit statusChanged();
  return true;
}

bool GuiController::exportPlotWorkspaceImage(const QString &pngPath,
                                             const QString &path) {
  const QString format = QFileInfo(path).suffix().toLower();
  if (path.isEmpty() || !QFileInfo::exists(pngPath) ||
      (format != QStringLiteral("png") && format != QStringLiteral("pdf") &&
       format != QStringLiteral("svg"))) {
    appendLog(QStringLiteral(
        "Choose a PNG, PDF, or SVG file and wait for the plot image."));
    return false;
  }
  const QImage image(pngPath);
  QFile::remove(pngPath);
  if (image.isNull()) {
    appendLog(QStringLiteral("Could not read the Plot Workspace snapshot."));
    return false;
  }
  QSaveFile output(path);
  if (!output.open(QIODevice::WriteOnly)) {
    appendLog(QStringLiteral("Could not export Plot Workspace image: %1")
                  .arg(output.errorString()));
    return false;
  }
  bool saved = false;
  if (format == QStringLiteral("png")) {
    saved = image.save(&output, "PNG");
  } else if (format == QStringLiteral("pdf")) {
    QPdfWriter writer(&output);
    writer.setResolution(144);
    writer.setPageSize(
        QPageSize(QSizeF(image.width(), image.height()), QPageSize::Point));
    writer.setPageMargins(QMarginsF(0, 0, 0, 0));
    QPainter painter(&writer);
    if (painter.isActive()) {
      painter.drawImage(
          writer.pageLayout().paintRectPixels(writer.resolution()), image);
      painter.end();
      saved = true;
    }
  } else {
    QByteArray pngBytes;
    QBuffer buffer(&pngBytes);
    if (buffer.open(QIODevice::WriteOnly) && image.save(&buffer, "PNG")) {
      QXmlStreamWriter xml(&output);
      xml.writeStartDocument();
      xml.writeStartElement(QStringLiteral("svg"));
      xml.writeDefaultNamespace(QStringLiteral("http://www.w3.org/2000/svg"));
      xml.writeAttribute(QStringLiteral("width"),
                         QString::number(image.width()));
      xml.writeAttribute(QStringLiteral("height"),
                         QString::number(image.height()));
      xml.writeAttribute(
          QStringLiteral("viewBox"),
          QStringLiteral("0 0 %1 %2").arg(image.width()).arg(image.height()));
      xml.writeStartElement(QStringLiteral("image"));
      xml.writeAttribute(QStringLiteral("width"),
                         QString::number(image.width()));
      xml.writeAttribute(QStringLiteral("height"),
                         QString::number(image.height()));
      xml.writeAttribute(QStringLiteral("href"),
                         QStringLiteral("data:image/png;base64,%1")
                             .arg(QString::fromLatin1(pngBytes.toBase64())));
      xml.writeEndElement();
      xml.writeEndElement();
      xml.writeEndDocument();
      saved = !xml.hasError();
    }
  }
  if (!saved || !output.commit()) {
    output.cancelWriting();
    appendLog(QStringLiteral("Could not finish Plot Workspace export: %1")
                  .arg(output.errorString()));
    return false;
  }
  appendLog(QStringLiteral("Exported Plot Workspace snapshot to %1").arg(path));
  return true;
}

QString GuiController::temporaryPlotWorkspaceImagePath() const {
  return QDir(QDir::tempPath())
      .filePath(QStringLiteral("dpsim-plot-%1.png")
                    .arg(QUuid::createUuid().toString(QUuid::WithoutBraces)));
}

void GuiController::removeTemporaryPlotWorkspaceImage(const QString &path) {
  const QFileInfo image(path);
  static const QRegularExpression temporaryImageName(
      QStringLiteral("^dpsim-plot-[0-9a-fA-F-]{36}\\.png$"));
  if (QDir::cleanPath(image.absolutePath()) !=
          QDir::cleanPath(QDir::tempPath()) ||
      !temporaryImageName.match(image.fileName()).hasMatch())
    return;
  QFile::remove(image.absoluteFilePath());
}

QStringList GuiController::plotWorkspaceLayoutNames() const {
  QSettings settings;
  settings.beginGroup(QStringLiteral("PlotWorkspace"));
  const QStringList names =
      settings.value(QStringLiteral("layoutNames")).toStringList();
  settings.endGroup();
  return names;
}

QVariantMap GuiController::plotWorkspaceLayout(const QString &name) const {
  if (name.trimmed().isEmpty())
    return {};
  QSettings settings;
  settings.beginGroup(QStringLiteral("PlotWorkspace"));
  settings.beginGroup(QStringLiteral("layouts"));
  const QVariantMap layout = settings.value(name.trimmed()).toMap();
  settings.endGroup();
  settings.endGroup();
  return layout;
}

void GuiController::savePlotWorkspaceLayout(const QString &name,
                                            const QVariantMap &layout) {
  const QString cleanName = name.trimmed();
  if (cleanName.isEmpty() || layout.isEmpty())
    return;
  QSettings settings;
  settings.beginGroup(QStringLiteral("PlotWorkspace"));
  settings.beginGroup(QStringLiteral("layouts"));
  settings.setValue(cleanName, layout);
  settings.endGroup();
  QStringList names =
      settings.value(QStringLiteral("layoutNames")).toStringList();
  if (!names.contains(cleanName))
    names.push_back(cleanName);
  names.sort(Qt::CaseInsensitive);
  settings.setValue(QStringLiteral("layoutNames"), names);
  settings.endGroup();
}

void GuiController::removePlotWorkspaceLayout(const QString &name) {
  const QString cleanName = name.trimmed();
  if (cleanName.isEmpty())
    return;
  QSettings settings;
  settings.beginGroup(QStringLiteral("PlotWorkspace"));
  settings.beginGroup(QStringLiteral("layouts"));
  settings.remove(cleanName);
  settings.endGroup();
  QStringList names =
      settings.value(QStringLiteral("layoutNames")).toStringList();
  names.removeAll(cleanName);
  settings.setValue(QStringLiteral("layoutNames"), names);
  settings.endGroup();
}

bool GuiController::loadCase(const QUrl &fileUrl) {
  const QString path = fileUrl.toLocalFile();
  if (path.isEmpty()) {
    appendLog(QStringLiteral("Open cancelled: choose a local case file."));
    return false;
  }
  QFile input(path);
  if (QFileInfo(path).size() > MaximumProjectFileBytes) {
    reportError(QStringLiteral("Could not open model"),
                QStringLiteral("The `.sim` project exceeds the 512 MiB file "
                               "limit."),
                QStringLiteral("Choose a supported DPsim project file no "
                               "larger than 512 MiB."));
    return false;
  }
  if (!input.open(QIODevice::ReadOnly)) {
    reportError(QStringLiteral("Could not open model"), input.errorString(),
                QStringLiteral("Choose a readable DPsim .dpsim.json file."));
    return false;
  }
  QJsonParseError parseError{};
  const QJsonDocument document =
      QJsonDocument::fromJson(input.readAll(), &parseError);
  if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
    reportError(QStringLiteral("Invalid model file"), parseError.errorString(),
                QStringLiteral("Check that the file is valid JSON and was "
                               "saved by a compatible DPsim GUI version."));
    return false;
  }
  QJsonObject root = document.object();
  if (root.contains(QStringLiteral("formatId")) &&
      (!root.value(QStringLiteral("formatId")).isString() ||
       root.value(QStringLiteral("formatId")).toString() != ProjectFormatId)) {
    reportError(QStringLiteral("Unsupported model format"),
                QStringLiteral("This file identifies itself as an unsupported "
                               "project format."),
                QStringLiteral("Open a DPsim GUI project or a legacy DPsim "
                               "case file."));
    return false;
  }
  const int storedSchemaVersion =
      root.value(QStringLiteral("schemaVersion")).toInt(-1);
  if (storedSchemaVersion >= FirstProjectSchemaVersion &&
      storedSchemaVersion < CurrentProjectSchemaVersion) {
    // Version 1 predates per-project canvas appearance, version 2 predates
    // the explicit project format ID, and version 3 stores plot runs as
    // machine-local references instead of portable result attachments.
    root.insert(QStringLiteral("schemaVersion"), CurrentProjectSchemaVersion);
    if (storedSchemaVersion == FirstProjectSchemaVersion &&
        !root.contains(QStringLiteral("appearance")))
      root.insert(QStringLiteral("appearance"), QJsonObject{});
    root.insert(QStringLiteral("formatId"), ProjectFormatId);
    appendLog(QStringLiteral("Upgraded version %1 project data in memory.")
                  .arg(storedSchemaVersion));
  }
  const QString templateId =
      root.value(QStringLiteral("templateId")).toString();
  const QString mode = root.value(QStringLiteral("mode")).toString();
  const QJsonObject configObject =
      root.value(QStringLiteral("configuration")).toObject();
  const QJsonObject appearance =
      root.value(QStringLiteral("appearance")).toObject();
  const QVariantMap workspace =
      root.value(QStringLiteral("workspace")).toObject().toVariantMap();
  if (root.value(QStringLiteral("formatId")).toString() != ProjectFormatId ||
      root.value(QStringLiteral("schemaVersion")).toInt() !=
          CurrentProjectSchemaVersion ||
      configObject.isEmpty() ||
      (root.contains(QStringLiteral("workspace")) &&
       !root.value(QStringLiteral("workspace")).isObject()) ||
      (root.contains(QStringLiteral("appearance")) &&
       !root.value(QStringLiteral("appearance")).isObject()) ||
      (mode != QStringLiteral("PF") && mode != QStringLiteral("DP") &&
       mode != QStringLiteral("EMT"))) {
    reportError(
        QStringLiteral("Unsupported model file"),
        QStringLiteral("The file is missing required model data or uses an "
                       "unsupported format, schema, or simulation mode."),
        QStringLiteral(
            "Open a supported DPsim .sim or legacy .dpsim.json model using "
            "PF, DP, or EMT mode."));
    return false;
  }
  bool knownTemplate = false;
  for (const auto &value : m_adapter.templates())
    knownTemplate =
        knownTemplate ||
        value.toMap().value(QStringLiteral("id")).toString() == templateId;
  if (!knownTemplate) {
    reportError(QStringLiteral("Unsupported model template"),
                QStringLiteral("This model refers to a template that is not "
                               "available in this build."),
                QStringLiteral("Select a supported template or rebuild with "
                               "the required DPsim example."));
    return false;
  }
  const QString structureError = validateProjectCollections(
      configObject, root.value(QStringLiteral("workspace")).toObject(),
      appearance);
  if (!structureError.isEmpty()) {
    reportError(QStringLiteral("Invalid model contents"), structureError,
                QStringLiteral("Correct the named field or reopen a valid "
                               "DPsim project file. The current model was "
                               "left unchanged."));
    return false;
  }
  QVariantMap workspaceToLoad = workspace;
  QVariantList plotRunsToLoad =
      workspaceToLoad.value(QStringLiteral("plotRuns")).toList();
  QStringList extractedRawFiles;
  QStringList materializedSnapshots;
  quint64 restoredBytes = 0;
  QString embeddedResultsError;
  QString dataDirectory =
      QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
  if (dataDirectory.isEmpty())
    dataDirectory =
        QDir::homePath() + QStringLiteral("/.local/share/dpsim-gui");
  for (QVariant &plotRunValue : plotRunsToLoad) {
    QVariantMap plotRun = plotRunValue.toMap();
    const QString encodedSnapshot =
        plotRun.value(QStringLiteral("embeddedSnapshotZ")).toString();
    if (encodedSnapshot.isEmpty())
      continue;
    const QString runId = plotRun.value(QStringLiteral("runId")).toString();
    QByteArray snapshotBytes;
    if (runId.isEmpty() || !decompressBase64(encodedSnapshot, &snapshotBytes,
                                             &embeddedResultsError)) {
      if (embeddedResultsError.isEmpty())
        embeddedResultsError =
            QStringLiteral("An embedded result has no run identifier.");
      break;
    }
    restoredBytes += static_cast<quint64>(snapshotBytes.size());
    if (restoredBytes > MaximumEmbeddedProjectBytes) {
      embeddedResultsError = QStringLiteral(
          "Embedded result attachments exceed the 256 MiB `.sim` project "
          "limit.");
      break;
    }
    QJsonParseError snapshotParseError{};
    const QJsonDocument snapshotDocument =
        QJsonDocument::fromJson(snapshotBytes, &snapshotParseError);
    if (snapshotParseError.error != QJsonParseError::NoError ||
        !snapshotDocument.isObject() ||
        snapshotDocument.object().value(QStringLiteral("runId")).toString() !=
            runId) {
      embeddedResultsError =
          QStringLiteral(
              "Embedded plot data is invalid or does not match run %1.")
              .arg(runId);
      break;
    }
    QVariantMap snapshot = snapshotDocument.object().toVariantMap();
    QVariantList rawSources =
        snapshot.value(QStringLiteral("rawDataSources")).toList();
    QMap<qsizetype, QString> restoredRawPaths;
    const QVariantList embeddedRawFiles =
        plotRun.value(QStringLiteral("embeddedRawFiles")).toList();
    for (const QVariant &rawFileValue : embeddedRawFiles) {
      const QVariantMap rawFile = rawFileValue.toMap();
      bool sourceIndexOk = false;
      const qsizetype sourceIndex = rawFile.value(QStringLiteral("sourceIndex"))
                                        .toLongLong(&sourceIndexOk);
      QByteArray rawBytes;
      if (!sourceIndexOk || sourceIndex < 0 ||
          sourceIndex >= rawSources.size() ||
          restoredRawPaths.contains(sourceIndex) ||
          !decompressBase64(
              rawFile.value(QStringLiteral("contentsZ")).toString(), &rawBytes,
              &embeddedResultsError)) {
        if (embeddedResultsError.isEmpty())
          embeddedResultsError = QStringLiteral(
              "An embedded full-resolution result file has an invalid index.");
        break;
      }
      restoredBytes += static_cast<quint64>(rawBytes.size());
      if (restoredBytes > MaximumEmbeddedProjectBytes) {
        embeddedResultsError = QStringLiteral(
            "Embedded result attachments exceed the 256 MiB `.sim` project "
            "limit.");
        break;
      }
      const QString sourceRunId = [&runId]() {
        QString safe = runId;
        safe.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_-]")),
                     QStringLiteral("-"));
        return safe;
      }();
      QString suffix =
          QFileInfo(rawFile.value(QStringLiteral("fileName")).toString())
              .suffix()
              .toLower();
      static const QRegularExpression safeSuffix(
          QStringLiteral("^[a-z0-9]{1,8}$"));
      if (!safeSuffix.match(suffix).hasMatch())
        suffix = QStringLiteral("dat");
      const QString rawDirectory =
          QDir(dataDirectory).filePath(QStringLiteral("plot-results/raw"));
      if (!QDir().mkpath(rawDirectory)) {
        embeddedResultsError =
            QStringLiteral("Could not create the result-data folder.");
        break;
      }
      const QString rawPath = QDir(rawDirectory)
                                  .filePath(QStringLiteral("%1-%2.%3")
                                                .arg(sourceRunId)
                                                .arg(sourceIndex)
                                                .arg(suffix));
      QSaveFile rawOutput(rawPath);
      if (!rawOutput.open(QIODevice::WriteOnly) ||
          rawOutput.write(rawBytes) != rawBytes.size() || !rawOutput.commit()) {
        embeddedResultsError =
            QStringLiteral("Could not restore full-resolution result data: "
                           "%1")
                .arg(rawOutput.errorString());
        break;
      }
      extractedRawFiles.push_back(rawPath);
      restoredRawPaths.insert(sourceIndex, rawPath);
    }
    if (!embeddedResultsError.isEmpty())
      break;
    for (qsizetype sourceIndex = 0; sourceIndex < rawSources.size();
         ++sourceIndex) {
      QVariantMap source = rawSources[sourceIndex].toMap();
      if (restoredRawPaths.contains(sourceIndex)) {
        source.insert(QStringLiteral("path"),
                      restoredRawPaths.value(sourceIndex));
        source.remove(QStringLiteral("embeddedRawIndex"));
        rawSources[sourceIndex] = source;
      } else if (source.contains(QStringLiteral("embeddedRawIndex"))) {
        embeddedResultsError = QStringLiteral(
            "Embedded plot data refers to a missing full-resolution result "
            "file.");
        break;
      }
    }
    if (!embeddedResultsError.isEmpty())
      break;
    snapshot.insert(QStringLiteral("rawDataSources"), rawSources);
    const QString resultReference = archivePlotRunSnapshot(runId, snapshot);
    if (resultReference.isEmpty()) {
      embeddedResultsError =
          QStringLiteral("Could not materialize archived plot data for run "
                         "%1.")
              .arg(runId);
      break;
    }
    materializedSnapshots.push_back(resultReference);
    plotRun.insert(QStringLiteral("resultReference"), resultReference);
    plotRun.remove(QStringLiteral("embeddedSnapshotZ"));
    plotRun.remove(QStringLiteral("embeddedRawFiles"));
    plotRunValue = plotRun;
  }
  if (!embeddedResultsError.isEmpty()) {
    for (const QString &path : extractedRawFiles)
      QFile::remove(path);
    for (const QString &path : materializedSnapshots)
      QFile::remove(path);
    reportError(QStringLiteral("Could not restore project results"),
                embeddedResultsError,
                QStringLiteral("The current model was left unchanged. Check "
                               "that the `.sim` file is intact."));
    return false;
  }
  workspaceToLoad.insert(QStringLiteral("plotRuns"), plotRunsToLoad);
  const bool previewWillComplete = m_previewing || m_templateId != templateId;
  setTemplateId(templateId);
  setMode(mode);
  m_configuration = configObject.toVariantMap();
  m_workspaceState = workspaceToLoad;
  const QString savedSymbolStyle =
      appearance.value(QStringLiteral("canvasSymbolStyle")).toString();
  if (savedSymbolStyle == QStringLiteral("Rectangle") ||
      savedSymbolStyle == QStringLiteral("IEC") ||
      savedSymbolStyle == QStringLiteral("IEEE"))
    setSymbolStyle(savedSymbolStyle);
  emit workspaceStateChanged();
  if (templateId.startsWith(QStringLiteral("cpp-")) &&
      !m_genericTopologyLayouts.contains(templateId) && previewWillComplete) {
    m_topologyToRestoreTemplateId = templateId;
    m_topologyToRestore =
        m_configuration.value(QStringLiteral("genericTopology")).toMap();
  }
  emit configurationChanged();
  setProjectSaved(path);
  rememberNetworkLibraryProject(path, templateId, m_configuration);
  if (!m_restoringRecoverySnapshot)
    discardRecoverySnapshot();
  m_undoStack.clear();
  m_lastUndoSnapshot = editorSnapshot();
  appendLog(QStringLiteral("Loaded case from %1").arg(path));
  return true;
}

void GuiController::loadCimDemo(const QString &demoId) {
  static const QMap<QString, QPair<QString, QString>> demos{
      {QStringLiteral("ieee9"),
       {QStringLiteral("IEEE 9-bus CIM demo"),
        QStringLiteral("demo-ieee9.xml")}},
      {QStringLiteral("ieee39"),
       {QStringLiteral("IEEE 39-bus CIM demo"),
        QStringLiteral("demo-ieee39.xml")}},
      {QStringLiteral("ieee118"),
       {QStringLiteral("IEEE 118-bus CIM demo"),
        QStringLiteral("demo-ieee118.xml")}}};
  const auto demo = demos.constFind(demoId);
  if (demo == demos.cend()) {
    reportError(QStringLiteral("Unknown CIM demo"),
                QStringLiteral("No built-in CIM demo is named %1.").arg(demoId),
                QStringLiteral("Choose IEEE 9, IEEE 39, or IEEE 118."));
    return;
  }
  // Importing first emits configuration/template changes before the cached
  // drawing is applied. For a large case that makes the QML scene build twice
  // (once at its unlaid positions, then again after the cache). Hold those
  // notifications until the model and its saved layout are both ready.
  const bool signalsWereBlocked = signalsBlocked();
  blockSignals(true);
  importCim(QUrl::fromLocalFile(GuiPaths::dataFile(demo->second)));
  if (!errorTitle().isEmpty()) {
    blockSignals(signalsWereBlocked);
    if (!signalsWereBlocked) {
      emit errorChanged();
      emit configurationChanged();
      emit templateChanged();
      emit modeChanged();
      emit statusChanged();
      emit logsChanged();
      emit errorRaised();
    }
    return;
  }
  m_configuration.insert(QStringLiteral("demoName"), demo->first);
  setMode(QStringLiteral("EMT"));
  const QString profilePath = GuiPaths::dataFile(demo->second);
  QFile profile(profilePath);
  QFile cache(
      GuiPaths::dataFile(QStringLiteral("layout-cache/%1.json").arg(demoId)));
  if (profile.open(QIODevice::ReadOnly) && cache.open(QIODevice::ReadOnly)) {
    const QByteArray profileHash =
        QCryptographicHash::hash(profile.readAll(), QCryptographicHash::Sha256)
            .toHex();
    QJsonParseError parseError;
    const QJsonDocument cacheDocument =
        QJsonDocument::fromJson(cache.readAll(), &parseError);
    const QVariantMap cached = cacheDocument.object().toVariantMap();
    if (parseError.error == QJsonParseError::NoError &&
        cached.value(QStringLiteral("schemaVersion")).toInt() == 1 &&
        cached.value(QStringLiteral("profileSha256")).toByteArray() ==
            profileHash) {
      QVariantList buses =
          m_configuration.value(QStringLiteral("buses")).toList();
      const QVariantList cachedBuses =
          cached.value(QStringLiteral("buses")).toList();
      QMap<QString, QVariantMap> cachedBusGeometry;
      for (const QVariant &value : cachedBuses) {
        const QVariantMap bus = value.toMap();
        const QString id = bus.value(QStringLiteral("id")).toString();
        if (!id.isEmpty())
          cachedBusGeometry.insert(id, bus);
      }
      bool complete = buses.size() == cachedBusGeometry.size();
      for (QVariant &value : buses) {
        QVariantMap bus = value.toMap();
        const QString id = bus.value(QStringLiteral("id")).toString();
        const QVariantMap geometry = cachedBusGeometry.value(id);
        if (geometry.isEmpty()) {
          complete = false;
          break;
        }
        for (const QString &key :
             {QStringLiteral("x"), QStringLiteral("y"),
              QStringLiteral("rotationDeg"), QStringLiteral("busbarLength")})
          if (geometry.contains(key))
            bus.insert(key, geometry.value(key));
        value = bus;
      }
      const QVariantMap positions =
          cached.value(QStringLiteral("diagramPositions")).toMap();
      const QVariantMap routes =
          cached.value(QStringLiteral("diagramRoutes")).toMap();
      const double canvasWidth =
          cached.value(QStringLiteral("diagramCanvasWidth")).toDouble();
      const double canvasHeight =
          cached.value(QStringLiteral("diagramCanvasHeight")).toDouble();
      complete = complete && !positions.isEmpty() && !routes.isEmpty() &&
                 std::isfinite(canvasWidth) && canvasWidth > 0.0 &&
                 std::isfinite(canvasHeight) && canvasHeight > 0.0;
      if (complete) {
        m_configuration.insert(QStringLiteral("buses"), buses);
        m_configuration.insert(QStringLiteral("diagramPositions"), positions);
        m_configuration.insert(QStringLiteral("diagramRoutes"), routes);
        m_configuration.insert(QStringLiteral("diagramCanvasWidth"),
                               canvasWidth);
        m_configuration.insert(QStringLiteral("diagramCanvasHeight"),
                               canvasHeight);
        m_lastAutoLayoutTemplateId = m_templateId;
        m_lastAutoLayoutConfiguration =
            autoLayoutInputSignature(m_configuration);
        appendLog(QStringLiteral("Loaded the saved auto layout for %1.")
                      .arg(demo->first));
      }
    }
  }
  setProjectSaved(QString{});
  appendLog(
      QStringLiteral(
          "Loaded %1. Changes are temporary until saved as a separate model.")
          .arg(demo->first));
  blockSignals(signalsWereBlocked);
  if (!signalsWereBlocked) {
    emit configurationChanged();
    emit templateChanged();
    emit modeChanged();
    emit statusChanged();
    emit logsChanged();
    emit modifiedChanged();
    emit projectPathChanged();
  }
}

bool GuiController::exportCpp(const QUrl &fileUrl, bool integrateToDpsim) {
  QString path = fileUrl.toLocalFile();
  if (path.isEmpty())
    path = fileUrl.toString();
  if (path.isEmpty()) {
    appendLog(QStringLiteral("C++ export canceled: choose an output file."));
    return false;
  }
  if (m_templateId == QStringLiteral("cpp-readonly")) {
    const QByteArray source =
        m_configuration.value(QStringLiteral("cppSourceText")).toString().toUtf8();
    QString outputPath = path;
    if (QFileInfo(outputPath).suffix().compare(QStringLiteral("cpp"),
                                                Qt::CaseInsensitive) != 0)
      outputPath += QStringLiteral(".cpp");
    QSaveFile output(outputPath);
    if (!output.open(QIODevice::WriteOnly | QIODevice::Text) ||
        output.write(source) != source.size() || !output.commit()) {
      reportError(QStringLiteral("Could not save DPsim C++ source"),
                  output.errorString(),
                  QStringLiteral("Choose another writable location and try again."));
      return false;
    }
    if (integrateToDpsim) {
      QVariantMap registration;
      QString integrationError;
      if (!integrateCppExportIntoDpsim(m_dpsimSourceRoot, outputPath, source,
                                       &registration, &integrationError)) {
        reportError(QStringLiteral("Could not integrate DPsim C++ example"),
                    integrationError,
                    QStringLiteral("Select the DPsim source checkout with a configured examples build, then choose a unique .cpp filename."));
        return false;
      }
      m_adapter.registerCppExample(registration);
    }
    appendLog(QStringLiteral("Exported read-only DPsim source to %1.")
                  .arg(QFileInfo(outputPath).fileName()));
    return true;
  }
  if (m_templateId.startsWith(QStringLiteral("cpp-"))) {
    QVariantMap entry;
    for (const QVariant &candidate : m_adapter.templates()) {
      const QVariantMap map = candidate.toMap();
      if (map.value(QStringLiteral("id")).toString() == m_templateId) {
        entry = map;
        break;
      }
    }
    const QString relativeSource = entry.value(QStringLiteral("source")).toString();
    const QString sourcePath = cppExampleSourcePath(relativeSource);
    QFile input(sourcePath);
    if (entry.isEmpty() || sourcePath.isEmpty() || !input.open(QIODevice::ReadOnly)) {
      reportError(QStringLiteral("Could not export built-in C++ example"),
                  QStringLiteral("The original example source is not available in this installation."),
                  QStringLiteral("Use a development build that includes the C++ example sources."));
      return false;
    }
    const QByteArray source = input.readAll();
    QString outputPath = path;
    if (QFileInfo(outputPath).suffix().compare(QStringLiteral("cpp"),
                                                Qt::CaseInsensitive) != 0)
      outputPath += QStringLiteral(".cpp");
    QSaveFile output(outputPath);
    if (!output.open(QIODevice::WriteOnly | QIODevice::Text) ||
        output.write(source) != source.size() || !output.commit()) {
      reportError(QStringLiteral("Could not save DPsim C++ source"),
                  output.errorString(),
                  QStringLiteral("Choose another writable location and try again."));
      return false;
    }
    if (integrateToDpsim) {
      QVariantMap registration;
      QString integrationError;
      if (!integrateCppExportIntoDpsim(m_dpsimSourceRoot, outputPath, source,
                                       &registration, &integrationError)) {
        reportError(QStringLiteral("Could not integrate DPsim C++ example"),
                    integrationError,
                    QStringLiteral("Select the DPsim source checkout with a configured examples build, then choose a unique .cpp filename."));
        return false;
      }
      m_adapter.registerCppExample(registration);
    }
    appendLog(QStringLiteral("Exported built-in example %1 to %2.")
                  .arg(entry.value(QStringLiteral("name")).toString(),
                       QFileInfo(outputPath).fileName()));
    return true;
  }
  QVariantMap exportConfiguration = m_configuration;
  if (m_templateId == QStringLiteral("cim-import") ||
      m_templateId == QStringLiteral("ieee39") ||
      m_templateId == QStringLiteral("ieee118") ||
      m_templateId == QStringLiteral("ieee9-pf")) {
    exportConfiguration =
        canvasConfigurationForNetworkCppExport(m_configuration);
    if (exportConfiguration.isEmpty()) {
      reportError(
          QStringLiteral("Could not export this network as C++"),
          QStringLiteral("The loaded network does not contain a connected bus "
                         "model with a reference source."),
          QStringLiteral("Load a complete CIM grid with a reference machine "
                         "or choose a supported built-in grid."));
      return false;
    }
  } else if (m_templateId != QStringLiteral("emt3-canvas")) {
    reportError(
        QStringLiteral("Could not export this model as C++"),
        QStringLiteral(
            "C++ export supports editable three-phase canvas models, loaded "
            "CIM networks, and registered C++ examples."),
        QStringLiteral("Load a supported grid or create an editable three-phase "
                       "canvas model, then use File → Export to C++."));
    return false;
  }

  const QVariantMap generated =
      DpsimEmt3CaseGenerator::generate(exportConfiguration);
  const QStringList errors =
      generated.value(QStringLiteral("errors")).toStringList();
  if (!generated.value(QStringLiteral("runnable")).toBool() ||
      !errors.isEmpty()) {
    reportError(
        QStringLiteral("Could not generate DPsim C++ source"),
        errors.isEmpty()
            ? QStringLiteral(
                  "The current model is not supported by the C++ generator.")
            : errors.join(QLatin1Char('\n')),
        QStringLiteral(
            "Resolve the model validation issues and try the export again."));
    return false;
  }

  QString outputPath = path;
  if (QFileInfo(outputPath)
          .suffix()
          .compare(QStringLiteral("cpp"), Qt::CaseInsensitive) != 0)
    outputPath += QStringLiteral(".cpp");
  QSaveFile output(outputPath);
  const QByteArray source =
      generated.value(QStringLiteral("source")).toString().toUtf8();
  if (!output.open(QIODevice::WriteOnly | QIODevice::Text) ||
      output.write(source) != source.size() || !output.commit()) {
    reportError(
        QStringLiteral("Could not save DPsim C++ source"), output.errorString(),
        QStringLiteral("Choose another writable location and try again."));
    return false;
  }
  if (integrateToDpsim) {
    QVariantMap registration;
    QString integrationError;
    if (!integrateCppExportIntoDpsim(m_dpsimSourceRoot, outputPath, source,
                                     &registration, &integrationError)) {
      reportError(QStringLiteral("Could not integrate DPsim C++ example"),
                  integrationError,
                  QStringLiteral("Select the DPsim source checkout with a configured examples build, then choose a unique .cpp filename."));
      return false;
    }
    m_adapter.registerCppExample(registration);
  }
  appendLog(QStringLiteral("Exported the %1 network as DPsim C++ to %2.")
                .arg(m_templateId == QStringLiteral("emt3-canvas")
                         ? QStringLiteral("editable canvas")
                         : QStringLiteral("loaded grid"),
                     QFileInfo(outputPath).fileName()));
  return true;
}

void GuiController::exportCim(const QUrl &fileUrl) {
  QString path = fileUrl.toLocalFile();
  if (path.isEmpty())
    path = fileUrl.toString();
  if (path.isEmpty()) {
    reportError(
        QStringLiteral("Could not export CIM network"),
        QStringLiteral("No output file was selected."),
        QStringLiteral("Choose a destination for the CIM RDF/XML file."));
    return;
  }

  QVariantMap network = m_configuration;
  QVariantList buses, lines, transformers, loads, generators, shunts;
  QString sourceBus = network.value(QStringLiteral("sourceBus")).toString();
  double sourceVoltageV =
      network.value(QStringLiteral("sourceVoltageKv"), 20.0).toDouble() *
      1000.0;
  if (m_templateId == QStringLiteral("ieee9-pf")) {
    network.insert(QStringLiteral("frequencyHz"), 60.0);
    buses = network.value(QStringLiteral("layoutBuses")).toList();
    QVariantMap nominalVoltageByBus;
    for (const QVariant &entry :
         network.value(QStringLiteral("baseComponents")).toList()) {
      const QVariantMap component = entry.toMap();
      const QString kind = component.value(QStringLiteral("kind")).toString();
      if (kind == QStringLiteral("source")) {
        const QString bus = component.value(QStringLiteral("bus")).toString();
        if (component.value(QStringLiteral("busType")).toString() ==
            QStringLiteral("Slack")) {
          sourceBus = bus;
          sourceVoltageV =
              component.value(QStringLiteral("voltageV")).toDouble();
        }
        nominalVoltageByBus.insert(bus,
                                   component.value(QStringLiteral("voltageV")));
        generators.push_back(QVariantMap{
            {QStringLiteral("id"), component.value(QStringLiteral("id"))},
            {QStringLiteral("name"), component.value(QStringLiteral("id"))},
            {QStringLiteral("bus"), bus},
            {QStringLiteral("activePowerKw"),
             component.value(QStringLiteral("activePowerKw"))},
            {QStringLiteral("reactivePowerKvar"),
             component.value(QStringLiteral("reactivePowerKvar"))},
            {QStringLiteral("ratedPowerKVA"),
             component.value(QStringLiteral("ratedPowerKVA"))},
            {QStringLiteral("voltageV"),
             component.value(QStringLiteral("voltageV"))}});
      } else if (kind == QStringLiteral("load")) {
        loads.push_back(QVariantMap{
            {QStringLiteral("id"), component.value(QStringLiteral("id"))},
            {QStringLiteral("bus"), component.value(QStringLiteral("bus"))},
            {QStringLiteral("activePowerKw"),
             component.value(QStringLiteral("activePowerMw")).toDouble() *
                 1000.0},
            {QStringLiteral("reactivePowerKvar"),
             component.value(QStringLiteral("reactivePowerMvar")).toDouble() *
                 1000.0}});
      } else if (kind == QStringLiteral("line")) {
        lines.push_back(component);
      } else if (kind == QStringLiteral("transformer")) {
        transformers.push_back(component);
        nominalVoltageByBus.insert(
            component.value(QStringLiteral("from")).toString(),
            component.value(QStringLiteral("nominalVoltagePrimaryV")));
        nominalVoltageByBus.insert(
            component.value(QStringLiteral("to")).toString(),
            component.value(QStringLiteral("nominalVoltageSecondaryV")));
      }
    }
    for (QVariant &entry : buses) {
      QVariantMap bus = entry.toMap();
      bus.insert(QStringLiteral("nominalVoltageV"),
                 nominalVoltageByBus.value(
                     bus.value(QStringLiteral("id")).toString(), 230000.0));
      entry = bus;
    }
    lines.append(network.value(QStringLiteral("extraLines")).toList());
    transformers.append(
        network.value(QStringLiteral("extraTransformers")).toList());
    for (const QVariant &entry :
         network.value(QStringLiteral("extraLoads")).toList()) {
      QVariantMap load = entry.toMap();
      load.insert(QStringLiteral("activePowerKw"),
                  load.value(QStringLiteral("activePowerMw"), 10.0).toDouble() *
                      1000.0);
      load.insert(
          QStringLiteral("reactivePowerKvar"),
          load.value(QStringLiteral("reactivePowerMvar"), 5.0).toDouble() *
              1000.0);
      loads.push_back(load);
    }
  } else {
    buses = network.value(QStringLiteral("buses")).toList();
    lines = network.value(QStringLiteral("lines")).toList();
    transformers = network.value(QStringLiteral("transformers")).toList();
    loads = network.value(QStringLiteral("loads")).toList();
    generators = network.value(QStringLiteral("generators")).toList();
    shunts = network.value(QStringLiteral("shunts")).toList();
    if (buses.isEmpty() &&
        !network.value(QStringLiteral("emt3Components")).toList().isEmpty()) {
      const QVariantMap translated =
          DpsimEmt3CaseGenerator::toNetworkConfiguration(network);
      const QStringList errors =
          translated.value(QStringLiteral("errors")).toStringList();
      if (!errors.isEmpty()) {
        reportError(
            QStringLiteral("Could not export CIM network"),
            errors.join(QLatin1Char('\n')),
            QStringLiteral(
                "Fix the highlighted component connections and try again."));
        return;
      }
      network = translated.value(QStringLiteral("configuration")).toMap();
      buses = network.value(QStringLiteral("buses")).toList();
      lines = network.value(QStringLiteral("lines")).toList();
      transformers = network.value(QStringLiteral("transformers")).toList();
      loads = network.value(QStringLiteral("loads")).toList();
      generators = network.value(QStringLiteral("generators")).toList();
      shunts = network.value(QStringLiteral("shunts")).toList();
    }
  }
  if (buses.size() < 2) {
    reportError(
        QStringLiteral("Could not export CIM network"),
        QStringLiteral("The current case has fewer than two buses."),
        QStringLiteral("Add or import a connected network before exporting."));
    return;
  }
  if (sourceBus.isEmpty() && !generators.isEmpty())
    sourceBus =
        generators.first().toMap().value(QStringLiteral("bus")).toString();
  if (sourceVoltageV <= 0.0) {
    for (const QVariant &entry : generators) {
      const QVariantMap generator = entry.toMap();
      if (generator.value(QStringLiteral("bus")).toString() == sourceBus) {
        sourceVoltageV = generator.value(QStringLiteral("voltageV")).toDouble();
        break;
      }
    }
  }
  if (sourceVoltageV <= 0.0)
    sourceVoltageV = buses.first()
                         .toMap()
                         .value(QStringLiteral("nominalVoltageV"), 20000.0)
                         .toDouble();
  const double frequency =
      network.value(QStringLiteral("frequencyHz"), 50.0).toDouble();

  auto cimId = [](QString id) {
    id.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_]")),
               QStringLiteral("_"));
    if (id.isEmpty() || id.front().isDigit())
      id.prepend(QStringLiteral("id_"));
    return id;
  };
  QSaveFile output(path);
  if (!output.open(QIODevice::WriteOnly | QIODevice::Text)) {
    reportError(QStringLiteral("Could not export CIM network"),
                output.errorString(),
                QStringLiteral("Choose a writable destination and try again."));
    return;
  }
  QXmlStreamWriter xml(&output);
  xml.setAutoFormatting(true);
  xml.writeStartDocument();
  xml.writeStartElement(QStringLiteral("rdf:RDF"));
  xml.writeNamespace(
      QStringLiteral("http://www.w3.org/1999/02/22-rdf-syntax-ns#"),
      QStringLiteral("rdf"));
  xml.writeNamespace(
      QStringLiteral("http://iec.ch/TC57/2012/CIM-schema-cim16#"),
      QStringLiteral("cim"));
  xml.writeNamespace(
      QStringLiteral("http://iec.ch/TC57/61970-552/ModelDescription/1#"),
      QStringLiteral("md"));
  auto beginObject = [&xml, &cimId](const QString &type, const QString &id) {
    xml.writeStartElement(QStringLiteral("cim:") + type);
    xml.writeAttribute(QStringLiteral("rdf:ID"), cimId(id));
  };
  auto value = [&xml](const QString &property, const QVariant &v) {
    xml.writeTextElement(QStringLiteral("cim:") + property, v.toString());
  };
  auto writeMrid = [&value](const QVariantMap &object, const QString &id) {
    const QString mrid =
        object.value(QStringLiteral("cgmesMRID")).toString().trimmed();
    value(QStringLiteral("IdentifiedObject.mRID"), mrid.isEmpty() ? id : mrid);
  };
  auto writeIdentifiedName = [&value](const QVariantMap &object,
                                      const QString &id) {
    const bool importedNameMetadata =
        object.contains(QStringLiteral("cgmesOriginalName")) &&
        !object.value(QStringLiteral("cgmesMRID")).toString().isEmpty();
    const QString name =
        importedNameMetadata
            ? object.value(QStringLiteral("cgmesOriginalName"))
                  .toString()
                  .trimmed()
            : object
                  .value(QStringLiteral("displayName"),
                         object.value(QStringLiteral("name"), id))
                  .toString()
                  .trimmed();
    if (!name.isEmpty())
      value(QStringLiteral("IdentifiedObject.name"), name);
  };
  auto reference = [&xml](const QString &property, const QString &id) {
    xml.writeStartElement(QStringLiteral("cim:") + property);
    xml.writeAttribute(QStringLiteral("rdf:resource"),
                       QStringLiteral("#") + id);
    xml.writeEndElement();
  };
  beginObject(QStringLiteral("BaseFrequency"),
              QStringLiteral("baseFrequency_system"));
  value(QStringLiteral("IdentifiedObject.name"),
        QStringLiteral("%1 Hz system base").arg(frequency));
  value(QStringLiteral("BaseFrequency.nominalFrequency"), frequency);
  xml.writeEndElement();
  auto terminal = [&](const QString &equipment, const QString &bus, int index) {
    const QString terminalId =
        cimId(equipment) + QStringLiteral("_terminal%1").arg(index);
    beginObject(QStringLiteral("Terminal"), terminalId);
    value(QStringLiteral("IdentifiedObject.name"), terminalId);
    reference(QStringLiteral("Terminal.ConductingEquipment"), cimId(equipment));
    reference(QStringLiteral("Terminal.TopologicalNode"), cimId(bus));
    value(QStringLiteral("ACDCTerminal.connected"), QStringLiteral("true"));
    value(QStringLiteral("ACDCTerminal.sequenceNumber"), index);
    xml.writeEndElement();
    return terminalId;
  };
  const QList<QPair<QString, QString>> dynamicsProperties{
      {QStringLiteral("inertiaSeconds"),
       QStringLiteral("RotatingMachineDynamics.inertia")},
      {QStringLiteral("dampingPu"),
       QStringLiteral("RotatingMachineDynamics.damping")},
      {QStringLiteral("resistancePu"),
       QStringLiteral("RotatingMachineDynamics.statorResistance")},
      {QStringLiteral("xdPu"),
       QStringLiteral("SynchronousMachineTimeConstantReactance.xDirectSync")},
      {QStringLiteral("xqPu"),
       QStringLiteral("SynchronousMachineTimeConstantReactance.xQuadSync")},
      {QStringLiteral("xdTransientPu"),
       QStringLiteral("SynchronousMachineTimeConstantReactance.xDirectTrans")},
      {QStringLiteral("xqTransientPu"),
       QStringLiteral("SynchronousMachineTimeConstantReactance.xQuadTrans")},
      {QStringLiteral("td0TransientSeconds"),
       QStringLiteral("SynchronousMachineTimeConstantReactance.tpdo")},
      {QStringLiteral("tq0TransientSeconds"),
       QStringLiteral("SynchronousMachineTimeConstantReactance.tpqo")}};

  QMap<qint64, QString> baseVoltages;
  for (const QVariant &entry : buses) {
    const QVariantMap bus = entry.toMap();
    const qint64 voltage = qRound64(
        bus.value(QStringLiteral("nominalVoltageV"), 20000.0).toDouble());
    baseVoltages.insert(voltage, QStringLiteral("baseVoltage_%1").arg(voltage));
  }
  for (auto it = baseVoltages.cbegin(); it != baseVoltages.cend(); ++it) {
    beginObject(QStringLiteral("BaseVoltage"), it.value());
    value(QStringLiteral("IdentifiedObject.name"),
          QStringLiteral("%1 kV").arg(it.key() / 1000.0));
    value(QStringLiteral("BaseVoltage.nominalVoltage"), it.key() / 1000.0);
    xml.writeEndElement();
  }
  for (const QVariant &entry : buses) {
    const QVariantMap bus = entry.toMap();
    const QString id = bus.value(QStringLiteral("id")).toString();
    const qint64 voltage = qRound64(
        bus.value(QStringLiteral("nominalVoltageV"), 20000.0).toDouble());
    beginObject(QStringLiteral("TopologicalNode"), id);
    writeMrid(bus, id);
    writeIdentifiedName(bus, id);
    reference(QStringLiteral("TopologicalNode.BaseVoltage"),
              baseVoltages.value(voltage));
    xml.writeEndElement();
  }
  auto writeBranch = [&](const QVariant &entry, bool transformer) {
    const QVariantMap branch = entry.toMap();
    const QString id = branch.value(QStringLiteral("id")).toString();
    const QString from = branch.value(QStringLiteral("from")).toString();
    const QString to = branch.value(QStringLiteral("to")).toString();
    if (id.isEmpty() || from.isEmpty() || to.isEmpty())
      return false;
    beginObject(transformer ? QStringLiteral("PowerTransformer")
                            : QStringLiteral("ACLineSegment"),
                id);
    writeMrid(branch, id);
    writeIdentifiedName(branch, id);
    xml.writeEndElement();
    const QString terminal1 = terminal(id, from, 1);
    const QString terminal2 = terminal(id, to, 2);
    if (transformer) {
      const double rated =
          branch.value(QStringLiteral("ratedPowerVA"), 100e6).toDouble() / 1e6;
      const double r =
          branch.value(QStringLiteral("resistanceOhm"), 0.01).toDouble() / 2.0;
      const double x =
          2.0 * 3.14159265358979323846 * frequency *
          branch.value(QStringLiteral("inductanceH"), 1e-3).toDouble() / 2.0;
      const double fromV =
          branch.value(QStringLiteral("nominalVoltagePrimaryV"), 20000.0)
              .toDouble();
      const double toV =
          branch.value(QStringLiteral("nominalVoltageSecondaryV"), 20000.0)
              .toDouble();
      const double windingRatio = fromV / toV;
      const double tapFactor =
          windingRatio > 0.0
              ? branch.value(QStringLiteral("ratioAbs"), windingRatio)
                        .toDouble() /
                    windingRatio
              : 1.0;
      const bool hasTapChanger =
          std::isfinite(tapFactor) && std::abs(tapFactor - 1.0) > 1e-9;
      const QString tapChangerId = cimId(id) + QStringLiteral("_tap");
      for (int i = 1; i <= 2; ++i) {
        const QString endId = cimId(id) + QStringLiteral("_end%1").arg(i);
        beginObject(QStringLiteral("PowerTransformerEnd"), endId);
        reference(QStringLiteral("PowerTransformerEnd.PowerTransformer"),
                  cimId(id));
        reference(QStringLiteral("PowerTransformerEnd.Terminal"),
                  i == 1 ? terminal1 : terminal2);
        if (i == 1 && hasTapChanger)
          reference(QStringLiteral("PowerTransformerEnd.RatioTapChanger"),
                    tapChangerId);
        value(QStringLiteral("PowerTransformerEnd.endNumber"), i);
        value(QStringLiteral("PowerTransformerEnd.ratedU"),
              (i == 1 ? fromV : toV) / 1000.0);
        value(QStringLiteral("PowerTransformerEnd.ratedS"), rated);
        value(QStringLiteral("PowerTransformerEnd.r"), r);
        value(QStringLiteral("PowerTransformerEnd.x"), x);
        xml.writeEndElement();
      }
      if (hasTapChanger) {
        const int tapPosition = qRound((tapFactor - 1.0) * 1000.0);
        beginObject(QStringLiteral("RatioTapChanger"), tapChangerId);
        value(QStringLiteral("TapChanger.neutralStep"), 0);
        value(QStringLiteral("TapChanger.normalStep"), 0);
        value(QStringLiteral("TapChanger.step"), tapPosition);
        value(QStringLiteral("RatioTapChanger.stepVoltageIncrement"), 0.1);
        xml.writeEndElement();
      }
    } else {
      value(QStringLiteral("Conductor.length"), 1.0);
      value(QStringLiteral("ACLineSegment.r"),
            std::max(1e-6, branch.value(QStringLiteral("resistanceOhm"), 0.01)
                               .toDouble()));
      value(QStringLiteral("ACLineSegment.x"),
            2.0 * 3.14159265358979323846 * frequency *
                branch.value(QStringLiteral("inductanceH"), 1e-3).toDouble());
      value(QStringLiteral("ACLineSegment.bch"),
            2.0 * 3.14159265358979323846 * frequency *
                branch.value(QStringLiteral("capacitanceF"), 0.0).toDouble());
    }
    return true;
  };
  for (const QVariant &entry : lines)
    writeBranch(entry, false);
  for (const QVariant &entry : transformers)
    writeBranch(entry, true);

  for (const QVariant &entry : loads) {
    const QVariantMap load = entry.toMap();
    const QString id = load.value(QStringLiteral("id")).toString();
    const QString bus = load.value(QStringLiteral("bus")).toString();
    if (id.isEmpty() || bus.isEmpty())
      continue;
    beginObject(QStringLiteral("EnergyConsumer"), id);
    writeMrid(load, id);
    writeIdentifiedName(load, id);
    const double pMW =
        load.contains(QStringLiteral("activePowerW"))
            ? load.value(QStringLiteral("activePowerW")).toDouble() / 1e6
            : load.value(QStringLiteral("activePowerKw"), 0.0).toDouble() /
                  1000.0;
    const double qMvar =
        load.contains(QStringLiteral("reactivePowerVar"))
            ? load.value(QStringLiteral("reactivePowerVar")).toDouble() / 1e6
            : load.value(QStringLiteral("reactivePowerKvar"), 0.0).toDouble() /
                  1000.0;
    value(QStringLiteral("EnergyConsumer.pfixed"), pMW);
    value(QStringLiteral("EnergyConsumer.qfixed"), qMvar);
    xml.writeEndElement();
    terminal(id, bus, 1);
  }
  for (const QVariant &entry : shunts) {
    const QVariantMap shunt = entry.toMap();
    const QString id = shunt.value(QStringLiteral("id")).toString();
    const QString bus = shunt.value(QStringLiteral("bus")).toString();
    if (id.isEmpty() || bus.isEmpty())
      continue;
    beginObject(QStringLiteral("LinearShuntCompensator"), id);
    writeMrid(shunt, id);
    writeIdentifiedName(shunt, id);
    value(QStringLiteral("ShuntCompensator.normalSections"), 1);
    value(QStringLiteral("ShuntCompensator.sections"), 1);
    value(QStringLiteral("LinearShuntCompensator.gPerSection"),
          shunt.value(QStringLiteral("conductanceS"), 0.0));
    value(QStringLiteral("LinearShuntCompensator.bPerSection"),
          shunt.value(QStringLiteral("susceptanceS"), 0.0));
    xml.writeEndElement();
    terminal(id, bus, 1);
  }
  for (const QVariant &entry : generators) {
    const QVariantMap generator = entry.toMap();
    const QString id = generator.value(QStringLiteral("id")).toString();
    const QString bus = generator.value(QStringLiteral("bus")).toString();
    if (id.isEmpty() || bus.isEmpty())
      continue;
    beginObject(QStringLiteral("SynchronousMachine"), id);
    writeMrid(generator, id);
    writeIdentifiedName(generator, id);
    const double pMW =
        generator.contains(QStringLiteral("activePowerW"))
            ? generator.value(QStringLiteral("activePowerW")).toDouble() / 1e6
            : generator.value(QStringLiteral("activePowerKw"), 0.0).toDouble() /
                  1000.0;
    const double qMvar =
        generator.contains(QStringLiteral("reactivePowerVar"))
            ? generator.value(QStringLiteral("reactivePowerVar")).toDouble() /
                  1e6
            : generator.value(QStringLiteral("reactivePowerKvar"), 0.0)
                      .toDouble() /
                  1000.0;
    const double ratedMVA =
        generator.contains(QStringLiteral("ratedPowerVA"))
            ? generator.value(QStringLiteral("ratedPowerVA")).toDouble() / 1e6
            : generator.value(QStringLiteral("ratedPowerKVA"), 100000.0)
                      .toDouble() /
                  1000.0;
    value(QStringLiteral("SynchronousMachine.p"), -pMW);
    value(QStringLiteral("SynchronousMachine.q"), -qMvar);
    value(QStringLiteral("RotatingMachine.ratedS"), ratedMVA);
    value(QStringLiteral("RotatingMachine.ratedU"),
          generator.value(QStringLiteral("voltageV"), 20000.0).toDouble() /
              1000.0);
    xml.writeEndElement();
    terminal(id, bus, 1);
    const QVariantMap parameters =
        generator.value(QStringLiteral("modelParameters")).toMap();
    bool hasDynamicsData =
        parameters.contains(QStringLiteral("cgmesModelType")) ||
        parameters.contains(QStringLiteral("cgmesRotorType"));
    for (const auto &property : dynamicsProperties)
      hasDynamicsData = hasDynamicsData || parameters.contains(property.first);
    if (hasDynamicsData) {
      const QString dynamicsId = id + QStringLiteral("_dynamics");
      beginObject(QStringLiteral("SynchronousMachineTimeConstantReactance"),
                  dynamicsId);
      const QVariantMap dynamicsIdentity{
          {QStringLiteral("cgmesMRID"),
           parameters.value(QStringLiteral("cgmesDynamicsMRID"), dynamicsId)},
          {QStringLiteral("cgmesOriginalName"),
           parameters.value(QStringLiteral("cgmesDynamicsOriginalName"))},
          {QStringLiteral("displayName"),
           QStringLiteral("Dynamics for %1")
               .arg(generator.value(QStringLiteral("displayName"), id)
                        .toString())}};
      writeMrid(dynamicsIdentity, dynamicsId);
      writeIdentifiedName(dynamicsIdentity, dynamicsId);
      reference(QStringLiteral("SynchronousMachineDynamics.synchronousMachine"),
                cimId(id));
      const QString modelType =
          parameters.value(QStringLiteral("cgmesModelType")).toString();
      const QString rotorType =
          parameters.value(QStringLiteral("cgmesRotorType")).toString();
      if (!modelType.isEmpty())
        value(
            QStringLiteral("SynchronousMachineTimeConstantReactance.modelType"),
            modelType);
      if (!rotorType.isEmpty())
        value(
            QStringLiteral("SynchronousMachineTimeConstantReactance.rotorType"),
            rotorType);
      for (const auto &property : dynamicsProperties) {
        if (!parameters.contains(property.first))
          continue;
        bool ok = false;
        const double parameter = parameters.value(property.first).toDouble(&ok);
        if (ok && std::isfinite(parameter))
          value(property.second, parameter);
      }
      xml.writeEndElement();
    }
  }
  if (!sourceBus.isEmpty()) {
    const QString id = network
                           .value(QStringLiteral("slackMachineId"),
                                  QStringLiteral("DPsimReferenceGrid"))
                           .toString();
    const QVariantMap sourceIdentity{
        {QStringLiteral("cgmesMRID"),
         network.value(QStringLiteral("slackMachineMRID"), id)},
        {QStringLiteral("cgmesOriginalName"),
         network.value(QStringLiteral("sourceOriginalName"))},
        {QStringLiteral("displayName"),
         network.value(QStringLiteral("sourceName"),
                       QStringLiteral("Reference grid"))}};
    beginObject(QStringLiteral("ExternalNetworkInjection"), id);
    writeMrid(sourceIdentity, id);
    writeIdentifiedName(sourceIdentity, id);
    value(QStringLiteral("ExternalNetworkInjection.p"), 0.0);
    value(QStringLiteral("ExternalNetworkInjection.q"), 0.0);
    value(QStringLiteral("RotatingMachine.ratedS"), 1000.0);
    value(QStringLiteral("RotatingMachine.ratedU"), sourceVoltageV / 1000.0);
    xml.writeEndElement();
    terminal(id, sourceBus, 1);
  }
  xml.writeEndElement();
  xml.writeEndDocument();
  if (!output.commit()) {
    reportError(QStringLiteral("Could not export CIM network"),
                output.errorString(),
                QStringLiteral(
                    "Check the destination folder and available disk space."));
    return;
  }
  appendLog(QStringLiteral("Exported CIM RDF/XML network to %1").arg(path));
  m_status = QStringLiteral("CIM network exported");
  emit statusChanged();
}

void GuiController::importCim(const QUrl &fileUrl) {
  importCimFiles(QVariantList{QVariant::fromValue(fileUrl)});
}

void GuiController::importDpsimCpp(const QUrl &fileUrl) {
  QString selectedPath = QFileInfo(fileUrl.toLocalFile()).canonicalFilePath();
  if (selectedPath.isEmpty())
    selectedPath = QFileInfo(fileUrl.toString()).canonicalFilePath();
  if (selectedPath.isEmpty() ||
      QFileInfo(selectedPath)
              .suffix()
              .compare(QStringLiteral("cpp"), Qt::CaseInsensitive) != 0) {
    reportError(
        QStringLiteral("Could not import DPsim C++ example"),
        QStringLiteral("Choose an existing DPsim C++ example source file."),
        QStringLiteral("Select a .cpp example from dpsim/examples/cxx "
                       "that exposes a SystemTopology."));
    return;
  }

  QString matchingTemplate;
  for (const QVariant &value : m_adapter.templates()) {
    const QVariantMap entry = value.toMap();
    if (!entry.value(QStringLiteral("id"))
             .toString()
             .startsWith(QStringLiteral("cpp-")) ||
        !entry.value(QStringLiteral("hasSystemTopology")).toBool())
      continue;
    const QString relativeSource =
        entry.value(QStringLiteral("source")).toString();
    QStringList registeredPaths{
        cppExampleSourcePath(relativeSource),
        QFileInfo(entry.value(QStringLiteral("sourcePath")).toString())
            .canonicalFilePath(),
        QFileInfo(entry.value(QStringLiteral("originalSourcePath")).toString())
            .canonicalFilePath()};
    registeredPaths.removeAll(QString{});
    if (registeredPaths.contains(selectedPath)) {
      matchingTemplate = entry.value(QStringLiteral("id")).toString();
      break;
    }
  }
  if (matchingTemplate.isEmpty() && !m_dpsimSourceRoot.isEmpty()) {
    const QString importedSource = QDir(m_dpsimSourceRoot).filePath(
        QStringLiteral("dpsim/examples/cxx/Imported/") +
        QFileInfo(selectedPath).fileName());
    const QVariantMap entry = importedCppRegistration(
        m_dpsimSourceRoot,
        QFileInfo::exists(importedSource) ? importedSource : selectedPath,
        selectedPath);
    if (!entry.isEmpty()) {
      m_adapter.registerCppExample(entry);
      matchingTemplate = entry.value(QStringLiteral("id")).toString();
    }
  }
  if (matchingTemplate.isEmpty()) {
    QFile input(selectedPath);
    constexpr qint64 maxSourceBytes = 8 * 1024 * 1024;
    if (!input.open(QIODevice::ReadOnly) || input.size() > maxSourceBytes) {
      reportError(QStringLiteral("Could not import DPsim C++ source"),
                  QStringLiteral("The source file could not be read or is larger than 8 MiB."),
                  QStringLiteral("Choose a readable DPsim C++ source file."));
      return;
    }
    const QByteArray source = input.readAll();
    const QString sourceText = QString::fromUtf8(source);
    const bool looksLikeDpsim =
        sourceText.contains(QStringLiteral("#include")) &&
        (sourceText.contains(QStringLiteral("DPsim"), Qt::CaseInsensitive) ||
         sourceText.contains(QStringLiteral("SystemTopology")) ||
         sourceText.contains(QStringLiteral("setSystem(")));
    if (!looksLikeDpsim) {
      reportError(QStringLiteral("Could not import DPsim C++ source"),
                  QStringLiteral("The selected source does not look like a DPsim C++ program."),
                  QStringLiteral("Choose a DPsim source file with DPsim headers or simulation setup."));
      return;
    }
    setProjectSaved(QString{});
    m_templateId = QStringLiteral("cpp-readonly");
    m_mode = QStringLiteral("EMT");
    m_configuration = {
        {QStringLiteral("demoName"), QFileInfo(selectedPath).fileName()},
        {QStringLiteral("cppSourcePath"), selectedPath},
        {QStringLiteral("cppSourceText"), sourceText},
        {QStringLiteral("readOnlyCpp"), true},
        {QStringLiteral("buses"), QVariantList{}},
        {QStringLiteral("layoutBuses"), QVariantList{}},
        {QStringLiteral("emt3Components"), QVariantList{}},
        {QStringLiteral("loads"), QVariantList{}},
        {QStringLiteral("lines"), QVariantList{}},
        {QStringLiteral("generators"), QVariantList{}},
        {QStringLiteral("transformers"), QVariantList{}},
        {QStringLiteral("extraLoads"), QVariantList{}},
        {QStringLiteral("extraLines"), QVariantList{}},
        {QStringLiteral("extraTransformers"), QVariantList{}},
        {QStringLiteral("events"), QVariantList{}}};
    m_results.clear();
    invalidateResults();
    emit configurationChanged();
    emit templateChanged();
    emit modeChanged();
    emit statusChanged();
    appendLog(QStringLiteral("Opened DPsim C++ source %1 read-only because it cannot be represented as an editable GUI model.")
                  .arg(QFileInfo(selectedPath).fileName()));
    return;
  }

  setProjectSaved(QString{});
  setTemplateId(matchingTemplate);
  appendLog(QStringLiteral("Imported DPsim C++ topology from %1.")
                .arg(QFileInfo(selectedPath).fileName()));
}

void GuiController::importCimFiles(const QVariantList &fileUrls) {
  if (fileUrls.isEmpty()) {
    appendLog(QStringLiteral("CIM import cancelled."));
    return;
  }
  // Demo networks are distributed as a single ZIP so users can keep each
  // example together. Expand profiles into a temporary directory and feed
  // them through the exact same importer used for individual XML files.
  QVariantList expandedUrls;
  std::vector<std::unique_ptr<QTemporaryDir>> extractedArchives;
  bool hasArchive = false;
  for (const QVariant &fileValue : fileUrls) {
    const QUrl fileUrl = fileValue.toUrl();
    QString path = fileUrl.toLocalFile();
    if (path.isEmpty())
      path = fileValue.toString();
    if (QFileInfo(path).suffix().compare(QStringLiteral("zip"),
                                         Qt::CaseInsensitive) != 0) {
      expandedUrls.push_back(fileValue);
      continue;
    }
    hasArchive = true;
    auto extracted = std::make_unique<QTemporaryDir>();
    if (!extracted->isValid()) {
      reportError(QStringLiteral("Could not open CIM demo archive"),
                  QStringLiteral("A temporary folder could not be created."),
                  QStringLiteral("Check available disk space and try again."));
      return;
    }
    QStringList profiles;
    try {
      profiles = GuiZipArchive::extractCimProfiles(path, extracted->path());
    } catch (const std::exception &error) {
      reportError(
          QStringLiteral("Could not open CIM demo archive"),
          QString::fromUtf8(error.what()),
          QStringLiteral("Choose a valid ZIP containing XML or RDF profiles."));
      return;
    }
    for (const QString &profile : profiles)
      expandedUrls.push_back(QVariant::fromValue(QUrl::fromLocalFile(profile)));
    extractedArchives.push_back(std::move(extracted));
  }
  if (hasArchive) {
    importCimFiles(expandedUrls);
    setMode(QStringLiteral("EMT"));
    return;
  }
  struct CimObject {
    QString type;
    QVariantMap fields;
  };
  QMap<QString, CimObject> objects;
  QStringList paths;
  QStringList observedCimSchemas;
  auto localAttribute = [](const QXmlStreamAttributes &attributes,
                           const QString &name) {
    for (const auto &attribute : attributes)
      if (attribute.name().toString() == name ||
          attribute.qualifiedName().toString().endsWith(QLatin1Char(':') +
                                                        name))
        return attribute.value().toString();
    return QString{};
  };
  auto cleanReference = [](QString value) {
    value = value.trimmed();
    if (value.startsWith(QLatin1Char('#')))
      value.remove(0, 1);
    return value;
  };
  for (const QVariant &fileValue : fileUrls) {
    QUrl fileUrl = fileValue.toUrl();
    QString path = fileUrl.toLocalFile();
    if (path.isEmpty())
      path = fileValue.toString();
    if (path.isEmpty()) {
      reportError(QStringLiteral("Invalid CIM file selection"),
                  QStringLiteral("The selected item is not a local file."),
                  QStringLiteral(
                      "Choose one or more local CIM RDF/XML profile files."));
      return;
    }
    QFile input(path);
    if (!input.open(QIODevice::ReadOnly)) {
      reportError(
          QStringLiteral("Could not read CIM file"),
          QStringLiteral("%1: %2").arg(path, input.errorString()),
          QStringLiteral(
              "Choose readable CIM RDF/XML or CGMES XML profile files."));
      return;
    }
    paths.push_back(path);
    QXmlStreamReader xml(&input);
    QString objectId, objectType;
    QVariantMap fields;
    int objectDepth = -1;
    int depth = 0;
    while (!xml.atEnd()) {
      xml.readNext();
      if (xml.isStartElement()) {
        ++depth;
        if (xml.name() == QStringLiteral("RDF"))
          for (const QXmlStreamNamespaceDeclaration &declaration :
               xml.namespaceDeclarations()) {
            const QString namespaceUri =
                declaration.namespaceUri().toString().toLower();
            const QString schema =
                namespaceUri.contains(QStringLiteral("cim-schema-cim16"))
                    ? QStringLiteral("CIM16")
                : (namespaceUri.endsWith(QStringLiteral("/cim100#")) ||
                   namespaceUri.endsWith(QStringLiteral("/cim100")))
                    ? QStringLiteral("CIM100")
                    : QString{};
            if (!schema.isEmpty() && !observedCimSchemas.contains(schema))
              observedCimSchemas.push_back(schema);
          }
        const QString id =
            localAttribute(xml.attributes(), QStringLiteral("ID"));
        const QString about =
            localAttribute(xml.attributes(), QStringLiteral("about"));
        if (objectDepth < 0 && (!id.isEmpty() || !about.isEmpty())) {
          objectId = cleanReference(id.isEmpty() ? about : id);
          objectType = xml.name().toString();
          fields.clear();
          objectDepth = depth;
        } else if (objectDepth >= 0 && depth == objectDepth + 1) {
          QString key = xml.name().toString();
          const qsizetype dot = key.lastIndexOf(QLatin1Char('.'));
          if (dot >= 0)
            key = key.mid(dot + 1);
          QString value =
              localAttribute(xml.attributes(), QStringLiteral("resource"));
          if (value.isEmpty())
            value =
                localAttribute(xml.attributes(), QStringLiteral("resourceURI"));
          if (value.isEmpty())
            value = localAttribute(xml.attributes(), QStringLiteral("value"));
          if (value.isEmpty()) {
            value = xml.readElementText(QXmlStreamReader::IncludeChildElements);
            --depth;
          }
          value = cleanReference(value);
          if (!fields.contains(key)) {
            fields.insert(key, value);
          } else {
            QVariantList values = fields.value(key).toList();
            if (values.isEmpty())
              values.push_back(fields.value(key));
            values.push_back(value);
            fields.insert(key, values);
          }
        }
      } else if (xml.isEndElement()) {
        if (objectDepth == depth) {
          if (!objectId.isEmpty()) {
            CimObject &object = objects[objectId];
            const auto isGenericEquipmentType = [](const QString &type) {
              return type == QStringLiteral("Equipment") ||
                     type == QStringLiteral("ConductingEquipment") ||
                     type == QStringLiteral("PowerSystemResource") ||
                     type == QStringLiteral("IdentifiedObject");
            };
            if (object.type.isEmpty() || (isGenericEquipmentType(object.type) &&
                                          !isGenericEquipmentType(objectType)))
              object.type = objectType;
            for (auto field = fields.cbegin(); field != fields.cend(); ++field)
              object.fields.insert(field.key(), field.value());
          }
          objectId.clear();
          objectType.clear();
          fields.clear();
          objectDepth = -1;
        }
        --depth;
      }
    }
    if (xml.hasError()) {
      reportError(QStringLiteral("Invalid CIM XML"),
                  QStringLiteral("%1: %2").arg(path, xml.errorString()),
                  QStringLiteral("Check that all selected CIM profile files "
                                 "are well-formed RDF/XML."));
      return;
    }
  }
  QStringList declaredCgmesProfiles;
  QStringList declaredCgmesReleases;
  QStringList unclassifiedCgmesProfiles;
  QStringList cgmesCompatibilityWarnings;
  qsizetype fullModelCount = 0;
  qsizetype fullModelsWithoutProfile = 0;
  bool hasEquipmentProfile = false;
  bool hasTopologyProfile = false;
  bool hasSteadyStateHypothesisProfile = false;
  const QRegularExpression cgmesReleaseExpression(
      QStringLiteral("/(\\d+\\.\\d+(?:\\.\\d+)?)(?:$|[/?#])"));
  for (auto object = objects.cbegin(); object != objects.cend(); ++object) {
    if (object->type.compare(QStringLiteral("FullModel"),
                             Qt::CaseInsensitive) != 0)
      continue;
    ++fullModelCount;
    QStringList profiles;
    const QVariant profileValue =
        object->fields.value(QStringLiteral("profile"));
    if (profileValue.metaType().id() == QMetaType::QVariantList) {
      for (const QVariant &entry : profileValue.toList())
        if (!entry.toString().trimmed().isEmpty())
          profiles.push_back(entry.toString().trimmed());
    } else if (!profileValue.toString().trimmed().isEmpty()) {
      profiles.push_back(profileValue.toString().trimmed());
    }
    if (profiles.isEmpty()) {
      ++fullModelsWithoutProfile;
      continue;
    }
    for (const QString &profile : profiles) {
      if (!declaredCgmesProfiles.contains(profile))
        declaredCgmesProfiles.push_back(profile);
      const QString normalized = profile.toLower();
      if (normalized.contains(QStringLiteral("coreequipment")) ||
          normalized.contains(QStringLiteral("/equipment")))
        hasEquipmentProfile = true;
      if (normalized.contains(QStringLiteral("topology")))
        hasTopologyProfile = true;
      if (normalized.contains(QStringLiteral("steadystatehypothesis")))
        hasSteadyStateHypothesisProfile = true;
      const auto knownProfile = [&normalized](const QStringList &tokens) {
        return std::any_of(tokens.cbegin(), tokens.cend(),
                           [&normalized](const QString &token) {
                             return normalized.contains(token);
                           });
      };
      if (!knownProfile(
              {QStringLiteral("equipment"), QStringLiteral("topology"),
               QStringLiteral("steadystatehypothesis"),
               QStringLiteral("statevariables"), QStringLiteral("dynamics"),
               QStringLiteral("diagramlayout"), QStringLiteral("boundary"),
               QStringLiteral("operationalschedule"),
               QStringLiteral("shortcircuit"), QStringLiteral("geographical"),
               QStringLiteral("measurement")}))
        unclassifiedCgmesProfiles.push_back(profile);
      const QRegularExpressionMatch releaseMatch =
          cgmesReleaseExpression.match(profile);
      if (releaseMatch.hasMatch()) {
        const QString release = releaseMatch.captured(1);
        if (!declaredCgmesReleases.contains(release))
          declaredCgmesReleases.push_back(release);
      }
    }
  }
  if (fullModelCount > 0) {
    if (fullModelsWithoutProfile > 0)
      cgmesCompatibilityWarnings.push_back(
          QStringLiteral("%1 FullModel object(s) do not declare Model.profile")
              .arg(fullModelsWithoutProfile));
    if (!hasEquipmentProfile)
      cgmesCompatibilityWarnings.push_back(QStringLiteral(
          "no declared Equipment/CoreEquipment profile was found"));
    if (!hasTopologyProfile)
      cgmesCompatibilityWarnings.push_back(
          QStringLiteral("no declared Topology profile was found"));
    if (!hasSteadyStateHypothesisProfile)
      cgmesCompatibilityWarnings.push_back(QStringLiteral(
          "no declared SteadyStateHypothesis profile was found"));
    if (declaredCgmesReleases.isEmpty())
      cgmesCompatibilityWarnings.push_back(
          QStringLiteral("profile release could not be identified from the "
                         "declared profile URIs"));
    else {
      for (const QString &release : declaredCgmesReleases)
        if (release != QStringLiteral("2.4.15") &&
            release != QStringLiteral("3.0"))
          cgmesCompatibilityWarnings.push_back(
              QStringLiteral("declared profile release %1 is outside the "
                             "verified 2.4.15/3.0 set")
                  .arg(release));
      if (declaredCgmesReleases.size() > 1)
        cgmesCompatibilityWarnings.push_back(
            QStringLiteral("multiple declared profile releases were found: %1")
                .arg(declaredCgmesReleases.join(QStringLiteral(", "))));
      if (observedCimSchemas.isEmpty())
        cgmesCompatibilityWarnings.push_back(QStringLiteral(
            "the RDF/XML CIM namespace could not be identified"));
      if (declaredCgmesReleases.contains(QStringLiteral("3.0")) &&
          observedCimSchemas.contains(QStringLiteral("CIM16")))
        cgmesCompatibilityWarnings.push_back(QStringLiteral(
            "a declared 3.0 profile is paired with the CIM16 RDF namespace"));
      if (declaredCgmesReleases.contains(QStringLiteral("2.4.15")) &&
          observedCimSchemas.contains(QStringLiteral("CIM100")))
        cgmesCompatibilityWarnings.push_back(
            QStringLiteral("a declared 2.4.15 profile is paired with the "
                           "CIM100 RDF namespace"));
    }
    if (!unclassifiedCgmesProfiles.isEmpty()) {
      unclassifiedCgmesProfiles.removeDuplicates();
      cgmesCompatibilityWarnings.push_back(
          QStringLiteral("unclassified profile URI(s) need review: %1")
              .arg(unclassifiedCgmesProfiles.join(QStringLiteral(", "))));
    }
  }
  auto numeric = [](const QVariantMap &map, const QStringList &keys,
                    double fallback = 0.0) {
    for (const QString &key : keys) {
      bool ok = false;
      const double value = map.value(key).toString().toDouble(&ok);
      if (ok && std::isfinite(value))
        return value;
    }
    return fallback;
  };
  QVariantList buses, lines, transformers, loads, generators, shunts;
  QMap<QString, QString> names;
  QMap<QString, QString> mrids;
  QMap<QString, QVariantMap> objectFields;
  for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
    names.insert(it.key(),
                 it->fields.value(QStringLiteral("name")).toString().trimmed());
    const QString mrid =
        it->fields.value(QStringLiteral("mRID")).toString().trimmed();
    mrids.insert(it.key(), mrid.isEmpty() ? it.key() : cleanReference(mrid));
    objectFields.insert(it.key(), it->fields);
  }
  QMap<QString, double> baseFrequencyById;
  for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
    if (it->type != QStringLiteral("BaseFrequency"))
      continue;
    const double frequency =
        numeric(it->fields, {QStringLiteral("nominalFrequency")});
    if (std::isfinite(frequency) && frequency > 0.0 && frequency <= 1000.0)
      baseFrequencyById.insert(it.key(), frequency);
  }
  auto equipmentFrequency = [&](const QString &equipmentId) {
    const QString baseFrequencyId = objectFields.value(equipmentId)
                                        .value(QStringLiteral("BaseFrequency"))
                                        .toString();
    return baseFrequencyById.value(baseFrequencyId, 0.0);
  };
  double systemFrequencyHz = 0.0;
  bool conflictingBaseFrequencies = false;
  auto includeSystemFrequency = [&](double frequency) {
    if (!(std::isfinite(frequency) && frequency > 0.0))
      return;
    if (systemFrequencyHz <= 0.0) {
      systemFrequencyHz = frequency;
    } else if (std::abs(systemFrequencyHz - frequency) > 1e-6) {
      conflictingBaseFrequencies = true;
    }
  };
  for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
    if (it->type == QStringLiteral("ACLineSegment") ||
        it->type == QStringLiteral("PowerTransformer"))
      includeSystemFrequency(equipmentFrequency(it.key()));
  }
  if (systemFrequencyHz <= 0.0 && baseFrequencyById.size() == 1)
    systemFrequencyHz = baseFrequencyById.cbegin().value();
  if (conflictingBaseFrequencies) {
    reportError(
        QStringLiteral("Inconsistent CGMES base frequencies"),
        QStringLiteral("Connected AC equipment references different base "
                       "frequencies; the GUI cannot convert their reactances "
                       "to one consistent network model."),
        QStringLiteral("Use a CGMES profile set with one consistent AC "
                       "system frequency."));
    return;
  }
  if (systemFrequencyHz <= 0.0) {
    systemFrequencyHz = 50.0;
    appendLog(QStringLiteral(
        "CGMES does not specify BaseFrequency; using the 50 Hz default."));
  }
  auto frequencyForEquipment = [&](const QString &equipmentId) {
    const double frequency = equipmentFrequency(equipmentId);
    return frequency > 0.0 ? frequency : systemFrequencyHz;
  };
  auto ratioTapFactor = [&](const QVariantMap &transformerEnd) {
    const QString tapChangerId =
        transformerEnd.value(QStringLiteral("RatioTapChanger")).toString();
    if (tapChangerId.isEmpty())
      return 1.0;
    const QVariantMap tapChanger = objectFields.value(tapChangerId);
    bool stepOk = false;
    const double step =
        tapChanger.value(QStringLiteral("step")).toString().toDouble(&stepOk);
    const double neutralStep =
        numeric(tapChanger, {QStringLiteral("neutralStep")}, 0.0);
    const double stepVoltageIncrement =
        numeric(tapChanger, {QStringLiteral("stepVoltageIncrement")});
    double ratio = 0.0;
    if (stepOk && std::isfinite(step) && step > 0.5 && step < 1.5 &&
        std::abs(step - std::round(step)) > 1e-6) {
      // Some CIM exports encode the current ratio directly in `step`.
      ratio = step;
    } else if (stepOk && std::isfinite(step) &&
               std::isfinite(stepVoltageIncrement) &&
               stepVoltageIncrement > 0.0) {
      // In the CIM tap-position form, the step increment is expressed as a
      // percent per step relative to the neutral position.
      ratio = 1.0 + (step - neutralStep) * stepVoltageIncrement / 100.0;
    }
    if (!(std::isfinite(ratio) && ratio >= 0.5 && ratio <= 1.5)) {
      appendLog(
          QStringLiteral("Ignored unsupported CGMES ratio tap changer %1: "
                         "its current ratio could not be resolved.")
              .arg(tapChangerId));
      return 1.0;
    }
    return ratio;
  };
  auto nominalVoltageForNode = [&](const QString &nodeId) {
    const QVariantMap node = objectFields.value(nodeId);
    double voltage = numeric(
        node, {QStringLiteral("nominalVoltage"), QStringLiteral("voltage")});
    QString container =
        node.value(QStringLiteral("ConnectivityNodeContainer")).toString();
    if (container.isEmpty())
      container =
          node.value(QStringLiteral("ConnectivityNodeContainerId")).toString();
    QString baseVoltageId =
        node.value(QStringLiteral("BaseVoltage")).toString();
    QSet<QString> visitedContainers;
    for (int depth = 0; baseVoltageId.isEmpty() && !container.isEmpty() &&
                        depth < 5 && !visitedContainers.contains(container);
         ++depth) {
      visitedContainers.insert(container);
      const QVariantMap containerFields = objectFields.value(container);
      baseVoltageId =
          containerFields.value(QStringLiteral("BaseVoltage")).toString();
      QString parent =
          containerFields.value(QStringLiteral("ConnectivityNodeContainer"))
              .toString();
      if (parent.isEmpty())
        parent =
            containerFields.value(QStringLiteral("VoltageLevel")).toString();
      container = parent;
    }
    if (voltage <= 0)
      voltage = numeric(objectFields.value(baseVoltageId),
                        {QStringLiteral("nominalVoltage")});
    if (voltage > 0 && voltage <= 1000.0)
      voltage *= 1000.0; // CGMES BaseVoltage.nominalVoltage is in kV.
    return voltage > 0 ? voltage : 20e3;
  };
  bool hasTopologicalNodes = false;
  for (auto it = objects.cbegin(); it != objects.cend(); ++it)
    hasTopologicalNodes =
        hasTopologicalNodes || it->type == QStringLiteral("TopologicalNode");
  QMap<QString, QString> connectivityToTopology;
  for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
    if (it->type != QStringLiteral("ConnectivityNode"))
      continue;
    const QString topologicalNode =
        it->fields.value(QStringLiteral("TopologicalNode")).toString();
    if (!topologicalNode.isEmpty())
      connectivityToTopology.insert(it.key(), topologicalNode);
  }
  QStringList nodeIds;
  QMap<QString, QString> busDisplayNames;
  for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
    const bool isSelectedNode =
        hasTopologicalNodes
            ? (it->type == QStringLiteral("TopologicalNode") ||
               (it->type == QStringLiteral("ConnectivityNode") &&
                !connectivityToTopology.contains(it.key())))
            : it->type == QStringLiteral("ConnectivityNode");
    if (!isSelectedNode)
      continue;
    nodeIds.push_back(it.key());
    const double nominalV = nominalVoltageForNode(it.key());
    const QString originalName = names.value(it.key());
    static const QRegularExpression numberedTechnicalNode(
        QStringLiteral("^(?:TN|TOPOLOGICAL[_ ]?NODE|CONNECTIVITY[_ ]?NODE)"
                       "\\s*_?\\s*(\\d+)$"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression opaqueUuid(
        QStringLiteral("^[0-9a-fA-F]{8}(?:-[0-9a-fA-F]{4}){3}-"
                       "[0-9a-fA-F]{12}$"));
    const QRegularExpressionMatch topologyNameMatch =
        numberedTechnicalNode.match(originalName.trimmed());
    const QString displayName =
        originalName.isEmpty() ||
                opaqueUuid.match(originalName.trimmed()).hasMatch()
            ? QStringLiteral("Bus %1").arg(buses.size() + 1)
            : (topologyNameMatch.hasMatch()
                   ? QStringLiteral("Bus %1").arg(topologyNameMatch.captured(1))
                   : originalName);
    busDisplayNames.insert(it.key(), displayName);
    QVariantMap bus{{QStringLiteral("id"), it.key()},
                    {QStringLiteral("name"), displayName},
                    {QStringLiteral("displayName"), displayName},
                    {QStringLiteral("cgmesMRID"), mrids.value(it.key())},
                    {QStringLiteral("cgmesOriginalName"), originalName},
                    {QStringLiteral("nominalVoltageV"), nominalV}};
    buses.push_back(bus);
  }
  const double busCount = std::max<qsizetype>(1, nodeIds.size());
  for (qsizetype i = 0; i < buses.size(); ++i) {
    QVariantMap bus = buses[i].toMap();
    const double angle = 2.0 * 3.14159265358979323846 * i / busCount;
    bus.insert(QStringLiteral("x"), 0.5 + 0.39 * std::cos(angle));
    bus.insert(QStringLiteral("y"), 0.5 + 0.39 * std::sin(angle));
    buses[i] = bus;
  }
  QMap<QString, QStringList> equipmentBuses;
  QMap<QString, QString> terminalBuses;
  QMap<QString, QVariantList> transformerEnds;
  // CIM commonly writes the terminal-to-node relation only from the
  // TopologicalNode side (TopologicalNode.Terminal). Preserve and resolve
  // those repeated inverse links as well as the direct Terminal.TopologicalNode
  // property emitted by some CGMES exporters.
  auto referenceList = [](const QVariant &value) {
    const QVariantList values = value.toList();
    return values.isEmpty() && value.isValid() ? QVariantList{value} : values;
  };
  for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
    if (it->type != QStringLiteral("TopologicalNode") &&
        it->type != QStringLiteral("ConnectivityNode"))
      continue;
    for (const QVariant &terminal :
         referenceList(it->fields.value(QStringLiteral("Terminal"))))
      terminalBuses.insert(terminal.toString(), it.key());
  }
  for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
    if (it->type == QStringLiteral("PowerTransformerEnd")) {
      const QString transformer =
          it->fields.value(QStringLiteral("PowerTransformer")).toString();
      if (!transformer.isEmpty()) {
        QVariantMap endFields = it->fields;
        endFields.insert(QStringLiteral("_cimId"), it.key());
        transformerEnds[transformer].push_back(endFields);
      }
      continue;
    }
    if (it->type != QStringLiteral("Terminal"))
      continue;
    const QString equipment =
        it->fields.value(QStringLiteral("ConductingEquipment")).toString();
    const QString connected =
        it->fields.value(QStringLiteral("connected")).toString();
    if (connected.compare(QStringLiteral("false"), Qt::CaseInsensitive) == 0)
      continue;
    QString node =
        it->fields.value(QStringLiteral("TopologicalNode")).toString();
    if (node.isEmpty())
      node = it->fields.value(QStringLiteral("ConnectivityNode")).toString();
    if (node.isEmpty())
      node = terminalBuses.value(it.key());
    if (connectivityToTopology.contains(node))
      node = connectivityToTopology.value(node);
    if (!nodeIds.contains(node))
      continue; // Profile sets can reference terminals absent from their TP.
    if (!equipment.isEmpty() && !node.isEmpty()) {
      equipmentBuses[equipment].push_back(node);
      terminalBuses.insert(it.key(), node);
    }
  }
  auto valueOf = [&](const QString &id, const QStringList &keys,
                     double fallback = 0.0) {
    return numeric(objectFields.value(id), keys, fallback);
  };
  auto cimVoltageV = [](double value) {
    return value > 0 && value <= 1000.0 ? value * 1000.0 : value;
  };
  auto cimPowerW = [](double value) {
    return value * 1e6; // CIM ActivePower/ReactivePower values are MW/Mvar.
  };
  auto cimApparentPowerVA = [](double value) {
    return value > 0 && value <= 1e6 ? value * 1e6 : value;
  };
  auto cgmesFields = [&names, &mrids](const QString &id) {
    return QVariantMap{{QStringLiteral("cgmesMRID"), mrids.value(id, id)},
                       {QStringLiteral("cgmesOriginalName"), names.value(id)}};
  };
  QMap<QString, int> linePairCounts, transformerPairCounts, loadBusCounts;
  struct CimMachine {
    QString id, mrid, name, bus;
    double rated = 0.0, active = 0.0, reactive = 0.0, voltage = 0.0,
           referencePriority = 0.0;
    QVariantMap modelParameters;
    bool externalInjection = false;
  };
  // CGMES DY model objects carry machine parameters and refer back to the
  // equipment model through SynchronousMachineDynamics.synchronousMachine.
  // Resolve that link during import so DP and EMT receive the same SSN model
  // parameters; result processing must not alter simulated waveforms.
  QMap<QString, QVariantMap> synchronousMachineParameters;
  const auto insertDynamicParameter = [&](QVariantMap &parameters,
                                          const QVariantMap &fields,
                                          const QString &cimKey,
                                          const QString &modelKey,
                                          bool allowZero = false) {
    bool ok = false;
    const double value = fields.value(cimKey).toString().toDouble(&ok);
    if (ok && std::isfinite(value) && (allowZero ? value >= 0.0 : value > 0.0))
      parameters.insert(modelKey, value);
  };
  for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
    if (!it->type.startsWith(QStringLiteral("SynchronousMachine")))
      continue;
    const QVariantMap &fields = it->fields;
    const QString machineId =
        fields.value(QStringLiteral("synchronousMachine")).toString();
    if (machineId.isEmpty())
      continue;
    QVariantMap parameters = synchronousMachineParameters.value(machineId);
    const QString modelType =
        fields.value(QStringLiteral("modelType")).toString().trimmed();
    const QString rotorType =
        fields.value(QStringLiteral("rotorType")).toString().trimmed();
    if (!modelType.isEmpty())
      parameters.insert(QStringLiteral("cgmesModelType"), modelType);
    if (!rotorType.isEmpty())
      parameters.insert(QStringLiteral("cgmesRotorType"), rotorType);
    parameters.insert(QStringLiteral("cgmesDynamicsMRID"),
                      mrids.value(it.key(), it.key()));
    const QString dynamicsName = names.value(it.key()).trimmed();
    if (!dynamicsName.isEmpty())
      parameters.insert(QStringLiteral("cgmesDynamicsOriginalName"),
                        dynamicsName);
    insertDynamicParameter(parameters, fields, QStringLiteral("inertia"),
                           QStringLiteral("inertiaSeconds"));
    insertDynamicParameter(parameters, fields, QStringLiteral("damping"),
                           QStringLiteral("dampingPu"), true);
    insertDynamicParameter(parameters, fields,
                           QStringLiteral("statorResistance"),
                           QStringLiteral("resistancePu"), true);
    insertDynamicParameter(parameters, fields, QStringLiteral("xDirectSync"),
                           QStringLiteral("xdPu"));
    insertDynamicParameter(parameters, fields, QStringLiteral("xQuadSync"),
                           QStringLiteral("xqPu"));
    insertDynamicParameter(parameters, fields, QStringLiteral("xDirectTrans"),
                           QStringLiteral("xdTransientPu"));
    insertDynamicParameter(parameters, fields, QStringLiteral("xQuadTrans"),
                           QStringLiteral("xqTransientPu"));
    insertDynamicParameter(parameters, fields, QStringLiteral("tpdo"),
                           QStringLiteral("td0TransientSeconds"));
    insertDynamicParameter(parameters, fields, QStringLiteral("tpqo"),
                           QStringLiteral("tq0TransientSeconds"));
    if (!parameters.isEmpty())
      synchronousMachineParameters.insert(machineId, parameters);
  }
  std::vector<CimMachine> machines;
  QString sourceBus;
  QString sourceMachineId;
  QString sourceMachineMrid;
  QString sourceMachineName;
  QString sourceMachineOriginalName;
  double sourceVoltageKv = 20.0;
  int loadIndex = 0, generatorIndex = 0;
  for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
    const QStringList connected = equipmentBuses.value(it.key());
    const QString type = it->type;
    const QVariantMap f = it->fields;
    if (f.value(QStringLiteral("inService"))
            .toString()
            .compare(QStringLiteral("false"), Qt::CaseInsensitive) == 0)
      continue;
    if (type == QStringLiteral("ACLineSegment") && connected.size() >= 2) {
      const double x = valueOf(it.key(), {QStringLiteral("x")}, 0.01);
      const double b =
          valueOf(it.key(), {QStringLiteral("bch"), QStringLiteral("bch1")});
      const double frequency = frequencyForEquipment(it.key());
      QString pairKey = connected[0] < connected[1]
                            ? connected[0] + QLatin1Char('|') + connected[1]
                            : connected[1] + QLatin1Char('|') + connected[0];
      const int parallelLineIndex = ++linePairCounts[pairKey];
      QString displayName = names.value(it.key());
      if (displayName.isEmpty()) {
        displayName =
            QStringLiteral("Line %1%2–%3")
                .arg(parallelLineIndex > 1
                         ? QString::number(parallelLineIndex) + QLatin1Char(' ')
                         : QString{},
                     busDisplayNames.value(connected[0]),
                     busDisplayNames.value(connected[1]));
      }
      QVariantMap line = cgmesFields(it.key());
      line.insert(QStringLiteral("id"), it.key());
      line.insert(QStringLiteral("name"), displayName);
      line.insert(QStringLiteral("displayName"), displayName);
      line.insert(QStringLiteral("from"), connected[0]);
      line.insert(QStringLiteral("to"), connected[1]);
      line.insert(
          QStringLiteral("resistanceOhm"),
          std::max(1e-6, valueOf(it.key(), {QStringLiteral("r")}, 0.01)));
      line.insert(QStringLiteral("inductanceH"),
                  x / (2.0 * 3.14159265358979323846 * frequency));
      line.insert(QStringLiteral("capacitanceF"),
                  b / (2.0 * 3.14159265358979323846 * frequency));
      lines.push_back(line);
    } else if ((type == QStringLiteral("EnergyConsumer") ||
                type == QStringLiteral("ConformLoad") ||
                type == QStringLiteral("NonConformLoad")) &&
               !connected.isEmpty()) {
      const int sameBusLoadIndex = ++loadBusCounts[connected.first()];
      QString displayName = names.value(it.key());
      if (displayName.isEmpty())
        displayName = QStringLiteral("Load%1 @ %2")
                          .arg(sameBusLoadIndex > 1
                                   ? QStringLiteral(" %1").arg(sameBusLoadIndex)
                                   : QString{},
                               busDisplayNames.value(connected.first()));
      QVariantMap load = cgmesFields(it.key());
      load.insert(QStringLiteral("id"), it.key());
      load.insert(QStringLiteral("name"), displayName);
      load.insert(QStringLiteral("displayName"), displayName);
      load.insert(QStringLiteral("bus"), connected.first());
      load.insert(
          QStringLiteral("activePowerKw"),
          valueOf(it.key(), {QStringLiteral("pfixed"), QStringLiteral("p")}) *
              1000.0);
      load.insert(
          QStringLiteral("reactivePowerKvar"),
          valueOf(it.key(), {QStringLiteral("qfixed"), QStringLiteral("q")}) *
              1000.0);
      loads.push_back(load);
      ++loadIndex;
    } else if ((type == QStringLiteral("SynchronousMachine") ||
                type == QStringLiteral("EquivalentInjection") ||
                type == QStringLiteral("ExternalNetworkInjection")) &&
               !connected.isEmpty()) {
      const double rated = cimApparentPowerVA(
          valueOf(it.key(), {QStringLiteral("ratedS")}, 100.0));
      const double active = cimPowerW(
          valueOf(it.key(), {QStringLiteral("p"), QStringLiteral("targetP")}));
      const double reactive = cimPowerW(
          valueOf(it.key(), {QStringLiteral("q"), QStringLiteral("targetQ")}));
      const double voltage =
          cimVoltageV(valueOf(it.key(), {QStringLiteral("ratedU")},
                              nominalVoltageForNode(connected.first())));
      const double activeSetpoint = std::max(0.0, -active);
      const double apparentSetpoint = std::hypot(activeSetpoint, reactive);
      machines.push_back(
          {it.key(), mrids.value(it.key(), it.key()), names.value(it.key()),
           connected.first(), std::max(rated, apparentSetpoint), activeSetpoint,
           -reactive, voltage,
           valueOf(it.key(), {QStringLiteral("referencePriority")}),
           synchronousMachineParameters.value(it.key()),
           type == QStringLiteral("ExternalNetworkInjection")});
    } else if ((type == QStringLiteral("LinearShuntCompensator") ||
                type == QStringLiteral("NonlinearShuntCompensator") ||
                type == QStringLiteral("StaticVarCompensator") ||
                type == QStringLiteral("EquivalentShunt")) &&
               !connected.isEmpty()) {
      const double sections = numeric(
          f, {QStringLiteral("sections"), QStringLiteral("normalSections")},
          1.0);
      double conductance =
          numeric(f, {QStringLiteral("gPerSection"), QStringLiteral("g")});
      double susceptance =
          numeric(f, {QStringLiteral("bPerSection"), QStringLiteral("b")});
      if (type != QStringLiteral("StaticVarCompensator")) {
        conductance *= sections;
        susceptance *= sections;
      }
      if (std::abs(conductance) > 1e-15 || std::abs(susceptance) > 1e-15) {
        const QString displayName =
            names.value(it.key()).isEmpty()
                ? QStringLiteral("Shunt at %1")
                      .arg(busDisplayNames.value(connected.first(),
                                                 connected.first()))
                : names.value(it.key());
        QVariantMap shunt = cgmesFields(it.key());
        shunt.insert(QStringLiteral("id"), it.key());
        shunt.insert(QStringLiteral("name"), displayName);
        shunt.insert(QStringLiteral("displayName"), displayName);
        shunt.insert(QStringLiteral("bus"), connected.first());
        shunt.insert(QStringLiteral("conductanceS"), conductance);
        shunt.insert(QStringLiteral("susceptanceS"), susceptance);
        shunts.push_back(shunt);
      }
    } else if (type == QStringLiteral("PowerTransformer") &&
               connected.size() >= 2) {
      double primary = nominalVoltageForNode(connected[0]);
      double secondary = nominalVoltageForNode(connected[1]);
      QString fromBus = connected[0], toBus = connected[1];
      double resistance = 0.01, reactance = 1e-3, ratedPower = 100e6;
      double transformerRatioAbs = 1.0;
      QVariantList ends = transformerEnds.value(it.key());
      std::sort(
          ends.begin(), ends.end(),
          [](const QVariant &left, const QVariant &right) {
            return left.toMap().value(QStringLiteral("endNumber")).toInt() <
                   right.toMap().value(QStringLiteral("endNumber")).toInt();
          });
      if (ends.size() >= 2) {
        const QVariantMap first = ends[0].toMap();
        const QVariantMap second = ends[1].toMap();
        const QString firstNode = terminalBuses.value(
            first.value(QStringLiteral("Terminal")).toString());
        const QString secondNode = terminalBuses.value(
            second.value(QStringLiteral("Terminal")).toString());
        if (!firstNode.isEmpty() && !secondNode.isEmpty()) {
          fromBus = firstNode;
          toBus = secondNode;
          primary = nominalVoltageForNode(firstNode);
          secondary = nominalVoltageForNode(secondNode);
        }
        primary = cimVoltageV(
            numeric(first, {QStringLiteral("ratedU")}, primary / 1000.0));
        secondary = cimVoltageV(
            numeric(second, {QStringLiteral("ratedU")}, secondary / 1000.0));
        resistance = numeric(first, {QStringLiteral("r")}, resistance) +
                     numeric(second, {QStringLiteral("r")});
        reactance = numeric(first, {QStringLiteral("x")}, reactance) +
                    numeric(second, {QStringLiteral("x")});
        // SP::Ph1::Transformer expects the physical winding voltage ratio;
        // its per-unit conversion then divides by the nominal bus voltage
        // ratio.  Keeping only ratedU/baseVoltage here loses the winding
        // ratio on different-voltage sides (for example 345/138 kV).
        transformerRatioAbs = primary / secondary * ratioTapFactor(first) /
                              ratioTapFactor(second);
        const auto importEndShunt = [&](const QVariantMap &end,
                                        const QString &bus) {
          const double conductance = numeric(end, {QStringLiteral("g")});
          const double susceptance = numeric(end, {QStringLiteral("b")});
          if (bus.isEmpty() || (std::abs(conductance) <= 1e-15 &&
                                std::abs(susceptance) <= 1e-15))
            return;
          const QString endId = end.value(QStringLiteral("_cimId")).toString();
          const QString shuntId = endId.isEmpty()
                                      ? it.key() + QStringLiteral("_end_shunt")
                                      : endId + QStringLiteral("_shunt");
          const QString winding =
              end.value(QStringLiteral("endNumber")).toString();
          const QString label = QStringLiteral("%1 winding %2 shunt at %3")
                                    .arg(names.value(it.key()), winding,
                                         busDisplayNames.value(bus, bus));
          QVariantMap shunt = cgmesFields(endId.isEmpty() ? it.key() : endId);
          shunt.insert(QStringLiteral("id"), shuntId);
          shunt.insert(QStringLiteral("name"), label);
          shunt.insert(QStringLiteral("displayName"), label);
          shunt.insert(QStringLiteral("bus"), bus);
          shunt.insert(QStringLiteral("conductanceS"), conductance);
          shunt.insert(QStringLiteral("susceptanceS"), susceptance);
          shunts.push_back(shunt);
        };
        importEndShunt(first, firstNode);
        importEndShunt(second, secondNode);
        ratedPower = cimApparentPowerVA(
            std::max(numeric(first, {QStringLiteral("ratedS")}),
                     numeric(second, {QStringLiteral("ratedS")})));
        if (ratedPower <= 0)
          ratedPower = 100e6;
      }
      const QString pairKey = fromBus < toBus
                                  ? fromBus + QLatin1Char('|') + toBus
                                  : toBus + QLatin1Char('|') + fromBus;
      const int samePairIndex = ++transformerPairCounts[pairKey];
      QString displayName = names.value(it.key());
      if (displayName.isEmpty())
        displayName = QStringLiteral("Transformer%1 %2–%3")
                          .arg(samePairIndex > 1
                                   ? QStringLiteral(" %1").arg(samePairIndex)
                                   : QString{},
                               busDisplayNames.value(fromBus),
                               busDisplayNames.value(toBus));
      QVariantMap transformer = cgmesFields(it.key());
      transformer.insert(QStringLiteral("id"), it.key());
      transformer.insert(QStringLiteral("name"), displayName);
      transformer.insert(QStringLiteral("displayName"), displayName);
      transformer.insert(QStringLiteral("from"), fromBus);
      transformer.insert(QStringLiteral("to"), toBus);
      transformer.insert(QStringLiteral("nominalVoltagePrimaryV"), primary);
      transformer.insert(QStringLiteral("nominalVoltageSecondaryV"), secondary);
      transformer.insert(QStringLiteral("ratioAbs"), transformerRatioAbs);
      transformer.insert(QStringLiteral("ratedPowerVA"), ratedPower);
      transformer.insert(QStringLiteral("resistanceOhm"), resistance);
      transformer.insert(QStringLiteral("inductanceH"),
                         reactance / (2.0 * 3.14159265358979323846 *
                                      frequencyForEquipment(it.key())));
      // Do not invent a magnetizing admittance when the CIM transformer end
      // does not provide one.  A nearly open branch keeps the runner's
      // positive-parameter validation while matching series-only benchmark
      // equivalents such as MATPOWER cases.
      transformer.insert(QStringLiteral("noLoadCurrentPu"), 1e-9);
      transformer.insert(QStringLiteral("noLoadLossPu"), 1e-12);
      transformers.push_back(transformer);
    }
  }
  if (!machines.empty()) {
    const bool hasReferencePriority = std::any_of(
        machines.cbegin(), machines.cend(), [](const CimMachine &machine) {
          return machine.referencePriority > 0;
        });
    const auto slack = std::max_element(
        machines.cbegin(), machines.cend(),
        [hasReferencePriority](const CimMachine &left,
                               const CimMachine &right) {
          if (hasReferencePriority &&
              left.referencePriority != right.referencePriority)
            return left.referencePriority < right.referencePriority;
          if (!hasReferencePriority &&
              left.externalInjection != right.externalInjection)
            return !left.externalInjection;
          return left.rated < right.rated;
        });
    sourceBus = slack->bus;
    sourceMachineId = slack->id;
    sourceMachineMrid = slack->mrid;
    sourceMachineOriginalName = slack->name;
    sourceMachineName = slack->name.isEmpty()
                            ? QStringLiteral("Grid source @ %1")
                                  .arg(busDisplayNames.value(slack->bus))
                            : slack->name;
    sourceVoltageKv = slack->voltage / 1000.0;
    for (auto it = machines.cbegin(); it != machines.cend(); ++it) {
      if (it == slack || it->bus == slack->bus)
        continue;
      ++generatorIndex;
      const QString displayName = it->name.isEmpty()
                                      ? QStringLiteral("Generator %1 @ %2")
                                            .arg(generatorIndex)
                                            .arg(busDisplayNames.value(it->bus))
                                      : it->name;
      generators.push_back(QVariantMap{
          {QStringLiteral("id"), it->id},
          {QStringLiteral("name"), displayName},
          {QStringLiteral("displayName"), displayName},
          {QStringLiteral("cgmesMRID"), it->mrid},
          {QStringLiteral("cgmesOriginalName"), it->name},
          {QStringLiteral("bus"), it->bus},
          {QStringLiteral("ratedPowerVA"), it->rated},
          {QStringLiteral("activePowerW"), it->active},
          {QStringLiteral("reactivePowerVar"), it->reactive},
          {QStringLiteral("voltageV"), it->voltage},
          {QStringLiteral("modelParameters"), it->modelParameters}});
    }
  }
  QMap<QString, QStringList> networkAdjacency;
  auto addNetworkEdge = [&](const QVariantMap &branch) {
    const QString from = branch.value(QStringLiteral("from")).toString();
    const QString to = branch.value(QStringLiteral("to")).toString();
    networkAdjacency[from].push_back(to);
    networkAdjacency[to].push_back(from);
  };
  for (const QVariant &branch : lines)
    addNetworkEdge(branch.toMap());
  for (const QVariant &branch : transformers)
    addNetworkEdge(branch.toMap());
  QSet<QString> energizedBuses;
  if (!sourceBus.isEmpty()) {
    QStringList pending{sourceBus};
    while (!pending.isEmpty()) {
      const QString bus = pending.takeLast();
      if (energizedBuses.contains(bus))
        continue;
      energizedBuses.insert(bus);
      for (const QString &neighbor : networkAdjacency.value(bus))
        if (!energizedBuses.contains(neighbor))
          pending.push_back(neighbor);
    }
  }
  if (!energizedBuses.isEmpty()) {
    const qsizetype originalBusCount = buses.size();
    auto filterBranches = [&](QVariantList &branches) {
      QVariantList connected;
      for (const QVariant &value : branches) {
        const QVariantMap branch = value.toMap();
        if (energizedBuses.contains(
                branch.value(QStringLiteral("from")).toString()) &&
            energizedBuses.contains(
                branch.value(QStringLiteral("to")).toString()))
          connected.push_back(value);
      }
      branches = connected;
    };
    filterBranches(lines);
    filterBranches(transformers);
    auto filterDevices = [&](QVariantList &devices, const QString &busKey) {
      QVariantList connected;
      for (const QVariant &value : devices)
        if (energizedBuses.contains(value.toMap().value(busKey).toString()))
          connected.push_back(value);
      devices = connected;
    };
    filterDevices(loads, QStringLiteral("bus"));
    filterDevices(generators, QStringLiteral("bus"));
    filterDevices(shunts, QStringLiteral("bus"));
    QVariantList connectedBuses;
    for (const QVariant &value : buses)
      if (energizedBuses.contains(
              value.toMap().value(QStringLiteral("id")).toString()))
        connectedBuses.push_back(value);
    buses = connectedBuses;
    const qsizetype removedBuses = originalBusCount - buses.size();
    if (removedBuses > 0)
      appendLog(
          QStringLiteral("CIM import skipped %1 bus(es) outside the selected "
                         "reference-connected island.")
              .arg(removedBuses));
  }
  if (buses.size() < 2 || (lines.isEmpty() && transformers.isEmpty()) ||
      sourceBus.isEmpty()) {
    qsizetype topologicalNodeCount = 0;
    qsizetype terminalCount = 0;
    QStringList equipmentConnections;
    for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
      if (it->type == QStringLiteral("TopologicalNode"))
        ++topologicalNodeCount;
      if (it->type == QStringLiteral("Terminal"))
        ++terminalCount;
    }
    for (auto it = equipmentBuses.cbegin(); it != equipmentBuses.cend(); ++it)
      equipmentConnections.push_back(QStringLiteral("%1:%2")
                                         .arg(objects.value(it.key()).type)
                                         .arg(it.value().size()));
    reportError(
        QStringLiteral("CIM network is incomplete"),
        QStringLiteral(
            "Found %1 buses, %2 lines, %3 transformers, %4 loads, and %5 "
            "generators from %6 parsed objects (%7 topological nodes, %8 "
            "terminals, %9 linked equipment across %10 terminal-to-node "
            "links [%11]). A reference machine, two "
            "connected buses, and at least one line or transformer are "
            "required.")
            .arg(buses.size())
            .arg(lines.size())
            .arg(transformers.size())
            .arg(loadIndex)
            .arg(generatorIndex)
            .arg(objects.size())
            .arg(topologicalNodeCount)
            .arg(terminalCount)
            .arg(equipmentBuses.size())
            .arg(terminalBuses.size())
            .arg(equipmentConnections.join(QStringLiteral(", "))),
        QStringLiteral(
            "Check terminal to connectivity-node links, branch equipment, and "
            "the synchronous machine reference/slack designation."));
    return;
  }
  QVariantMap config{
      {QStringLiteral("buses"), buses},
      {QStringLiteral("lines"), lines},
      {QStringLiteral("transformers"), transformers},
      {QStringLiteral("loads"), loads},
      {QStringLiteral("generators"), generators},
      {QStringLiteral("shunts"), shunts},
      {QStringLiteral("sourceBus"), sourceBus},
      {QStringLiteral("slackMachineId"), sourceMachineId},
      {QStringLiteral("slackMachineMRID"), sourceMachineMrid},
      {QStringLiteral("sourceName"), sourceMachineName},
      {QStringLiteral("sourceOriginalName"), sourceMachineOriginalName},
      {QStringLiteral("sourceVoltageKv"), sourceVoltageKv},
      {QStringLiteral("frequencyHz"), systemFrequencyHz},
      {QStringLiteral("cgmesFullModelCount"), fullModelCount},
      {QStringLiteral("cgmesProfileUris"), declaredCgmesProfiles},
      {QStringLiteral("cgmesProfileReleases"), declaredCgmesReleases},
      {QStringLiteral("cgmesObservedCimSchemas"), observedCimSchemas},
      {QStringLiteral("cgmesCompatibilityWarnings"),
       cgmesCompatibilityWarnings},
      {QStringLiteral("cgmesProfileAssessment"),
       fullModelCount == 0 ? QStringLiteral("legacy-no-profile-metadata")
       : cgmesCompatibilityWarnings.isEmpty()
           ? QStringLiteral("declared-profiles-reviewed")
           : QStringLiteral("review-required")},
      {QStringLiteral("simulationTimeSeconds"), 0.02},
      {QStringLiteral("timeStepSeconds"), 50e-6},
      {QStringLiteral("plotBus"), sourceBus},
      {QStringLiteral("plotLine"),
       lines.isEmpty() ? QString{}
                       : lines.first().toMap().value(QStringLiteral("id"))}};
  m_configuration = config;
  setMode(QStringLiteral("PF"));
  setTemplateId(QStringLiteral("cim-import"));
  emit configurationChanged();
  appendLog(QStringLiteral("Imported %1 CIM profile file(s): %2 buses, %3 "
                           "lines, %4 transformers, %5 loads, %6 generator "
                           "units.")
                .arg(paths.size())
                .arg(buses.size())
                .arg(lines.size())
                .arg(transformers.size())
                .arg(loads.size())
                .arg(generators.size()));
  if (fullModelCount == 0) {
    appendLog(QStringLiteral(
        "CGMES compatibility: no FullModel profile metadata was declared; "
        "this legacy CIM import was checked from its available RDF/XML data."));
  } else {
    appendLog(
        QStringLiteral(
            "CGMES compatibility: declared profile release(s) %1; profiles: %2")
            .arg(declaredCgmesReleases.isEmpty()
                     ? QStringLiteral("unidentified")
                     : declaredCgmesReleases.join(QStringLiteral(", ")),
                 declaredCgmesProfiles.join(QStringLiteral(", "))));
    for (const QString &warning : cgmesCompatibilityWarnings)
      appendLog(
          QStringLiteral("CGMES profile review required: %1").arg(warning));
  }
}

void GuiController::setTheme(const QString &theme) {
  if (m_theme == theme)
    return;
  m_theme = theme;
  emit themeChanged();
}

void GuiController::setDpsimSourceRoot(const QString &path) {
  const QString canonical = QFileInfo(path).canonicalFilePath();
  if (canonical.isEmpty() || !isDpsimSourceRoot(canonical)) {
    reportError(QStringLiteral("Could not select DPsim source checkout"),
                QStringLiteral("The selected folder does not contain dpsim/examples/cxx/CMakeLists.txt."),
                QStringLiteral("Choose the root folder of a DPsim source checkout."));
    return;
  }
  if (m_dpsimSourceRoot == canonical)
    return;
  m_dpsimSourceRoot = canonical;
  QSettings().setValue(QStringLiteral("integration/dpsimSourceRoot"),
                       m_dpsimSourceRoot);
  loadIntegratedCppExamples();
  emit dpsimSourceRootChanged();
}

void GuiController::loadIntegratedCppExamples() {
  m_adapter.clearRegisteredCppExamples();
  const QDir importedDirectory(
      QDir(m_dpsimSourceRoot)
          .absoluteFilePath(QStringLiteral("dpsim/examples/cxx/Imported")));
  if (!importedDirectory.exists())
    return;
  for (const QString &fileName : importedDirectory.entryList(
           QStringList{QStringLiteral("*.cpp")}, QDir::Files, QDir::Name)) {
    const QVariantMap entry = importedCppRegistration(
        m_dpsimSourceRoot, importedDirectory.filePath(fileName));
    if (!entry.isEmpty())
      m_adapter.registerCppExample(entry);
  }
}

void GuiController::runSimulation() {
  if (m_running || m_previewing)
    return;
  // Remove the previous run from the result dock immediately. The new results
  // are published together when the current run completes, so old curves are
  // never mistaken for this run while it is computing.
  invalidateResults();
  QVariantMap configuration = m_configuration;
  configuration.insert(QStringLiteral("guiLoggingOptions"), m_loggingOptions);
  const QVariantMap validation =
      NetworkValidator::validate(m_mode, m_templateId, configuration);
  const QStringList validationErrors =
      validation.value(QStringLiteral("errors")).toStringList();
  const QStringList validationWarnings =
      validation.value(QStringLiteral("warnings")).toStringList();
  for (const QString &warning : validationWarnings)
    appendLog(QStringLiteral("Warning: %1").arg(warning));
  if ((m_mode == QStringLiteral("DP") || m_mode == QStringLiteral("EMT")) &&
      m_templateId == QStringLiteral("cim-import")) {
    const QStringList ssnMachineParameters{
        QStringLiteral("inertiaSeconds"),
        QStringLiteral("resistancePu"),
        QStringLiteral("xdTransientPu"),
        QStringLiteral("xqTransientPu"),
        QStringLiteral("xdPu"),
        QStringLiteral("xqPu"),
        QStringLiteral("td0TransientSeconds"),
        QStringLiteral("tq0TransientSeconds"),
        QStringLiteral("dampingPu")};
    QStringList affectedGenerators;
    QSet<QString> missingMachineParameters;
    for (const QVariant &value :
         configuration.value(QStringLiteral("generators")).toList()) {
      const QVariantMap generator = value.toMap();
      const QVariantMap parameters =
          generator.value(QStringLiteral("modelParameters")).toMap();
      QStringList missing;
      for (const QString &key : ssnMachineParameters)
        if (!parameters.contains(key) || !parameters.value(key).isValid()) {
          missing.push_back(key);
          missingMachineParameters.insert(key);
        }
      if (missing.isEmpty())
        continue;
      const QString label = generator
                                .value(QStringLiteral("displayName"),
                                       generator.value(QStringLiteral("name")))
                                .toString();
      affectedGenerators.push_back(
          label.isEmpty() ? generator.value(QStringLiteral("id")).toString()
                          : label);
    }
    if (!affectedGenerators.isEmpty()) {
      affectedGenerators.sort(Qt::CaseInsensitive);
      QStringList shownGenerators = affectedGenerators.mid(0, 5);
      if (affectedGenerators.size() > shownGenerators.size())
        shownGenerators.push_back(
            QStringLiteral("and %1 more")
                .arg(affectedGenerators.size() - shownGenerators.size()));
      QStringList missingFields = missingMachineParameters.values();
      missingFields.sort(Qt::CaseInsensitive);
      appendLog(
          QStringLiteral(
              "Warning: imported CGMES generator dynamics are incomplete. "
              "Missing SSN machine parameters (%1) affect %2. DP/EMT keeps "
              "using the runner's built-in SSN defaults; confirm these values "
              "against the machine data before interpreting transient results.")
              .arg(missingFields.join(QStringLiteral(", ")),
                   shownGenerators.join(QStringLiteral(", "))));
    }
  }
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
        const QStringList modelIds = modelIdentifiers(configuration);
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
  if (!validationErrors.isEmpty()) {
    m_status = QStringLiteral("Model needs correction before simulation");
    rememberNetworkLibraryValidation(m_projectPath, m_templateId, m_mode,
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
  if (m_templateId == QStringLiteral("emt3-canvas")) {
    if (m_mode == QStringLiteral("EMT")) {
      const QVariantMap translated =
          DpsimEmt3CaseGenerator::toInProcessEmtConfiguration(configuration);
      const QStringList errors =
          translated.value(QStringLiteral("errors")).toStringList();
      if (!errors.isEmpty()) {
        highlightComponentsForErrors(errors);
        m_status = QStringLiteral("Canvas case needs correction");
        rememberNetworkLibraryValidation(m_projectPath, m_templateId, m_mode,
                                         QStringLiteral("Failed"));
        emit statusChanged();
        reportError(
            QStringLiteral("The model needs a correction"),
            errors.join(QLatin1Char('\n')),
            QStringLiteral("Check the highlighted component connections and "
                           "parameters, then run again."));
        return;
      }
      configuration.insert(QStringLiteral("_inProcessEmtNetworkConfiguration"),
                           translated.value(QStringLiteral("configuration")));
    } else {
      const QVariantMap translated =
          DpsimEmt3CaseGenerator::toNetworkConfiguration(configuration);
      const QStringList errors =
          translated.value(QStringLiteral("errors")).toStringList();
      if (!errors.isEmpty()) {
        highlightComponentsForErrors(errors);
        reportError(
            QStringLiteral("This model needs PF/DP compatible blocks"),
            errors.join(QLatin1Char('\n')),
            QStringLiteral(
                "Use one slack source, supported PiLine/RX/half-decoupling "
                "branches and transformers, PV ideal synchronous generators, "
                "R/L passives, grounded capacitors and shunts, switches, P/Q "
                "loads, current sources, or supported P/Q inverter blocks. "
                "Bus-to-bus resistors are supported."));
        return;
      }
      configuration.insert(QStringLiteral("_canvasNetworkConfiguration"),
                           translated.value(QStringLiteral("configuration")));
    }
  }
  const bool benchmarkNetwork = m_templateId == QStringLiteral("ieee9-pf") ||
                                m_templateId == QStringLiteral("ieee39") ||
                                m_templateId == QStringLiteral("ieee118") ||
                                m_templateId == QStringLiteral("cim-import");
  const bool hasAddedComponents =
      !configuration.value(QStringLiteral("emt3Components")).toList().isEmpty();
  const bool hasScheduledEvents =
      !configuration.value(QStringLiteral("events")).toList().isEmpty();
  const bool useNetworkBackendForIeee9Dynamic =
      m_templateId == QStringLiteral("ieee9-pf") &&
      m_mode != QStringLiteral("PF");
  if (benchmarkNetwork && (hasAddedComponents || hasScheduledEvents ||
                           useNetworkBackendForIeee9Dynamic)) {
    QVariantMap networkInput = configuration;
    if (m_templateId == QStringLiteral("ieee9-pf")) {
      QVariantList buses =
          configuration.value(QStringLiteral("layoutBuses")).toList();
      const QVariantList base =
          configuration.value(QStringLiteral("baseComponents")).toList();
      QVariantMap nominalVoltages;
      QVariantList lines, transformers, loads, generators;
      QString sourceBus;
      double sourceVoltage = 0.0;
      for (const QVariant &value : base) {
        const QVariantMap component = value.toMap();
        const QString kind = component.value(QStringLiteral("kind")).toString();
        const QString id = component.value(QStringLiteral("id")).toString();
        if (kind == QStringLiteral("source")) {
          const QString bus = component.value(QStringLiteral("bus")).toString();
          const double voltage =
              component.value(QStringLiteral("voltageV")).toDouble();
          nominalVoltages.insert(bus, voltage);
          if (component.value(QStringLiteral("busType")).toString() ==
              QStringLiteral("Slack")) {
            sourceBus = bus;
            sourceVoltage = voltage;
          } else {
            const double activePowerW =
                component.value(QStringLiteral("activePowerKw")).toDouble() *
                1000.0;
            const double reactivePowerVar =
                component.value(QStringLiteral("reactivePowerKvar"))
                    .toDouble() *
                1000.0;
            const double ratedPowerVA = std::max(
                component.value(QStringLiteral("ratedPowerKVA")).toDouble() *
                    1000.0,
                std::hypot(activePowerW, reactivePowerVar) * 1.01);
            generators.push_back(QVariantMap{
                {QStringLiteral("id"), id},
                {QStringLiteral("bus"), bus},
                {QStringLiteral("ratedPowerVA"), ratedPowerVA},
                {QStringLiteral("activePowerW"), activePowerW},
                {QStringLiteral("reactivePowerVar"), reactivePowerVar},
                {QStringLiteral("voltageV"), voltage}});
          }
        } else if (kind == QStringLiteral("load")) {
          loads.push_back(QVariantMap{
              {QStringLiteral("id"), id},
              {QStringLiteral("bus"), component.value(QStringLiteral("bus"))},
              {QStringLiteral("activePowerKw"),
               component.value(QStringLiteral("activePowerMw")).toDouble() *
                   1000.0},
              {QStringLiteral("reactivePowerKvar"),
               component.value(QStringLiteral("reactivePowerMvar")).toDouble() *
                   1000.0}});
        } else if (kind == QStringLiteral("line")) {
          lines.push_back(QVariantMap{
              {QStringLiteral("id"), id},
              {QStringLiteral("from"), component.value(QStringLiteral("from"))},
              {QStringLiteral("to"), component.value(QStringLiteral("to"))},
              {QStringLiteral("resistanceOhm"),
               component.value(QStringLiteral("resistanceOhm"))},
              {QStringLiteral("inductanceH"),
               component.value(QStringLiteral("inductanceH"))},
              {QStringLiteral("capacitanceF"),
               component.value(QStringLiteral("capacitanceF"))}});
        } else if (kind == QStringLiteral("transformer")) {
          transformers.push_back(QVariantMap{
              {QStringLiteral("id"), id},
              {QStringLiteral("from"), component.value(QStringLiteral("from"))},
              {QStringLiteral("to"), component.value(QStringLiteral("to"))},
              {QStringLiteral("nominalVoltagePrimaryV"),
               component.value(QStringLiteral("nominalVoltagePrimaryV"))},
              {QStringLiteral("nominalVoltageSecondaryV"),
               component.value(QStringLiteral("nominalVoltageSecondaryV"))},
              {QStringLiteral("ratedPowerVA"), 100e6},
              {QStringLiteral("ratioAbs"),
               component.value(QStringLiteral("ratioAbs"))},
              {QStringLiteral("resistanceOhm"),
               component.value(QStringLiteral("resistanceOhm"))},
              {QStringLiteral("inductanceH"),
               component.value(QStringLiteral("inductanceH"))}});
          nominalVoltages.insert(
              component.value(QStringLiteral("from")).toString(),
              component.value(QStringLiteral("nominalVoltagePrimaryV")));
          nominalVoltages.insert(
              component.value(QStringLiteral("to")).toString(),
              component.value(QStringLiteral("nominalVoltageSecondaryV")));
        }
      }
      for (QVariant &value : buses) {
        QVariantMap bus = value.toMap();
        bus.insert(QStringLiteral("nominalVoltageV"),
                   nominalVoltages.value(
                       bus.value(QStringLiteral("id")).toString(), 230000.0));
        value = bus;
      }
      const QVariantList extraBuses =
          configuration.value(QStringLiteral("extraBuses")).toList();
      for (const QVariant &value : extraBuses) {
        QVariantMap bus = value.toMap();
        const QString id = bus.value(QStringLiteral("id")).toString();
        buses.push_back(QVariantMap{
            {QStringLiteral("id"), id},
            {QStringLiteral("name"), QStringLiteral("Bus %1").arg(id.mid(3))},
            {QStringLiteral("nominalVoltageV"),
             bus.value(QStringLiteral("baseVoltageKv"), 230.0).toDouble() *
                 1000.0},
            {QStringLiteral("x"), 0.5},
            {QStringLiteral("y"), 0.5}});
      }
      for (const QVariant &value :
           configuration.value(QStringLiteral("extraLines")).toList()) {
        QVariantMap line = value.toMap();
        line.insert(QStringLiteral("capacitanceF"),
                    line.value(QStringLiteral("capacitanceF"), 1e-6));
        lines.push_back(line);
      }
      for (const QVariant &value :
           configuration.value(QStringLiteral("extraTransformers")).toList())
        transformers.push_back(value);
      for (const QVariant &value :
           configuration.value(QStringLiteral("extraLoads")).toList()) {
        QVariantMap load = value.toMap();
        load.insert(
            QStringLiteral("activePowerKw"),
            load.value(QStringLiteral("activePowerMw"), 10.0).toDouble() *
                1000.0);
        load.insert(
            QStringLiteral("reactivePowerKvar"),
            load.value(QStringLiteral("reactivePowerMvar"), 5.0).toDouble() *
                1000.0);
        loads.push_back(load);
      }
      networkInput.insert(QStringLiteral("buses"), buses);
      networkInput.insert(QStringLiteral("lines"), lines);
      networkInput.insert(QStringLiteral("transformers"), transformers);
      networkInput.insert(QStringLiteral("loads"), loads);
      networkInput.insert(QStringLiteral("generators"), generators);
      networkInput.insert(QStringLiteral("sourceBus"), sourceBus);
      networkInput.insert(QStringLiteral("sourceVoltageKv"),
                          sourceVoltage / 1000.0);
      networkInput.insert(QStringLiteral("plotLine"),
                          QStringLiteral("baseLine54"));
      networkInput.insert(QStringLiteral("frequencyHz"), 60.0);
    }
    networkInput.insert(QStringLiteral("_mergeExistingNetwork"), true);
    const QVariantMap translated =
        DpsimEmt3CaseGenerator::toNetworkConfiguration(networkInput);
    const QStringList errors =
        translated.value(QStringLiteral("errors")).toStringList();
    if (!errors.isEmpty()) {
      highlightComponentsForErrors(errors);
      reportError(
          QStringLiteral("Benchmark components need correction"),
          errors.join(QLatin1Char('\n')),
          QStringLiteral("Connect each added component to compatible "
                         "buses and check its parameters, then run again."));
      return;
    }
    configuration.insert(QStringLiteral("_canvasNetworkConfiguration"),
                         translated.value(QStringLiteral("configuration")));
    appendLog(QStringLiteral(
                  "Included %1 added library component(s) in the benchmark run "
                  "using supported network equivalents.")
                  .arg(configuration.value(QStringLiteral("emt3Components"))
                           .toList()
                           .size()));
  }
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
  const QPointer<GuiController> guardedController(this);
  auto *watcher = new QFutureWatcher<QVariantMap>(this);
  connect(
      watcher, &QFutureWatcher<QVariantMap>::finished, this,
      [this, watcher, mode, templateId, caseRevision, runId, runSequence,
       configuration]() {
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
            rememberNetworkLibraryValidation(m_projectPath, m_templateId, mode,
                                             validationSucceeded
                                                 ? QStringLiteral("Validated")
                                                 : QStringLiteral("Failed"));
          } else {
            rememberNetworkLibraryValidation(m_projectPath, m_templateId, mode,
                                             QStringLiteral("Stopped"));
          }
          if (!stopped && !m_progressIndeterminate)
            setProgress(1.0);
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
          rememberNetworkLibraryValidation(m_projectPath, m_templateId, mode,
                                           QStringLiteral("Failed"));
          const QString cause = SimulationErrorDetails::format(error);
          appendLog(
              QStringLiteral("Run %1 failed: %2").arg(runSequence).arg(cause));
          const QStringList identifiers = modelIdentifiers(configuration);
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
          rememberNetworkLibraryValidation(m_projectPath, m_templateId, mode,
                                           QStringLiteral("Failed"));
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
                      modelIdentifiers(configuration)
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
      QtConcurrent::run([this, mode, templateId, configuration, stopRequested,
                         guardedController, runId]() {
        try {
          const SimulationAdapter::ProgressCallback progress =
              [guardedController, runId](double value) {
                if (!guardedController)
                  return;
                QMetaObject::invokeMethod(
                    guardedController.data(),
                    [guardedController, runId, value]() {
                      if (!guardedController ||
                          guardedController->m_activeRunId != runId)
                        return;
                      guardedController->setProgress(value);
                    },
                    Qt::QueuedConnection);
              };
          return m_adapter.run(mode, templateId, configuration, stopRequested,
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

void GuiController::appendLog(const QString &message) {
  const QString severity =
      message.startsWith(QStringLiteral("Warning:"), Qt::CaseInsensitive)
          ? QStringLiteral("warning")
      : message.startsWith(QStringLiteral("Error:"), Qt::CaseInsensitive)
          ? QStringLiteral("error")
          : QStringLiteral("activity");
  appendActivityLog(message, severity);
}

void GuiController::appendActivityLog(const QString &message,
                                      const QString &severity) {
  m_logs.prepend(message);
  m_logEntries.prepend(QVariantMap{{QStringLiteral("message"), message},
                                   {QStringLiteral("severity"), severity}});
  while (m_logs.size() > 100)
    m_logs.removeLast();
  while (m_logEntries.size() > 100)
    m_logEntries.removeLast();
  emit logsChanged();
}

void GuiController::reportError(const QString &title, const QString &details,
                                const QString &guidance) {
  if (m_writingRecoverySnapshot) {
    appendActivityLog(
        QStringLiteral("Recovery autosave failed: %1").arg(details),
        QStringLiteral("error"));
    return;
  }
  m_errorTitle = title;
  m_errorDetails = details;
  m_errorGuidance = guidance;
  appendActivityLog(QStringLiteral("%1: %2").arg(title, details),
                    QStringLiteral("error"));
  emit errorChanged();
  emit errorRaised();
}

void GuiController::clearError() {
  if (m_errorTitle.isEmpty() && m_errorDetails.isEmpty() &&
      m_errorGuidance.isEmpty())
    return;
  m_errorTitle.clear();
  m_errorDetails.clear();
  m_errorGuidance.clear();
  emit errorChanged();
}
