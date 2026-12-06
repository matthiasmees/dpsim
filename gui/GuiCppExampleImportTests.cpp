// SPDX-License-Identifier: MPL-2.0

#include "GuiCppExampleImport.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

namespace {
bool writeFile(const QString &path, const QByteArray &contents) {
  if (!QDir().mkpath(QFileInfo(path).absolutePath()))
    return false;
  QFile file(path);
  return file.open(QIODevice::WriteOnly) &&
         file.write(contents) == contents.size();
}
} // namespace

class GuiCppExampleImportTests final : public QObject {
  Q_OBJECT
private slots:
  void duplicateBasenameKeepsSelectedSource();
};

void GuiCppExampleImportTests::duplicateBasenameKeepsSelectedSource() {
  QTemporaryDir temporaryDirectory;
  QVERIFY(temporaryDirectory.isValid());

  const QString sourceRoot =
      QDir(temporaryDirectory.path()).filePath(QStringLiteral("dpsim"));
  const QString buildDirectory =
      QDir(sourceRoot).filePath(QStringLiteral("build-import-test"));
  const QString importedSource =
      QDir(sourceRoot)
          .filePath(QStringLiteral("dpsim/examples/cxx/Imported/network.cpp"));
  const QString orphanSource =
      QDir(sourceRoot)
          .filePath(QStringLiteral("dpsim/examples/cxx/Imported/orphan.cpp"));
  const QString externalSource =
      QDir(temporaryDirectory.path())
          .filePath(QStringLiteral("external/network.cpp"));
  const QByteArray importedContents =
      QByteArrayLiteral("#include <dpsim/SystemTopology.h>\n"
                        "void imported() { topology.setSystem(); }\n");
  const QByteArray externalContents =
      QByteArrayLiteral("// selected external source\n"
                        "#include <dpsim/SystemTopology.h>\n"
                        "void external() { topology.setSystem(); }\n");

  QVERIFY(writeFile(importedSource, importedContents));
  QVERIFY(writeFile(
      QDir(QFileInfo(importedSource).absolutePath())
          .filePath(QStringLiteral("CMakeLists.txt")),
      QByteArrayLiteral("add_executable(Imported_network \"network.cpp\")\n")));
  QVERIFY(writeFile(orphanSource, importedContents));
  QVERIFY(writeFile(externalSource, externalContents));
  QVERIFY(
      writeFile(QDir(buildDirectory).filePath(QStringLiteral("CMakeCache.txt")),
                QStringLiteral("CMAKE_HOME_DIRECTORY:INTERNAL=%1\n"
                               "DPSIM_BUILD_EXAMPLES:BOOL=ON\n")
                    .arg(sourceRoot)
                    .toUtf8()));

  const GuiCppExampleImport::Result imported = GuiCppExampleImport::resolve(
      QUrl::fromLocalFile(importedSource), {}, sourceRoot);
  QVERIFY2(!imported.registration.isEmpty(), qPrintable(imported.errorMessage));
  QVERIFY(imported.templateId.startsWith(QStringLiteral("cpp-Imported_")));
  QVERIFY(!imported.readOnlySource);

  const GuiCppExampleImport::Result orphan = GuiCppExampleImport::resolve(
      QUrl::fromLocalFile(orphanSource), {}, sourceRoot);
  QVERIFY(orphan.registration.isEmpty());
  QVERIFY(orphan.readOnlySource);
  QCOMPARE(orphan.readOnlyConfiguration.value(QStringLiteral("cppSourceText"))
               .toString()
               .toUtf8(),
           importedContents);

  const GuiCppExampleImport::Result external = GuiCppExampleImport::resolve(
      QUrl::fromLocalFile(externalSource), {}, sourceRoot);
  QVERIFY2(external.errorTitle.isEmpty(), qPrintable(external.errorMessage));
  QVERIFY(external.registration.isEmpty());
  QVERIFY(external.readOnlySource);
  QCOMPARE(external.templateId, QStringLiteral("cpp-readonly"));
  QCOMPARE(external.readOnlyConfiguration.value(QStringLiteral("cppSourceText"))
               .toString()
               .toUtf8(),
           externalContents);
}

QTEST_GUILESS_MAIN(GuiCppExampleImportTests)
#include "GuiCppExampleImportTests.moc"
