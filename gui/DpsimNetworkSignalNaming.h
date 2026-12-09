// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "DpsimNetworkCaseSpec.h"

#include <QHash>
#include <QString>

namespace GuiNetworkResults {

QString busDisplayName(const GuiNetworkCase::CaseSpec &spec, const QString &id);
QString componentDisplayName(const GuiNetworkCase::CaseSpec &spec,
                             const QString &id);
QString humanReadableSignalName(const QString &rawName,
                                const GuiNetworkCase::CaseSpec &spec,
                                bool magnitude);

// Build once while reading a result file so large networks do not repeat
// linear component scans for every CSV column.
class SignalNameIndex {
public:
  explicit SignalNameIndex(const GuiNetworkCase::CaseSpec &spec);

  QString componentDisplayName(const QString &id) const;
  QString humanReadableSignalName(const QString &rawName, bool magnitude) const;

private:
  QString m_sourceId;
  QString m_sourceName;
  QHash<QString, QString> m_componentNames;
  QHash<QString, QString> m_signalNames;
};

} // namespace GuiNetworkResults
