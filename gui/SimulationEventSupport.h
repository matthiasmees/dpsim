// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QString>

namespace SimulationEventSupport {

/// Whether the selected domain's registered converter model accepts active
/// and reactive power-reference updates during a time simulation.
bool supportsConverterPowerSetpoint(const QString &kind, const QString &domain);

/// Whether the selected domain has a registered synchronous-generator model
/// that accepts scheduled mechanical-power setpoints.
bool supportsMechanicalPowerSetpoint(const QString &kind,
                                     const QString &domain);

/// Whether the generated EMT C++ path knows the model's mechanical attribute.
bool supportsGeneratedEmtMechanicalPowerSetpoint(const QString &kind);

/// Attribute used for mechanical power in generated EMT C++ cases.
QString generatedEmtMechanicalPowerAttribute(const QString &kind);

} // namespace SimulationEventSupport
