// SPDX-License-Identifier: MPL-2.0

#include "DpsimEmt3GeneratorValidator.h"

#include "GfmParameterScaling.h"

#include <cmath>

namespace {
using DpsimEmt3CaseModel::Component;

bool isGeneratorKind(const QString &kind) {
  return kind == QStringLiteral("synchronous-generator-ideal") ||
         kind == QStringLiteral("ssn-gfm") ||
         kind == QStringLiteral("ssn-synchronous-generator") ||
         kind == QStringLiteral("ssn-synchronous-generator-full-order") ||
         kind == QStringLiteral("synchronous-generator-transient-stability") ||
         kind == QStringLiteral("synchronous-generator-3vbr") ||
         kind == QStringLiteral("synchronous-generator-4vbr") ||
         kind == QStringLiteral("synchronous-generator-5vbr") ||
         kind == QStringLiteral("synchronous-generator-6avbr") ||
         kind == QStringLiteral("synchronous-generator-6bvbr") ||
         kind == QStringLiteral("synchronous-generator-vbr") ||
         kind == QStringLiteral("synchronous-generator-dq-ode") ||
         kind == QStringLiteral("synchronous-generator-dq-trapezoidal") ||
         kind == QStringLiteral("synchronous-generator-4pcm") ||
         kind == QStringLiteral("vsi-voltage-control-vco");
}
} // namespace

