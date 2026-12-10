#include "NetworkLibraryStore.h"

#include "GuiCimDemoCatalog.h"

#include <QDateTime>
#include <QFileInfo>
#include <QHash>
#include <QStringList>
#include <QUrl>

#include <algorithm>
#include <utility>

namespace NetworkLibraryStore {
QPair<QVariantList, int> countsFor(const QVariantMap &configuration) {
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
}

namespace {

QStringList modesForTemplate(const QVariantList &availableTemplates,
                             const QString &templateId) {
  for (const QVariant &value : availableTemplates) {
    const QVariantMap entry = value.toMap();
    if (entry.value(QStringLiteral("id")).toString() == templateId) {
      const QStringList modes =
          entry.value(QStringLiteral("modes")).toStringList();
      if (!modes.isEmpty())
        return modes;
      break;
    }
  }
  return {QStringLiteral("PF"), QStringLiteral("DP"), QStringLiteral("EMT")};
}

} // namespace

QString categoryForTemplate(const QString &templateId) {
  return templateId == QStringLiteral("cim-import")
             ? QStringLiteral("Imported Networks")
             : QStringLiteral("My Networks");
}

QVariantMap templateValidation(const QString &templateId) {
  const QSettings settings;
  return templateValidation(settings, templateId);
}

QVariantMap templateValidation(const QSettings &settings,
                               const QString &templateId) {
  return settings
      .value(QStringLiteral("networkLibrary/validation/") + templateId)
      .toMap();
}

void rememberProject(const QString &path, const QString &templateId,
                     const QVariantMap &configuration) {
  QSettings settings;
  rememberProject(settings, path, templateId, configuration);
}

void rememberProject(QSettings &settings, const QString &path,
                     const QString &templateId,
                     const QVariantMap &configuration) {
  if (path.isEmpty() || templateId.isEmpty())
    return;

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
  const auto [buses, componentCount] = countsFor(configuration);
  record.insert(QStringLiteral("path"), path);
  record.insert(QStringLiteral("templateId"), templateId);
  record.insert(QStringLiteral("category"), categoryForTemplate(templateId));
  record.insert(QStringLiteral("name"), QFileInfo(path).completeBaseName());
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

void rememberValidation(const QString &path, const QString &templateId,
                        const QString &mode, const QString &status) {
  QSettings settings;
  rememberValidation(settings, path, templateId, mode, status);
}

void rememberValidation(QSettings &settings, const QString &path,
                        const QString &templateId, const QString &mode,
                        const QString &status) {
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

QVariantList projectEntries(const QVariantList &availableTemplates,
                            const QString &currentProjectPath) {
  const QSettings settings;
  return projectEntries(settings, availableTemplates, currentProjectPath);
}

QVariantList projectEntries(const QSettings &settings,
                            const QVariantList &availableTemplates,
                            const QString &currentProjectPath) {
  QVariantList entries;
  const QVariantList projects =
      settings.value(QStringLiteral("networkLibrary/projects")).toList();
  for (const QVariant &value : projects) {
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
    const QString templateId =
        record.value(QStringLiteral("templateId")).toString();
    QVariantMap entry = record;
    entry.insert(QStringLiteral("id"), path);
    entry.insert(QStringLiteral("fileUrl"), QUrl::fromLocalFile(path));
    entry.insert(QStringLiteral("category"), categoryForTemplate(templateId));
    entry.insert(QStringLiteral("description"), path);
    entry.insert(QStringLiteral("current"), path == currentProjectPath);
    entry.insert(QStringLiteral("busCount"),
                 record.value(QStringLiteral("busCount"), buses.size()));
    entry.insert(QStringLiteral("componentCount"),
                 record.value(QStringLiteral("componentCount")).toInt());
    entry.insert(QStringLiteral("availableModes"),
                 modesForTemplate(availableTemplates, templateId));
    entry.insert(QStringLiteral("previewBuses"), buses);
    entry.insert(QStringLiteral("previewLines"),
                 record.value(QStringLiteral("previewLines")));
    entry.insert(QStringLiteral("previewTransformers"),
                 record.value(QStringLiteral("previewTransformers")));
    entries.push_back(entry);
  }
  return entries;
}

QVariantList buildEntries(const QVariantList &availableTemplates,
                          const QString &currentProjectPath,
                          const QString &currentTemplateId,
                          const QVariantMap &currentConfiguration,
                          const QString &currentStatus, bool hasResults,
                          const QString &resultMode) {
  QVariantList result;
  QHash<QString, QVariantMap> cimPreviews;
  const QVariantList cimEntries = GuiCimDemoCatalog::networkLibraryEntries();
  for (const QVariant &value : cimEntries) {
    const QVariantMap entry = value.toMap();
    if (entry.value(QStringLiteral("isCimTestArchive")).toBool()) {
      result.push_back(entry);
      continue;
    }
    const QString demoId = entry.value(QStringLiteral("cimDemoId")).toString();
    cimPreviews.insert(demoId, entry);
  }
  for (const QVariant &templateValue : availableTemplates) {
    const QVariantMap item = templateValue.toMap();
    const QString id = item.value(QStringLiteral("id")).toString();
    const bool hvdcMmcExample =
        id == QStringLiteral("cpp-EMT_SSN_MMC_Matlab_P2P_HotStart");
    const bool hvdcBuiltin = id == QStringLiteral("hvdc-transmission");
    if ((id.startsWith(QStringLiteral("cpp-")) && !hvdcMmcExample) ||
        id == QStringLiteral("slack-piline-load") ||
        id == QStringLiteral("cim-import"))
      continue;
    QVariantMap configuration =
        item.value(QStringLiteral("initialConfiguration")).toMap();
    const bool current = id == currentTemplateId;
    if (current)
      configuration = currentConfiguration;
    auto [buses, components] = countsFor(configuration);
    QVariantList previewBuses = buses;
    QVariantList previewLines =
        configuration.value(QStringLiteral("lines")).toList();
    QVariantList previewTransformers =
        configuration.value(QStringLiteral("transformers")).toList();
    QString description =
        hvdcMmcExample ? item.value(QStringLiteral("description")).toString()
                       : item.value(QStringLiteral("source")).toString();
    if (hvdcMmcExample) {
      previewBuses = item.value(QStringLiteral("previewBuses")).toList();
      previewLines = item.value(QStringLiteral("previewLines")).toList();
      buses = previewBuses;
    }
    if (hvdcBuiltin) {
      previewBuses = configuration.value(QStringLiteral("buses")).toList();
      previewBuses.append(
          configuration.value(QStringLiteral("dcBuses")).toList());
      previewLines.append(
          configuration.value(QStringLiteral("dcLines")).toList());
      buses = previewBuses;
      components +=
          configuration.value(QStringLiteral("dcLines")).toList().size() + 1;
      description = QStringLiteral(
          "Built-in mixed AC/DC SSN network · PF, SP, DP and EMT");
    }
    if (id == QStringLiteral("ieee9-pf")) {
      previewBuses =
          configuration.value(QStringLiteral("layoutBuses")).toList();
      const QVariantList baseComponents =
          configuration.value(QStringLiteral("baseComponents")).toList();
      previewLines.clear();
      previewTransformers.clear();
      for (const QVariant &value : baseComponents) {
        const QVariantMap component = value.toMap();
        const QString kind = component.value(QStringLiteral("kind")).toString();
        if (kind == QStringLiteral("line"))
          previewLines.push_back(component);
        else if (kind == QStringLiteral("transformer"))
          previewTransformers.push_back(component);
      }
      previewLines.append(
          configuration.value(QStringLiteral("extraLines")).toList());
      previewTransformers =
          configuration.value(QStringLiteral("extraTransformers")).toList();
      components =
          baseComponents.size() +
          configuration.value(QStringLiteral("extraLoads")).toList().size() +
          configuration.value(QStringLiteral("extraLines")).toList().size() +
          configuration.value(QStringLiteral("extraTransformers"))
              .toList()
              .size();
      buses = previewBuses;
      description = QStringLiteral("Built-in IEEE 9-bus reference network · "
                                   "editable PF, SP, DP and EMT");
    }
    const QVariantMap validation = templateValidation(id);
    const QVariantMap cimPreview = cimPreviews.value(id);
    const bool hasCimPreview = !cimPreview.isEmpty();
    result.push_back(QVariantMap{
        {QStringLiteral("id"), id},
        {QStringLiteral("templateId"), id},
        {QStringLiteral("name"), item.value(QStringLiteral("name"))},
        {QStringLiteral("category"), QStringLiteral("Examples")},
        {QStringLiteral("description"), description},
        {QStringLiteral("path"), QString{}},
        {QStringLiteral("current"), current},
        {QStringLiteral("busCount"),
         item.value(QStringLiteral("busCount"), buses.size())},
        {QStringLiteral("componentCount"),
         hvdcBuiltin
             ? QVariant(components)
             : item.value(QStringLiteral("componentCount"), components)},
        {QStringLiteral("availableModes"), item.value(QStringLiteral("modes"))},
        {QStringLiteral("validatedModes"),
         validation.value(QStringLiteral("validatedModes"))},
        {QStringLiteral("validationStatus"),
         validation.value(QStringLiteral("lastStatus"),
                          QStringLiteral("Not run"))},
        {QStringLiteral("previewBuses"),
         hasCimPreview ? cimPreview.value(QStringLiteral("previewBuses"))
                       : QVariant(previewBuses)},
        {QStringLiteral("previewLines"),
         hasCimPreview ? cimPreview.value(QStringLiteral("previewLines"))
                       : QVariant(previewLines)},
        {QStringLiteral("previewTransformers"),
         hasCimPreview ? cimPreview.value(QStringLiteral("previewTransformers"))
                       : QVariant(previewTransformers)}});
  }
  result.append(projectEntries(availableTemplates, currentProjectPath));

  if (currentTemplateId == QStringLiteral("cim-import") &&
      currentProjectPath.isEmpty()) {
    const auto [buses, components] = countsFor(currentConfiguration);
    const bool currentImportValidated =
        currentStatus.contains(QStringLiteral("run complete"),
                               Qt::CaseInsensitive) ||
        currentStatus.startsWith(QStringLiteral("Power flow converged"));
    const bool currentImportFailed =
        currentStatus.contains(QStringLiteral("failed"), Qt::CaseInsensitive) ||
        currentStatus.contains(QStringLiteral("did not converge"),
                               Qt::CaseInsensitive);
    QStringList validatedModes;
    if (currentImportValidated && hasResults)
      validatedModes.push_back(resultMode);
    result.push_back(QVariantMap{
        {QStringLiteral("id"), QStringLiteral("current-import")},
        {QStringLiteral("templateId"), currentTemplateId},
        {QStringLiteral("name"),
         currentConfiguration.value(
             QStringLiteral("demoName"),
             QStringLiteral("Current imported network"))},
        {QStringLiteral("category"), categoryForTemplate(currentTemplateId)},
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
         currentConfiguration.value(QStringLiteral("lines"))},
        {QStringLiteral("previewTransformers"),
         currentConfiguration.value(QStringLiteral("transformers"))}});
  }
  return result;
}

} // namespace NetworkLibraryStore
