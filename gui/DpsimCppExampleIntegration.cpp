// SPDX-License-Identifier: MPL-2.0
#include "DpsimCppExampleIntegration.h"

#include "GuiPaths.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSaveFile>

namespace DpsimCppExampleIntegration {
namespace {

bool writeTextFileAtomically(const QString &path, const QByteArray &contents,
                             QString *error) {
  QSaveFile file(path);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Text) ||
      file.write(contents) != contents.size() || !file.commit()) {
    if (error)
      *error = file.errorString();
    return false;
  }
  return true;
}

} // namespace

QVariantMap registrationForImportedSource(const QString &sourceRootPath,
                                          const QString &sourcePath,
                                          const QString &originalSourcePath) {
  const QFileInfo sourceInfo(sourcePath);
  const QString buildDirectory =
      GuiPaths::findDpsimBuildDirectory(sourceRootPath);
  if (!sourceInfo.isFile() || buildDirectory.isEmpty())
    return {};
  QString targetSuffix = sourceInfo.completeBaseName();
  targetSuffix.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_]+")),
                       QStringLiteral("_"));
  targetSuffix.remove(QRegularExpression(QStringLiteral("^_+|_+$")));
  if (targetSuffix.isEmpty())
    targetSuffix = QStringLiteral("Example");
  const QString targetName = QStringLiteral("Imported_%1").arg(targetSuffix);
  const QString fileName = sourceInfo.fileName();
  QFile importedCMake(QDir(sourceInfo.absolutePath())
                          .filePath(QStringLiteral("CMakeLists.txt")));
  if (!importedCMake.open(QIODevice::ReadOnly | QIODevice::Text))
    return {};
  const QString importedCMakeContents =
      QString::fromUtf8(importedCMake.readAll());
  const QRegularExpression targetDeclaration(
      QStringLiteral(
          "(^|\\n)\\s*add_executable\\s*\\(\\s*%1\\s+\\\"?%2\\\"?\\s*\\)")
          .arg(QRegularExpression::escape(targetName),
               QRegularExpression::escape(fileName)),
      QRegularExpression::MultilineOption);
  if (!targetDeclaration.match(importedCMakeContents).hasMatch())
    return {};

  QFile sourceFile(sourcePath);
  if (!sourceFile.open(QIODevice::ReadOnly))
    return {};
  const QByteArray source = sourceFile.readAll();
  const bool hasTopology =
      QRegularExpression(QStringLiteral("(\\.|->)\\s*setSystem\\s*\\("))
          .match(QString::fromUtf8(source))
          .hasMatch();
  if (!hasTopology)
    return {};
  return {{QStringLiteral("id"), QStringLiteral("cpp-%1").arg(targetName)},
          {QStringLiteral("name"), targetName},
          {QStringLiteral("target"), targetName},
          {QStringLiteral("source"),
           QStringLiteral("dpsim/examples/cxx/Imported/") + fileName},
          {QStringLiteral("sourcePath"), sourceInfo.canonicalFilePath()},
          {QStringLiteral("originalSourcePath"), originalSourcePath},
          {QStringLiteral("sourceRoot"),
           QFileInfo(sourceRootPath).canonicalFilePath()},
          {QStringLiteral("buildDirectory"), buildDirectory},
          {QStringLiteral("executable"),
           QDir(buildDirectory)
               .filePath(QStringLiteral("dpsim/examples/cxx/Imported/") +
                         targetName)},
          {QStringLiteral("hasSystemTopology"), true},
          {QStringLiteral("modes"), QStringList{QStringLiteral("As authored")}},
          {QStringLiteral("pickerVisible"), false},
          {QStringLiteral("executionKind"), QStringLiteral("standalone-cxx")}};
}

