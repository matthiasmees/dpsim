// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <QVariantMap>

class DpsimCanvasInProcessEmtAdapter {
public:
  static QVariantMap toNetworkConfiguration(const QVariantMap &configuration);
};
