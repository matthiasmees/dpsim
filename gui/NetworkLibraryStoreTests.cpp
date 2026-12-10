#include "NetworkLibraryStore.h"

#include <QCoreApplication>
#include <QFile>
#include <QTemporaryDir>
#include <QUrl>

#include <iostream>

namespace {

bool check(bool condition, const char *description) {
  if (!condition)
    std::cerr << "FAIL: " << description << '\n';
  return condition;
}

bool rememberProjectPersistsSummaryAndMovesToFront() {
  QTemporaryDir directory;
  if (!check(directory.isValid(), "temporary directory available"))
    return false;
  const QString firstPath = directory.filePath(QStringLiteral("first.sim"));
  const QString secondPath = directory.filePath(QStringLiteral("second.sim"));
  QFile firstFile(firstPath);
  QFile secondFile(secondPath);
  if (!check(firstFile.open(QIODevice::WriteOnly), "create first project") ||
      !check(secondFile.open(QIODevice::WriteOnly), "create second project"))
    return false;
  firstFile.close();
  secondFile.close();
  QSettings settings(directory.filePath(QStringLiteral("settings.ini")),
                     QSettings::IniFormat);

  QVariantMap existingRecord;
  existingRecord.insert(QStringLiteral("path"), firstPath);
  existingRecord.insert(QStringLiteral("validatedModes"),
                        QStringList{QStringLiteral("PF")});
  existingRecord.insert(QStringLiteral("validationStatus"),
                        QStringLiteral("Validated"));
  existingRecord.insert(QStringLiteral("configuration"), QVariantMap{});
  settings.setValue(QStringLiteral("networkLibrary/projects"),
                    QVariantList{existingRecord});
  NetworkLibraryStore::rememberProject(
      settings, secondPath, QStringLiteral("ieee39"),
      {{QStringLiteral("buses"), QVariantList{1, 2}},
       {QStringLiteral("lines"), QVariantList{1, 2, 3}}});
  NetworkLibraryStore::rememberProject(
      settings, firstPath, QStringLiteral("cim-import"),
      {{QStringLiteral("buses"), QVariantList{1, 2, 3}},
       {QStringLiteral("transformers"), QVariantList{1}},
       {QStringLiteral("configuration"), QVariantMap{}}});

  const QVariantList projects =
      settings.value(QStringLiteral("networkLibrary/projects")).toList();
  if (!check(projects.size() == 2, "project update avoids duplicates"))
    return false;
  const QVariantMap first = projects.first().toMap();
  return check(first.value(QStringLiteral("path")).toString() == firstPath,
               "updated project moves to front") &&
         check(first.value(QStringLiteral("category")).toString() ==
                   QStringLiteral("Imported Networks"),
               "import category is retained") &&
         check(first.value(QStringLiteral("busCount")).toInt() == 3,
               "bus count is summarized") &&
         check(first.value(QStringLiteral("componentCount")).toInt() == 1,
               "component count is summarized") &&
         check(first.value(QStringLiteral("validatedModes")).toStringList() ==
                   QStringList{QStringLiteral("PF")},
               "existing validation modes survive project updates") &&
         check(first.value(QStringLiteral("validationStatus")).toString() ==
                   QStringLiteral("Validated"),
               "existing validation status survives project updates") &&
         check(!first.contains(QStringLiteral("configuration")),
               "library record does not retain a duplicate configuration") &&
         check(NetworkLibraryStore::categoryForTemplate(
                   QStringLiteral("ieee39")) == QStringLiteral("My Networks"),
               "user-created project category is selected");
}

bool validationHistoryAndProjectEntriesStayConsistent() {
  QTemporaryDir directory;
  if (!check(directory.isValid(), "temporary directory available"))
    return false;
  const QString path = directory.filePath(QStringLiteral("network.sim"));
  QFile project(path);
  if (!check(project.open(QIODevice::WriteOnly), "create network project"))
    return false;
  project.close();
  QSettings settings(directory.filePath(QStringLiteral("settings.ini")),
                     QSettings::IniFormat);
  NetworkLibraryStore::rememberProject(
      settings, path, QStringLiteral("ieee39"),
      {{QStringLiteral("buses"), QVariantList{1, 2}},
       {QStringLiteral("lines"), QVariantList{1}}});
  NetworkLibraryStore::rememberValidation(
      settings, path, QStringLiteral("ieee39"), QStringLiteral("PF"),
      QStringLiteral("Validated"));
  NetworkLibraryStore::rememberValidation(
      settings, path, QStringLiteral("ieee39"), QStringLiteral("PF"),
      QStringLiteral("Validated"));
  NetworkLibraryStore::rememberValidation(
      settings, path, QStringLiteral("ieee39"), QStringLiteral("DP"),
      QStringLiteral("Failed"));

  const QVariantMap validation =
      settings.value(QStringLiteral("networkLibrary/validation/") + path)
          .toMap();
  if (!check(
          validation.value(QStringLiteral("validatedModes")).toStringList() ==
              QStringList{QStringLiteral("PF")},
          "validated modes are unique and successful only") ||
      !check(
          !validation.value(QStringLiteral("checkedAt")).toString().isEmpty(),
          "validation timestamp is recorded"))
    return false;

  const QVariantList templates{
      QVariantMap{{QStringLiteral("id"), QStringLiteral("ieee39")},
                  {QStringLiteral("modes"),
                   QStringList{QStringLiteral("PF"), QStringLiteral("DP")}}}};
  const QVariantList entries =
      NetworkLibraryStore::projectEntries(settings, templates, path);
  if (!check(entries.size() == 1, "saved project is listed"))
    return false;
  const QVariantMap entry = entries.first().toMap();
  return check(entry.value(QStringLiteral("id")).toString() == path,
               "project path is used as entry identity") &&
         check(entry.value(QStringLiteral("availableModes")).toStringList() ==
                   QStringList({QStringLiteral("PF"), QStringLiteral("DP")}),
               "template modes are used") &&
         check(entry.value(QStringLiteral("validationStatus")).toString() ==
                   QStringLiteral("Failed"),
               "latest validation status appears in the entry") &&
         check(entry.value(QStringLiteral("current")).toBool(),
               "current project is identified") &&
         check(entry.value(QStringLiteral("busCount")).toInt() == 2,
               "legacy preview data supplies the bus count");
}

bool projectEntriesFilterMissingFilesAndKeepLegacyModeFallback() {
  QTemporaryDir directory;
  if (!check(directory.isValid(), "temporary directory available"))
    return false;
  const QString path = directory.filePath(QStringLiteral("legacy.sim"));
  QFile project(path);
  if (!check(project.open(QIODevice::WriteOnly), "create legacy project"))
    return false;
  project.close();
  QSettings settings(directory.filePath(QStringLiteral("settings.ini")),
                     QSettings::IniFormat);
  settings.setValue(
      QStringLiteral("networkLibrary/projects"),
      QVariantList{QVariantMap{{QStringLiteral("path"), path},
                               {QStringLiteral("templateId"),
                                QStringLiteral("removed-template")},
                               {QStringLiteral("configuration"),
                                QVariantMap{{QStringLiteral("buses"),
                                             QVariantList{1}}}}},
                   QVariantMap{{QStringLiteral("path"),
                                directory.filePath(QStringLiteral("gone.sim"))},
                               {QStringLiteral("templateId"),
                                QStringLiteral("ieee9")}}});

  const QVariantList entries =
      NetworkLibraryStore::projectEntries(settings, {}, QString{});
  if (!check(entries.size() == 1, "missing saved files are omitted"))
    return false;
  const QVariantMap entry = entries.first().toMap();
  return check(entry.value(QStringLiteral("availableModes")).toStringList() ==
                   QStringList({QStringLiteral("PF"), QStringLiteral("DP"),
                                QStringLiteral("EMT")}),
               "unknown legacy template retains default simulation modes") &&
         check(entry.value(QStringLiteral("busCount")).toInt() == 1,
               "legacy configuration supplies preview buses");
}

bool cimTestArchivesAppearInTheLibrary() {
  const QVariantList entries = NetworkLibraryStore::buildEntries(
      {}, {}, QStringLiteral("emt3-canvas"), {}, {}, false, {});
  int archiveCount = 0;
  for (const QVariant &value : entries) {
    const QVariantMap entry = value.toMap();
    if (entry.value(QStringLiteral("category")).toString() !=
        QStringLiteral("CIM Test Archives"))
      continue;
    ++archiveCount;
    if (!check(entry.value(QStringLiteral("isCimTestArchive")).toBool(),
               "archive entry is marked as a CIM test fixture") ||
        !check(entry.value(QStringLiteral("fileUrl")).toUrl().isLocalFile(),
               "archive entry exposes a local import URL") ||
        !check(entry.value(QStringLiteral("validationStatus")).toString() ==
                   QStringLiteral("Not run"),
               "unrun archive remains unvalidated"))
      return false;
  }
  return check(archiveCount == 62,
               "all supplied ENTSO-E case ZIPs are in the library");
}

bool hvdcMmcP2pExampleAppearsAsAFirstClassCase() {
  const QVariantMap hvdc{
      {QStringLiteral("id"),
       QStringLiteral("cpp-EMT_SSN_MMC_Matlab_P2P_HotStart")},
      {QStringLiteral("name"), QStringLiteral("HVDC transmission line")},
      {QStringLiteral("description"),
       QStringLiteral("Two controlled SSN MMC stations joined by a bipolar "
                      "DC cable")},
      {QStringLiteral("modes"), QStringList{QStringLiteral("EMT")}},
      {QStringLiteral("previewBuses"),
       QVariantList{
           QVariantMap{{QStringLiteral("id"), QStringLiteral("AC left")},
                       {QStringLiteral("x"), 0.1},
                       {QStringLiteral("y"), 0.2}},
           QVariantMap{{QStringLiteral("id"), QStringLiteral("DC right")},
                       {QStringLiteral("x"), 0.9},
                       {QStringLiteral("y"), 0.8}}}},
      {QStringLiteral("previewLines"),
       QVariantList{
           QVariantMap{{QStringLiteral("from"), QStringLiteral("AC left")},
                       {QStringLiteral("to"), QStringLiteral("DC right")}}}},
      {QStringLiteral("busCount"), 16},
      {QStringLiteral("componentCount"), 22}};
  const QVariantList entries = NetworkLibraryStore::buildEntries(
      {hvdc}, {}, QStringLiteral("emt3-canvas"), {}, {}, false, {});
  for (const QVariant &value : entries) {
    const QVariantMap entry = value.toMap();
    if (entry.value(QStringLiteral("templateId")).toString() !=
        QStringLiteral("cpp-EMT_SSN_MMC_Matlab_P2P_HotStart"))
      continue;
    return check(entry.value(QStringLiteral("name")).toString() ==
                     QStringLiteral("HVDC transmission line"),
                 "HVDC case uses its readable name") &&
           check(entry.value(QStringLiteral("availableModes")).toStringList() ==
                     QStringList{QStringLiteral("EMT")},
                 "HVDC case advertises only the authored supported domain") &&
           check(entry.value(QStringLiteral("busCount")).toInt() == 16 &&
                     entry.value(QStringLiteral("componentCount")).toInt() ==
                         22,
                 "mixed AC/DC topology counts are retained") &&
           check(entry.value(QStringLiteral("description"))
                     .toString()
                     .contains(QStringLiteral("bipolar DC cable")),
                 "case explains its mixed AC/DC topology");
  }
  return check(false, "HVDC MMC case is listed in the examples library");
}

bool builtInHvdcNetworkAppearsAsASelectableMixedDomainCase() {
  const QVariantMap configuration{
      {QStringLiteral("buses"),
       QVariantList{QVariantMap{{QStringLiteral("id"), QStringLiteral("ac")}}}},
      {QStringLiteral("dcBuses"),
       QVariantList{
           QVariantMap{{QStringLiteral("id"), QStringLiteral("dc+")}},
           QVariantMap{{QStringLiteral("id"), QStringLiteral("dc-")}}}},
      {QStringLiteral("lines"),
       QVariantList{QVariantMap{{QStringLiteral("from"), QStringLiteral("ac")},
                                {QStringLiteral("to"), QStringLiteral("ac")}}}},
      {QStringLiteral("dcLines"),
       QVariantList{
           QVariantMap{{QStringLiteral("from"), QStringLiteral("dc+")},
                       {QStringLiteral("to"), QStringLiteral("dc-")}}}},
      {QStringLiteral("generators"),
       QVariantList{
           QVariantMap{{QStringLiteral("id"), QStringLiteral("mmc")}}}}};
  const QVariantMap hvdc{
      {QStringLiteral("id"), QStringLiteral("hvdc-transmission")},
      {QStringLiteral("name"), QStringLiteral("HVDC transmission line")},
      {QStringLiteral("source"), QStringLiteral("built-in")},
      {QStringLiteral("modes"),
       QStringList{QStringLiteral("PF"), QStringLiteral("SP"),
                   QStringLiteral("DP"), QStringLiteral("EMT")}},
      {QStringLiteral("initialConfiguration"), configuration}};
  const QVariantList entries = NetworkLibraryStore::buildEntries(
      {hvdc}, {}, QStringLiteral("emt3-canvas"), {}, {}, false, {});
  for (const QVariant &value : entries) {
    const QVariantMap entry = value.toMap();
    if (entry.value(QStringLiteral("templateId")).toString() !=
        QStringLiteral("hvdc-transmission"))
      continue;
    return check(entry.value(QStringLiteral("name")).toString() ==
                     QStringLiteral("HVDC transmission line"),
                 "built-in HVDC uses its readable case name") &&
           check(entry.value(QStringLiteral("availableModes")).toStringList() ==
                     QStringList{QStringLiteral("PF"), QStringLiteral("SP"),
                                 QStringLiteral("DP"), QStringLiteral("EMT")},
                 "built-in HVDC exposes the standard simulation modes") &&
           check(entry.value(QStringLiteral("previewBuses")).toList().size() ==
                     3,
                 "built-in HVDC library preview includes AC and DC buses") &&
           check(entry.value(QStringLiteral("previewLines")).toList().size() ==
                     2,
                 "built-in HVDC library preview includes AC and DC branches");
  }
  return check(false, "built-in HVDC case is listed in the examples library");
}

} // namespace

int main(int argc, char **argv) {
  QCoreApplication app(argc, argv);
  const bool passed =
      rememberProjectPersistsSummaryAndMovesToFront() &&
      validationHistoryAndProjectEntriesStayConsistent() &&
      projectEntriesFilterMissingFilesAndKeepLegacyModeFallback() &&
      cimTestArchivesAppearInTheLibrary() &&
      hvdcMmcP2pExampleAppearsAsAFirstClassCase() &&
      builtInHvdcNetworkAppearsAsASelectableMixedDomainCase();
  if (passed)
    std::cout << "Network Library store tests passed\n";
  return passed ? 0 : 1;
}
