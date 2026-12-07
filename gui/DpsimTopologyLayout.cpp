// SPDX-License-Identifier: MPL-2.0

#include "DpsimTopologyLayout.h"
#include "ComponentGeometry.h"
#include "DpsimTopologyGridLayout.h"
#include "DpsimTopologySvgParser.h"

#include <dpsim-models/Config.h>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QLineF>
#include <QPointF>
#include <QRectF>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <limits>
#include <queue>
#include <stdexcept>

namespace {
struct DiagramPoint {
  double x = 0.0;
  double y = 0.0;
};

QString importedComponentKind(const QString &modelType,
                              qsizetype connectedTerminals) {
  const QString type = modelType.toLower();
  if (type.contains(QStringLiteral("transformer")))
    return QStringLiteral("transformer");
  if (type.contains(QStringLiteral("load")))
    return QStringLiteral("load");
  if (type.contains(QStringLiteral("generator")) ||
      type.contains(QStringLiteral("synchron")) ||
      type.contains(QStringLiteral("syngen")) ||
      type.contains(QStringLiteral("syncgen")) ||
      type.contains(QStringLiteral("networkinjection")) ||
      type.contains(QStringLiteral("voltage-source")) ||
      type.contains(QStringLiteral("voltagesource")) ||
      type.contains(QStringLiteral("current-source")) ||
      type.contains(QStringLiteral("currentsource")) ||
      type.contains(QStringLiteral("slack")))
    return QStringLiteral("source");
  if (type.contains(QStringLiteral("converter")) ||
      type.contains(QStringLiteral("inverter")) ||
      type.contains(QStringLiteral("gfm")) ||
      type.contains(QStringLiteral("gfl")) ||
      type.contains(QStringLiteral("vsi")) ||
      type.contains(QStringLiteral("hvdc")))
    return QStringLiteral("converter");
  if (type.contains(QStringLiteral("switch")) ||
      type.contains(QStringLiteral("breaker")))
    return QStringLiteral("switch");
  if (type.contains(QStringLiteral("line")) ||
      type.contains(QStringLiteral("branch")) ||
      type.contains(QStringLiteral("piline")))
    return QStringLiteral("line");
  if (type.contains(QStringLiteral("capacitor")))
    return QStringLiteral("capacitor");
  if (type.contains(QStringLiteral("inductor")))
    return QStringLiteral("inductor");
  if (type.contains(QStringLiteral("resistor")))
    return QStringLiteral("resistor");
  if (type.contains(QStringLiteral("shunt")))
    return QStringLiteral("shunt");
  if (connectedTerminals > 1)
    return QStringLiteral("line");
  return QStringLiteral("component");
}

QVariantMap normalizeGeometry(const QVariantMap &centers,
                              const QVariantMap &routes, double canvasWidth,
                              double canvasHeight,
                              bool preserveNaturalSpacing = false) {
  if (centers.isEmpty())
    return {};
  QVariantMap layoutCenters = centers;
  // Preserve the topology renderer's coupled node positions. Moving centers
  // independently after Graphviz routing causes their connection paths to
  // cross unrelated parts of the network; large canvases remain pannable so
  // the topology's native spacing can be kept intact.
  double minX = std::numeric_limits<double>::infinity(), minY = minX;
  double maxX = -minX, maxY = -minX;
  for (auto it = layoutCenters.cbegin(); it != layoutCenters.cend(); ++it) {
    const QVariantMap point = it.value().toMap();
    minX = std::min(minX, point.value(QStringLiteral("x")).toDouble());
    maxX = std::max(maxX, point.value(QStringLiteral("x")).toDouble());
    minY = std::min(minY, point.value(QStringLiteral("y")).toDouble());
    maxY = std::max(maxY, point.value(QStringLiteral("y")).toDouble());
  }
  const double width = std::max(1.0, maxX - minX);
  const double height = std::max(1.0, maxY - minY);
  double targetCanvasWidth = canvasWidth;
  double targetCanvasHeight = canvasHeight;
  double scale = preserveNaturalSpacing ? 4.0 : 1.0;
  if (preserveNaturalSpacing) {
    // Large networks have many intersecting collision constraints. Keep their
    // routed topology intact, but enlarge the complete scene so the final GUI
    // glyphs have room after those constraints settle. The canvas is pannable
    // and the large-network overview opens at a reduced zoom level.
    targetCanvasWidth = std::max(canvasWidth, width * scale + 240.0);
    targetCanvasHeight = std::max(canvasHeight, height * scale + 200.0);
  } else {
    const double availableWidth = std::max(180.0, canvasWidth - 100.0);
    const double availableHeight = std::max(140.0, canvasHeight - 90.0);
    scale = std::min(availableWidth / width, availableHeight / height);
  }
  const double originX =
      (targetCanvasWidth - width * scale) / 2.0 - minX * scale;
  const double originY =
      (targetCanvasHeight - height * scale) / 2.0 - minY * scale;
  auto normalize = [&](QVariantMap point) {
    point.insert(
        QStringLiteral("x"),
        (point.value(QStringLiteral("x")).toDouble() * scale + originX) /
            targetCanvasWidth);
    point.insert(
        QStringLiteral("y"),
        (point.value(QStringLiteral("y")).toDouble() * scale + originY) /
            targetCanvasHeight);
    return point;
  };
  QVariantMap positions;
  for (auto it = layoutCenters.cbegin(); it != layoutCenters.cend(); ++it)
    positions.insert(it.key(), normalize(it.value().toMap()));
  QVariantMap normalizedRoutes;
  for (auto it = routes.cbegin(); it != routes.cend(); ++it) {
    QVariantList points;
    const qsizetype separator = it.key().indexOf(QLatin1Char('|'));
    const QString componentKey =
        QStringLiteral("component:") + it.key().left(separator);
    const QString busKey = QStringLiteral("bus:") + it.key().mid(separator + 1);
    const QVariantMap componentCenter = centers.value(componentKey).toMap();
    const QVariantMap busCenter = centers.value(busKey).toMap();
    QVariantList rawPoints = it.value().toList();
    if (rawPoints.size() >= 2 && !componentCenter.isEmpty() &&
        !busCenter.isEmpty()) {
      auto distanceTo = [](const QVariant &pointValue,
                           const QVariantMap &center) {
        const QVariantMap point = pointValue.toMap();
        return std::hypot(point.value(QStringLiteral("x")).toDouble() -
                              center.value(QStringLiteral("x")).toDouble(),
                          point.value(QStringLiteral("y")).toDouble() -
                              center.value(QStringLiteral("y")).toDouble());
      };
      if (rawPoints.size() >= 2 &&
          distanceTo(rawPoints.first(), componentCenter) <
              distanceTo(rawPoints.first(), busCenter))
        std::reverse(rawPoints.begin(), rawPoints.end());
    }
    for (const QVariant &point : rawPoints)
      points.push_back(normalize(point.toMap()));
    normalizedRoutes.insert(it.key(), points);
  }
  return {{QStringLiteral("positions"), positions},
          {QStringLiteral("routes"), normalizedRoutes},
          {QStringLiteral("canvasWidth"), targetCanvasWidth},
          {QStringLiteral("canvasHeight"), targetCanvasHeight}};
}

} // namespace

