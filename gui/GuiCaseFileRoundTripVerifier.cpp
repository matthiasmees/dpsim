// SPDX-License-Identifier: MPL-2.0

#include "GuiCaseFileRoundTripVerifier.h"

#include "DpsimTopologyLayout.h"
#include "GuiController.h"
#include "SimulationAdapter.h"

#include <QPointF>
#include <QRectF>
#include <QString>
#include <QTemporaryDir>
#include <QTextStream>
#include <QUrl>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>

#include <cmath>
#include <cstdlib>

int verifyGuiCaseFileRoundTrip() {
  QTemporaryDir temporary;
  if (!temporary.isValid())
    return EXIT_FAILURE;
  GuiController layoutController;
  layoutController.setTemplateId(QStringLiteral("ieee9-pf"));
  layoutController.autoLayout(QStringLiteral("Quadratic"), 1600.0, 900.0);
  const QVariantMap ieee9RendererConfig = layoutController.configuration();
  const bool rendererProducedConnections =
      ieee9RendererConfig.value(QStringLiteral("diagramRoutes"))
              .toMap()
              .size() >= 20 &&
      ieee9RendererConfig.value(QStringLiteral("diagramPositions"))
          .toMap()
          .contains(QStringLiteral("baseTransformer14"));
  layoutController.setTemplateId(QStringLiteral("ieee9-pf"));
  const QVariantMap beforeBus2 = layoutController.configuration();
  auto point = [](const QVariantMap &root, const QString &group,
                  const QString &id) {
    if (group == QStringLiteral("layoutBuses")) {
      for (const QVariant &value : root.value(group).toList()) {
        const QVariantMap bus = value.toMap();
        if (bus.value(QStringLiteral("id")).toString() == id)
          return QPointF(bus.value(QStringLiteral("x")).toDouble(),
                         bus.value(QStringLiteral("y")).toDouble());
      }
    }
    const QVariantMap p = root.value(group).toMap().value(id).toMap();
    return QPointF(p.value(QStringLiteral("x")).toDouble(),
                   p.value(QStringLiteral("y")).toDouble());
  };
  const QVariantList reversedGraphRoute =
      ieee9RendererConfig.value(QStringLiteral("diagramRoutes"))
          .toMap()
          .value(QStringLiteral("baseLine54|BUS4"))
          .toList();
  const QPointF bus4Center =
      point(ieee9RendererConfig, QStringLiteral("layoutBuses"),
            QStringLiteral("BUS4"));
  const QPointF line54Center =
      point(ieee9RendererConfig, QStringLiteral("diagramPositions"),
            QStringLiteral("baseLine54"));
  auto routePoint = [](const QVariant &value) {
    const QVariantMap point = value.toMap();
    return QPointF(point.value(QStringLiteral("x")).toDouble(),
                   point.value(QStringLiteral("y")).toDouble());
  };
  auto distance = [](const QPointF &a, const QPointF &b) {
    return std::hypot(a.x() - b.x(), a.y() - b.y());
  };
  const bool rendererRoutesStartAtBus =
      reversedGraphRoute.size() >= 2 &&
      distance(routePoint(reversedGraphRoute.first()), bus4Center) <
          distance(routePoint(reversedGraphRoute.first()), line54Center) &&
      distance(routePoint(reversedGraphRoute.last()), line54Center) <
          distance(routePoint(reversedGraphRoute.last()), bus4Center);
  QVector<QRectF> renderedBlocks;
  for (const QVariant &value :
       ieee9RendererConfig.value(QStringLiteral("layoutBuses")).toList()) {
    const QVariantMap bus = value.toMap();
    const QPointF center(bus.value(QStringLiteral("x")).toDouble() * 1600.0,
                         bus.value(QStringLiteral("y")).toDouble() * 900.0);
    renderedBlocks.push_back(
        QRectF(center.x() - 40.0, center.y() - 25.0, 80.0, 50.0));
  }
  const QVariantMap renderedPositions =
      ieee9RendererConfig.value(QStringLiteral("diagramPositions")).toMap();
  for (auto it = renderedPositions.cbegin(); it != renderedPositions.cend();
       ++it) {
    const QVariantMap position = it.value().toMap();
    const QPointF center(
        position.value(QStringLiteral("x")).toDouble() * 1600.0,
        position.value(QStringLiteral("y")).toDouble() * 900.0);
    renderedBlocks.push_back(
        QRectF(center.x() - 46.0, center.y() - 27.0, 92.0, 54.0));
  }
  bool ieee9BlocksSeparated = true;
  for (qsizetype i = 0; i < renderedBlocks.size(); ++i)
    for (qsizetype j = i + 1; j < renderedBlocks.size(); ++j)
      if (renderedBlocks[i].intersects(renderedBlocks[j]))
        ieee9BlocksSeparated = false;
  const QPointF originalGenerator2 =
      point(beforeBus2, QStringLiteral("diagramPositions"),
            QStringLiteral("baseGenerator2"));
  const QPointF originalTransformer27 =
      point(beforeBus2, QStringLiteral("diagramPositions"),
            QStringLiteral("baseTransformer27"));
  layoutController.moveBus(QStringLiteral("BUS2"), 0.60, 0.30);
  const QVariantMap movedGenerator =
      layoutController.configuration()
          .value(QStringLiteral("diagramPositions"))
          .toMap()
          .value(QStringLiteral("baseGenerator2"))
          .toMap();
  const QVariantMap movedTransformer =
      layoutController.configuration()
          .value(QStringLiteral("diagramPositions"))
          .toMap()
          .value(QStringLiteral("baseTransformer27"))
          .toMap();
  const QPointF movedBus2 =
      point(layoutController.configuration(), QStringLiteral("layoutBuses"),
            QStringLiteral("BUS2"));
  const bool busDragKeepsNeighborsStationary =
      std::abs(movedBus2.x() - 0.60) < 1e-9 &&
      std::abs(movedBus2.y() - 0.30) < 1e-9 &&
      std::abs(movedGenerator.value(QStringLiteral("x")).toDouble() -
               originalGenerator2.x()) < 1e-9 &&
      std::abs(movedGenerator.value(QStringLiteral("y")).toDouble() -
               originalGenerator2.y()) < 1e-9 &&
      std::abs(movedTransformer.value(QStringLiteral("x")).toDouble() -
               originalTransformer27.x()) < 1e-9 &&
      std::abs(movedTransformer.value(QStringLiteral("y")).toDouble() -
               originalTransformer27.y()) < 1e-9;
  GuiController bus1LayoutController;
  // Controller startup intentionally avoids synchronous layout so opening
  // the GUI stays responsive. Seed this verifier fixture explicitly before
  // checking that moving a bus keeps its attached components aligned.
  bus1LayoutController.setTemplateId(QStringLiteral("ieee9-pf"));
  bus1LayoutController.autoLayout(QStringLiteral("Quadratic"), 1600.0, 900.0);
  const QVariantMap beforeBus1 = bus1LayoutController.configuration();
  const QPointF originalGenerator1 =
      point(beforeBus1, QStringLiteral("diagramPositions"),
            QStringLiteral("baseGenerator1"));
  const QPointF originalTransformer14 =
      point(beforeBus1, QStringLiteral("diagramPositions"),
            QStringLiteral("baseTransformer14"));
  bus1LayoutController.moveBus(QStringLiteral("BUS1"), 0.60, 0.30);
  const QVariantMap movedBus1Blocks =
      bus1LayoutController.configuration()
          .value(QStringLiteral("diagramPositions"))
          .toMap();
  const QVariantMap movedGenerator1 =
      movedBus1Blocks.value(QStringLiteral("baseGenerator1")).toMap();
  const QVariantMap movedTransformer14 =
      movedBus1Blocks.value(QStringLiteral("baseTransformer14")).toMap();
  const QPointF movedBus1 =
      point(bus1LayoutController.configuration(), QStringLiteral("layoutBuses"),
            QStringLiteral("BUS1"));
  const bool bus1DragKeepsNeighborsStationary =
      std::abs(movedBus1.x() - 0.60) < 1e-9 &&
      std::abs(movedBus1.y() - 0.30) < 1e-9 &&
      std::abs(movedGenerator1.value(QStringLiteral("x")).toDouble() -
               originalGenerator1.x()) < 1e-9 &&
      std::abs(movedGenerator1.value(QStringLiteral("y")).toDouble() -
               originalGenerator1.y()) < 1e-9 &&
      std::abs(movedTransformer14.value(QStringLiteral("x")).toDouble() -
               originalTransformer14.x()) < 1e-9 &&
      std::abs(movedTransformer14.value(QStringLiteral("y")).toDouble() -
               originalTransformer14.y()) < 1e-9;
  GuiController networkLayoutController;
  networkLayoutController.setTemplateId(QStringLiteral("slack-piline-load"));
  networkLayoutController.autoLayout();
  const QVariantMap firstAutoLayoutConfig =
      networkLayoutController.configuration();
  const QVariantMap genericPositions =
      firstAutoLayoutConfig.value(QStringLiteral("diagramPositions")).toMap();
  const QVariantList genericBuses =
      firstAutoLayoutConfig.value(QStringLiteral("buses")).toList();
  const bool compactGenericLayout =
      genericBuses.size() == 2 && genericPositions.size() >= 3 &&
      firstAutoLayoutConfig.value(QStringLiteral("diagramRoutes"))
              .toMap()
              .size() >= 4;
  // Legacy mode names are ignored; repeated requests produce exactly the
  // same positions, routes, and bus orientations for the same model.
  networkLayoutController.autoLayout(QStringLiteral("Left to right"));
  const QVariantMap secondAutoLayoutConfig =
      networkLayoutController.configuration();
  const bool repeatedAutoLayoutStable =
      secondAutoLayoutConfig.value(QStringLiteral("diagramRoutes")) ==
          firstAutoLayoutConfig.value(QStringLiteral("diagramRoutes")) &&
      secondAutoLayoutConfig.value(QStringLiteral("diagramPositions")) ==
          firstAutoLayoutConfig.value(QStringLiteral("diagramPositions")) &&
      secondAutoLayoutConfig.value(QStringLiteral("buses")) ==
          firstAutoLayoutConfig.value(QStringLiteral("buses"));
  GuiController controller;
  controller.setTemplateId(QStringLiteral("slack-piline-load"));
  controller.setMode(QStringLiteral("DP"));
  controller.addBus();
  controller.setConfigurationValue(QStringLiteral("loadActiveKw"), 175.0);
  controller.setComponentValue("load", "load1", "activePowerKw", 275.0);
  controller.setComponentValue("load", "load1", "reactivePowerKvar", 75.0);
  controller.setComponentValue("line", "line1", "resistanceOhm", 0.15);
  controller.setComponentValue("line", "line1", "inductanceH", 0.2);
  controller.setComponentValue("line", "line1", "capacitanceF", 0.2e-6);
  controller.setConfigurationString("plotLine", "line2");
  const QVariantMap genericConfig = controller.configuration();
  const auto genericPf =
      DpsimSimulationAdapter{}.run("PF", "slack-piline-load", genericConfig);
  const auto genericDp =
      DpsimSimulationAdapter{}.run("DP", "slack-piline-load", genericConfig);
  const auto genericEmt =
      DpsimSimulationAdapter{}.run("EMT", "slack-piline-load", genericConfig);
  const QVariantList genericPfPower =
      genericPf.value(QStringLiteral("activePowerMw")).toList();
  const bool genericModesRun =
      genericPfPower.size() == 3 &&
      std::abs(genericPfPower[1].toDouble() + 0.275) < 1e-5 &&
      genericDp.value(QStringLiteral("voltage")).toList().size() > 1 &&
      genericEmt.value(QStringLiteral("voltage")).toList().size() > 1 &&
      genericDp.value(QStringLiteral("plotLineName")).toString() == "line2" &&
      genericEmt.value(QStringLiteral("plotLineName")).toString() == "line2";
  const QUrl fileUrl = QUrl::fromLocalFile(
      temporary.filePath(QStringLiteral("roundtrip.dpsim.json")));
  controller.saveCase(fileUrl);
  const bool saveMarkedProjectClean = !controller.modified();
  controller.removeBus(QStringLiteral("bus3"));
  const bool editMarkedProjectDirty = controller.modified();
  controller.loadCase(fileUrl);
  const bool loadMarkedProjectClean = !controller.modified();
  const QVariantMap config = controller.configuration();
  const bool genericRestored =
      controller.templateId() == QStringLiteral("slack-piline-load") &&
      controller.mode() == QStringLiteral("DP") &&
      config.value(QStringLiteral("buses")).toList().size() == 3 &&
      config.value(QStringLiteral("loadActiveKw")).toDouble() == 175.0 &&
      config.value(QStringLiteral("loads"))
              .toList()[0]
              .toMap()
              .value(QStringLiteral("activePowerKw"))
              .toDouble() == 275.0 &&
      config.value(QStringLiteral("lines"))
              .toList()[0]
              .toMap()
              .value(QStringLiteral("resistanceOhm"))
              .toDouble() == 0.15 &&
      config.value(QStringLiteral("lines"))
              .toList()[0]
              .toMap()
              .value(QStringLiteral("inductanceH"))
              .toDouble() == 0.2 &&
      std::abs(config.value(QStringLiteral("lines"))
                   .toList()[0]
                   .toMap()
                   .value(QStringLiteral("capacitanceF"))
                   .toDouble() -
               0.2e-6) < 1e-12 &&
      config.value(QStringLiteral("plotLine")).toString() == "line2";
  controller.setTemplateId(QStringLiteral("ieee9-pf"));
  controller.setMode(QStringLiteral("DP"));
  controller.moveBus(QStringLiteral("BUS5"), 0.4, 0.6);
  controller.addLoad(QStringLiteral("BUS5"));
  controller.addLine(QStringLiteral("BUS4"), QStringLiteral("BUS5"));
  controller.addTransformer(QStringLiteral("BUS1"), QStringLiteral("BUS5"));
  const QString addedBus = controller.createComponent("bus", 0.9, 0.84);
  const QString placedLine = controller.createComponent("pi-line", 0.72, 0.74);
  const QString placedLoad = controller.createComponent("pq-load", 0.9, 0.66);
  controller.connectComponent("pi-line", placedLine, "BUS9", 0, 2);
  controller.connectComponent("pi-line", placedLine, addedBus, 1, 3);
  controller.connectComponent("pq-load", placedLoad, addedBus, 0);
  controller.setComponentValue("pi-line", placedLine, "resistanceOhm", 0.2);
  controller.setComponentValue("pi-line", placedLine, "inductanceH", 0.2);
  controller.setComponentValue("pi-line", placedLine, "capacitanceF", 0.2e-6);
  controller.setComponentValue("pq-load", placedLoad, "activePowerW", 20e6);
  controller.setComponentValue("pq-load", placedLoad, "reactivePowerVar", 8e6);
  controller.setComponentValue("transformer", "extraTransformer1",
                               "resistanceOhm", 0.3);
  controller.setComponentValue("transformer", "extraTransformer1",
                               "inductanceH", 0.12);
  controller.moveComponent("line", "baseLine54", 0.333, 0.456);
  controller.moveComponent("source", "baseGenerator1", 0.18, 0.09);
  controller.setConfigurationString("plotBus", addedBus);
  controller.setConfigurationString("plotLine", "baseLine64");
  const auto ieee9EditedConfig = controller.configuration();
  // Keep the direct adapter's static IEEE9 check on PF. Its legacy dynamic
  // runner is deliberately rejected until it is migrated to three-phase SSN
  // components; editable SSN canvas configurations use DpsimNetworkRunner.
  QVariantMap ieee9BackendConfig = ieee9EditedConfig;
  ieee9BackendConfig.remove(QStringLiteral("extraBuses"));
  ieee9BackendConfig.remove(QStringLiteral("extraLoads"));
  ieee9BackendConfig.remove(QStringLiteral("extraLines"));
  ieee9BackendConfig.remove(QStringLiteral("extraTransformers"));
  ieee9BackendConfig.remove(QStringLiteral("emt3Components"));
  ieee9BackendConfig.insert(QStringLiteral("plotBus"), QStringLiteral("BUS5"));
  const auto pfResult =
      DpsimSimulationAdapter{}.run("PF", "ieee9-pf", ieee9BackendConfig);
  const auto rejectsLegacyDynamic = [&ieee9BackendConfig](const char *mode) {
    try {
      DpsimSimulationAdapter{}.run(mode, "ieee9-pf", ieee9BackendConfig);
    } catch (const std::runtime_error &error) {
      return std::string(error.what()).find("not been migrated") !=
             std::string::npos;
    }
    return false;
  };
  const bool ieee9PfAndDynamicGate =
      pfResult.value("voltagePu").toList().size() == 9 &&
      rejectsLegacyDynamic("DP") && rejectsLegacyDynamic("EMT");
  controller.saveCase(fileUrl);
  controller.removeLoad(QStringLiteral("extraLoad1"));
  controller.removeLine(QStringLiteral("extraLine1"));
  controller.removeTransformer(QStringLiteral("extraTransformer1"));
  controller.removeLoad(QStringLiteral("extraLoad2"));
  controller.removeLine(QStringLiteral("extraLine2"));
  controller.removeTransformer(QStringLiteral("extraTransformer2"));
  controller.removeBus(addedBus);
  controller.moveBus(QStringLiteral("BUS5"), 0.7, 0.8);
  controller.loadCase(fileUrl);
  const auto ieee9Buses =
      controller.configuration().value(QStringLiteral("layoutBuses")).toList();
  double bus5X = -1.0;
  const QVariantMap diagramPositions =
      controller.configuration()
          .value(QStringLiteral("diagramPositions"))
          .toMap();
  const QVariantMap baseLinePosition =
      diagramPositions.value(QStringLiteral("baseLine54")).toMap();
  const double baseLineX =
      baseLinePosition.contains(QStringLiteral("x"))
          ? baseLinePosition.value(QStringLiteral("x")).toDouble()
          : -1.0;
  const QVariantList restoredLines =
      controller.configuration().value(QStringLiteral("extraLines")).toList();
  const QVariantList restoredLoads =
      controller.configuration().value(QStringLiteral("extraLoads")).toList();
  const QVariantList restoredTransformers =
      controller.configuration()
          .value(QStringLiteral("extraTransformers"))
          .toList();
  auto restoredLibraryComponent =
      [&controller](const QString &id) -> QVariantMap {
    for (const QVariant &value : controller.configuration()
                                     .value(QStringLiteral("emt3Components"))
                                     .toList()) {
      const QVariantMap component = value.toMap();
      if (component.value(QStringLiteral("id")).toString() == id)
        return component;
    }
    return {};
  };
  const QVariantMap restoredPlacedLine = restoredLibraryComponent(placedLine);
  const QVariantMap restoredPlacedLoad = restoredLibraryComponent(placedLoad);
  const QVariantMap restoredLineParameters =
      restoredPlacedLine.value(QStringLiteral("parameters")).toMap();
  for (const QVariant &value : ieee9Buses)
    if (value.toMap().value(QStringLiteral("id")).toString() ==
        QStringLiteral("BUS5"))
      bus5X = value.toMap().value(QStringLiteral("x")).toDouble();
  const bool ieee9Restored =
      controller.templateId() == QStringLiteral("ieee9-pf") &&
      controller.mode() == QStringLiteral("DP") &&
      controller.configuration()
              .value(QStringLiteral("extraLoads"))
              .toList()
              .size() == 1 &&
      controller.configuration()
              .value(QStringLiteral("extraLines"))
              .toList()
              .size() == 1 &&
      controller.configuration()
              .value(QStringLiteral("extraTransformers"))
              .toList()
              .size() == 1 &&
      controller.configuration()
              .value(QStringLiteral("extraBuses"))
              .toList()
              .size() == 1 &&
      controller.configuration().value(QStringLiteral("plotBus")).toString() ==
          QStringLiteral("BUS10") &&
      controller.configuration().value(QStringLiteral("plotLine")).toString() ==
          QStringLiteral("baseLine64") &&
      std::abs(bus5X - 0.4) < 1e-9 && std::abs(baseLineX - 0.333) < 1e-9 &&
      restoredPlacedLine.value(QStringLiteral("connections")).toList().size() ==
          2 &&
      restoredPlacedLine.value(QStringLiteral("connections"))
              .toList()[0]
              .toString() == QStringLiteral("BUS9") &&
      restoredPlacedLine.value(QStringLiteral("connections"))
              .toList()[1]
              .toString() == addedBus &&
      std::abs(restoredLineParameters.value(QStringLiteral("resistanceOhm"))
                   .toDouble() -
               0.2) < 1e-9 &&
      std::abs(restoredLineParameters.value(QStringLiteral("inductanceH"))
                   .toDouble() -
               0.2) < 1e-9 &&
      std::abs(restoredLineParameters.value(QStringLiteral("capacitanceF"))
                   .toDouble() -
               0.2e-6) < 1e-12 &&
      std::abs(restoredPlacedLoad.value(QStringLiteral("parameters"))
                   .toMap()
                   .value(QStringLiteral("activePowerW"))
                   .toDouble() -
               20e6) < 1e-6 &&
      restoredTransformers.size() == 1 &&
      restoredTransformers.first()
              .toMap()
              .value(QStringLiteral("from"))
              .toString() == QStringLiteral("BUS1") &&
      restoredTransformers.first()
              .toMap()
              .value(QStringLiteral("to"))
              .toString() == QStringLiteral("BUS5") &&
      std::abs(restoredTransformers.first()
                   .toMap()
                   .value(QStringLiteral("resistanceOhm"))
                   .toDouble() -
               0.3) < 1e-9 &&
      std::abs(restoredTransformers.first()
                   .toMap()
                   .value(QStringLiteral("inductanceH"))
                   .toDouble() -
               0.12) < 1e-9;
  const bool restored =
      rendererProducedConnections && busDragKeepsNeighborsStationary &&
      bus1DragKeepsNeighborsStationary && compactGenericLayout &&
      repeatedAutoLayoutStable && ieee9BlocksSeparated &&
      rendererRoutesStartAtBus && genericRestored && genericModesRun &&
      ieee9Restored && ieee9PfAndDynamicGate && saveMarkedProjectClean &&
      editMarkedProjectDirty && loadMarkedProjectClean;
  if (!restored)
    QTextStream(stderr)
        << "Restored IEEE9 snapshot: loads=" << restoredLoads.size()
        << ", lines=" << restoredLines.size()
        << ", transformers=" << restoredTransformers.size() << ", buses="
        << controller.configuration()
               .value(QStringLiteral("extraBuses"))
               .toList()
               .size()
        << ", plot bus="
        << controller.configuration()
               .value(QStringLiteral("plotBus"))
               .toString()
        << ", plot line="
        << controller.configuration()
               .value(QStringLiteral("plotLine"))
               .toString()
        << ", bus5 x=" << bus5X << ", line54 x=" << baseLineX
        << ", placed line connections="
        << restoredPlacedLine.value(QStringLiteral("connections"))
               .toList()
               .size()
        << ", placed load id="
        << restoredPlacedLoad.value(QStringLiteral("id")).toString() << '\n'
        << "Layout checks: renderer=" << rendererProducedConnections
        << ", bus2 stationary=" << busDragKeepsNeighborsStationary
        << ", bus1 stationary=" << bus1DragKeepsNeighborsStationary
        << ", compact=" << compactGenericLayout << '\n'
        << "Repeated auto layout stable=" << repeatedAutoLayoutStable << '\n'
        << "IEEE9 non-overlap=" << ieee9BlocksSeparated << '\n'
        << "IEEE9 restored=" << ieee9Restored
        << ", PF and SSN-only gate=" << ieee9PfAndDynamicGate
        << ", generic restored=" << genericRestored
        << ", generic modes=" << genericModesRun << '\n'
        << "Renderer route direction=" << rendererRoutesStartAtBus << '\n'
        << "IEEE9 positions="
        << ieee9RendererConfig.value(QStringLiteral("diagramPositions"))
               .toMap()
               .size()
        << ", routes="
        << ieee9RendererConfig.value(QStringLiteral("diagramRoutes"))
               .toMap()
               .size()
        << '\n'
        << "route endpoints="
        << (reversedGraphRoute.isEmpty()
                ? QStringLiteral("empty")
                : QStringLiteral("%1,%2 -> %3,%4")
                      .arg(routePoint(reversedGraphRoute.first()).x())
                      .arg(routePoint(reversedGraphRoute.first()).y())
                      .arg(routePoint(reversedGraphRoute.last()).x())
                      .arg(routePoint(reversedGraphRoute.last()).y()))
        << ", bus4=" << bus4Center.x() << ',' << bus4Center.y()
        << ", line54=" << line54Center.x() << ',' << line54Center.y() << '\n'
        << layoutController.logs().join(QLatin1Char('\n')) << '\n';
  QTextStream(stdout) << "Case file round trip: "
                      << (restored ? "passed" : "failed") << '\n';
  return restored ? EXIT_SUCCESS : EXIT_FAILURE;
}
