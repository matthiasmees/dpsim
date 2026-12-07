// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <QObject>
#include <QPointer>

class GuiCanvasZoomShortcutFilter final : public QObject {
public:
  void setViewportState(QObject *state) { m_viewportState = state; }
  void setSelectionState(QObject *state) { m_selectionState = state; }
  bool eventFilter(QObject *watched, QEvent *event) override;

private:
  QPointer<QObject> m_viewportState;
  QPointer<QObject> m_selectionState;
};
