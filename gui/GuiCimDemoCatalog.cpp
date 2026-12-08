// SPDX-License-Identifier: MPL-2.0
#include "GuiCimDemoCatalog.h"

#include "GuiPaths.h"

#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QMap>
#include <QUrl>

#include <cmath>

namespace GuiCimDemoCatalog {
namespace {
const QMap<QString, Demo> &demos() {
  static const QMap<QString, Demo> value{
      {QStringLiteral("ieee9"),
       {QStringLiteral("IEEE 9-bus benchmark"),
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

QVariantList networkLibraryEntries() {
  QVariantList result;
  for (const QString &demoId :
       {QStringLiteral("ieee9"), QStringLiteral("ieee39"),
        QStringLiteral("ieee118")}) {
    const Demo *demo = find(demoId);
    if (!demo)
      continue;

    QVariantList previewBuses;
    QVariantList previewLines;
    const QString profilePath = GuiPaths::dataFile(demo->profileFile);
    QFile profile(profilePath);
    QFile cache(
        GuiPaths::dataFile(QStringLiteral("layout-cache/%1.json").arg(demoId)));
    if (profile.open(QIODevice::ReadOnly) && cache.open(QIODevice::ReadOnly)) {
      const QByteArray profileHash =
          QCryptographicHash::hash(profile.readAll(),
                                   QCryptographicHash::Sha256)
              .toHex();
      QJsonParseError error;
      const QJsonDocument document =
          QJsonDocument::fromJson(cache.readAll(), &error);
      const QVariantMap cached = document.object().toVariantMap();
      if (error.error == QJsonParseError::NoError &&
          cached.value(QStringLiteral("schemaVersion")).toInt() == 1 &&
          cached.value(QStringLiteral("profileSha256")).toByteArray() ==
              profileHash &&
          !cached.value(QStringLiteral("diagramRoutes")).toMap().isEmpty()) {
        previewBuses = cached.value(QStringLiteral("buses")).toList();
        const QVariantMap positions =
            cached.value(QStringLiteral("diagramPositions")).toMap();
        const QVariantMap routes =
            cached.value(QStringLiteral("diagramRoutes")).toMap();
        for (auto route = routes.cbegin(); route != routes.cend(); ++route) {
          QVariantList path = route.value().toList();
          const QString componentId =
              route.key().section(QLatin1Char('|'), 0, 0);
          const QVariantMap position = positions.value(componentId).toMap();
          if (path.size() < 2 || position.isEmpty())
            continue;
          path.push_back(QVariantMap{
              {QStringLiteral("x"), position.value(QStringLiteral("x"))},
              {QStringLiteral("y"), position.value(QStringLiteral("y"))}});
          previewLines.push_back(QVariantMap{{QStringLiteral("path"), path}});
        }
      }
    }

    result.push_back(QVariantMap{
        {QStringLiteral("id"), QStringLiteral("cim-demo-") + demoId},
        {QStringLiteral("templateId"), QStringLiteral("cim-import")},
        {QStringLiteral("cimDemoId"), demoId},
        {QStringLiteral("name"), demo->name},
        {QStringLiteral("category"), QStringLiteral("Examples")},
        {QStringLiteral("description"),
         demoId == QStringLiteral("ieee9")
             ? QStringLiteral("IEEE benchmark network with CIM dynamic models")
             : QStringLiteral("Built-in CGMES CIM reference network")},
        {QStringLiteral("path"), QString{}},
        {QStringLiteral("current"), false},
        {QStringLiteral("isCimDemo"), true},
        {QStringLiteral("busCount"), previewBuses.size()},
        {QStringLiteral("componentCount"), 0},
        {QStringLiteral("availableModes"),
         QStringList{QStringLiteral("PF"), QStringLiteral("SP"),
                     QStringLiteral("DP"), QStringLiteral("EMT")}},
        {QStringLiteral("validatedModes"), QStringList{}},
        {QStringLiteral("validationStatus"), QStringLiteral("Not run")},
        {QStringLiteral("previewBuses"), previewBuses},
        {QStringLiteral("previewLines"), previewLines},
        {QStringLiteral("previewTransformers"), QVariantList{}}});
  }

  // Keep the ENTSO-E conformity suite as individual importable archives. The
  // outer download is a collection of separate test cases (and loose
  // difference profiles), so exposing its ZIP files individually avoids
  // merging unrelated cases into one network.
  const QString suiteRoot = GuiPaths::dataFile(QStringLiteral(
      "cim-test-suites/ENTSOE_TestConfigurations_packageCASv2.0"));
  QDir root(suiteRoot);
  if (root.exists()) {
    QDirIterator iterator(suiteRoot, {QStringLiteral("*.zip")}, QDir::Files,
                          QDirIterator::Subdirectories);
    while (iterator.hasNext()) {
      const QFileInfo archive(iterator.next());
      const QString relativePath =
          QDir::fromNativeSeparators(root.relativeFilePath(archive.filePath()));
      const QString digest = QString::fromLatin1(
          QCryptographicHash::hash(relativePath.toUtf8(),
                                   QCryptographicHash::Sha256)
              .toHex()
              .left(16));
      const QString relativeDirectory =
          relativePath.contains(QLatin1Char('/'))
              ? relativePath.section(QLatin1Char('/'), 0, -2)
              : QStringLiteral("Root");
      result.push_back(QVariantMap{
          {QStringLiteral("id"), QStringLiteral("cim-test-") + digest},
          {QStringLiteral("templateId"), QStringLiteral("cim-import")},
          {QStringLiteral("name"), archive.completeBaseName()},
          {QStringLiteral("category"), QStringLiteral("CIM Test Archives")},
          {QStringLiteral("description"),
           QStringLiteral("%1 · ENTSO-E CGMES import fixture")
               .arg(relativeDirectory)},
          {QStringLiteral("path"), archive.filePath()},
          {QStringLiteral("fileUrl"), QUrl::fromLocalFile(archive.filePath())},
          {QStringLiteral("isCimTestArchive"), true},
          {QStringLiteral("current"), false},
          {QStringLiteral("busCount"), 0},
          {QStringLiteral("componentCount"), 0},
          {QStringLiteral("availableModes"), QStringList{}},
          {QStringLiteral("validatedModes"), QStringList{}},
          {QStringLiteral("validationStatus"), QStringLiteral("Not run")},
          {QStringLiteral("previewBuses"), QVariantList{}},
          {QStringLiteral("previewLines"), QVariantList{}},
          {QStringLiteral("previewTransformers"), QVariantList{}}});
    }
  }
  return result;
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
