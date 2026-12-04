// SPDX-License-Identifier: MPL-2.0

#include "Emt3ComponentCatalog.h"
#include "ComponentModelRegistry.h"

#include <QHash>
#include <QVariantMap>
#include <dpsim-models/Config.h>

#include <iterator>

static QVariantList buildEmt3ComponentCatalog() {
#ifdef WITH_SUNDIALS
  constexpr bool dqOdeRunnable = true;
#else
  constexpr bool dqOdeRunnable = false;
#endif
  struct Entry {
    const char *id;
    const char *title;
    const char *group;
    const char *model;
    int terminals;
    bool startsSupported;
  };

  // This catalog mirrors the concrete three-phase EMT models in
  // dpsim-models/include/dpsim-models/EMT. Abstract SSN port/base classes are
  // intentionally omitted: they are implementation interfaces, not blocks.
  static const Entry entries[] = {
      {"capacitor", "Capacitor", "Passives", "EMT::Ph3::Capacitor", 2, true},
      {"controlled-current-source", "Controlled current source", "Sources",
       "EMT::Ph3::ControlledCurrentSource", 1, true},
      {"controlled-voltage-source", "Controlled voltage source", "Sources",
       "EMT::Ph3::ControlledVoltageSource", 1, true},
      {"current-source", "Current source", "Sources", "EMT::Ph3::CurrentSource",
       1, true},
      {"gfl", "Grid-following inverter", "Converters", "EMT::Ph3::GFL", 1,
       true},
      {"half-decoupling-line", "Half decoupling line", "Lines",
       "EMT::Ph3::HalfDecouplingLine", 2, true},
      {"inductor", "Inductor", "Passives", "EMT::Ph3::Inductor", 2, true},
      {"network-injection", "Network injection", "Sources",
       "EMT::Ph3::NetworkInjection", 1, true},
      {"pq-load", "PQ load", "Loads", "EMT::Ph3::PQLoad", 1, true},
      {"pi-line", "PiLine", "Lines", "EMT::Ph3::PiLine", 2, true},
      {"piecewise-linear-inductor", "Piecewise linear inductor", "Passives",
       "EMT::Ph3::PiecewiseLinearInductor", 1, true},
      {"rx-load", "RX load", "Loads", "EMT::Ph3::RXLoad", 1, true},
      {"resistor", "Resistor", "Passives", "EMT::Ph3::Resistor", 2, true},
      {"rx-line", "RX line", "Lines", "EMT::Ph3::RxLine", 2, true},
      {"ssn-capacitor", "SSN capacitor", "SSN", "EMT::Ph3::SSN::Capacitor", 1,
       true},
      {"ssn-rlc", "SSN series RLC", "SSN", "EMT::Ph3::SSN::Full_Serial_RLC", 2,
       true},
      {"ssn-gfl", "SSN grid-following inverter", "SSN", "EMT::Ph3::SSN_GFL", 1,
       true},
      {"ssn-gfl-split", "SSN split grid-following inverter", "SSN",
       "EMT::Ph3::SSN_GFL_Split", 1, true},
      {"ssn-gfm", "SSN grid-forming inverter", "SSN", "EMT::Ph3::SSN_GFM", 1,
       true},
      {"ssn-impedance-load", "SSN impedance load", "SSN",
       "EMT::Ph3::SSN::ImpedanceLoad", 1, true},
      {"ssn-induction-motor", "SSN induction motor", "SSN",
       "EMT::Ph3::SSN_InductionMotor", 1, true},
      {"ssn-inductor", "SSN inductor", "SSN", "EMT::Ph3::SSN::Inductor", 1,
       true},
      {"ssn-pi-line", "SSN PiLine", "SSN", "EMT::Ph3::SSN::PiLine", 2, true},
      {"ssn-synchronous-generator", "SSN synchronous generator", "SSN",
       "EMT::Ph3::SSN::SynchronGenerator4Order", 1, true},
      {"ssn-transformer", "SSN transformer", "SSN",
       "EMT::Ph3::SSN::Transformer", 2, true},
      {"series-resistor", "Series resistor", "Passives",
       "EMT::Ph3::SeriesResistor", 2, true},
      {"series-switch", "Series switch", "Switches", "EMT::Ph3::SeriesSwitch",
       2, true},
      {"shunt", "Shunt", "Passives", "EMT::Ph3::Shunt", 1, true},
      {"switch", "Three-phase switch", "Switches", "EMT::Ph3::Switch", 2, true},
      {"synchronous-generator-3vbr", "Synchronous generator 3rd-order VBR",
       "Generators", "EMT::Ph3::SynchronGenerator3OrderVBR", 1, true},
      {"synchronous-generator-4pcm", "Synchronous generator 4th-order PCM",
       "Generators", "EMT::Ph3::SynchronGenerator4OrderPCM", 1, true},
      {"synchronous-generator-4vbr", "Synchronous generator 4th-order VBR",
       "Generators", "EMT::Ph3::SynchronGenerator4OrderVBR", 1, true},
      {"synchronous-generator-5vbr", "Synchronous generator 5th-order VBR",
       "Generators", "EMT::Ph3::SynchronGenerator5OrderVBR", 1, true},
      {"synchronous-generator-6avbr", "Synchronous generator 6a-order VBR",
       "Generators", "EMT::Ph3::SynchronGenerator6aOrderVBR", 1, true},
      {"synchronous-generator-6bvbr", "Synchronous generator 6b-order VBR",
       "Generators", "EMT::Ph3::SynchronGenerator6bOrderVBR", 1, true},
      {"synchronous-generator-dq", "Synchronous generator dq", "Generators",
       "EMT::Ph3::SynchronGeneratorDQ", 1, false},
      {"synchronous-generator-dq-ode", "Synchronous generator dq ODE",
       "Generators", "EMT::Ph3::SynchronGeneratorDQODE", 1, dqOdeRunnable},
      {"synchronous-generator-dq-trapezoidal",
       "Synchronous generator dq trapezoidal", "Generators",
       "EMT::Ph3::SynchronGeneratorDQTrapez", 1, true},
      {"synchronous-generator-ideal", "Ideal synchronous generator",
       "Generators", "EMT::Ph3::SynchronGeneratorIdeal", 1, true},
      {"synchronous-generator-transient-stability",
       "Transient-stability generator", "Generators",
       "EMT::Ph3::SynchronGeneratorTrStab", 1, true},
      {"synchronous-generator-vbr", "Synchronous generator VBR", "Generators",
       "EMT::Ph3::SynchronGeneratorVBR", 1, true},
      {"transformer", "Transformer", "Transformers", "EMT::Ph3::Transformer", 2,
       true},
      {"vsi-state-space", "VSI state-space model", "Converters",
       "EMT::Ph3::AvVoltSourceInverterStateSpace", 1, true},
      {"vsi-average-dq", "Average-value VSI dq", "Converters",
       "EMT::Ph3::AvVoltageSourceInverterDQ", 1, true},
      {"vsi-voltage-control-vco", "VSI voltage control VCO", "Converters",
       "EMT::Ph3::VSIVoltageControlVCO", 1, true},
      {"voltage-source", "Voltage source", "Sources", "EMT::Ph3::VoltageSource",
       1, true},
      {"voltage-source-norton", "Norton voltage source", "Sources",
       "EMT::Ph3::VoltageSourceNorton", 1, true},
  };
  QVariantList result;
  result.reserve(static_cast<qsizetype>(std::size(entries)));
  for (const Entry &entry : entries) {
    const QString kind = QString::fromLatin1(entry.id);
    const QVariantMap mapping = componentModelMapping(kind);
    const bool primaryPalette = mapping.value(QStringLiteral("primaryPalette"))
                                    .toBool();
    QString group = QString::fromLatin1(entry.group);
    const QString mappedGroup =
        mapping.value(QStringLiteral("paletteGroup")).toString();
    if (!mappedGroup.isEmpty())
      group = mappedGroup;
    QVariantMap item{
        {QStringLiteral("kind"), kind},
        {QStringLiteral("title"), QString::fromLatin1(entry.title)},
        {QStringLiteral("group"), group},
        {QStringLiteral("primaryPalette"), primaryPalette},
        {QStringLiteral("model"), QString::fromLatin1(entry.model)},
        {QStringLiteral("terminalCount"), entry.terminals},
        {QStringLiteral("initiallyRunnable"), entry.startsSupported}};
    for (auto it = mapping.cbegin(); it != mapping.cend(); ++it)
      item.insert(it.key(), it.value());
    result.push_back(item);
  }
  const QStringList groupOrder{
      QStringLiteral("Sources"),      QStringLiteral("Generators"),
      QStringLiteral("Passives"),     QStringLiteral("Loads"),
      QStringLiteral("Lines"),        QStringLiteral("Switches"),
      QStringLiteral("Transformers"), QStringLiteral("Converters"),
      QStringLiteral("SSN")};
  std::stable_sort(
      result.begin(), result.end(),
      [&groupOrder](const QVariant &a, const QVariant &b) {
        const QVariantMap left = a.toMap();
        const QVariantMap right = b.toMap();
        const int leftGroup =
            groupOrder.indexOf(left.value(QStringLiteral("group")).toString());
        const int rightGroup =
            groupOrder.indexOf(right.value(QStringLiteral("group")).toString());
        if (leftGroup != rightGroup)
          return leftGroup < rightGroup;
        return left.value(QStringLiteral("title"))
                   .toString()
                   .compare(right.value(QStringLiteral("title")).toString(),
                            Qt::CaseInsensitive) < 0;
      });
  return result;
}

QVariantList emt3ComponentCatalog() {
  static const QVariantList catalog = buildEmt3ComponentCatalog();
  return catalog;
}

QVariantMap emt3ComponentDescriptor(const QString &kind) {
  static const QHash<QString, QVariantMap> descriptors = [] {
    QHash<QString, QVariantMap> result;
    for (const QVariant &entry : emt3ComponentCatalog()) {
      const QVariantMap descriptor = entry.toMap();
      result.insert(descriptor.value(QStringLiteral("kind")).toString(),
                    descriptor);
    }
    return result;
  }();
  return descriptors.value(kind);
}
