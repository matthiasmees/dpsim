// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QString>

namespace SimulationEventSupport {

/// Resolve the default dynamic model used by benchmark and imported
/// synchronous generators when a project does not store an explicit model.
QString effectiveGeneratorModelKind(const QString &kind);

/// Whether the selected domain's registered converter model accepts active
/// and reactive power-reference updates during a time simulation.
bool supportsConverterPowerSetpoint(const QString &kind, const QString &domain);

/// Whether the catalog maps this load kind to a backend with scheduled load
/// step support in the selected domain.
bool supportsLoadStep(const QString &kind, const QString &domain);

/// Whether the selected domain has a registered synchronous-generator model
/// that accepts scheduled mechanical-power setpoints.
bool supportsMechanicalPowerSetpoint(const QString &kind,
                                     const QString &domain);

/// Whether the generated EMT C++ path knows the model's mechanical attribute.
bool supportsGeneratedEmtMechanicalPowerSetpoint(const QString &kind);

/// Attribute used for mechanical power in generated EMT C++ cases.
QString generatedEmtMechanicalPowerAttribute(const QString &kind);

} // namespace SimulationEventSupport
