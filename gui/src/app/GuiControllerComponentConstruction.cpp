// SPDX-License-Identifier: MPL-2.0

#include "GuiController.h"

#include "ComponentModelRegistry.h"
#include "Emt3ComponentCatalog.h"
#include "GuiModelIdentifiers.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

QString GuiController::createComponent(const QString &kind, double x,
                                       double y) {
  if (!std::isfinite(x) || !std::isfinite(y))
    return {};
  const bool ieee9 = m_model.templateId == QStringLiteral("ieee9-pf");
  if (kind == QStringLiteral("bus")) {
    const QString busKey =
        ieee9 ? QStringLiteral("layoutBuses") : QStringLiteral("buses");
    QVariantList buses = m_model.configuration.value(busKey).toList();
    const int busLimit = (m_model.templateId == QStringLiteral("ieee39") ||
                          m_model.templateId == QStringLiteral("ieee118") ||
                          m_model.templateId == QStringLiteral("cim-import"))
                             ? 200
                             : 20;
    if (buses.size() >= busLimit) {
      appendLog(
          QStringLiteral("This case supports up to %1 buses.").arg(busLimit));
      return {};
    }
    const QString id = ieee9 ? QStringLiteral("BUS%1").arg(buses.size() + 1)
                             : GuiModelIdentifiers::nextSequentialId(
                                   buses, QStringLiteral("bus"));
    const int number = buses.size() + 1;
    QVariantMap bus{{"id", id},
                    {"name", QStringLiteral("Bus %1").arg(number)},
                    {"x", std::clamp(x, 0.05, 0.95)},
                    {"y", std::clamp(y, 0.08, 0.92)}};
    if (!ieee9) {
      double nominalVoltageV =
          m_model.configuration.contains(QStringLiteral("nominalVoltageV"))
              ? m_model.configuration.value(QStringLiteral("nominalVoltageV"))
                    .toDouble()
              : m_model.configuration
                        .value(QStringLiteral("sourceVoltageKv"), 230.0)
                        .toDouble() *
                    1000.0;
      double nearestDistance = std::numeric_limits<double>::infinity();
      for (const QVariant &existingValue : std::as_const(buses)) {
        const QVariantMap existing = existingValue.toMap();
        const double dx = existing.value(QStringLiteral("x")).toDouble() - x;
        const double dy = existing.value(QStringLiteral("y")).toDouble() - y;
        const double distance = dx * dx + dy * dy;
        if (distance < nearestDistance) {
          nearestDistance = distance;
          nominalVoltageV =
              existing.value(QStringLiteral("nominalVoltageV"), nominalVoltageV)
                  .toDouble();
        }
      }
      bus.insert(QStringLiteral("nominalVoltageV"), nominalVoltageV);
    }
    buses.push_back(bus);
    m_model.configuration.insert(busKey, buses);
    if (ieee9) {
      QVariantList electricalBuses =
          m_model.configuration.value(QStringLiteral("extraBuses")).toList();
      electricalBuses.push_back(
          QVariantMap{{"id", id}, {"baseVoltageKv", 230.0}});
      m_model.configuration.insert(QStringLiteral("extraBuses"),
                                   electricalBuses);
    }
    emit configurationChanged();
    appendLog(QStringLiteral("Dropped a bus block onto the diagram."));
    return id;
  }
  const bool benchmarkTemplate =
      m_model.templateId == QStringLiteral("ieee9-pf") ||
      m_model.templateId == QStringLiteral("ieee39") ||
      m_model.templateId == QStringLiteral("ieee118") ||
      m_model.templateId == QStringLiteral("cim-import");
  const bool ieee9NetworkComponent =
      ieee9 &&
      (kind == QStringLiteral("load") || kind == QStringLiteral("line") ||
       kind == QStringLiteral("transformer"));
  if ((m_model.templateId == QStringLiteral("emt3-canvas") ||
       benchmarkTemplate) &&
      !ieee9NetworkComponent) {
    double defaultNominalVoltageV =
        m_model.configuration
            .value(QStringLiteral("nominalVoltageV"),
                   m_model.configuration
                           .value(QStringLiteral("sourceVoltageKv"), 0.4)
                           .toDouble() *
                       1000.0)
            .toDouble();
    if (ieee9) {
      for (const QVariant &value :
           m_model.configuration.value(QStringLiteral("baseComponents"))
               .toList()) {
        const QVariantMap component = value.toMap();
        if (component.value(QStringLiteral("kind")).toString() ==
            QStringLiteral("source")) {
          defaultNominalVoltageV =
              component
                  .value(QStringLiteral("voltageV"), defaultNominalVoltageV)
                  .toDouble();
          break;
        }
      }
    }
    const QVariantMap descriptor = emt3ComponentDescriptor(kind);
    if (descriptor.isEmpty()) {
      appendLog(
          QStringLiteral("That component is not in the component library."));
      return {};
    }
    QVariantList components =
        m_model.configuration.value(QStringLiteral("emt3Components")).toList();
    if (components.size() >= 128) {
      appendLog(QStringLiteral("A canvas case supports up to 128 components."));
      return {};
    }
    const QString id = GuiModelIdentifiers::nextSequentialId(
        components, kind + QLatin1Char('_'));
    QVariantList connections;
    const int terminalCount =
        descriptor.value(QStringLiteral("terminalCount")).toInt();
    for (int port = 0; port < terminalCount; ++port)
      connections.push_back(QString{});
    const QVariantMap parameters =
        emt3ComponentDefaultParameters(kind, defaultNominalVoltageV);
    QVariantMap component{{"id", id},
                          {"kind", kind},
                          {"title", descriptor.value(QStringLiteral("title"))},
                          {"terminalCount", terminalCount},
                          {"connections", connections},
                          {"parameters", parameters},
                          {"x", std::clamp(x, 0.05, 0.95)},
                          {"y", std::clamp(y, 0.08, 0.92)}};
    components.push_back(component);
    m_model.configuration.insert(QStringLiteral("emt3Components"), components);
    emit configurationChanged();
    appendLog(QStringLiteral("Dropped %1 onto the canvas.")
                  .arg(descriptor.value(QStringLiteral("title")).toString()));
    return id;
  }
  QString key, prefix;
  QVariantMap item;
  if (kind == QStringLiteral("load")) {
    key = ieee9 ? QStringLiteral("extraLoads") : QStringLiteral("loads");
    prefix = ieee9 ? QStringLiteral("extraLoad") : QStringLiteral("load");
    item = {{"bus", ""}};
    if (ieee9) {
      item.insert(QStringLiteral("activePowerMw"), 10.0);
      item.insert(QStringLiteral("reactivePowerMvar"), 5.0);
    } else {
      item.insert(
          QStringLiteral("activePowerKw"),
          m_model.configuration.value(QStringLiteral("loadActiveKw"), 100.0)
              .toDouble());
      item.insert(
          QStringLiteral("reactivePowerKvar"),
          m_model.configuration.value(QStringLiteral("loadReactiveKvar"), 50.0)
              .toDouble());
    }
  } else if (kind == QStringLiteral("line")) {
    key = ieee9 ? QStringLiteral("extraLines") : QStringLiteral("lines");
    prefix = ieee9 ? QStringLiteral("extraLine") : QStringLiteral("line");
    item = {{"from", ""},
            {"to", ""},
            {"resistanceOhm",
             ieee9 ? 0.05
                   : m_model.configuration
                         .value(QStringLiteral("lineResistance"), 0.05)
                         .toDouble()},
            {"inductanceH", 0.1},
            {"capacitanceF", 0.1e-6}};
  } else if (kind == QStringLiteral("transformer") && ieee9) {
    key = QStringLiteral("extraTransformers");
    prefix = QStringLiteral("extraTransformer");
    item = {{"from", ""},
            {"to", ""},
            {"resistanceOhm", 0.0},
            {"inductanceH", 0.0808}};
  } else {
    appendLog(QStringLiteral("That component is not available in this case."));
    return {};
  }

  QVariantList items = m_model.configuration.value(key).toList();
  const int limit = kind == QStringLiteral("transformer") ? 16 : 32;
  if (items.size() >= limit) {
    appendLog(QStringLiteral("The case has reached its component limit."));
    return {};
  }
  const QString id = GuiModelIdentifiers::nextSequentialId(items, prefix);
  item.insert(QStringLiteral("id"), id);
  item.insert(QStringLiteral("x"), std::clamp(x, 0.05, 0.95));
  item.insert(QStringLiteral("y"), std::clamp(y, 0.08, 0.92));
  items.push_back(item);
  m_model.configuration.insert(key, items);
  m_model.configuration.insert(QStringLiteral("diagramRoutes"), QVariantMap{});
  emit configurationChanged();
  appendLog(QStringLiteral("Dropped a %1 block onto the diagram.").arg(kind));
  return id;
}

