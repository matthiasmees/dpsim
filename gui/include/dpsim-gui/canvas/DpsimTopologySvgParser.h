// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <QString>
#include <QVariantMap>

class DpsimTopologySvgParser {
public:
  static QVariantMap extractNodeCenters(const QString &svg);
  static QVariantMap extractComponentTooltips(const QString &svg);
  static QVariantMap extractRoutes(const QString &svg);
};
