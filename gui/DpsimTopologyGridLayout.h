// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <QVariantMap>

namespace DpsimTopologyGridLayout {

QVariantMap render(const QVariantMap &configuration, double width,
                   double height);
QVariantMap renderOverview(const QVariantMap &configuration, double width,
                           double height);

} // namespace DpsimTopologyGridLayout
