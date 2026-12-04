#pragma once

#include <QVariantMap>

/// Translate the legacy IEEE9 canvas representation into the shared network
/// runner's input shape, preserving its existing unit conversions and defaults.
namespace DpsimIeee9NetworkAdapter {

QVariantMap dynamicNetworkInput(const QVariantMap &configuration);

} // namespace DpsimIeee9NetworkAdapter
