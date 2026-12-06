#include "GuiProjectDocument.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonValue>
#include <QSet>
#include <QStringList>

namespace GuiProjectDocument {

QString formatId() { return QStringLiteral("org.dpsim.gui.project"); }

QJsonObject create(const QString &templateId, const QString &mode,
                   const QJsonObject &configuration,
                   const QJsonObject &workspace, const QString &symbolStyle) {
  return {{QStringLiteral("formatId"), formatId()},
          {QStringLiteral("schemaVersion"), CurrentSchemaVersion},
          {QStringLiteral("templateId"), templateId},
          {QStringLiteral("mode"), mode},
          {QStringLiteral("configuration"), configuration},
          {QStringLiteral("workspace"), workspace},
          {QStringLiteral("appearance"),
           QJsonObject{{QStringLiteral("canvasSymbolStyle"), symbolStyle}}}};
}

QByteArray fingerprint(const QString &templateId, const QString &mode,
                       QJsonObject configuration, const QJsonObject &workspace,
                       const QString &symbolStyle) {
  // Runtime topology snapshots and prebuilt backend payloads are caches rather
  // than edits to the user's model. C++ topology layout is an explicit user
  // edit, though, so keep its snapshot in the fingerprint after a canvas
  // layout operation marks it persistent.
  const bool cppLayoutEdited =
      templateId.startsWith(QStringLiteral("cpp-")) &&
      configuration.value(QStringLiteral("_cppLayoutEdited")).toBool();
  configuration.remove(QStringLiteral("_cppLayoutEdited"));
  if (!cppLayoutEdited)
    configuration.remove(QStringLiteral("genericTopology"));
  configuration.remove(QStringLiteral("_generatedCppSource"));
  configuration.remove(QStringLiteral("_canvasNetworkConfiguration"));
  configuration.remove(QStringLiteral("_guiTopologyLayout"));
  return QJsonDocument(
             create(templateId, mode, configuration, workspace, symbolStyle))
      .toJson(QJsonDocument::Compact);
}

int upgradeSchema(QJsonObject *document) {
  if (!document)
    return 0;
  const int storedSchemaVersion =
      document->value(QStringLiteral("schemaVersion")).toInt(-1);
  if (storedSchemaVersion < FirstSchemaVersion ||
      storedSchemaVersion >= CurrentSchemaVersion)
    return 0;

  // Version 1 predates per-project canvas appearance, version 2 predates the
  // explicit project format ID, and version 3 stores plot runs as
  // machine-local references instead of portable result attachments.
  if (storedSchemaVersion == FirstSchemaVersion &&
      !document->contains(QStringLiteral("appearance")))
    document->insert(QStringLiteral("appearance"), QJsonObject{});
  document->insert(QStringLiteral("schemaVersion"), CurrentSchemaVersion);
  document->insert(QStringLiteral("formatId"), formatId());
  return storedSchemaVersion;
}

QString validateCollections(const QJsonObject &configuration,
                            const QJsonObject &workspace,
                            const QJsonObject &appearance) {
  static const QSet<QString> collectionKeys{QStringLiteral("baseComponents"),
                                            QStringLiteral("buses"),
                                            QStringLiteral("currentSources"),
                                            QStringLiteral("emt3Components"),
                                            QStringLiteral("events"),
                                            QStringLiteral("extraBuses"),
                                            QStringLiteral("extraLines"),
                                            QStringLiteral("extraLoads"),
                                            QStringLiteral("extraTransformers"),
                                            QStringLiteral("generators"),
                                            QStringLiteral("layoutBuses"),
                                            QStringLiteral("lines"),
                                            QStringLiteral("loads"),
                                            QStringLiteral("passives"),
                                            QStringLiteral("resistors"),
                                            QStringLiteral("shunts"),
                                            QStringLiteral("switches"),
                                            QStringLiteral("transformers")};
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

} // namespace GuiProjectDocument
