// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QVariantList>
#include <QVariantMap>

/// Declarative component definitions embedded into the GUI at build time.
QVariantList componentCatalogDefinitions();

/// Audited PF and domain-specific SSN model names for a GUI palette kind.
/// Empty model names mean the audited mapping is not available.
QVariantMap componentModelMapping(const QString &kind);

/// Return the registered model class for a simulation domain ("PF", "SP",
/// "DP", "DP-DC", "EMT", or "EMT-DC"). An empty string means that the
/// physical kind is unsupported.
QString componentModelForDomain(const QString &kind, const QString &domain);

/// Return whether the registered model for a dynamic domain is a supported
/// three-phase SSN implementation, including registered naming exceptions.
bool componentModelSupportsThreePhaseSsn(const QString &kind,
                                         const QString &domain);

/// Whether a catalog component declares an event capability for a domain.
/// Event capability declarations live beside domain model mappings, so new
/// GUI components can opt into supported event adapters without adding a
/// component-kind allowlist to the validator or event picker.
bool componentSupportsEventCapability(const QString &kind,
                                      const QString &capability,
                                      const QString &domain);