void GuiController::connectComponent(const QString &kind,
                                     const QString &componentId,
                                     const QString &busId, int port,
                                     int busPort) {
  const bool ieee9 = m_model.templateId == QStringLiteral("ieee9-pf");
  const QVariantList buses =
      ieee9
          ? m_model.configuration.value(QStringLiteral("layoutBuses")).toList()
          : m_model.configuration.value(QStringLiteral("buses")).toList();
  bool busExists = false;
  for (const QVariant &value : buses)
    busExists = busExists ||
                value.toMap().value(QStringLiteral("id")).toString() == busId;
  if (!busExists) {
    appendLog(QStringLiteral("Connect to a bus on the diagram."));
    return;
  }

  const QVariantList canvasComponents =
      m_model.configuration.value(QStringLiteral("emt3Components")).toList();
  const bool isCanvasComponent =
      m_model.templateId == QStringLiteral("emt3-canvas") ||
      std::any_of(canvasComponents.cbegin(), canvasComponents.cend(),
                  [&componentId](const QVariant &value) {
                    return value.toMap().value(QStringLiteral("id")) ==
                           componentId;
                  });
  if (isCanvasComponent) {
    QVariantList components =
        m_model.configuration.value(QStringLiteral("emt3Components")).toList();
    for (QVariant &value : components) {
      QVariantMap component = value.toMap();
      if (component.value(QStringLiteral("id")).toString() != componentId ||
          component.value(QStringLiteral("kind")).toString() != kind)
        continue;
      QVariantList connections =
          component.value(QStringLiteral("connections")).toList();
      if (port < 0 || port >= connections.size()) {
        appendLog(QStringLiteral("That component port is not available."));
        return;
      }
      for (int other = 0; other < connections.size(); ++other) {
        if (other != port && connections[other].toString() == busId) {
          appendLog(QStringLiteral(
              "A component cannot connect both ends to the same bus."));
          return;
        }
      }
      connections[port] = busId;
      if (m_model.templateId != QStringLiteral("emt3-canvas")) {
        double connectedVoltage = 0.0;
        for (const QVariant &busValue : buses) {
          const QVariantMap bus = busValue.toMap();
          if (bus.value(QStringLiteral("id")).toString() == busId) {
            connectedVoltage =
                bus.value(QStringLiteral("nominalVoltageV")).toDouble();
            break;
          }
        }
        if (connectedVoltage <= 0.0 && ieee9) {
          for (const QVariant &baseValue :
               m_model.configuration.value(QStringLiteral("baseComponents"))
                   .toList()) {
            const QVariantMap base = baseValue.toMap();
            if (base.value(QStringLiteral("kind")).toString() ==
                QStringLiteral("source")) {
              if (base.value(QStringLiteral("bus")).toString() == busId)
                connectedVoltage =
                    base.value(QStringLiteral("voltageV")).toDouble();
            } else if (base.value(QStringLiteral("kind")).toString() ==
                       QStringLiteral("transformer")) {
              if (base.value(QStringLiteral("from")).toString() == busId)
                connectedVoltage =
                    base.value(QStringLiteral("nominalVoltagePrimaryV"))
                        .toDouble();
              else if (base.value(QStringLiteral("to")).toString() == busId)
                connectedVoltage =
                    base.value(QStringLiteral("nominalVoltageSecondaryV"))
                        .toDouble();
            }
          }
          for (const QVariant &extraValue :
               m_model.configuration.value(QStringLiteral("extraBuses"))
                   .toList()) {
            const QVariantMap extra = extraValue.toMap();
            if (extra.value(QStringLiteral("id")).toString() == busId)
              connectedVoltage =
                  extra.value(QStringLiteral("baseVoltageKv"), 230.0)
                      .toDouble() *
                  1000.0;
          }
          if (connectedVoltage <= 0.0)
            connectedVoltage = 230000.0;
        }
        QVariantMap parameters =
            component.value(QStringLiteral("parameters")).toMap();
        if (connectedVoltage > 0.0) {
          const bool generator =
              kind.startsWith(QStringLiteral("synchronous-generator-")) ||
              kind == QStringLiteral("ssn-synchronous-generator") ||
              kind == QStringLiteral("ssn-synchronous-generator-full-order") ||
              kind == QStringLiteral("ssn-gfm") ||
              kind == QStringLiteral("vsi-voltage-control-vco") ||
              kind == QStringLiteral("network-injection") ||
              kind == QStringLiteral("voltage-source") ||
              kind == QStringLiteral("controlled-voltage-source") ||
              kind == QStringLiteral("voltage-source-norton");
          if (generator)
            parameters.insert(QStringLiteral("voltageV"), connectedVoltage);
          if ((kind == QStringLiteral("transformer") ||
               kind == QStringLiteral("ssn-transformer")) &&
              port < 2) {
            parameters.insert(port == 0
                                  ? QStringLiteral("nominalVoltagePrimaryV")
                                  : QStringLiteral("nominalVoltageSecondaryV"),
                              connectedVoltage);
            const double primary =
                parameters.value(QStringLiteral("nominalVoltagePrimaryV"))
                    .toDouble();
            const double secondary =
                parameters.value(QStringLiteral("nominalVoltageSecondaryV"))
                    .toDouble();
            if (primary > 0.0 && secondary > 0.0)
              parameters.insert(QStringLiteral("ratioAbs"),
                                primary / secondary);
          }
          component.insert(QStringLiteral("parameters"), parameters);
        }
      }
      component.insert(QStringLiteral("connections"), connections);
      value = component;
      m_model.configuration.insert(QStringLiteral("emt3Components"),
                                   components);
      emit configurationChanged();
      appendLog(QStringLiteral("Connected %1 port %2 to %3.")
                    .arg(componentId)
                    .arg(port + 1)
                    .arg(busId));
      return;
    }
    return;
  }

  const QString key =
      kind == QStringLiteral("load")
          ? (ieee9 ? QStringLiteral("extraLoads") : QStringLiteral("loads"))
          : (kind == QStringLiteral("line")
                 ? (ieee9 ? QStringLiteral("extraLines")
                          : QStringLiteral("lines"))
                 : (kind == QStringLiteral("shunt")
                        ? QStringLiteral("shunts")
                        : QStringLiteral("extraTransformers")));
  QVariantList items = m_model.configuration.value(key).toList();
  bool found = false;
  for (QVariant &value : items) {
    QVariantMap item = value.toMap();
    if (item.value(QStringLiteral("id")).toString() != componentId)
      continue;
    if (kind == QStringLiteral("line") && ieee9) {
      auto busNumber = [](const QString &id) {
        if (!id.startsWith(QStringLiteral("BUS"), Qt::CaseInsensitive))
          return 0;
        bool ok = false;
        const int number = id.mid(3).toInt(&ok);
        return ok ? number : 0;
      };
      const int maxBus =
          9 + m_model.configuration.value(QStringLiteral("extraBuses"))
                  .toList()
                  .size();
      if (busNumber(busId) < 4 || busNumber(busId) > maxBus) {
        appendLog(
            QStringLiteral("IEEE9 PiLines connect existing 230 kV buses."));
        return;
      }
    }
    const bool oneTerminal =
        kind == QStringLiteral("load") || kind == QStringLiteral("shunt");
    const QString field = oneTerminal ? QStringLiteral("bus")
                                      : (port == 0 ? QStringLiteral("from")
                                                   : QStringLiteral("to"));
    const QString other =
        item.value(field == QStringLiteral("from") ? QStringLiteral("to")
                                                   : QStringLiteral("from"))
            .toString();
    if (!oneTerminal && !other.isEmpty() && other == busId) {
      appendLog(QStringLiteral("A component needs two different bus ends."));
      return;
    }
    item.insert(field, busId);
    item.insert(oneTerminal ? QStringLiteral("busPort")
                            : (port == 0 ? QStringLiteral("fromBusPort")
                                         : QStringLiteral("toBusPort")),
                busPort >= 0 && busPort <= 3 ? busPort : -1);
    value = item;
    found = true;
    break;
  }
  if (!found)
    return;
  m_model.configuration.insert(key, items);
  m_model.configuration.insert(QStringLiteral("diagramRoutes"), QVariantMap{});
  emit configurationChanged();
  appendLog(QStringLiteral("Connected %1 to %2.").arg(componentId, busId));
}
