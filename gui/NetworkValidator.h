#pragma once

#include <QVariantMap>

class QString;

class NetworkValidator {
public:
  // Returns errors, warnings, and identifiers that the canvas can highlight.
  // This is a lightweight preflight; the backend still performs its own
  // detailed model checks before constructing a solver.
  static QVariantMap validate(const QString &mode, const QString &templateId,
                              const QVariantMap &configuration);
};
