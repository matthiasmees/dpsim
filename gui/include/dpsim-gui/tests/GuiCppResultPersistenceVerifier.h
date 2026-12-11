// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QString>
#include <QVariantList>
#include <QVariantMap>

namespace GuiCppResultPersistenceVerifier {

struct Result {
  QString error;
  qsizetype retainedRawFiles = 0;
};

Result verify(const QString &templateId, const QVariantList &templates,
              const QVariantMap &configuration, const QVariantMap &results);

} // namespace GuiCppResultPersistenceVerifier
