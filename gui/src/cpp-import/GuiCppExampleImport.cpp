// SPDX-License-Identifier: MPL-2.0

#include "GuiCppExampleImport.h"

#include "DpsimCppExampleIntegration.h"
#include "GuiPaths.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStringList>
#include <QUrl>

GuiCppExampleImport::Result
GuiCppExampleImport::resolve(const QUrl &fileUrl, const QVariantList &templates,
                             const QString &sourceRootPath) {
  Result result;
  QString selectedPath = QFileInfo(fileUrl.toLocalFile()).canonicalFilePath();
  if (selectedPath.isEmpty())
    selectedPath = QFileInfo(fileUrl.toString()).canonicalFilePath();
  if (selectedPath.isEmpty() ||
      QFileInfo(selectedPath)
              .suffix()
              .compare(QStringLiteral("cpp"), Qt::CaseInsensitive) != 0) {
    result.errorTitle = QStringLiteral("Could not import DPsim C++ example");
    result.errorMessage =
        QStringLiteral("Choose an existing DPsim C++ example source file.");
    result.errorGuidance = QStringLiteral(
        "Select a .cpp example from dpsim/examples/cxx that exposes a "
        "SystemTopology.");
    return result;
  }
  result.sourceFileName = QFileInfo(selectedPath).fileName();

  for (const QVariant &value : templates) {
    const QVariantMap entry = value.toMap();
    if (!entry.value(QStringLiteral("id"))
             .toString()
             .startsWith(QStringLiteral("cpp-")) ||
        !entry.value(QStringLiteral("hasSystemTopology")).toBool())
      continue;
    const QString relativeSource =
        entry.value(QStringLiteral("source")).toString();
    QStringList registeredPaths{
        GuiPaths::cppExampleSourceFile(relativeSource),
        QFileInfo(entry.value(QStringLiteral("sourcePath")).toString())
            .canonicalFilePath(),
        QFileInfo(entry.value(QStringLiteral("originalSourcePath")).toString())
            .canonicalFilePath()};
    registeredPaths.removeAll(QString{});
    if (registeredPaths.contains(selectedPath)) {
      result.templateId = entry.value(QStringLiteral("id")).toString();
      return result;
    }
  }

  if (!sourceRootPath.isEmpty()) {
    const QString importedSource =
        QDir(sourceRootPath)
            .filePath(QStringLiteral("dpsim/examples/cxx/Imported/") +
                      result.sourceFileName);
    const QString canonicalImportedSource =
        QFileInfo(importedSource).canonicalFilePath();
    // A matching basename does not identify a source file. Only treat the
    // selected file as an executable imported target when it is the actual
    // registered source inside this checkout; otherwise preserve the selected
    // source as read-only below instead of silently importing another file.
    if (!canonicalImportedSource.isEmpty() &&
        canonicalImportedSource == selectedPath) {
      result.registration =
          DpsimCppExampleIntegration::registrationForImportedSource(
              sourceRootPath, canonicalImportedSource, selectedPath);
      if (!result.registration.isEmpty()) {
        result.templateId =
            result.registration.value(QStringLiteral("id")).toString();
        return result;
      }
    }
  }

  QFile input(selectedPath);
  constexpr qint64 maxSourceBytes = 8 * 1024 * 1024;
  if (!input.open(QIODevice::ReadOnly) || input.size() > maxSourceBytes) {
    result.errorTitle = QStringLiteral("Could not import DPsim C++ source");
    result.errorMessage = QStringLiteral(
        "The source file could not be read or is larger than 8 MiB.");
    result.errorGuidance =
        QStringLiteral("Choose a readable DPsim C++ source file.");
    return result;
  }
  const QString sourceText = QString::fromUtf8(input.readAll());
  const bool looksLikeDpsim =
      sourceText.contains(QStringLiteral("#include")) &&
      (sourceText.contains(QStringLiteral("DPsim"), Qt::CaseInsensitive) ||
       sourceText.contains(QStringLiteral("SystemTopology")) ||
       sourceText.contains(QStringLiteral("setSystem(")));
  if (!looksLikeDpsim) {
    result.errorTitle = QStringLiteral("Could not import DPsim C++ source");
    result.errorMessage = QStringLiteral(
        "The selected source does not look like a DPsim C++ program.");
    result.errorGuidance = QStringLiteral(
        "Choose a DPsim source file with DPsim headers or simulation setup.");
    return result;
  }

  result.readOnlySource = true;
  result.templateId = QStringLiteral("cpp-readonly");
  result.readOnlyConfiguration = {
      {QStringLiteral("demoName"), result.sourceFileName},
      {QStringLiteral("cppSourceText"), sourceText},
      {QStringLiteral("readOnlyCpp"), true},
      {QStringLiteral("buses"), QVariantList{}},
      {QStringLiteral("layoutBuses"), QVariantList{}},
      {QStringLiteral("emt3Components"), QVariantList{}},
      {QStringLiteral("loads"), QVariantList{}},
      {QStringLiteral("lines"), QVariantList{}},
      {QStringLiteral("generators"), QVariantList{}},
      {QStringLiteral("transformers"), QVariantList{}},
      {QStringLiteral("extraLoads"), QVariantList{}},
      {QStringLiteral("extraLines"), QVariantList{}},
      {QStringLiteral("extraTransformers"), QVariantList{}},
      {QStringLiteral("events"), QVariantList{}}};
  return result;
}
