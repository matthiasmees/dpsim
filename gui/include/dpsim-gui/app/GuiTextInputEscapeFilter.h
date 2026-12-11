// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <QObject>

class GuiTextInputEscapeFilter final : public QObject {
public:
  using QObject::QObject;

  bool eventFilter(QObject *watched, QEvent *event) override;

private:
  static QObject *textEditor(QObject *watched);
};
