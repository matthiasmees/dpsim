// SPDX-License-Identifier: MPL-2.0

#include "CimCanvasVerifier.h"

#include "DpsimNetworkCaseSpec.h"
#include "DpsimTopologyLayout.h"
#include "GuiController.h"
#include "GuiQmlTestSupport.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QMetaObject>
#include <QQuickItem>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QSet>
#include <QTemporaryDir>
#include <QTextStream>
#include <QTimer>
#include <QUrl>
#include <QVariantMap>

#include <algorithm>
#include <array>
#include <cmath>
#include <exception>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
QQuickItem *findVisualItem(QQuickItem *parent, const QString &objectName) {
  if (!parent)
    return nullptr;
  if (parent->objectName() == objectName)
    return parent;
  for (QQuickItem *child : parent->childItems())
    if (QQuickItem *match = findVisualItem(child, objectName))
      return match;
  return nullptr;
}
} // namespace

namespace GuiCimCanvasVerifier {
int run(QObject *root, GuiController &controller,
        const QStringList &arguments) {
  try {
    QObject *geometryState =
        root ? root->property("canvasGeometryState").value<QObject *>()
             : nullptr;
    QObject *selectionState =
        root ? root->property("canvasSelectionState").value<QObject *>()
             : nullptr;
    QObject *propertiesEditorState =
        root ? root->property("propertiesEditorState").value<QObject *>()
             : nullptr;
    QObject *viewportState =
        root ? root->property("canvasViewportState").value<QObject *>()
             : nullptr;
    QObject *scheduledEventsState =
        root ? root->property("scheduledEventsState").value<QObject *>()
             : nullptr;
    const bool expectIncompleteProfileGuidance =
        arguments.contains(QStringLiteral("--expect-incomplete-cim-guidance"));
    struct SymbolStyleRestore {
      GuiController &controller;
      QString original;
      ~SymbolStyleRestore() { controller.setSymbolStyle(original); }
    } restoreSymbolStyle{controller, controller.symbolStyle()};
    controller.setSymbolStyle(QStringLiteral("IEC"));
    const int flagIndex =
        arguments.indexOf(QStringLiteral("--verify-cim-canvas"));
    QVariantList files;
    bool archiveInput = false;
    for (int i = flagIndex + 1; i < arguments.size(); ++i) {
      if (arguments[i].startsWith(QLatin1Char('-')))
        break;
      files.push_back(QUrl::fromLocalFile(arguments[i]));
      archiveInput = archiveInput ||
                     arguments[i].endsWith(QStringLiteral(".zip"),
                                           Qt::CaseInsensitive);
    }
    if (files.isEmpty())
      throw std::runtime_error(
          "Pass a CIM/CGMES profile or archive to this canvas check.");
    QEventLoop importLoop;
    QObject::connect(&controller, &GuiController::cimImportingChanged,
                     &importLoop, [&controller, &importLoop]() {
                       if (!controller.cimImporting())
                         importLoop.quit();
                     });
    QTimer::singleShot(240000, &importLoop, &QEventLoop::quit);
    controller.importCimFilesAsync(files);
    if (controller.cimImporting())
      importLoop.exec();
    if (controller.cimImporting())
      throw std::runtime_error("CIM canvas import did not finish in time.");
    if (!controller.errorTitle().isEmpty())
      throw std::runtime_error(controller.errorDetails().toStdString());
    const QVariantMap importedLayout = DpsimTopologyLayout{}.renderLayout(
        QStringLiteral("cim-import"), controller.configuration(),
        QStringLiteral("Grid-aware Graphviz"), 1600.0, 900.0);
    if (importedLayout.value(QStringLiteral("positions")).toMap().isEmpty())
      throw std::runtime_error(
          "The imported CIM layout produced no positions.");
    {
      const QVariantMap positions =
          importedLayout.value(QStringLiteral("positions")).toMap();
      const QVariantMap routes =
          importedLayout.value(QStringLiteral("routes")).toMap();
      const double width =
          importedLayout.value(QStringLiteral("canvasWidth")).toDouble();
      const double height =
          importedLayout.value(QStringLiteral("canvasHeight")).toDouble();
      for (auto route = routes.cbegin(); route != routes.cend(); ++route) {
        const QString busId = route.key().section(QLatin1Char('|'), 1);
        const QVariantMap bus =
            positions.value(QStringLiteral("bus:") + busId).toMap();
        const QVariantList points = route.value().toList();
        if (bus.isEmpty() || points.isEmpty())
          throw std::runtime_error(
              "An IEC route is missing its bus or port anchor.");
        const QVariantMap anchor = points.front().toMap();
        const QVariantMap escape =
            points.size() > 1 ? points[1].toMap() : QVariantMap{};
        const double dx = (anchor.value(QStringLiteral("x")).toDouble() -
                           bus.value(QStringLiteral("x")).toDouble()) *
                          width;
        const double dy = (anchor.value(QStringLiteral("y")).toDouble() -
                           bus.value(QStringLiteral("y")).toDouble()) *
                          height;
        const bool verticalBus =
            qRound(bus.value(QStringLiteral("rotationDeg")).toDouble()) % 180 !=
            0;
        const bool midpointPort =
            verticalBus
                ? std::abs(std::abs(dx) - 4.0) < 1e-5 && std::abs(dy) < 1e-5
                : std::abs(dx) < 1e-5 && std::abs(std::abs(dy) - 4.0) < 1e-5;
        if (!midpointPort)
          throw std::runtime_error(
              "An IEC route misses the midpoint connector on its busbar.");
        const double escapeDx = (escape.value(QStringLiteral("x")).toDouble() -
                                 anchor.value(QStringLiteral("x")).toDouble()) *
                                width;
        const double escapeDy = (escape.value(QStringLiteral("y")).toDouble() -
                                 anchor.value(QStringLiteral("y")).toDouble()) *
                                height;
        const bool exitsLongEdge =
            verticalBus ? std::abs(escapeDy) < 1e-5 && escapeDx * dx > 1e-5
                        : std::abs(escapeDx) < 1e-5 && escapeDy * dy > 1e-5;
        if (!exitsLongEdge)
          throw std::runtime_error("An IEC route does not leave its busbar "
                                   "through the selected long edge.");
      }
    }
    const QVariantMap repeatedImportedLayout =
        DpsimTopologyLayout{}.renderLayout(
            QStringLiteral("cim-import"), controller.configuration(),
            QStringLiteral("Grid-aware Graphviz"), 1600.0, 900.0);
    for (const QString &field :
         {QStringLiteral("positions"), QStringLiteral("routes"),
          QStringLiteral("canvasWidth"), QStringLiteral("canvasHeight")})
      if (repeatedImportedLayout.value(field) != importedLayout.value(field))
        throw std::runtime_error(("Repeated CIM auto layout changed " +
                                  field.toStdString() + " for identical input.")
                                     .c_str());
    QCoreApplication::processEvents();
    QVariantMap settledConfiguration = controller.configuration();
    QElapsedTimer configurationQuietTime;
    QElapsedTimer configurationSettleDeadline;
    configurationQuietTime.start();
    configurationSettleDeadline.start();
    QEventLoop configurationSettleLoop;
    QTimer configurationSettleTimer;
    configurationSettleTimer.setInterval(20);
    QObject::connect(
        &configurationSettleTimer, &QTimer::timeout, &configurationSettleLoop,
        [&]() {
          const QVariantMap latest = controller.configuration();
          if (latest != settledConfiguration) {
            settledConfiguration = latest;
            configurationQuietTime.restart();
          }
          const bool layoutReady =
              !controller.layouting() &&
              !latest.value(QStringLiteral("diagramPositions"))
                   .toMap()
                   .isEmpty();
          if ((layoutReady && configurationQuietTime.elapsed() >= 250) ||
              configurationSettleDeadline.elapsed() >= 30000)
            configurationSettleLoop.quit();
        });
    configurationSettleTimer.start();
    configurationSettleLoop.exec();
    configurationSettleTimer.stop();
    if (controller.layouting() || controller.configuration()
                                      .value(QStringLiteral("diagramPositions"))
                                      .toMap()
                                      .isEmpty())
      throw std::runtime_error(
          "The imported CIM Qt canvas did not finish its auto layout.");

    QVariantList buses;
    QVariantList blocks;
    if (!GuiQmlTestSupport::readNetworkDocumentSnapshot(
            root, "diagramBusesSnapshot", &buses) ||
        !GuiQmlTestSupport::readNetworkDocumentSnapshot(
            root, "componentBlocksSnapshot", &blocks))
      throw std::runtime_error("Could not read the network document snapshot.");
    if (archiveInput) {
      const QVariantMap configuration = controller.configuration();
      const QVariantList modelBuses =
          configuration.value(QStringLiteral("buses")).toList();
      const qsizetype expectedBlocks =
          configuration.value(QStringLiteral("lines")).toList().size() +
          configuration.value(QStringLiteral("transformers")).toList().size() +
          configuration.value(QStringLiteral("loads")).toList().size() +
          configuration.value(QStringLiteral("generators")).toList().size() +
          configuration.value(QStringLiteral("shunts")).toList().size() +
          (configuration.value(QStringLiteral("sourceBus")).toString().isEmpty()
               ? 0
               : 1);
      if (buses.size() != modelBuses.size() ||
          blocks.size() != expectedBlocks)
        throw std::runtime_error(
            "The CIM archive canvas does not display all imported buses and "
            "equipment.");
      QTextStream(stdout) << "CIM archive canvas: " << buses.size()
                          << " buses and " << blocks.size()
                          << " equipment blocks displayed; topology layout "
                             "and routes passed\n";
      return EXIT_SUCCESS;
    }
    const int captureIndex =
        arguments.indexOf(QStringLiteral("--capture-cim-canvas"));
    if (captureIndex >= 0) {
      if (captureIndex + 1 >= arguments.size())
        throw std::runtime_error(
            "--capture-cim-canvas requires an output image path.");
      auto *window = qobject_cast<QQuickWindow *>(root);
      if (window)
        window->resize(1920, 1080);
      QCoreApplication::processEvents(QEventLoop::AllEvents, 300);
      QMetaObject::invokeMethod(viewportState, "applyCanvasViewFit");
      QElapsedTimer loaderDeadline;
      loaderDeadline.start();
      const qsizetype expectedSymbols = buses.size() + blocks.size();
      bool allOverviewSymbolsReady = expectedSymbols == 0;
      qsizetype overviewSymbolCount = 0;
      qsizetype overviewReadyCount = 0;
      qsizetype overviewLoadingCount = 0;
      qsizetype overviewErrorCount = 0;
      while (loaderDeadline.elapsed() < 10000) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
        overviewSymbolCount = 0;
        overviewReadyCount = 0;
        overviewLoadingCount = 0;
        overviewErrorCount = 0;
        std::function<void(QQuickItem *)> inspectOverviewImages =
            [&](QQuickItem *parent) {
              for (QQuickItem *item : parent->childItems()) {
                const QString source =
                    item->property("source").toUrl().toString();
                if (source.startsWith(
                        QStringLiteral("image://dpsim-symbols/"))) {
                  ++overviewSymbolCount;
                  const int status = item->property("status").toInt();
                  if (status == 1)
                    ++overviewReadyCount;
                  else if (status == 2)
                    ++overviewLoadingCount;
                  else if (status == 3)
                    ++overviewErrorCount;
                }
                inspectOverviewImages(item);
              }
            };
        if (auto *window = qobject_cast<QQuickWindow *>(root))
          inspectOverviewImages(window->contentItem());
        if (overviewSymbolCount >= expectedSymbols &&
            overviewReadyCount == overviewSymbolCount) {
          allOverviewSymbolsReady = true;
          break;
        }
        QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
      }
      if (!allOverviewSymbolsReady)
        QTextStream(stderr)
            << "Large-network symbol capture after " << loaderDeadline.elapsed()
            << " ms: " << overviewReadyCount << "/" << overviewSymbolCount
            << " images ready (expected " << expectedSymbols << ", loading "
            << overviewLoadingCount << ", errors " << overviewErrorCount
            << ").\n";
      const QImage capture = window ? window->grabWindow() : QImage{};
      if (capture.isNull() || !capture.save(arguments[captureIndex + 1]))
        throw std::runtime_error(
            "Could not capture the imported CIM canvas window.");
    }
    const bool largeNetworkView =
        root->property("largeNetworkViewCached").toBool();
    const QVariantMap configuration = controller.configuration();
    QObject *canvas =
        root->findChild<QObject *>(QStringLiteral("networkCanvas"));
    const QVariantList modelBuses =
        configuration.value(QStringLiteral("buses")).toList();
    const QVariantList lines =
        configuration.value(QStringLiteral("lines")).toList();
    const QVariantList transformers =
        configuration.value(QStringLiteral("transformers")).toList();
    const QVariantList loads =
        configuration.value(QStringLiteral("loads")).toList();
    const QVariantList generators =
        configuration.value(QStringLiteral("generators")).toList();
    const QVariantList shunts =
        configuration.value(QStringLiteral("shunts")).toList();
    const double layoutWidth =
        configuration.value(QStringLiteral("diagramCanvasWidth")).toDouble();
    const double layoutHeight =
        configuration.value(QStringLiteral("diagramCanvasHeight")).toDouble();
    QMap<QString, QVariantMap> positionedBuses;
    QMap<QString, std::array<double, 3>> busAxisEvidence;
    for (const QVariant &value : modelBuses) {
      const QVariantMap bus = value.toMap();
      const QString id = bus.value(QStringLiteral("id")).toString();
      if (!id.isEmpty())
        positionedBuses.insert(id, bus);
    }
    QMap<QString, QVariantMap> orientationComponents;
    const auto collectOrientationComponents = [&orientationComponents](
                                                  const QVariantList &items) {
      for (const QVariant &value : items) {
        QVariantMap item = value.toMap();
        const QVariantList connections =
            item.value(QStringLiteral("connections")).toList();
        if (item.value(QStringLiteral("from")).toString().isEmpty() &&
            connections.size() > 1)
          item.insert(QStringLiteral("from"), connections[0].toString());
        if (item.value(QStringLiteral("to")).toString().isEmpty() &&
            connections.size() > 1)
          item.insert(QStringLiteral("to"), connections[1].toString());
        if (item.value(QStringLiteral("bus")).toString().isEmpty() &&
            connections.size() == 1)
          item.insert(QStringLiteral("bus"), connections.front().toString());
        const QString id = item.value(QStringLiteral("id")).toString();
        if (!id.isEmpty())
          orientationComponents.insert(id, item);
      }
    };
    for (const QString &key :
         {QStringLiteral("baseComponents"), QStringLiteral("emt3Components"),
          QStringLiteral("lines"), QStringLiteral("transformers"),
          QStringLiteral("extraLines"), QStringLiteral("extraTransformers")})
      collectOrientationComponents(configuration.value(key).toList());
    for (const QVariantMap &branch : orientationComponents) {
      const QString kind = branch.value(QStringLiteral("kind")).toString();
      if (!branch.value(QStringLiteral("bus")).toString().isEmpty() ||
          kind == QStringLiteral("load") ||
          kind == QStringLiteral("generator") ||
          kind == QStringLiteral("source"))
        continue;
      const QString fromId = branch.value(QStringLiteral("from")).toString();
      const QString toId = branch.value(QStringLiteral("to")).toString();
      if (!positionedBuses.contains(fromId) || !positionedBuses.contains(toId))
        continue;
      const QVariantMap from = positionedBuses.value(fromId);
      const QVariantMap to = positionedBuses.value(toId);
      const double dx = (to.value(QStringLiteral("x")).toDouble() -
                         from.value(QStringLiteral("x")).toDouble()) *
                        layoutWidth;
      const double dy = (to.value(QStringLiteral("y")).toDouble() -
                         from.value(QStringLiteral("y")).toDouble()) *
                        layoutHeight;
      for (const QString &busId : {fromId, toId}) {
        auto &axis = busAxisEvidence[busId];
        axis[0] += dx * dx;
        axis[1] += dx * dy;
        axis[2] += dy * dy;
      }
    }
    for (auto bus = positionedBuses.cbegin(); bus != positionedBuses.cend();
         ++bus) {
      if (!busAxisEvidence.contains(bus.key()))
        continue;
      const auto axis = busAxisEvidence.value(bus.key());
      const double angle = 0.5 * std::atan2(2.0 * axis[1], axis[0] - axis[2]);
      const bool branchHorizontal =
          std::abs(std::cos(angle)) >= std::abs(std::sin(angle));
      const int expectedRotation = branchHorizontal ? 90 : 0;
      if (std::abs(bus.value().value(QStringLiteral("rotationDeg")).toInt()) %
              180 !=
          expectedRotation)
        throw std::runtime_error(
            ("Busbar orientation mismatch at " + bus.key().toStdString() +
             " (actual=" +
             std::to_string(
                 bus.value().value(QStringLiteral("rotationDeg")).toInt()) +
             ", expected=" + std::to_string(expectedRotation) + ", xx=" +
             std::to_string(axis[0]) + ", xy=" + std::to_string(axis[1]) +
             ", yy=" + std::to_string(axis[2]) + ")."));
    }
    if (!generators.isEmpty()) {
      const QString generatorId =
          generators.first().toMap().value(QStringLiteral("id")).toString();
      for (const QString &dynamicMode :
           {QStringLiteral("DP"), QStringLiteral("EMT")}) {
        controller.setMode(dynamicMode);
        QVariant targetsValue;
        if (!QMetaObject::invokeMethod(
                scheduledEventsState, "eventTargets",
                Q_RETURN_ARG(QVariant, targetsValue),
                Q_ARG(QVariant, QVariant(QStringLiteral("setpoint")))))
          throw std::runtime_error(
              "Could not query imported CIM event targets.");
        const QVariantList targets = targetsValue.toList();
        const bool generatorAvailable = std::any_of(
            targets.cbegin(), targets.cend(),
            [&generatorId](const QVariant &targetValue) {
              const QVariantMap target = targetValue.toMap();
              return target.value(QStringLiteral("id")) == generatorId &&
                     target.value(QStringLiteral("kind")) ==
                         QStringLiteral("generator");
            });
        if (!generatorAvailable)
          throw std::runtime_error(
              ("Imported CIM " + dynamicMode.toStdString() +
               " event menu does not expose its SSN synchronous generator.")
                  .c_str());
      }
      controller.setMode(QStringLiteral("PF"));
    }
    if (modelBuses.size() > 40 && !largeNetworkView)
      throw std::runtime_error(
          "The imported CIM network did not activate the large-network "
          "canvas above 40 buses.");
    const qsizetype slackSource =
        configuration.value(QStringLiteral("sourceBus")).toString().isEmpty()
            ? 0
            : 1;
    const qsizetype expectedBlocks = lines.size() + transformers.size() +
                                     loads.size() + generators.size() +
                                     shunts.size() + slackSource;
    if (!canvas ||
        (largeNetworkView &&
         (canvas->property("overviewBusCount").toInt() != modelBuses.size() ||
          canvas->property("overviewComponentCount").toInt() !=
              expectedBlocks)) ||
        buses.size() != modelBuses.size() || blocks.size() != expectedBlocks)
      throw std::runtime_error(
          QStringLiteral(
              "CIM canvas mapping counts differ (canvas buses/components "
              "%1/%2, QML buses %3/%4, blocks %5/%6).")
              .arg(canvas ? canvas->property("overviewBusCount").toInt() : -1)
              .arg(canvas ? canvas->property("overviewComponentCount").toInt()
                          : -1)
              .arg(buses.size())
              .arg(modelBuses.size())
              .arg(blocks.size())
              .arg(expectedBlocks)
              .toStdString());

    QSet<QString> busIds;
    for (const QVariant &busValue : buses) {
      const QVariantMap bus = busValue.toMap();
      const QString id = bus.value(QStringLiteral("id")).toString();
      if (id.isEmpty() || busIds.contains(id))
        throw std::runtime_error(
            "The CIM canvas contains a missing or duplicate bus identifier.");
      busIds.insert(id);
    }
    QSet<QString> blockIds;
    QMap<QString, int> artworkCounts;
    int mappedGenerators = 0;
    for (const QVariant &blockValue : blocks) {
      const QVariantMap block = blockValue.toMap();
      const QString id = block.value(QStringLiteral("id")).toString();
      const QString kind = block.value(QStringLiteral("kind")).toString();
      const QString symbolKind =
          block.value(QStringLiteral("symbolKind")).toString();
      const QString title = block.value(QStringLiteral("title")).toString();
      if (id.isEmpty() || blockIds.contains(id))
        throw std::runtime_error("The CIM canvas contains a missing or "
                                 "duplicate component identifier.");
      blockIds.insert(id);
      if (symbolKind == QStringLiteral("generator") ||
          kind.contains(QStringLiteral("generator"), Qt::CaseInsensitive) ||
          title.contains(QStringLiteral("generator"), Qt::CaseInsensitive))
        ++mappedGenerators;
      if (!block.value(QStringLiteral("bus")).toString().isEmpty() &&
          !busIds.contains(block.value(QStringLiteral("bus")).toString()))
        throw std::runtime_error(("CIM canvas device " + id.toStdString() +
                                  " references an unknown bus.")
                                     .c_str());
      for (const QString &terminal :
           {block.value(QStringLiteral("from")).toString(),
            block.value(QStringLiteral("to")).toString()})
        if (!terminal.isEmpty() && !busIds.contains(terminal))
          throw std::runtime_error(("CIM canvas branch " + id.toStdString() +
                                    " references an unknown terminal bus.")
                                       .c_str());
      QVariant symbol;
      if (!QMetaObject::invokeMethod(geometryState, "componentArtworkName",
                                     Q_RETURN_ARG(QVariant, symbol),
                                     Q_ARG(QVariant, QVariant(kind)),
                                     Q_ARG(QVariant, QVariant(title)),
                                     Q_ARG(QVariant, QVariant(symbolKind))) ||
          symbol.toString().isEmpty())
        throw std::runtime_error(("CIM canvas component " + id.toStdString() +
                                  " has no IEC artwork for kind " +
                                  kind.toStdString() + ".")
                                     .c_str());
      artworkCounts.insert(symbol.toString(),
                           artworkCounts.value(symbol.toString()) + 1);
    }
    if (mappedGenerators != generators.size())
      throw std::runtime_error(
          "Imported generators must use generator artwork even when their "
          "CIM names are generic.");
    const QList<QPair<QString, bool>> expectedArtwork{
        {QStringLiteral("line"), !lines.isEmpty()},
        {QStringLiteral("transformer"), !transformers.isEmpty()},
        {QStringLiteral("load"), !loads.isEmpty()},
        {QStringLiteral("generator"), !generators.isEmpty()}};
    for (const auto &[requiredArtwork, required] : expectedArtwork)
      if (required && artworkCounts.value(requiredArtwork) == 0)
        throw std::runtime_error(("The imported CIM canvas is missing " +
                                  requiredArtwork.toStdString() + " artwork.")
                                     .c_str());

    if (root->findChild<QObject *>(QStringLiteral("parameterTableDock")))
      throw std::runtime_error(
          "The parameter overview window was created during app startup.");
    QObject *parameterTableState =
        root->property("parameterTableState").value<QObject *>();
    if (!parameterTableState)
      throw std::runtime_error("The parameter table state is unavailable.");
    parameterTableState->setProperty("windowVisible", true);
    parameterTableState->setProperty("tabIndex", 0);
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    auto *overviewWindow = qobject_cast<QQuickWindow *>(
        root->findChild<QObject *>(QStringLiteral("parameterTableDock")));
    QVariant parameterRowsValue;
    if (!QMetaObject::invokeMethod(parameterTableState, "allParameterTableRows",
                                   Q_RETURN_ARG(QVariant, parameterRowsValue)))
      throw std::runtime_error("Could not read parameter table rows.");
    const QVariantList parameterRows = parameterRowsValue.toList();
    const QStringList overviewCategories{
        QStringLiteral("Buses"),      QStringLiteral("Transformers"),
        QStringLiteral("Lines"),      QStringLiteral("Loads"),
        QStringLiteral("Generators"), QStringLiteral("Converters"),
        QStringLiteral("Switches"),   QStringLiteral("Other")};
    QMap<QString, qsizetype> parameterCategoryCounts;
    bool readableParameterNames = !parameterRows.isEmpty();
    bool readableConnections = true;
    bool parameterUnitsPresent = true;
    QVariantMap firstNamedRow;
    QVariantMap firstEditableParameter;
    for (const QVariant &rowValue : parameterRows) {
      const QVariantMap row = rowValue.toMap();
      const QString name = row.value(QStringLiteral("name")).toString();
      const QString id = row.value(QStringLiteral("id")).toString();
      const int categoryIndex = row.value(QStringLiteral("category")).toInt();
      const QString category = overviewCategories.value(categoryIndex);
      const QString connected =
          row.value(QStringLiteral("connected")).toString();
      readableParameterNames =
          readableParameterNames && !name.trimmed().isEmpty() &&
          !QRegularExpression(QStringLiteral("^[0-9a-f-]{30,}$"),
                              QRegularExpression::CaseInsensitiveOption)
               .match(name)
               .hasMatch();
      readableConnections =
          readableConnections &&
          !QRegularExpression(QStringLiteral("^[0-9a-f-]{30,}$"),
                              QRegularExpression::CaseInsensitiveOption)
               .match(connected)
               .hasMatch();
      if (firstNamedRow.isEmpty() && !id.isEmpty() && !name.isEmpty())
        firstNamedRow = row;
      parameterCategoryCounts[category]++;
      const QVariantList editable =
          row.value(QStringLiteral("editable")).toList();
      for (const QVariant &parameterValue : editable) {
        const QVariantMap parameter = parameterValue.toMap();
        const QString label =
            parameter.value(QStringLiteral("label")).toString();
        parameterUnitsPresent =
            parameterUnitsPresent && !label.trimmed().isEmpty();
        if (firstEditableParameter.isEmpty() && !label.isEmpty()) {
          firstEditableParameter = parameter;
          firstEditableParameter.insert(QStringLiteral("id"), id);
          firstEditableParameter.insert(QStringLiteral("category"), category);
        }
      }
    }
    const bool parameterOverviewWindowReady =
        overviewWindow &&
        overviewWindow != qobject_cast<QQuickWindow *>(root) &&
        overviewWindow->isVisible() &&
        overviewWindow->visibility() == QWindow::Maximized &&
        overviewWindow->width() >= 600 && overviewWindow->height() >= 500 &&
        parameterCategoryCounts.value(QStringLiteral("Buses")) ==
            modelBuses.size() &&
        parameterCategoryCounts.value(QStringLiteral("Lines")) ==
            lines.size() + shunts.size() &&
        parameterCategoryCounts.value(QStringLiteral("Transformers")) ==
            transformers.size() &&
        parameterCategoryCounts.value(QStringLiteral("Loads")) ==
            loads.size() &&
        parameterCategoryCounts.value(QStringLiteral("Generators")) ==
            generators.size() &&
        readableParameterNames && readableConnections && parameterUnitsPresent;
    bool fullNameTooltip = false;
    bool fullParameterTooltip = false;
    QQuickItem *valueEditor = nullptr;
    QQuickItem *columnLabel = nullptr;
    if (overviewWindow && !firstNamedRow.isEmpty()) {
      const QString rowId =
          firstNamedRow.value(QStringLiteral("id")).toString();
      const QString name =
          firstNamedRow.value(QStringLiteral("name")).toString();
      QQuickItem *nameEditor =
          findVisualItem(overviewWindow->contentItem(),
                         QStringLiteral("parameterTableName_%1").arg(rowId));
      if (nameEditor) {
        fullNameTooltip =
            nameEditor->property("fullNameTooltipText").toString() == name;
      }
    }
    if (overviewWindow && !firstEditableParameter.isEmpty()) {
      const QString category =
          firstEditableParameter.value(QStringLiteral("category")).toString();
      const int tabIndex = overviewCategories.indexOf(category);
      parameterTableState->setProperty("tabIndex", tabIndex);
      const QString rowId =
          firstEditableParameter.value(QStringLiteral("id")).toString();
      // The parameter table uses a virtualized list, so filter to the row
      // under test before inspecting its editor and exact-value tooltip.
      parameterTableState->setProperty("search", rowId);
      QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
      const QString key =
          firstEditableParameter.value(QStringLiteral("key")).toString();
      valueEditor = findVisualItem(
          overviewWindow->contentItem(),
          QStringLiteral("parameterTableValue_%1_%2").arg(rowId, key));
      columnLabel = findVisualItem(
          overviewWindow->contentItem(),
          QStringLiteral("parameterTableColumnLabel_%1").arg(key));
      if (valueEditor && columnLabel) {
        const QString tooltipText =
            valueEditor->property("fullValueTooltipText").toString();
        fullParameterTooltip =
            tooltipText.startsWith(columnLabel->property("text").toString() +
                                   QStringLiteral(": ")) &&
            tooltipText.contains(QStringLiteral("[exact: ")) &&
            tooltipText.endsWith(QLatin1Char(']'));
      }
    }
    if (!parameterOverviewWindowReady || !fullNameTooltip ||
        !fullParameterTooltip)
      throw std::runtime_error(
          QStringLiteral("CIM Parameter Overview readability failed "
                         "(window/categories/names/connections/units=%1, "
                         "full-name tooltip=%2, value+unit tooltip=%3).")
              .arg(parameterOverviewWindowReady)
              .arg(fullNameTooltip)
              .arg(fullParameterTooltip)
              .toStdString());

    const auto propertyRowsExposeEditableKeys =
        [selectionState, propertiesEditorState](const QVariantMap &component,
                                                const QStringList &keys) {
          if (!QMetaObject::invokeMethod(selectionState, "selectComponent",
                                         Q_ARG(QVariant, QVariant(component))))
            return false;
          QVariant rowsValue;
          if (!QMetaObject::invokeMethod(propertiesEditorState,
                                         "selectedParameterRows",
                                         Q_RETURN_ARG(QVariant, rowsValue)))
            return false;
          const QVariantList rows = rowsValue.toList();
          for (const QString &key : keys) {
            const bool found = std::any_of(
                rows.cbegin(), rows.cend(), [&key](const QVariant &entry) {
                  const QVariantMap row = entry.toMap();
                  return row.value(QStringLiteral("key")).toString() == key &&
                         row.value(QStringLiteral("editable")).toBool();
                });
            if (!found)
              return false;
          }
          return true;
        };
    const auto applyThroughPropertiesEditor =
        [&controller](const QVariantMap &component, const QString &key,
                      double value) {
          return controller.setComponentValue(
              component.value(QStringLiteral("kind")).toString(),
              component.value(QStringLiteral("id")).toString(), key, value);
        };

    const auto sourceBlock =
        std::find_if(blocks.cbegin(), blocks.cend(), [](const QVariant &entry) {
          const QVariantMap component = entry.toMap();
          return component.value(QStringLiteral("id")).toString() ==
                     QStringLiteral("source") &&
                 component.value(QStringLiteral("kind")).toString() ==
                     QStringLiteral("source");
        });
    if (sourceBlock == blocks.cend() ||
        !propertyRowsExposeEditableKeys(
            sourceBlock->toMap(), {QStringLiteral("sourceVoltageKv"),
                                   QStringLiteral("sourceResistanceOhm")}))
      throw std::runtime_error(
          "The imported CIM grid source must expose its voltage and source "
          "resistance as editable properties.");
    const double originalSourceVoltageKv =
        controller.configuration()
            .value(QStringLiteral("sourceVoltageKv"))
            .toDouble();
    const double editedSourceVoltageKv = originalSourceVoltageKv * 1.001;
    if (!applyThroughPropertiesEditor(sourceBlock->toMap(),
                                      QStringLiteral("sourceVoltageKv"),
                                      editedSourceVoltageKv))
      throw std::runtime_error(
          "The imported CIM source editor rejected a voltage update.");
    GuiNetworkCase::CaseSpec editedSourceCase =
        GuiNetworkCase::parse(controller.configuration());
    if (std::abs(editedSourceCase.voltage - editedSourceVoltageKv * 1000.0) >
        1e-8)
      throw std::runtime_error(
          "The imported CIM source voltage edit did not reach the shared "
          "simulation case.");
    const double originalSourceResistance =
        controller.configuration()
            .value(QStringLiteral("sourceResistanceOhm"), 0.001)
            .toDouble();
    const double editedSourceResistance = originalSourceResistance * 1.1;
    if (!applyThroughPropertiesEditor(sourceBlock->toMap(),
                                      QStringLiteral("sourceResistanceOhm"),
                                      editedSourceResistance))
      throw std::runtime_error(
          "The imported CIM source editor rejected a resistance update.");
    editedSourceCase = GuiNetworkCase::parse(controller.configuration());
    if (std::abs(editedSourceCase.sourceResistance - editedSourceResistance) >
            1e-12 ||
        !controller.setComponentValue(
            QStringLiteral("source"), QStringLiteral("source"),
            QStringLiteral("sourceVoltageKv"), originalSourceVoltageKv) ||
        !controller.setComponentValue(
            QStringLiteral("source"), QStringLiteral("source"),
            QStringLiteral("sourceResistanceOhm"), originalSourceResistance))
      throw std::runtime_error(
          "Imported CIM source resistance did not reach the shared case or "
          "its original values could not be restored.");

    if (!loads.isEmpty()) {
      const QVariantMap editedLoad = loads.front().toMap();
      const QString loadId = editedLoad.value(QStringLiteral("id")).toString();
      const auto loadBlock = std::find_if(
          blocks.cbegin(), blocks.cend(), [&loadId](const QVariant &entry) {
            return entry.toMap().value(QStringLiteral("id")).toString() ==
                   loadId;
          });
      if (loadBlock == blocks.cend() ||
          !propertyRowsExposeEditableKeys(
              loadBlock->toMap(), {QStringLiteral("activePowerKw"),
                                   QStringLiteral("reactivePowerKvar")}))
        throw std::runtime_error(
            "Imported CIM loads must expose their supported P/Q parameters "
            "as editable properties.");
      if (!applyThroughPropertiesEditor(
              loadBlock->toMap(), QStringLiteral("reactivePowerKvar"), -0.001))
        throw std::runtime_error(
            "The CIM load editor rejected a signed reactive-power update.");
      const GuiNetworkCase::CaseSpec editedCase =
          GuiNetworkCase::parse(controller.configuration());
      const auto parsedLoad =
          std::find_if(editedCase.loads.cbegin(), editedCase.loads.cend(),
                       [&loadId](const GuiNetworkCase::LoadSpec &value) {
                         return value.id == loadId;
                       });
      if (parsedLoad == editedCase.loads.cend() ||
          std::abs(parsedLoad->reactivePower + 1.0) > 1e-9)
        throw std::runtime_error(
            "The imported CIM load edit did not reach the shared simulation "
            "case model.");
    }

    if (!generators.isEmpty()) {
      const QVariantMap editedGenerator = generators.front().toMap();
      const QString generatorId =
          editedGenerator.value(QStringLiteral("id")).toString();
      const auto generatorBlock = std::find_if(
          blocks.cbegin(), blocks.cend(),
          [&generatorId](const QVariant &entry) {
            return entry.toMap().value(QStringLiteral("id")).toString() ==
                   generatorId;
          });
      const QStringList generatorKeys{
          QStringLiteral("activePowerW"), QStringLiteral("reactivePowerVar"),
          QStringLiteral("ratedPowerVA"), QStringLiteral("voltageV")};
      if (generatorBlock == blocks.cend() ||
          !propertyRowsExposeEditableKeys(generatorBlock->toMap(),
                                          generatorKeys))
        throw std::runtime_error(
            "Imported CIM generators must expose their supported setpoints "
            "as editable properties.");
      if (!applyThroughPropertiesEditor(generatorBlock->toMap(),
                                        QStringLiteral("reactivePowerVar"),
                                        -0.001))
        throw std::runtime_error(
            "The CIM generator editor rejected a signed reactive-power "
            "update.");
      const GuiNetworkCase::CaseSpec editedCase =
          GuiNetworkCase::parse(controller.configuration());
      const auto parsedGenerator = std::find_if(
          editedCase.generators.cbegin(), editedCase.generators.cend(),
          [&generatorId](const GuiNetworkCase::GeneratorSpec &value) {
            return value.id == generatorId;
          });
      if (parsedGenerator == editedCase.generators.cend() ||
          std::abs(parsedGenerator->reactivePower + 0.001) > 1e-12)
        throw std::runtime_error(
            "The imported CIM generator edit did not reach the shared "
            "simulation case model.");
    }

    if (!lines.isEmpty()) {
      const QVariantMap editedLine = lines.front().toMap();
      const QString lineId = editedLine.value(QStringLiteral("id")).toString();
      const auto lineBlock = std::find_if(
          blocks.cbegin(), blocks.cend(), [&lineId](const QVariant &entry) {
            return entry.toMap().value(QStringLiteral("id")).toString() ==
                   lineId;
          });
      if (lineBlock == blocks.cend() ||
          !propertyRowsExposeEditableKeys(lineBlock->toMap(),
                                          {QStringLiteral("conductanceS")}))
        throw std::runtime_error(
            "Imported CIM lines must expose shunt conductance as an editable "
            "property.");
      const double changedConductance =
          editedLine.value(QStringLiteral("conductanceS")).toDouble() + 1e-5;
      if (!applyThroughPropertiesEditor(lineBlock->toMap(),
                                        QStringLiteral("conductanceS"),
                                        changedConductance))
        throw std::runtime_error(
            "The imported CIM line editor rejected a conductance update.");
      const GuiNetworkCase::CaseSpec editedCase =
          GuiNetworkCase::parse(controller.configuration());
      const auto parsedLine =
          std::find_if(editedCase.lines.cbegin(), editedCase.lines.cend(),
                       [&lineId](const GuiNetworkCase::LineSpec &value) {
                         return value.id == lineId;
                       });
      if (parsedLine == editedCase.lines.cend() ||
          std::abs(parsedLine->conductance - changedConductance) > 1e-12)
        throw std::runtime_error(
            "The imported CIM line edit did not reach the shared simulation "
            "case model.");
    }

    if (!shunts.isEmpty()) {
      const QVariantMap shunt = shunts.front().toMap();
      const QString shuntId = shunt.value(QStringLiteral("id")).toString();
      const auto shuntBlock = std::find_if(
          blocks.cbegin(), blocks.cend(), [&shuntId](const QVariant &entry) {
            return entry.toMap().value(QStringLiteral("id")).toString() ==
                   shuntId;
          });
      const auto shuntRow = std::find_if(
          parameterRows.cbegin(), parameterRows.cend(),
          [&shuntId](const QVariant &entry) {
            return entry.toMap().value(QStringLiteral("id")).toString() ==
                   shuntId;
          });
      if (shuntBlock == blocks.cend() || shuntRow == parameterRows.cend() ||
          !propertyRowsExposeEditableKeys(
              shuntBlock->toMap(),
              {QStringLiteral("conductanceS"), QStringLiteral("susceptanceS")}))
        throw std::runtime_error(
            "Imported CIM shunts must appear on the canvas and expose their "
            "conductance/susceptance as editable properties.");
      const QVariantList editable =
          shuntRow->toMap().value(QStringLiteral("editable")).toList();
      for (const QString &key :
           {QStringLiteral("conductanceS"), QStringLiteral("susceptanceS")}) {
        const auto parameter = std::find_if(
            editable.cbegin(), editable.cend(), [&key](const QVariant &entry) {
              const QVariantMap value = entry.toMap();
              return value.value(QStringLiteral("key")).toString() == key &&
                     value.value(QStringLiteral("editable")).toBool();
            });
        if (parameter == editable.cend())
          throw std::runtime_error(
              "The CIM Parameter Overview did not expose a shunt parameter "
              "as editable.");
      }
      const double changedSusceptance =
          shunt.value(QStringLiteral("susceptanceS")).toDouble() + 1e-5;
      if (!applyThroughPropertiesEditor(shuntBlock->toMap(),
                                        QStringLiteral("susceptanceS"),
                                        changedSusceptance))
        throw std::runtime_error(
            "The imported CIM shunt editor rejected a susceptance update.");
      const GuiNetworkCase::CaseSpec editedCase =
          GuiNetworkCase::parse(controller.configuration());
      const auto parsedShunt =
          std::find_if(editedCase.shunts.cbegin(), editedCase.shunts.cend(),
                       [&shuntId](const GuiNetworkCase::ShuntSpec &value) {
                         return value.id == shuntId;
                       });
      if (parsedShunt == editedCase.shunts.cend() ||
          std::abs(parsedShunt->susceptance - changedSusceptance) > 1e-12)
        throw std::runtime_error(
            "The imported CIM shunt edit did not reach the shared simulation "
            "case model.");
      QVariant rotated;
      if (!QMetaObject::invokeMethod(selectionState, "rotateSelectedComponent",
                                     Q_RETURN_ARG(QVariant, rotated)) ||
          !rotated.toBool())
        throw std::runtime_error(
            "The imported CIM shunt did not expose the shared rotate action.");
      const QVariantMap rotation =
          controller.configuration()
              .value(QStringLiteral("diagramPositions"))
              .toMap()
              .value(shuntId)
              .toMap();
      const GuiNetworkCase::CaseSpec rotatedCase =
          GuiNetworkCase::parse(controller.configuration());
      const auto rotatedShunt =
          std::find_if(rotatedCase.shunts.cbegin(), rotatedCase.shunts.cend(),
                       [&shuntId](const GuiNetworkCase::ShuntSpec &value) {
                         return value.id == shuntId;
                       });
      if (rotation.value(QStringLiteral("rotationDeg")).toInt() != 90 ||
          rotatedShunt == rotatedCase.shunts.cend() ||
          std::abs(rotatedShunt->susceptance - changedSusceptance) > 1e-12)
        throw std::runtime_error(
            "Rotating an imported CIM shunt changed its electrical state or "
            "did not advance by exactly 90 degrees.");
    }

    bool cimTransformerEditPropagated = transformers.isEmpty();
    QVariantMap transformerForEdit;
    if (!transformers.isEmpty()) {
      for (const QVariant &value : transformers) {
        const QVariantMap transformer = value.toMap();
        if (transformer.value(QStringLiteral("ratioAbs"))
                .canConvert<double>()) {
          transformerForEdit = transformer;
          break;
        }
      }
      const QString transformerEditId =
          transformerForEdit.value(QStringLiteral("id")).toString();
      const double originalTransformerRatio =
          transformerForEdit.value(QStringLiteral("ratioAbs")).toDouble();
      const double editedTransformerRatio = originalTransformerRatio * 1.01;
      parameterTableState->setProperty("tabIndex", 1);
      parameterTableState->setProperty("search", transformerEditId);
      QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
      QQuickItem *transformerRatioCell =
          !transformerEditId.isEmpty()
              ? findVisualItem(overviewWindow->contentItem(),
                               QStringLiteral("parameterTableCell_%1_ratioAbs")
                                   .arg(transformerEditId))
              : nullptr;
      if (transformerRatioCell)
        transformerRatioCell->setProperty("editing", true);
      QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
      QQuickItem *transformerRatioInput =
          !transformerEditId.isEmpty()
              ? findVisualItem(overviewWindow->contentItem(),
                               QStringLiteral("parameterTableValue_%1_ratioAbs")
                                   .arg(transformerEditId))
              : nullptr;
      if (transformerRatioInput) {
        transformerRatioInput->forceActiveFocus();
        transformerRatioInput->setProperty(
            "text", QString::number(editedTransformerRatio, 'g', 12));
        QMetaObject::invokeMethod(transformerRatioInput, "editingFinished");
        QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
      }
      const bool invalidTransformerRatioRejected =
          !controller.setComponentValue(QStringLiteral("transformer"),
                                        transformerEditId,
                                        QStringLiteral("ratioAbs"), 0.0);
      const GuiNetworkCase::CaseSpec editedCase =
          GuiNetworkCase::parse(controller.configuration());
      const auto parsedTransformer = std::find_if(
          editedCase.transformers.cbegin(), editedCase.transformers.cend(),
          [&transformerEditId](const GuiNetworkCase::TransformerSpec &value) {
            return value.id == transformerEditId;
          });
      cimTransformerEditPropagated =
          transformerRatioInput && invalidTransformerRatioRejected &&
          parsedTransformer != editedCase.transformers.cend() &&
          std::abs(parsedTransformer->ratio - editedTransformerRatio) < 1e-12 &&
          controller.isComponentParameterEditable(transformerEditId,
                                                  QStringLiteral("ratioAbs"));
      if (!cimTransformerEditPropagated)
        throw std::runtime_error(
            QStringLiteral("Imported CIM transformer ratio edit did not reach "
                           "the shared DP/EMT case model (editor=%1, invalid "
                           "ratio rejected=%2, ID=%3, original=%4, "
                           "requested=%5).")
                .arg(transformerRatioInput != nullptr)
                .arg(invalidTransformerRatioRejected)
                .arg(transformerEditId)
                .arg(originalTransformerRatio)
                .arg(editedTransformerRatio)
                .toStdString());
    }
    parameterTableState->setProperty("windowVisible", false);
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    if (root->findChild<QObject *>(QStringLiteral("parameterTableDock")))
      throw std::runtime_error(
          "The parameter overview window remained after it was closed.");

    QEventLoop runLoop;
    QObject::connect(&controller, &GuiController::runningChanged, &runLoop,
                     [&controller, &runLoop]() {
                       if (!controller.running())
                         runLoop.quit();
                     });
    QObject::connect(&controller, &GuiController::resultsChanged, &runLoop,
                     &QEventLoop::quit);
    QTimer::singleShot(120000, &runLoop, &QEventLoop::quit);
    controller.runSimulation();
    if (controller.running())
      runLoop.exec();
    if (expectIncompleteProfileGuidance) {
      const bool usefulHint =
          !controller.running() && !controller.errorTitle().isEmpty() &&
          controller.errorDetails().contains(QStringLiteral("Transformer"),
                                             Qt::CaseInsensitive) &&
          controller.errorGuidance().contains(
              QStringLiteral("boundary/common-data"), Qt::CaseInsensitive);
      if (!usefulHint)
        throw std::runtime_error("Incomplete CIM profiles did not produce an "
                                 "actionable boundary-profile hint.");
      QTextStream(stdout) << "Partial CIM import: transformer mismatch "
                             "reports boundary/common-data guidance\n";
      return EXIT_SUCCESS;
    }
    const QVariantList voltagePu =
        controller.results().value(QStringLiteral("voltagePu")).toList();
    bool finiteVoltages = voltagePu.size() == buses.size();
    for (const QVariant &voltage : voltagePu)
      finiteVoltages = finiteVoltages && std::isfinite(voltage.toDouble());
    if (controller.running() || !controller.errorTitle().isEmpty() ||
        !finiteVoltages)
      throw std::runtime_error(
          controller.errorDetails().isEmpty()
              ? QStringLiteral(
                    "The imported CIM canvas did not produce one finite PF "
                    "voltage per bus (received %1/%2; status: %3; running: "
                    "%4; error title: %5).")
                    .arg(voltagePu.size())
                    .arg(buses.size())
                    .arg(controller.status(),
                         controller.running() ? QStringLiteral("true")
                                              : QStringLiteral("false"),
                         controller.errorTitle())
                    .toStdString()
              : controller.errorDetails().toStdString());
    QVariantMap rotationBlock;
    for (const QVariant &blockValue : blocks) {
      const QVariantMap block = blockValue.toMap();
      if (block.value(QStringLiteral("rotationSupported")).toBool()) {
        rotationBlock = block;
        break;
      }
    }
    const QString rotationComponentId =
        rotationBlock.value(QStringLiteral("id")).toString();
    if (rotationComponentId.isEmpty())
      throw std::runtime_error(
          "Imported CIM topology did not expose a rotatable component.");
    const QVariantMap beforeRotation = controller.configuration();
    const int originalRotation =
        rotationBlock.value(QStringLiteral("rotationDeg")).toInt();
    QVariant rotationAvailableValue;
    const bool rotationSelectionPrepared =
        QMetaObject::invokeMethod(selectionState, "selectComponent",
                                  Q_ARG(QVariant, rotationBlock)) &&
        QMetaObject::invokeMethod(
            selectionState, "canRotateSelectedComponent",
            Q_RETURN_ARG(QVariant, rotationAvailableValue)) &&
        rotationAvailableValue.toBool();
    QVariant rotationTriggeredValue;
    const bool rotationActionTriggered =
        rotationSelectionPrepared &&
        QMetaObject::invokeMethod(
            selectionState, "rotateSelectedComponent",
            Q_RETURN_ARG(QVariant, rotationTriggeredValue)) &&
        rotationTriggeredValue.toBool();
    const QVariantMap afterRotation = controller.configuration();
    const int expectedRotation =
        ((originalRotation % 360 + 360) % 360 + 90) % 360;
    const QVariantMap rotatedPosition =
        afterRotation.value(QStringLiteral("diagramPositions"))
            .toMap()
            .value(rotationComponentId)
            .toMap();
    QVariantMap electricalStateBefore = beforeRotation;
    QVariantMap electricalStateAfter = afterRotation;
    for (const QString &field : {QStringLiteral("diagramPositions"),
                                 QStringLiteral("diagramRoutes")}) {
      electricalStateBefore.remove(field);
      electricalStateAfter.remove(field);
    }
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    const bool cimRotationApplied =
        rotationActionTriggered &&
        rotatedPosition.value(QStringLiteral("rotationDeg")).toInt() ==
            expectedRotation;
    const bool cimElectricalStatePreserved =
        electricalStateBefore == electricalStateAfter;
    bool cimRotationSaved = false;
    bool cimRotationRoundTrip = false;
    QStringList cimRoundTripDifferences;
    QTemporaryDir rotationProjectDirectory;
    const QUrl rotationProject = QUrl::fromLocalFile(
        rotationProjectDirectory.filePath(QStringLiteral("rotated-cim.sim")));
    if (cimRotationApplied && cimElectricalStatePreserved &&
        rotationProjectDirectory.isValid() &&
        controller.saveCase(rotationProject)) {
      cimRotationSaved = true;
      GuiController restoredCimProject;
      const bool loaded = restoredCimProject.loadCase(rotationProject);
      const QVariantMap restoredConfiguration =
          restoredCimProject.configuration();
      QVariantMap expectedPersistedConfiguration = afterRotation;
      QVariantMap actualPersistedConfiguration = restoredConfiguration;
      const QStringList importOnlyMetadata{
          QStringLiteral("cgmesCompatibilityWarnings"),
          QStringLiteral("cgmesObservedCimSchemas"),
          QStringLiteral("cgmesProfileReleases"),
          QStringLiteral("cgmesProfileUris")};
      for (const QString &field : importOnlyMetadata) {
        expectedPersistedConfiguration.remove(field);
        actualPersistedConfiguration.remove(field);
      }
      for (auto it = afterRotation.cbegin(); it != afterRotation.cend(); ++it) {
        if (importOnlyMetadata.contains(it.key()))
          continue;
        if (restoredConfiguration.value(it.key()) != it.value())
          cimRoundTripDifferences.append(it.key());
      }
      for (auto it = restoredConfiguration.cbegin();
           it != restoredConfiguration.cend(); ++it) {
        if (!afterRotation.contains(it.key()) &&
            !importOnlyMetadata.contains(it.key()))
          cimRoundTripDifferences.append(it.key() + QStringLiteral(" (added)"));
      }
      cimRotationRoundTrip =
          loaded &&
          restoredCimProject.templateId() == QStringLiteral("cim-import") &&
          actualPersistedConfiguration == expectedPersistedConfiguration;
    }
    if (!cimRotationRoundTrip)
      throw std::runtime_error(
          QStringLiteral("Imported CIM component rotation verification "
                         "failed (action available=%1, triggered=%2, "
                         "rotation=%3/%4, electrical state preserved=%5, "
                         "saved=%6, round-trip=%7, differing fields=%8).")
              .arg(rotationSelectionPrepared)
              .arg(rotationActionTriggered)
              .arg(rotatedPosition.value(QStringLiteral("rotationDeg")).toInt())
              .arg(expectedRotation)
              .arg(cimElectricalStatePreserved)
              .arg(cimRotationSaved)
              .arg(cimRotationRoundTrip)
              .arg(cimRoundTripDifferences.join(QStringLiteral(", ")))
              .toStdString());
    QTextStream(stdout) << "Real CIM canvas: " << buses.size() << " buses, "
                        << blocks.size() << " equipment blocks, "
                        << mappedGenerators
                        << " generator symbols; PF produced "
                        << voltagePu.size() << " finite bus voltages; layout "
                        << layoutWidth << " x " << layoutHeight
                        << " logical units; component rotation and .sim "
                           "round-trip passed\n";
    return EXIT_SUCCESS;
  } catch (const std::exception &error) {
    std::cerr << "CIM canvas verification failed: " << error.what() << '\n';
    return EXIT_FAILURE;
  }
}
} // namespace GuiCimCanvasVerifier
