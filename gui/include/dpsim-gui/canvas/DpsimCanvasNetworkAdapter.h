// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <QVariantMap>

class DpsimCanvasNetworkAdapter {
public:
  static QVariantMap toNetworkConfiguration(const QVariantMap &configuration);
};
