// SPDX-License-Identifier: MPL-2.0

#include "GuiSourceCatalogState.h"

#include "DpsimCppExampleIntegration.h"

#include <QDir>

void GuiSourceCatalogState::reloadIntegratedCppExamples() {
  const QDir importedDirectory(
      QDir(dpsimSourceRoot)
          .absoluteFilePath(QStringLiteral("dpsim/examples/cxx/Imported")));
  QVariantList entries;
  if (importedDirectory.exists()) {
    for (const QString &fileName : importedDirectory.entryList(
             QStringList{QStringLiteral("*.cpp")}, QDir::Files, QDir::Name)) {
      const QVariantMap entry =
          DpsimCppExampleIntegration::registrationForImportedSource(
              dpsimSourceRoot, importedDirectory.filePath(fileName));
      if (!entry.isEmpty())
        entries.push_back(entry);
    }
  }
  adapter.setIntegratedCppExamples(entries);
}
