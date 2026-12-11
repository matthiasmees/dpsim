// SPDX-License-Identifier: MPL-2.0

#include "GuiCppExampleCatalog.h"

void GuiCppExampleCatalog::replaceOrAppend(QVariantList &entries,
                                           const QVariantMap &candidate) {
  const QString id = candidate.value(QStringLiteral("id")).toString();
  if (id.isEmpty())
    return;
  for (QVariant &entry : entries) {
    if (entry.toMap().value(QStringLiteral("id")).toString() != id)
      continue;
    entry = candidate;
    return;
  }
  entries.push_back(candidate);
}

void GuiCppExampleCatalog::setIntegratedExamples(const QVariantList &entries) {
  m_integratedExamples.clear();
  for (const QVariant &entry : entries)
    replaceOrAppend(m_integratedExamples, entry.toMap());
}

void GuiCppExampleCatalog::registerSessionExample(const QVariantMap &entry) {
  replaceOrAppend(m_sessionExamples, entry);
}

QVariantList
GuiCppExampleCatalog::mergeInto(const QVariantList &baseEntries) const {
  QVariantList result = baseEntries;
  const auto merge = [&result](const QVariantList &entries) {
    for (const QVariant &entry : entries)
      replaceOrAppend(result, entry.toMap());
  };
  merge(m_integratedExamples);
  merge(m_sessionExamples);
  return result;
}