bool integrateCppExportIntoDpsim(const QString &sourceRootPath,
                                 const QString &exportPath,
                                 const QByteArray &source,
                                 QVariantMap *registration, QString *error) {
  const QDir sourceRoot(sourceRootPath);
  const QString cxxDirectory =
      sourceRoot.absoluteFilePath(QStringLiteral("dpsim/examples/cxx"));
  const QString parentCmakePath =
      QDir(cxxDirectory).absoluteFilePath(QStringLiteral("CMakeLists.txt"));
  QFile parentCmake(parentCmakePath);
  if (!parentCmake.open(QIODevice::ReadOnly | QIODevice::Text)) {
    if (error)
      *error = QStringLiteral("DPsim source examples were not found at %1.")
                   .arg(cxxDirectory);
    return false;
  }
  const QString buildDirectory =
      GuiPaths::findDpsimBuildDirectory(sourceRoot.absolutePath());
  if (buildDirectory.isEmpty()) {
    if (error)
      *error = QStringLiteral("No configured DPsim build with examples enabled "
                              "was found for %1.")
                   .arg(sourceRoot.absolutePath());
    return false;
  }
  QByteArray parentContents = parentCmake.readAll();

  const QFileInfo exportInfo(exportPath);
  const QString fileName = exportInfo.fileName();
  if (fileName.isEmpty() || fileName.contains(QRegularExpression(
                                QStringLiteral("[\";\\\\\\r\\n]")))) {
    if (error)
      *error = QStringLiteral(
          "Choose a .cpp filename without quotes, semicolons, or line breaks.");
    return false;
  }
  QString targetSuffix = exportInfo.completeBaseName();
  targetSuffix.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_]+")),
                       QStringLiteral("_"));
  targetSuffix.remove(QRegularExpression(QStringLiteral("^_+|_+$")));
  if (targetSuffix.isEmpty())
    targetSuffix = QStringLiteral("Example");
  const QString targetName = QStringLiteral("Imported_%1").arg(targetSuffix);

  const QString importedDirectory =
      QDir(cxxDirectory).absoluteFilePath(QStringLiteral("Imported"));
  if (!QDir().mkpath(importedDirectory)) {
    if (error)
      *error = QStringLiteral("Could not create %1.").arg(importedDirectory);
    return false;
  }
  const QString importedSourcePath =
      QDir(importedDirectory).absoluteFilePath(fileName);
  const QString importedCmakePath =
      QDir(importedDirectory)
          .absoluteFilePath(QStringLiteral("CMakeLists.txt"));

  QByteArray importedContents;
  QFile importedCmake(importedCmakePath);
  if (importedCmake.exists()) {
    if (!importedCmake.open(QIODevice::ReadOnly | QIODevice::Text)) {
      if (error)
        *error = QStringLiteral("Could not read %1.").arg(importedCmakePath);
      return false;
    }
    importedContents = importedCmake.readAll();
  } else {
    importedContents = QByteArrayLiteral(
        "# C++ examples exported from DPsim Power System Studio.\n");
  }

  const QString targetMarker =
      QStringLiteral("# DPsim GUI imported target: %1").arg(targetName);
  const int existingEntry = importedContents.indexOf(targetMarker.toUtf8());
  if (existingEntry >= 0) {
    const int nextMarker = importedContents.indexOf(
        QByteArrayLiteral("\n# DPsim GUI imported target: "),
        existingEntry + 1);
    const int end = nextMarker >= 0 ? nextMarker + 1 : importedContents.size();
    const QByteArray oldEntry =
        importedContents.mid(existingEntry, end - existingEntry);
    if (!oldEntry.contains(QStringLiteral("\"%1\"").arg(fileName).toUtf8())) {
      if (error)
        *error =
            QStringLiteral(
                "The name %1 is already used by a different imported example.")
                .arg(targetName);
      return false;
    }
    importedContents.remove(existingEntry, end - existingEntry);
  }
  if (!importedContents.isEmpty() && !importedContents.endsWith('\n'))
    importedContents.append('\n');
  importedContents +=
      QStringLiteral(
          "%1\nadd_executable(%2 \"%3\")\ntarget_link_libraries(%2 PRIVATE "
          "dpsim)\n"
          "target_include_directories(%2 PRIVATE ${DPSIM_INCLUDE_DIRS})\n"
          "target_compile_options(%2 PRIVATE ${DPSIM_CXX_FLAGS})\n"
          "set_property(TARGET %2 PROPERTY DPSIM_GUI_SOURCE \"Imported/%3\")\n"
          "list(APPEND DPSIM_GUI_CXX_TARGETS %2)\n"
          "set(DPSIM_GUI_CXX_TARGETS ${DPSIM_GUI_CXX_TARGETS} PARENT_SCOPE)\n")
          .arg(targetMarker, targetName, fileName)
          .toUtf8();

  if (!parentContents.contains(
          QByteArrayLiteral("add_subdirectory(Imported)"))) {
    const QByteArray anchor = QByteArrayLiteral("add_subdirectory(signals)");
    const int anchorPosition = parentContents.indexOf(anchor);
    if (anchorPosition >= 0) {
      const int lineEnd = parentContents.indexOf('\n', anchorPosition);
      parentContents.insert(lineEnd < 0 ? parentContents.size() : lineEnd + 1,
                            QByteArrayLiteral("add_subdirectory(Imported)\n"));
    } else {
      // Older DPsim branches do not have a signals subdirectory. Add the
      // imported examples after the existing C++ targets so integration
      // works across the supported source tree layouts.
      if (!parentContents.isEmpty() && !parentContents.endsWith('\n'))
        parentContents.append('\n');
      parentContents.append(
          QByteArrayLiteral("\nadd_subdirectory(Imported)\n"));
    }
  }

  QString writeError;
  if (!writeTextFileAtomically(importedSourcePath, source, &writeError) ||
      !writeTextFileAtomically(importedCmakePath, importedContents,
                               &writeError) ||
      !writeTextFileAtomically(parentCmakePath, parentContents, &writeError)) {
    if (error)
      *error = QStringLiteral("Could not register the C++ example: %1")
                   .arg(writeError);
    return false;
  }
  if (registration)
    *registration = registrationForImportedSource(
        sourceRootPath, importedSourcePath, exportPath);
  return true;
}

} // namespace DpsimCppExampleIntegration
