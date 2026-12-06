// SPDX-License-Identifier: MPL-2.0

#include "DpsimEmt3InverterValidator.h"

#include <cmath>

namespace {
bool isInverterKind(const QString &kind) {
  return kind == QStringLiteral("gfl") || kind == QStringLiteral("ssn-gfl") ||
         kind == QStringLiteral("ssn-gfl-split") ||
         kind == QStringLiteral("vsi-average-dq") ||
         kind == QStringLiteral("vsi-state-space");
}
} // namespace

bool DpsimEmt3InverterValidator::validate(
    const DpsimEmt3CaseModel::Component &component,
    const std::map<QString, std::size_t> &busIndex, QStringList &errors,
    QStringList &warnings,
    std::vector<DpsimEmt3CaseModel::Component> &pqInverters) {
  if (!isInverterKind(component.kind))
    return false;
  if (component.connections.size() != 1 ||
      !busIndex.count(component.connections.value(0))) {
    errors << QStringLiteral(
        "Each inverter must connect to exactly one existing bus.");
    return true;
  }
  const double active =
      component.parameters.value(QStringLiteral("activePowerW"), 10000.0)
          .toDouble();
  const double reactive =
      component.parameters.value(QStringLiteral("reactivePowerVar"), 5000.0)
          .toDouble();
  if (!std::isfinite(active) || active < 0.0 || !std::isfinite(reactive))
    errors << QStringLiteral("%1 needs finite P/Q references; active power "
                             "cannot be negative.")
                  .arg(component.id);
  if (component.kind == QStringLiteral("vsi-state-space")) {
    const double lf =
        component.parameters.value(QStringLiteral("filterInductanceH"), 2e-3)
            .toDouble();
    const double cf =
        component.parameters.value(QStringLiteral("filterCapacitanceF"), 10e-6)
            .toDouble();
    const double rf =
        component.parameters.value(QStringLiteral("filterResistanceOhm"), 0.2)
            .toDouble();
    const double rc =
        component.parameters.value(QStringLiteral("couplingResistanceOhm"), 0.2)
            .toDouble();
    if (!std::isfinite(lf) || lf <= 0.0 || !std::isfinite(cf) || cf <= 0.0 ||
        !std::isfinite(rf) || rf < 0.0 || !std::isfinite(rc) || rc <= 0.0)
      errors << QStringLiteral(
                    "%1 needs positive filter L/C and coupling resistance, "
                    "plus non-negative filter resistance.")
                    .arg(component.id);
  }
  if (active == 0.0 && reactive == 0.0)
    warnings << QStringLiteral("%1 has zero initial P and Q references; it "
                               "will not inject power.")
                    .arg(component.id);
  pqInverters.push_back(component);
  return true;
}
