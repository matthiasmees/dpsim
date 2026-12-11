#pragma once

#include <QDoubleValidator>

class DecimalDoubleValidator : public QDoubleValidator {
  Q_OBJECT

public:
  explicit DecimalDoubleValidator(QObject *parent = nullptr);
  DecimalDoubleValidator(double bottom, double top, int decimals,
                         QObject *parent = nullptr);

  State validate(QString &input, int &position) const override;
};
