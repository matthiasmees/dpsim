#include "PlotRenderCacheVerifier.h"

#include <QCoreApplication>
#include <QMetaObject>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTextStream>
#include <QVariant>

#include <cstdio>
#include <cstdlib>
#include <stdexcept>

#include <QtTest/QTest>

namespace {
QQuickItem *findVisualItem(QQuickItem *parent, const QString &objectName) {
  if (!parent)
    return nullptr;
  if (parent->objectName() == objectName)
    return parent;
  for (QQuickItem *child : parent->childItems())
    if (QQuickItem *match = findVisualItem(child, objectName))
      return match;
  return nullptr;
}
} // namespace

int verifyPlotRenderCache(QQuickWindow *window) {
  QQuickItem *plot =
      window ? findVisualItem(window->contentItem(),
                              QStringLiteral("compactPrimaryPlot"))
             : nullptr;
  QQuickItem *canvas =
      window ? findVisualItem(window->contentItem(),
                              QStringLiteral("compactPrimaryPlotCanvas"))
             : nullptr;
  if (!plot || !canvas)
    throw std::runtime_error("The compact primary plot was not created.");
  window->setWidth(1440);
  window->setHeight(900);
  QTest::qWait(100);
  QCoreApplication::processEvents();

  constexpr int sampleCount = 100000;
  QVariantList samples;
  samples.reserve(sampleCount);
  for (int index = 0; index < sampleCount; ++index)
    samples.push_back(0.5);
  samples[40000] = 9.0;
  samples[60000] = -4.0;
  QVariantList overlaySamples = samples;
  overlaySamples[50000] = 12.0;
  QVariantMap overlay{{QStringLiteral("name"), QStringLiteral("comparison")},
                      {QStringLiteral("values"), overlaySamples},
                      {QStringLiteral("color"), QStringLiteral("#d98b32")}};
  plot->setProperty("unit", QStringLiteral("test"));
  plot->setProperty("values", samples);
  plot->setProperty("overlays", QVariantList{overlay});
  QTest::qWait(50);
  QCoreApplication::processEvents();

  const QVariantList primaryEnvelope =
      plot->property("primaryEnvelope").toList();
  const QVariantList overlayEnvelopes =
      plot->property("overlayEnvelopes").toList();
  bool preservedPrimaryMinimum = false;
  bool preservedPrimaryMaximum = false;
  for (const QVariant &entry : primaryEnvelope) {
    const QVariantMap bucket = entry.toMap();
    preservedPrimaryMinimum |=
        bucket.value(QStringLiteral("minValue")).toDouble() == -4.0;
    preservedPrimaryMaximum |=
        bucket.value(QStringLiteral("maxValue")).toDouble() == 9.0;
  }
  bool preservedOverlayPeak = false;
  for (const QVariant &entry : overlayEnvelopes.value(0).toList())
    preservedOverlayPeak |=
        entry.toMap().value(QStringLiteral("maxValue")).toDouble() == 12.0;
  const double cachedLow = plot->property("cachedRangeLow").toDouble();
  const double cachedHigh = plot->property("cachedRangeHigh").toDouble();
  const int columns = plot->property("renderCacheColumns").toInt();
  const int generation = plot->property("renderCacheGeneration").toInt();
  plot->setProperty("hoverX", 120.0);
  if (!QMetaObject::invokeMethod(canvas, "requestPaint"))
    throw std::runtime_error("Could not request a plot hover repaint.");
  QCoreApplication::processEvents();
  const bool hoverDidNotRebuild =
      plot->property("renderCacheGeneration").toInt() == generation;
  plot->setProperty("xViewStart", 0.2);
  plot->setProperty("xViewEnd", 0.8);
  QCoreApplication::processEvents();
  const bool zoomRebuiltCache =
      plot->property("renderCacheGeneration").toInt() > generation;
  plot->setProperty("xViewStart", 0.4999);
  plot->setProperty("xViewEnd", 0.5001);
  QCoreApplication::processEvents();
  const QVariantList narrowEnvelope =
      plot->property("primaryEnvelope").toList();
  const int narrowLastColumn =
      narrowEnvelope.isEmpty()
          ? -1
          : narrowEnvelope.last()
                .toMap()
                .value(QStringLiteral("column"))
                .toInt();

  if (!preservedPrimaryMinimum || !preservedPrimaryMaximum ||
      !preservedOverlayPeak || cachedLow != -4.0 || cachedHigh != 12.0 ||
      columns <= 0 || primaryEnvelope.size() > columns ||
      !hoverDidNotRebuild || !zoomRebuiltCache ||
      narrowLastColumn < columns - 2) {
    QTextStream(stderr) << "Plot cache diagnostics: primary extrema="
                        << preservedPrimaryMinimum << '/'
                        << preservedPrimaryMaximum
                        << ", overlay peak=" << preservedOverlayPeak
                        << ", range=" << cachedLow << '/' << cachedHigh
                        << ", columns=" << columns
                        << ", primary envelope=" << primaryEnvelope.size()
                        << ", hover stable=" << hoverDidNotRebuild
                        << ", zoom rebuilt=" << zoomRebuiltCache
                        << ", narrow last column=" << narrowLastColumn << '\n';
    throw std::runtime_error(
        "Large-series plot cache did not preserve extrema or avoid pointer-"
        "move rescans.");
  }
  QTextStream(stdout)
      << "100,000-point plots preserve primary/overlay extrema, keep hover "
         "redraws cache-stable, and span the viewport when zoomed: passed\n";
  return EXIT_SUCCESS;
}
