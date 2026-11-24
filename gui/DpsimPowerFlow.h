#pragma once

#include <QVariantList>
#include <QVariantMap>

class DpsimPowerFlow {
public:
  QVariantList ieee9BaseComponents() const;
  QVariantMap solveIeee9(const QVariantMap &configuration = {}) const;
};