QVariantMap DpsimTopologyLayout::renderLayout(const QString &templateId,
                                              const QVariantMap &configuration,
                                              const QString &layoutName,
                                              double canvasWidth,
                                              double canvasHeight) const {
#ifndef WITH_GRAPHVIZ
  Q_UNUSED(configuration);
  Q_UNUSED(layoutName);
  Q_UNUSED(canvasWidth);
  Q_UNUSED(canvasHeight);
  return {};
#else
  Q_UNUSED(layoutName);
  QVariantMap layoutConfiguration = configuration;
  if (templateId == QStringLiteral("ieee9-pf"))
    layoutConfiguration.remove(QStringLiteral("buses"));
  try {
    const QVariantMap result = DpsimTopologyGridLayout::render(
        layoutConfiguration, canvasWidth, canvasHeight);
    if (!result.value(QStringLiteral("positions")).toMap().isEmpty())
      return result;
  } catch (const std::exception &) {
    // Imported CGMES equipment may have overlapping or incomplete graphical
    // constraints. Preserve a deterministic editable overview even when the
    // detailed obstacle router cannot find a collision-free route.
  }
  const QVariantMap overview = DpsimTopologyGridLayout::renderOverview(
      layoutConfiguration, canvasWidth, canvasHeight);
  if (overview.value(QStringLiteral("positions")).toMap().isEmpty())
    throw std::runtime_error("Topology layout produced no editable positions.");
  return overview;
#endif
}

