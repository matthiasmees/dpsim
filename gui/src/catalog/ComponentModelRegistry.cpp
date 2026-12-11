// SPDX-License-Identifier: MPL-2.0
#include "ComponentModelRegistry.h"

#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QVariantList>

namespace {
const QVariantList &definitions() {
  static const QVariantList value = [] {
    QFile file(QStringLiteral(":/dpsim/gui/component-catalog.json"));
    if (!file.open(QIODevice::ReadOnly))
      qFatal("Unable to load the embedded GUI component catalog");

    QJsonParseError error{};
    const QJsonDocument document =
        QJsonDocument::fromJson(file.readAll(), &error);
    if (error.error != QJsonParseError::NoError || !document.isObject())
      qFatal("Invalid embedded GUI component catalog: %s",
             qPrintable(error.errorString()));

    QVariantList result;
    const QJsonArray rows =
        document.object().value(QStringLiteral("components")).toArray();
    result.reserve(rows.size());
    for (const QJsonValue &row : rows) {
      if (row.isObject())
        result.push_back(row.toObject().toVariantMap());
    }
    return result;
  }();
  return value;
}

QVariantMap descriptorFor(const QString &kind) {
  static const QHash<QString, QVariantMap> descriptors = [] {
    QHash<QString, QVariantMap> result;
    for (const QVariant &entry : definitions()) {
      const QVariantMap descriptor = entry.toMap();
      result.insert(descriptor.value(QStringLiteral("kind")).toString(),
                    descriptor);
    }
    return result;
  }();
  return descriptors.value(kind);
}

QString model(const QVariantMap &descriptor, const QString &key) {
  return descriptor.value(key).toString();
}
} // namespace

QVariantList componentCatalogDefinitions() { return definitions(); }

QVariantMap componentModelMapping(const QString &kind) {
  const QVariantMap descriptor = descriptorFor(kind);
  if (descriptor.isEmpty())
    return {};

  QVariantMap mapping;
  for (const QString &key :
       {QStringLiteral("physicalType"), QStringLiteral("pfModel"),
        QStringLiteral("dpSsnModel"), QStringLiteral("emtSsnModel"),
        QStringLiteral("spSsnModel"), QStringLiteral("dcSsnModel"),
        QStringLiteral("dpDcSsnModel"), QStringLiteral("paletteGroup"),
        QStringLiteral("primaryPalette"), QStringLiteral("parameterLabel"),
        QStringLiteral("mappedDomains"), QStringLiteral("eventCapabilities")}) {
    if (descriptor.contains(key))
      mapping.insert(key, descriptor.value(key));
  }
  return mapping;
}

QString componentModelForDomain(const QString &kind, const QString &domain) {
  const QVariantMap descriptor = descriptorFor(kind);
  if (domain == QStringLiteral("PF"))
    return model(descriptor, QStringLiteral("pfModel"));
  if (domain == QStringLiteral("DP"))
    return model(descriptor, QStringLiteral("dpSsnModel"));
  if (domain == QStringLiteral("EMT"))
    return model(descriptor, QStringLiteral("emtSsnModel"));
  if (domain == QStringLiteral("SP"))
    return model(descriptor, QStringLiteral("spSsnModel"));
  if (domain == QStringLiteral("EMT-DC"))
    return model(descriptor, QStringLiteral("dcSsnModel"));
  if (domain == QStringLiteral("DP-DC"))
    return model(descriptor, QStringLiteral("dpDcSsnModel"));
  return {};
}

bool componentModelSupportsThreePhaseSsn(const QString &kind,
                                         const QString &domain) {
  if (domain != QStringLiteral("DP") && domain != QStringLiteral("EMT"))
    return false;

  const QVariantMap descriptor = descriptorFor(kind);
  const QString modelName = componentModelForDomain(kind, domain);
  if (modelName.isEmpty())
    return false;

  if ((domain == QStringLiteral("DP") &&
       modelName.startsWith(QStringLiteral("DP::Ph3::SSN::"))) ||
      (domain == QStringLiteral("EMT") &&
       modelName.startsWith(QStringLiteral("EMT::Ph3::SSN"))))
    return true;

  // These audited three-phase models are state-space SSN counterparts whose
  // class names do not include "SSN".
  if (kind == QStringLiteral("vsi-state-space")) {
    const QString expected =
        domain == QStringLiteral("DP")
            ? QStringLiteral("DP::Ph3::AvVoltSourceInverterStateSpace")
            : QStringLiteral("EMT::Ph3::AvVoltSourceInverterStateSpace");
    return modelName == expected;
  }
  if (kind == QStringLiteral("piecewise-linear-inductor")) {
    const QString expected =
        domain == QStringLiteral("DP")
            ? QStringLiteral("DP::Ph3::SSN::PiecewiseLinearInductor")
            : QStringLiteral("EMT::Ph3::PiecewiseLinearInductor");
    return modelName == expected;
  }
  return descriptor.value(QStringLiteral("threePhaseSsnException")).toBool();
}

bool componentSupportsEventCapability(const QString &kind,
                                      const QString &capability,
                                      const QString &domain) {
  const QVariantMap descriptor = descriptorFor(kind);
  const QStringList domains =
      descriptor.value(QStringLiteral("eventCapabilities"))
          .toMap()
          .value(capability)
          .toStringList();
  return domains.contains(domain);
}
