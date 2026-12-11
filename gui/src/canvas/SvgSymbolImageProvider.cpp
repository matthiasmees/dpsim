#include "SvgSymbolImageProvider.h"
#include "GuiPaths.h"

#include <QBuffer>
#include <QColor>
#include <QDir>
#include <QFile>
#include <QImageReader>
#include <QMutexLocker>
#include <QUrlQuery>

#include <limits>

SvgSymbolImageProvider::SvgSymbolImageProvider()
    : QQuickImageProvider(QQuickImageProvider::Image),
      m_cache(16 * 1024 * 1024) {}

QImage SvgSymbolImageProvider::requestImage(const QString &id, QSize *size,
                                            const QSize &requestedSize) {
  const qsizetype queryPosition = id.indexOf(QLatin1Char('?'));
  const QString symbolName = id.left(queryPosition);
  const QUrlQuery query(queryPosition < 0 ? QString{}
                                          : id.mid(queryPosition + 1));
  const QColor tint(query.queryItemValue(QStringLiteral("tint")));
  static const QRegularExpression validName(QStringLiteral("^[a-z_-]+$"));
  if (!validName.match(symbolName).hasMatch() || !tint.isValid())
    return {};

  // Palette icons are requested at a much smaller size than canvas symbols.
  // Reusing the first raster for every later request made the canvas upscale
  // a tiny palette bitmap, which flattened the IEC symbols into dark dashes.
  const QString cacheKey =
      symbolName + QLatin1Char('|') + tint.name() + QLatin1Char('|') +
      QString::number(requestedSize.width()) + QLatin1Char('x') +
      QString::number(requestedSize.height());
  {
    QMutexLocker lock(&m_cacheMutex);
    const QImage *cached = m_cache.object(cacheKey);
    if (cached) {
      if (size)
        *size = cached->size();
      return *cached;
    }
  }

  const bool iecAsset = symbolName.startsWith(QStringLiteral("iec_"));
  const QString resourcePath =
      iecAsset ? QStringLiteral(":/qt/qml/DPsim/Gui/assets/%1.svg")
                     .arg(symbolName.mid(4))
               : QStringLiteral(":/qt/qml/DPsim/Gui/data/symbols/%1.svg")
                     .arg(symbolName);
  QFile svgFile(resourcePath);
  if (!svgFile.open(QIODevice::ReadOnly) && !iecAsset) {
    svgFile.setFileName(
        GuiPaths::dataFile(QStringLiteral("symbols/%1.svg").arg(symbolName)));
    if (!svgFile.open(QIODevice::ReadOnly))
      return {};
  }

  QString svg = QString::fromUtf8(svgFile.readAll());
  QByteArray svgBytes = svg.toUtf8();

  static const QRegularExpression viewBoxPattern(
      QStringLiteral("viewBox\\s*=\\s*[\"']([^\"']+)[\"']"));
  const QRegularExpressionMatch viewBoxMatch = viewBoxPattern.match(svg);
  const QStringList viewBoxValues =
      viewBoxMatch.hasMatch()
          ? viewBoxMatch.captured(1).split(
                QRegularExpression(QStringLiteral("[,\\s]+")),
                Qt::SkipEmptyParts)
          : QStringList{};
  double aspectRatio = 64.0 / 44.0;
  if (viewBoxValues.size() == 4) {
    bool widthOk = false;
    bool heightOk = false;
    const double viewWidth = viewBoxValues[2].toDouble(&widthOk);
    const double viewHeight = viewBoxValues[3].toDouble(&heightOk);
    if (widthOk && heightOk && viewWidth > 0.0 && viewHeight > 0.0)
      aspectRatio = viewWidth / viewHeight;
  }
  const QSize bounds =
      requestedSize.isValid() ? requestedSize : QSize(256, 256);
  int renderWidth = bounds.width();
  int renderHeight = bounds.height();
  if (static_cast<double>(renderWidth) / renderHeight > aspectRatio)
    renderWidth = qMax(1, qRound(renderHeight * aspectRatio));
  else
    renderHeight = qMax(1, qRound(renderWidth / aspectRatio));

  QBuffer buffer(&svgBytes);
  if (!buffer.open(QIODevice::ReadOnly))
    return {};
  QImageReader reader(&buffer, "svg");
  reader.setScaledSize(QSize(renderWidth, renderHeight));
  QImage image = reader.read();
  if (image.isNull())
    return {};

  // The supplied SVGs use a mixture of #000, #000000 and currentColor in
  // inline styles. Rewriting SVG text is brittle (and some SVG renderers
  // leave those strokes black), so tint the dark monochrome artwork directly.
  // Using luminance as well as the source alpha keeps white-filled shapes
  // transparent instead of turning them into solid blocks.
  image = image.convertToFormat(QImage::Format_ARGB32);
  for (int y = 0; y < image.height(); ++y) {
    auto *pixels = reinterpret_cast<QRgb *>(image.scanLine(y));
    for (int x = 0; x < image.width(); ++x) {
      const QRgb source = pixels[x];
      const int luminance = (54 * qRed(source) + 183 * qGreen(source) +
                             19 * qBlue(source) + 128) /
                            256;
      const int alpha = qAlpha(source) * (255 - luminance) / 255;
      pixels[x] = qRgba(tint.red(), tint.green(), tint.blue(), alpha);
    }
  }

  {
    QMutexLocker lock(&m_cacheMutex);
    const qsizetype imageCost =
        qMin<qsizetype>(image.sizeInBytes(), std::numeric_limits<int>::max());
    m_cache.insert(cacheKey, new QImage(image),
                   qMax(1, static_cast<int>(imageCost)));
  }
  if (size)
    *size = image.size();
  return image;
}
