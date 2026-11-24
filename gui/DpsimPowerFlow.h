#pragma once

#include <QVariantMap>

class DpsimPowerFlow {
public:
  QVariantMap solveIeee9(const QVariantMap &configuration = {}) const;
};
