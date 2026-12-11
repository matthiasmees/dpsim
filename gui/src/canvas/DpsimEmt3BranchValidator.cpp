// SPDX-License-Identifier: MPL-2.0

#include "DpsimEmt3BranchValidator.h"

#include <algorithm>
#include <cmath>

namespace {
bool isBranchKind(const QString &kind) {
  return kind == QStringLiteral("pi-line") ||
         kind == QStringLiteral("ssn-pi-line") ||
         kind == QStringLiteral("ssn-rlc") ||
         kind == QStringLiteral("ssn-transformer") ||
         kind == QStringLiteral("half-decoupling-line") ||
         kind == QStringLiteral("transformer") ||
         kind == QStringLiteral("rx-line") ||
         kind == QStringLiteral("resistor") ||
         kind == QStringLiteral("series-resistor") ||
         kind == QStringLiteral("inductor") ||
         kind == QStringLiteral("capacitor") ||
         kind == QStringLiteral("series-switch") ||
         kind == QStringLiteral("switch");
}
} // namespace

bool DpsimEmt3BranchValidator::validate(
    const DpsimEmt3CaseModel::Component &component,
    const std::map<QString, std::size_t> &busIndex, double frequency,
    double timeStep, double nominalVoltage, QStringList &errors,
    QStringList &warnings, std::vector<DpsimEmt3CaseModel::Component> &lines,
    std::vector<std::vector<std::size_t>> &graph) {
  if (!isBranchKind(component.kind))
    return false;
  const QString fromBus = component.connections.value(0);
  const QString toBus = component.connections.value(1);
  const bool fromConnected = busIndex.count(fromBus) != 0;
  const bool toConnected = busIndex.count(toBus) != 0;
  if (component.connections.size() != 2 || (!fromConnected && !toConnected) ||
      (fromConnected && toConnected && fromBus == toBus)) {
    errors << QStringLiteral(
        "Connect at least one end of this branch to a bus; the other end "
        "is grounded automatically. If both ends are connected, use two "
        "different buses.");
    return true;
  }
  if (fromConnected != toConnected)
    warnings << QStringLiteral("%1 has one unconnected terminal; it will "
                               "be grounded automatically.")
                    .arg(component.id);
  const bool halfDecoupledLine =
      component.kind == QStringLiteral("half-decoupling-line");
  const bool ssnRlc = component.kind == QStringLiteral("ssn-rlc");
  const bool transformer = component.kind == QStringLiteral("transformer") ||
                           component.kind == QStringLiteral("ssn-transformer");
  const double resistance =
      component.parameters
          .value(QStringLiteral("resistanceOhm"),
                 halfDecoupledLine
                     ? 0.5
                     : (ssnRlc
                            ? 10.0
                            : ((component.kind == QStringLiteral("resistor") ||
                                component.kind ==
                                    QStringLiteral("series-resistor"))
                                   ? 10.0
                                   : 0.01)))
          .toDouble();
  const double inductance =
      component.parameters
          .value(QStringLiteral("inductanceH"),
                 halfDecoupledLine
                     ? 0.01
                     : (ssnRlc ? 0.05
                               : (component.kind == QStringLiteral("inductor")
                                      ? 0.01
                                      : 0.1e-3)))
          .toDouble();
  const double capacitance =
      component.parameters
          .value(QStringLiteral("capacitanceF"),
                 halfDecoupledLine ? 1e-4 : (ssnRlc ? 15e-6 : 1e-6))
          .toDouble();
  if (!std::isfinite(resistance) || resistance < 0.0 ||
      !std::isfinite(inductance) || inductance < 0.0 ||
      !std::isfinite(capacitance) || capacitance < 0.0)
    errors << QStringLiteral(
        "Branch R, L, and C values must be finite and non-negative.");
  if (((component.kind == QStringLiteral("resistor") ||
        component.kind == QStringLiteral("series-resistor")) &&
       resistance == 0.0) ||
      (component.kind == QStringLiteral("inductor") && inductance == 0.0))
    errors << QStringLiteral("%1 needs a non-zero initial value.")
                  .arg(component.id);
  if (component.kind == QStringLiteral("capacitor") && capacitance == 0.0)
    errors << QStringLiteral("%1 needs a non-zero capacitance for "
                             "power-flow initialization.")
                  .arg(component.id);
  if (ssnRlc && (inductance <= 0.0 || capacitance <= 0.0))
    errors << QStringLiteral(
                  "%1 needs positive finite L and C values for the series "
                  "RLC EMT model and power-flow initialization.")
                  .arg(component.id);
  if (ssnRlc && frequency > 0.0 && std::isfinite(frequency) &&
      resistance == 0.0 && inductance > 0.0 && capacitance > 0.0) {
    const double omega = 2.0 * 3.14159265358979323846 * frequency;
    const double equivalentInductance =
        inductance - 1.0 / (omega * omega * capacitance);
    if (std::abs(equivalentInductance) <= std::max(1e-15, inductance * 1e-12))
      errors << QStringLiteral("%1 is resonant with zero resistance at the "
                               "selected frequency and cannot initialize a "
                               "finite power-flow branch.")
                    .arg(component.id);
  }
  if (ssnRlc) {
    warnings << QStringLiteral(
                    "%1 uses its series RLC impedance at the selected "
                    "frequency for power-flow initialization.")
                    .arg(component.id);
    if (resistance == 0.0)
      warnings << QStringLiteral("%1 has zero series resistance; check "
                                 "damping and initial transients.")
                      .arg(component.id);
  }
  if (halfDecoupledLine && (inductance <= 0.0 || capacitance <= 0.0))
    errors << QStringLiteral("%1 needs positive inductance and capacitance "
                             "for its travelling-wave model.")
                  .arg(component.id);
  else if (halfDecoupledLine && std::sqrt(inductance * capacitance) < timeStep)
    errors << QStringLiteral(
                  "%1 has a line travel time shorter than the timestep; "
                  "reduce the timestep or increase L/C.")
                  .arg(component.id);
  if (transformer) {
    const double primary =
        component.parameters
            .value(QStringLiteral("nominalVoltagePrimaryV"), nominalVoltage)
            .toDouble();
    const double secondary =
        component.parameters
            .value(QStringLiteral("nominalVoltageSecondaryV"), nominalVoltage)
            .toDouble();
    const double rated =
        component.parameters.value(QStringLiteral("ratedPowerVA"), 100000.0)
            .toDouble();
    const double ratio =
        component.parameters
            .value(QStringLiteral("ratioAbs"), primary / secondary)
            .toDouble();
    const double phase =
        component.parameters.value(QStringLiteral("phaseShiftRad"), 0.0)
            .toDouble();
    if (!std::isfinite(primary) || primary <= 0.0 ||
        !std::isfinite(secondary) || secondary <= 0.0 ||
        !std::isfinite(rated) || rated <= 0.0 || !std::isfinite(ratio) ||
        ratio <= 0.0 || !std::isfinite(phase) || !std::isfinite(resistance) ||
        resistance < 0.0 || !std::isfinite(inductance) || inductance < 0.0)
      errors << QStringLiteral(
                    "%1 needs positive nominal voltages, rating and ratio, "
                    "plus finite non-negative series R/L.")
                    .arg(component.id);
    if (std::isfinite(primary) && primary > 0.0 && std::isfinite(secondary) &&
        secondary > 0.0 && std::isfinite(ratio) && ratio > 0.0 &&
        std::abs(ratio - primary / secondary) >
            qMax(1e-6, primary / secondary * 1e-6))
      errors << QStringLiteral("%1 turns ratio must match its primary and "
                               "secondary nominal voltages.")
                    .arg(component.id);
    if (std::abs(phase) > 1e-9)
      errors << QStringLiteral("%1 has a phase shift, which the current "
                               "EMT transformer model cannot represent.")
                    .arg(component.id);
    if (resistance == 0.0 && inductance == 0.0)
      errors << QStringLiteral("%1 needs non-zero series impedance for "
                               "power-flow initialization.")
                    .arg(component.id);
    if (component.kind == QStringLiteral("ssn-transformer")) {
      const double noLoadCurrent =
          component.parameters.value(QStringLiteral("noLoadCurrentPu"), 0.01)
              .toDouble();
      const double noLoadLoss =
          component.parameters.value(QStringLiteral("noLoadLossPu"), 0.001)
              .toDouble();
      if (!std::isfinite(noLoadCurrent) || !std::isfinite(noLoadLoss) ||
          noLoadLoss <= 0.0 || noLoadCurrent <= noLoadLoss)
        errors << QStringLiteral("%1 needs finite magnetizing current "
                                 "greater than positive no-load loss.")
                      .arg(component.id);
    }
  }
  if (component.kind == QStringLiteral("series-switch") ||
      component.kind == QStringLiteral("switch")) {
    const double openResistance =
        component.parameters.value(QStringLiteral("openResistanceOhm"), 1e6)
            .toDouble();
    const double closedResistance =
        component.parameters.value(QStringLiteral("closedResistanceOhm"), 1e-3)
            .toDouble();
    if (!std::isfinite(openResistance) || openResistance <= 0.0 ||
        !std::isfinite(closedResistance) || closedResistance <= 0.0)
      errors << QStringLiteral("%1 needs positive finite open and closed "
                               "switch resistances.")
                    .arg(component.id);
    if (!component.parameters.value(QStringLiteral("closed"), true).toBool())
      warnings << QStringLiteral("%1 is open and will not connect its "
                                 "buses in the power-flow initialization.")
                      .arg(component.id);
  }
  if ((component.kind == QStringLiteral("pi-line") ||
       component.kind == QStringLiteral("ssn-pi-line") ||
       component.kind == QStringLiteral("ssn-rlc") ||
       component.kind == QStringLiteral("rx-line")) &&
      (resistance == 0.0 || inductance == 0.0))
    warnings << QStringLiteral("%1 has zero series resistance or "
                               "inductance; check the initial values.")
                    .arg(component.id);
  lines.push_back(component);
  if (fromConnected && toConnected &&
      ((component.kind != QStringLiteral("series-switch") &&
        component.kind != QStringLiteral("switch")) ||
       component.parameters.value(QStringLiteral("closed"), true).toBool())) {
    const std::size_t from = busIndex.at(fromBus);
    const std::size_t to = busIndex.at(toBus);
    graph[from].push_back(to);
    graph[to].push_back(from);
  }
  return true;
}
