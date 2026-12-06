// SPDX-License-Identifier: MPL-2.0

#include "DpsimTopologySvgParser.h"

#include <QRegularExpression>
#include <QVector>

#include <algorithm>
#include <cmath>
#include <limits>

QVariantMap DpsimTopologySvgParser::extractNodeCenters(const QString &svg) {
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

static QString decodeSvgAttribute(QString value) {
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

QVariantMap
DpsimTopologySvgParser::extractComponentTooltips(const QString &svg) {
  QVariantMap result;
  const QRegularExpression componentExpression(
      QStringLiteral("<title>component_([^<]+)</title>(?:(?!<title>).){0,2000}?"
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
    result.insert(id,
                  QVariantMap{{QStringLiteral("name"), lines.front().trimmed()},
                              {QStringLiteral("modelType"), lines[1].trimmed()},
                              {QStringLiteral("parameters"), parameters}});
  }
  return result;
}

static QVariantList parseRoutePath(const QString &path) {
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

QVariantMap DpsimTopologySvgParser::extractRoutes(const QString &svg) {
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
