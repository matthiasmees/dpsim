#include "ProjectPersistenceVerifier.h"

#include "GuiController.h"

#include <QEventLoop>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QTemporaryDir>
#include <QTimer>
#include <QUrl>
#include <QUuid>
#include <QVariant>

#include <cstdlib>
#include <iostream>
#include <stdexcept>

namespace {
bool saveCaseAsyncAndWait(GuiController &controller, const QUrl &projectUrl) {
  controller.discardRecoverySnapshot();
  QEventLoop loop;
  bool finished = false;
  bool succeeded = false;
  QObject::connect(&controller, &GuiController::projectSaveFinished, &loop,
                   [&loop, &finished, &succeeded](bool success) {
                     finished = true;
                     succeeded = success;
                     loop.quit();
                   });
  if (!controller.saveCaseAsync(projectUrl))
    return false;
  const bool recoverySaveStartedDuringProjectSave =
      controller.autosaveRecoverySnapshot();
  if (!finished)
    loop.exec();
  return finished && succeeded && !recoverySaveStartedDuringProjectSave;
}

bool loadCaseAsyncAndWait(GuiController &controller, const QUrl &projectUrl) {
  QEventLoop loop;
  bool finished = false;
  bool succeeded = false;
  QObject::connect(&controller, &GuiController::projectLoadFinished, &loop,
                   [&loop, &finished, &succeeded](bool success) {
                     finished = true;
                     succeeded = success;
                     loop.quit();
                   });
  if (!controller.loadCaseAsync(projectUrl))
    return false;
  if (!finished)
    loop.exec();
  return finished && succeeded;
}
} // namespace

