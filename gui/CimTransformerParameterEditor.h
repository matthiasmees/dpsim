// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "ComponentParameterEditor.h"

namespace CimTransformerParameterEditor {
bool isEditableKey(const QString &key);
ComponentParameterEditResult apply(QVariantMap &configuration,
                                   const QString &componentId,
                                   const QString &key, double value);
} // namespace CimTransformerParameterEditor
