// SPDX-License-Identifier: MPL-2.0
#include "GuiCimDemoCatalog.h"

#include "GuiPaths.h"

#include <QCryptographicHash>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QMap>

#include <cmath>

namespace GuiCimDemoCatalog {
namespace {
const QMap<QString, Demo> &demos() {
  static const QMap<QString, Demo> value{
      {QStringLiteral("ieee9"),
       {QStringLiteral("IEEE 9-bus CIM demo"),
        QStringLiteral("demo-ieee9.xml")}},
      {QStringLiteral("ieee39"),
       {QStringLiteral("IEEE 39-bus CIM demo"),
        QStringLiteral("demo-ieee39.xml")}},
      {QStringLiteral("ieee118"),
       {QStringLiteral("IEEE 118-bus CIM demo"),
        QStringLiteral("demo-ieee118.xml")}}};
  return value;
}
} // namespace

const Demo *find(const QString &demoId) {
  const auto it = demos().constFind(demoId);
  return it == demos().cend() ? nullptr : &it.value();
}

bool applyLayoutCache(const QString &demoId, QVariantMap &configuration) {
  const Demo *demo = find(demoId);
  if (!demo)
    return false;

  const QString profilePath = GuiPaths::dataFile(demo->profileFile);
  QFile profile(profilePath);
  QFile cache(
      GuiPaths::dataFile(QStringLiteral("layout-cache/%1.json").arg(demoId)));
  if (!profile.open(QIODevice::ReadOnly) || !cache.open(QIODevice::ReadOnly))
    return false;

  const QByteArray profileHash =
      QCryptographicHash::hash(profile.readAll(), QCryptographicHash::Sha256)
          .toHex();
  QJsonParseError parseError;
  const QJsonDocument cacheDocument =
      QJsonDocument::fromJson(cache.readAll(), &parseError);
  const QVariantMap cached = cacheDocument.object().toVariantMap();
  if (parseError.error != QJsonParseError::NoError ||
      cached.value(QStringLiteral("schemaVersion")).toInt() != 1 ||
      cached.value(QStringLiteral("profileSha256")).toByteArray() !=
          profileHash)
    return false;

  QVariantList buses = configuration.value(QStringLiteral("buses")).toList();
  const QVariantList cachedBuses =
      cached.value(QStringLiteral("buses")).toList();
  QMap<QString, QVariantMap> cachedBusGeometry;
  for (const QVariant &value : cachedBuses) {
    const QVariantMap bus = value.toMap();
    const QString id = bus.value(QStringLiteral("id")).toString();
    if (!id.isEmpty())
      cachedBusGeometry.insert(id, bus);
  }
  bool complete = buses.size() == cachedBusGeometry.size();
  for (QVariant &value : buses) {
    QVariantMap bus = value.toMap();
    const QString id = bus.value(QStringLiteral("id")).toString();
    const QVariantMap geometry = cachedBusGeometry.value(id);
    if (geometry.isEmpty()) {
      complete = false;
      break;
    }
    for (const QString &key :
         {QStringLiteral("x"), QStringLiteral("y"),
          QStringLiteral("rotationDeg"), QStringLiteral("busbarLength")})
      if (geometry.contains(key))
        bus.insert(key, geometry.value(key));
    value = bus;
  }

  const QVariantMap positions =
      cached.value(QStringLiteral("diagramPositions")).toMap();
  const QVariantMap routes =
      cached.value(QStringLiteral("diagramRoutes")).toMap();
  const double canvasWidth =
      cached.value(QStringLiteral("diagramCanvasWidth")).toDouble();
  const double canvasHeight =
      cached.value(QStringLiteral("diagramCanvasHeight")).toDouble();
  complete = complete && !positions.isEmpty() && !routes.isEmpty() &&
             std::isfinite(canvasWidth) && canvasWidth > 0.0 &&
             std::isfinite(canvasHeight) && canvasHeight > 0.0;
  if (!complete)
    return false;

  configuration.insert(QStringLiteral("buses"), buses);
  configuration.insert(QStringLiteral("diagramPositions"), positions);
  configuration.insert(QStringLiteral("diagramRoutes"), routes);
  configuration.insert(QStringLiteral("diagramCanvasWidth"), canvasWidth);
  configuration.insert(QStringLiteral("diagramCanvasHeight"), canvasHeight);
  return true;
}

} // namespace GuiCimDemoCatalog
