// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "ComponentParameterEditor.h"

namespace Ieee9BaseComponentParameterEditor {
bool supports(const QVariantMap &component, const QString &key);
ComponentParameterEditResult apply(QVariantMap &configuration,
                                   const QString &componentId,
                                   const QString &key, double value);
} // namespace Ieee9BaseComponentParameterEditor
