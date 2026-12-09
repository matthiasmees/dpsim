// SPDX-License-Identifier: MPL-2.0

#include "Emt3ComponentCatalog.h"
#include "ComponentModelRegistry.h"
#include "GfmParameterScaling.h"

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
       "EMT::Ph3::SSN::CurrentSource", 1, true},
      {"controlled-voltage-source", "Controlled voltage source", "Sources",
       "EMT::Ph3::ControlledVoltageSource", 1, true},
      {"current-source", "Current source", "Sources",
       "EMT::Ph3::SSN::CurrentSource", 1, true},
      {"gfl", "GFL inverter", "Converters", "EMT::Ph3::GFL", 1, true},
      {"half-decoupling-line", "Half decoupling line", "Lines",
       "EMT::Ph3::HalfDecouplingLine", 2, true},
      {"inductor", "Inductor", "Passives", "EMT::Ph3::Inductor", 2, true},
      {"network-injection", "Network injection", "Sources",
       "EMT::Ph3::SSN::TheveninSource", 1, true},
      {"pq-load", "PQ load", "Loads", "EMT::Ph3::PQLoad", 1, true},
      {"pi-line", "PiLine", "Lines", "EMT::Ph3::PiLine", 2, true},
      {"piecewise-linear-inductor", "Piecewise linear\ninductor", "Passives",
       "EMT::Ph3::PiecewiseLinearInductor", 1, true},
      {"rx-load", "RX load", "Loads", "EMT::Ph3::RXLoad", 1, true},
      {"resistor", "Resistor", "Passives", "EMT::Ph3::Resistor", 2, true},
      {"rx-line", "RX line", "Lines", "EMT::Ph3::RxLine", 2, true},
      {"ssn-capacitor", "Shunt capacitor", "Passives",
       "EMT::Ph3::SSN::Capacitor", 1, true},
      {"ssn-rlc", "Series RLC element", "Lines",
       "EMT::Ph3::SSN::Full_Serial_RLC", 2, true},
      {"ssn-gfl", "GFL inverter", "Converters", "EMT::Ph3::SSN_GFL", 1, true},
      {"ssn-gfl-split", "Split GFL inverter", "Converters",
       "EMT::Ph3::SSN_GFL_Split", 1, true},
      {"ssn-gfm", "GFM inverter", "Converters", "EMT::Ph3::SSN_GFM", 1, true},
      {"ssn-impedance-load", "RX load", "Loads", "EMT::Ph3::SSN::ImpedanceLoad",
       1, true},
      {"ssn-induction-motor", "Induction motor", "Loads",
       "EMT::Ph3::SSN_InductionMotor", 1, true},
      {"ssn-inductor", "Shunt inductor", "Passives", "EMT::Ph3::SSN::Inductor",
       1, true},
      {"ssn-pi-line", "Pi line", "Lines", "EMT::Ph3::SSN::PiLine", 2, true},
      {"ssn-synchronous-generator", "4th-order generator", "Generators",
       "EMT::Ph3::SSN::SynchronGenerator4Order", 1, true},
      {"ssn-synchronous-generator-full-order", "Full-order generator",
       "Generators", "EMT::Ph3::SSN::SynchronGeneratorFullOrder", 1, false},
      {"ssn-transformer", "Transformer", "Transformers",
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
      {"vsi-state-space", "GFL state-space inverter", "Converters",
       "EMT::Ph3::AvVoltSourceInverterStateSpace", 1, true},
      {"vsi-average-dq", "Average-value VSI dq", "Converters",
       "EMT::Ph3::AvVoltageSourceInverterDQ", 1, true},
      {"vsi-voltage-control-vco", "VSI voltage control VCO", "Converters",
       "EMT::Ph3::VSIVoltageControlVCO", 1, true},
      {"voltage-source", "Voltage source", "Sources",
       "EMT::Ph3::SSN::TheveninSource", 1, true},
      {"voltage-source-norton", "Norton voltage source", "Sources",
       "EMT::Ph3::VoltageSourceNorton", 1, true},
  };
  QVariantList result;
  result.reserve(static_cast<qsizetype>(std::size(entries)));
  for (const Entry &entry : entries) {
    const QString kind = QString::fromLatin1(entry.id);
    const QVariantMap mapping = componentModelMapping(kind);
    const bool primaryPalette =
        mapping.value(QStringLiteral("primaryPalette")).toBool();
    const bool visiblePhysicalPaletteEntry =
        primaryPalette || kind == QStringLiteral("pq-load") ||
        kind == QStringLiteral("rx-load");
    const QString mappedEmtModel =
        mapping.value(QStringLiteral("emtSsnModel")).toString();
    const QString model =
        visiblePhysicalPaletteEntry && !mappedEmtModel.isEmpty()
            ? mappedEmtModel
            : QString::fromLatin1(entry.model);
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
        {QStringLiteral("model"), model},
        {QStringLiteral("terminalCount"), entry.terminals},
        {QStringLiteral("initiallyRunnable"), entry.startsSupported}};
    for (auto it = mapping.cbegin(); it != mapping.cend(); ++it)
      item.insert(it.key(), it.value());
    result.push_back(item);
  }
  const QStringList groupOrder{
      QStringLiteral("Network"),    QStringLiteral("Sources"),
      QStringLiteral("Generators"), QStringLiteral("Passives"),
      QStringLiteral("Loads"),      QStringLiteral("Lines"),
      QStringLiteral("Switches"),   QStringLiteral("Transformers"),
      QStringLiteral("Converters")};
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

