// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QByteArray>
#include <QString>
#include <QVariantMap>

namespace DpsimCppExampleIntegration {

QVariantMap
registrationForImportedSource(const QString &sourceRootPath,
                              const QString &sourcePath,
                              const QString &originalSourcePath = {});

bool integrateCppExportIntoDpsim(const QString &sourceRootPath,
                                 const QString &exportPath,
                                 const QByteArray &source,
                                 QVariantMap *registration, QString *error);

} // namespace DpsimCppExampleIntegration
