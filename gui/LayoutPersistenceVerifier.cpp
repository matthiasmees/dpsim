#include "LayoutPersistenceVerifier.h"

#include "GuiController.h"
#include "GuiPaths.h"

#include <QFileInfo>
#include <QTemporaryDir>
#include <QTextStream>
#include <QUrl>
#include <QVariantList>

#include <cstdlib>
#include <exception>
#include <stdexcept>
#include <string>

int verifyLayoutPersistence() {
  try {
    QTemporaryDir temporary;
    if (!temporary.isValid())
      throw std::runtime_error("Could not create a layout test folder.");
    GuiController controller;
    controller.setTemplateId(QStringLiteral("ieee9-pf"));
    controller.autoLayout(QStringLiteral("Ignored legacy label"), 1600.0,
                          900.0);
    const QVariantMap before = controller.configuration();
    const QVariantMap expectedPositions =
        before.value(QStringLiteral("diagramPositions")).toMap();
    const QVariantMap expectedRoutes =
        before.value(QStringLiteral("diagramRoutes")).toMap();
    const QString projectPath =
        temporary.filePath(QStringLiteral("layout-roundtrip.sim"));
    if (expectedPositions.isEmpty() || expectedRoutes.isEmpty() ||
        before.value(QStringLiteral("diagramCanvasWidth")).toDouble() <= 0.0 ||
        before.value(QStringLiteral("diagramCanvasHeight")).toDouble() <= 0.0 ||
        !controller.saveCase(QUrl::fromLocalFile(projectPath)))
      throw std::runtime_error(
          "Auto Layout did not produce a saveable canvas diagram.");
    GuiController restored;
    if (!restored.loadCase(QUrl::fromLocalFile(projectPath)))
      throw std::runtime_error("Could not reopen the saved layout project.");
    const QVariantMap after = restored.configuration();
    if (restored.templateId() != QStringLiteral("ieee9-pf") ||
        after.value(QStringLiteral("layoutBuses")) !=
            before.value(QStringLiteral("layoutBuses")) ||
        after.value(QStringLiteral("diagramPositions")).toMap() !=
            expectedPositions ||
        after.value(QStringLiteral("diagramRoutes")).toMap() !=
            expectedRoutes ||
        after.value(QStringLiteral("diagramCanvasWidth")) !=
            before.value(QStringLiteral("diagramCanvasWidth")) ||
        after.value(QStringLiteral("diagramCanvasHeight")) !=
            before.value(QStringLiteral("diagramCanvasHeight")))
      throw std::runtime_error(
          "Saving and reopening changed the auto-layout geometry.");
    for (const int busCount : {9, 39, 118}) {
      const QString profilePath =
          GuiPaths::dataFile(QStringLiteral("demo-ieee%1.xml").arg(busCount));
      if (!QFileInfo::exists(profilePath))
        throw std::runtime_error(("Could not find the bundled IEEE" +
                                  std::to_string(busCount) + " CIM profile.")
                                     .c_str());
      GuiController imported;
      imported.importCimFiles(QVariantList{QUrl::fromLocalFile(profilePath)});
      imported.autoLayout(QStringLiteral("Ignored legacy label"), 1600.0,
                          900.0);
      const QVariantMap importedBefore = imported.configuration();
      const QString importedPath = temporary.filePath(
          QStringLiteral("ieee%1-layout-roundtrip.sim").arg(busCount));
      if (!imported.errorTitle().isEmpty() ||
          importedBefore.value(QStringLiteral("diagramPositions"))
              .toMap()
              .isEmpty() ||
          importedBefore.value(QStringLiteral("diagramRoutes"))
              .toMap()
              .isEmpty() ||
          !imported.saveCase(QUrl::fromLocalFile(importedPath)))
        throw std::runtime_error(("Could not save the imported IEEE" +
                                  std::to_string(busCount) + " auto layout.")
                                     .c_str());
      GuiController importedRestored;
      if (!importedRestored.loadCase(QUrl::fromLocalFile(importedPath)))
        throw std::runtime_error(("Could not reopen the imported IEEE" +
                                  std::to_string(busCount) + " layout project.")
                                     .c_str());
      const QVariantMap importedAfter = importedRestored.configuration();
      if (importedRestored.templateId() != QStringLiteral("cim-import") ||
          importedAfter.value(QStringLiteral("buses")) !=
              importedBefore.value(QStringLiteral("buses")) ||
          importedAfter.value(QStringLiteral("diagramPositions")) !=
              importedBefore.value(QStringLiteral("diagramPositions")) ||
          importedAfter.value(QStringLiteral("diagramRoutes")) !=
              importedBefore.value(QStringLiteral("diagramRoutes")) ||
          importedAfter.value(QStringLiteral("diagramCanvasWidth")) !=
              importedBefore.value(QStringLiteral("diagramCanvasWidth")) ||
          importedAfter.value(QStringLiteral("diagramCanvasHeight")) !=
              importedBefore.value(QStringLiteral("diagramCanvasHeight")))
        throw std::runtime_error(
            ("Imported IEEE" + std::to_string(busCount) +
             " auto-layout geometry changed across save/reopen.")
                .c_str());
    }
    QTextStream(stdout)
        << "Built-in IEEE9 and imported IEEE9/39/118 auto-layout positions, "
           "routes, canvas dimensions, and bus coordinates survived "
           "project save/reopen\n";
    return EXIT_SUCCESS;
  } catch (const std::exception &error) {
    QTextStream(stderr) << "Layout persistence verification failed: "
                        << error.what() << '\n';
    return EXIT_FAILURE;
  }
}