int verifyProjectPersistence() {
  try {
    QTemporaryDir temporary;
    if (!temporary.isValid())
      throw std::runtime_error("Could not create a project test folder.");
    GuiController controller;
    controller.setTemplateId(QStringLiteral("slack-piline-load"));
    controller.setMode(QStringLiteral("EMT"));
    controller.setComponentValue(QStringLiteral("load"),
                                 QStringLiteral("load1"),
                                 QStringLiteral("activePowerKw"), 432.1);
    const int eventIndex =
        controller.addCanvasEvent(QStringLiteral("load-step"));
    if (eventIndex < 0)
      throw std::runtime_error("Could not create the project event fixture.");
    controller.updateCanvasEvent(eventIndex, QStringLiteral("timeSeconds"),
                                 0.025);
    controller.moveBus(QStringLiteral("bus1"), 0.31, 0.42);
    const QString archivedRunId =
        QStringLiteral("project-fixture-%1")
            .arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
    const QString rawFixturePath =
        temporary.filePath(QStringLiteral("full-run.csv"));
    QFile rawFixture(rawFixturePath);
    const QByteArray rawFixtureBytes("time,voltage\n0,1\n0.1,0.99\n");
    if (!rawFixture.open(QIODevice::WriteOnly) ||
        rawFixture.write(rawFixtureBytes) != rawFixtureBytes.size() ||
        !rawFixture.flush())
      throw std::runtime_error(
          "Could not create the full-resolution result fixture.");
    rawFixture.close();
    const QVariantMap expectedRunResult{
        {QStringLiteral("runId"), archivedRunId},
        {QStringLiteral("runSequence"), 7},
        {QStringLiteral("sampleCount"), 2},
        {QStringLiteral("plotSeries"),
         QVariantList{QVariantMap{
             {QStringLiteral("name"), QStringLiteral("Bus voltage")},
             {QStringLiteral("unit"), QStringLiteral("pu")},
             {QStringLiteral("times"), QVariantList{0.0, 0.1}},
             {QStringLiteral("values"), QVariantList{1.0, 0.99}}}}},
        {QStringLiteral("rawDataSources"),
         QVariantList{QVariantMap{{QStringLiteral("path"), rawFixturePath},
                                  {QStringLiteral("sampleCount"), 2}},
                      QVariantMap{{QStringLiteral("path"),
                                   temporary.filePath(
                                       QStringLiteral("already-missing.csv"))},
                                  {QStringLiteral("sampleCount"), 2}}}}};
    const QString resultReference =
        controller.archivePlotRunSnapshot(archivedRunId, expectedRunResult);
    if (resultReference.isEmpty())
      throw std::runtime_error("Could not archive the plot result fixture.");
    const QVariantMap expectedWorkspace{
        {QStringLiteral("rows"), 3},
        {QStringLiteral("columns"), 2},
        {QStringLiteral("syncX"), true},
        {QStringLiteral("parameterTableExpanded"), true},
        {QStringLiteral("parameterTableTabIndex"), 4},
        {QStringLiteral("plotRuns"),
         QVariantList{QVariantMap{
             {QStringLiteral("runId"), archivedRunId},
             {QStringLiteral("sequence"), 7},
             {QStringLiteral("mode"), QStringLiteral("EMT")},
             {QStringLiteral("templateId"),
              QStringLiteral("slack-piline-load")},
             {QStringLiteral("resultReference"), resultReference}}}},
        {QStringLiteral("tiles"),
         QVariantList{QVariantMap{
             {QStringLiteral("signal"), 2},
             {QStringLiteral("plotColor"), QStringLiteral("Purple")}}}}};
    controller.setWorkspaceState(expectedWorkspace);
    controller.setSymbolStyle(QStringLiteral("IEEE"));
    const QVariantMap expectedConfiguration = controller.configuration();
    const QUrl projectUrl = QUrl::fromLocalFile(
        temporary.filePath(QStringLiteral("roundtrip.sim")));
    if (!saveCaseAsyncAndWait(controller, projectUrl) || controller.modified())
      throw std::runtime_error(
          "Asynchronous save did not write the project or clear its dirty "
          "state.");
    QFile portableProject(projectUrl.toLocalFile());
    if (!portableProject.open(QIODevice::ReadOnly))
      throw std::runtime_error("Could not inspect the portable .sim data.");
    QJsonParseError portableProjectError{};
    const QJsonDocument portableProjectDocument = QJsonDocument::fromJson(
        portableProject.readAll(), &portableProjectError);
    const QJsonObject portableRun = portableProjectDocument.object()
                                        .value(QStringLiteral("workspace"))
                                        .toObject()
                                        .value(QStringLiteral("plotRuns"))
                                        .toArray()
                                        .first()
                                        .toObject();
    const QByteArray portableProjectBytes =
        portableProjectDocument.toJson(QJsonDocument::Compact);
    if (portableProjectError.error != QJsonParseError::NoError ||
        !portableRun.value(QStringLiteral("embeddedSnapshotZ")).isString() ||
        portableRun.value(QStringLiteral("embeddedRawFiles"))
                .toArray()
                .size() != 1 ||
        portableRun.contains(QStringLiteral("resultReference")) ||
        portableProjectBytes.contains(rawFixturePath.toUtf8()) ||
        portableProjectBytes.contains(QByteArrayLiteral("already-missing.csv")))
      throw std::runtime_error(
          "The .sim file did not bundle plot samples and full-resolution "
          "result data without an external archive path.");
    if (!QFile::remove(resultReference) || !QFile::remove(rawFixturePath))
      throw std::runtime_error(
          "Could not remove external result files before the portable "
          "project restore check.");
    controller.setComponentValue(QStringLiteral("load"),
                                 QStringLiteral("load1"),
                                 QStringLiteral("activePowerKw"), 100.0);
    controller.setSymbolStyle(QStringLiteral("Rectangle"));
    if (!controller.modified() || !controller.loadCase(projectUrl) ||
        controller.modified())
      throw std::runtime_error(
          "Editing or loading did not update the project dirty state.");
    const QVariantMap restoredConfiguration = controller.configuration();
    const QVariantMap restoredWorkspace = controller.workspaceState();
    const QVariantList events =
        restoredConfiguration.value(QStringLiteral("events")).toList();
    QVariantMap asynchronouslyLoadedSnapshot;
    QString asynchronousSnapshotNotice;
    bool asynchronousSnapshotReceived = false;
    QString restoredRawFixturePath;
    QEventLoop snapshotLoadLoop;
    QTimer snapshotLoadTimeout;
    snapshotLoadTimeout.setSingleShot(true);
    QObject::connect(
        &controller, &GuiController::plotRunSnapshotLoaded, &snapshotLoadLoop,
        [&snapshotLoadLoop, &archivedRunId, &asynchronouslyLoadedSnapshot,
         &asynchronousSnapshotNotice, &asynchronousSnapshotReceived,
         &restoredRawFixturePath](const QString &runId,
                                  const QVariantMap &result,
                                  const QString &notice) {
          if (runId != archivedRunId)
            return;
          asynchronouslyLoadedSnapshot = result;
          asynchronousSnapshotNotice = notice;
          const QVariantList rawSources =
              result.value(QStringLiteral("rawDataSources")).toList();
          if (!rawSources.isEmpty())
            restoredRawFixturePath = rawSources.first()
                                         .toMap()
                                         .value(QStringLiteral("path"))
                                         .toString();
          asynchronousSnapshotReceived = true;
          snapshotLoadLoop.quit();
        });
    QObject::connect(&snapshotLoadTimeout, &QTimer::timeout, &snapshotLoadLoop,
                     &QEventLoop::quit);
    const QString restoredResultReference =
        restoredWorkspace.value(QStringLiteral("plotRuns"))
            .toList()
            .first()
            .toMap()
            .value(QStringLiteral("resultReference"))
            .toString();
    controller.loadPlotRunSnapshotAsync(archivedRunId, restoredResultReference);
    snapshotLoadTimeout.start(5000);
    snapshotLoadLoop.exec();
    QFile restoredRawFixture(restoredRawFixturePath);
    if (!asynchronousSnapshotReceived ||
        asynchronouslyLoadedSnapshot.value(QStringLiteral("plotSeries")) !=
            expectedRunResult.value(QStringLiteral("plotSeries")) ||
        !asynchronousSnapshotNotice.contains(
            QStringLiteral("unavailable when this project was saved")) ||
        !restoredRawFixture.open(QIODevice::ReadOnly) ||
        restoredRawFixture.readAll() != rawFixtureBytes)
      throw std::runtime_error(
          "The project did not restore its plot samples and full-resolution "
          "result data after the external files were removed.");
    if (controller.projectPath() != projectUrl.toLocalFile() ||
        controller.templateId() != QStringLiteral("slack-piline-load") ||
        controller.mode() != QStringLiteral("EMT") ||
        controller.symbolStyle() != QStringLiteral("IEC") ||
        restoredConfiguration != expectedConfiguration ||
        restoredWorkspace != expectedWorkspace || events.size() != 1 ||
        controller.loadPlotRunSnapshot(restoredResultReference)
                .value(QStringLiteral("plotSeries")) !=
            expectedRunResult.value(QStringLiteral("plotSeries")) ||
        events.first()
                .toMap()
                .value(QStringLiteral("timeSeconds"))
                .toDouble() != 0.025)
      throw std::runtime_error(
          "Project round-trip changed the network, layout, parameters, or "
          "scheduled event.");
    GuiController asynchronouslyLoadedController;
    if (!loadCaseAsyncAndWait(asynchronouslyLoadedController, projectUrl) ||
        asynchronouslyLoadedController.projectPath() !=
            projectUrl.toLocalFile() ||
        asynchronouslyLoadedController.configuration() !=
            expectedConfiguration ||
        asynchronouslyLoadedController.workspaceState() != expectedWorkspace)
      throw std::runtime_error(
          "Asynchronous project load did not restore the saved document.");
    const QStringList activityLogs = controller.logs();
    if (std::any_of(activityLogs.cbegin(), activityLogs.cend(),
                    [](const QString &message) {
                      return message.contains(
                          QStringLiteral("Full-resolution CSV data is "
                                         "unavailable"));
                    }))
      throw std::runtime_error(
          "Restoring bundled plot data reported a missing full-resolution "
          "CSV source.");
    QFile savedProject(projectUrl.toLocalFile());
    if (!savedProject.open(QIODevice::ReadOnly))
      throw std::runtime_error("Could not inspect the saved project schema.");
    QJsonParseError savedProjectError{};
    const QJsonDocument savedProjectDocument =
        QJsonDocument::fromJson(savedProject.readAll(), &savedProjectError);
    if (savedProjectError.error != QJsonParseError::NoError ||
        savedProjectDocument.object()
                .value(QStringLiteral("schemaVersion"))
                .toInt() != 4 ||
        savedProjectDocument.object()
                .value(QStringLiteral("formatId"))
                .toString() != QStringLiteral("org.dpsim.gui.project") ||
        savedProjectDocument.object()
                .value(QStringLiteral("appearance"))
                .toObject()
                .value(QStringLiteral("canvasSymbolStyle"))
                .toString() != QStringLiteral("IEC"))
      throw std::runtime_error(
          "Saving did not write the version 4 .sim project schema.");
    QJsonObject legacyProject = savedProjectDocument.object();
    legacyProject.insert(QStringLiteral("schemaVersion"), 1);
    legacyProject.remove(QStringLiteral("formatId"));
    legacyProject.remove(QStringLiteral("appearance"));
    const QUrl legacyUrl = QUrl::fromLocalFile(
        temporary.filePath(QStringLiteral("legacy-v1.dpsim.json")));
    QFile legacyFile(legacyUrl.toLocalFile());
    const QByteArray legacyBytes = QJsonDocument(legacyProject).toJson();
    if (!legacyFile.open(QIODevice::WriteOnly) ||
        legacyFile.write(legacyBytes) != legacyBytes.size() ||
        !legacyFile.flush())
      throw std::runtime_error("Could not create a version 1 project file.");
    legacyFile.close();
    controller.setSymbolStyle(QStringLiteral("Rectangle"));
    if (!controller.loadCase(legacyUrl) ||
        controller.symbolStyle() != QStringLiteral("Rectangle") ||
        controller.configuration() != expectedConfiguration ||
        controller.modified())
      throw std::runtime_error(
          "Version 1 project migration did not preserve the model or the "
          "current appearance preference.");
    QJsonObject version2Project = savedProjectDocument.object();
    version2Project.insert(QStringLiteral("schemaVersion"), 2);
    version2Project.remove(QStringLiteral("formatId"));
    const QUrl version2Url = QUrl::fromLocalFile(
        temporary.filePath(QStringLiteral("legacy-v2.dpsim.json")));
    QFile version2File(version2Url.toLocalFile());
    const QByteArray version2Bytes = QJsonDocument(version2Project).toJson();
    if (!version2File.open(QIODevice::WriteOnly) ||
        version2File.write(version2Bytes) != version2Bytes.size() ||
        !version2File.flush())
      throw std::runtime_error("Could not create a version 2 project file.");
    version2File.close();
    if (!controller.loadCase(version2Url) ||
        controller.symbolStyle() != QStringLiteral("IEC") ||
        controller.configuration() != expectedConfiguration ||
        controller.modified())
      throw std::runtime_error(
          "Version 2 project migration did not preserve its appearance or "
          "network configuration.");
    QJsonObject version3Project = savedProjectDocument.object();
    version3Project.insert(QStringLiteral("schemaVersion"), 3);
    QJsonObject version3Workspace =
        version3Project.value(QStringLiteral("workspace")).toObject();
    QJsonArray version3Runs =
        version3Workspace.value(QStringLiteral("plotRuns")).toArray();
    if (version3Runs.isEmpty())
      throw std::runtime_error("The project fixture has no plot run.");
    QJsonObject version3Run = version3Runs.first().toObject();
    version3Run.remove(QStringLiteral("embeddedSnapshotZ"));
    version3Run.remove(QStringLiteral("embeddedRawFiles"));
    version3Run.insert(QStringLiteral("resultReference"),
                       QStringLiteral("legacy-v3-result.json"));
    version3Runs.replace(0, version3Run);
    version3Workspace.insert(QStringLiteral("plotRuns"), version3Runs);
    version3Project.insert(QStringLiteral("workspace"), version3Workspace);
    const QUrl version3Url = QUrl::fromLocalFile(
        temporary.filePath(QStringLiteral("legacy-v3.sim")));
    QFile version3File(version3Url.toLocalFile());
    const QByteArray version3Bytes = QJsonDocument(version3Project).toJson();
    if (!version3File.open(QIODevice::WriteOnly) ||
        version3File.write(version3Bytes) != version3Bytes.size() ||
        !version3File.flush())
      throw std::runtime_error("Could not create a version 3 project file.");
    version3File.close();
    if (!controller.loadCase(version3Url) ||
        controller.symbolStyle() != QStringLiteral("IEC") ||
        controller.configuration() != expectedConfiguration ||
        controller.workspaceState()
                .value(QStringLiteral("plotRuns"))
                .toList()
                .first()
                .toMap()
                .value(QStringLiteral("resultReference")) !=
            QStringLiteral("legacy-v3-result.json") ||
        controller.modified())
      throw std::runtime_error(
          "Version 3 project migration did not preserve the model or its "
          "legacy plot reference.");
    QJsonObject unsupportedFormatProject = savedProjectDocument.object();
    unsupportedFormatProject.insert(QStringLiteral("formatId"),
                                    QStringLiteral("org.example.other"));
    const QUrl unsupportedFormatUrl = QUrl::fromLocalFile(
        temporary.filePath(QStringLiteral("unsupported-format.sim")));
    QFile unsupportedFormatFile(unsupportedFormatUrl.toLocalFile());
    const QByteArray unsupportedFormatBytes =
        QJsonDocument(unsupportedFormatProject).toJson();
    if (!unsupportedFormatFile.open(QIODevice::WriteOnly) ||
        unsupportedFormatFile.write(unsupportedFormatBytes) !=
            unsupportedFormatBytes.size() ||
        !unsupportedFormatFile.flush())
      throw std::runtime_error(
          "Could not create an unsupported project format file.");
    unsupportedFormatFile.close();
    const QVariantMap beforeUnsupportedFormat = controller.configuration();
    const QString pathBeforeUnsupportedFormat = controller.projectPath();
    if (controller.loadCase(unsupportedFormatUrl) ||
        controller.configuration() != beforeUnsupportedFormat ||
        controller.projectPath() != pathBeforeUnsupportedFormat ||
        !controller.errorTitle().contains(QStringLiteral("format"),
                                          Qt::CaseInsensitive))
      throw std::runtime_error(
          "A project with an unknown format ID was accepted or replaced "
          "the current model.");
    QJsonObject malformedConfiguration =
        savedProjectDocument.object()
            .value(QStringLiteral("configuration"))
            .toObject();
    malformedConfiguration.insert(QStringLiteral("emt3Components"),
                                  QStringLiteral("not-an-array"));
    QJsonObject malformedProject = savedProjectDocument.object();
    malformedProject.insert(QStringLiteral("configuration"),
                            malformedConfiguration);
    const QUrl malformedUrl = QUrl::fromLocalFile(
        temporary.filePath(QStringLiteral("malformed.dpsim.json")));
    QFile malformedFile(malformedUrl.toLocalFile());
    const QByteArray malformedBytes = QJsonDocument(malformedProject).toJson();
    if (!malformedFile.open(QIODevice::WriteOnly) ||
        malformedFile.write(malformedBytes) != malformedBytes.size() ||
        !malformedFile.flush())
      throw std::runtime_error("Could not create a malformed project file.");
    malformedFile.close();
    const QVariantMap beforeInvalidLoad = controller.configuration();
    const QString pathBeforeInvalidLoad = controller.projectPath();
    if (controller.loadCase(malformedUrl) ||
        controller.configuration() != beforeInvalidLoad ||
        controller.projectPath() != pathBeforeInvalidLoad ||
        !controller.errorDetails().contains(
            QStringLiteral("configuration.emt3Components")))
      throw std::runtime_error(
          "A project with malformed component data was accepted or "
          "partially replaced the open project.");
    QJsonObject duplicateConfiguration =
        savedProjectDocument.object()
            .value(QStringLiteral("configuration"))
            .toObject();
    QJsonArray duplicateBuses =
        duplicateConfiguration.value(QStringLiteral("buses")).toArray();
    if (duplicateBuses.size() < 2)
      throw std::runtime_error(
          "The project fixture needs two buses for duplicate-ID validation.");
    QJsonObject duplicateSecondBus = duplicateBuses.at(1).toObject();
    duplicateSecondBus.insert(
        QStringLiteral("id"),
        duplicateBuses.first().toObject().value(QStringLiteral("id")));
    duplicateBuses.replace(1, duplicateSecondBus);
    duplicateConfiguration.insert(QStringLiteral("buses"), duplicateBuses);
    QJsonObject duplicateProject = savedProjectDocument.object();
    duplicateProject.insert(QStringLiteral("configuration"),
                            duplicateConfiguration);
    const QUrl duplicateUrl = QUrl::fromLocalFile(
        temporary.filePath(QStringLiteral("duplicate-ids.dpsim.json")));
    QFile duplicateFile(duplicateUrl.toLocalFile());
    const QByteArray duplicateBytes = QJsonDocument(duplicateProject).toJson();
    if (!duplicateFile.open(QIODevice::WriteOnly) ||
        duplicateFile.write(duplicateBytes) != duplicateBytes.size() ||
        !duplicateFile.flush())
      throw std::runtime_error("Could not create a duplicate-ID project.");
    duplicateFile.close();
    if (controller.loadCase(duplicateUrl) ||
        controller.configuration() != beforeInvalidLoad ||
        controller.projectPath() != pathBeforeInvalidLoad ||
        !controller.errorDetails().contains(QStringLiteral("duplicate id")))
      throw std::runtime_error(
          "A project with duplicate bus IDs was accepted or replaced the "
          "current model.");
    const auto verifyRotationRoundTrip =
        [&temporary](const QString &templateId, const QString &componentId,
                     const QString &projectName) {
          GuiController source;
          if (templateId == QStringLiteral("emt3-canvas"))
            source.createStarterModel();
          else
            source.setTemplateId(templateId);
          const QVariantMap before = source.configuration();
          source.rotateComponent(componentId);
          const QVariantMap expected = source.configuration();
          if (expected == before)
            return false;
          const QUrl rotationProject = QUrl::fromLocalFile(
              temporary.filePath(projectName + QStringLiteral(".sim")));
          if (!source.saveCase(rotationProject))
            return false;
          GuiController restored;
          return restored.loadCase(rotationProject) &&
                 restored.templateId() == templateId &&
                 restored.configuration() == expected;
        };
    GuiController blankCanvasRotationSource;
    blankCanvasRotationSource.createStarterModel();
    const QString blankCanvasComponentId =
        blankCanvasRotationSource.configuration()
            .value(QStringLiteral("emt3Components"))
            .toList()
            .first()
            .toMap()
            .value(QStringLiteral("id"))
            .toString();
    const bool blankCanvasRotationRoundTrip = verifyRotationRoundTrip(
        QStringLiteral("emt3-canvas"), blankCanvasComponentId,
        QStringLiteral("rotated-blank-canvas"));
    const auto firstBuiltInComponentId = [](const QVariantMap &configuration,
                                            const QString &templateId) {
      const QStringList keys =
          templateId == QStringLiteral("ieee9-pf")
              ? QStringList{QStringLiteral("extraLines"),
                            QStringLiteral("extraTransformers"),
                            QStringLiteral("extraLoads"),
                            QStringLiteral("baseComponents")}
              : QStringList{
                    QStringLiteral("lines"), QStringLiteral("transformers"),
                    QStringLiteral("loads"), QStringLiteral("generators")};
      for (const QString &key : keys) {
        const QVariantList components = configuration.value(key).toList();
        if (!components.isEmpty())
          return components.first()
              .toMap()
              .value(QStringLiteral("id"))
              .toString();
      }
      return QString{};
    };
    const QStringList builtInTemplates{
        QStringLiteral("ieee9-pf"), QStringLiteral("slack-piline-load"),
        QStringLiteral("ieee39"), QStringLiteral("ieee118")};
    QStringList rotatedBuiltInTemplates;
    for (const QString &templateId : builtInTemplates) {
      GuiController builtInRotationSource;
      builtInRotationSource.setTemplateId(templateId);
      const QString componentId = firstBuiltInComponentId(
          builtInRotationSource.configuration(), templateId);
      if (!componentId.isEmpty() &&
          verifyRotationRoundTrip(templateId, componentId,
                                  QStringLiteral("rotated-") + templateId))
        rotatedBuiltInTemplates.push_back(templateId);
    }
    if (!blankCanvasRotationRoundTrip ||
        rotatedBuiltInTemplates != builtInTemplates)
      throw std::runtime_error(
          "Rotation did not change and preserve component orientation across "
          "Blank Canvas and every built-in case through project save/load.");
    QFile::remove(restoredResultReference);
    QFile::remove(restoredRawFixturePath);
    std::cout << "Version 4 .sim save/load and version 1/2/3 migrations "
                 "preserved network parameters, layout, events, workspace, "
                 "symbol style, mode, plot samples, full-resolution data, "
                 "and clean/dirty state after external files were removed; "
                 "Blank Canvas and built-in rotations for IEEE9, the editable "
                 "two-bus case, IEEE39 and IEEE118 survived project save/load; "
                 "unknown format IDs and malformed project data were "
                 "rejected without replacing the current model\n";
    return EXIT_SUCCESS;
  } catch (const std::exception &error) {
    std::cerr << "Project persistence verification failed: " << error.what()
              << '\n';
    return EXIT_FAILURE;
  }
}
