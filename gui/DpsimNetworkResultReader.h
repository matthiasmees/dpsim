// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "DpsimNetworkCaseSpec.h"

#include <QVariantList>

namespace GuiNetworkResults {

struct NetworkCsvResults {
  qsizetype sampleCount = 0;
  QVariantList time;
  QVariantList voltage;
  QVariantList current;
  QVariantList activePower;
  QVariantList reactivePower;
  QVariantList frequency;
  QVariantList plotSeries;
};

NetworkCsvResults read(const QString &path,
                       const GuiNetworkCase::CaseSpec &spec,
                       const QString &mode, GuiNetworkCase::Real step);

} // namespace GuiNetworkResults
