// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <QString>
#include <QVariantMap>

QString generateGfmEmtSource(const QString &generatorId,
                             const QString &busVariable,
                             double busNominalVoltageV, double frequencyHz,
                             const QVariantMap &parameters);
