// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <QMap>
#include <QPointF>
#include <QString>
#include <QStringList>
#include <QVector>

namespace DpsimTopologyGraphvizLayout {

struct Component {
  QString id;
  QString kind;
  QString from;
  QString to;
  QString bus;
};

struct Coordinates {
  QMap<QString, QPointF> buses;
  QMap<QString, QPointF> components;
};

Coordinates run(const QStringList &busIds,
                const QVector<Component> &components);

} // namespace DpsimTopologyGraphvizLayout
