// SPDX-License-Identifier: MPL-2.0

#include "DpsimEmt3PassiveLoadValidator.h"

#include <cmath>

namespace {
bool isPassiveOrLoadKind(const QString &kind) {
  return kind == QStringLiteral("shunt") ||
         kind == QStringLiteral("ssn-inductor") ||
         kind == QStringLiteral("ssn-capacitor") ||
         kind == QStringLiteral("piecewise-linear-inductor") ||
         kind == QStringLiteral("pq-load") ||
         kind == QStringLiteral("rx-load") ||
         kind == QStringLiteral("ssn-impedance-load") ||
         kind == QStringLiteral("ssn-induction-motor") ||
         kind == QStringLiteral("current-source") ||
         kind == QStringLiteral("controlled-current-source");
}
} // namespace

bool DpsimEmt3PassiveLoadValidator::validate(
    const DpsimEmt3CaseModel::Component &component,
    const std::map<QString, std::size_t> &busIndex, QStringList &errors,
    QStringList &warnings, std::vector<DpsimEmt3CaseModel::Component> &shunts,
    std::vector<DpsimEmt3CaseModel::Component> &ssnPassives,
    std::vector<DpsimEmt3CaseModel::Component> &piecewiseInductors,
    std::vector<DpsimEmt3CaseModel::Component> &loads) {
  if (!isPassiveOrLoadKind(component.kind))
    return false;
  if (component.kind == QStringLiteral("shunt")) {
    if (component.connections.size() != 1 ||
        !busIndex.count(component.connections.value(0))) {
      errors << QStringLiteral(
          "Each shunt must connect to exactly one existing bus.");
      return true;
    }
    const double conductance =
        component.parameters.value(QStringLiteral("conductanceS"), 1e-6)
            .toDouble();
    const double susceptance =
        component.parameters.value(QStringLiteral("susceptanceS"), 0.0)
            .toDouble();
    if (!std::isfinite(conductance) || conductance < 0.0 ||
        !std::isfinite(susceptance))
      errors << QStringLiteral("Shunt conductance and susceptance must be "
                               "finite; conductance cannot be negative.");
    if (conductance == 0.0 && susceptance == 0.0)
      warnings << QStringLiteral("%1 has zero initial conductance and "
                                 "susceptance; it has no effect.")
                      .arg(component.id);
    shunts.push_back(component);
  } else if (component.kind == QStringLiteral("ssn-inductor") ||
             component.kind == QStringLiteral("ssn-capacitor")) {
    if (component.connections.size() != 1 ||
        !busIndex.count(component.connections.value(0))) {
      errors << QStringLiteral("Each SSN capacitor or inductor connects to "
                               "one bus and is grounded internally.");
      return true;
    }
    const bool capacitor = component.kind == QStringLiteral("ssn-capacitor");
    const QString parameter = capacitor ? QStringLiteral("capacitanceF")
                                        : QStringLiteral("inductanceH");
    const double value =
        component.parameters.value(parameter, capacitor ? 10e-6 : 0.5)
            .toDouble();
    if (!std::isfinite(value) || value <= 0.0)
      errors << QStringLiteral("%1 needs a positive finite initial %2.")
                    .arg(component.id, capacitor
                                           ? QStringLiteral("capacitance")
                                           : QStringLiteral("inductance"));
    ssnPassives.push_back(component);
  } else if (component.kind == QStringLiteral("piecewise-linear-inductor")) {
    if (component.connections.size() != 1 ||
        !busIndex.count(component.connections.value(0))) {
      errors << QStringLiteral("Each piecewise-linear inductor connects to "
                               "one bus and is grounded internally.");
      return true;
    }
    const double inductance =
        component.parameters.value(QStringLiteral("inductanceH"), 0.01)
            .toDouble();
    const double kneeCurrent =
        component.parameters.value(QStringLiteral("kneeCurrentA"), 100.0)
            .toDouble();
    const double saturationCurrent =
        component.parameters.value(QStringLiteral("saturationCurrentA"), 200.0)
            .toDouble();
    const double saturationInductance =
        component.parameters
            .value(QStringLiteral("saturationInductanceH"), 0.001)
            .toDouble();
    if (!std::isfinite(inductance) || inductance <= 0.0 ||
        !std::isfinite(kneeCurrent) || kneeCurrent <= 0.0 ||
        !std::isfinite(saturationCurrent) || saturationCurrent <= kneeCurrent ||
        !std::isfinite(saturationInductance) || saturationInductance <= 0.0 ||
        saturationInductance > inductance)
      errors << QStringLiteral(
                    "%1 needs positive inductances, a positive knee current, "
                    "and a higher saturation current; saturated inductance "
                    "cannot exceed unsaturated inductance.")
                    .arg(component.id);
    warnings << QStringLiteral(
                    "%1 uses its unsaturated inductance for power-flow "
                    "initialization; DP uses a fundamental describing-function "
                    "approximation and EMT uses the time-domain piecewise "
                    "saturation characteristic.")
                    .arg(component.id);
    piecewiseInductors.push_back(component);
  } else if (component.kind == QStringLiteral("pq-load") ||
             component.kind == QStringLiteral("rx-load") ||
             component.kind == QStringLiteral("ssn-impedance-load") ||
             component.kind == QStringLiteral("ssn-induction-motor") ||
             component.kind == QStringLiteral("current-source") ||
             component.kind == QStringLiteral("controlled-current-source")) {
    if (component.connections.size() != 1 ||
        !busIndex.count(component.connections.value(0))) {
      errors << QStringLiteral("%1 must connect to exactly one existing bus.")
                    .arg(component.id);
      return true;
    }
    const double active =
        component.parameters.value(QStringLiteral("activePowerW"), 30000.0)
            .toDouble();
    const double reactive =
        component.parameters.value(QStringLiteral("reactivePowerVar"), 15000.0)
            .toDouble();
    if (!std::isfinite(active) || active < 0.0 || !std::isfinite(reactive))
      errors << QStringLiteral(
          "Load values must be finite; active power cannot be negative.");
    if (component.kind == QStringLiteral("ssn-induction-motor")) {
      const int polePairs =
          component.parameters.value(QStringLiteral("polePairs"), 2).toInt();
      const double rs =
          component.parameters.value(QStringLiteral("statorResistanceOhm"), 2.0)
              .toDouble();
      const double rr =
          component.parameters.value(QStringLiteral("rotorResistanceOhm"), 1.5)
              .toDouble();
      const double ls =
          component.parameters.value(QStringLiteral("statorInductanceH"), 0.16)
              .toDouble();
      const double lr =
          component.parameters.value(QStringLiteral("rotorInductanceH"), 0.16)
              .toDouble();
      const double lm =
          component.parameters.value(QStringLiteral("mutualInductanceH"), 0.15)
              .toDouble();
      const double inertia =
          component.parameters.value(QStringLiteral("rotorInertiaKgM2"), 0.05)
              .toDouble();
      const double damping =
          component.parameters
              .value(QStringLiteral("mechanicalDampingNmS"), 0.003)
              .toDouble();
      if (polePairs <= 0 || !std::isfinite(rs) || rs < 0.0 ||
          !std::isfinite(rr) || rr < 0.0 || !std::isfinite(ls) ||
          !std::isfinite(lr) || !std::isfinite(lm) || ls <= lm || lr <= lm ||
          lm <= 0.0 || !std::isfinite(inertia) || inertia <= 0.0 ||
          !std::isfinite(damping) || damping < 0.0)
        errors << QStringLiteral(
                      "%1 needs positive pole pairs, valid winding "
                      "resistances, total winding inductances above mutual "
                      "inductance, and positive inertia.")
                      .arg(component.id);
      if (active <= 0.0 || reactive <= 0.0)
        errors << QStringLiteral("%1 needs positive initial P and Q to solve "
                                 "its induction-motor operating point.")
                      .arg(component.id);
      warnings << QStringLiteral(
                      "%1 must have a PF P/Q point consistent with its "
                      "configured motor equivalent circuit; the EMT "
                      "initializer checks slip and torque consistency.")
                      .arg(component.id);
    }
    if (active == 0.0 && reactive == 0.0)
      warnings << QStringLiteral(
                      "%1 has zero initial P and Q; it will not draw power.")
                      .arg(component.id);
    loads.push_back(component);
  }
  return true;
}
