// SPDX-License-Identifier: MPL-2.0

#include "GuiController.h"

#include "ComponentModelRegistry.h"
#include "Emt3ComponentCatalog.h"
#include "GuiLayoutConfiguration.h"

#include <QSet>

#include <algorithm>
#include <cmath>
#include <exception>
#include <limits>
#include <utility>

namespace {
QString nextId(const QVariantList &entries, const QString &prefix) {
  int candidate = 1;
  for (;;) {
    const QString id = prefix + QString::number(candidate);
    bool exists = false;
    for (const auto &entry : entries)
      if (entry.toMap().value(QStringLiteral("id")).toString() == id) {
        exists = true;
        break;
      }
    if (!exists)
      return id;
    ++candidate;
  }
}
} // namespace

QString GuiController::createComponent(const QString &kind, double x,
                                       double y) {
  if (!std::isfinite(x) || !std::isfinite(y))
    return {};
  const bool ieee9 = m_templateId == QStringLiteral("ieee9-pf");
  if (kind == QStringLiteral("bus")) {
    const QString busKey =
        ieee9 ? QStringLiteral("layoutBuses") : QStringLiteral("buses");
    QVariantList buses = m_configuration.value(busKey).toList();
    const int busLimit = (m_templateId == QStringLiteral("ieee39") ||
                          m_templateId == QStringLiteral("ieee118") ||
                          m_templateId == QStringLiteral("cim-import"))
                             ? 200
                             : 20;
    if (buses.size() >= busLimit) {
      appendLog(
          QStringLiteral("This case supports up to %1 buses.").arg(busLimit));
      return {};
    }
    const QString id = ieee9 ? QStringLiteral("BUS%1").arg(buses.size() + 1)
                             : nextId(buses, QStringLiteral("bus"));
    const int number = buses.size() + 1;
    QVariantMap bus{{"id", id},
                    {"name", QStringLiteral("Bus %1").arg(number)},
                    {"x", std::clamp(x, 0.05, 0.95)},
                    {"y", std::clamp(y, 0.08, 0.92)}};
    if (!ieee9) {
      double nominalVoltageV =
          m_configuration.contains(QStringLiteral("nominalVoltageV"))
              ? m_configuration.value(QStringLiteral("nominalVoltageV"))
                    .toDouble()
              : m_configuration.value(QStringLiteral("sourceVoltageKv"), 230.0)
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
    m_configuration.insert(busKey, buses);
    if (ieee9) {
      QVariantList electricalBuses =
          m_configuration.value(QStringLiteral("extraBuses")).toList();
      electricalBuses.push_back(
          QVariantMap{{"id", id}, {"baseVoltageKv", 230.0}});
      m_configuration.insert(QStringLiteral("extraBuses"), electricalBuses);
    }
    emit configurationChanged();
    appendLog(QStringLiteral("Dropped a bus block onto the diagram."));
    return id;
  }
  const bool benchmarkTemplate = m_templateId == QStringLiteral("ieee9-pf") ||
                                 m_templateId == QStringLiteral("ieee39") ||
                                 m_templateId == QStringLiteral("ieee118") ||
                                 m_templateId == QStringLiteral("cim-import");
  if (m_templateId == QStringLiteral("emt3-canvas") || benchmarkTemplate) {
    double defaultNominalVoltageV =
        m_configuration
            .value(QStringLiteral("nominalVoltageV"),
                   m_configuration.value(QStringLiteral("sourceVoltageKv"), 0.4)
                           .toDouble() *
                       1000.0)
            .toDouble();
    if (ieee9) {
      for (const QVariant &value :
           m_configuration.value(QStringLiteral("baseComponents")).toList()) {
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
        m_configuration.value(QStringLiteral("emt3Components")).toList();
    if (components.size() >= 128) {
      appendLog(QStringLiteral("A canvas case supports up to 128 components."));
      return {};
    }
    const QString id = nextId(components, kind + QLatin1Char('_'));
    QVariantList connections;
    const int terminalCount =
        descriptor.value(QStringLiteral("terminalCount")).toInt();
    for (int port = 0; port < terminalCount; ++port)
      connections.push_back(QString{});
    QVariantMap parameters;
    if (kind == QStringLiteral("network-injection") ||
        kind == QStringLiteral("voltage-source") ||
        kind == QStringLiteral("controlled-voltage-source") ||
        kind == QStringLiteral("voltage-source-norton")) {
      parameters = {{"voltageV", defaultNominalVoltageV}};
      if (kind == QStringLiteral("voltage-source-norton"))
        parameters.insert(QStringLiteral("resistanceOhm"), 0.1);
    } else if (kind == QStringLiteral("pi-line") ||
               kind == QStringLiteral("ssn-pi-line"))
      parameters = {{"resistanceOhm", 0.01},
                    {"inductanceH", 0.1e-3},
                    {"capacitanceF", 1e-6}};
    else if (kind == QStringLiteral("half-decoupling-line"))
      parameters = {{"resistanceOhm", 0.5},
                    {"inductanceH", 0.01},
                    {"capacitanceF", 1e-4}};
    else if (kind == QStringLiteral("transformer") ||
             kind == QStringLiteral("ssn-transformer"))
      parameters = {{"nominalVoltagePrimaryV", defaultNominalVoltageV},
                    {"nominalVoltageSecondaryV", defaultNominalVoltageV},
                    {"ratedPowerVA", 100000.0},
                    {"ratioAbs", 1.0},
                    {"phaseShiftRad", 0.0},
                    {"resistanceOhm", 0.01},
                    {"inductanceH", 0.1e-3}};
    if (kind == QStringLiteral("ssn-transformer")) {
      parameters.insert(QStringLiteral("noLoadCurrentPu"), 0.01);
      parameters.insert(QStringLiteral("noLoadLossPu"), 0.001);
    } else if (kind == QStringLiteral("rx-line"))
      parameters = {{"resistanceOhm", 0.01}, {"inductanceH", 0.1e-3}};
    else if (kind == QStringLiteral("resistor"))
      parameters = {{"resistanceOhm", 10.0}};
    else if (kind == QStringLiteral("series-resistor"))
      parameters = {{"resistanceOhm", 10.0}};
    else if (kind == QStringLiteral("inductor"))
      parameters = {{"inductanceH", 0.01}};
    else if (kind == QStringLiteral("piecewise-linear-inductor"))
      parameters = {{"inductanceH", 0.01},
                    {"kneeCurrentA", 100.0},
                    {"saturationCurrentA", 200.0},
                    {"saturationInductanceH", 0.001}};
    else if (kind == QStringLiteral("ssn-inductor"))
      parameters = {{"inductanceH", 0.5}};
    else if (kind == QStringLiteral("ssn-capacitor"))
      parameters = {{"capacitanceF", 10e-6}};
    else if (kind == QStringLiteral("ssn-rlc"))
      parameters = {{"resistanceOhm", 0.01},
                    {"inductanceH", 0.01},
                    {"capacitanceF", 10e-6}};
    else if (kind == QStringLiteral("capacitor"))
      parameters = {{"capacitanceF", 1e-6}};
    else if (kind == QStringLiteral("shunt"))
      parameters = {{"conductanceS", 1e-6}, {"susceptanceS", 0.0}};
    else if (kind == QStringLiteral("series-switch") ||
             kind == QStringLiteral("switch"))
      parameters = {{"openResistanceOhm", 1e6},
                    {"closedResistanceOhm", 1e-3},
                    {"closed", true}};
    else if (kind == QStringLiteral("synchronous-generator-ideal"))
      parameters = {{"ratedApparentPowerVA", 100000.0},
                    {"activePowerW", 30000.0},
                    {"voltageV", defaultNominalVoltageV}};
    else if (kind ==
             QStringLiteral("synchronous-generator-transient-stability"))
      parameters = {{"ratedApparentPowerVA", 100000.0},
                    {"activePowerW", 30000.0},
                    {"voltageV", defaultNominalVoltageV},
                    {"inertiaSeconds", 3.5},
                    {"resistancePu", 0.003},
                    {"transientReactancePu", 0.3},
                    {"dampingPu", 1.0}};
    else if (kind == QStringLiteral("ssn-induction-motor"))
      parameters = {{"activePowerW", 2818.25588286459},
                    {"reactivePowerVar", 3282.7396512536484},
                    {"polePairs", 2},
                    {"statorResistanceOhm", 2.0},
                    {"rotorResistanceOhm", 1.5},
                    {"statorInductanceH", 0.16},
                    {"rotorInductanceH", 0.16},
                    {"mutualInductanceH", 0.15},
                    {"rotorInertiaKgM2", 0.05},
                    {"mechanicalDampingNmS", 0.003183098861837907}};
    else if (kind == QStringLiteral("ssn-gfm"))
      parameters = {{"ratedApparentPowerVA", 100000.0},
                    {"activePowerW", 30000.0},
                    {"voltageV", defaultNominalVoltageV},
                    {"virtualInertia", 0.2},
                    {"dampingCoefficient", 25.0},
                    {"voltageDroopGain", 1.0 / 15.0},
                    {"reactiveIntegralGain", 0.3},
                    {"reactivePowerDroopGain", 1.0 / 15.0},
                    {"reactiveDroopCutoffHz", 10.0},
                    {"activeDampingGain", 0.0},
                    {"powerFilterCutoffHz", 100.0},
                    {"gridCurrentFeedforward", 0.0},
                    {"virtualResistanceOhm", 0.0},
                    {"virtualReactanceOhm", 0.0}};
    else if (kind == QStringLiteral("synchronous-generator-dq-trapezoidal") ||
             kind == QStringLiteral("synchronous-generator-dq-ode") ||
             kind == QStringLiteral("synchronous-generator-vbr"))
      parameters = {{"ratedApparentPowerVA", 100000.0},
                    {"activePowerW", 30000.0},
                    {"voltageV", defaultNominalVoltageV},
                    {"inertiaSeconds", 3.7},
                    {"xdPu", 1.8099},
                    {"xqPu", 1.7600},
                    {"xdTransientPu", 0.2999},
                    {"xqTransientPu", 0.6500},
                    {"xdSubtransientPu", 0.2299},
                    {"xqSubtransientPu", 0.2500},
                    {"td0TransientSeconds", 8.0669},
                    {"tq0TransientSeconds", 0.9991},
                    {"td0SubtransientSeconds", 0.0300},
                    {"tq0SubtransientSeconds", 0.0700},
                    {"poleNumber", 2},
                    {"nominalFieldCurrentA", 1300.0},
                    {"statorResistancePu", 0.003},
                    {"leakageInductancePu", 0.15}};
    else if (kind.startsWith(QStringLiteral("synchronous-generator-")) ||
             kind == QStringLiteral("ssn-synchronous-generator"))
      parameters = {{"ratedApparentPowerVA", 100000.0},
                    {"activePowerW", 30000.0},
                    {"voltageV", defaultNominalVoltageV},
                    {"inertiaSeconds", 3.5},
                    {"xdPu", 1.8},
                    {"xqPu", 1.7},
                    {"x0Pu", 0.1},
                    {"xdTransientPu", 0.3},
                    {"xqTransientPu", 0.55},
                    {"td0TransientSeconds", 8.0},
                    {"tq0TransientSeconds", 0.4},
                    {"xdSubtransientPu", 0.2},
                    {"xqSubtransientPu", 0.2},
                    {"td0SubtransientSeconds", 0.03},
                    {"tq0SubtransientSeconds", 0.05},
                    {"dampingPu", 0.0}};
    else if (kind == QStringLiteral("vsi-average-dq") ||
             kind == QStringLiteral("gfl"))
      parameters = {{"activePowerW", 10000.0}, {"reactivePowerVar", 5000.0}};
    else if (kind == QStringLiteral("ssn-gfl") ||
             kind == QStringLiteral("ssn-gfl-split"))
      parameters = {{"activePowerW", 10000.0},
                    {"reactivePowerVar", 5000.0},
                    {"filterInductanceH", 2e-3},
                    {"filterCapacitanceF", 10e-6},
                    {"filterResistanceOhm", 0.2},
                    {"couplingResistanceOhm", 0.2},
                    {"pllKp", 0.1},
                    {"pllKi", 10.0},
                    {"powerFilterCutoffHz", 20.0},
                    {"powerKp", 1e-3},
                    {"powerKi", 0.1},
                    {"currentKp", 0.2},
                    {"currentKi", 100.0}};
    else if (kind == QStringLiteral("vsi-state-space"))
      parameters = {
          {"activePowerW", 10000.0},    {"reactivePowerVar", 5000.0},
          {"filterInductanceH", 2e-3},  {"filterCapacitanceF", 10e-6},
          {"filterResistanceOhm", 0.2}, {"couplingResistanceOhm", 0.2}};
    else if (kind == QStringLiteral("vsi-voltage-control-vco"))
      parameters = {{"ratedApparentPowerVA", 100000.0},
                    {"activePowerW", 10000.0},
                    {"voltageV", defaultNominalVoltageV},
                    {"filterInductanceH", 100e-6},
                    {"filterCapacitanceF", 2.5e-3},
                    {"filterResistanceOhm", 2.07e-3},
                    {"couplingResistanceOhm", 10e-6}};
    else if (kind == QStringLiteral("pq-load") ||
             kind == QStringLiteral("rx-load") ||
             kind == QStringLiteral("current-source") ||
             kind == QStringLiteral("controlled-current-source") ||
             kind == QStringLiteral("ssn-impedance-load") ||
             kind == QStringLiteral("vsi-average-dq"))
      parameters = {{"activePowerW", 30000.0}, {"reactivePowerVar", 15000.0}};
    QVariantMap component{{"id", id},
                          {"kind", kind},
                          {"title", descriptor.value(QStringLiteral("title"))},
                          {"terminalCount", terminalCount},
                          {"connections", connections},
                          {"parameters", parameters},
                          {"x", std::clamp(x, 0.05, 0.95)},
                          {"y", std::clamp(y, 0.08, 0.92)}};
    components.push_back(component);
    m_configuration.insert(QStringLiteral("emt3Components"), components);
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
      item.insert(QStringLiteral("activePowerKw"),
                  m_configuration.value(QStringLiteral("loadActiveKw"), 100.0)
                      .toDouble());
      item.insert(
          QStringLiteral("reactivePowerKvar"),
          m_configuration.value(QStringLiteral("loadReactiveKvar"), 50.0)
              .toDouble());
    }
  } else if (kind == QStringLiteral("line")) {
    key = ieee9 ? QStringLiteral("extraLines") : QStringLiteral("lines");
    prefix = ieee9 ? QStringLiteral("extraLine") : QStringLiteral("line");
    item = {{"from", ""},
            {"to", ""},
            {"resistanceOhm",
             ieee9
                 ? 0.05
                 : m_configuration.value(QStringLiteral("lineResistance"), 0.05)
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

  QVariantList items = m_configuration.value(key).toList();
  const int limit = kind == QStringLiteral("transformer") ? 16 : 32;
  if (items.size() >= limit) {
    appendLog(QStringLiteral("The case has reached its component limit."));
    return {};
  }
  const QString id = nextId(items, prefix);
  item.insert(QStringLiteral("id"), id);
  item.insert(QStringLiteral("x"), std::clamp(x, 0.05, 0.95));
  item.insert(QStringLiteral("y"), std::clamp(y, 0.08, 0.92));
  items.push_back(item);
  m_configuration.insert(key, items);
  m_configuration.insert(QStringLiteral("diagramRoutes"), QVariantMap{});
  emit configurationChanged();
  appendLog(QStringLiteral("Dropped a %1 block onto the diagram.").arg(kind));
  return id;
}

void GuiController::connectComponent(const QString &kind,
                                     const QString &componentId,
                                     const QString &busId, int port,
                                     int busPort) {
  const bool ieee9 = m_templateId == QStringLiteral("ieee9-pf");
  const QVariantList buses =
      ieee9 ? m_configuration.value(QStringLiteral("layoutBuses")).toList()
            : m_configuration.value(QStringLiteral("buses")).toList();
  bool busExists = false;
  for (const QVariant &value : buses)
    busExists = busExists ||
                value.toMap().value(QStringLiteral("id")).toString() == busId;
  if (!busExists) {
    appendLog(QStringLiteral("Connect to a bus on the diagram."));
    return;
  }

  const QVariantList canvasComponents =
      m_configuration.value(QStringLiteral("emt3Components")).toList();
  const bool isCanvasComponent =
      m_templateId == QStringLiteral("emt3-canvas") ||
      std::any_of(canvasComponents.cbegin(), canvasComponents.cend(),
                  [&componentId](const QVariant &value) {
                    return value.toMap().value(QStringLiteral("id")) ==
                           componentId;
                  });
  if (isCanvasComponent) {
    QVariantList components =
        m_configuration.value(QStringLiteral("emt3Components")).toList();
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
      if (m_templateId != QStringLiteral("emt3-canvas")) {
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
               m_configuration.value(QStringLiteral("baseComponents"))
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
               m_configuration.value(QStringLiteral("extraBuses")).toList()) {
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
      m_configuration.insert(QStringLiteral("emt3Components"), components);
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
                 : QStringLiteral("extraTransformers"));
  QVariantList items = m_configuration.value(key).toList();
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
          9 +
          m_configuration.value(QStringLiteral("extraBuses")).toList().size();
      if (busNumber(busId) < 4 || busNumber(busId) > maxBus) {
        appendLog(
            QStringLiteral("IEEE9 PiLines connect existing 230 kV buses."));
        return;
      }
    }
    const QString field =
        kind == QStringLiteral("load")
            ? QStringLiteral("bus")
            : (port == 0 ? QStringLiteral("from") : QStringLiteral("to"));
    const QString other =
        item.value(field == QStringLiteral("from") ? QStringLiteral("to")
                                                   : QStringLiteral("from"))
            .toString();
    if (kind != QStringLiteral("load") && !other.isEmpty() && other == busId) {
      appendLog(QStringLiteral("A component needs two different bus ends."));
      return;
    }
    item.insert(field, busId);
    item.insert(kind == QStringLiteral("load")
                    ? QStringLiteral("busPort")
                    : (port == 0 ? QStringLiteral("fromBusPort")
                                 : QStringLiteral("toBusPort")),
                busPort >= 0 && busPort <= 3 ? busPort : -1);
    value = item;
    found = true;
    break;
  }
  if (!found)
    return;
  m_configuration.insert(key, items);
  m_configuration.insert(QStringLiteral("diagramRoutes"), QVariantMap{});
  emit configurationChanged();
  appendLog(QStringLiteral("Connected %1 to %2.").arg(componentId, busId));
}

void GuiController::moveComponent(const QString &kind,
                                  const QString &componentId, double x,
                                  double y) {
  if (!std::isfinite(x) || !std::isfinite(y))
    return;
  if (m_templateId.startsWith(QStringLiteral("cpp-"))) {
    QVariantMap topology =
        m_configuration.value(QStringLiteral("genericTopology")).toMap();
    QVariantList components =
        topology.value(QStringLiteral("components")).toList();
    for (QVariant &value : components) {
      QVariantMap component = value.toMap();
      if (component.value(QStringLiteral("id")).toString() != componentId)
        continue;
      component.insert(QStringLiteral("x"), std::clamp(x, 0.05, 0.95));
      component.insert(QStringLiteral("y"), std::clamp(y, 0.08, 0.92));
      value = component;
      topology.insert(QStringLiteral("components"), components);
      topology.insert(QStringLiteral("routes"), QVariantMap{});
      GuiLayoutConfiguration::clearCppLayoutConnectionPorts(topology);
      m_configuration.insert(QStringLiteral("genericTopology"), topology);
      m_genericTopologyLayouts.insert(
          m_templateId, QVariantMap{{QStringLiteral("Quadratic"), topology}});
      emit configurationChanged();
      return;
    }
    return;
  }
  const QVariantList canvasComponents =
      m_configuration.value(QStringLiteral("emt3Components")).toList();
  const bool isCanvasComponent =
      m_templateId == QStringLiteral("emt3-canvas") ||
      std::any_of(canvasComponents.cbegin(), canvasComponents.cend(),
                  [&componentId](const QVariant &value) {
                    return value.toMap().value(QStringLiteral("id")) ==
                           componentId;
                  });
  if (isCanvasComponent) {
    QVariantList components =
        m_configuration.value(QStringLiteral("emt3Components")).toList();
    for (QVariant &value : components) {
      QVariantMap component = value.toMap();
      if (component.value(QStringLiteral("id")).toString() != componentId)
        continue;
      component.insert(QStringLiteral("x"), std::clamp(x, 0.05, 0.95));
      component.insert(QStringLiteral("y"), std::clamp(y, 0.08, 0.92));
      value = component;
      m_configuration.insert(QStringLiteral("emt3Components"), components);
      emit configurationChanged();
      return;
    }
    return;
  }
  const double px = std::clamp(x, 0.05, 0.95);
  const double py = std::clamp(y, 0.08, 0.92);
  // Keep all diagram movement overrides in one place. Writing x/y into an
  // equipment record is ineffective when diagramPositions also contains the
  // auto-layout location, and leaves the rendered object at its old position.
  Q_UNUSED(kind);
  QVariantMap positions =
      m_configuration.value(QStringLiteral("diagramPositions")).toMap();
  positions.insert(componentId, QVariantMap{{QStringLiteral("x"), px},
                                            {QStringLiteral("y"), py}});
  m_configuration.insert(QStringLiteral("diagramPositions"), positions);
  m_configuration.insert(QStringLiteral("diagramRoutes"), QVariantMap{});
  emit configurationChanged();
}

void GuiController::deleteComponent(const QString &kind,
                                    const QString &componentId) {
  QVariantList components =
      m_configuration.value(QStringLiteral("emt3Components")).toList();
  const bool isCanvasComponent =
      m_templateId == QStringLiteral("emt3-canvas") ||
      std::any_of(components.cbegin(), components.cend(),
                  [&componentId](const QVariant &entry) {
                    return entry.toMap().value(QStringLiteral("id")) ==
                           componentId;
                  });
  if (isCanvasComponent && kind != QStringLiteral("bus")) {
    for (qsizetype i = 0; i < components.size(); ++i) {
      if (components[i].toMap().value(QStringLiteral("id")).toString() ==
          componentId) {
        components.removeAt(i);
        m_configuration.insert(QStringLiteral("emt3Components"), components);
        emit configurationChanged();
        appendLog(QStringLiteral("Removed EMT component %1.").arg(componentId));
        return;
      }
    }
    return;
  }
  if (kind == QStringLiteral("load")) {
    removeLoad(componentId);
  } else if (kind == QStringLiteral("line")) {
    removeLine(componentId);
  } else if (kind == QStringLiteral("transformer")) {
    removeTransformer(componentId);
  } else if (kind == QStringLiteral("bus")) {
    removeBus(componentId);
  }
}

QString GuiController::duplicateComponent(const QString &componentId, double x,
                                          double y) {
  if (componentId.isEmpty() || !std::isfinite(x) || !std::isfinite(y))
    return {};
  QVariantList components =
      m_configuration.value(QStringLiteral("emt3Components")).toList();
  for (const QVariant &value : std::as_const(components)) {
    QVariantMap component = value.toMap();
    if (component.value(QStringLiteral("id")).toString() != componentId)
      continue;
    const QString kind = component.value(QStringLiteral("kind")).toString();
    const QString id = nextId(components, kind + QLatin1Char('_'));
    component.insert(QStringLiteral("id"), id);
    component.insert(QStringLiteral("title"),
                     component.value(QStringLiteral("title"), kind).toString() +
                         QStringLiteral(" copy"));
    component.insert(QStringLiteral("x"), std::clamp(x, 0.04, 0.96));
    component.insert(QStringLiteral("y"), std::clamp(y, 0.06, 0.94));
    components.push_back(component);
    m_configuration.insert(QStringLiteral("emt3Components"), components);
    emit configurationChanged();
    appendLog(QStringLiteral("Duplicated %1 as %2.").arg(componentId, id));
    return id;
  }
  appendLog(QStringLiteral("This component cannot be duplicated in the "
                           "current model."));
  return {};
}

void GuiController::rotateComponent(const QString &componentId) {
  if (componentId.isEmpty())
    return;
  const auto nextQuarterTurn = [](int current) {
    const int normalized = ((current % 360) + 360) % 360;
    return (normalized + 90) % 360;
  };

  // Blank Canvas components store their electrical orientation directly on
  // the editable model record, so project persistence and solver translation
  // continue to see the same component state.
  QVariantList components =
      m_configuration.value(QStringLiteral("emt3Components")).toList();
  for (QVariant &value : components) {
    QVariantMap component = value.toMap();
    if (component.value(QStringLiteral("id")).toString() != componentId)
      continue;
    const int rotation =
        nextQuarterTurn(component.value(QStringLiteral("rotationDeg")).toInt());
    component.insert(QStringLiteral("rotationDeg"), rotation);
    value = component;
    m_configuration.insert(QStringLiteral("emt3Components"), components);
    emit configurationChanged();
    appendLog(QStringLiteral("Rotated %1 to %2 degrees.")
                  .arg(componentId)
                  .arg(rotation));
    return;
  }

  // Imported C++ topology is structurally read-only, but rotating its visual
  // projection does not rewrite or recompile the source program.
  if (m_templateId.startsWith(QStringLiteral("cpp-"))) {
    QVariantMap topology =
        m_configuration.value(QStringLiteral("genericTopology")).toMap();
    QVariantList genericComponents =
        topology.value(QStringLiteral("components")).toList();
    for (QVariant &value : genericComponents) {
      QVariantMap component = value.toMap();
      if (component.value(QStringLiteral("id")).toString() != componentId)
        continue;
      const int rotation = nextQuarterTurn(
          component.value(QStringLiteral("rotationDeg")).toInt());
      component.insert(QStringLiteral("rotationDeg"), rotation);
      value = component;
      topology.insert(QStringLiteral("components"), genericComponents);
      topology.insert(QStringLiteral("routes"), QVariantMap{});
      GuiLayoutConfiguration::clearCppLayoutConnectionPorts(topology);
      m_configuration.insert(QStringLiteral("genericTopology"), topology);
      m_genericTopologyLayouts.insert(
          m_templateId, QVariantMap{{QStringLiteral("Quadratic"), topology}});
      emit configurationChanged();
      appendLog(QStringLiteral("Rotated %1 to %2 degrees.")
                    .arg(componentId)
                    .arg(rotation));
      return;
    }
    return;
  }

  // Built-in and imported CIM networks keep their electrical component data
  // unchanged. Store the graphical rotation with the existing diagram layout
  // overrides so that editing orientation cannot alter simulation results.
  const bool ieee9 = m_templateId == QStringLiteral("ieee9-pf");
  const QStringList componentKeys =
      ieee9
          ? QStringList{QStringLiteral("extraLines"),
                        QStringLiteral("extraTransformers"),
                        QStringLiteral("extraLoads"),
                        QStringLiteral("baseComponents")}
          : QStringList{QStringLiteral("lines"), QStringLiteral("transformers"),
                        QStringLiteral("loads"), QStringLiteral("generators")};
  bool found = false;
  int modelRotation = 0;
  for (const QString &key : componentKeys) {
    const QVariantList entries = m_configuration.value(key).toList();
    for (const QVariant &entry : entries) {
      const QVariantMap component = entry.toMap();
      if (component.value(QStringLiteral("id")).toString() != componentId)
        continue;
      modelRotation = component.value(QStringLiteral("rotationDeg")).toInt();
      found = true;
      break;
    }
    if (found)
      break;
  }
  if (!found && componentId == QStringLiteral("source") &&
      !m_configuration.value(QStringLiteral("sourceBus")).toString().isEmpty())
    found = true;
  if (!found)
    return;

  QVariantMap positions =
      m_configuration.value(QStringLiteral("diagramPositions")).toMap();
  QVariantMap position = positions.value(componentId).toMap();
  const int current =
      position.value(QStringLiteral("rotationDeg"), modelRotation).toInt();
  const int rotation = nextQuarterTurn(current);
  position.insert(QStringLiteral("rotationDeg"), rotation);
  positions.insert(componentId, position);
  m_configuration.insert(QStringLiteral("diagramPositions"), positions);
  m_configuration.insert(QStringLiteral("diagramRoutes"), QVariantMap{});
  emit configurationChanged();
  appendLog(QStringLiteral("Rotated %1 to %2 degrees.")
                .arg(componentId)
                .arg(rotation));
}

void GuiController::setComponentPowerFlowRole(const QString &componentId,
                                              const QString &role) {
  static const QSet<QString> roles{QStringLiteral("PQ"), QStringLiteral("PV"),
                                   QStringLiteral("VD")};
  if (!roles.contains(role))
    return;
  QVariantList components =
      m_configuration.value(QStringLiteral("emt3Components")).toList();
  for (QVariant &value : components) {
    QVariantMap component = value.toMap();
    if (component.value(QStringLiteral("id")).toString() != componentId)
      continue;
    const QString kind = component.value(QStringLiteral("kind")).toString();
    if (!kind.startsWith(QStringLiteral("synchronous-generator")) &&
        kind != QStringLiteral("ssn-synchronous-generator") &&
        kind != QStringLiteral("ssn-gfm"))
      return;
    QVariantMap parameters =
        component.value(QStringLiteral("parameters")).toMap();
    if (parameters.value(QStringLiteral("powerFlowRole"), QStringLiteral("PV"))
            .toString() == role)
      return;
    parameters.insert(QStringLiteral("powerFlowRole"), role);
    component.insert(QStringLiteral("parameters"), parameters);
    value = component;
    m_configuration.insert(QStringLiteral("emt3Components"), components);
    invalidateResults();
    emit configurationChanged();
    appendLog(QStringLiteral("Assigned %1 as the %2 power-flow node.")
                  .arg(componentId, role));
    return;
  }
}
