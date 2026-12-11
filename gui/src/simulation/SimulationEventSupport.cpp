// SPDX-License-Identifier: MPL-2.0

#include "SimulationEventSupport.h"

#include "ComponentModelRegistry.h"

#include <QSet>

namespace SimulationEventSupport {

QString effectiveGeneratorModelKind(const QString &kind) {
  return kind.trimmed().isEmpty()
             ? QStringLiteral("synchronous-generator-ideal")
             : kind;
}

bool supportsConverterPowerSetpoint(const QString &kind,
                                    const QString &domain) {
  return componentSupportsEventCapability(
             kind, QStringLiteral("powerReferenceSetpoint"), domain) &&
         (domain == QStringLiteral("DP") || domain == QStringLiteral("EMT"));
}

bool supportsLoadStep(const QString &kind, const QString &domain) {
  return componentSupportsEventCapability(kind, QStringLiteral("loadStep"),
                                          domain);
}

bool supportsMechanicalPowerSetpoint(const QString &kind,
                                     const QString &domain) {
  if (domain != QStringLiteral("DP") && domain != QStringLiteral("EMT"))
    return false;

  // Event targets can be checked both before and after the network adapter
  // has normalized a component. Before translation `kind` is a catalog key;
  // after translation it may be the registered SSN class name itself. Resolve
  // catalog kinds through the same mapping used by the runner, then decide
  // from the actual model that will be instantiated.
  QString model =
      componentModelForDomain(effectiveGeneratorModelKind(kind), domain);
  if (model.isEmpty())
    model = kind.trimmed();
  const QString expectedPrefix = domain == QStringLiteral("DP")
                                     ? QStringLiteral("DP::Ph3::SSN::")
                                     : QStringLiteral("EMT::Ph3::SSN::");
  return model.startsWith(expectedPrefix) &&
         model.contains(QStringLiteral("SynchronGenerator"));
}

bool supportsGeneratedEmtMechanicalPowerSetpoint(const QString &kind) {
  static const QSet<QString> supported{
      QStringLiteral("synchronous-generator-transient-stability"),
      QStringLiteral("synchronous-generator-3vbr"),
      QStringLiteral("synchronous-generator-4vbr"),
      QStringLiteral("synchronous-generator-5vbr"),
      QStringLiteral("synchronous-generator-6avbr"),
      QStringLiteral("synchronous-generator-6bvbr"),
      QStringLiteral("synchronous-generator-vbr"),
      QStringLiteral("synchronous-generator-dq-ode"),
      QStringLiteral("synchronous-generator-dq-trapezoidal"),
      QStringLiteral("synchronous-generator-4pcm")};
  return supported.contains(kind);
}

QString generatedEmtMechanicalPowerAttribute(const QString &kind) {
  Q_UNUSED(kind);
  return QStringLiteral("attribute(\"mechanical_power_reference_w\")");
}

} // namespace SimulationEventSupport
