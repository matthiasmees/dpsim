// SPDX-License-Identifier: MPL-2.0

#include "GuiCppExampleCatalog.h"

#include <QtTest>

class GuiCppExampleCatalogTests final : public QObject {
  Q_OBJECT

private slots:
  void refreshReplacesOnlyIntegratedExamples() {
    GuiCppExampleCatalog catalog;
    const QVariantMap sessionExample{
        {QStringLiteral("id"), QStringLiteral("cpp-user-source")},
        {QStringLiteral("name"), QStringLiteral("User source")}};
    catalog.registerSessionExample(sessionExample);
    catalog.setIntegratedExamples(QVariantList{
        QVariantMap{{QStringLiteral("id"), QStringLiteral("cpp-old")}}});

    catalog.setIntegratedExamples(QVariantList{
        QVariantMap{{QStringLiteral("id"), QStringLiteral("cpp-new")}}});
    const QVariantList merged = catalog.mergeInto({});

    QCOMPARE(merged.size(), 2);
    QCOMPARE(merged[0].toMap().value(QStringLiteral("id")).toString(),
             QStringLiteral("cpp-new"));
    QCOMPARE(merged[1].toMap(), sessionExample);
  }

  void sessionRegistrationOverridesIntegratedDuplicate() {
    GuiCppExampleCatalog catalog;
    catalog.setIntegratedExamples(QVariantList{
        QVariantMap{{QStringLiteral("id"), QStringLiteral("cpp-shared")},
                    {QStringLiteral("name"), QStringLiteral("Integrated")}}});
    catalog.registerSessionExample(
        {{QStringLiteral("id"), QStringLiteral("cpp-shared")},
         {QStringLiteral("name"), QStringLiteral("Imported")}});

    const QVariantList merged = catalog.mergeInto({});
    QCOMPARE(merged.size(), 1);
    QCOMPARE(merged.first().toMap().value(QStringLiteral("name")).toString(),
             QStringLiteral("Imported"));
  }

  void refreshDeduplicatesAndIgnoresEntriesWithoutIds() {
    GuiCppExampleCatalog catalog;
    catalog.setIntegratedExamples(QVariantList{
        QVariantMap{{QStringLiteral("id"), QStringLiteral("cpp-example")},
                    {QStringLiteral("name"), QStringLiteral("First")}},
        QVariantMap{{QStringLiteral("name"), QStringLiteral("No ID")}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("cpp-example")},
                    {QStringLiteral("name"), QStringLiteral("Latest")}}});

    const QVariantList merged = catalog.mergeInto({});
    QCOMPARE(merged.size(), 1);
    QCOMPARE(merged.first().toMap().value(QStringLiteral("name")).toString(),
             QStringLiteral("Latest"));
  }
};

QTEST_APPLESS_MAIN(GuiCppExampleCatalogTests)
#include "GuiCppExampleCatalogTests.moc"
