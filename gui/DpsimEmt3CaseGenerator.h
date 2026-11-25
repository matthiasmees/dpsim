#pragma once

#include <QVariantMap>

class DpsimEmt3CaseGenerator {
public:
  static QVariantMap generate(const QVariantMap &configuration);
  static QVariantMap toNetworkConfiguration(const QVariantMap &configuration);
  static QVariantMap toInProcessEmtConfiguration(
      const QVariantMap &configuration);
};
