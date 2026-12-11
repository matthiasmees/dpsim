#include "GuiProjectStore.h"

#include "GuiProjectAttachments.h"
#include "GuiProjectDocument.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QSaveFile>

namespace GuiProjectStore {
namespace {

void setError(Error *error, const QString &title, const QString &message,
              const QString &guidance) {
  if (!error)
    return;
  error->title = title;
  error->message = message;
  error->guidance = guidance;
}

} // namespace

bool save(const QString &path, const QString &templateId, const QString &mode,
          const QVariantMap &configuration, const QVariantMap &workspace,
          const QString &symbolStyle, Error *error, bool includeRunResults) {
  QVariantMap portableWorkspace = workspace;
  if (!includeRunResults) {
    // Keep the editable workspace, but leave simulation history and its large
    // result files out of a model-only project copy.
    portableWorkspace.insert(QStringLiteral("plotRuns"), QVariantList{});
  } else {
    QString attachmentError;
    QString attachmentGuidance;
    if (!GuiProjectAttachments::prepareWorkspaceForSave(
            &portableWorkspace, &attachmentError, &attachmentGuidance)) {
      setError(error, QStringLiteral("Could not package project results"),
               attachmentError, attachmentGuidance);
      return false;
    }
  }

  const QJsonObject document = GuiProjectDocument::create(
      templateId, mode, QJsonObject::fromVariantMap(configuration),
      QJsonObject::fromVariantMap(portableWorkspace), symbolStyle);
  const QByteArray bytes =
      QJsonDocument(document).toJson(QJsonDocument::Indented);
  if (bytes.size() > MaximumFileBytes) {
    setError(error, QStringLiteral("Could not save model"),
             QStringLiteral("The `.sim` project exceeds the 512 MiB file "
                            "limit."),
             QStringLiteral("Reduce the retained run history or export the "
                            "results separately before saving."));
    return false;
  }

  QSaveFile output(path);
  if (!output.open(QIODevice::WriteOnly) ||
      output.write(bytes) != bytes.size() || !output.commit()) {
    setError(error, QStringLiteral("Could not save model"),
             output.errorString(),
             QStringLiteral("Choose a writable local folder and check that "
                            "the file is not locked."));
    return false;
  }
  return true;
}

bool load(const QString &path, const QStringList &availableTemplateIds,
          const QString &dataDirectory, const ArchiveSnapshot &archiveSnapshot,
          LoadedProject *project, Error *error) {
  QFile input(path);
  if (!input.open(QIODevice::ReadOnly)) {
    setError(error, QStringLiteral("Could not open model"), input.errorString(),
             QStringLiteral("Choose a readable DPsim .dpsim.json file."));
    return false;
  }
  if (input.size() > MaximumFileBytes) {
    setError(error, QStringLiteral("Could not open model"),
             QStringLiteral("The `.sim` project exceeds the 512 MiB file "
                            "limit."),
             QStringLiteral("Choose a supported DPsim project file no larger "
                            "than 512 MiB."));
    return false;
  }
  // Enforce the limit on the actual read as well as the initial file size:
  // another process may replace or extend the project after size() returns.
  const QByteArray projectBytes = input.read(MaximumFileBytes + 1);
  if (projectBytes.size() > MaximumFileBytes) {
    setError(error, QStringLiteral("Could not open model"),
             QStringLiteral("The `.sim` project exceeds the 512 MiB file "
                            "limit."),
             QStringLiteral("Choose a supported DPsim project file no larger "
                            "than 512 MiB."));
    return false;
  }
  if (input.error() != QFileDevice::NoError) {
    setError(error, QStringLiteral("Could not open model"), input.errorString(),
             QStringLiteral("Check that the project file remains readable "
                            "while it is being opened."));
    return false;
  }
  QJsonParseError parseError{};
  const QJsonDocument document =
      QJsonDocument::fromJson(projectBytes, &parseError);
  if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
    setError(error, QStringLiteral("Invalid model file"),
             parseError.errorString(),
             QStringLiteral("Check that the file is valid JSON and was saved "
                            "by a compatible DPsim GUI version."));
    return false;
  }

