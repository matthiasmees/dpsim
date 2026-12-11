#include "DecimalDoubleValidator.h"

#include <QLocale>

DecimalDoubleValidator::DecimalDoubleValidator(QObject *parent)
    : QDoubleValidator(parent) {
  setLocale(QLocale::c());
}

DecimalDoubleValidator::DecimalDoubleValidator(double bottom, double top,
                                               int decimals, QObject *parent)
    : QDoubleValidator(bottom, top, decimals, parent) {
  setLocale(QLocale::c());
}

QValidator::State DecimalDoubleValidator::validate(QString &input,
                                                   int &position) const {
  const bool hasComma = input.contains(QLatin1Char(','));
  const bool hasPoint = input.contains(QLatin1Char('.'));
  if ((hasComma && hasPoint) ||
      (hasComma && input.count(QLatin1Char(',')) > 1)) {
    return QValidator::Invalid;
  }

  if (hasComma) {
    input.replace(QLatin1Char(','), QLatin1Char('.'));
  }
  return QDoubleValidator::validate(input, position);
}
