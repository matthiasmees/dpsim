// SPDX-License-Identifier: MPL-2.0

#include "DpsimNetworkSignalNaming.h"

#include <algorithm>

namespace GuiNetworkResults {
using namespace GuiNetworkCase;

QString busDisplayName(const CaseSpec &spec, const QString &id) {
  const auto bus =
      std::find_if(spec.buses.cbegin(), spec.buses.cend(),
                   [&id](const BusSpec &entry) { return entry.id == id; });
  if (bus == spec.buses.cend())
    return id;
  const QString name = bus->name.isEmpty() ? QStringLiteral("Bus") : bus->name;
  const qsizetype duplicateCount = std::count_if(
      spec.buses.cbegin(), spec.buses.cend(), [&name](const BusSpec &entry) {
        return (entry.name.isEmpty() ? QStringLiteral("Bus") : entry.name) ==
               name;
      });
  if (duplicateCount < 2)
    return name;

  const auto busIndex = std::distance(spec.buses.cbegin(), bus);
  const QString shortId =
      id.startsWith(QLatin1Char('_')) ? id.mid(1, 8) : id.left(8);
  return QStringLiteral("%1 [Bus %2 · %3]")
      .arg(name)
      .arg(busIndex + 1)
      .arg(shortId);
}

namespace {
QString transformerSignalDisplayName(const CaseSpec &spec,
                                    const TransformerSpec &transformer) {
  const QString terminals = QStringLiteral("%1–%2")
                                .arg(busDisplayName(spec, transformer.from),
                                     busDisplayName(spec, transformer.to));
  const QString name = transformer.name.trimmed();
  if (name.isEmpty() || name.compare(QStringLiteral("Transformer"),
                                      Qt::CaseInsensitive) == 0)
    return QStringLiteral("Transformer %1").arg(terminals);
  return QStringLiteral("%1 · %2").arg(name, terminals);
}
} // namespace

QString componentDisplayName(const CaseSpec &spec, const QString &id) {
  if (id == spec.sourceId)
    return spec.sourceName.isEmpty() ? QStringLiteral("Network injection")
                                     : spec.sourceName;
  for (std::size_t i = 0; i < spec.lines.size(); ++i) {
    const auto &line = spec.lines[i];
    if (line.id == id)
      return line.name.isEmpty() ? QStringLiteral("Line %1–%2")
                                       .arg(busDisplayName(spec, line.from),
                                            busDisplayName(spec, line.to))
                                 : line.name;
  }
  for (std::size_t i = 0; i < spec.transformers.size(); ++i) {
    const auto &transformer = spec.transformers[i];
    if (transformer.id == id)
      return transformer.name.isEmpty()
                 ? QStringLiteral("Transformer %1–%2")
                       .arg(busDisplayName(spec, transformer.from),
                            busDisplayName(spec, transformer.to))
                 : transformer.name;
  }
  for (std::size_t i = 0; i < spec.loads.size(); ++i) {
    const auto &load = spec.loads[i];
    if (load.id == id)
      return load.name.isEmpty() ? QStringLiteral("Load %1 at %2")
                                       .arg(i + 1)
                                       .arg(busDisplayName(spec, load.bus))
                                 : load.name;
  }
  for (std::size_t i = 0; i < spec.generators.size(); ++i) {
    const auto &generator = spec.generators[i];
    if (generator.id == id)
      return generator.name.isEmpty()
                 ? QStringLiteral("Generator %1 at %2")
                       .arg(i + 1)
                       .arg(busDisplayName(spec, generator.bus))
                 : generator.name;
  }
  for (const auto &source : spec.currentSources)
    if (source.id == id)
      return source.name.isEmpty() ? QStringLiteral("Current source at %1")
                                         .arg(busDisplayName(spec, source.bus))
                                   : source.name;
  for (const auto &sw : spec.switches)
    if (sw.id == id)
      return sw.name.isEmpty() ? QStringLiteral("Switch %1–%2")
                                     .arg(busDisplayName(spec, sw.from),
                                          busDisplayName(spec, sw.to))
                               : sw.name;
  for (const auto &resistor : spec.resistors)
    if (resistor.id == id)
      return !resistor.name.isEmpty()
                 ? resistor.name
                 : (resistor.from.isEmpty()
                        ? QStringLiteral("Resistor at %1")
                              .arg(busDisplayName(spec, resistor.to))
                        : QStringLiteral("Resistor %1–%2")
                              .arg(busDisplayName(spec, resistor.from),
                                   busDisplayName(spec, resistor.to)));
  for (const auto &passive : spec.passives)
    if (passive.id == id)
      return passive.name.isEmpty()
                 ? QStringLiteral("%1 at %2")
                       .arg(passive.kind.contains(QStringLiteral("capacitor"),
                                                  Qt::CaseInsensitive)
                                ? QStringLiteral("Capacitor")
                                : QStringLiteral("Inductor"),
                            busDisplayName(spec, passive.bus))
                 : passive.name;
  for (const auto &shunt : spec.shunts)
    if (shunt.id == id)
      return shunt.name.isEmpty() ? QStringLiteral("Shunt at %1")
                                        .arg(busDisplayName(spec, shunt.bus))
                                  : shunt.name;
  return id;
}

namespace {
QString lineTerminalDisplayName(const CaseSpec &spec, const LineSpec &line) {
  return QStringLiteral("Line %1–%2")
      .arg(busDisplayName(spec, line.from), busDisplayName(spec, line.to));
}

QString lineSignalDisplayName(const CaseSpec &spec, const LineSpec &line) {
  const QString terminal = lineTerminalDisplayName(spec, line);
  return line.name.isEmpty()
             ? terminal
             : QStringLiteral("%1 · %2").arg(line.name, terminal);
}
} // namespace

QString humanReadableSignalName(const QString &rawName, const CaseSpec &spec,
                                bool magnitude) {
  QString name = rawName;
  if (name.endsWith(QStringLiteral(".re")) ||
      name.endsWith(QStringLiteral(".im")))
    name.chop(3);
  if (name == QStringLiteral("i_") + spec.sourceId)
    return QStringLiteral("Current from %1")
        .arg(spec.sourceName.isEmpty() ? QStringLiteral("Voltage source")
                                       : spec.sourceName);
  static const QStringList phases{QStringLiteral("A"), QStringLiteral("B"),
                                  QStringLiteral("C")};
  for (int phase = 0; phase < phases.size(); ++phase) {
    const QString suffix = QStringLiteral("_%1").arg(phase);
    if (name == QStringLiteral("i_") + spec.sourceId + suffix)
      return QStringLiteral("Current from Network injection · phase %1%2")
          .arg(phases[phase],
               magnitude ? QStringLiteral(" magnitude") : QString{});
    if (name == QStringLiteral("voltage") + suffix ||
        name == QStringLiteral("voltage") + suffix + QStringLiteral("_re") ||
        name == QStringLiteral("voltage") + suffix + QStringLiteral("_im"))
      return QStringLiteral("Voltage at %1 · phase %2%3")
          .arg(busDisplayName(spec, spec.plotBus), phases[phase],
               magnitude ? QStringLiteral(" magnitude") : QString{});
    if (name == QStringLiteral("current") + suffix ||
        name == QStringLiteral("current") + suffix + QStringLiteral("_re") ||
        name == QStringLiteral("current") + suffix + QStringLiteral("_im")) {
      const auto line = std::find_if(
          spec.lines.cbegin(), spec.lines.cend(),
          [&spec](const LineSpec &entry) { return entry.id == spec.plotLine; });
      const QString branch = line == spec.lines.cend()
                                 ? QStringLiteral("selected branch")
                                 : lineTerminalDisplayName(spec, *line);
      return QStringLiteral("Current in %1 · phase %2%3")
          .arg(branch, phases[phase],
               magnitude ? QStringLiteral(" magnitude") : QString{});
    }
    for (const auto &bus : spec.buses) {
      const QString stem = QStringLiteral("v_") + bus.id + suffix;
      if (name == stem || name.startsWith(stem + QStringLiteral("_")))
        return QStringLiteral("Voltage at %1 · phase %2%3")
            .arg(busDisplayName(spec, bus.id), phases[phase],
                 magnitude ? QStringLiteral(" magnitude") : QString{});
    }
    for (const auto &load : spec.loads) {
      const QString stem = QStringLiteral("v_") + load.id + suffix;
      if (name == stem || name.startsWith(stem + QStringLiteral("_")))
        return QStringLiteral("Voltage at %1 · phase %2%3")
            .arg(componentDisplayName(spec, load.id), phases[phase],
                 magnitude ? QStringLiteral(" magnitude") : QString{});
    }
    const QString currentSuffix = suffix;
    for (const auto &line : spec.lines) {
      const QString stem = QStringLiteral("i_") + line.id + currentSuffix;
      if (name == stem || name.startsWith(stem + QStringLiteral("_")))
        return QStringLiteral("Current in %1 · phase %2%3")
            .arg(lineSignalDisplayName(spec, line), phases[phase],
                 magnitude ? QStringLiteral(" magnitude") : QString{});
    }
    for (const auto &load : spec.loads) {
      const QString stem = QStringLiteral("i_") + load.id + suffix;
      if (name == stem || name.startsWith(stem + QStringLiteral("_")))
        return QStringLiteral("Current in %1 · phase %2%3")
            .arg(componentDisplayName(spec, load.id), phases[phase],
                 magnitude ? QStringLiteral(" magnitude") : QString{});
    }
    for (const auto &transformer : spec.transformers) {
      const QString stem =
          QStringLiteral("i_") + transformer.id + currentSuffix;
      if (name == stem || name.startsWith(stem + QStringLiteral("_")))
        return QStringLiteral("Current in %1 · phase %2%3")
            .arg(componentDisplayName(spec, transformer.id), phases[phase],
                 magnitude ? QStringLiteral(" magnitude") : QString{});
    }
    for (const auto &passive : spec.passives) {
      const QString stem = QStringLiteral("i_") + passive.id + suffix;
      if (name == stem || name.startsWith(stem + QStringLiteral("_")))
        return QStringLiteral("Current through %1 · phase %2%3")
            .arg(componentDisplayName(spec, passive.id), phases[phase],
                 magnitude ? QStringLiteral(" magnitude") : QString{});
    }
    for (const auto &resistor : spec.resistors) {
      const QString stem = QStringLiteral("i_") + resistor.id + suffix;
      if (name == stem || name.startsWith(stem + QStringLiteral("_")))
        return QStringLiteral("Current through %1 · phase %2%3")
            .arg(componentDisplayName(spec, resistor.id), phases[phase],
                 magnitude ? QStringLiteral(" magnitude") : QString{});
    }
    for (const auto &sw : spec.switches) {
      const QString stem = QStringLiteral("i_") + sw.id + suffix;
      if (name == stem || name.startsWith(stem + QStringLiteral("_")))
        return QStringLiteral("Current through %1 · phase %2%3")
            .arg(componentDisplayName(spec, sw.id), phases[phase],
                 magnitude ? QStringLiteral(" magnitude") : QString{});
    }
    for (const auto &shunt : spec.shunts) {
      const QString stem = QStringLiteral("i_") + shunt.id;
      if (name.startsWith(stem) && name.endsWith(suffix))
        return QStringLiteral("Current through %1 · phase %2%3")
            .arg(componentDisplayName(spec, shunt.id), phases[phase],
                 magnitude ? QStringLiteral(" magnitude") : QString{});
    }
    for (const auto &bus : spec.buses) {
      const QString stem = QStringLiteral("i_") + bus.id + currentSuffix;
      if (name == stem || name.startsWith(stem + QStringLiteral("_")))
        return QStringLiteral("Current at %1 · phase %2%3")
            .arg(busDisplayName(spec, bus.id), phases[phase],
                 magnitude ? QStringLiteral(" magnitude") : QString{});
    }
  }
  for (std::size_t i = 0; i < spec.loads.size(); ++i) {
    const auto &load = spec.loads[i];
    const QString suffix = QString::number(i + 1);
    const QString displayName = componentDisplayName(spec, load.id);
    if (name == QStringLiteral("active_power_load") + suffix)
      return QStringLiteral("Measured active power · %1").arg(displayName);
    if (name == QStringLiteral("p_load") + suffix)
      return spec.loads[i].modelKind == QStringLiteral("ssn-induction-motor")
                 ? QStringLiteral("Measured active power · %1").arg(displayName)
                 : QStringLiteral("Active power · %1 · setpoint")
                       .arg(displayName);
    if (name == QStringLiteral("q_load") + suffix)
      return spec.loads[i].modelKind == QStringLiteral("ssn-induction-motor")
                 ? QStringLiteral("Measured reactive power · %1")
                       .arg(displayName)
                 : QStringLiteral("Reactive power · %1 · setpoint")
                       .arg(displayName);
  }
  for (const auto &bus : spec.buses)
    if (name == QStringLiteral("v_") + bus.id)
      return QStringLiteral("Voltage at %1").arg(busDisplayName(spec, bus.id));
  for (const auto &load : spec.loads) {
    if (name == QStringLiteral("v_") + load.id ||
        name.startsWith(QStringLiteral("v_") + load.id + QLatin1Char('_')))
      return QStringLiteral("Voltage at %1 · %2")
          .arg(componentDisplayName(spec, load.id),
               busDisplayName(spec, load.bus));
  }
  for (const auto &load : spec.loads)
    if (name == QStringLiteral("i_") + load.id ||
        name.startsWith(QStringLiteral("i_") + load.id + QLatin1Char('_')))
      return QStringLiteral("Current in %1")
          .arg(componentDisplayName(spec, load.id));
  for (const auto &line : spec.lines)
    if (name == QStringLiteral("i_") + line.id ||
        name.startsWith(QStringLiteral("i_") + line.id + QLatin1Char('_')))
      return QStringLiteral("Current in %1")
          .arg(lineSignalDisplayName(spec, line));
  for (const auto &transformer : spec.transformers)
    if (name ==
        QStringLiteral("i_") + transformer.id + QStringLiteral("_secondary"))
      return QStringLiteral("Current at secondary of %1")
          .arg(transformerSignalDisplayName(spec, transformer));
  for (const auto &transformer : spec.transformers)
    if (name == QStringLiteral("i_") + transformer.id ||
        name.startsWith(QStringLiteral("i_") + transformer.id +
                        QLatin1Char('_')))
      return QStringLiteral("Current in %1")
          .arg(transformerSignalDisplayName(spec, transformer));
  for (const auto &passive : spec.passives)
    if (name == QStringLiteral("i_") + passive.id ||
        name.startsWith(QStringLiteral("i_") + passive.id + QLatin1Char('_')))
      return QStringLiteral("Current through %1")
          .arg(componentDisplayName(spec, passive.id));
  for (const auto &resistor : spec.resistors)
    if (name == QStringLiteral("i_") + resistor.id ||
        name.startsWith(QStringLiteral("i_") + resistor.id + QLatin1Char('_')))
      return QStringLiteral("Current through %1")
          .arg(componentDisplayName(spec, resistor.id));
  for (const auto &sw : spec.switches)
    if (name == QStringLiteral("i_") + sw.id ||
        name.startsWith(QStringLiteral("i_") + sw.id + QLatin1Char('_')))
      return QStringLiteral("Current through %1")
          .arg(componentDisplayName(spec, sw.id));
  for (const auto &shunt : spec.shunts)
    if (name.startsWith(QStringLiteral("i_") + shunt.id))
      return QStringLiteral("Current through %1")
          .arg(componentDisplayName(spec, shunt.id));
  for (const auto &source : spec.currentSources)
    if (name == QStringLiteral("i_") + source.id ||
        name.startsWith(QStringLiteral("i_") + source.id + QLatin1Char('_')))
      return QStringLiteral("Current from %1")
          .arg(componentDisplayName(spec, source.id));
  for (const auto &load : spec.loads) {
    if (name == QStringLiteral("mechanical_speed_") + load.id)
      return QStringLiteral("Mechanical speed · %1")
          .arg(componentDisplayName(spec, load.id));
    if (name == QStringLiteral("slip_") + load.id)
      return QStringLiteral("Slip · %1")
          .arg(componentDisplayName(spec, load.id));
  }
  for (const auto &generator : spec.generators) {
    const QString displayName = componentDisplayName(spec, generator.id);
    for (int phase = 0; phase < phases.size(); ++phase) {
      const QString stem = QStringLiteral("i_") + generator.id +
                           QStringLiteral("_%1").arg(phase);
      if (name == stem || name.startsWith(stem + QLatin1Char('_')))
        return QStringLiteral("Current from %1 · phase %2%3")
            .arg(displayName, phases[phase],
                 magnitude ? QStringLiteral(" magnitude") : QString{});
    }
    const QString currentStem = QStringLiteral("i_") + generator.id;
    if (name == currentStem || name.startsWith(currentStem + QLatin1Char('_')))
      return QStringLiteral("Current from %1").arg(displayName);
    if (name ==
        QStringLiteral("p_") + generator.id + QStringLiteral("_setpoint"))
      return QStringLiteral("Active power · %1 · setpoint").arg(displayName);
    if (name ==
        QStringLiteral("q_") + generator.id + QStringLiteral("_setpoint"))
      return QStringLiteral("Reactive power · %1 · setpoint").arg(displayName);
    if (name == QStringLiteral("p_") + generator.id + QStringLiteral("_inst") ||
        name == QStringLiteral("p_") + generator.id)
      return QStringLiteral("Measured active power · %1").arg(displayName);
    if (name == QStringLiteral("q_") + generator.id + QStringLiteral("_inst") ||
        name == QStringLiteral("q_") + generator.id)
      return QStringLiteral("Measured reactive power · %1").arg(displayName);
    if (name == QStringLiteral("frequency_") + generator.id)
      return QStringLiteral("Frequency · %1").arg(displayName);
    if (name == QStringLiteral("rotor_speed_pu_") + generator.id)
      return QStringLiteral("Rotor speed · %1").arg(displayName);
    if (name == QStringLiteral("omega_") + generator.id)
      return QStringLiteral("PLL angular speed · %1").arg(displayName);
  }
  for (const auto &bus : spec.buses)
    if (name == QStringLiteral("v_") + bus.id)
      return QStringLiteral("Voltage at %1").arg(busDisplayName(spec, bus.id));
  return rawName;
}

SignalNameIndex::SignalNameIndex(const CaseSpec &spec)
    : m_sourceId(spec.sourceId), m_sourceName(spec.sourceName) {
  QHash<QString, QString> buses;
  for (const auto &bus : spec.buses) {
    buses.insert(bus.id, busDisplayName(spec, bus.id));
  }
  const auto busName = [&buses](const QString &id) {
    return buses.value(id, id);
  };
  const auto addComponent = [this](const QString &id, const QString &display) {
    if (!id.isEmpty() && !m_componentNames.contains(id))
      m_componentNames.insert(id, display.isEmpty() ? id : display);
  };
  const auto componentName = [this](const QString &id) {
    return m_componentNames.value(id, id);
  };
  const auto addSignal = [this](const QString &raw, const QString &display) {
    if (!raw.isEmpty() && !m_signalNames.contains(raw))
      m_signalNames.insert(raw, display);
  };
  static const QStringList phases{QStringLiteral("A"), QStringLiteral("B"),
                                  QStringLiteral("C")};
  const auto addPhases = [&addSignal](const QString &stem,
                                      const QString &label) {
    for (int phase = 0; phase < phases.size(); ++phase)
      addSignal(stem + QStringLiteral("_%1").arg(phase),
                label.arg(phases[phase]));
  };

  addComponent(spec.sourceId, spec.sourceName.isEmpty()
                                  ? QStringLiteral("Network injection")
                                  : spec.sourceName);
  for (const auto &bus : spec.buses) {
    const QString display = busName(bus.id);
    addSignal(QStringLiteral("v_") + bus.id,
              QStringLiteral("Voltage at %1").arg(display));
    addPhases(QStringLiteral("v_") + bus.id,
              QStringLiteral("Voltage at %1 · phase %2").arg(display));
    addSignal(QStringLiteral("i_") + bus.id,
              QStringLiteral("Current at %1").arg(display));
    addPhases(QStringLiteral("i_") + bus.id,
              QStringLiteral("Current at %1 · phase %2").arg(display));
  }
  for (const auto &bus : spec.dcBuses) {
    const QString display =
        bus.name.isEmpty() ? QStringLiteral("DC bus") : bus.name;
    addSignal(QStringLiteral("v_dc_") + bus.id,
              QStringLiteral("DC voltage at %1").arg(display));
    const QString groundId = QStringLiteral("dc-ground-") + bus.id;
    const QString groundName =
        QStringLiteral("DC ground reference at %1").arg(display);
    addComponent(groundId, groundName);
    addSignal(QStringLiteral("i_") + groundId,
              QStringLiteral("Current through %1").arg(groundName));
  }
  addSignal(QStringLiteral("voltage"),
            QStringLiteral("Voltage at %1").arg(busName(spec.plotBus)));
  addSignal(QStringLiteral("current"),
            QStringLiteral("Current in selected branch"));
  addPhases(
      QStringLiteral("voltage"),
      QStringLiteral("Voltage at %1 · phase %2").arg(busName(spec.plotBus)));
  QString plotLineName = QStringLiteral("selected branch");
  for (const auto &line : spec.lines)
    if (line.id == spec.plotLine) {
      plotLineName = lineSignalDisplayName(spec, line);
      break;
    }
  addPhases(QStringLiteral("current"),
            QStringLiteral("Current in %1 · phase %2").arg(plotLineName));

  for (std::size_t i = 0; i < spec.lines.size(); ++i) {
    const auto &line = spec.lines[i];
    const QString terminal = lineSignalDisplayName(spec, line);
    addComponent(line.id, line.name.isEmpty() ? terminal : line.name);
    addSignal(QStringLiteral("i_") + line.id,
              QStringLiteral("Current in %1").arg(terminal));
    addPhases(QStringLiteral("i_") + line.id,
              QStringLiteral("Current in %1 · phase %2").arg(terminal));
  }
  for (const auto &line : spec.dcLines) {
    QString display = line.name;
    if (display.isEmpty())
      display = QStringLiteral("DC line %1–%2")
                    .arg(busName(line.from), busName(line.to));
    addComponent(line.id, display);
    addSignal(QStringLiteral("i_") + line.id,
              QStringLiteral("Current in %1").arg(display));
  }
  for (const auto &converter : spec.hvdcConverters) {
    const QString display = converter.name.isEmpty()
                                ? QStringLiteral("HVDC converter")
                                : converter.name;
    addComponent(converter.id, display);
    addSignal(QStringLiteral("dc_voltage_") + converter.id,
              QStringLiteral("DC voltage · %1").arg(display));
    addSignal(QStringLiteral("dc_current_") + converter.id,
              QStringLiteral("DC current · %1").arg(display));
    addSignal(QStringLiteral("i_") + converter.id +
                  QStringLiteral("_dc_link_capacitor"),
              QStringLiteral("DC link capacitor current · %1").arg(display));
  }
  for (std::size_t i = 0; i < spec.transformers.size(); ++i) {
    const auto &item = spec.transformers[i];
    const QString terminal = transformerSignalDisplayName(spec, item);
    addComponent(item.id, terminal);
    addSignal(QStringLiteral("i_") + item.id,
              QStringLiteral("Current in %1").arg(componentName(item.id)));
    addSignal(QStringLiteral("i_") + item.id + QStringLiteral("_secondary"),
              QStringLiteral("Current at secondary of %1")
                  .arg(componentName(item.id)));
    addPhases(
        QStringLiteral("i_") + item.id,
        QStringLiteral("Current in %1 · phase %2").arg(componentName(item.id)));
  }
  for (std::size_t i = 0; i < spec.loads.size(); ++i) {
    const auto &item = spec.loads[i];
    const QString fallback =
        QStringLiteral("Load %1 at %2").arg(i + 1).arg(busName(item.bus));
    addComponent(item.id, item.name.isEmpty() ? fallback : item.name);
    const QString display = componentName(item.id);
    addSignal(
        QStringLiteral("v_") + item.id,
        QStringLiteral("Voltage at %1 · %2").arg(display, busName(item.bus)));
    addPhases(QStringLiteral("v_") + item.id,
              QStringLiteral("Voltage at %1 · %2 · phase %3")
                  .arg(display, busName(item.bus)));
    addSignal(QStringLiteral("i_") + item.id,
              QStringLiteral("Current in %1").arg(display));
    addPhases(QStringLiteral("i_") + item.id,
              QStringLiteral("Current in %1 · phase %2").arg(display));
    addSignal(QStringLiteral("active_power_load%1").arg(i + 1),
              QStringLiteral("Measured active power · %1").arg(display));
    if (item.modelKind == QStringLiteral("ssn-induction-motor")) {
      addSignal(QStringLiteral("p_load%1").arg(i + 1),
                QStringLiteral("Measured active power · %1").arg(display));
      addSignal(QStringLiteral("q_load%1").arg(i + 1),
                QStringLiteral("Measured reactive power · %1").arg(display));
    } else {
      addSignal(QStringLiteral("p_load%1").arg(i + 1),
                QStringLiteral("Active power · %1 · setpoint").arg(display));
      addSignal(QStringLiteral("q_load%1").arg(i + 1),
                QStringLiteral("Reactive power · %1 · setpoint").arg(display));
    }
    addSignal(QStringLiteral("mechanical_speed_") + item.id,
              QStringLiteral("Mechanical speed · %1").arg(display));
    addSignal(QStringLiteral("slip_") + item.id,
              QStringLiteral("Slip · %1").arg(display));
  }
  for (std::size_t i = 0; i < spec.generators.size(); ++i) {
    const auto &item = spec.generators[i];
    const QString fallback =
        QStringLiteral("Generator %1 at %2").arg(i + 1).arg(busName(item.bus));
    addComponent(item.id, item.name.isEmpty() ? fallback : item.name);
    const QString display = componentName(item.id);
    addSignal(QStringLiteral("i_") + item.id,
              QStringLiteral("Current from %1").arg(display));
    addPhases(QStringLiteral("i_") + item.id,
              QStringLiteral("Current from %1 · phase %2").arg(display));
    addSignal(QStringLiteral("p_") + item.id,
              QStringLiteral("Active power · %1").arg(display));
    addSignal(QStringLiteral("p_") + item.id + QStringLiteral("_inst"),
              QStringLiteral("Active power · %1").arg(display));
    addSignal(QStringLiteral("q_") + item.id,
              QStringLiteral("Reactive power · %1").arg(display));
    addSignal(QStringLiteral("q_") + item.id + QStringLiteral("_inst"),
              QStringLiteral("Reactive power · %1").arg(display));
    addSignal(QStringLiteral("p_") + item.id + QStringLiteral("_setpoint"),
              QStringLiteral("Active power · %1 · setpoint").arg(display));
    addSignal(QStringLiteral("q_") + item.id + QStringLiteral("_setpoint"),
              QStringLiteral("Reactive power · %1 · setpoint").arg(display));
    addSignal(QStringLiteral("frequency_") + item.id,
              QStringLiteral("Frequency · %1").arg(display));
    addSignal(QStringLiteral("rotor_speed_pu_") + item.id,
              QStringLiteral("Rotor speed · %1").arg(display));
    addSignal(QStringLiteral("omega_") + item.id,
              QStringLiteral("PLL angular speed · %1").arg(display));
  }
  for (const auto &item : spec.currentSources) {
    addComponent(
        item.id,
        item.name.isEmpty()
            ? QStringLiteral("Current source at %1").arg(busName(item.bus))
            : item.name);
    addSignal(QStringLiteral("i_") + item.id,
              QStringLiteral("Current from %1").arg(componentName(item.id)));
    addPhases(QStringLiteral("i_") + item.id,
              QStringLiteral("Current from %1 · phase %2")
                  .arg(componentName(item.id)));
  }
  for (const auto &item : spec.switches) {
    const QString fallback = QStringLiteral("Switch %1–%2")
                                 .arg(busName(item.from), busName(item.to));
    addComponent(item.id, item.name.isEmpty() ? fallback : item.name);
    addSignal(QStringLiteral("i_") + item.id,
              QStringLiteral("Current through %1").arg(componentName(item.id)));
    addPhases(QStringLiteral("i_") + item.id,
              QStringLiteral("Current through %1 · phase %2")
                  .arg(componentName(item.id)));
  }
  for (const auto &item : spec.resistors) {
    const QString fallback =
        item.from.isEmpty()
            ? QStringLiteral("Resistor at %1").arg(busName(item.to))
            : QStringLiteral("Resistor %1–%2")
                  .arg(busName(item.from), busName(item.to));
    addComponent(item.id, item.name.isEmpty() ? fallback : item.name);
    addSignal(QStringLiteral("i_") + item.id,
              QStringLiteral("Current through %1").arg(componentName(item.id)));
    addPhases(QStringLiteral("i_") + item.id,
              QStringLiteral("Current through %1 · phase %2")
                  .arg(componentName(item.id)));
  }
  for (const auto &item : spec.passives) {
    const QString fallback =
        QStringLiteral("%1 at %2")
            .arg(item.kind.contains(QStringLiteral("capacitor"),
                                    Qt::CaseInsensitive)
                     ? QStringLiteral("Capacitor")
                     : QStringLiteral("Inductor"),
                 busName(item.bus));
    addComponent(item.id, item.name.isEmpty() ? fallback : item.name);
    addSignal(QStringLiteral("i_") + item.id,
              QStringLiteral("Current through %1").arg(componentName(item.id)));
    addPhases(QStringLiteral("i_") + item.id,
              QStringLiteral("Current through %1 · phase %2")
                  .arg(componentName(item.id)));
  }
  for (const auto &item : spec.shunts) {
    const QString displayName =
        item.name.isEmpty()
            ? QStringLiteral("Shunt at %1").arg(busName(item.bus))
            : item.name;
    addComponent(item.id, displayName);
    addSignal(QStringLiteral("i_") + item.id,
              QStringLiteral("Current through %1").arg(displayName));
    addPhases(QStringLiteral("i_") + item.id,
              QStringLiteral("Current through %1 · phase %2").arg(displayName));
    for (const auto &part : {QStringLiteral("G"), QStringLiteral("B")}) {
      const QString partId = item.id + QLatin1Char('_') + part;
      const QString partName =
          displayName + (part == QStringLiteral("G")
                             ? QStringLiteral(" · conductance")
                             : QStringLiteral(" · susceptance"));
      addComponent(partId, partName);
      addSignal(QStringLiteral("i_") + partId,
                QStringLiteral("Current through %1").arg(partName));
      addPhases(QStringLiteral("i_") + partId,
                QStringLiteral("Current through %1 · phase %2").arg(partName));
    }
  }
}

QString SignalNameIndex::componentDisplayName(const QString &id) const {
  if (id == m_sourceId)
    return m_sourceName.isEmpty() ? QStringLiteral("Network injection")
                                  : m_sourceName;
  return m_componentNames.value(id, id);
}

QString SignalNameIndex::humanReadableSignalName(const QString &rawName,
                                                 bool magnitude) const {
  QString name = rawName;
  if (name.endsWith(QStringLiteral(".re")) ||
      name.endsWith(QStringLiteral(".im")))
    name.chop(3);
  static const QStringList phases{QStringLiteral("A"), QStringLiteral("B"),
                                  QStringLiteral("C")};
  if (name == QStringLiteral("i_Slack"))
    return QStringLiteral("Current from slack source");
  if (name.startsWith(QStringLiteral("i_Slack_"))) {
    bool phaseOk = false;
    const int phase =
        name.mid(QStringLiteral("i_Slack_").size()).toInt(&phaseOk);
    if (phaseOk && phase >= 0 && phase < phases.size())
      return QStringLiteral("Current from slack source · phase %1%2")
          .arg(phases.at(phase),
               magnitude ? QStringLiteral(" magnitude") : QString{});
  }
  // Prefer the component-specific entry recorded by the signal catalog.
  // The generic phase fallback below cannot distinguish passive current
  // labels ("Current through …") from load current labels ("Current in …").
  const auto found = m_signalNames.constFind(name);
  if (found != m_signalNames.cend())
    return found.value() + (magnitude && name.contains(QStringLiteral("phase "))
                                ? QStringLiteral(" magnitude")
                                : QString{});
  if (name.startsWith(QStringLiteral("i_"))) {
    const qsizetype phaseSeparator = name.lastIndexOf(QLatin1Char('_'));
    bool phaseOk = false;
    const int phase = name.mid(phaseSeparator + 1).toInt(&phaseOk);
    if (phaseSeparator > 2 && phaseOk && phase >= 0 && phase < 3) {
      const QString componentId = name.mid(2, phaseSeparator - 2);
      QString display = m_componentNames.value(componentId);
      if (display.isEmpty()) {
        display = componentId;
        display.replace(QLatin1Char('_'), QLatin1Char(' '));
        if (!display.isEmpty())
          display[0] = display.at(0).toUpper();
      }
      return QStringLiteral("Current in %1 · phase %2%3")
          .arg(display, phases.at(phase),
               magnitude ? QStringLiteral(" magnitude") : QString{});
    }
  }
  if (name.startsWith(QStringLiteral("controller_"))) {
    const QString componentAndState =
        name.mid(QStringLiteral("controller_").size());
    QString matchedId;
    for (auto component = m_componentNames.cbegin();
         component != m_componentNames.cend(); ++component) {
      const QString prefix = component.key() + QLatin1Char('_');
      if (componentAndState.startsWith(prefix) &&
          component.key().size() > matchedId.size())
        matchedId = component.key();
    }
    if (!matchedId.isEmpty()) {
      QString state = componentAndState.mid(matchedId.size() + 1);
      state.replace(QLatin1Char('_'), QLatin1Char(' '));
      if (!state.isEmpty())
        state[0] = state.at(0).toUpper();
      return QStringLiteral("Controller · %1 · %2")
          .arg(m_componentNames.value(matchedId), state);
    }
  }
  // The legacy formatter ends by returning rawName for unrecognized
  // controller/state columns, but scans every component before reaching that
  // result. Large CIM cases have many such columns; keep the indexed reader
  // linear in the CSV width and retain the same visible fallback text.
  return rawName;
}

} // namespace GuiNetworkResults
