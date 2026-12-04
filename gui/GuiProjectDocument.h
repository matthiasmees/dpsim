#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QString>

namespace GuiProjectDocument {

inline constexpr int CurrentSchemaVersion = 4;
inline constexpr int FirstSchemaVersion = 1;

QString formatId();
QJsonObject create(const QString &templateId, const QString &mode,
                   const QJsonObject &configuration,
                   const QJsonObject &workspace, const QString &symbolStyle);
QByteArray fingerprint(const QString &templateId, const QString &mode,
                       QJsonObject configuration, const QJsonObject &workspace,
                       const QString &symbolStyle);

// Upgrade supported older documents in memory. Returns the previous schema
// version, or zero when no upgrade was needed.
int upgradeSchema(QJsonObject *document);

QString validateCollections(const QJsonObject &configuration,
                            const QJsonObject &workspace,
                            const QJsonObject &appearance);

} // namespace GuiProjectDocument
