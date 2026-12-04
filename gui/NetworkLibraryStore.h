#pragma once

#include <QPair>
#include <QSettings>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

namespace NetworkLibraryStore {

QString categoryForTemplate(const QString &templateId);
QPair<QVariantList, int> countsFor(const QVariantMap &configuration);
QVariantMap templateValidation(const QString &templateId);
QVariantMap templateValidation(const QSettings &settings,
                               const QString &templateId);
void rememberProject(const QString &path, const QString &templateId,
                     const QVariantMap &configuration);
void rememberProject(QSettings &settings, const QString &path,
                     const QString &templateId,
                     const QVariantMap &configuration);
void rememberValidation(const QString &path, const QString &templateId,
                        const QString &mode, const QString &status);
void rememberValidation(QSettings &settings, const QString &path,
                        const QString &templateId, const QString &mode,
                        const QString &status);
QVariantList projectEntries(const QVariantList &availableTemplates,
                            const QString &currentProjectPath);
QVariantList projectEntries(const QSettings &settings,
                            const QVariantList &availableTemplates,
                            const QString &currentProjectPath);
QVariantList buildEntries(const QVariantList &availableTemplates,
                          const QString &currentProjectPath,
                          const QString &currentTemplateId,
                          const QVariantMap &currentConfiguration,
                          const QString &currentStatus, bool hasResults,
                          const QString &resultMode);

} // namespace NetworkLibraryStore
