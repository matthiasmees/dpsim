// SPDX-License-Identifier: MPL-2.0

#include "CimTransformerParameterEditor.h"

#include <QSet>
#include <QVariant>

#include <cmath>

namespace CimTransformerParameterEditor {
namespace {
const QSet<QString> &editableKeys() {
  static const QSet<QString> keys{
      QStringLiteral("resistanceOhm"), QStringLiteral("inductanceH"),
      QStringLiteral("ratioAbs"),      QStringLiteral("ratedPowerVA"),
      QStringLiteral("phaseShiftRad"), QStringLiteral("noLoadCurrentPu"),
      QStringLiteral("noLoadLossPu")};
  return keys;
}
} // namespace

bool isEditableKey(const QString &key) { return editableKeys().contains(key); }

ComponentParameterEditResult apply(QVariantMap &configuration,
                                   const QString &componentId,
                                   const QString &key, double value) {

  const QSet<QString> &supportedKeys = editableKeys();
  const bool phaseShift = key == QStringLiteral("phaseShiftRad");
  if (!supportedKeys.contains(key) ||
      (phaseShift ? std::abs(value) > 2.0 * std::acos(-1.0) : value < 0.0) ||
      (!phaseShift && value > 1e12) ||
      ((key == QStringLiteral("ratioAbs") ||
        key == QStringLiteral("ratedPowerVA") ||
        key == QStringLiteral("noLoadCurrentPu") ||
        key == QStringLiteral("noLoadLossPu")) &&
       value <= 0.0))
    return {};
  QVariantList transformers =
      configuration.value(QStringLiteral("transformers")).toList();
  for (QVariant &entry : transformers) {
    QVariantMap transformer = entry.toMap();
    if (transformer.value(QStringLiteral("id")).toString() != componentId)
      continue;
    if (transformer.value(key).isValid() &&
        transformer.value(key).toDouble() == value)
      return {false, true, {}};
    transformer.insert(key, value);
    const double resistance =
        transformer.value(QStringLiteral("resistanceOhm")).toDouble();
    const double inductance =
        transformer.value(QStringLiteral("inductanceH")).toDouble();
    const double noLoadCurrent =
        transformer.value(QStringLiteral("noLoadCurrentPu"), 0.01).toDouble();
    const double noLoadLoss =
        transformer.value(QStringLiteral("noLoadLossPu"), 1e-3).toDouble();
    if ((resistance == 0.0 && inductance == 0.0) ||
        !std::isfinite(noLoadCurrent) || !std::isfinite(noLoadLoss) ||
        noLoadLoss <= 0.0 || noLoadCurrent <= noLoadLoss)
      return {};
    entry = transformer;
    configuration.insert(QStringLiteral("transformers"), transformers);
    return {true, true,
            QStringLiteral("Updated %1 on CIM transformer %2; run the case "
                           "to refresh results.")
                .arg(key, componentId)};
  }
  return {};
}
} // namespace CimTransformerParameterEditor
