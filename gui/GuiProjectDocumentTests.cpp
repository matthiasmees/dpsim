#include "GuiProjectDocument.h"

#include <QJsonArray>
#include <QJsonDocument>

#include <iostream>

namespace {

bool check(bool condition, const char *description) {
  if (!condition)
    std::cerr << "FAIL: " << description << '\n';
  return condition;
}

bool documentAndFingerprintKeepPersistentStateOnly() {
  QJsonObject configuration{
      {QStringLiteral("buses"),
       QJsonArray{QJsonObject{{QStringLiteral("id"), QStringLiteral("BUS1")}}}},
      {QStringLiteral("genericTopology"),
       QJsonObject{
           {"runtime", true},
           {"components", QJsonArray{QJsonObject{{"id", "GFM1"},
                                                 {"x", 0.3},
                                                 {"y", 0.4},
                                                 {"rotationDeg", 90}}}}}},
      {QStringLiteral("_generatedCppSource"), QStringLiteral("generated")},
      {QStringLiteral("_canvasNetworkConfiguration"),
       QJsonObject{{"runtime", true}}},
      {QStringLiteral("_guiTopologyLayout"), QJsonObject{{"runtime", true}}}};
  const QJsonObject workspace{{QStringLiteral("tiles"), QJsonArray{}}};
  const QJsonObject document = GuiProjectDocument::create(
      QStringLiteral("ieee39"), QStringLiteral("DP"), configuration, workspace,
      QStringLiteral("IEC"));
  const QJsonObject fingerprintDocument =
      QJsonDocument::fromJson(
          GuiProjectDocument::fingerprint(QStringLiteral("ieee39"),
                                          QStringLiteral("DP"), configuration,
                                          workspace, QStringLiteral("IEC")))
          .object();
  const QJsonObject fingerprintConfiguration =
      fingerprintDocument.value(QStringLiteral("configuration")).toObject();
  QJsonObject editedCppConfiguration = configuration;
  editedCppConfiguration.insert(QStringLiteral("_cppLayoutEdited"), true);
  const QJsonObject editedCppFingerprint =
      QJsonDocument::fromJson(GuiProjectDocument::fingerprint(
                                  QStringLiteral("cpp-sample"),
                                  QStringLiteral("EMT"), editedCppConfiguration,
                                  workspace, QStringLiteral("IEC")))
          .object();
  const QJsonObject editedCppFingerprintConfiguration =
      editedCppFingerprint.value(QStringLiteral("configuration")).toObject();
  const QJsonArray editedCppComponents =
      editedCppFingerprintConfiguration.value(QStringLiteral("genericTopology"))
          .toObject()
          .value(QStringLiteral("components"))
          .toArray();
  return check(document.value(QStringLiteral("formatId")).toString() ==
                   GuiProjectDocument::formatId(),
               "created document has the stable format identifier") &&
         check(document.value(QStringLiteral("schemaVersion")).toInt() ==
                   GuiProjectDocument::CurrentSchemaVersion,
               "created document uses current schema") &&
         check(document.value(QStringLiteral("configuration")) ==
                   QJsonValue(configuration),
               "saved document retains complete configuration") &&
         check(!fingerprintConfiguration.contains(
                   QStringLiteral("genericTopology")) &&
                   !fingerprintConfiguration.contains(
                       QStringLiteral("_generatedCppSource")) &&
                   !fingerprintConfiguration.contains(
                       QStringLiteral("_canvasNetworkConfiguration")) &&
                   !fingerprintConfiguration.contains(
                       QStringLiteral("_guiTopologyLayout")),
               "fingerprint excludes runtime caches") &&
         check(editedCppComponents.size() == 1 &&
                   editedCppComponents.first()
                           .toObject()
                           .value(QStringLiteral("rotationDeg"))
                           .toInt() == 90,
               "explicit C++ layout edits are included in the fingerprint") &&
         check(fingerprintDocument.value(QStringLiteral("workspace")) ==
                   QJsonValue(workspace),
               "fingerprint retains persistent workspace state");
}

bool schemaUpgradePreservesLegacyProjectData() {
  QJsonObject versionOne{
      {QStringLiteral("schemaVersion"), 1},
      {QStringLiteral("templateId"), QStringLiteral("ieee9-pf")}};
  const int upgradedFrom = GuiProjectDocument::upgradeSchema(&versionOne);
  if (!check(upgradedFrom == 1, "version one source schema is reported") ||
      !check(versionOne.value(QStringLiteral("schemaVersion")).toInt() ==
                 GuiProjectDocument::CurrentSchemaVersion,
             "version one is upgraded in memory") ||
      !check(versionOne.value(QStringLiteral("formatId")).toString() ==
                 GuiProjectDocument::formatId(),
             "legacy project receives the format identifier") ||
      !check(versionOne.value(QStringLiteral("appearance")).isObject(),
             "version one receives default appearance data") ||
      !check(versionOne.value(QStringLiteral("templateId")).toString() ==
                 QStringLiteral("ieee9-pf"),
             "upgrade retains project identity"))
    return false;

  QJsonObject versionThree{{QStringLiteral("schemaVersion"), 3},
                           {QStringLiteral("appearance"),
                            QJsonObject{{QStringLiteral("canvasSymbolStyle"),
                                         QStringLiteral("IEEE")}}}};
  const int secondUpgrade = GuiProjectDocument::upgradeSchema(&versionThree);
  return check(secondUpgrade == 3, "version three source schema is reported") &&
         check(versionThree.value(QStringLiteral("appearance")) ==
                   QJsonObject{{QStringLiteral("canvasSymbolStyle"),
                                QStringLiteral("IEEE")}},
               "upgrade retains existing appearance") &&
         check(GuiProjectDocument::upgradeSchema(&versionThree) == 0,
               "current schema does not get upgraded again");
}

bool collectionValidationRejectsInvalidPersistentShapes() {
  const QJsonObject validConfiguration{
      {QStringLiteral("buses"),
       QJsonArray{QJsonObject{{QStringLiteral("id"), QStringLiteral("BUS1")}},
                  QJsonObject{{QStringLiteral("id"), QStringLiteral("BUS2")}}}},
      {QStringLiteral("shunts"),
       QJsonArray{
           QJsonObject{{QStringLiteral("id"), QStringLiteral("shunt1")}}}},
      {QStringLiteral("events"), QJsonArray{QJsonObject{}}}};
  if (!check(GuiProjectDocument::validateCollections(
                 validConfiguration, QJsonObject{}, QJsonObject{})
                 .isEmpty(),
             "valid collections are accepted"))
    return false;

  const QJsonObject duplicateIds{
      {QStringLiteral("buses"),
       QJsonArray{
           QJsonObject{{QStringLiteral("id"), QStringLiteral("BUS1")}},
           QJsonObject{{QStringLiteral("id"), QStringLiteral("BUS1")}}}}};
  const QString duplicateError = GuiProjectDocument::validateCollections(
      duplicateIds, QJsonObject{}, QJsonObject{});
  if (!check(duplicateError.contains(QStringLiteral("duplicate id 'BUS1'")),
             "duplicate model identities are rejected"))
    return false;

  const QJsonObject duplicateShuntIds{
      {QStringLiteral("shunts"),
       QJsonArray{
           QJsonObject{{QStringLiteral("id"), QStringLiteral("shunt1")}},
           QJsonObject{{QStringLiteral("id"), QStringLiteral("shunt1")}}}}};
  const QString duplicateShuntError = GuiProjectDocument::validateCollections(
      duplicateShuntIds, QJsonObject{}, QJsonObject{});
  if (!check(duplicateShuntError.contains(
                 QStringLiteral("configuration.shunts contains duplicate id")),
             "duplicate shunt identities are rejected"))
    return false;

  const QString shuntShapeError = GuiProjectDocument::validateCollections(
      QJsonObject{{QStringLiteral("shunts"), QStringLiteral("invalid")}},
      QJsonObject{}, QJsonObject{});
  if (!check(shuntShapeError ==
                 QStringLiteral("configuration.shunts must be an array."),
             "malformed shunt collections are rejected"))
    return false;

  for (const QString &key :
       {QStringLiteral("currentSources"), QStringLiteral("resistors"),
        QStringLiteral("passives")}) {
    const QString error = GuiProjectDocument::validateCollections(
        QJsonObject{{key, QStringLiteral("invalid")}}, QJsonObject{},
        QJsonObject{});
    if (!check(
            error ==
                QStringLiteral("configuration.%1 must be an array.").arg(key),
            "malformed network collections are rejected"))
      return false;
  }

  const QString tileError = GuiProjectDocument::validateCollections(
      QJsonObject{},
      QJsonObject{{QStringLiteral("tiles"), QJsonArray{QStringLiteral("bad")}}},
      QJsonObject{});
  return check(tileError == QStringLiteral("workspace.tiles[0] must be an "
                                           "object or null."),
               "malformed workspace entries are rejected");
}

} // namespace

int main() {
  const bool passed = documentAndFingerprintKeepPersistentStateOnly() &&
                      schemaUpgradePreservesLegacyProjectData() &&
                      collectionValidationRejectsInvalidPersistentShapes();
  if (passed)
    std::cout << "GUI project document tests passed\n";
  return passed ? 0 : 1;
}
