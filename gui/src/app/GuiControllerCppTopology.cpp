// SPDX-License-Identifier: MPL-2.0

#include "GuiController.h"

#include "GuiLayoutConfiguration.h"

void GuiController::storeEditedCppTopology(const QVariantMap &topology) {
  if (!m_model.templateId.startsWith(QStringLiteral("cpp-")) ||
      topology.isEmpty())
    return;

  m_model.configuration.insert(QStringLiteral("genericTopology"), topology);
  GuiLayoutConfiguration::markCppTopologyLayoutEdited(m_model.configuration);
  m_topologyLayout.genericLayouts.insert(
      m_model.templateId, QVariantMap{{QStringLiteral("Quadratic"), topology}});
}
