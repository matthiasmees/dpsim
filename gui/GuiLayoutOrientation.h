// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <QString>
#include <QVariantMap>

namespace GuiLayoutOrientation {

QString layoutBusListKey(const QVariantMap &configuration,
                         const QString &templateId);

void annotateRenderedOrientations(QVariantMap &positions,
                                  const QVariantMap &configuration,
                                  double canvasWidth, double canvasHeight);

} // namespace GuiLayoutOrientation
