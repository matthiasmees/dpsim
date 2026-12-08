// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

#include <cmath>

namespace DpsimCanvasCaseSupport {
inline QString busDisplayName(const QVariantList &buses, const QString &id) {
  for (const QVariant &value : buses) {
    const QVariantMap bus = value.toMap();
    if (bus.value(QStringLiteral("id")).toString() != id)
      continue;
    const QString displayName = bus.value(QStringLiteral("displayName"),
                                          bus.value(QStringLiteral("name")))
                                    .toString()
                                    .trimmed();
    if (!displayName.isEmpty())
      return displayName;
  }
  return id;
}

inline QString componentDisplayName(const QVariantMap &component) {
  for (const QString &key :
       {QStringLiteral("displayName"), QStringLiteral("name")}) {
    const QString name = component.value(key).toString().trimmed();
    if (!name.isEmpty())
      return name;
  }
  return {};
}

inline QString defaultPowerFlowRoleForModel(const QString &kind) {
  if (kind.startsWith(QStringLiteral("ssn-gfl")) ||
      kind == QStringLiteral("gfl") ||
      kind == QStringLiteral("vsi-average-dq") ||
      kind == QStringLiteral("vsi-state-space"))
    return QStringLiteral("PQ");
  return QStringLiteral("PV");
}

inline QString powerFlowRoleForModel(const QString &kind,
                                     const QVariantMap &parameters) {
  return parameters
      .value(QStringLiteral("powerFlowRole"),
             defaultPowerFlowRoleForModel(kind))
      .toString();
}

inline QVariantMap networkLoadSpec(const QString &id, const QString &bus,
                                   const QString &kind, double activePowerW,
                                   double reactivePowerVar,
                                   const QString &displayName,
                                   const QVariantMap &modelParameters = {}) {
  QVariantMap load{
      {QStringLiteral("id"), id},
      {QStringLiteral("bus"), bus},
      {QStringLiteral("modelKind"), kind},
      {QStringLiteral("activePowerKw"), activePowerW / 1000.0},
      {QStringLiteral("reactivePowerKvar"), reactivePowerVar / 1000.0}};
  if (!displayName.isEmpty())
    load.insert(QStringLiteral("displayName"), displayName);
  if (!modelParameters.isEmpty())
    load.insert(QStringLiteral("modelParameters"), modelParameters);
  return load;
}

inline bool pccPowerFromFilterPowerReference(double pFilter, double qFilter,
                                             double lineVoltageRms,
                                             double couplingResistance,
                                             double &pPcc, double &qPcc) {
  qPcc = qFilter;
  if (couplingResistance < 1e-12 || lineVoltageRms < 1e-9) {
    pPcc = pFilter;
    return true;
  }
  const double a = couplingResistance / (lineVoltageRms * lineVoltageRms);
  const double discriminant = 1.0 + 4.0 * a * (pFilter - a * qPcc * qPcc);
  if (!std::isfinite(discriminant) || discriminant < 0.0)
    return false;
  const double root = std::sqrt(discriminant);
  const double p1 = (-1.0 + root) / (2.0 * a);
  const double p2 = (-1.0 - root) / (2.0 * a);
  pPcc = std::abs(p1 - pFilter) < std::abs(p2 - pFilter) ? p1 : p2;
  return std::isfinite(pPcc);
}

inline bool isTransformerKind(const QString &kind) {
  return kind == QStringLiteral("transformer") ||
         kind == QStringLiteral("ssn-transformer");
}

inline QString
selectReferenceGeneratorId(const QVariantList &generators,
                           const QStringList &supportedKinds = {
                               QStringLiteral("ssn-synchronous-generator"),
                               QStringLiteral("ssn-gfm")}) {
  QString selectedId;
  double selectedRating = -1.0;
  bool selectedIsExplicitReference = false;
  for (const QVariant &value : generators) {
    const QVariantMap generator = value.toMap();
    const QString kind = generator
                             .value(QStringLiteral("modelKind"),
                                    generator.value(QStringLiteral("kind")))
                             .toString();
    if (!supportedKinds.contains(kind))
      continue;
    const QVariantMap parameters =
        generator
            .value(QStringLiteral("modelParameters"),
                   generator.value(QStringLiteral("parameters")))
            .toMap();
    const QString role =
        parameters.value(QStringLiteral("powerFlowRole"), QStringLiteral("PV"))
            .toString();
    if (role == QStringLiteral("PQ"))
      continue;
    const double active =
        parameters
            .value(QStringLiteral("activePowerW"),
                   generator.value(QStringLiteral("activePowerW")))
            .toDouble();
    const double reactive =
        parameters
            .value(QStringLiteral("reactivePowerVar"),
                   generator.value(QStringLiteral("reactivePowerVar")))
            .toDouble();
    const double rating =
        parameters
            .value(QStringLiteral("ratedApparentPowerVA"),
                   generator.value(QStringLiteral("ratedPowerVA"),
                                   std::hypot(active, reactive)))
            .toDouble();
    const bool explicitReference = role == QStringLiteral("VD");
    if (selectedId.isEmpty() ||
        (explicitReference && !selectedIsExplicitReference) ||
        (explicitReference == selectedIsExplicitReference &&
         rating > selectedRating)) {
      selectedId = generator.value(QStringLiteral("id")).toString();
      selectedRating = rating;
      selectedIsExplicitReference = explicitReference;
    }
  }
  return selectedId;
}
} // namespace DpsimCanvasCaseSupport
