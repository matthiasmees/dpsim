// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QVariantMap>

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
