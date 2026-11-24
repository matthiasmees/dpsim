// SPDX-License-Identifier: MPL-2.0

#include "DpsimTopologyLayout.h"

#include <DPsim.h>
#include <dpsim-models/SP/SP_Ph1_Transformer.h>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <stdexcept>
#include <vector>

namespace {
using namespace DPsim;
using namespace CPS;

std::filesystem::path symbolDirectory() {
#ifdef DPSIM_GUI_SYMBOL_DIR
  const std::filesystem::path sourcePath(DPSIM_GUI_SYMBOL_DIR);
  if (std::filesystem::exists(sourcePath))
    return sourcePath;
#endif
  const QString installedPath =
      QDir(QCoreApplication::applicationDirPath())
          .filePath(QStringLiteral("../share/dpsim/Visuals"));
  if (QFileInfo::exists(installedPath))
    return installedPath.toStdString();
  const QString dataPath =
      QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) +
      QStringLiteral("/Visuals");
  if (QFileInfo::exists(dataPath))
    return dataPath.toStdString();
  // The GUI draws its own editable block symbols. The topology renderer only
  // supplies the layout and wire routes here, and can fall back to generic
  // component boxes when the optional SVG symbol pack is not installed.
  const QString appDirectory = QCoreApplication::applicationDirPath();
  if (QFileInfo(appDirectory).isDir())
    return appDirectory.toStdString();
  return std::filesystem::current_path();
}

