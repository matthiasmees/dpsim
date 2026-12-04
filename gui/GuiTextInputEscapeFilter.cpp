// SPDX-License-Identifier: MPL-2.0

#include "GuiTextInputEscapeFilter.h"

#include <QEvent>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QMetaProperty>

bool GuiTextInputEscapeFilter::eventFilter(QObject *watched, QEvent *event) {
  if (event->type() != QEvent::FocusIn &&
      event->type() != QEvent::ShortcutOverride &&
      event->type() != QEvent::KeyPress)
    return QObject::eventFilter(watched, event);

  QObject *editor = event->type() == QEvent::FocusIn &&
                            watched &&
                            watched->metaObject()->indexOfProperty("text") >= 0
                        ? watched
                        : textEditor(watched);
  if (!editor)
    return QObject::eventFilter(watched, event);

  const int textIndex = editor->metaObject()->indexOfProperty("text");
  if (textIndex < 0)
    return QObject::eventFilter(watched, event);

  const QMetaProperty textProperty = editor->metaObject()->property(textIndex);
  if (event->type() == QEvent::FocusIn) {
    editor->setProperty("_dpsimTextBeforeEdit", textProperty.read(editor));
    return QObject::eventFilter(watched, event);
  }

  auto *keyEvent = static_cast<QKeyEvent *>(event);
  if (keyEvent->key() != Qt::Key_Escape)
    return QObject::eventFilter(watched, event);

  if (event->type() == QEvent::ShortcutOverride &&
      editor->property("_dpsimTextBeforeEdit").isValid()) {
    keyEvent->accept();
    return false;
  }

  if (event->type() != QEvent::KeyPress)
    return QObject::eventFilter(watched, event);

  const QVariant originalText = editor->property("_dpsimTextBeforeEdit");
  if (!originalText.isValid())
    return QObject::eventFilter(watched, event);

  editor->setProperty("text", originalText);
  return true;
}

QObject *GuiTextInputEscapeFilter::textEditor(QObject *watched) {
  const auto hasTextProperty = [](QObject *object) {
    return object && object->metaObject()->indexOfProperty("text") >= 0;
  };

  // Focus events and key events can be delivered to different objects in a
  // Qt Quick control. Use the current focus object first so the saved value
  // and Escape restoration always address the same editor.
  QObject *focused = QGuiApplication::focusObject();
  if (hasTextProperty(focused))
    return focused;
  return hasTextProperty(watched) ? watched : nullptr;
}
