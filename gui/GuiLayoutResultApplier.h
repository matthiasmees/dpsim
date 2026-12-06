// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <QString>
#include <QVariantMap>

namespace GuiLayoutResultApplier {

void applyCppTopology(QVariantMap &configuration, const QVariantMap &rendered);
void applyDiagram(QVariantMap &configuration, const QString &templateId,
                  const QVariantMap &rendered, double fallbackCanvasWidth,
                  double fallbackCanvasHeight);

} // namespace GuiLayoutResultApplier
