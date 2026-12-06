// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "ComponentParameterEditor.h"

namespace CanvasComponentParameterEditor {
ComponentParameterEditResult apply(QVariantMap &configuration,
                                   const QString &kind,
                                   const QString &componentId,
                                   const QString &key, double value);
} // namespace CanvasComponentParameterEditor