SystemTopology buildEditableSystem(const QVariantMap &config) {
  const auto busValues = config.value(QStringLiteral("buses")).toList();
  std::vector<SP::SimNode::Ptr> nodes;
  nodes.reserve(static_cast<std::size_t>(busValues.size()));
  std::map<QString, std::size_t> busIndex;
  std::map<QString, Real> busVoltage;
  for (const QVariant &value : busValues) {
    const QVariantMap bus = value.toMap();
    const QString id = bus.value(QStringLiteral("id")).toString();
    if (id.isEmpty() || busIndex.count(id))
      throw std::invalid_argument("Editable network bus IDs must be unique.");
    busIndex[id] = nodes.size();
    busVoltage[id] =
        bus.value(QStringLiteral("nominalVoltageV"), 20e3).toDouble();
    nodes.push_back(SP::SimNode::make(id.toStdString(), PhaseType::Single));
  }
  auto nodeFor = [&](const QString &id) -> SP::SimNode::Ptr {
    const auto found = busIndex.find(id);
    return found == busIndex.end() ? SP::SimNode::Ptr{} : nodes[found->second];
  };

  SystemComponentList components;
  const QString sourceBus =
      config.value(QStringLiteral("sourceBus")).toString();
  if (auto sourceNode = nodeFor(sourceBus)) {
    auto source = SP::Ph1::NetworkInjection::make("source", Logger::Level::off);
    source->setParameters(
        config.value(QStringLiteral("sourceVoltageKv"), 20.0).toDouble() *
        1000.0);
    source->setBaseVoltage(
        config.value(QStringLiteral("sourceVoltageKv"), 20.0).toDouble() *
        1000.0);
    source->connect({sourceNode});
    components.push_back(source);
  }

  for (const QVariant &value : config.value(QStringLiteral("lines")).toList()) {
    const QVariantMap line = value.toMap();
    const auto from = nodeFor(line.value(QStringLiteral("from")).toString());
    const auto to = nodeFor(line.value(QStringLiteral("to")).toString());
    if (!from || !to || from == to)
      continue;
    const QString id = line.value(QStringLiteral("id")).toString();
    auto component =
        SP::Ph1::PiLine::make(id.toStdString(), Logger::Level::off);
    component->setParameters(
        line.value(QStringLiteral("resistanceOhm"), 0.05).toDouble(),
        line.value(QStringLiteral("inductanceH"), 0.1).toDouble(),
        line.value(QStringLiteral("capacitanceF"), 0.1e-6).toDouble(), 1e-6);
    component->connect({from, to});
    components.push_back(component);
  }
  for (const QVariant &value :
       config.value(QStringLiteral("transformers")).toList()) {
    const QVariantMap spec = value.toMap();
    const QString fromId = spec.value(QStringLiteral("from")).toString();
    const QString toId = spec.value(QStringLiteral("to")).toString();
    const auto from = nodeFor(fromId), to = nodeFor(toId);
    if (!from || !to || from == to)
      continue;
    const Real primary =
        spec.value(QStringLiteral("nominalVoltagePrimaryV"), busVoltage[fromId])
            .toDouble();
    const Real secondary =
        spec.value(QStringLiteral("nominalVoltageSecondaryV"), busVoltage[toId])
            .toDouble();
    auto component = SP::Ph1::Transformer::make(
        spec.value(QStringLiteral("id")).toString().toStdString(),
        Logger::Level::off);
    component->setParameters(
        primary, secondary,
        spec.value(QStringLiteral("ratedPowerVA"), 100e6).toDouble(),
        spec.value(QStringLiteral("ratioAbs"), 1.0).toDouble(),
        spec.value(QStringLiteral("phaseShiftRad"), 0.0).toDouble(),
        spec.value(QStringLiteral("resistanceOhm"), 0.01).toDouble(),
        spec.value(QStringLiteral("inductanceH"), 1e-3).toDouble());
    component->setBaseVoltage(primary);
    component->connect({from, to});
    components.push_back(component);
  }
  for (const QVariant &value : config.value(QStringLiteral("loads")).toList()) {
    const QVariantMap load = value.toMap();
    const auto node = nodeFor(load.value(QStringLiteral("bus")).toString());
    if (!node)
      continue;
    auto component = SP::Ph1::Load::make(
        load.value(QStringLiteral("id")).toString().toStdString(),
        Logger::Level::off);
    component->setParameters(
        load.value(QStringLiteral("activePowerKw"), 100.0).toDouble() * 1000.0,
        load.value(QStringLiteral("reactivePowerKvar"), 50.0).toDouble() *
            1000.0,
        config.value(QStringLiteral("sourceVoltageKv"), 20.0).toDouble() *
            1000.0);
    component->connect({node});
    components.push_back(component);
  }
  for (const QVariant &value :
       config.value(QStringLiteral("generators")).toList()) {
    const QVariantMap generator = value.toMap();
    const auto node =
        nodeFor(generator.value(QStringLiteral("bus")).toString());
    if (!node)
      continue;
    // The renderer only needs terminal connectivity and a stable identifier;
    // represent benchmark generators as single-terminal injections so they
    // participate in the same placement and edge routing as canvas devices.
    auto component = SP::Ph1::NetworkInjection::make(
        generator.value(QStringLiteral("id")).toString().toStdString(),
        Logger::Level::off);
    const QString busId = generator.value(QStringLiteral("bus")).toString();
    const auto busVoltageIt = busVoltage.find(busId);
    const Real voltage =
        busVoltageIt == busVoltage.end() ? 20e3 : busVoltageIt->second;
    component->setParameters(voltage);
    component->setBaseVoltage(voltage);
    component->connect({node});
    components.push_back(component);
  }
  return SystemTopology(50.0, SystemNodeList(nodes.begin(), nodes.end()),
                        components);
}