QVariantMap emt3ComponentDefaultParameters(const QString &kind,
                                           double nominalVoltageV) {
  QVariantMap parameters;
  if (kind == QStringLiteral("network-injection") ||
      kind == QStringLiteral("voltage-source") ||
      kind == QStringLiteral("controlled-voltage-source") ||
      kind == QStringLiteral("voltage-source-norton")) {
    parameters = {{"voltageV", nominalVoltageV}};
    if (kind == QStringLiteral("voltage-source-norton"))
      parameters.insert(QStringLiteral("resistanceOhm"), 0.1);
  } else if (kind == QStringLiteral("pi-line") ||
             kind == QStringLiteral("ssn-pi-line"))
    parameters = {{"resistanceOhm", 0.01},
                  {"inductanceH", 0.1e-3},
                  {"capacitanceF", 1e-6}};
  else if (kind == QStringLiteral("half-decoupling-line"))
    parameters = {
        {"resistanceOhm", 0.5}, {"inductanceH", 0.01}, {"capacitanceF", 1e-4}};
  else if (kind == QStringLiteral("transformer") ||
           kind == QStringLiteral("ssn-transformer"))
    parameters = {{"nominalVoltagePrimaryV", nominalVoltageV},
                  {"nominalVoltageSecondaryV", nominalVoltageV},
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
    parameters = {{"ratedApparentPowerVA",
                   NetworkGeneratorDefaults::ratedApparentPowerVA},
                  {"activePowerW", NetworkGeneratorDefaults::activePowerW},
                  {"voltageV", nominalVoltageV}};
  else if (kind == QStringLiteral("synchronous-generator-transient-stability"))
    parameters = {{"ratedApparentPowerVA",
                   NetworkGeneratorDefaults::ratedApparentPowerVA},
                  {"activePowerW", NetworkGeneratorDefaults::activePowerW},
                  {"voltageV", nominalVoltageV},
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
    parameters = {
        {"ratedApparentPowerVA", GfmParameterDefaults::ratedApparentPowerVA},
        {"activePowerW", GfmParameterDefaults::activePowerW},
        {"voltageV", nominalVoltageV},
        {"virtualInertia", GfmParameterDefaults::virtualInertiaSeconds},
        {"dampingCoefficient", GfmParameterDefaults::dampingCoefficient},
        {"voltageDroopGain", GfmParameterDefaults::voltageDroopGain},
        {"reactiveIntegralGain", GfmParameterDefaults::reactiveIntegralGain},
        {"reactivePowerDroopGain",
         GfmParameterDefaults::reactivePowerDroopGain},
        {"reactiveDroopCutoffHz", GfmParameterDefaults::reactiveDroopCutoffHz},
        {"activeDampingGain", GfmParameterDefaults::activeDampingGain},
        {"powerFilterCutoffHz", gfmDefaultPowerFilterCutoffHz},
        {"gridCurrentFeedforward",
         GfmParameterDefaults::gridCurrentFeedforward},
        {"virtualResistanceOhm", GfmParameterDefaults::virtualResistanceOhm},
        {"virtualReactanceOhm", GfmParameterDefaults::virtualReactanceOhm}};
  else if (kind == QStringLiteral("synchronous-generator-dq-trapezoidal") ||
           kind == QStringLiteral("synchronous-generator-dq-ode") ||
           kind == QStringLiteral("synchronous-generator-vbr"))
    parameters = {{"ratedApparentPowerVA",
                   NetworkGeneratorDefaults::ratedApparentPowerVA},
                  {"activePowerW", NetworkGeneratorDefaults::activePowerW},
                  {"voltageV", nominalVoltageV},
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
           kind == QStringLiteral("ssn-synchronous-generator") ||
           kind == QStringLiteral("ssn-synchronous-generator-full-order"))
    parameters = {{"ratedApparentPowerVA",
                   NetworkGeneratorDefaults::ratedApparentPowerVA},
                  {"activePowerW", NetworkGeneratorDefaults::activePowerW},
                  {"voltageV", nominalVoltageV},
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
                  {"poleNumber", 2},
                  {"nominalFieldCurrentA", 1300.0},
                  {"resistancePu", 0.003},
                  {"leakageInductancePu", 0.15},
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
    parameters = {{"activePowerW", 10000.0},    {"reactivePowerVar", 5000.0},
                  {"filterInductanceH", 2e-3},  {"filterCapacitanceF", 10e-6},
                  {"filterResistanceOhm", 0.2}, {"couplingResistanceOhm", 0.2}};
  else if (kind == QStringLiteral("vsi-voltage-control-vco"))
    parameters = {
        {"ratedApparentPowerVA", 100000.0}, {"activePowerW", 10000.0},
        {"voltageV", nominalVoltageV},      {"filterInductanceH", 100e-6},
        {"filterCapacitanceF", 2.5e-3},     {"filterResistanceOhm", 2.07e-3},
        {"couplingResistanceOhm", 10e-6}};
  else if (kind == QStringLiteral("pq-load") ||
           kind == QStringLiteral("rx-load") ||
           kind == QStringLiteral("current-source") ||
           kind == QStringLiteral("controlled-current-source") ||
           kind == QStringLiteral("ssn-impedance-load") ||
           kind == QStringLiteral("vsi-average-dq"))
    parameters = {{"activePowerW", 30000.0}, {"reactivePowerVar", 15000.0}};
  return parameters;
}