QVariantMap DpsimTopologyLayout::parseRenderedTopology(
    const QString &svgPath, double canvasWidth, double canvasHeight) const {
  QFile file(svgPath);
  if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
    return {};
  const QString svg = QString::fromUtf8(file.readAll());
  const QVariantMap centers = DpsimTopologySvgParser::extractNodeCenters(svg);
  if (centers.isEmpty())
    return {};
  const QVariantMap geometry =
      normalizeGeometry(centers, DpsimTopologySvgParser::extractRoutes(svg),
                        canvasWidth, canvasHeight);
  const QVariantMap positions =
      geometry.value(QStringLiteral("positions")).toMap();
  const QVariantMap routes = geometry.value(QStringLiteral("routes")).toMap();
  const QVariantMap componentTooltips =
      DpsimTopologySvgParser::extractComponentTooltips(svg);

  QVariantList buses;
  QVariantList components;
  for (auto it = positions.cbegin(); it != positions.cend(); ++it) {
    const QVariantMap position = it.value().toMap();
    if (it.key().startsWith(QStringLiteral("bus:"))) {
      const QString id = it.key().mid(4);
      buses.push_back(QVariantMap{
          {QStringLiteral("id"), id},
          {QStringLiteral("name"), id},
          {QStringLiteral("x"), position.value(QStringLiteral("x"))},
          {QStringLiteral("y"), position.value(QStringLiteral("y"))}});
    }
  }
  QMap<QString, QStringList> terminals;
  for (auto it = routes.cbegin(); it != routes.cend(); ++it) {
    const qsizetype separator = it.key().indexOf(QLatin1Char('|'));
    if (separator < 0)
      continue;
    terminals[it.key().left(separator)].push_back(it.key().mid(separator + 1));
  }
  QMap<QString, QPointF> busCenters;
  for (const QVariant &value : buses) {
    const QVariantMap bus = value.toMap();
    busCenters.insert(bus.value(QStringLiteral("id")).toString(),
                      QPointF(bus.value(QStringLiteral("x")).toDouble(),
                              bus.value(QStringLiteral("y")).toDouble()));
  }
  QMap<QString, std::array<double, 3>> busBranchAxes;
  for (auto it = positions.cbegin(); it != positions.cend(); ++it) {
    if (!it.key().startsWith(QStringLiteral("component:")))
      continue;
    const QString id = it.key().mid(10);
    const QStringList connected = terminals.value(id);
    const QVariantMap tooltip = componentTooltips.value(id).toMap();
    const QString modelType =
        tooltip.value(QStringLiteral("modelType")).toString();
    const QString componentName =
        tooltip.value(QStringLiteral("name")).toString();
    const QString typeIdentity =
        (id + QLatin1Char(' ') + componentName + QLatin1Char(' ') + modelType)
            .toLower();
    const QString lowerId = id.toLower();
    const bool generatorIdentity =
        typeIdentity.contains(QStringLiteral("generator")) ||
        typeIdentity.contains(QStringLiteral("synchron")) ||
        typeIdentity.contains(QStringLiteral("syngen")) ||
        typeIdentity.contains(QStringLiteral("syncgen")) ||
        typeIdentity.contains(QStringLiteral("machine")) ||
        typeIdentity.contains(QStringLiteral("networkinjection")) ||
        lowerId == QStringLiteral("gen") ||
        (lowerId.startsWith(QStringLiteral("gen")) && lowerId.size() > 3 &&
         lowerId.at(3).isDigit());
    QString kind = QStringLiteral("component");
    if (id.toLower().contains(QStringLiteral("transform")))
      kind = QStringLiteral("transformer");
    else if (id.toLower().contains(QStringLiteral("line")) ||
             id.toLower().contains(QStringLiteral("branch")) ||
             connected.size() > 1)
      kind = QStringLiteral("line");
    else if (id.toLower().contains(QStringLiteral("load")))
      kind = QStringLiteral("load");
    else if (generatorIdentity ||
             id.toLower().contains(QStringLiteral("source")) ||
             id.toLower().contains(QStringLiteral("slack")) ||
             id.toLower().contains(QStringLiteral("voltage")))
      kind = QStringLiteral("source");
    QVariantMap item{
        {QStringLiteral("id"), id},
        {QStringLiteral("kind"), kind},
        {QStringLiteral("title"), id},
        {QStringLiteral("x"), it.value().toMap().value(QStringLiteral("x"))},
        {QStringLiteral("y"), it.value().toMap().value(QStringLiteral("y"))},
        {QStringLiteral("locked"), true},
        {QStringLiteral("removable"), false},
        {QStringLiteral("terminalCount"), connected.size()}};
    if (!modelType.isEmpty()) {
      item.insert(QStringLiteral("name"), componentName);
      item.insert(QStringLiteral("title"), componentName);
      item.insert(QStringLiteral("modelType"), modelType);
      item.insert(QStringLiteral("parameters"),
                  tooltip.value(QStringLiteral("parameters")));
      const QString resolvedModelKind =
          importedComponentKind(modelType, connected.size());
      if (resolvedModelKind != QStringLiteral("component") ||
          kind == QStringLiteral("component"))
        kind = resolvedModelKind;
      if (generatorIdentity)
        kind = QStringLiteral("source");
    }
    item.insert(QStringLiteral("kind"), kind);
    if (connected.size() == 1)
      item.insert(QStringLiteral("bus"), connected.front());
    else if (connected.size() >= 2) {
      item.insert(QStringLiteral("from"), connected[0]);
      item.insert(QStringLiteral("to"), connected[1]);
      const QPointF firstBus = busCenters.value(connected[0]);
      const QPointF secondBus = busCenters.value(connected[1]);
      const double dx = (secondBus.x() - firstBus.x()) * canvasWidth;
      const double dy = (secondBus.y() - firstBus.y()) * canvasHeight;
      const auto recordAxis = [&](const QString &busId) {
        auto &axis = busBranchAxes[busId];
        axis[0] += dx * dx;
        axis[1] += dx * dy;
        axis[2] += dy * dy;
      };
      recordAxis(connected[0]);
      recordAxis(connected[1]);
    }
    if (connected.size() <= 2) {
      const QPointF componentCenter(
          it.value().toMap().value(QStringLiteral("x")).toDouble(),
          it.value().toMap().value(QStringLiteral("y")).toDouble());
      QPointF referenceBus;
      bool hasReferenceBus = false;
      double dx = 0.0;
      double dy = 0.0;
      if (connected.size() == 1) {
        referenceBus = busCenters.value(connected.front());
        hasReferenceBus = busCenters.contains(connected.front());
        dx = (referenceBus.x() - componentCenter.x()) * canvasWidth;
        dy = (referenceBus.y() - componentCenter.y()) * canvasHeight;
      } else if (connected.size() == 2) {
        const QPointF firstBus = busCenters.value(connected[0]);
        const QPointF secondBus = busCenters.value(connected[1]);
        hasReferenceBus = busCenters.contains(connected[0]) &&
                          busCenters.contains(connected[1]);
        dx = (secondBus.x() - firstBus.x()) * canvasWidth;
        dy = (secondBus.y() - firstBus.y()) * canvasHeight;
      }
      if (hasReferenceBus) {
        const bool verticalBranch = std::abs(dy) > std::abs(dx);
        const bool verticalArtwork = kind == QStringLiteral("source") ||
                                     kind == QStringLiteral("generator");
        item.insert(QStringLiteral("rotationDeg"),
                    verticalBranch == verticalArtwork ? 0 : 90);
      }
    }
    components.push_back(item);
  }
  for (QVariant &value : buses) {
    QVariantMap bus = value.toMap();
    const auto axis = busBranchAxes.value(
        bus.value(QStringLiteral("id")).toString(), {0.0, 0.0, 0.0});
    const double angle = 0.5 * std::atan2(2.0 * axis[1], axis[0] - axis[2]);
    const bool branchHorizontal =
        std::abs(std::cos(angle)) >= std::abs(std::sin(angle));
    // Turn bus bars perpendicular to the dominant branch direction so the
    // wire crosses the bar and lands on the midpoint of its long edge.
    bus.insert(QStringLiteral("rotationDeg"), branchHorizontal ? 90 : 0);
    value = bus;
  }
  return {{QStringLiteral("buses"), buses},
          {QStringLiteral("components"), components},
          {QStringLiteral("routes"), routes}};
}