SystemTopology buildIeee9System(const QVariantMap &config) {
  const int extraCount =
      config.value(QStringLiteral("extraBuses")).toList().size();
  if (extraCount > 11)
    throw std::invalid_argument("IEEE 9-bus layouts support up to 20 buses.");
  std::vector<SP::SimNode::Ptr> nodes(static_cast<std::size_t>(9 + extraCount));
  for (std::size_t i = 0; i < nodes.size(); ++i)
    nodes[i] =
        SP::SimNode::make("BUS" + std::to_string(i + 1), PhaseType::Single);

  SystemComponentList components;
  auto addGenerator = [&](std::size_t bus, const QString &id) {
    auto component =
        SP::Ph1::SynchronGenerator::make(id.toStdString(), Logger::Level::off);
    component->setParameters(100e6, 20e3, 20e6, 1.0, PowerflowBusType::PV, 0.0);
    component->setBaseVoltage(20e3);
    component->connect({nodes[bus]});
    components.push_back(component);
  };
  addGenerator(0, QStringLiteral("baseGenerator1"));
  addGenerator(1, QStringLiteral("baseGenerator2"));
  addGenerator(2, QStringLiteral("baseGenerator3"));

  auto addLoad = [&](const QString &id, const QString &busId, double pMw,
                     double qMvar) {
    QString numeric = busId.toUpper();
    if (numeric.startsWith(QStringLiteral("BUS")))
      numeric.remove(0, 3);
    bool ok = false;
    const int index = numeric.toInt(&ok) - 1;
    if (!ok || index < 0 || static_cast<std::size_t>(index) >= nodes.size())
      return;
    const Real baseVoltage = index < 3 ? 20e3 : 230e3;
    auto component = SP::Ph1::Load::make(id.toStdString(), Logger::Level::off);
    component->setParameters(pMw * 1e6, qMvar * 1e6, baseVoltage);
    component->modifyPowerFlowBusType(PowerflowBusType::PQ);
    component->connect({nodes[static_cast<std::size_t>(index)]});
    components.push_back(component);
  };
  addLoad(QStringLiteral("baseLoad5"), QStringLiteral("BUS5"), 90.0, 30.0);
  addLoad(QStringLiteral("baseLoad6"), QStringLiteral("BUS6"), 100.0, 35.0);
  addLoad(QStringLiteral("baseLoad8"), QStringLiteral("BUS8"), 100.0, 35.0);
  for (const QVariant &value :
       config.value(QStringLiteral("extraLoads")).toList()) {
    const QVariantMap load = value.toMap();
    addLoad(load.value(QStringLiteral("id")).toString(),
            load.value(QStringLiteral("bus")).toString(),
            load.value(QStringLiteral("activePowerMw"), 10.0).toDouble(),
            load.value(QStringLiteral("reactivePowerMvar"), 5.0).toDouble());
  }

  auto addLine = [&](const QString &id, const QString &fromId,
                     const QString &toId, double resistance, double inductance,
                     double capacitance, double conductance,
                     double baseVoltage) {
    auto busNumber = [](QString bus) {
      bus = bus.toUpper();
      if (bus.startsWith(QStringLiteral("BUS")))
        bus.remove(0, 3);
      bool ok = false;
      const int number = bus.toInt(&ok);
      return ok ? number : 0;
    };
    const int from = busNumber(fromId), to = busNumber(toId);
    if (from < 1 || to < 1 || from == to ||
        static_cast<std::size_t>(from) > nodes.size() ||
        static_cast<std::size_t>(to) > nodes.size())
      return;
    auto component =
        SP::Ph1::PiLine::make(id.toStdString(), Logger::Level::off);
    component->setParameters(resistance, inductance, capacitance, conductance);
    component->setBaseVoltage(baseVoltage);
    component->connect({nodes[static_cast<std::size_t>(from - 1)],
                        nodes[static_cast<std::size_t>(to - 1)]});
    components.push_back(component);
  };
  addLine(QStringLiteral("baseLine54"), QStringLiteral("BUS5"),
          QStringLiteral("BUS4"), 0.05, 0.1, 0.1e-6, 1e-6, 230e3);
  addLine(QStringLiteral("baseLine64"), QStringLiteral("BUS6"),
          QStringLiteral("BUS4"), 0.05, 0.1, 0.1e-6, 1e-6, 230e3);
  addLine(QStringLiteral("baseLine75"), QStringLiteral("BUS7"),
          QStringLiteral("BUS5"), 0.05, 0.1, 0.1e-6, 1e-6, 230e3);
  addLine(QStringLiteral("baseLine96"), QStringLiteral("BUS9"),
          QStringLiteral("BUS6"), 0.05, 0.1, 0.1e-6, 1e-6, 230e3);
  addLine(QStringLiteral("baseLine78"), QStringLiteral("BUS7"),
          QStringLiteral("BUS8"), 0.05, 0.1, 0.1e-6, 1e-6, 230e3);
  addLine(QStringLiteral("baseLine89"), QStringLiteral("BUS8"),
          QStringLiteral("BUS9"), 0.05, 0.1, 0.1e-6, 1e-6, 230e3);
  for (const QVariant &value :
       config.value(QStringLiteral("extraLines")).toList()) {
    const QVariantMap line = value.toMap();
    addLine(line.value(QStringLiteral("id")).toString(),
            line.value(QStringLiteral("from")).toString(),
            line.value(QStringLiteral("to")).toString(),
            line.value(QStringLiteral("resistanceOhm"), 0.05).toDouble(),
            line.value(QStringLiteral("inductanceH"), 0.1).toDouble(),
            line.value(QStringLiteral("capacitanceF"), 0.1e-6).toDouble(), 1e-6,
            230e3);
  }

  auto addTransformer = [&](const QString &id, std::size_t from, std::size_t to,
                            double fromVoltage, double toVoltage,
                            double resistance, double inductance) {
    auto component =
        SP::Ph1::Transformer::make(id.toStdString(), Logger::Level::off);
    component->setParameters(fromVoltage, toVoltage, fromVoltage / toVoltage,
                             0.0, resistance, inductance);
    component->setBaseVoltage(toVoltage);
    component->connect({nodes[from], nodes[to]});
    components.push_back(component);
  };
  addTransformer(QStringLiteral("baseTransformer14"), 0, 3, 20e3, 230e3, 0.01,
                 0.08);
  addTransformer(QStringLiteral("baseTransformer27"), 1, 6, 20e3, 230e3, 0.01,
                 0.08);
  addTransformer(QStringLiteral("baseTransformer39"), 2, 8, 20e3, 230e3, 0.01,
                 0.08);
  for (const QVariant &value :
       config.value(QStringLiteral("extraTransformers")).toList()) {
    const QVariantMap transformer = value.toMap();
    auto busNumber = [](QString bus) {
      bus = bus.toUpper();
      if (bus.startsWith(QStringLiteral("BUS")))
        bus.remove(0, 3);
      bool ok = false;
      const int number = bus.toInt(&ok);
      return ok ? number : 0;
    };
    const int from =
        busNumber(transformer.value(QStringLiteral("from")).toString());
    const int to =
        busNumber(transformer.value(QStringLiteral("to")).toString());
    if (from < 1 || to < 1 || from == to ||
        static_cast<std::size_t>(from) > nodes.size() ||
        static_cast<std::size_t>(to) > nodes.size())
      continue;
    const auto baseVoltage = [](int bus) { return bus <= 3 ? 20e3 : 230e3; };
    addTransformer(
        transformer.value(QStringLiteral("id")).toString(),
        static_cast<std::size_t>(from - 1), static_cast<std::size_t>(to - 1),
        baseVoltage(from), baseVoltage(to),
        transformer.value(QStringLiteral("resistanceOhm"), 0.01).toDouble(),
        transformer.value(QStringLiteral("inductanceH"), 0.08).toDouble());
  }
  return SystemTopology(60.0, SystemNodeList(nodes.begin(), nodes.end()),
                        components);
}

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
  if (preserveNaturalSpacing) {
    QStringList keys = layoutCenters.keys();
    std::sort(keys.begin(), keys.end());
    // The generic topology renderer sizes its own symbols. The desktop canvas
    // draws wider cards, so relax the extracted node centers to the canvas
    // card dimensions before normalizing them.
    for (int iteration = 0; iteration < 100; ++iteration) {
      bool moved = false;
      for (qsizetype i = 0; i < keys.size(); ++i) {
        QVariantMap first = layoutCenters.value(keys[i]).toMap();
        const bool firstBus = keys[i].startsWith(QStringLiteral("bus:"));
        for (qsizetype j = i + 1; j < keys.size(); ++j) {
          QVariantMap second = layoutCenters.value(keys[j]).toMap();
          const bool secondBus = keys[j].startsWith(QStringLiteral("bus:"));
          double dx = second.value(QStringLiteral("x")).toDouble() -
                      first.value(QStringLiteral("x")).toDouble();
          double dy = second.value(QStringLiteral("y")).toDouble() -
                      first.value(QStringLiteral("y")).toDouble();
          const double requiredX =
              (firstBus ? 56.0 : 43.0) + (secondBus ? 56.0 : 43.0) + 28.0;
          const double requiredY =
              (firstBus ? 26.0 : 20.0) + (secondBus ? 26.0 : 20.0) + 24.0;
          const double overlapX = requiredX - std::abs(dx);
          const double overlapY = requiredY - std::abs(dy);
          if (overlapX <= 0.0 || overlapY <= 0.0)
            continue;
          if (std::abs(dx) < 1e-6)
            dx = ((i + j) % 2 == 0) ? 1.0 : -1.0;
          if (std::abs(dy) < 1e-6)
            dy = ((i + j) % 2 == 0) ? 1.0 : -1.0;
          const bool moveX = overlapX <= overlapY;
          const double shift = (moveX ? overlapX : overlapY) / 2.0 + 1.0;
          if (moveX) {
            const double direction = dx > 0.0 ? 1.0 : -1.0;
            first.insert(QStringLiteral("x"),
                         first.value(QStringLiteral("x")).toDouble() -
                             direction * shift);
            second.insert(QStringLiteral("x"),
                          second.value(QStringLiteral("x")).toDouble() +
                              direction * shift);
          } else {
            const double direction = dy > 0.0 ? 1.0 : -1.0;
            first.insert(QStringLiteral("y"),
                         first.value(QStringLiteral("y")).toDouble() -
                             direction * shift);
            second.insert(QStringLiteral("y"),
                          second.value(QStringLiteral("y")).toDouble() +
                              direction * shift);
          }
          layoutCenters.insert(keys[i], first);
          layoutCenters.insert(keys[j], second);
          moved = true;
        }
      }
      if (!moved)
        break;
    }
  }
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
  double scale = 1.0;
  if (preserveNaturalSpacing) {
    // The SVG coordinates are in points; keep roughly one screen pixel per
    // point so the renderer's collision clearance matches the GUI block size.
    targetCanvasWidth = std::max(canvasWidth, width + 240.0);
    targetCanvasHeight = std::max(canvasHeight, height + 200.0);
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
  for (auto it = routes.cbegin();
       it != routes.cend() && !preserveNaturalSpacing; ++it) {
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
  Q_UNUSED(templateId);
  Q_UNUSED(configuration);
  Q_UNUSED(layoutName);
  Q_UNUSED(canvasWidth);
  Q_UNUSED(canvasHeight);
  return {};
#else
  SystemTopology system = templateId == QStringLiteral("ieee9-pf")
                              ? buildIeee9System(configuration)
                              : buildEditableSystem(configuration);
  SystemTopologyRenderer::Options options;
  if (layoutName == QStringLiteral("Left to right"))
    options.layout = SystemTopologyRenderer::Layout::LeftToRight;
  else if (layoutName == QStringLiteral("Top to bottom"))
    options.layout = SystemTopologyRenderer::Layout::TopToBottom;
  else
    options.layout = SystemTopologyRenderer::Layout::Quadratic;
  // Large editable benchmarks use the canvas's orthogonal edge-port routing;
  // skip the renderer's slower collision-aware spline pass.
  options.routeConnections =
      configuration.value(QStringLiteral("buses")).toList().size() < 39;
  options.spaciousLayout =
      configuration.value(QStringLiteral("buses")).toList().size() >= 39;
  options.guiBlocks = true;
  SystemTopologyRenderer renderer(system, symbolDirectory(), options);
  const QString svg = QString::fromStdString(renderer.renderSvg());
  const auto centers = extractNodeCenters(svg);
  if (centers.isEmpty())
    throw std::runtime_error(
        "The topology renderer returned no editable node positions.");
  return normalizeGeometry(
      centers, extractRoutes(svg), canvasWidth, canvasHeight,
      configuration.value(QStringLiteral("buses")).toList().size() >= 39);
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
  for (auto it = positions.cbegin(); it != positions.cend(); ++it) {
    if (!it.key().startsWith(QStringLiteral("component:")))
      continue;
    const QString id = it.key().mid(10);
    const QString lower = id.toLower();
    const QStringList connected = terminals.value(id);
    QString kind = QStringLiteral("component");
    if (lower.contains(QStringLiteral("transform")))
      kind = QStringLiteral("transformer");
    else if (lower.contains(QStringLiteral("line")) ||
             lower.contains(QStringLiteral("branch")) || connected.size() > 1)
      kind = QStringLiteral("line");
    else if (lower.contains(QStringLiteral("load")))
      kind = QStringLiteral("load");
    else if (lower.contains(QStringLiteral("generator")) ||
             lower.contains(QStringLiteral("source")) ||
             lower.contains(QStringLiteral("slack")) ||
             lower.contains(QStringLiteral("voltage")))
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
    if (connected.size() == 1)
      item.insert(QStringLiteral("bus"), connected.front());
    else if (connected.size() >= 2) {
      item.insert(QStringLiteral("from"), connected[0]);
      item.insert(QStringLiteral("to"), connected[1]);
    }
    components.push_back(item);
  }
  return {{QStringLiteral("buses"), buses},
          {QStringLiteral("components"), components},
          {QStringLiteral("routes"), routes}};
}
