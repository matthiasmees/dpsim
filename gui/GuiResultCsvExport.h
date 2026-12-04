// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QString>
#include <QVariantMap>

namespace GuiResultCsvExport {

struct SaveResult {
  QString path;
  QString error;
  bool fullResolution = false;
};

SaveResult saveToDownloads(const QString &templateId, const QString &mode,
                           const QVariantMap &results,
                           const QString &destinationDirectory = {});

} // namespace GuiResultCsvExport
