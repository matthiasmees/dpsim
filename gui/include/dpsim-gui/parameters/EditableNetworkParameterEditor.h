// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "ComponentParameterEditor.h"

namespace EditableNetworkParameterEditor {
bool supports(const QString &templateId, const QString &kind,
              const QString &componentId, const QString &key);
ComponentParameterEditResult apply(QVariantMap &configuration,
                                   const QString &templateId,
                                   const QString &kind,
                                   const QString &componentId,
                                   const QString &key, double value);
} // namespace EditableNetworkParameterEditor
