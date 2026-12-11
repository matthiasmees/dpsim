// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QVariantList>
#include <QVariantMap>

/// Merges checkout-provided examples with examples imported in this session.
/// Session registrations override matching integrated IDs and survive refreshes.
class GuiCppExampleCatalog final {
public:
  void setIntegratedExamples(const QVariantList &entries);
  void registerSessionExample(const QVariantMap &entry);
  QVariantList mergeInto(const QVariantList &baseEntries) const;

private:
  static void replaceOrAppend(QVariantList &entries,
                              const QVariantMap &candidate);

  QVariantList m_integratedExamples;
  QVariantList m_sessionExamples;
};
