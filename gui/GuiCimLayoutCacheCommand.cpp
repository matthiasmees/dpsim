// SPDX-License-Identifier: MPL-2.0

#include "GuiCimLayoutCacheCommand.h"

#include "GuiController.h"

#include <QCryptographicHash>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTextStream>
#include <QTimer>
#include <QUrl>

#include <cstdlib>
#include <exception>
#include <stdexcept>
#include <string>
#include <utility>

std::optional<int>
dispatchCimLayoutCacheCommands(const QStringList &arguments) {
  const int layoutCacheExportIndex =
      arguments.indexOf(QStringLiteral("--export-cim-layout-cache"));
  if (layoutCacheExportIndex >= 0) {
    try {
      if (arguments.size() < layoutCacheExportIndex + 3)
        throw std::runtime_error(
            "Provide a CIM profile path and an output JSON path.");
      const QString profilePath = arguments.at(layoutCacheExportIndex + 1);
      const QString outputPath = arguments.at(layoutCacheExportIndex + 2);
      GuiController cacheController;
      cacheController.importCimFiles(
          QVariantList{QUrl::fromLocalFile(profilePath)});
      if (!cacheController.errorTitle().isEmpty())
        throw std::runtime_error(cacheController.errorDetails().toStdString());
      cacheController.autoLayout(QStringLiteral("Grid-aware Graphviz"), 1600.0,
                                 900.0);
      if (!cacheController.errorTitle().isEmpty())
        throw std::runtime_error(cacheController.errorDetails().toStdString());
      const QVariantMap configuration = cacheController.configuration();
      QFile profile(profilePath);
      if (!profile.open(QIODevice::ReadOnly))
        throw std::runtime_error("Could not read the source CIM profile.");
      const QString profileHash =
          QString::fromLatin1(QCryptographicHash::hash(
                                  profile.readAll(), QCryptographicHash::Sha256)
                                  .toHex());
      const QJsonObject cache{
          {QStringLiteral("schemaVersion"), 1},
          {QStringLiteral("profileSha256"), profileHash},
          {QStringLiteral("buses"),
           QJsonArray::fromVariantList(
               configuration.value(QStringLiteral("buses")).toList())},
          {QStringLiteral("diagramPositions"),
           QJsonObject::fromVariantMap(
               configuration.value(QStringLiteral("diagramPositions"))
                   .toMap())},
          {QStringLiteral("diagramRoutes"),
           QJsonObject::fromVariantMap(
               configuration.value(QStringLiteral("diagramRoutes")).toMap())},
          {QStringLiteral("diagramCanvasWidth"),
           configuration.value(QStringLiteral("diagramCanvasWidth"))
               .toDouble()},
          {QStringLiteral("diagramCanvasHeight"),
           configuration.value(QStringLiteral("diagramCanvasHeight"))
               .toDouble()}};
      const QFileInfo outputInfo(outputPath);
      if (!QDir().mkpath(outputInfo.absolutePath()))
        throw std::runtime_error("Could not create the layout cache folder.");
      QFile output(outputPath);
      if (!output.open(QIODevice::WriteOnly | QIODevice::Truncate))
        throw std::runtime_error("Could not write the layout cache file.");
      output.write(QJsonDocument(cache).toJson(QJsonDocument::Indented));
      if (output.error() != QFileDevice::NoError)
        throw std::runtime_error("Writing the layout cache file failed.");
      QTextStream(stdout)
          << "Saved "
          << configuration.value(QStringLiteral("diagramPositions"))
                 .toMap()
                 .size()
          << " component positions and "
          << configuration.value(QStringLiteral("diagramRoutes")).toMap().size()
          << " routes to " << outputPath << '\n';
      return EXIT_SUCCESS;
    } catch (const std::exception &error) {
      QTextStream(stderr) << "CIM layout cache export failed: " << error.what()
                          << '\n';
      return EXIT_FAILURE;
    }
  }
  if (arguments.contains(QStringLiteral("--verify-cim-layout-cache"))) {
    try {
      for (const auto &demo : {std::pair{QStringLiteral("ieee9"), 9},
                               std::pair{QStringLiteral("ieee39"), 39},
                               std::pair{QStringLiteral("ieee118"), 118}}) {
        GuiController cachedController;
        QEventLoop importLoop;
        QObject::connect(&cachedController, &GuiController::cimImportingChanged,
                         &importLoop, [&cachedController, &importLoop]() {
                           if (!cachedController.cimImporting())
                             importLoop.quit();
                         });
        QTimer::singleShot(240000, &importLoop, &QEventLoop::quit);
        if (!cachedController.loadCimDemoAsync(demo.first))
          throw std::runtime_error("The built-in CIM demo did not start.");
        if (cachedController.cimImporting())
          importLoop.exec();
        if (cachedController.cimImporting())
          throw std::runtime_error("The built-in CIM demo did not finish.");
        const QVariantMap before = cachedController.configuration();
        const QVariantMap positions =
            before.value(QStringLiteral("diagramPositions")).toMap();
        const QVariantMap routes =
            before.value(QStringLiteral("diagramRoutes")).toMap();
        if (!cachedController.errorTitle().isEmpty() ||
            before.value(QStringLiteral("buses")).toList().size() !=
                demo.second ||
            positions.isEmpty() || routes.isEmpty() ||
            before.value(QStringLiteral("diagramCanvasWidth")).toDouble() <=
                0.0 ||
            before.value(QStringLiteral("diagramCanvasHeight")).toDouble() <=
                0.0)
          throw std::runtime_error(
              ("The built-in " + demo.first.toStdString() +
               " demo did not load its verified layout cache.")
                  .c_str());
        const QVariantList loads =
            before.value(QStringLiteral("loads")).toList();
        if (loads.isEmpty())
          throw std::runtime_error("The CIM demo has no movable load.");
        const QVariantMap load = loads.first().toMap();
        const QString loadId = load.value(QStringLiteral("id")).toString();
        const double movedX = 0.61;
        const double movedY = 0.62;
        cachedController.moveComponent(QStringLiteral("load"), loadId, movedX,
                                       movedY);
        const QVariantMap after = cachedController.configuration();
        const QVariantMap moved =
            after.value(QStringLiteral("diagramPositions"))
                .toMap()
                .value(loadId)
                .toMap();
        if (!qFuzzyCompare(moved.value(QStringLiteral("x")).toDouble(),
                           movedX) ||
            !qFuzzyCompare(moved.value(QStringLiteral("y")).toDouble(),
                           movedY) ||
            !after.value(QStringLiteral("diagramRoutes")).toMap().isEmpty() ||
            after.value(QStringLiteral("loads")).toList() != loads)
          throw std::runtime_error(
              ("Moving a component in " + demo.first.toStdString() +
               " did not update only its diagram position.")
                  .c_str());
      }
      QTextStream(stdout)
          << "Built-in IEEE9/39/118 opened with cached layouts; moving a load "
             "updated its diagram position and invalidated the affected "
             "routes\n";
      return EXIT_SUCCESS;
    } catch (const std::exception &error) {
      QTextStream(stderr) << "CIM layout cache verification failed: "
                          << error.what() << '\n';
      return EXIT_FAILURE;
    }
  }
  return std::nullopt;
}