  QJsonObject root = document.object();
  if (root.contains(QStringLiteral("formatId")) &&
      (!root.value(QStringLiteral("formatId")).isString() ||
       root.value(QStringLiteral("formatId")).toString() !=
           GuiProjectDocument::formatId())) {
    setError(error, QStringLiteral("Unsupported model format"),
             QStringLiteral("This file identifies itself as an unsupported "
                            "project format."),
             QStringLiteral("Open a DPsim GUI project or a legacy DPsim case "
                            "file."));
    return false;
  }
  LoadedProject loaded;
  loaded.upgradedFrom = GuiProjectDocument::upgradeSchema(&root);
  loaded.templateId = root.value(QStringLiteral("templateId")).toString();
  loaded.mode = root.value(QStringLiteral("mode")).toString();
  loaded.configuration = root.value(QStringLiteral("configuration")).toObject();
  const QJsonObject appearance =
      root.value(QStringLiteral("appearance")).toObject();
  loaded.workspace =
      root.value(QStringLiteral("workspace")).toObject().toVariantMap();
  loaded.hasRunResults =
      !loaded.workspace.value(QStringLiteral("plotRuns")).toList().isEmpty();
  if (root.value(QStringLiteral("formatId")).toString() !=
          GuiProjectDocument::formatId() ||
      root.value(QStringLiteral("schemaVersion")).toInt() !=
          GuiProjectDocument::CurrentSchemaVersion ||
      loaded.configuration.isEmpty() ||
      (root.contains(QStringLiteral("workspace")) &&
       !root.value(QStringLiteral("workspace")).isObject()) ||
      (root.contains(QStringLiteral("appearance")) &&
       !root.value(QStringLiteral("appearance")).isObject()) ||
      (loaded.mode != QStringLiteral("PF") &&
       loaded.mode != QStringLiteral("SP") &&
       loaded.mode != QStringLiteral("DP") &&
       loaded.mode != QStringLiteral("EMT") &&
       loaded.mode != QStringLiteral("EMT-DC") &&
       loaded.mode != QStringLiteral("DP-DC"))) {
    setError(error, QStringLiteral("Unsupported model file"),
             QStringLiteral("The file is missing required model data or uses "
                            "an unsupported format, schema, or simulation "
                            "mode."),
             QStringLiteral(
                 "Open a supported DPsim .sim or legacy "
                 ".dpsim.json model using PF, SP, DP, DP-DC, EMT, or EMT-DC "
                 "mode."));
    return false;
  }
  if (!availableTemplateIds.contains(loaded.templateId)) {
    setError(error, QStringLiteral("Unsupported model template"),
             QStringLiteral("This model refers to a template that is not "
                            "available in this build."),
             QStringLiteral("Select a supported template or rebuild with the "
                            "required DPsim example."));
    return false;
  }
  const QString structureError = GuiProjectDocument::validateCollections(
      loaded.configuration, root.value(QStringLiteral("workspace")).toObject(),
      appearance);
  if (!structureError.isEmpty()) {
    setError(error, QStringLiteral("Invalid model contents"), structureError,
             QStringLiteral("Correct the named field or reopen a valid DPsim "
                            "project file. The current model was left "
                            "unchanged."));
    return false;
  }
  loaded.symbolStyle =
      appearance.value(QStringLiteral("canvasSymbolStyle")).toString();

  QString embeddedResultsError;
  if (!GuiProjectAttachments::restoreWorkspace(&loaded.workspace, dataDirectory,
                                               archiveSnapshot,
                                               &embeddedResultsError)) {
    setError(error, QStringLiteral("Could not restore project results"),
             embeddedResultsError,
             QStringLiteral("The current model was left unchanged. Check "
                            "that the `.sim` file is intact."));
    return false;
  }
  if (project)
    *project = loaded;
  return true;
}

} // namespace GuiProjectStore
