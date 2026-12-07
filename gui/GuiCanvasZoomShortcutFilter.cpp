// SPDX-License-Identifier: MPL-2.0

#include "GuiCanvasZoomShortcutFilter.h"

#include <QKeyEvent>
#include <QMetaObject>
#include <QVariant>

bool GuiCanvasZoomShortcutFilter::eventFilter(QObject *watched, QEvent *event) {
  if (event->type() != QEvent::KeyPress &&
      event->type() != QEvent::ShortcutOverride)
    return QObject::eventFilter(watched, event);

  auto *keyEvent = static_cast<QKeyEvent *>(event);
  const Qt::KeyboardModifiers modifiers = keyEvent->modifiers();
#if defined(Q_OS_MACOS)
  constexpr auto primaryModifier = Qt::MetaModifier;
  if (!(modifiers & primaryModifier) ||
      (modifiers & (Qt::ControlModifier | Qt::AltModifier)))
    return QObject::eventFilter(watched, event);
#else
  constexpr auto primaryModifier = Qt::ControlModifier;
  if (!(modifiers & primaryModifier) ||
      (modifiers & (Qt::MetaModifier | Qt::AltModifier)))
    return QObject::eventFilter(watched, event);
#endif

  const int key = keyEvent->key();
  // Keyboard layouts report the physical + key as either Plus or Equal.
  // Keypad keys report Plus/Minus with the KeypadModifier. Accept each
  // representation so this works on German and US layouts.
  const bool zoomIn = key == Qt::Key_Plus || key == Qt::Key_Equal;
  const bool zoomOut = key == Qt::Key_Minus || key == Qt::Key_Underscore;
  if (!zoomIn && !zoomOut)
    return QObject::eventFilter(watched, event);

  QVariant textEditorFocused;
  if (m_selectionState &&
      QMetaObject::invokeMethod(m_selectionState, "textEditorHasFocus",
                                Qt::DirectConnection,
                                Q_RETURN_ARG(QVariant, textEditorFocused)) &&
      textEditorFocused.toBool())
    return QObject::eventFilter(watched, event);

  if (event->type() == QEvent::ShortcutOverride) {
    keyEvent->accept();
    return false;
  }

  const QVariant factor = zoomIn ? 1.2 : (1.0 / 1.2);
  if (m_viewportState && QMetaObject::invokeMethod(
                             m_viewportState, "zoomCanvas",
                             Qt::DirectConnection, Q_ARG(QVariant, factor))) {
    keyEvent->accept();
    return true;
  }
  return QObject::eventFilter(watched, event);
}
