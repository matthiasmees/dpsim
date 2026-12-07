// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <QCoreApplication>
#include <QEventLoop>
#include <QMouseEvent>
#include <QQuickItem>
#include <QQuickWindow>
#include <QString>
#include <QTimer>
#include <QVariantList>

#include <algorithm>
#include <cmath>

namespace GuiQmlTestSupport {
inline bool readNetworkDocumentSnapshot(QObject *rootWindow,
                                        const char *propertyName,
                                        QVariantList *snapshot) {
  if (!rootWindow || !propertyName || !snapshot)
    return false;
  QObject *documentState =
      rootWindow->property("networkDocumentStateOwner").value<QObject *>();
  if (!documentState)
    return false;
  *snapshot = documentState->property(propertyName).toList();
  return true;
}

inline bool waitForSimulationPreflight(QObject *controller,
                                       int timeoutMilliseconds = 30000) {
  if (!controller || !controller->property("simulationPreflighting").toBool())
    return controller != nullptr;
  QEventLoop loop;
  QTimer timeout;
  timeout.setSingleShot(true);
  QObject::connect(controller, SIGNAL(simulationPreflightingChanged()), &loop,
                   SLOT(quit()));
  QObject::connect(&timeout, &QTimer::timeout, &loop, &QEventLoop::quit);
  timeout.start(timeoutMilliseconds);
  loop.exec();
  return !controller->property("simulationPreflighting").toBool();
}

inline QQuickItem *findVisualItem(QQuickItem *parent,
                                  const QString &objectName) {
  if (!parent)
    return nullptr;
  if (parent->objectName() == objectName)
    return parent;
  for (QQuickItem *child : parent->childItems())
    if (QQuickItem *match = findVisualItem(child, objectName))
      return match;
  return nullptr;
}

inline bool dragViewportByMiddleButton(QQuickWindow *window,
                                       QQuickItem *viewport) {
  if (!window || !viewport)
    return false;
  const qreal maximumX = std::max(
      0.0, viewport->property("contentWidth").toReal() - viewport->width());
  const qreal maximumY = std::max(
      0.0, viewport->property("contentHeight").toReal() - viewport->height());
  if (maximumX <= 1.0 && maximumY <= 1.0)
    return false;

  const qreal contentX = viewport->property("contentX").toReal();
  const qreal contentY = viewport->property("contentY").toReal();
  const bool panHorizontally = maximumX >= maximumY;
  const qreal current = panHorizontally ? contentX : contentY;
  const qreal maximum = panHorizontally ? maximumX : maximumY;
  const qreal remaining = maximum - current;
  qreal delta = -48.0;
  if (current <= 1.0)
    delta = -48.0;
  else if (remaining <= 1.0 || remaining < 48.0)
    delta = 48.0;
  const QPointF translation =
      panHorizontally ? QPointF(delta, 0.0) : QPointF(0.0, delta);
  const QPointF start(viewport->width() / 2.0, viewport->height() / 2.0);
  const QPointF windowStart = viewport->mapToScene(start);
  QMouseEvent press(QEvent::MouseButtonPress, windowStart,
                    window->mapToGlobal(windowStart.toPoint()),
                    Qt::MiddleButton, Qt::MiddleButton, Qt::NoModifier);
  QCoreApplication::sendEvent(window, &press);
  for (int step = 1; step <= 4; ++step) {
    const QPointF position = start + translation * (step / 4.0);
    const QPointF windowPosition = viewport->mapToScene(position);
    QMouseEvent move(QEvent::MouseMove, windowPosition,
                     window->mapToGlobal(windowPosition.toPoint()),
                     Qt::NoButton, Qt::MiddleButton, Qt::NoModifier);
    QCoreApplication::sendEvent(window, &move);
    QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
  }
  const QPointF end = start + translation;
  const QPointF windowEnd = viewport->mapToScene(end);
  QMouseEvent release(QEvent::MouseButtonRelease, windowEnd,
                      window->mapToGlobal(windowEnd.toPoint()),
                      Qt::MiddleButton, Qt::NoButton, Qt::NoModifier);
  QCoreApplication::sendEvent(window, &release);
  QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
  const qreal contentAfter = viewport->property("contentX").toReal();
  const qreal contentAfterY = viewport->property("contentY").toReal();
  const bool moved = std::abs(contentAfter - contentX) > 1.0 ||
                     std::abs(contentAfterY - contentY) > 1.0;
  const bool withinBounds =
      contentAfter >= -1.0 && contentAfter <= maximumX + 1.0 &&
      contentAfterY >= -1.0 && contentAfterY <= maximumY + 1.0;
  return moved && withinBounds;
}
} // namespace GuiQmlTestSupport
