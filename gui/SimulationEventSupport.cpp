// SPDX-License-Identifier: MPL-2.0

#include "SimulationEventSupport.h"

#include "ComponentModelRegistry.h"

#include <QSet>

namespace SimulationEventSupport {

bool supportsConverterPowerSetpoint(const QString &kind,
                                    const QString &domain) {
  if (domain != QStringLiteral("DP") && domain != QStringLiteral("EMT"))
    return false;
  if (kind == QStringLiteral("vsi-average-dq"))
    return domain == QStringLiteral("EMT");
  const QString model = componentModelForDomain(kind, domain);
  if (model == QStringLiteral("DP::Ph3::SSN::GridFormingInverter") ||
      model == QStringLiteral("DP::Ph3::SSN::GridFollowingInverter") ||
      model == QStringLiteral("DP::Ph3::AvVoltSourceInverterStateSpace") ||
      model == QStringLiteral("EMT::Ph3::SSN_GFM") ||
      model == QStringLiteral("EMT::Ph3::SSN_GFL") ||
      model == QStringLiteral("EMT::Ph3::SSN_GFL_Split") ||
      model == QStringLiteral("EMT::Ph3::AvVoltSourceInverterStateSpace"))
    return true;
  return false;
}

bool supportsMechanicalPowerSetpoint(const QString &kind,
                                     const QString &domain) {
  if (domain != QStringLiteral("DP") && domain != QStringLiteral("EMT"))
    return false;
  const QString model = componentModelForDomain(kind, domain);
  const QString expectedModel =
      domain == QStringLiteral("DP")
          ? QStringLiteral("DP::Ph3::SSN::SynchronGenerator4Order")
          : QStringLiteral("EMT::Ph3::SSN::SynchronGenerator4Order");
  return model == expectedModel;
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
  return kind == QStringLiteral("synchronous-generator-3vbr") ||
                 kind == QStringLiteral("synchronous-generator-4vbr") ||
                 kind == QStringLiteral("synchronous-generator-5vbr") ||
                 kind == QStringLiteral("synchronous-generator-6avbr") ||
                 kind == QStringLiteral("synchronous-generator-6bvbr") ||
                 kind == QStringLiteral("synchronous-generator-4pcm")
             ? QStringLiteral("mMechTorque")
             : QStringLiteral("mMechPower");
}

} // namespace SimulationEventSupport
