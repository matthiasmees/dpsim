// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "DpsimTopologyLayoutModel.h"

namespace DpsimTopologyInputBuilder {

DpsimTopologyLayoutModel::LayoutTopologyInput
build(const QVariantMap &configuration);

} // namespace DpsimTopologyInputBuilder
