// SPDX-License-Identifier: MPL-2.0

#include "DpsimTopologyLayout.h"
#include "ComponentGeometry.h"

#include <dpsim-models/Config.h>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QLineF>
#include <QPointF>
#include <QRectF>
#include <QSet>

#ifdef WITH_GRAPHVIZ
#include <graphviz/cgraph.h>
#include <graphviz/gvc.h>
#include <graphviz/types.h>
#endif

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <limits>
#include <stdexcept>
#include <map>
#include <queue>
#include <set>
#include <tuple>
#include <vector>

namespace {
struct DiagramPoint {
  double x = 0.0;
  double y = 0.0;
};

QVariantMap extractNodeCenters(const QString &svg) {
  QVariantMap centers;
  const QRegularExpression titleExpression(
      QStringLiteral("<title>(bus_[^<]+|component_[^<]+)</title>"));
  const QRegularExpression polygonExpression(
      QStringLiteral("<polygon[^>]*points=\"([^\"]+)\""));
  const QRegularExpression numberExpression(
      QStringLiteral("[-+]?(?:[0-9]*\\.)?[0-9]+(?:[eE][-+]?[0-9]+)?"));
  auto titles = titleExpression.globalMatch(svg);
  while (titles.hasNext()) {
    const auto title = titles.next();
    const QString nodeName = title.captured(1);
    const qsizetype scanEnd =
        svg.indexOf(QStringLiteral("</g>"), title.capturedEnd());
    const QString remaining =
        svg.mid(title.capturedEnd(),
                scanEnd < 0 ? 1200 : scanEnd - title.capturedEnd());
    const auto polygon = polygonExpression.match(remaining);
    if (!polygon.hasMatch())
      continue;
    const QString pointText = polygon.captured(1);
    auto numbers = numberExpression.globalMatch(pointText);
    double minX = std::numeric_limits<double>::infinity();
    double minY = minX;
    double maxX = -minX;
    double maxY = -minX;
    QVector<double> values;
    while (numbers.hasNext())
      values.push_back(numbers.next().captured().toDouble());
    for (qsizetype i = 0; i + 1 < values.size(); i += 2) {
      minX = std::min(minX, values[i]);
      maxX = std::max(maxX, values[i]);
      minY = std::min(minY, values[i + 1]);
      maxY = std::max(maxY, values[i + 1]);
    }
    if (std::isfinite(minX) && maxX > minX && maxY > minY) {
      const QString id = nodeName.mid(nodeName.indexOf('_') + 1);
      centers.insert(nodeName.startsWith(QStringLiteral("bus_"))
                         ? QStringLiteral("bus:") + id
                         : QStringLiteral("component:") + id,
                     QVariantMap{{QStringLiteral("x"), (minX + maxX) / 2.0},
                                 {QStringLiteral("y"), (minY + maxY) / 2.0}});
    }
  }
  return centers;
}

QString decodeSvgAttribute(QString value) {
  const QRegularExpression numericEntity(QStringLiteral("&#(\\d+);"));
  auto matches = numericEntity.globalMatch(value);
  QVector<QPair<QString, QChar>> replacements;
  while (matches.hasNext()) {
    const auto match = matches.next();
    bool ok = false;
    const uint codePoint = match.captured(1).toUInt(&ok);
    if (ok && codePoint <= 0xffff)
      replacements.push_back({match.captured(), QChar(codePoint)});
  }
  for (const auto &replacement : replacements)
    value.replace(replacement.first, replacement.second);
  value.replace(QStringLiteral("&quot;"), QStringLiteral("\""));
  value.replace(QStringLiteral("&apos;"), QStringLiteral("'"));
  value.replace(QStringLiteral("&lt;"), QStringLiteral("<"));
  value.replace(QStringLiteral("&gt;"), QStringLiteral(">"));
  value.replace(QStringLiteral("&amp;"), QStringLiteral("&"));
  return value;
}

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

QVariantMap extractComponentTooltips(const QString &svg) {
  QVariantMap result;
  const QRegularExpression componentExpression(QStringLiteral(
      "<title>component_([^<]+)</title>(?:(?!<title>).){0,2000}?"
      "xlink:title=\"([^\"]*)\""));
  auto matches = componentExpression.globalMatch(svg);
  while (matches.hasNext()) {
    const auto match = matches.next();
    const QString id = decodeSvgAttribute(match.captured(1));
    const QStringList lines = decodeSvgAttribute(match.captured(2)).split('\n');
    if (id.isEmpty() || lines.size() < 2)
      continue;
    QVariantMap parameters;
    bool inParameters = false;
    for (qsizetype lineIndex = 2; lineIndex < lines.size(); ++lineIndex) {
      const QString line = lines[lineIndex].trimmed();
      if (line == QStringLiteral("Parameters:") ||
          line == QStringLiteral("Setpoints / Ratings:")) {
        inParameters = true;
        continue;
      }
      if (!inParameters || line.isEmpty() || line.startsWith('('))
        continue;
      const qsizetype separator = line.indexOf(QStringLiteral(": "));
      if (separator <= 0)
        continue;
      QString key = line.left(separator).trimmed();
      const QString normalizedKey = key.toLower();
      const QString normalizedType = lines[1].trimmed().toLower();
      if (normalizedType.contains(QStringLiteral("load"))) {
        if (normalizedKey == QStringLiteral("p"))
          key = QStringLiteral("activePowerW");
        else if (normalizedKey == QStringLiteral("q"))
          key = QStringLiteral("reactivePowerVar");
        else if (normalizedKey == QStringLiteral("v_nom"))
          key = QStringLiteral("nominalVoltageV");
      } else if (normalizedKey == QStringLiteral("p_ref")) {
        key = QStringLiteral("activePowerSetpointW");
      } else if (normalizedKey == QStringLiteral("q_ref")) {
        key = QStringLiteral("reactivePowerSetpointVar");
      } else if (normalizedKey == QStringLiteral("nominal_voltage_v")) {
        key = QStringLiteral("nominalVoltageV");
      } else if (normalizedType.contains(QStringLiteral("ssn_gfm")) &&
                 key.contains(QLatin1Char('_'))) {
        key.clear();
        bool uppercaseNext = false;
        for (const QChar character : normalizedKey) {
          if (character == QLatin1Char('_')) {
            uppercaseNext = true;
            continue;
          }
          key.append(uppercaseNext ? character.toUpper() : character);
          uppercaseNext = false;
        }
      }
      parameters.insert(key, line.mid(separator + 2).trimmed());
    }
    result.insert(id, QVariantMap{
                          {QStringLiteral("name"), lines.front().trimmed()},
                          {QStringLiteral("modelType"), lines[1].trimmed()},
                          {QStringLiteral("parameters"), parameters}});
  }
  return result;
}

QVariantList parseRoutePath(const QString &path) {
  QVariantList points;
  const QRegularExpression tokenExpression(QStringLiteral(
      "([MLQ])|([-+]?(?:[0-9]*\\.)?[0-9]+(?:[eE][-+]?[0-9]+)?)"));
  auto tokens = tokenExpression.globalMatch(path);
  QVector<QString> items;
  while (tokens.hasNext()) {
    const auto token = tokens.next();
    items.push_back(token.captured(1).isEmpty() ? token.captured(2)
                                                : token.captured(1));
  }
  qsizetype index = 0;
  while (index < items.size()) {
    const QString command = items[index++];
    if (command == QStringLiteral("M") || command == QStringLiteral("L")) {
      if (index + 1 >= items.size())
        break;
      const double x = items[index++].toDouble();
      const double y = items[index++].toDouble();
      points.push_back(
          QVariantMap{{QStringLiteral("x"), x}, {QStringLiteral("y"), y}});
    } else if (command == QStringLiteral("Q")) {
      if (index + 3 >= items.size())
        break;
      index += 2; // Quadratic control point: preserve the bridge endpoint only.
      const double x = items[index++].toDouble();
      const double y = items[index++].toDouble();
      points.push_back(
          QVariantMap{{QStringLiteral("x"), x}, {QStringLiteral("y"), y}});
    }
  }
  return points;
}

QVariantMap extractRoutes(const QString &svg) {
  QVariantMap routes;
  const QRegularExpression titleExpression(
      QStringLiteral("<title>((?:bus_[^<]+)&#45;&gt;(?:component_[^<]+)|(?:"
                     "component_[^<]+)&#45;&gt;(?:bus_[^<]+))</title>"));
  const QRegularExpression pathExpression(
      QStringLiteral("<path[^>]*\\bd=\"([^\"]+)\""));
  auto titles = titleExpression.globalMatch(svg);
  while (titles.hasNext()) {
    const auto title = titles.next();
    const qsizetype groupEnd =
        svg.indexOf(QStringLiteral("</g>"), title.capturedEnd());
    if (groupEnd < 0)
      continue;
    const QString group =
        svg.mid(title.capturedEnd(), groupEnd - title.capturedEnd());
    const auto path = pathExpression.match(group);
    if (!path.hasMatch())
      continue;
    const QStringList endpoints =
        title.captured(1).split(QStringLiteral("&#45;&gt;"));
    if (endpoints.size() != 2)
      continue;
    const QString first = endpoints[0];
    const QString second = endpoints[1];
    const QString busNode =
        first.startsWith(QStringLiteral("bus_")) ? first : second;
    const QString componentNode =
        first.startsWith(QStringLiteral("component_")) ? first : second;
    const QString busId = busNode.mid(4);
    const QString componentId = componentNode.mid(10);
    QVariantList points = parseRoutePath(path.captured(1));
    // Graphviz orders edges according to the topology's internal node order.
    // The canvas always draws a cable bus-to-component, so normalize the SVG
    // route direction before it reaches QML.
    if (first.startsWith(QStringLiteral("component_")))
      std::reverse(points.begin(), points.end());
    routes.insert(componentId + QLatin1Char('|') + busId, points);
  }
  return routes;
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

#ifdef WITH_GRAPHVIZ
struct LayoutDevice {
  QString id;
  QString kind;
  QString label;
  QString from;
  QString to;
  QString bus;
  QPointF initialPosition;
  bool hasInitialPosition = false;
};

struct LayoutTopologyInput {
  QStringList busIds;
  QMap<QString, QVariantMap> busRecords;
  QVector<LayoutDevice> devices;
};

struct ComponentLayoutGeometry {
  QRectF symbolBounds;
  QRectF labelBounds;
  QRectF occupiedBounds;
  QVector<QPointF> connectionAnchors;
};

ComponentLayoutGeometry componentLayoutGeometry(const LayoutDevice &device,
                                                const QPointF &center,
                                                int rotationDeg,
                                                double clearance) {
  const bool piLine = device.kind == QStringLiteral("line") ||
                      device.id.contains(QStringLiteral("line"),
                                         Qt::CaseInsensitive);
  double width = 100.0;
  double height = piLine ? 20.0 : 100.0;
  if (ComponentGeometry::hasOddQuarterTurn(rotationDeg))
    std::swap(width, height);
  const double labelWidth =
      std::clamp(device.label.size() * 6.0, 60.0, 180.0);
  const QRectF symbol(center.x() - width / 2.0,
                      center.y() - height / 2.0, width, height);
  const bool verticalArtwork = device.kind == QStringLiteral("source") ||
                               device.kind == QStringLiteral("generator");
  const bool verticalTerminals =
      ComponentGeometry::componentPortsAreVertical(verticalArtwork,
                                                   rotationDeg);
  // Place text beside a vertical two-port symbol so it cannot cover the
  // lower terminal's exit corridor. Horizontal symbols keep their label
  // underneath, clear of the left/right terminal axis.
  const QRectF label = verticalTerminals
      ? QRectF(symbol.right() + 2.0, center.y() - 8.0, labelWidth, 16.0)
      : QRectF(center.x() - labelWidth / 2.0, symbol.bottom() + 2.0,
               labelWidth, 16.0);
  QVector<QPointF> anchors;
  if (verticalTerminals) {
    anchors = {
        center + ComponentGeometry::componentPortOffset(
                     true, true, rotationDeg, 2, 1.0, 1.0),
        center + ComponentGeometry::componentPortOffset(
                     true, true, rotationDeg, 3, 1.0, 1.0)};
  } else {
    anchors = {
        center + ComponentGeometry::componentPortOffset(
                     true, true, rotationDeg, 0, 1.0, 1.0),
        center + ComponentGeometry::componentPortOffset(
                     true, true, rotationDeg, 1, 1.0, 1.0)};
  }
  // The legacy canvas card keeps a fixed outer footprint even when its
  // symbol artwork rotates. Reserve that footprint alongside the IEC symbol
  // and label so layouts remain collision-free in either display style.
  const QRectF legacyCard(center.x() - 46.0, center.y() - 27.0, 92.0, 54.0);
  const QRectF occupied = symbol.united(label).united(legacyCard)
                              .adjusted(-clearance / 2.0, -clearance / 2.0,
                                        clearance / 2.0, clearance / 2.0);
  return {symbol, label, occupied, anchors};
}

QRectF busbarLayoutBounds(const QPointF &center, int rotationDeg,
                          double length) {
  // Rotation 90 uses a vertical bar with its long connection edges on the
  // left/right; rotation 0 uses a horizontal bar with top/bottom edges.
  const bool verticalBar = ComponentGeometry::busbarIsVertical(rotationDeg);
  const double width = verticalBar ? 100.0 : length;
  const double height = verticalBar ? length : 100.0;
  return QRectF(center.x() - width / 2.0,
                center.y() - height / 2.0 - 5.0, width, height + 12.0);
}

bool axisAlignedSegmentIntersectsRect(const QPointF &first,
                                      const QPointF &second,
                                      const QRectF &rectangle) {
  if (std::abs(first.x() - second.x()) < 1e-7) {
    const double low = std::min(first.y(), second.y());
    const double high = std::max(first.y(), second.y());
    return first.x() >= rectangle.left() && first.x() <= rectangle.right() &&
           high >= rectangle.top() && low <= rectangle.bottom();
  }
  if (std::abs(first.y() - second.y()) < 1e-7) {
    const double low = std::min(first.x(), second.x());
    const double high = std::max(first.x(), second.x());
    return first.y() >= rectangle.top() && first.y() <= rectangle.bottom() &&
           high >= rectangle.left() && low <= rectangle.right();
  }
  return true;
}

struct RouteState {
  int x = 0;
  int y = 0;
  int direction = 0;
};

struct RouteQueueEntry {
  double score = 0.0;
  int nodeIndex = -1;
};

struct RouteSearchNode {
  RouteState state;
  double cost = std::numeric_limits<double>::infinity();
  int previousIndex = -1;
};

struct RouteQueueLater {
  bool operator()(const RouteQueueEntry &a, const RouteQueueEntry &b) const {
    return a.score > b.score;
  }
};

qint64 routeStateKey(const RouteState &state) {
  constexpr quint64 coordinateMask = (1u << 21) - 1u;
  const quint64 x = static_cast<quint32>(state.x) & coordinateMask;
  const quint64 y = static_cast<quint32>(state.y) & coordinateMask;
  return static_cast<qint64>((x << 24) | (y << 3) |
                             static_cast<quint64>(state.direction));
}

qint64 routeCellKey(int x, int y) {
  return static_cast<qint64>(
      (static_cast<quint64>(static_cast<quint32>(x)) << 32) |
      static_cast<quint32>(y));
}

QVector<QPointF> routeGridAStar(const QPointF &start, const QPointF &goal,
                               const QSet<qint64> &blockedCells, double grid) {
  const RouteState initial{static_cast<int>(std::llround(start.x() / grid)),
                           static_cast<int>(std::llround(start.y() / grid)), 0};
  const RouteState target{static_cast<int>(std::llround(goal.x() / grid)),
                          static_cast<int>(std::llround(goal.y() / grid)), 0};
  if (blockedCells.contains(routeCellKey(initial.x, initial.y)) ||
      blockedCells.contains(routeCellKey(target.x, target.y)))
    return {};
  auto clearManhattanCandidate = [&](const QVector<RouteState> &candidate) {
    for (qsizetype segment = 1; segment < candidate.size(); ++segment) {
      const RouteState a = candidate[segment - 1];
      const RouteState b = candidate[segment];
      const int dx = (b.x > a.x) - (b.x < a.x);
      const int dy = (b.y > a.y) - (b.y < a.y);
      if (dx != 0 && dy != 0)
        return false;
      int x = a.x, y = a.y;
      while (true) {
        if (blockedCells.contains(routeCellKey(x, y)))
          return false;
        if (x == b.x && y == b.y)
          break;
        x += dx;
        y += dy;
      }
    }
    return true;
  };
  QVector<QVector<RouteState>> directCandidates;
  if (initial.x == target.x || initial.y == target.y)
    directCandidates.push_back({initial, target});
  else {
    directCandidates.push_back({initial, {target.x, initial.y, 0}, target});
    directCandidates.push_back({initial, {initial.x, target.y, 0}, target});
  }
  QVector<RouteState> bestDirect;
  for (const QVector<RouteState> &candidate : directCandidates) {
    if (!clearManhattanCandidate(candidate))
      continue;
    // Wire crossings are allowed in a power-system diagram. Prefer the first
    // clear Manhattan path deterministically instead of bending around wires
    // that were routed earlier.
    bestDirect = candidate;
    break;
  }
  if (!bestDirect.isEmpty()) {
    QVector<QPointF> route;
    for (const RouteState &state : bestDirect) {
      const QPointF point(state.x * grid, state.y * grid);
      route.push_back(point);
    }
    return route;
  }
  const std::array<int, 4> dx{1, 0, -1, 0};
  const std::array<int, 4> dy{0, 1, 0, -1};
  auto heuristic = [&](int x, int y) {
    return (std::abs(x - target.x) + std::abs(y - target.y)) * grid;
  };
  for (int padding : {300, 600, 1200, 2400}) {
    const int minX = std::min(initial.x, target.x) - static_cast<int>(padding / grid);
    const int maxX = std::max(initial.x, target.x) + static_cast<int>(padding / grid);
    const int minY = std::min(initial.y, target.y) - static_cast<int>(padding / grid);
    const int maxY = std::max(initial.y, target.y) + static_cast<int>(padding / grid);
    std::priority_queue<RouteQueueEntry, std::vector<RouteQueueEntry>, RouteQueueLater> open;
    QVector<RouteSearchNode> searchNodes;
    QHash<qint64, int> stateIndices;
    const qint64 initialKey = routeStateKey(initial);
    searchNodes.push_back({initial, 0.0, -1});
    stateIndices.insert(initialKey, 0);
    // Keep the heuristic admissible so the first route found is shortest in
    // physical wire length, rather than trading distance for fewer bends.
    constexpr double heuristicWeight = 1.0;
    open.push({heuristicWeight * heuristic(initial.x, initial.y), 0});
    int reached = -1;
    // Bound each route search and keep one compact record per distinct state.
    // The former three-hash representation made a difficult detour consume
    // far more memory than its actual graph requires.
    constexpr int maximumVisitedStates = 100000;
    int visited = 0;
    while (!open.empty() && visited < maximumVisitedStates) {
      const RouteQueueEntry entry = open.top();
      open.pop();
      const RouteSearchNode &currentNode = searchNodes[entry.nodeIndex];
      const int currentIndex = entry.nodeIndex;
      const RouteState current = currentNode.state;
      const double currentCost = currentNode.cost;
      const double queuedScore = entry.score;
      if (queuedScore > currentCost +
                            heuristicWeight * heuristic(current.x, current.y) +
                            1e-9)
        continue;
      ++visited;
      if (current.x == target.x && current.y == target.y) {
        reached = currentIndex;
        break;
      }
      for (int direction = 0; direction < 4; ++direction) {
        const RouteState next{current.x + dx[direction], current.y + dy[direction],
                              direction + 1};
        if (next.x < minX || next.x > maxX || next.y < minY || next.y > maxY)
          continue;
        const qint64 cellKey = routeCellKey(next.x, next.y);
        const bool blocked = blockedCells.contains(cellKey);
        if (blocked)
          continue;
        const qint64 nextKey = routeStateKey(next);
        const double candidateCost = currentCost + grid;
        auto nextIndexIt = stateIndices.find(nextKey);
        int nextIndex = -1;
        if (nextIndexIt == stateIndices.end()) {
          nextIndex = searchNodes.size();
          stateIndices.insert(nextKey, nextIndex);
          searchNodes.push_back({next, candidateCost, currentIndex});
        } else {
          nextIndex = nextIndexIt.value();
          if (candidateCost >= searchNodes[nextIndex].cost)
            continue;
          searchNodes[nextIndex].cost = candidateCost;
          searchNodes[nextIndex].previousIndex = currentIndex;
        }
        open.push({candidateCost +
                       heuristicWeight * heuristic(next.x, next.y),
                   nextIndex});
      }
    }
    if (reached < 0)
      continue;
    QVector<QPointF> route;
    int nodeIndex = reached;
    while (nodeIndex != 0) {
      const RouteSearchNode &node = searchNodes[nodeIndex];
      const RouteState state = node.state;
      route.prepend(QPointF(state.x * grid, state.y * grid));
      nodeIndex = node.previousIndex;
      if (nodeIndex < 0 || nodeIndex >= searchNodes.size())
        return {};
    }
    route.prepend(QPointF(initial.x * grid, initial.y * grid));
    // Remove collinear intermediate grid points before saving the route.
    QVector<QPointF> simplified;
    for (const QPointF &point : route) {
      while (simplified.size() >= 2) {
        const QPointF a = simplified[simplified.size() - 2];
        const QPointF b = simplified.last();
        if ((a.x() == b.x() && b.x() == point.x()) ||
            (a.y() == b.y() && b.y() == point.y()))
          simplified.removeLast();
        else
          break;
      }
      simplified.push_back(point);
    }
    return simplified;
  }
  return {};
}

void setGraphAttribute(Agraph_t *graph, const char *name, const char *value) {
  agsafeset(reinterpret_cast<Agobj_t *>(graph), const_cast<char *>(name),
            const_cast<char *>(value), const_cast<char *>(""));
}

LayoutTopologyInput extractLayoutTopology(const QVariantMap &configuration) {
  LayoutTopologyInput topology;
  QVariantList busValues = configuration.value(QStringLiteral("buses")).toList();
  if (busValues.isEmpty())
    busValues = configuration.value(QStringLiteral("layoutBuses")).toList();
  for (const QVariant &value : busValues) {
    const QVariantMap bus = value.toMap();
    const QString id = bus.value(QStringLiteral("id")).toString();
    if (id.isEmpty() || topology.busRecords.contains(id))
      continue;
    topology.busIds.push_back(id);
    topology.busRecords.insert(id, bus);
  }

  QSet<QString> componentIds;
  auto addDevices = [&](const QVariantList &items, const QString &defaultKind) {
    for (const QVariant &value : items) {
      const QVariantMap item = value.toMap();
      const QString id = item.value(QStringLiteral("id")).toString();
      if (id.isEmpty() || componentIds.contains(id))
        continue;
      const QString kind = item.value(QStringLiteral("kind"), defaultKind).toString();
      QString label = item.value(QStringLiteral("name"),
                                 item.value(QStringLiteral("title"))).toString();
      if (label.isEmpty()) {
        if (kind == QStringLiteral("line")) label = QStringLiteral("PiLine");
        else if (kind == QStringLiteral("transformer")) label = QStringLiteral("Transformer");
        else if (kind == QStringLiteral("source") || kind == QStringLiteral("generator")) label = QStringLiteral("Generator");
        else if (kind == QStringLiteral("load")) label = QStringLiteral("PQ Load");
        else label = id.left(16);
      }
      LayoutDevice device{id, kind, label,
                          item.value(QStringLiteral("from")).toString(),
                          item.value(QStringLiteral("to")).toString(),
                          item.value(QStringLiteral("bus")).toString()};
      bool initialXValid = false;
      bool initialYValid = false;
      const double initialX = item.value(QStringLiteral("x")).toDouble(
          &initialXValid);
      const double initialY = item.value(QStringLiteral("y")).toDouble(
          &initialYValid);
      if (initialXValid && initialYValid && std::isfinite(initialX) &&
          std::isfinite(initialY) && initialX >= 0.0 && initialX <= 1.0 &&
          initialY >= 0.0 && initialY <= 1.0) {
        device.initialPosition = QPointF(initialX, initialY);
        device.hasInitialPosition = true;
      }
      const QVariantList connections =
          item.value(QStringLiteral("connections")).toList();
      if (device.from.isEmpty() && connections.size() > 1)
        device.from = connections[0].toString();
      if (device.to.isEmpty() && connections.size() > 1)
        device.to = connections[1].toString();
      if (device.bus.isEmpty() && connections.size() == 1)
        device.bus = connections.front().toString();
      const bool validOneTerminal =
          (device.from.isEmpty() || device.to.isEmpty()) &&
          !device.bus.isEmpty() && topology.busRecords.contains(device.bus);
      const bool validBranch = !device.from.isEmpty() && !device.to.isEmpty() &&
                               topology.busRecords.contains(device.from) &&
                               topology.busRecords.contains(device.to);
      if (!validOneTerminal && !validBranch)
        continue;
      topology.devices.push_back(device);
      componentIds.insert(id);
    }
  };
  if (!configuration.value(QStringLiteral("baseComponents")).toList().isEmpty())
    addDevices(configuration.value(QStringLiteral("baseComponents")).toList(),
               QStringLiteral("component"));
  addDevices(configuration.value(QStringLiteral("lines")).toList(),
             QStringLiteral("line"));
  addDevices(configuration.value(QStringLiteral("extraLines")).toList(),
             QStringLiteral("line"));
  addDevices(configuration.value(QStringLiteral("transformers")).toList(),
             QStringLiteral("transformer"));
  addDevices(configuration.value(QStringLiteral("extraTransformers")).toList(),
             QStringLiteral("transformer"));
  addDevices(configuration.value(QStringLiteral("loads")).toList(),
             QStringLiteral("load"));
  addDevices(configuration.value(QStringLiteral("extraLoads")).toList(),
             QStringLiteral("load"));
  addDevices(configuration.value(QStringLiteral("generators")).toList(),
             QStringLiteral("source"));
  addDevices(configuration.value(QStringLiteral("emt3Components")).toList(),
             QStringLiteral("component"));
  const QString sourceBus =
      configuration.value(QStringLiteral("sourceBus")).toString();
  if (!sourceBus.isEmpty() && topology.busRecords.contains(sourceBus) &&
      !std::any_of(topology.devices.cbegin(), topology.devices.cend(),
                   [&](const LayoutDevice &device) {
                     return device.kind == QStringLiteral("source") &&
                            device.bus == sourceBus;
                   }))
    topology.devices.push_back({QStringLiteral("source"),
                                QStringLiteral("source"),
                                QStringLiteral("Slack source"), {}, {},
                                sourceBus});
  return topology;
}

struct GraphvizLayoutCoordinates {
  QMap<QString, QPointF> buses;
  QMap<QString, QPointF> components;
};

GraphvizLayoutCoordinates runGraphvizStressLayout(
    const LayoutTopologyInput &topology) {
  const QStringList &busIds = topology.busIds;
  const QVector<LayoutDevice> &devices = topology.devices;
  GVC_t *context = gvContext();
  if (!context)
    throw std::runtime_error("Graphviz could not initialize its layout context.");
  Agraph_t *graph = agopen(const_cast<char *>("dpsim_gui_layout"), Agundirected,
                           nullptr);
  if (!graph) {
    gvFreeContext(context);
    throw std::runtime_error("Graphviz could not create the topology graph.");
  }

  setGraphAttribute(graph, "mode", "major");
  setGraphAttribute(graph, "overlap", "prism");
  setGraphAttribute(graph, "sep", "+20");
  setGraphAttribute(graph, "start", "42");
  const int layoutNodeCount = busIds.size() + devices.size();
  const int majorIterations = std::clamp(
      70000 / std::max(1, layoutNodeCount), 120, 500);
  const QByteArray majorIterationText = QByteArray::number(majorIterations);
  setGraphAttribute(graph, "maxiter", majorIterationText.constData());
  setGraphAttribute(graph, "splines", "false");
  setGraphAttribute(graph, "outputorder", "nodesfirst");

  QMap<QString, Agnode_t *> nodes;
  QMap<QString, Agnode_t *> componentNodes;
  int nodeNumber = 0;
  for (const QString &id : busIds) {
    const QByteArray name = QByteArray("bus_") + QByteArray::number(nodeNumber++);
    Agnode_t *node = agnode(graph, const_cast<char *>(name.constData()), 1);
    if (!node)
      continue;
    nodes.insert(id, node);
    agsafeset(reinterpret_cast<Agobj_t *>(node), const_cast<char *>("shape"),
              const_cast<char *>("box"), const_cast<char *>("point"));
    agsafeset(reinterpret_cast<Agobj_t *>(node), const_cast<char *>("fixedsize"),
              const_cast<char *>("true"), const_cast<char *>("false"));
    agsafeset(reinterpret_cast<Agobj_t *>(node), const_cast<char *>("width"),
              const_cast<char *>("0.14"), const_cast<char *>("0.08"));
    agsafeset(reinterpret_cast<Agobj_t *>(node), const_cast<char *>("height"),
              const_cast<char *>("1.17"), const_cast<char *>("0.08"));
    agsafeset(reinterpret_cast<Agobj_t *>(node), const_cast<char *>("label"),
              const_cast<char *>(""), const_cast<char *>(""));
  }
  int edgeNumber = 0;
  int componentNumber = 0;
  for (const LayoutDevice &device : devices) {
    const bool hasFrom = nodes.contains(device.from);
    const bool hasTo = nodes.contains(device.to);
    const bool hasBus = nodes.contains(device.bus);
    if ((!hasFrom && !hasTo && !hasBus) ||
        (hasFrom && hasTo && device.from == device.to))
      continue;
    const QByteArray componentName =
        QByteArray("component_") + QByteArray::number(componentNumber++);
    Agnode_t *component =
        agnode(graph, const_cast<char *>(componentName.constData()), 1);
    if (!component)
      continue;
    componentNodes.insert(device.id, component);
    agsafeset(reinterpret_cast<Agobj_t *>(component),
              const_cast<char *>("shape"), const_cast<char *>("box"),
              const_cast<char *>("point"));
    agsafeset(reinterpret_cast<Agobj_t *>(component),
              const_cast<char *>("fixedsize"), const_cast<char *>("true"),
              const_cast<char *>("false"));
    // Graphviz dimensions are in inches. Use the actual aspect ratio of the
    // PiLine SVG while reserving the full 100-unit IEC footprint otherwise.
    const bool piLine = device.kind == QStringLiteral("line") ||
                        device.id.contains(QStringLiteral("line"),
                                           Qt::CaseInsensitive);
    const QByteArray width = QByteArray("1.39");
    const QByteArray height = piLine ? QByteArray("0.28") : QByteArray("1.39");
    agsafeset(reinterpret_cast<Agobj_t *>(component),
              const_cast<char *>("width"), const_cast<char *>(width.constData()),
              const_cast<char *>("1.39"));
    agsafeset(reinterpret_cast<Agobj_t *>(component),
              const_cast<char *>("height"), const_cast<char *>(height.constData()),
              const_cast<char *>("1.39"));
    agsafeset(reinterpret_cast<Agobj_t *>(component),
              const_cast<char *>("label"), const_cast<char *>(""),
              const_cast<char *>(""));
    QVector<Agnode_t *> terminals;
    if (hasFrom) terminals.push_back(nodes.value(device.from));
    if (hasTo) terminals.push_back(nodes.value(device.to));
    if (hasBus && terminals.isEmpty()) terminals.push_back(nodes.value(device.bus));
    for (Agnode_t *terminal : terminals) {
      const QByteArray key = QByteArray("terminal_") + QByteArray::number(edgeNumber++);
      Agedge_t *edge = agedge(graph, terminal, component,
                              const_cast<char *>(key.constData()), 1);
      if (!edge)
        continue;
      const QString len = QString::number(3.5, 'f', 1);
      agsafeset(reinterpret_cast<Agobj_t *>(edge), const_cast<char *>("len"),
                const_cast<char *>(len.toUtf8().constData()),
                const_cast<char *>("3.5"));
      agsafeset(reinterpret_cast<Agobj_t *>(edge), const_cast<char *>("weight"),
                const_cast<char *>("2"), const_cast<char *>("1"));
    }
  }

  if (gvLayout(context, graph, "neato") != 0) {
    agclose(graph);
    gvFreeContext(context);
    throw std::runtime_error("Graphviz neato failed to arrange the network.");
  }
  GraphvizLayoutCoordinates result;
  for (auto it = nodes.cbegin(); it != nodes.cend(); ++it) {
    const pointf point = ND_coord(it.value());
    result.buses.insert(it.key(), QPointF(point.x, point.y));
  }
  for (auto it = componentNodes.cbegin(); it != componentNodes.cend(); ++it) {
    const pointf point = ND_coord(it.value());
    result.components.insert(it.key(), QPointF(point.x, point.y));
  }
  gvFreeLayout(context, graph);
  agclose(graph);
  gvFreeContext(context);
  if (result.buses.isEmpty())
    throw std::runtime_error("Graphviz returned no bus coordinates.");
  return result;
}

QVector<QStringList> biconnectedBusBlocks(
    const QMap<QString, QSet<QString>> &neighbors,
    const QSet<QString> &core) {
  QMap<QString, int> discovery;
  QMap<QString, int> low;
  QMap<QString, QString> parent;
  QVector<QPair<QString, QString>> edgeStack;
  QVector<QStringList> blocks;
  int time = 0;

  auto emitBlock = [&](const QString &stopFirst, const QString &stopSecond) {
    QSet<QString> members;
    while (!edgeStack.isEmpty()) {
      const auto edge = edgeStack.takeLast();
      members.insert(edge.first);
      members.insert(edge.second);
      if ((edge.first == stopFirst && edge.second == stopSecond) ||
          (edge.first == stopSecond && edge.second == stopFirst))
        break;
    }
    if (members.size() < 2)
      return;
    QStringList block = members.values();
    std::sort(block.begin(), block.end());
    blocks.push_back(std::move(block));
  };

  std::function<void(const QString &)> visit = [&](const QString &bus) {
    discovery.insert(bus, ++time);
    low.insert(bus, time);
    QStringList adjacent = neighbors.value(bus).values();
    std::sort(adjacent.begin(), adjacent.end());
    for (const QString &neighbor : adjacent) {
      if (!core.contains(neighbor))
        continue;
      if (!discovery.contains(neighbor)) {
        parent.insert(neighbor, bus);
        edgeStack.push_back({bus, neighbor});
        visit(neighbor);
        low[bus] = std::min(low.value(bus), low.value(neighbor));
        if (low.value(neighbor) >= discovery.value(bus))
          emitBlock(bus, neighbor);
      } else if (parent.value(bus) != neighbor &&
                 discovery.value(neighbor) < discovery.value(bus)) {
        low[bus] = std::min(low.value(bus), discovery.value(neighbor));
        edgeStack.push_back({bus, neighbor});
      }
    }
  };

  QStringList orderedCore = core.values();
  std::sort(orderedCore.begin(), orderedCore.end());
  for (const QString &bus : orderedCore) {
    if (discovery.contains(bus))
      continue;
    parent.insert(bus, {});
    visit(bus);
    if (!edgeStack.isEmpty()) {
      QSet<QString> members;
      while (!edgeStack.isEmpty()) {
        const auto edge = edgeStack.takeLast();
        members.insert(edge.first);
        members.insert(edge.second);
      }
      QStringList block = members.values();
      std::sort(block.begin(), block.end());
      if (block.size() >= 2)
        blocks.push_back(std::move(block));
    }
  }
  return blocks;
}

QMap<QString, QPointF> refineMeshedCore(
    const QMap<QString, QSet<QString>> &neighbors,
    const QSet<QString> &core,
    const QVector<LayoutDevice> &devices,
    const QMap<QString, QPointF> &initialPositions,
    double branchSpacing) {
  QStringList orderedCore = core.values();
  std::sort(orderedCore.begin(), orderedCore.end());
  if (orderedCore.size() < 3)
    return initialPositions;

  const double lengthScale = branchSpacing / 108.0;
  const double repulsionStrength = 15500.0 * lengthScale * lengthScale;
  const double springRestLength = branchSpacing;
  constexpr double springStrength = 0.045;
  constexpr double blockCohesion = 0.010;
  constexpr double gravityStrength = 0.010;
  const double maximumStep = 11.0 * lengthScale;
  constexpr int maximumIterations = 35;
  constexpr double convergenceTolerance = 0.10;
  constexpr int stableIterationsRequired = 3;

  QPointF initialCenter;
  QMap<QString, QPointF> position;
  for (const QString &bus : orderedCore) {
    initialCenter += initialPositions.value(bus);
  }
  initialCenter /= orderedCore.size();
  for (const QString &bus : orderedCore)
    position.insert(bus, (initialPositions.value(bus) - initialCenter) * 0.85);

  const QVector<QStringList> blocks = biconnectedBusBlocks(neighbors, core);
  QMap<QString, int> blockMultiplicity;
  for (const QStringList &block : blocks)
    for (const QString &bus : block)
      ++blockMultiplicity[bus];

  QVector<QPair<QString, QString>> edges;
  for (const LayoutDevice &device : devices) {
    if (core.contains(device.from) && core.contains(device.to) &&
        device.from != device.to)
      edges.push_back({device.from, device.to});
  }

  int stableIterations = 0;
  for (int iteration = 0; iteration < maximumIterations; ++iteration) {
    QMap<QString, QPointF> force;
    for (const QString &bus : orderedCore)
      force.insert(bus, {});

    for (qsizetype first = 0; first < orderedCore.size(); ++first) {
      for (qsizetype second = first + 1; second < orderedCore.size(); ++second) {
        const QString &firstBus = orderedCore[first];
        const QString &secondBus = orderedCore[second];
        QPointF delta = position.value(firstBus) - position.value(secondBus);
        double distanceSquared = QPointF::dotProduct(delta, delta);
        if (distanceSquared < 25.0) {
          delta += QPointF(first < second ? -5.0 : 5.0,
                           first < second ? 5.0 : -5.0);
          distanceSquared = QPointF::dotProduct(delta, delta);
        }
        const double distance = std::sqrt(distanceSquared);
        const QPointF repulsion = delta *
            (repulsionStrength / std::max(1e-9, distanceSquared * distance));
        force[firstBus] += repulsion;
        force[secondBus] -= repulsion;
      }
    }

    for (const auto &edge : edges) {
      const QPointF delta = position.value(edge.second) -
                            position.value(edge.first);
      const double distance = std::max(1.0, QLineF(QPointF(), delta).length());
      const QPointF spring = delta *
          (springStrength * (distance - springRestLength) / distance);
      force[edge.first] += spring;
      force[edge.second] -= spring;
    }

    for (const QStringList &block : blocks) {
      if (block.size() < 2)
        continue;
      QPointF center;
      for (const QString &bus : block)
        center += position.value(bus);
      center /= block.size();
      for (const QString &bus : block) {
        const double articulationFactor =
            blockMultiplicity.value(bus) > 1 ? 0.45 : 1.0;
        force[bus] += (center - position.value(bus)) *
                      (articulationFactor * blockCohesion);
      }
    }

    QPointF center;
    for (const QString &bus : orderedCore)
      center += position.value(bus);
    center /= orderedCore.size();
    double maximumMovement = 0.0;
    for (const QString &bus : orderedCore) {
      force[bus] += (center - position.value(bus)) * gravityStrength;
      const double articulationDamping =
          blockMultiplicity.value(bus) > 1 ? 0.55 : 1.0;
      QPointF step = force.value(bus) * articulationDamping;
      step.setX(std::clamp(step.x(), -maximumStep, maximumStep));
      step.setY(std::clamp(step.y(), -maximumStep, maximumStep));
      maximumMovement = std::max(
          maximumMovement, QLineF(QPointF(), step).length());
      position[bus] += step;
    }
    if (maximumMovement <= convergenceTolerance) {
      if (++stableIterations >= stableIterationsRequired)
        break;
    } else {
      stableIterations = 0;
    }
  }

  QPointF refinedCenter;
  for (const QString &bus : orderedCore)
    refinedCenter += position.value(bus);
  refinedCenter /= orderedCore.size();
  for (const QString &bus : orderedCore)
    position[bus] += initialCenter - refinedCenter;
  return position;
}

QVariantMap graphvizGridLayout(const QVariantMap &configuration,
                               double requestedWidth,
                               double requestedHeight) {
  struct LayoutParameters {
    double gridSpacing = 10.0;
    double minimumClearance = 20.0;
    // Keep a readable 400-unit span between bus attachment centers. The robust
    // scale below prevents an isolated short Graphviz edge from inflating
    // every branch; SVG-aware placement and routing enforce local clearances.
    double minimumBranchSpan = 400.0;
  };
  const LayoutParameters parameters;
  const double grid = parameters.gridSpacing;
  const double clearance = parameters.minimumClearance;
  const double branchSpacing = parameters.minimumBranchSpan;
  const LayoutTopologyInput topology = extractLayoutTopology(configuration);
  const QStringList &busIds = topology.busIds;
  const QVector<LayoutDevice> &devices = topology.devices;
  if (busIds.isEmpty())
    return {};
  QMap<QString, double> busbarLengths;
  for (const QString &id : busIds) {
    // Every IEC bus has fixed terminals at the midpoint of its long edges.
    // Do not enlarge or distribute ports along the bar based on its degree.
    busbarLengths.insert(id, 100.0);
  }
  const GraphvizLayoutCoordinates graphviz = runGraphvizStressLayout(topology);
  QMap<QString, QPointF> rawPositions = graphviz.buses;
  QMap<QString, QPointF> rawComponentPositions = graphviz.components;
  bool hasSeededPositions = true;
  for (const QString &id : busIds) {
    const QVariantMap bus = topology.busRecords.value(id);
    bool xValid = false;
    bool yValid = false;
    const double x = bus.value(QStringLiteral("x")).toDouble(&xValid);
    const double y = bus.value(QStringLiteral("y")).toDouble(&yValid);
    if (!xValid || !yValid || !std::isfinite(x) || !std::isfinite(y) ||
        x < 0.0 || x > 1.0 || y < 0.0 || y > 1.0) {
      hasSeededPositions = false;
      break;
    }
  }
  if (hasSeededPositions) {
    for (const LayoutDevice &device : devices)
      if (!device.hasInitialPosition) {
        hasSeededPositions = false;
        break;
      }
  }
  if (hasSeededPositions) {
    // The native C++ renderer provides a topology-aware starting diagram.
    // Preserve its structure when it is complete, while recalculating IEC
    // orientations and all orthogonal wire routes below. Rebuilding a known
    // good imported graph from an unseeded force layout can make it much less
    // readable, especially for compact meshed networks.
    for (const QString &id : busIds) {
      const QVariantMap bus = topology.busRecords.value(id);
      rawPositions.insert(
          id, QPointF(bus.value(QStringLiteral("x")).toDouble() * requestedWidth,
                      bus.value(QStringLiteral("y")).toDouble() * requestedHeight));
    }
    for (const LayoutDevice &device : devices)
      rawComponentPositions.insert(
          device.id,
          QPointF(device.initialPosition.x() * requestedWidth,
                  device.initialPosition.y() * requestedHeight));
  }

  // Neato's force layout often returns a nearly square embedding even when
  // the canvas and imported grid are substantially wider. Spread the bus
  // embedding horizontally toward the requested canvas aspect before grid
  // snapping, collision resolution, and routing. This remains topology
  // generic and bounded, and all resulting geometry still lands on the same
  // logical grid.
  double rawMinX = std::numeric_limits<double>::infinity();
  double rawMinY = rawMinX;
  double rawMaxX = -rawMinX;
  double rawMaxY = -rawMinX;
  for (const QPointF &point : rawPositions) {
    rawMinX = std::min(rawMinX, point.x());
    rawMaxX = std::max(rawMaxX, point.x());
    rawMinY = std::min(rawMinY, point.y());
    rawMaxY = std::max(rawMaxY, point.y());
  }
  const double rawWidth = std::max(1.0, rawMaxX - rawMinX);
  const double rawHeight = std::max(1.0, rawMaxY - rawMinY);
  const double requestedAspect = requestedWidth > 0.0 && requestedHeight > 0.0
      ? requestedWidth / requestedHeight
      : 1.0;
  const double horizontalSpread = hasSeededPositions
      ? 1.0
      : std::clamp(requestedAspect / (rawWidth / rawHeight), 1.0, 1.8);
  auto scaledRawPosition = [horizontalSpread](const QPointF &point,
                                               double scale) {
    return QPointF(point.x() * scale * horizontalSpread,
                   point.y() * scale);
  };

  double minimumLinkedDistance = std::numeric_limits<double>::infinity();
  for (const LayoutDevice &device : devices) {
    if (device.from.isEmpty() || device.to.isEmpty() ||
        !rawPositions.contains(device.from) || !rawPositions.contains(device.to))
      continue;
    minimumLinkedDistance = std::min(
        minimumLinkedDistance,
        QLineF(rawPositions.value(device.from),
               rawPositions.value(device.to)).length());
  }
  double scale = 0.65;
  if (std::isfinite(minimumLinkedDistance) && minimumLinkedDistance > 0)
    scale = std::max(scale, branchSpacing / minimumLinkedDistance);

  QMap<QString, QPointF> busPoints;
  double minX = std::numeric_limits<double>::infinity();
  double minY = minX;
  double maxX = -minX;
  double maxY = -minX;
  for (const QString &id : busIds) {
    const QPointF raw = scaledRawPosition(rawPositions.value(id), scale);
    const QPointF point(std::round(raw.x() / grid) * grid,
                        std::round(raw.y() / grid) * grid);
    busPoints.insert(id, point);
    minX = std::min(minX, point.x()); maxX = std::max(maxX, point.x());
    minY = std::min(minY, point.y()); maxY = std::max(maxY, point.y());
  }

  // Separate the meshed backbone from its radial branches. Neato gives us a
  // stable starting embedding for a meshed core; terminal trees are then
  // arranged outside that core in deterministic lanes. Simple-cycle cores use
  // an explicit ellipse, which preserves the closed-loop structure of compact
  // transmission grids such as IEEE9 without benchmark-specific coordinates.
  QMap<QString, QSet<QString>> neighborSets;
  for (const QString &id : busIds)
    neighborSets.insert(id, {});
  for (const LayoutDevice &device : devices) {
    if (device.from.isEmpty() || device.to.isEmpty() ||
        device.from == device.to || !neighborSets.contains(device.from) ||
        !neighborSets.contains(device.to))
      continue;
    neighborSets[device.from].insert(device.to);
    neighborSets[device.to].insert(device.from);
  }
  QMap<QString, int> remainingDegree;
  QSet<QString> coreBuses;
  std::queue<QString> leafBuses;
  for (const QString &id : busIds) {
    const int degree = neighborSets.value(id).size();
    remainingDegree.insert(id, degree);
    if (degree <= 1)
      leafBuses.push(id);
    else
      coreBuses.insert(id);
  }
  while (!leafBuses.empty()) {
    const QString leaf = leafBuses.front();
    leafBuses.pop();
    if (!coreBuses.remove(leaf))
      continue;
    for (const QString &neighbor : neighborSets.value(leaf)) {
      if (!coreBuses.contains(neighbor))
        continue;
      const int degree = remainingDegree.value(neighbor) - 1;
      remainingDegree.insert(neighbor, degree);
      if (degree <= 1)
        leafBuses.push(neighbor);
    }
  }
  if (coreBuses.size() >= 3 && !hasSeededPositions) {
    QStringList orderedCore = coreBuses.values();
    std::sort(orderedCore.begin(), orderedCore.end());
    bool simpleCycle = std::all_of(
        orderedCore.cbegin(), orderedCore.cend(), [&](const QString &id) {
          int coreDegree = 0;
          for (const QString &neighbor : neighborSets.value(id))
            if (coreBuses.contains(neighbor)) ++coreDegree;
          return coreDegree == 2;
        });
    QStringList cycleOrder;
    if (simpleCycle) {
      const QString start = orderedCore.front();
      QString previous;
      QString current = start;
      QSet<QString> visited;
      for (qsizetype step = 0; step <= orderedCore.size(); ++step) {
        if (visited.contains(current))
          break;
        visited.insert(current);
        cycleOrder.push_back(current);
        QStringList nextCandidates = neighborSets.value(current).values();
        nextCandidates.removeAll(previous);
        std::sort(nextCandidates.begin(), nextCandidates.end());
        if (nextCandidates.isEmpty())
          break;
        const QString next = nextCandidates.front();
        previous = current;
        current = next;
        if (current == start)
          break;
      }
      simpleCycle = cycleOrder.size() == orderedCore.size() &&
                    current == start;
    }
    QPointF coreCenter;
    for (const QString &id : orderedCore)
      coreCenter += busPoints.value(id);
    coreCenter /= orderedCore.size();
    if (simpleCycle) {
      constexpr double pi = 3.14159265358979323846;
      const double radius = std::max(
          branchSpacing,
          branchSpacing / (2.0 * std::sin(pi / cycleOrder.size())));
      for (qsizetype index = 0; index < cycleOrder.size(); ++index) {
        const double angle = -0.5 * pi +
            2.0 * pi * static_cast<double>(index) / cycleOrder.size();
        const QPointF point(
            coreCenter.x() + radius * horizontalSpread * std::cos(angle),
            coreCenter.y() + radius * std::sin(angle));
        busPoints.insert(cycleOrder[index],
                         QPointF(std::round(point.x() / grid) * grid,
                                 std::round(point.y() / grid) * grid));
      }
    } else {
      const QMap<QString, QPointF> refinedCore = refineMeshedCore(
          neighborSets, coreBuses, devices, busPoints, branchSpacing);
      coreCenter = {};
      for (const QString &id : orderedCore) {
        const QPointF point = refinedCore.value(id, busPoints.value(id));
        busPoints.insert(id,
                         QPointF(std::round(point.x() / grid) * grid,
                                 std::round(point.y() / grid) * grid));
        coreCenter += busPoints.value(id);
      }
      coreCenter /= orderedCore.size();
      struct RadialBranch {
        QString bus;
        QString parent;
        QPointF outward;
        QPointF side;
      };
      QVector<RadialBranch> frontier;
      QSet<QString> placedExternal;
      for (const QString &parent : orderedCore) {
        QPointF outward = busPoints.value(parent) - coreCenter;
        if (QLineF(QPointF(), outward).length() < grid) {
          outward = QPointF(1.0, 0.0);
          const QStringList coreNeighbors = [&]() {
            QStringList result;
            for (const QString &neighbor : neighborSets.value(parent))
              if (coreBuses.contains(neighbor)) result.push_back(neighbor);
            std::sort(result.begin(), result.end());
            return result;
          }();
          if (coreNeighbors.size() >= 2)
            outward = busPoints.value(coreNeighbors.last()) -
                      busPoints.value(coreNeighbors.front());
        }
        const double length = std::max(1.0, QLineF(QPointF(), outward).length());
        outward /= length;
        const QPointF side(-outward.y(), outward.x());
        QStringList children;
        for (const QString &neighbor : neighborSets.value(parent))
          if (!coreBuses.contains(neighbor)) children.push_back(neighbor);
        std::sort(children.begin(), children.end());
        for (const QString &child : children) {
          if (placedExternal.contains(child))
            continue;
          placedExternal.insert(child);
          frontier.push_back({child, parent, outward, side});
        }
      }
      while (!frontier.isEmpty()) {
        const RadialBranch branch = frontier.front();
        frontier.pop_front();
        const QPointF parentPoint = busPoints.value(branch.parent);
        QStringList siblings;
        for (const QString &neighbor : neighborSets.value(branch.parent))
          if (!coreBuses.contains(neighbor)) siblings.push_back(neighbor);
        std::sort(siblings.begin(), siblings.end());
        const qsizetype siblingIndex = siblings.indexOf(branch.bus);
        const double lane = (static_cast<double>(siblingIndex) -
                             0.5 * static_cast<double>(siblings.size() - 1)) *
                            branchSpacing * 0.55;
        const QPointF point = parentPoint + branch.outward * branchSpacing +
                              branch.side * lane;
        busPoints.insert(branch.bus,
                         QPointF(std::round(point.x() / grid) * grid,
                                 std::round(point.y() / grid) * grid));
        QStringList children;
        for (const QString &neighbor : neighborSets.value(branch.bus))
          if (!coreBuses.contains(neighbor) && neighbor != branch.parent &&
              !placedExternal.contains(neighbor))
            children.push_back(neighbor);
        std::sort(children.begin(), children.end());
        for (const QString &child : children) {
          placedExternal.insert(child);
          frontier.push_back({child, branch.bus, branch.outward, branch.side});
        }
      }
    }
  }
  auto calculateBusRotations = [&](const QMap<QString, QPointF> &coordinates) {
    QMap<QString, int> rotations;
    QMap<QString, std::array<double, 3>> evidenceByBus;
    for (const LayoutDevice &device : devices) {
      if (device.from.isEmpty() || device.to.isEmpty() ||
          !coordinates.contains(device.from) ||
          !coordinates.contains(device.to))
        continue;
      const QPointF delta = coordinates.value(device.to) -
                            coordinates.value(device.from);
      for (const QString &id : {device.from, device.to}) {
        if (!evidenceByBus.contains(id))
          evidenceByBus.insert(id, {0.0, 0.0, 0.0});
        auto &evidence = evidenceByBus[id];
        evidence[0] += delta.x() * delta.x();
        evidence[1] += delta.x() * delta.y();
        evidence[2] += delta.y() * delta.y();
      }
    }
    for (const QString &id : busIds) {
      const auto evidence = evidenceByBus.value(id, {0.0, 0.0, 0.0});
      const double angle = 0.5 * std::atan2(2.0 * evidence[1],
                                           evidence[0] - evidence[2]);
      const bool branchHorizontal = std::abs(std::cos(angle)) >=
                                    std::abs(std::sin(angle));
      rotations.insert(id, branchHorizontal ? 90 : 0);
    }
    return rotations;
  };
  QMap<QString, int> busRotations = calculateBusRotations(busPoints);

  // Resolve bus symbol overlaps on the same logical grid. The deterministic
  // order and fixed search rings keep repeated Auto Layout runs stable.
  QStringList orderedBusIds = busIds;
  std::stable_sort(orderedBusIds.begin(), orderedBusIds.end(),
                   [&](const QString &a, const QString &b) {
    auto degree = [&](const QString &id) {
      int count = 0;
      for (const LayoutDevice &d : devices)
        if (d.from == id || d.to == id || d.bus == id) ++count;
      return count;
    };
    const int da = degree(a), db = degree(b);
    return da == db ? a < b : da > db;
  });
  QMap<QString, QPointF> settledBuses;
  for (const QString &id : orderedBusIds) {
    const QPointF origin = busPoints.value(id);
    QPointF chosen = origin;
    auto isFree = [&](const QPointF &candidate) {
      const QRectF candidateBounds =
          busbarLayoutBounds(candidate, busRotations.value(id, 0),
                             busbarLengths.value(id))
              .adjusted(-clearance, -clearance, clearance, clearance);
      for (auto it = settledBuses.cbegin(); it != settledBuses.cend(); ++it) {
        // Reserve room for each bus symbol plus its obstacle-aware wire
        // clearance. Tighter spacing can make adjacent routing obstacles form
        // a continuous wall even when the bus artwork itself does not touch.
        const QRectF otherBounds =
            busbarLayoutBounds(it.value(), busRotations.value(it.key(), 0),
                               busbarLengths.value(it.key()))
                .adjusted(-clearance, -clearance, clearance, clearance);
        if (candidateBounds.intersects(otherBounds))
          return false;
      }
      for (const LayoutDevice &device : devices) {
        const QString other = device.from == id ? device.to
                              : device.to == id ? device.from : QString{};
        if (!other.isEmpty() && settledBuses.contains(other) &&
            QLineF(candidate, settledBuses.value(other)).length() < branchSpacing)
          return false;
      }
      return true;
    };
    if (!isFree(chosen)) {
      bool found = false;
      for (int radius = 1; radius <= 100 && !found; ++radius) {
        for (int dx = -radius; dx <= radius && !found; ++dx) {
          for (int dy = -radius; dy <= radius; ++dy) {
            if (std::max(std::abs(dx), std::abs(dy)) != radius) continue;
            const QPointF candidate(origin.x() + dx * grid, origin.y() + dy * grid);
            if (isFree(candidate)) { chosen = candidate; found = true; break; }
          }
        }
      }
      if (!found)
        throw std::runtime_error("Grid placement could not separate overlapping buses.");
    }
    settledBuses.insert(id, chosen);
  }
  busRotations = calculateBusRotations(settledBuses);

  QMap<QString, QPointF> componentPoints;
  QMap<QString, int> componentRotations;
  for (const LayoutDevice &device : devices) {
    if (!rawComponentPositions.contains(device.id))
      continue;
    QPointF busDisplacement;
    int connectedBusCount = 0;
    for (const QString &busId : {device.from, device.to, device.bus}) {
      if (busId.isEmpty() || !rawPositions.contains(busId) ||
          !settledBuses.contains(busId))
        continue;
      // Graphviz's equipment node is positioned relative to its terminals.
      // Bus collision resolution may move those terminals afterwards. Carry
      // the equipment by their mean displacement so the electrical branch
      // remains attached to the same part of the topology rather than being
      // left behind at the stale Graphviz coordinate.
      busDisplacement += settledBuses.value(busId) -
                         scaledRawPosition(rawPositions.value(busId), scale);
      ++connectedBusCount;
    }
    if (connectedBusCount > 0)
      busDisplacement /= connectedBusCount;
    QPointF rawComponent =
        scaledRawPosition(rawComponentPositions.value(device.id), scale) +
        busDisplacement;
    if (!device.from.isEmpty() && !device.to.isEmpty() &&
        settledBuses.contains(device.from) && settledBuses.contains(device.to))
      rawComponent = (settledBuses.value(device.from) +
                      settledBuses.value(device.to)) * 0.5;
    QPointF point(std::round(rawComponent.x() / grid) * grid,
                  std::round(rawComponent.y() / grid) * grid);
    double angle = 0.0;
    if (!device.from.isEmpty() && !device.to.isEmpty() &&
        settledBuses.contains(device.from) && settledBuses.contains(device.to)) {
      const QPointF a = settledBuses.value(device.from);
      const QPointF b = settledBuses.value(device.to);
      const QPointF delta = b - a;
      angle = std::atan2(delta.y(), delta.x());
    } else {
      const QString busId = !device.bus.isEmpty()
                                ? device.bus
                                : (!device.from.isEmpty() ? device.from : device.to);
      if (!settledBuses.contains(busId))
        continue;
      const QPointF delta = point - settledBuses.value(busId);
      angle = std::atan2(delta.y(), delta.x());
    }
    componentPoints.insert(device.id, point);
    const bool oneTerminal = device.from.isEmpty() || device.to.isEmpty();
    const bool verticalBranch = std::abs(std::sin(angle)) >
                                std::abs(std::cos(angle));
    const bool symbolVertical = device.kind == QStringLiteral("source") ||
                                device.kind == QStringLiteral("generator");
    componentRotations.insert(
        device.id, oneTerminal
                       ? (verticalBranch == symbolVertical ? 0 : 90)
                       : (verticalBranch ? 90 : 0));
  }

  QMap<QString, LayoutDevice> devicesById;
  for (const LayoutDevice &device : devices)
    devicesById.insert(device.id, device);
  auto componentGeometry = [&](const QString &id, const QPointF &center) {
    return componentLayoutGeometry(devicesById.value(id), center,
                                   componentRotations.value(id, 0), clearance);
  };
  auto componentBounds = [&](const QString &id, const QPointF &center) {
    return componentGeometry(id, center).occupiedBounds;
  };
  QVector<QRectF> fixedObstacles;
  for (auto bus = settledBuses.cbegin(); bus != settledBuses.cend(); ++bus)
    fixedObstacles.push_back(
        busbarLayoutBounds(bus.value(), busRotations.value(bus.key(), 0),
                           busbarLengths.value(bus.key()))
                                .adjusted(-clearance, -clearance,
                                          clearance, clearance));
  QStringList componentOrder = componentPoints.keys();
  std::sort(componentOrder.begin(), componentOrder.end());
  QVector<QRectF> placedComponents;
  QVector<QRectF> placedRoutingSymbols;
  QVector<QRectF> placedTerminalCorridors;
  auto terminalCorridors = [&](const QString &id, const QPointF &center) {
    QVector<QRectF> corridors;
    if (!devicesById.contains(id))
      return corridors;
    const LayoutDevice &device = devicesById[id];
    QStringList buses;
    if (!device.from.isEmpty()) buses.push_back(device.from);
    if (!device.to.isEmpty()) buses.push_back(device.to);
    if (!device.bus.isEmpty()) buses.push_back(device.bus);
    for (const QString &busId : buses) {
      if (!settledBuses.contains(busId)) continue;
      const QPointF delta = settledBuses.value(busId) - center;
      int side = 0;
      if (device.from.isEmpty() || device.to.isEmpty()) {
        side = std::abs(delta.x()) >= std::abs(delta.y())
                   ? (delta.x() < 0.0 ? 0 : 1)
                   : (delta.y() < 0.0 ? 2 : 3);
      } else if (ComponentGeometry::hasOddQuarterTurn(
                     componentRotations.value(id, 0))) {
        side = delta.y() < 0.0 ? 2 : 3;
      } else {
        side = delta.x() < 0.0 ? 0 : 1;
      }
      QPointF direction;
      switch (side) {
      case 0: direction = QPointF(-1.0, 0.0); break;
      case 1: direction = QPointF(1.0, 0.0); break;
      case 2: direction = QPointF(0.0, -1.0); break;
      default: direction = QPointF(0.0, 1.0); break;
      }
      const QPointF anchor = ComponentGeometry::componentPortOffset(
          true, true, componentRotations.value(id, 0), side, 1.0, 1.0);
      const QRectF corridor(center + anchor,
                            center + direction * 120.0);
      // Include extra placement clearance so a later symbol cannot occupy
      // the router's 20-unit terminal exit corridor.
      corridors.push_back(corridor.normalized().adjusted(-15.0, -15.0,
                                                          15.0, 15.0));
    }
    return corridors;
  };
  for (const QString &id : componentOrder) {
    const QPointF preferred = componentPoints.value(id);
    QPointF chosen = preferred;
    auto isFree = [&](const QPointF &candidate) {
      const QRectF bounds = componentBounds(id, candidate);
      for (const QRectF &obstacle : fixedObstacles)
        if (bounds.intersects(obstacle)) return false;
      for (const QRectF &obstacle : placedComponents)
        if (bounds.intersects(obstacle)) return false;
      for (const QRectF &corridor : placedTerminalCorridors)
        if (bounds.intersects(corridor)) return false;
      const auto corridors = terminalCorridors(id, candidate);
      for (const QRectF &corridor : corridors) {
        for (const QRectF &obstacle : fixedObstacles)
          if (corridor.intersects(obstacle)) return false;
        for (const QRectF &obstacle : placedRoutingSymbols)
          if (corridor.intersects(obstacle)) return false;
      }
      return true;
    };
    if (!isFree(chosen)) {
      bool found = false;
      for (int radius = 1; radius <= 120 && !found; ++radius) {
        for (int dx = -radius; dx <= radius && !found; ++dx) {
          for (int dy = -radius; dy <= radius; ++dy) {
            if (std::max(std::abs(dx), std::abs(dy)) != radius) continue;
            const QPointF candidate(preferred.x() + dx * grid,
                                    preferred.y() + dy * grid);
            if (isFree(candidate)) { chosen = candidate; found = true; break; }
          }
        }
      }
      if (!found)
        throw std::runtime_error(
            "SVG-aware grid placement could not resolve component collisions.");
    }
    componentPoints[id] = chosen;
    placedComponents.push_back(componentBounds(id, chosen));
    const auto geometry = componentGeometry(id, chosen);
    placedRoutingSymbols.push_back(
        geometry.symbolBounds.adjusted(-clearance, -clearance,
                                       clearance, clearance));
    placedRoutingSymbols.push_back(
        geometry.labelBounds.adjusted(-clearance, -clearance,
                                      clearance, clearance));
    const auto corridors = terminalCorridors(id, chosen);
    for (const QRectF &corridor : corridors)
      placedTerminalCorridors.push_back(corridor);
  }

  QVector<QRectF> routingObstacles;
  QMap<QString, QRectF> busRoutingObstacles;
  for (auto bus = settledBuses.cbegin(); bus != settledBuses.cend(); ++bus) {
    const QRectF obstacle =
        busbarLayoutBounds(bus.value(), busRotations.value(bus.key(), 0),
                           busbarLengths.value(bus.key()))
            .adjusted(-clearance, -clearance, clearance, clearance);
    busRoutingObstacles.insert(bus.key(), obstacle);
    routingObstacles.push_back(obstacle);
  }
  QMap<QString, QVector<QRectF>> componentRoutingObstacles;
  for (const QString &id : componentOrder) {
    const auto geometry = componentGeometry(id, componentPoints.value(id));
    const QVector<QRectF> obstacles{
        geometry.symbolBounds.adjusted(-clearance, -clearance,
                                       clearance, clearance),
        geometry.labelBounds.adjusted(-clearance, -clearance,
                                      clearance, clearance)};
    componentRoutingObstacles.insert(id, obstacles);
    routingObstacles += obstacles;
  }
  // Rasterize once for the full layout; routes share the same fixed symbol
  // obstacles while only their wire-crossing costs change.
  QSet<qint64> blockedRouteCells;
  for (const QRectF &obstacle : routingObstacles) {
    // Store only lattice points that lie inside the rectangle. Rounding the
    // outer edges away from the symbol incorrectly blocked the first grid
    // point beyond each expanded obstacle, trapping terminal escape points.
    const int left = static_cast<int>(std::ceil(obstacle.left() / grid));
    const int right = static_cast<int>(std::floor(obstacle.right() / grid));
    const int top = static_cast<int>(std::ceil(obstacle.top() / grid));
    const int bottom = static_cast<int>(std::floor(obstacle.bottom() / grid));
    for (int x = left; x <= right; ++x)
      for (int y = top; y <= bottom; ++y)
        blockedRouteCells.insert(routeCellKey(x, y));
  }

  auto directionFor = [](int side) {
    switch (side) {
    case 0: return QPointF(-1.0, 0.0);
    case 1: return QPointF(1.0, 0.0);
    case 2: return QPointF(0.0, -1.0);
    default: return QPointF(0.0, 1.0);
    }
  };
  auto sideToward = [](const QPointF &from, const QPointF &toward,
                       bool verticalAxisOnly = false,
                       bool horizontalAxisOnly = false) {
    const QPointF delta = toward - from;
    if (verticalAxisOnly || (!horizontalAxisOnly &&
                             std::abs(delta.y()) > std::abs(delta.x())))
      return delta.y() < 0.0 ? 2 : 3;
    return delta.x() < 0.0 ? 0 : 1;
  };
  auto componentSide = [&](const LayoutDevice &device, int /*terminal*/,
                           const QString &busId) {
    const QPointF center = componentPoints.value(device.id);
    const QPointF bus = settledBuses.value(busId);
    const bool oneTerminal = device.from.isEmpty() || device.to.isEmpty();
    if (oneTerminal)
      return sideToward(center, bus);
    const bool verticalAxis =
        ComponentGeometry::hasOddQuarterTurn(
            componentRotations.value(device.id, 0));
    return sideToward(center, bus, verticalAxis, !verticalAxis);
  };
  auto busSide = [&](const QString &busId, const QPointF &toward) {
    const QPointF center = settledBuses.value(busId);
    return ComponentGeometry::busbarIsVertical(busRotations.value(busId, 0))
               ? sideToward(center, toward, false, true)
               : sideToward(center, toward, true, false);
  };
  auto validComponentPorts = [](const LayoutDevice &component, int rotation) {
    const bool verticalArtwork =
        component.kind == QStringLiteral("source") ||
        component.kind == QStringLiteral("generator");
    const bool verticalTerminals =
        ComponentGeometry::componentPortsAreVertical(verticalArtwork,
                                                     rotation);
    return verticalTerminals ? QVector<int>{2, 3}
                             : QVector<int>{0, 1};
  };
  QMap<QString, int> pairedComponentPorts;
  auto connectionKey = [](const QString &componentId, const QString &busId) {
    return componentId + QLatin1Char('|') + busId;
  };
  auto branchPortDistance = [&](const LayoutDevice &device,
                                const QString &busId,
                                const QPointF &componentCenter,
                                int componentPort) {
    const QPointF busCenter = settledBuses.value(busId);
    const QPointF busAnchor = busCenter + ComponentGeometry::busbarPortOffset(
        busSide(busId, componentCenter), busRotations.value(busId, 0), 1.0,
        1.0);
    const QPointF componentAnchor = componentCenter +
        ComponentGeometry::componentPortOffset(
            true, true, componentRotations.value(device.id, 0), componentPort,
            1.0, 1.0);
    return std::abs(busAnchor.x() - componentAnchor.x()) +
           std::abs(busAnchor.y() - componentAnchor.y());
  };
  for (const LayoutDevice &device : devices) {
    if (device.from.isEmpty() || device.to.isEmpty() ||
        !componentPoints.contains(device.id))
      continue;
    const QPointF center = componentPoints.value(device.id);
    const QVector<int> ports = validComponentPorts(
        device, componentRotations.value(device.id, 0));
    if (ports.size() != 2)
      continue;
    const int fromPreferred = componentSide(device, 0, device.from);
    const int toPreferred = componentSide(device, 1, device.to);
    const double directCost =
        branchPortDistance(device, device.from, center, ports[0]) +
        branchPortDistance(device, device.to, center, ports[1]);
    const double swappedCost =
        branchPortDistance(device, device.from, center, ports[1]) +
        branchPortDistance(device, device.to, center, ports[0]);
    const int directPreferenceMatches =
        static_cast<int>(ports[0] == fromPreferred) +
        static_cast<int>(ports[1] == toPreferred);
    const int swappedPreferenceMatches =
        static_cast<int>(ports[1] == fromPreferred) +
        static_cast<int>(ports[0] == toPreferred);
    const bool swap = swappedCost < directCost - 1e-7 ||
        (std::abs(swappedCost - directCost) <= 1e-7 &&
         swappedPreferenceMatches > directPreferenceMatches);
    pairedComponentPorts.insert(
        connectionKey(device.id, device.from), swap ? ports[1] : ports[0]);
    pairedComponentPorts.insert(
        connectionKey(device.id, device.to), swap ? ports[0] : ports[1]);
  }
  auto validBusPorts = [](int rotation) {
    // The long edge of the vertical asset accepts left/right taps; the
    // horizontal asset accepts top/bottom taps.
    return ComponentGeometry::busbarIsVertical(rotation) ? QVector<int>{0, 1}
                               : QVector<int>{2, 3};
  };
  struct BusTapRequest {
    QString componentId;
    QString busId;
    int side = 0;
  };
  QMap<QString, QVector<BusTapRequest>> tapRequestsBySide;
  auto addTapRequest = [&](const LayoutDevice &device, const QString &busId) {
    if (!settledBuses.contains(busId) ||
        !componentPoints.contains(device.id))
      return;
    for (const int side : validBusPorts(busRotations.value(busId, 0))) {
      const QString key = busId + QLatin1Char('|') + QString::number(side);
      tapRequestsBySide[key].push_back({device.id, busId, side});
    }
  };
  for (const LayoutDevice &device : devices) {
    if (!device.from.isEmpty() && !device.to.isEmpty()) {
      addTapRequest(device, device.from);
      addTapRequest(device, device.to);
    } else if (!device.bus.isEmpty()) {
      addTapRequest(device, device.bus);
    }
  }
  QMap<QString, QPointF> allocatedBusTapAnchors;
  for (auto group = tapRequestsBySide.begin();
       group != tapRequestsBySide.end(); ++group) {
    QVector<BusTapRequest> &requests = group.value();
    const BusTapRequest &first = requests.front();
    const QPointF busCenter = settledBuses.value(first.busId);
    // IEC bus symbols expose one connector at the midpoint of each long
    // edge. Keep wires on that actual port instead of spreading taps along
    // the bar, where they do not meet the visible connector markers.
    for (const BusTapRequest &request : requests) {
      const QPointF anchor = busCenter + ComponentGeometry::busbarPortOffset(
          first.side, busRotations.value(first.busId, 0), 1.0, 1.0);
      const QString key = request.componentId + QLatin1Char('|') +
                          request.busId + QLatin1Char('|') +
                          QString::number(request.side);
      allocatedBusTapAnchors.insert(key, anchor);
    }
  }
  auto busEscapeIsClear = [&](const QString &busId,
                              const QPointF &anchor,
                              const QPointF &escape) {
    for (auto obstacle = busRoutingObstacles.cbegin();
         obstacle != busRoutingObstacles.cend(); ++obstacle) {
      if (obstacle.key() != busId &&
          axisAlignedSegmentIntersectsRect(anchor, escape, obstacle.value()))
        return false;
    }
    for (auto obstacle = componentRoutingObstacles.cbegin();
         obstacle != componentRoutingObstacles.cend(); ++obstacle) {
      for (const QRectF &rectangle : obstacle.value())
        if (axisAlignedSegmentIntersectsRect(anchor, escape, rectangle))
          return false;
    }
    return true;
  };
  auto appendRoute = [&](QVariantMap &routes, const LayoutDevice &device,
                         const QString &busId, int terminal,
                         int forcedBusPort, int forcedComponentPort) {
    if (!settledBuses.contains(busId) || !componentPoints.contains(device.id))
      return;
    const QPointF busCenter = settledBuses.value(busId);
    const QPointF componentCenter = componentPoints.value(device.id);
    const int preferredBusPort = busSide(busId, componentCenter);
    const int preferredComponentPort =
        forcedComponentPort >= 0
            ? forcedComponentPort
            : pairedComponentPorts.value(
                  connectionKey(device.id, busId),
                  componentSide(device, terminal, busId));
    QVector<int> busPorts =
        forcedBusPort >= 0
            ? QVector<int>{forcedBusPort}
            : validBusPorts(busRotations.value(busId, 0));
    QVector<int> componentPorts = forcedComponentPort >= 0
        ? QVector<int>{forcedComponentPort}
        : pairedComponentPorts.contains(connectionKey(device.id, busId))
            ? QVector<int>{preferredComponentPort}
            : validComponentPorts(device,
                                  componentRotations.value(device.id, 0));
    auto prioritize = [](QVector<int> &ports, int preferred) {
      std::stable_sort(ports.begin(), ports.end(), [preferred](int a, int b) {
        return a == preferred && b != preferred;
      });
    };
    prioritize(busPorts, preferredBusPort);
    prioritize(componentPorts, preferredComponentPort);

    QPointF busAnchor, busEscape, componentAnchor, componentEscape;
    QVector<QPointF> path;
    double bestRouteLength = std::numeric_limits<double>::infinity();
    int busEscapeCandidates = 0;
    int blockedBusEscapeCandidates = 0;
    int clearEscapeWithoutRouteCandidates = 0;
    for (int candidateBusPort : busPorts) {
      const QPointF busDirection = directionFor(candidateBusPort);
      const QString tapKey = device.id + QLatin1Char('|') + busId +
                             QLatin1Char('|') +
                             QString::number(candidateBusPort);
      if (!allocatedBusTapAnchors.contains(tapKey))
        continue;
      const QPointF allocatedAnchor = allocatedBusTapAnchors.value(tapKey);
      QVector<QPointF> candidateBusAnchors{allocatedAnchor};
      for (const QPointF &candidateBusAnchor : candidateBusAnchors) {
        QPointF candidateBusEscape;
        bool foundClearBusEscape = false;
        for (double distance = 76.0;
             distance <= std::max(requestedWidth, requestedHeight);
             distance += grid) {
          const QPointF escape = candidateBusAnchor + busDirection * distance;
          if (!busEscapeIsClear(busId, candidateBusAnchor, escape))
            break;
          const int escapeGridX =
              static_cast<int>(std::llround(escape.x() / grid));
          const int escapeGridY =
              static_cast<int>(std::llround(escape.y() / grid));
          if (!blockedRouteCells.contains(routeCellKey(escapeGridX,
                                                       escapeGridY))) {
            candidateBusEscape = escape;
            foundClearBusEscape = true;
            break;
          }
        }
        ++busEscapeCandidates;
        if (!foundClearBusEscape) {
          ++blockedBusEscapeCandidates;
          continue;
        }
        for (int candidateComponentPort : componentPorts) {
        const QPointF componentDirection = directionFor(candidateComponentPort);
        const ComponentLayoutGeometry symbolGeometry =
            componentGeometry(device.id, componentCenter);
        const int anchorIndex = candidateComponentPort == 1 ||
                                        candidateComponentPort == 3
                                    ? 1
                                    : 0;
        const QPointF candidateComponentAnchor =
            symbolGeometry.connectionAnchors[anchorIndex];
        const QRectF symbolObstacle =
            symbolGeometry.symbolBounds.adjusted(-clearance, -clearance,
                                                  clearance, clearance);
        const double escapeDistance = candidateComponentPort == 0
                                          ? componentCenter.x() -
                                                symbolObstacle.left() + grid
                                      : candidateComponentPort == 1
                                          ? symbolObstacle.right() -
                                                componentCenter.x() + grid
                                      : candidateComponentPort == 2
                                          ? componentCenter.y() -
                                                symbolObstacle.top() + grid
                                          : symbolObstacle.bottom() -
                                                componentCenter.y() + grid;
        const double snappedEscapeDistance =
            std::max(grid, std::ceil(escapeDistance / grid) * grid);
        const QPointF firstComponentEscape =
            componentCenter + componentDirection * snappedEscapeDistance;
        if (axisAlignedSegmentIntersectsRect(candidateComponentAnchor,
                                             firstComponentEscape,
                                             symbolGeometry.labelBounds))
          continue;
        QVector<QPointF> candidatePath;
        QPointF candidateComponentEscape;
        // A component escape may land on a blocked lattice cell when the
        // symbol is offset from the routing grid or a nearby obstacle clips
        // the first nominal escape point. Advance along the same terminal
        // axis to the first free cell, but never extend the lead through
        // another bus, symbol, or label.
        for (double distance = snappedEscapeDistance;
             distance <= std::max(requestedWidth, requestedHeight);
             distance += grid) {
          const QPointF escape =
              componentCenter + componentDirection * distance;
          if (axisAlignedSegmentIntersectsRect(candidateComponentAnchor,
                                               escape,
                                               symbolGeometry.labelBounds))
            break;
          const int targetGridX =
              static_cast<int>(std::llround(escape.x() / grid));
          const int targetGridY =
              static_cast<int>(std::llround(escape.y() / grid));
          if (blockedRouteCells.contains(
                  routeCellKey(targetGridX, targetGridY)))
            continue;
          bool leadIsClear = true;
          for (auto obstacle = busRoutingObstacles.cbegin();
               obstacle != busRoutingObstacles.cend(); ++obstacle) {
            if (axisAlignedSegmentIntersectsRect(firstComponentEscape, escape,
                                                 obstacle.value())) {
              leadIsClear = false;
              break;
            }
          }
          if (leadIsClear) {
            for (auto obstacle = componentRoutingObstacles.cbegin();
                 obstacle != componentRoutingObstacles.cend(); ++obstacle) {
              if (obstacle.key() == device.id)
                continue;
              for (const QRectF &rectangle : obstacle.value()) {
                if (axisAlignedSegmentIntersectsRect(firstComponentEscape,
                                                     escape, rectangle)) {
                  leadIsClear = false;
                  break;
                }
              }
              if (!leadIsClear)
                break;
            }
          }
          if (!leadIsClear)
            break;
          QVector<QPointF> route = routeGridAStar(
              candidateBusEscape, escape, blockedRouteCells, grid);
          if (!route.isEmpty()) {
            candidateComponentEscape = escape;
            candidatePath = std::move(route);
            break;
          }
          ++clearEscapeWithoutRouteCandidates;
        }
        if (candidatePath.isEmpty())
          continue;
        auto manhattanLength = [](const QVector<QPointF> &points) {
          double length = 0.0;
          for (int i = 1; i < points.size(); ++i)
            length += std::abs(points[i].x() - points[i - 1].x()) +
                      std::abs(points[i].y() - points[i - 1].y());
          return length;
        };
        QVector<QPointF> completeCandidate{candidateBusAnchor,
                                           candidateBusEscape};
        completeCandidate += candidatePath;
        completeCandidate += candidateComponentEscape;
        completeCandidate += candidateComponentAnchor;
        const double candidateLength = manhattanLength(completeCandidate);
        if (candidateLength >= bestRouteLength)
          continue;
        const QPointF componentAnchorOffset =
            candidateComponentAnchor - componentCenter;
        const bool verticalArtwork =
            device.kind == QStringLiteral("source") ||
            device.kind == QStringLiteral("generator");
        const bool verticalTerminals =
            verticalArtwork !=
            ComponentGeometry::hasOddQuarterTurn(
                componentRotations.value(device.id, 0));
        const bool componentAnchorMatchesAsset =
            verticalTerminals
                ? std::abs(componentAnchorOffset.x()) < 1e-7 &&
                      std::abs(std::abs(componentAnchorOffset.y()) - 50.0) < 1e-7
                : std::abs(componentAnchorOffset.y()) < 1e-7 &&
                      std::abs(std::abs(componentAnchorOffset.x()) - 50.0) < 1e-7;
        const QPointF busAnchorOffset = candidateBusAnchor - busCenter;
        const bool busAnchorMatchesAsset =
            ComponentGeometry::busbarIsVertical(
                busRotations.value(busId, 0))
                ? std::abs(std::abs(busAnchorOffset.x()) - 4.0) < 1e-7 &&
                      std::abs(busAnchorOffset.y()) < 1e-7
                : std::abs(std::abs(busAnchorOffset.y()) - 4.0) < 1e-7 &&
                      std::abs(busAnchorOffset.x()) < 1e-7;
        if (!componentAnchorMatchesAsset || !busAnchorMatchesAsset)
          throw std::runtime_error(
              "The selected wire terminal does not match its IEC symbol orientation.");
        busAnchor = candidateBusAnchor;
        busEscape = candidateBusEscape;
        componentEscape = candidateComponentEscape;
        componentAnchor = candidateComponentAnchor;
        path = std::move(candidatePath);
        bestRouteLength = candidateLength;
        }
        // Keep each connection on the long-edge bus port facing its remote
        // equipment whenever that route is feasible. Choosing the globally
        // shortest alternative independently per connection can collapse
        // every tap onto one side of a bus even when both ports are available.
        if (candidateBusPort == preferredBusPort && !path.isEmpty())
          break;
      }
      if (candidateBusPort == preferredBusPort && !path.isEmpty())
        break;
    }
    if (path.isEmpty()) {
      const QString preferredTapKey = device.id + QLatin1Char('|') + busId +
                                      QLatin1Char('|') +
                                      QString::number(preferredBusPort);
      const QPointF preferredBusAnchor =
          allocatedBusTapAnchors.value(preferredTapKey, busCenter);
      const QPointF preferredBusEscape =
          preferredBusAnchor + directionFor(preferredBusPort) * 76.0;
      const ComponentLayoutGeometry preferredGeometry =
          componentGeometry(device.id, componentCenter);
      const QRectF preferredSymbolObstacle =
          preferredGeometry.symbolBounds.adjusted(-clearance, -clearance,
                                                   clearance, clearance);
      const double preferredEscapeDistance =
          preferredComponentPort == 0
              ? componentCenter.x() - preferredSymbolObstacle.left() + grid
          : preferredComponentPort == 1
              ? preferredSymbolObstacle.right() - componentCenter.x() + grid
          : preferredComponentPort == 2
              ? componentCenter.y() - preferredSymbolObstacle.top() + grid
              : preferredSymbolObstacle.bottom() - componentCenter.y() + grid;
      const QPointF preferredComponentEscape =
          componentCenter + directionFor(preferredComponentPort) *
                                std::max(
                                    grid,
                                    std::ceil(preferredEscapeDistance / grid) *
                                        grid);
      const bool busEscapeBlocked = blockedRouteCells.contains(routeCellKey(
          static_cast<int>(std::llround(preferredBusEscape.x() / grid)),
          static_cast<int>(std::llround(preferredBusEscape.y() / grid))));
      const bool componentEscapeBlocked = blockedRouteCells.contains(routeCellKey(
          static_cast<int>(std::llround(preferredComponentEscape.x() / grid)),
          static_cast<int>(std::llround(preferredComponentEscape.y() / grid))));
      throw std::runtime_error(
          ("No obstacle-free orthogonal route was found for component " +
           device.id.toStdString() + " at bus " + busId.toStdString() +
           " (bus escape blocked: " + (busEscapeBlocked ? "yes" : "no") +
           ", component escape blocked: " +
           (componentEscapeBlocked ? "yes" : "no") + ", candidates: " +
           std::to_string(busEscapeCandidates) + ", blocked: " +
           std::to_string(blockedBusEscapeCandidates) + ", clear without route: " +
           std::to_string(clearEscapeWithoutRouteCandidates) + ")."));
    }
    QVariantList points;
    auto appendPoint = [&](const QPointF &point) {
      if (!points.isEmpty()) {
        const QVariantMap last = points.last().toMap();
        const QPointF previous(last.value(QStringLiteral("x")).toDouble(),
                               last.value(QStringLiteral("y")).toDouble());
        if (QLineF(previous, point).length() < 1e-6)
          return;
      }
      points.push_back(QVariantMap{{QStringLiteral("x"), point.x()},
                                   {QStringLiteral("y"), point.y()}});
    };
    appendPoint(busAnchor);
    appendPoint(busEscape);
    for (const QPointF &point : path)
      appendPoint(point);
    appendPoint(componentEscape);
    appendPoint(componentAnchor);
    routes.insert(device.id + QLatin1Char('|') + busId, points);
  };

  // The geometric preselection above is a fast estimate. For PiLines, route
  // both ends against both busbar ports and both line terminals. Choose the
  // combination with the shortest complete pair of obstacle-free wires.
  QMap<QString, QVariantMap> selectedPiLineRoutes;
  for (const LayoutDevice &device : devices) {
    const bool isPiLine = device.kind == QStringLiteral("line") ||
                          device.id.contains(QStringLiteral("line"),
                                             Qt::CaseInsensitive);
    if (!isPiLine || device.from.isEmpty() ||
        device.to.isEmpty() || !componentPoints.contains(device.id))
      continue;
    const QVector<int> ports = validComponentPorts(
        device, componentRotations.value(device.id, 0));
    if (ports.size() != 2)
      continue;
    auto optionKey = [](const QString &busId, int componentPort,
                        int busPort) {
      return busId + QLatin1Char('|') + QString::number(componentPort) +
             QLatin1Char('|') + QString::number(busPort);
    };
    QMap<QString, QVariantMap> routeOptions;
    QMap<QString, double> routeOptionLengths;
    auto collectRouteOptions = [&](const QString &busId, int terminal) {
      const QVector<int> busPorts =
          validBusPorts(busRotations.value(busId, 0));
      for (const int componentPort : ports) {
        for (const int busPort : busPorts) {
          const QString key = optionKey(busId, componentPort, busPort);
          QVariantMap candidateRoutes;
          try {
            appendRoute(candidateRoutes, device, busId, terminal, busPort,
                        componentPort);
          } catch (const std::runtime_error &) {
            continue;
          }
          if (candidateRoutes.size() != 1)
            continue;
          double length = 0.0;
          const QVariantList points = candidateRoutes.constBegin().value().toList();
          for (qsizetype index = 1; index < points.size(); ++index) {
            const QVariantMap previous = points[index - 1].toMap();
            const QVariantMap current = points[index].toMap();
            length +=
                std::abs(current.value(QStringLiteral("x")).toDouble() -
                         previous.value(QStringLiteral("x")).toDouble()) +
                std::abs(current.value(QStringLiteral("y")).toDouble() -
                         previous.value(QStringLiteral("y")).toDouble());
          }
          routeOptions.insert(key, candidateRoutes);
          routeOptionLengths.insert(key, length);
        }
      }
    };
    collectRouteOptions(device.from, 0);
    collectRouteOptions(device.to, 1);

    const int preferredFromComponentPort = pairedComponentPorts.value(
        connectionKey(device.id, device.from),
        componentSide(device, 0, device.from));
    const int preferredToComponentPort = pairedComponentPorts.value(
        connectionKey(device.id, device.to),
        componentSide(device, 1, device.to));
    const int preferredFromBusPort =
        busSide(device.from, componentPoints.value(device.id));
    const int preferredToBusPort =
        busSide(device.to, componentPoints.value(device.id));
    const QVector<int> fromBusPorts =
        validBusPorts(busRotations.value(device.from, 0));
    const QVector<int> toBusPorts =
        validBusPorts(busRotations.value(device.to, 0));
    double bestLength = std::numeric_limits<double>::infinity();
    int bestPreferenceMatches = -1;
    QVariantMap bestRoutes;
    int bestFromComponentPort = ports[0];
    int bestToComponentPort = ports[1];
    for (int pairing = 0; pairing < 2; ++pairing) {
      const int fromComponentPort = pairing == 0 ? ports[0] : ports[1];
      const int toComponentPort = pairing == 0 ? ports[1] : ports[0];
      for (const int fromBusPort : fromBusPorts) {
        for (const int toBusPort : toBusPorts) {
          const QString fromKey =
              optionKey(device.from, fromComponentPort, fromBusPort);
          const QString toKey =
              optionKey(device.to, toComponentPort, toBusPort);
          if (!routeOptionLengths.contains(fromKey) ||
              !routeOptionLengths.contains(toKey))
            continue;
          const double totalLength = routeOptionLengths.value(fromKey) +
                                     routeOptionLengths.value(toKey);
          const int preferenceMatches =
              static_cast<int>(fromComponentPort == preferredFromComponentPort) +
              static_cast<int>(toComponentPort == preferredToComponentPort) +
              static_cast<int>(fromBusPort == preferredFromBusPort) +
              static_cast<int>(toBusPort == preferredToBusPort);
          // PiLine terminal identity is electrical-model metadata; visually
          // the two ends may be swapped. Compare every terminal/bus-port
          // pairing by the complete orthogonal wire length first. Facing-port
          // preferences only break equal-length ties, so a long detour cannot
          // win merely because both bus taps point toward the line's center.
          if (totalLength > bestLength + 1e-7 ||
              (std::abs(totalLength - bestLength) <= 1e-7 &&
               preferenceMatches <= bestPreferenceMatches))
            continue;
          bestLength = totalLength;
          bestPreferenceMatches = preferenceMatches;
          bestFromComponentPort = fromComponentPort;
          bestToComponentPort = toComponentPort;
          bestRoutes = routeOptions.value(fromKey);
          const QVariantMap toRoutes = routeOptions.value(toKey);
          for (auto route = toRoutes.cbegin(); route != toRoutes.cend();
               ++route)
            bestRoutes.insert(route.key(), route.value());
        }
      }
    }
    if (std::isfinite(bestLength) && bestRoutes.size() == 2) {
      pairedComponentPorts.insert(
          connectionKey(device.id, device.from), bestFromComponentPort);
      pairedComponentPorts.insert(
          connectionKey(device.id, device.to), bestToComponentPort);
      selectedPiLineRoutes.insert(device.id, bestRoutes);
    }
  }

  QVariantMap routedConnections;
  for (const LayoutDevice &device : devices) {
    if (!device.from.isEmpty() && !device.to.isEmpty()) {
      if (selectedPiLineRoutes.contains(device.id)) {
        const QVariantMap routes = selectedPiLineRoutes.value(device.id);
        for (auto route = routes.cbegin(); route != routes.cend(); ++route)
          routedConnections.insert(route.key(), route.value());
      } else {
        appendRoute(routedConnections, device, device.from, 0, -1, -1);
        appendRoute(routedConnections, device, device.to, 1, -1, -1);
      }
    } else if (!device.bus.isEmpty()) {
      appendRoute(routedConnections, device, device.bus, 0, -1, -1);
    }
  }

  // A PiLine is a two-terminal branch: it must land on two different buses,
  // and each bus route must terminate on its own opposite IEC terminal. Do
  // not let a partial route or a same-terminal fallback silently render as a
  // connected line.
  for (const LayoutDevice &device : devices) {
    const bool isPiLine = device.kind == QStringLiteral("line") ||
                          device.id.contains(QStringLiteral("line"),
                                             Qt::CaseInsensitive);
    if (!isPiLine)
      continue;
    if (device.from.isEmpty() || device.to.isEmpty() ||
        device.from == device.to || !componentPoints.contains(device.id))
      throw std::runtime_error(
          ("PiLine " + device.id.toStdString() +
           " must connect two distinct buses.").c_str());
    const QString fromKey = device.id + QLatin1Char('|') + device.from;
    const QString toKey = device.id + QLatin1Char('|') + device.to;
    if (!routedConnections.contains(fromKey) ||
        !routedConnections.contains(toKey))
      throw std::runtime_error(
          ("PiLine " + device.id.toStdString() +
           " is missing one of its two bus connections.").c_str());
    auto terminalAnchor = [&](const QString &key) {
      const QVariantList points = routedConnections.value(key).toList();
      if (points.size() < 2)
        throw std::runtime_error("A PiLine bus route is incomplete.");
      const QVariantMap last = points.back().toMap();
      return QPointF(last.value(QStringLiteral("x")).toDouble(),
                     last.value(QStringLiteral("y")).toDouble());
    };
    const QPointF center = componentPoints.value(device.id);
    const QPointF fromTerminal = terminalAnchor(fromKey) - center;
    const QPointF toTerminal = terminalAnchor(toKey) - center;
    const auto isIECLineTerminal = [](const QPointF &offset) {
      return (std::abs(std::abs(offset.x()) - 50.0) < 1e-7 &&
              std::abs(offset.y()) < 1e-7) ||
             (std::abs(std::abs(offset.y()) - 50.0) < 1e-7 &&
              std::abs(offset.x()) < 1e-7);
    };
    const bool oppositePorts =
        isIECLineTerminal(fromTerminal) && isIECLineTerminal(toTerminal) &&
        std::abs(fromTerminal.x() + toTerminal.x()) < 1e-7 &&
        std::abs(fromTerminal.y() + toTerminal.y()) < 1e-7;
    if (!oppositePorts)
      throw std::runtime_error(
          ("PiLine " + device.id.toStdString() +
           " must use one distinct IEC terminal for each bus.").c_str());
  }

  const auto isGridAligned = [grid](double value) {
    return std::abs(value / grid - std::round(value / grid)) < 1e-7;
  };
  for (const QPointF &point : settledBuses)
    if (!isGridAligned(point.x()) || !isGridAligned(point.y()))
      throw std::runtime_error("A bus position is not aligned to the canvas grid.");
  for (const QPointF &point : componentPoints)
    if (!isGridAligned(point.x()) || !isGridAligned(point.y()))
      throw std::runtime_error(
          "A component position is not aligned to the canvas grid.");
  for (auto first = settledBuses.cbegin(); first != settledBuses.cend(); ++first) {
    for (auto second = std::next(first); second != settledBuses.cend(); ++second) {
      const QRectF firstBounds =
          busbarLayoutBounds(first.value(), busRotations.value(first.key(), 0),
                             busbarLengths.value(first.key()))
              .adjusted(-clearance, -clearance, clearance, clearance);
      const QRectF secondBounds =
          busbarLayoutBounds(second.value(), busRotations.value(second.key(), 0),
                             busbarLengths.value(second.key()))
              .adjusted(-clearance, -clearance, clearance, clearance);
      if (firstBounds.intersects(secondBounds))
        throw std::runtime_error(
            ("Bus symbol clearance was violated by " + first.key().toStdString() +
             " and " + second.key().toStdString() + "."));
    }
  }
  for (qsizetype i = 0; i < componentOrder.size(); ++i) {
    const QString &firstId = componentOrder[i];
    const QRectF firstBounds = componentBounds(firstId, componentPoints.value(firstId));
    for (const QRectF &busObstacle : fixedObstacles)
      if (firstBounds.intersects(busObstacle))
        throw std::runtime_error(
            ("Component " + firstId.toStdString() +
             " overlaps a bus symbol or its clearance region."));
    for (qsizetype j = i + 1; j < componentOrder.size(); ++j) {
      const QString &secondId = componentOrder[j];
      if (firstBounds.intersects(
              componentBounds(secondId, componentPoints.value(secondId))))
        throw std::runtime_error(
            ("Component clearance was violated by " + firstId.toStdString() +
             " and " + secondId.toStdString() + "."));
    }
  }
  for (auto route = routedConnections.cbegin();
       route != routedConnections.cend(); ++route) {
    const QVariantList points = route.value().toList();
    if (points.size() < 2)
      throw std::runtime_error("A generated electrical route is incomplete.");
    QPointF previous;
    for (qsizetype i = 0; i < points.size(); ++i) {
      const QVariantMap point = points[i].toMap();
      const QPointF current(point.value(QStringLiteral("x")).toDouble(),
                            point.value(QStringLiteral("y")).toDouble());
      // Terminal anchors may be four logical units outside the busbar artwork;
      // all router bends and escape points must lie on the shared 10-unit grid.
      if (i > 0 && i + 1 < points.size() &&
          (!isGridAligned(current.x()) || !isGridAligned(current.y())))
        throw std::runtime_error("A wire bend is not aligned to the canvas grid.");
      if (i > 0 && std::abs(previous.x() - current.x()) > 1e-7 &&
          std::abs(previous.y() - current.y()) > 1e-7)
        throw std::runtime_error("A generated wire segment is not orthogonal.");
      previous = current;
    }
    // The first and last segments intentionally enter their own bus and
    // component anchors. Every segment between the two escape points must
    // stay outside all expanded SVG and label obstacles.
    for (qsizetype i = 1; i + 2 < points.size(); ++i) {
      const QVariantMap startMap = points[i].toMap();
      const QVariantMap endMap = points[i + 1].toMap();
      const QPointF start(startMap.value(QStringLiteral("x")).toDouble(),
                          startMap.value(QStringLiteral("y")).toDouble());
      const QPointF end(endMap.value(QStringLiteral("x")).toDouble(),
                        endMap.value(QStringLiteral("y")).toDouble());
      const int dx = (end.x() > start.x()) - (end.x() < start.x());
      const int dy = (end.y() > start.y()) - (end.y() < start.y());
      QPointF sample = start;
      while (true) {
        const int gridX = static_cast<int>(std::llround(sample.x() / grid));
        const int gridY = static_cast<int>(std::llround(sample.y() / grid));
        if (blockedRouteCells.contains(routeCellKey(gridX, gridY)))
          throw std::runtime_error(
              "A routed connection intersects an unrelated symbol or label.");
        if (std::abs(sample.x() - end.x()) < 1e-7 &&
            std::abs(sample.y() - end.y()) < 1e-7)
          break;
        sample += QPointF(dx * grid, dy * grid);
      }
    }
  }

  minX = std::numeric_limits<double>::infinity(); minY = minX;
  maxX = -minX; maxY = -minX;
  auto include = [&](const QPointF &p) {
    minX = std::min(minX, p.x()); maxX = std::max(maxX, p.x());
    minY = std::min(minY, p.y()); maxY = std::max(maxY, p.y());
  };
  for (auto bus = settledBuses.cbegin(); bus != settledBuses.cend(); ++bus) {
    const QRectF bounds = busbarLayoutBounds(
        bus.value(), busRotations.value(bus.key(), 0),
        busbarLengths.value(bus.key()));
    include(bounds.topLeft());
    include(bounds.bottomRight());
  }
  for (const QString &id : componentOrder) {
    const QRectF bounds = componentBounds(id, componentPoints.value(id));
    include(bounds.topLeft());
    include(bounds.bottomRight());
  }
  for (auto route = routedConnections.cbegin();
       route != routedConnections.cend(); ++route) {
    for (const QVariant &value : route.value().toList()) {
      const QVariantMap point = value.toMap();
      include(QPointF(point.value(QStringLiteral("x")).toDouble(),
                      point.value(QStringLiteral("y")).toDouble()));
    }
  }
  const double targetWidth = std::ceil(std::max(requestedWidth, maxX - minX + 240.0) / grid) * grid;
  const double targetHeight = std::ceil(std::max(requestedHeight, maxY - minY + 240.0) / grid) * grid;
  const double originX = std::round((targetWidth - (maxX - minX)) / 2.0 / grid) * grid - minX;
  const double originY = std::round((targetHeight - (maxY - minY)) / 2.0 / grid) * grid - minY;
  QVariantMap positions;
  for (auto it = settledBuses.cbegin(); it != settledBuses.cend(); ++it) {
    const QPointF point = it.value() + QPointF(originX, originY);
    positions.insert(QStringLiteral("bus:") + it.key(),
                     QVariantMap{{QStringLiteral("x"), point.x() / targetWidth},
                                 {QStringLiteral("y"), point.y() / targetHeight},
                                 {QStringLiteral("rotationDeg"),
                                  busRotations.value(it.key(), 0)},
                                 {QStringLiteral("busbarLength"),
                                  busbarLengths.value(it.key())}});
  }
  for (const LayoutDevice &device : devices) {
    if (!componentPoints.contains(device.id)) continue;
    const QPointF point = componentPoints.value(device.id) + QPointF(originX, originY);
    positions.insert(QStringLiteral("component:") + device.id,
                     QVariantMap{{QStringLiteral("x"), point.x() / targetWidth},
                                 {QStringLiteral("y"), point.y() / targetHeight},
                                 {QStringLiteral("rotationDeg"),
                                  componentRotations.value(device.id, 0)}});
  }
  QVariantMap normalizedRoutes;
  QVariantMap connectionPorts;
  for (auto route = routedConnections.cbegin();
       route != routedConnections.cend(); ++route) {
    QVariantList points;
    for (const QVariant &value : route.value().toList()) {
      const QVariantMap point = value.toMap();
      points.push_back(QVariantMap{
          {QStringLiteral("x"),
           (point.value(QStringLiteral("x")).toDouble() + originX) / targetWidth},
          {QStringLiteral("y"),
           (point.value(QStringLiteral("y")).toDouble() + originY) / targetHeight}});
    }
    normalizedRoutes.insert(route.key(), points);

    const QString componentId = route.key().section(QLatin1Char('|'), 0, 0);
    const QString busId = route.key().section(QLatin1Char('|'), 1, 1);
    if (points.size() < 2 || !settledBuses.contains(busId) ||
        !componentPoints.contains(componentId))
      continue;
    const QVariantMap busPosition =
        positions.value(QStringLiteral("bus:") + busId).toMap();
    const QVariantMap componentPosition =
        positions.value(QStringLiteral("component:") + componentId).toMap();
    const QPointF busCenter(busPosition.value(QStringLiteral("x")).toDouble() *
                                targetWidth,
                            busPosition.value(QStringLiteral("y")).toDouble() *
                                targetHeight);
    const QPointF componentCenter(
        componentPosition.value(QStringLiteral("x")).toDouble() * targetWidth,
        componentPosition.value(QStringLiteral("y")).toDouble() * targetHeight);
    const QVariantMap busAnchor = points.front().toMap();
    const QVariantMap componentAnchor = points.back().toMap();
    const QPointF busOffset(
        busAnchor.value(QStringLiteral("x")).toDouble() * targetWidth -
            busCenter.x(),
        busAnchor.value(QStringLiteral("y")).toDouble() * targetHeight -
            busCenter.y());
    const QPointF componentOffset(
        componentAnchor.value(QStringLiteral("x")).toDouble() * targetWidth -
            componentCenter.x(),
        componentAnchor.value(QStringLiteral("y")).toDouble() * targetHeight -
            componentCenter.y());
    const bool verticalBar =
        ComponentGeometry::busbarIsVertical(busRotations.value(busId, 0));
    const int busPort = verticalBar ? (busOffset.x() < 0.0 ? 0 : 1)
                                    : (busOffset.y() < 0.0 ? 2 : 3);
    const int componentPort = std::abs(componentOffset.x()) >=
                                      std::abs(componentOffset.y())
                                  ? (componentOffset.x() < 0.0 ? 0 : 1)
                                  : (componentOffset.y() < 0.0 ? 2 : 3);
    connectionPorts.insert(
        route.key(),
        QVariantMap{{QStringLiteral("busPort"), busPort},
                    {QStringLiteral("componentPort"), componentPort}});
  }
  return {{QStringLiteral("positions"), positions},
          {QStringLiteral("routes"), normalizedRoutes},
          {QStringLiteral("connectionPorts"), connectionPorts},
          {QStringLiteral("canvasWidth"), targetWidth},
          {QStringLiteral("canvasHeight"), targetHeight},
          {QStringLiteral("gridSpacing"), grid},
          {QStringLiteral("minimumClearance"), clearance}};
}
#endif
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
  const QVariantMap result =
      graphvizGridLayout(layoutConfiguration, canvasWidth, canvasHeight);
  if (result.value(QStringLiteral("positions")).toMap().isEmpty())
    throw std::runtime_error("Graphviz produced no editable layout positions.");
  return result;
#endif
}

QVariantMap DpsimTopologyLayout::parseRenderedTopology(
    const QString &svgPath, double canvasWidth, double canvasHeight) const {
  QFile file(svgPath);
  if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
    return {};
  const QString svg = QString::fromUtf8(file.readAll());
  const QVariantMap centers = extractNodeCenters(svg);
  if (centers.isEmpty())
    return {};
  const QVariantMap geometry =
      normalizeGeometry(centers, extractRoutes(svg), canvasWidth, canvasHeight);
  const QVariantMap positions =
      geometry.value(QStringLiteral("positions")).toMap();
  const QVariantMap routes = geometry.value(QStringLiteral("routes")).toMap();
  const QVariantMap componentTooltips = extractComponentTooltips(svg);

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
    busCenters.insert(
        bus.value(QStringLiteral("id")).toString(),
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
    const bool branchHorizontal = std::abs(std::cos(angle)) >=
                                  std::abs(std::sin(angle));
    // Turn bus bars perpendicular to the dominant branch direction so the
    // wire crosses the bar and lands on the midpoint of its long edge.
    bus.insert(QStringLiteral("rotationDeg"), branchHorizontal ? 90 : 0);
    value = bus;
  }
  return {{QStringLiteral("buses"), buses},
          {QStringLiteral("components"), components},
          {QStringLiteral("routes"), routes}};
}
