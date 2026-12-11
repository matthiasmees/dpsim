// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <QString>
#include <QVariantMap>

class DpsimTopologyLayout {
public:
  QVariantMap renderLayout(const QString &templateId,
                           const QVariantMap &configuration,
                           const QString &layoutName, double canvasWidth,
                           double canvasHeight) const;
  QVariantMap parseRenderedTopology(const QString &svgPath, double canvasWidth,
                                    double canvasHeight) const;
};
