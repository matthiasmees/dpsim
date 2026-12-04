#include "NetworkLibraryStore.h"

#include <QDateTime>
#include <QFileInfo>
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

} // namespace NetworkLibraryStore
