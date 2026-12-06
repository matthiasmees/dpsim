// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QStringList>
#include <QVariantMap>

/// Completed output and model-validation highlights shown for the active case.
/// Both values are invalidated with the same model revision lifecycle.
struct GuiSimulationResultState {
  QVariantMap values;
  QStringList validationComponentIds;
};
