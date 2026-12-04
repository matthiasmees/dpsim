// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <QObject>
#include <QPointer>

class GuiCanvasZoomShortcutFilter final : public QObject {
public:
  void setWindow(QObject *window) { m_window = window; }
  bool eventFilter(QObject *watched, QEvent *event) override;

private:
  QPointer<QObject> m_window;
};
