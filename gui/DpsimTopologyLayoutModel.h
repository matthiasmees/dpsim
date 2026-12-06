// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <QMap>
#include <QPointF>
#include <QString>
#include <QStringList>
#include <QVariantMap>
#include <QVector>

namespace DpsimTopologyLayoutModel {

struct LayoutDevice {
  QString id;
  QString kind;
  QString label;
  QString from;
  QString to;
  QString bus;
  QPointF initialPosition;
  bool hasInitialPosition = false;
};

struct LayoutTopologyInput {
  QStringList busIds;
  QMap<QString, QVariantMap> busRecords;
  QVector<LayoutDevice> devices;
};

} // namespace DpsimTopologyLayoutModel