bool DpsimEmt3GeneratorValidator::validate(
    const DpsimEmt3CaseModel::Component &component,
    const std::map<QString, std::size_t> &busIndex, double nominalVoltage,
    QStringList &errors, QStringList &warnings,
    std::vector<DpsimEmt3CaseModel::Component> &pvGenerators) {
  if (!isGeneratorKind(component.kind))
    return false;

  if (component.kind == QStringLiteral("synchronous-generator-dq-ode")) {
#ifndef WITH_SUNDIALS
    errors << QStringLiteral(
        "The dq ODE generator needs a DPsim build configured with SUNDIALS.");
#endif
  }
  if (component.connections.size() != 1 ||
      !busIndex.count(component.connections.value(0))) {
    errors << QStringLiteral(
        "Each PV generator must connect to exactly one existing bus.");
    return true;
  }
  const double rated =
      component.parameters
          .value(QStringLiteral("ratedApparentPowerVA"),
                 NetworkGeneratorDefaults::ratedApparentPowerVA)
          .toDouble();
  const double active = component.parameters
                            .value(QStringLiteral("activePowerW"),
                                   NetworkGeneratorDefaults::activePowerW)
                            .toDouble();
  const double reactive =
      component.parameters.value(QStringLiteral("reactivePowerVar"), 0.0)
          .toDouble();
  const double voltage =
      component.parameters.value(QStringLiteral("voltageV"), nominalVoltage)
          .toDouble();
  if (!std::isfinite(rated) || rated <= 0.0 || !std::isfinite(active) ||
      active < 0.0 || !std::isfinite(reactive) || !std::isfinite(voltage) ||
      voltage <= 0.0)
    errors << QStringLiteral("%1 needs positive finite rating and voltage "
                             "and non-negative active power.")
                  .arg(component.id);
  if (component.kind == QStringLiteral("ssn-synchronous-generator") ||
      component.kind ==
          QStringLiteral("ssn-synchronous-generator-full-order")) {
    const double inertia =
        component.parameters.value(QStringLiteral("inertiaSeconds"), 3.5)
            .toDouble();
    const double resistance =
        component.parameters.value(QStringLiteral("resistancePu"), 0.003)
            .toDouble();
    const double xdTransient =
        component.parameters.value(QStringLiteral("xdTransientPu"), 0.3)
            .toDouble();
    const double xqTransient =
        component.parameters.value(QStringLiteral("xqTransientPu"), 0.55)
            .toDouble();
    const double xd =
        component.parameters.value(QStringLiteral("xdPu"), 1.8).toDouble();
    const double xq =
        component.parameters.value(QStringLiteral("xqPu"), 1.7).toDouble();
    const double td0Transient =
        component.parameters.value(QStringLiteral("td0TransientSeconds"), 8.0)
            .toDouble();
    const double tq0Transient =
        component.parameters.value(QStringLiteral("tq0TransientSeconds"), 0.4)
            .toDouble();
    const double damping =
        component.parameters.value(QStringLiteral("dampingPu"), 1.0).toDouble();
    if (!std::isfinite(inertia) || inertia <= 0.0 ||
        !std::isfinite(resistance) || resistance < 0.0 ||
        !std::isfinite(xdTransient) || xdTransient <= 0.0 ||
        !std::isfinite(xqTransient) || xqTransient <= 0.0 ||
        !std::isfinite(xd) || xd <= xdTransient || !std::isfinite(xq) ||
        xq <= xqTransient || !std::isfinite(td0Transient) ||
        td0Transient <= 0.0 || !std::isfinite(tq0Transient) ||
        tq0Transient <= 0.0 || !std::isfinite(damping) || damping < 0.0)
      errors << QStringLiteral(
                    "%1 needs positive inertia, ordered "
                    "transient/synchronous reactances and time constants, "
                    "plus non-negative resistance and damping.")
                    .arg(component.id);
    if (component.kind ==
        QStringLiteral("ssn-synchronous-generator-full-order")) {
      const double xdSub =
          component.parameters.value(QStringLiteral("xdSubtransientPu"), 0.2)
              .toDouble();
      const double xqSub =
          component.parameters.value(QStringLiteral("xqSubtransientPu"), 0.2)
              .toDouble();
      const double tdSub =
          component.parameters
              .value(QStringLiteral("td0SubtransientSeconds"), 0.03)
              .toDouble();
      const double tqSub =
          component.parameters
              .value(QStringLiteral("tq0SubtransientSeconds"), 0.05)
              .toDouble();
      const double fieldCurrent =
          component.parameters
              .value(QStringLiteral("nominalFieldCurrentA"), 1300.0)
              .toDouble();
      const double leakage =
          component.parameters
              .value(QStringLiteral("leakageInductancePu"), 0.15)
              .toDouble();
      if (!std::isfinite(xdSub) || xdSub <= 0.0 || xdSub >= xdTransient ||
          !std::isfinite(xqSub) || xqSub <= 0.0 || xqSub >= xqTransient ||
          !std::isfinite(tdSub) || tdSub <= 0.0 || !std::isfinite(tqSub) ||
          tqSub <= 0.0 || !std::isfinite(fieldCurrent) || fieldCurrent <= 0.0 ||
          !std::isfinite(leakage) || leakage <= 0.0)
        errors << QStringLiteral(
                      "%1 full-order machine needs positive subtransient "
                      "reactances below transient reactances, positive "
                      "subtransient time constants, field current, and "
                      "leakage inductance.")
                      .arg(component.id);
    }
    if (component.parameters.value(QStringLiteral("governorEnabled"), false)
            .toBool()) {
      const double droop =
          component.parameters.value(QStringLiteral("governorDroop"), 0.05)
              .toDouble();
      const double governorTime =
          component.parameters
              .value(QStringLiteral("governorTimeConstantSeconds"), 0.2)
              .toDouble();
      const double turbineTime =
          component.parameters
              .value(QStringLiteral("turbineTimeConstantSeconds"), 0.5)
              .toDouble();
      if (!std::isfinite(droop) || droop <= 0.0 ||
          !std::isfinite(governorTime) || governorTime <= 0.0 ||
          !std::isfinite(turbineTime) || turbineTime <= 0.0)
        errors << QStringLiteral(
                      "%1 needs positive finite governor droop and governor/"
                      "turbine time constants.")
                      .arg(component.id);
    }
  }
  if (component.kind == QStringLiteral("ssn-gfm")) {
    const double ratedApparentPower =
        component.parameters
            .value(QStringLiteral("ratedApparentPowerVA"),
                   GfmParameterDefaults::ratedApparentPowerVA)
            .toDouble();
    const double virtualInertia =
        component.parameters
            .value(QStringLiteral("virtualInertia"),
                   GfmParameterDefaults::virtualInertiaSeconds)
            .toDouble();
    const double damping = component.parameters
                               .value(QStringLiteral("dampingCoefficient"),
                                      GfmParameterDefaults::dampingCoefficient)
                               .toDouble();
    const double voltageDroop =
        component.parameters
            .value(QStringLiteral("voltageDroopGain"),
                   GfmParameterDefaults::voltageDroopGain)
            .toDouble();
    const double reactiveIntegralGain =
        component.parameters
            .value(QStringLiteral("reactiveIntegralGain"),
                   GfmParameterDefaults::reactiveIntegralGain)
            .toDouble();
    const double reactiveDroop =
        component.parameters
            .value(QStringLiteral("reactivePowerDroopGain"),
                   GfmParameterDefaults::reactivePowerDroopGain)
            .toDouble();
    if (!std::isfinite(ratedApparentPower) || ratedApparentPower <= 0.0 ||
        !std::isfinite(virtualInertia) || virtualInertia <= 0.0 ||
        !std::isfinite(damping) || damping < 0.0 ||
        !std::isfinite(voltageDroop) || voltageDroop < 0.0 ||
        !std::isfinite(reactiveIntegralGain) || reactiveIntegralGain < 0.0 ||
        !std::isfinite(reactiveDroop) || reactiveDroop < 0.0 ||
        !isValidGfmModelParameters(component.parameters))
      errors << QStringLiteral(
                    "%1 needs positive virtual inertia, finite controller "
                    "bandwidths and power-filter cutoff, and supported "
                    "virtual impedance and filter parameters.")
                    .arg(component.id);
  }
  if (component.kind ==
      QStringLiteral("synchronous-generator-transient-stability")) {
    const double inertia =
        component.parameters.value(QStringLiteral("inertiaSeconds"), 3.5)
            .toDouble();
    const double resistance =
        component.parameters.value(QStringLiteral("resistancePu"), 0.003)
            .toDouble();
    const double transientReactance =
        component.parameters.value(QStringLiteral("transientReactancePu"), 0.3)
            .toDouble();
    const double damping =
        component.parameters.value(QStringLiteral("dampingPu"), 1.0).toDouble();
    if (!std::isfinite(inertia) || inertia <= 0.0 ||
        !std::isfinite(resistance) || resistance < 0.0 ||
        !std::isfinite(transientReactance) || transientReactance <= 0.0 ||
        !std::isfinite(damping) || damping < 0.0)
      errors << QStringLiteral(
                    "%1 needs positive inertia and transient reactance, "
                    "plus finite non-negative resistance and damping.")
                    .arg(component.id);
  }
  if (component.kind.endsWith(QStringLiteral("vbr")) ||
      component.kind == QStringLiteral("synchronous-generator-4pcm") ||
      component.kind ==
          QStringLiteral("synchronous-generator-dq-trapezoidal") ||
      component.kind == QStringLiteral("synchronous-generator-dq-ode")) {
    const double inertia =
        component.parameters.value(QStringLiteral("inertiaSeconds"), 3.5)
            .toDouble();
    const double xd =
        component.parameters.value(QStringLiteral("xdPu"), 1.8).toDouble();
    const double xq =
        component.parameters.value(QStringLiteral("xqPu"), 1.7).toDouble();
    const double x0 =
        component.parameters.value(QStringLiteral("x0Pu"), 0.1).toDouble();
    const double xdt =
        component.parameters.value(QStringLiteral("xdTransientPu"), 0.3)
            .toDouble();
    const double xqt =
        component.parameters.value(QStringLiteral("xqTransientPu"), 0.55)
            .toDouble();
    const double td =
        component.parameters.value(QStringLiteral("td0TransientSeconds"), 8.0)
            .toDouble();
    const double tq =
        component.parameters.value(QStringLiteral("tq0TransientSeconds"), 0.4)
            .toDouble();
    const double xds =
        component.parameters.value(QStringLiteral("xdSubtransientPu"), 0.2)
            .toDouble();
    const double xqs =
        component.parameters.value(QStringLiteral("xqSubtransientPu"), 0.2)
            .toDouble();
    const double tds =
        component.parameters
            .value(QStringLiteral("td0SubtransientSeconds"), 0.03)
            .toDouble();
    const double tqs =
        component.parameters
            .value(QStringLiteral("tq0SubtransientSeconds"), 0.05)
            .toDouble();
    if (!std::isfinite(inertia) || inertia <= 0.0 || !std::isfinite(xd) ||
        xd <= 0.0 || !std::isfinite(xq) || xq <= 0.0 || !std::isfinite(x0) ||
        x0 < 0.0 || !std::isfinite(xdt) || xdt <= 0.0 || xdt >= xd ||
        !std::isfinite(xqt) || xqt <= 0.0 || xqt >= xq || !std::isfinite(td) ||
        td <= 0.0 || !std::isfinite(tq) || tq <= 0.0)
      errors << QStringLiteral(
                    "%1 needs positive inertia and time constants, valid "
                    "positive sequence reactances, and transient "
                    "reactances below synchronous reactances.")
                    .arg(component.id);
    if (component.kind != QStringLiteral("synchronous-generator-3vbr") &&
        ((!std::isfinite(xds) || xds <= 0.0 || xds >= xdt) ||
         (!std::isfinite(xqs) || xqs <= 0.0 || xqs >= xqt) ||
         (!std::isfinite(tds) || tds <= 0.0) ||
         (!std::isfinite(tqs) || tqs <= 0.0)))
      errors << QStringLiteral(
                    "%1 needs positive subtransient time constants and "
                    "subtransient reactances below transient reactances.")
                    .arg(component.id);
  }
  if (component.kind ==
          QStringLiteral("synchronous-generator-dq-trapezoidal") ||
      component.kind == QStringLiteral("synchronous-generator-dq-ode") ||
      component.kind == QStringLiteral("synchronous-generator-vbr")) {
    const int poles =
        component.parameters.value(QStringLiteral("poleNumber"), 2).toInt();
    const double fieldCurrent =
        component.parameters
            .value(QStringLiteral("nominalFieldCurrentA"), 1300.0)
            .toDouble();
    const double statorResistance =
        component.parameters.value(QStringLiteral("statorResistancePu"), 0.003)
            .toDouble();
    const double leakageInductance =
        component.parameters.value(QStringLiteral("leakageInductancePu"), 0.15)
            .toDouble();
    if (poles <= 0 || !std::isfinite(fieldCurrent) || fieldCurrent <= 0.0 ||
        !std::isfinite(statorResistance) || statorResistance < 0.0 ||
        !std::isfinite(leakageInductance) || leakageInductance <= 0.0)
      errors << QStringLiteral("%1 needs a positive pole count, nominal "
                               "field current, leakage inductance, and "
                               "finite non-negative stator resistance.")
                    .arg(component.id);
  }
  if (component.kind == QStringLiteral("vsi-voltage-control-vco")) {
    const double lf =
        component.parameters.value(QStringLiteral("filterInductanceH"), 100e-6)
            .toDouble();
    const double cf =
        component.parameters.value(QStringLiteral("filterCapacitanceF"), 2.5e-3)
            .toDouble();
    const double rf = component.parameters
                          .value(QStringLiteral("filterResistanceOhm"), 2.07e-3)
                          .toDouble();
    const double rc = component.parameters
                          .value(QStringLiteral("couplingResistanceOhm"), 10e-6)
                          .toDouble();
    if (!std::isfinite(lf) || lf <= 0.0 || !std::isfinite(cf) || cf <= 0.0 ||
        !std::isfinite(rf) || rf < 0.0 || !std::isfinite(rc) || rc < 0.0)
      errors << QStringLiteral("%1 needs positive filter L/C and finite "
                               "non-negative filter/coupling resistance.")
                    .arg(component.id);
  }
  if (active == 0.0)
    warnings << QStringLiteral(
                    "%1 has zero initial active power; check its PV setpoint.")
                    .arg(component.id);
  pvGenerators.push_back(component);
  return true;
}
