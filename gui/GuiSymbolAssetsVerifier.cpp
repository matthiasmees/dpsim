// SPDX-License-Identifier: MPL-2.0

#include "GuiSymbolAssetsVerifier.h"

#include "GuiController.h"
#include "GuiQmlTestSupport.h"
#include "SvgSymbolImageProvider.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QMetaObject>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QSet>
#include <QTextStream>
#include <QTimer>
#include <QUrl>
#include <QWindow>
#ifdef DPSIM_GUI_ENABLE_QML_TESTS
#include <QtTest/QTest>
#endif

#include <algorithm>
#include <array>
#include <cmath>
#include <exception>
#include <functional>
#include <stdexcept>
#include <string>
#include <vector>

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

namespace GuiSymbolAssetsVerifier {
int run(QQmlApplicationEngine &engine, GuiController &controller,
        const QStringList &arguments) {
  if (arguments.contains(QStringLiteral("--verify-symbol-assets"))) {
    QObject *root = engine.rootObjects().first();
    QObject *viewportState =
        root->property("canvasViewportState").value<QObject *>();
    QObject *geometryState =
        root->property("canvasGeometryState").value<QObject *>();
    auto *symbolVerificationWindow = qobject_cast<QQuickWindow *>(root);
    if (symbolVerificationWindow) {
      symbolVerificationWindow->setVisibility(QWindow::Windowed);
      symbolVerificationWindow->resize(1440, 900);
      symbolVerificationWindow->show();
      QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    }
    controller.setSymbolStyle(QStringLiteral("IEC"));
    const auto waitForLayout = [&controller]() {
      if (!controller.layouting())
        return;
      QEventLoop layoutLoop;
      QObject::connect(&controller, &GuiController::layoutingChanged,
                       &layoutLoop, [&controller, &layoutLoop]() {
                         if (!controller.layouting())
                           layoutLoop.quit();
                       });
      QTimer::singleShot(30000, &layoutLoop, &QEventLoop::quit);
      layoutLoop.exec();
      if (controller.layouting())
        throw std::runtime_error("Timed out waiting for canvas auto-layout.");
      QCoreApplication::processEvents();
    };
    controller.setTemplateId(QStringLiteral("ieee39"));
    QCoreApplication::processEvents();
    waitForLayout();
    const double largeGlyphScale =
        root->property("canvasGlyphScale").toDouble();
    const bool largeView = root->property("largeNetworkViewCached").toBool();
    QObject *largeNetworkCanvas =
        root->findChild<QObject *>(QStringLiteral("networkCanvas"));
    const double overviewScale =
        largeNetworkCanvas
            ? largeNetworkCanvas->property("scaleFactor").toDouble()
            : 0.0;
    if (!largeView || overviewScale <= 0.0 ||
        largeGlyphScale * overviewScale < 0.14)
      throw std::runtime_error("Large-network IEC symbols must retain readable "
                               "screen size at the overview zoom.");
    if (!QMetaObject::invokeMethod(viewportState, "fitCanvasView"))
      throw std::runtime_error("Could not fit the large-network canvas view.");
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    QEventLoop canvasSettleLoop;
    QTimer::singleShot(200, &canvasSettleLoop, &QEventLoop::quit);
    canvasSettleLoop.exec();
    auto *viewport =
        root->findChild<QObject *>(QStringLiteral("canvasViewport"));
    const double contentWidth =
        viewport ? viewport->property("contentWidth").toDouble() : 0.0;
    const double contentHeight =
        viewport ? viewport->property("contentHeight").toDouble() : 0.0;
    const double viewportWidth =
        viewport ? viewport->property("width").toDouble() : 0.0;
    const double viewportHeight =
        viewport ? viewport->property("height").toDouble() : 0.0;
    const double contentX =
        viewport ? viewport->property("contentX").toDouble() : 0.0;
    const double contentY =
        viewport ? viewport->property("contentY").toDouble() : 0.0;
    const double expectedContentX =
        std::max(0.0, (contentWidth - viewportWidth) / 2.0);
    const double expectedContentY =
        std::max(0.0, (contentHeight - viewportHeight) / 2.0);
    if (!viewport || contentWidth <= 0.0 || contentHeight <= 0.0 ||
        std::abs(contentX - expectedContentX) > 2.0 ||
        std::abs(contentY - expectedContentY) > 2.0)
      throw std::runtime_error(
          QStringLiteral("Large-network auto-fit must center the canvas in "
                         "the visible viewport (content %1x%2, viewport "
                         "%3x%4, position %5x%6, expected %7x%8).")
              .arg(contentWidth)
              .arg(contentHeight)
              .arg(viewportWidth)
              .arg(viewportHeight)
              .arg(contentX)
              .arg(contentY)
              .arg(expectedContentX)
              .arg(expectedContentY)
              .toStdString());
#ifdef DPSIM_GUI_ENABLE_QML_TESTS
    auto *networkCanvas = findVisualItem(
        symbolVerificationWindow ? symbolVerificationWindow->contentItem()
                                 : nullptr,
        QStringLiteral("networkCanvas"));
    if (!networkCanvas)
      throw std::runtime_error("The live canvas item is missing.");
    const QVariantList buses =
        controller.configuration().value(QStringLiteral("buses")).toList();
    QVariantList overviewComponentBlocks;
    if (buses.isEmpty() ||
        !GuiQmlTestSupport::readNetworkDocumentSnapshot(
            root, "componentBlocksSnapshot", &overviewComponentBlocks) ||
        overviewComponentBlocks.isEmpty())
      throw std::runtime_error(
          "Could not inspect large-network symbols at low zoom.");
    const QString firstBusId =
        buses.first().toMap().value(QStringLiteral("id")).toString();
    const QString firstOverviewComponentId = overviewComponentBlocks.first()
                                                 .toMap()
                                                 .value(QStringLiteral("id"))
                                                 .toString();
    QQuickItem *lowZoomBusDelegate =
        findVisualItem(symbolVerificationWindow->contentItem(),
                       QStringLiteral("overviewBus-") + firstBusId);
    QQuickItem *lowZoomComponentDelegate = findVisualItem(
        symbolVerificationWindow->contentItem(),
        QStringLiteral("overviewComponent-") + firstOverviewComponentId);
    if (!lowZoomBusDelegate || !lowZoomComponentDelegate)
      throw std::runtime_error(
          "Large-network IEC delegates are missing from the low-zoom view.");
    int zoomOutSteps = 0;
    while (networkCanvas->property("scaleFactor").toDouble() >= 0.08 &&
           zoomOutSteps < 16) {
      if (!QMetaObject::invokeMethod(viewportState, "zoomCanvas",
                                     Q_ARG(QVariant, QVariant(1.0 / 1.2))))
        throw std::runtime_error("Could not zoom out to the compact canvas.");
      QCoreApplication::processEvents(QEventLoop::AllEvents, 25);
      ++zoomOutSteps;
    }
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    if (networkCanvas->property("scaleFactor").toDouble() >= 0.08 ||
        lowZoomBusDelegate->property("active").toBool() ||
        lowZoomComponentDelegate->property("active").toBool())
      throw std::runtime_error(
          "Detailed IEC delegates must be inactive below the 8% compact-"
          "rendering threshold.");
    int zoomSteps = 0;
    while (networkCanvas->property("scaleFactor").toDouble() < 0.08 &&
           zoomSteps < 12) {
      if (!QMetaObject::invokeMethod(viewportState, "zoomCanvas",
                                     Q_ARG(QVariant, QVariant(1.2))))
        throw std::runtime_error("Could not zoom into the symbol canvas.");
      QCoreApplication::processEvents(QEventLoop::AllEvents, 25);
      ++zoomSteps;
    }
    QTest::qWait(350);
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    if (networkCanvas->property("scaleFactor").toDouble() < 0.08)
      throw std::runtime_error(
          "Could not reach the canvas detail level that activates SVG tiles.");
    // Inspect the actual QML Image instances used by the visible canvas, not
    // only direct SVG-provider output. This catches broken image URLs and tint
    // queries that would otherwise make the canvas show black dashes or blanks.
    int qmlSymbolImages = 0;
    int qmlSymbolImageErrors = 0;
    int qmlOrientedAssetImages = 0;
    QStringList qmlSymbolImageErrorDetails;
    auto *window = symbolVerificationWindow;
    std::function<void(QQuickItem *)> inspectVisualTree;
    inspectVisualTree = [&](QQuickItem *item) {
      if (!item)
        return;
      const QString source = item->property("source").toUrl().toString();
      if (source.startsWith(QStringLiteral("image://dpsim-symbols/"))) {
        ++qmlSymbolImages;
        if (source.contains(QStringLiteral("/iec_")))
          ++qmlOrientedAssetImages;
        const int imageStatus = item->property("status").toInt();
        const bool hasTint = source.contains(QStringLiteral("?tint=%23"));
        if (imageStatus != 1 || !hasTint) {
          ++qmlSymbolImageErrors;
          qmlSymbolImageErrorDetails.push_back(
              QStringLiteral("%1 [status %2, tint %3]")
                  .arg(source)
                  .arg(imageStatus)
                  .arg(hasTint ? QStringLiteral("yes") : QStringLiteral("no")));
        }
      }
      for (QQuickItem *child : item->childItems())
        inspectVisualTree(child);
    };
    inspectVisualTree(window ? window->contentItem() : nullptr);
    // IEEE 39 renders 22 component SVG instances in the live canvas. Keep a
    // floor that catches a mostly blank canvas without tying the check to an
    // inflated count that is unrelated to the actual topology.
    if (qmlSymbolImages < 20 || qmlSymbolImageErrors != 0 ||
        qmlOrientedAssetImages < 10)
      throw std::runtime_error(
          QStringLiteral(
              "Live canvas QML loaded %1 SVG images (%3 supplied variants) "
              "with %2 missing, untinted, or failed images: %4")
              .arg(qmlSymbolImages)
              .arg(qmlSymbolImageErrors)
              .arg(qmlOrientedAssetImages)
              .arg(qmlSymbolImageErrorDetails.join(QStringLiteral("; ")))
              .toStdString());
    const QImage canvasCapture = window ? window->grabWindow() : QImage{};
    if (!window || canvasCapture.isNull() ||
        !canvasCapture.save(
            QDir(QDir::tempPath())
                .filePath(QStringLiteral("dpsim-symbol-verification.png"))))
      throw std::runtime_error(
          "Could not capture the live QML canvas for symbol inspection.");
    QTextStream(stdout) << "Live QML rendered " << qmlSymbolImages
                        << " tinted SVG images, including "
                        << qmlOrientedAssetImages
                        << " supplied variants; canvas capture saved for "
                           "visual inspection.\n";
#endif
    // Also exercise the regular (non-overview) canvas where the legacy card
    // remains in the QML tree for the non-IEC symbol style. IEC mode must hide
    // that card so only the IEC artwork and its ports remain visible.
    controller.setTemplateId(QStringLiteral("ieee9-pf"));
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    waitForLayout();
    QVariantList componentBlocks;
    if (!GuiQmlTestSupport::readNetworkDocumentSnapshot(
            root, "componentBlocksSnapshot", &componentBlocks))
      throw std::runtime_error("Could not inspect the regular IEC canvas.");
    if (componentBlocks.isEmpty())
      throw std::runtime_error("The regular IEC canvas has no components.");
    const QString firstComponentId =
        componentBlocks.first().toMap().value(QStringLiteral("id")).toString();
    const QQuickItem *legacyComponentCard = findVisualItem(
        symbolVerificationWindow->contentItem(),
        QStringLiteral("legacyComponentCard-") + firstComponentId);
    if (!legacyComponentCard || legacyComponentCard->isVisible())
      throw std::runtime_error(
          "Legacy component rectangles must be hidden in IEC mode.");
    const QVariantMap expectedSymbols{
        {QStringLiteral("PiLine"), QStringLiteral("line")},
        {QStringLiteral("emt-ph3-pi-line"), QStringLiteral("line")},
        {QStringLiteral("emt-ph3-resistor"), QStringLiteral("resistor")},
        {QStringLiteral("emt-ph3-capacitor"), QStringLiteral("capacitor")},
        {QStringLiteral("emt-ph3-inductor"), QStringLiteral("inductor")},
        {QStringLiteral("piecewise-linear-inductor"),
         QStringLiteral("inductor")},
        {QStringLiteral("emt-ph3-transformer"), QStringLiteral("transformer")},
        {QStringLiteral("network-injection"), QStringLiteral("source")},
        {QStringLiteral("controlled-current-source"), QStringLiteral("source")},
        {QStringLiteral("ssn-induction-motor"), QStringLiteral("motor")},
        {QStringLiteral("synchronous-generator"), QStringLiteral("generator")},
        {QStringLiteral("emt-ph3-pq-load"), QStringLiteral("load")},
        {QStringLiteral("gfm-inverter"), QStringLiteral("converter")},
        {QStringLiteral("unrecognized-component-kind"), QString{}}};
    for (auto it = expectedSymbols.cbegin(); it != expectedSymbols.cend();
         ++it) {
      QVariant result;
      const bool invoked = QMetaObject::invokeMethod(
          geometryState, "componentSymbolName", Q_RETURN_ARG(QVariant, result),
          Q_ARG(QVariant, QVariant(it.key())),
          Q_ARG(QVariant, QVariant(QString{})));
      if (!invoked || result.toString() != it.value().toString())
        throw std::runtime_error(("Wrong SVG for " + it.key().toStdString() +
                                  ": expected " +
                                  it.value().toString().toStdString() +
                                  ", got " + result.toString().toStdString())
                                     .c_str());
    }
    QVariant linearArtwork;
    if (!QMetaObject::invokeMethod(
            geometryState, "componentSymbolName",
            Q_RETURN_ARG(QVariant, linearArtwork),
            Q_ARG(QVariant, QVariant(QStringLiteral("linear-control"))),
            Q_ARG(QVariant, QVariant(QStringLiteral("Linear control")))) ||
        !linearArtwork.toString().isEmpty())
      throw std::runtime_error(
          "A component with 'linear' in its name must not be drawn as a line.");
    const QList<QVariantList> kindFirstSymbolCases{
        {QStringLiteral("line"), QStringLiteral("Generator line monitor"),
         QStringLiteral("line")},
        {QStringLiteral("transformer"), QStringLiteral("Line 12"),
         QStringLiteral("transformer")},
        {QStringLiteral("load"), QStringLiteral("Synchronous generator"),
         QStringLiteral("load")},
        {QStringLiteral("source"), QStringLiteral("Generator"),
         QStringLiteral("generator")}};
    for (const QVariantList &testCase : kindFirstSymbolCases) {
      QVariant actualArtwork;
      if (!QMetaObject::invokeMethod(geometryState, "componentSymbolName",
                                     Q_RETURN_ARG(QVariant, actualArtwork),
                                     Q_ARG(QVariant, testCase[0]),
                                     Q_ARG(QVariant, testCase[1])) ||
          actualArtwork.toString() != testCase[2].toString())
        throw std::runtime_error(
            ("Component kind " + testCase[0].toString().toStdString() +
             " must use " + testCase[2].toString().toStdString() +
             " artwork regardless of its display name.")
                .c_str());
    }
    QVariant cimGeneratorArtwork;
    if (!QMetaObject::invokeMethod(
            geometryState, "componentArtworkName",
            Q_RETURN_ARG(QVariant, cimGeneratorArtwork),
            Q_ARG(QVariant, QVariant(QStringLiteral("source"))),
            Q_ARG(QVariant, QVariant(QStringLiteral("Machine 1"))),
            Q_ARG(QVariant, QVariant(QStringLiteral("generator")))) ||
        cimGeneratorArtwork.toString() != QStringLiteral("generator"))
      throw std::runtime_error(
          "A CIM generator hint must select the generator artwork.");
    QVariant conflictingArtworkHint;
    if (!QMetaObject::invokeMethod(
            geometryState, "componentArtworkName",
            Q_RETURN_ARG(QVariant, conflictingArtworkHint),
            Q_ARG(QVariant, QVariant(QStringLiteral("transformer"))),
            Q_ARG(QVariant, QVariant(QStringLiteral("Line 12"))),
            Q_ARG(QVariant, QVariant(QStringLiteral("line")))) ||
        conflictingArtworkHint.toString() != QStringLiteral("transformer"))
      throw std::runtime_error(
          "An artwork hint must not replace a recognized component model.");
    QVariant generatorSymbol;
    if (!QMetaObject::invokeMethod(
            geometryState, "componentSymbolName",
            Q_RETURN_ARG(QVariant, generatorSymbol),
            Q_ARG(QVariant, QVariant(QStringLiteral("source"))),
            Q_ARG(QVariant, QVariant(QStringLiteral("Generator")))) ||
        generatorSymbol.toString() != QStringLiteral("generator"))
      throw std::runtime_error(
          "Benchmark generator blocks must use the generator SVG, not the "
          "generic source artwork.");
    QSet<QString> paletteSymbols;
    for (const QVariant &entry : controller.emt3Components()) {
      const QVariantMap descriptor = entry.toMap();
      const QString kind = descriptor.value(QStringLiteral("kind")).toString();
      const QString title =
          descriptor.value(QStringLiteral("title")).toString();
      const QString group =
          descriptor.value(QStringLiteral("group")).toString();
      const QString dpSsnModel =
          descriptor.value(QStringLiteral("dpSsnModel")).toString();
      const QString emtSsnModel =
          descriptor.value(QStringLiteral("emtSsnModel")).toString();
      QVariant symbolValue;
      if (!QMetaObject::invokeMethod(geometryState, "componentSymbolName",
                                     Q_RETURN_ARG(QVariant, symbolValue),
                                     Q_ARG(QVariant, kind),
                                     Q_ARG(QVariant, title)) ||
          symbolValue.toString().isEmpty())
        throw std::runtime_error(("The EMT palette component " +
                                  kind.toStdString() +
                                  " has no component-specific SVG artwork.")
                                     .c_str());
      const QString normalizedKind = kind.toLower();
      if ((normalizedKind == QStringLiteral("ssn-capacitor") &&
           dpSsnModel != QStringLiteral("DP::Ph3::SSN::Capacitor")) ||
          (normalizedKind == QStringLiteral("ssn-inductor") &&
           dpSsnModel != QStringLiteral("DP::Ph3::SSN::Inductor")) ||
          (normalizedKind == QStringLiteral("ssn-impedance-load") &&
           (dpSsnModel != QStringLiteral("DP::Ph3::SSN::ImpedanceLoad") ||
            emtSsnModel != QStringLiteral("EMT::Ph3::SSN::ImpedanceLoad"))) ||
          (normalizedKind == QStringLiteral("ssn-gfm") &&
           (dpSsnModel != QStringLiteral("DP::Ph3::SSN::GridFormingInverter") ||
            emtSsnModel != QStringLiteral("EMT::Ph3::SSN_GFM"))) ||
          (normalizedKind == QStringLiteral("vsi-state-space") &&
           (dpSsnModel !=
                QStringLiteral("DP::Ph3::AvVoltSourceInverterStateSpace") ||
            emtSsnModel !=
                QStringLiteral("EMT::Ph3::AvVoltSourceInverterStateSpace"))) ||
          (normalizedKind == QStringLiteral("ssn-induction-motor") &&
           (dpSsnModel != QStringLiteral("DP::Ph3::SSN::InductionMotor") ||
            emtSsnModel != QStringLiteral("EMT::Ph3::SSN_InductionMotor"))) ||
          (normalizedKind == QStringLiteral("ssn-pi-line") &&
           (dpSsnModel != QStringLiteral("DP::Ph3::SSN::PiLine") ||
            emtSsnModel != QStringLiteral("EMT::Ph3::SSN::PiLine"))) ||
          (normalizedKind == QStringLiteral("ssn-rlc") &&
           (dpSsnModel != QStringLiteral("DP::Ph3::SSN::Full_Serial_RLC") ||
            emtSsnModel != QStringLiteral("EMT::Ph3::SSN::Full_Serial_RLC"))))
        throw std::runtime_error(
            ("The model registry has an incorrect DP/EMT SSN mapping for " +
             kind.toStdString() + ".")
                .c_str());
      QString expectedSymbol;
      if (normalizedKind.contains(QStringLiteral("motor")))
        expectedSymbol = QStringLiteral("motor");
      else if (group == QStringLiteral("Network") ||
               group == QStringLiteral("DC"))
        expectedSymbol =
            normalizedKind.contains(QStringLiteral("line"))
                ? QStringLiteral("line")
            : normalizedKind.contains(QStringLiteral("transformer"))
                ? QStringLiteral("transformer")
            : normalizedKind.contains(QStringLiteral("switch"))
                ? QStringLiteral("switch")
            : normalizedKind.contains(QStringLiteral("load"))
                ? QStringLiteral("load")
            : normalizedKind.contains(QStringLiteral("resistor"))
                ? QStringLiteral("resistor")
            : normalizedKind.contains(QStringLiteral("capacitor"))
                ? QStringLiteral("capacitor")
            : normalizedKind.contains(QStringLiteral("inductor"))
                ? QStringLiteral("inductor")
            : normalizedKind.contains(QStringLiteral("converter")) ||
                    normalizedKind.contains(QStringLiteral("gfm")) ||
                    normalizedKind.contains(QStringLiteral("gfl"))
                ? QStringLiteral("converter")
                : QStringLiteral("source");
      else if (group == QStringLiteral("Sources"))
        expectedSymbol = QStringLiteral("source");
      else if (group == QStringLiteral("Generators"))
        expectedSymbol = QStringLiteral("generator");
      else if (group == QStringLiteral("Passives"))
        expectedSymbol = normalizedKind.contains(QStringLiteral("capacitor")) ||
                                 normalizedKind == QStringLiteral("shunt")
                             ? QStringLiteral("capacitor")
                         : normalizedKind.contains(QStringLiteral("inductor"))
                             ? QStringLiteral("inductor")
                             : QStringLiteral("resistor");
      else if (group == QStringLiteral("Loads"))
        expectedSymbol = QStringLiteral("load");
      else if (group == QStringLiteral("Lines"))
        expectedSymbol = QStringLiteral("line");
      else if (group == QStringLiteral("Switches"))
        expectedSymbol = QStringLiteral("switch");
      else if (group == QStringLiteral("Transformers"))
        expectedSymbol = QStringLiteral("transformer");
      else if (group == QStringLiteral("Converters"))
        expectedSymbol = QStringLiteral("converter");
      else if (group == QStringLiteral("SSN")) {
        expectedSymbol =
            normalizedKind.contains(QStringLiteral("generator"))
                ? QStringLiteral("generator")
            : normalizedKind.contains(QStringLiteral("motor"))
                ? QStringLiteral("motor")
            : normalizedKind.contains(QStringLiteral("transformer"))
                ? QStringLiteral("transformer")
            : normalizedKind.contains(QStringLiteral("line"))
                ? QStringLiteral("line")
            : normalizedKind.contains(QStringLiteral("capacitor"))
                ? QStringLiteral("capacitor")
            : normalizedKind.contains(QStringLiteral("inductor"))
                ? QStringLiteral("inductor")
            : normalizedKind.contains(QStringLiteral("load")) ||
                    normalizedKind.contains(QStringLiteral("impedance"))
                ? QStringLiteral("load")
            : normalizedKind.contains(QStringLiteral("rlc"))
                ? QStringLiteral("resistor")
                : QStringLiteral("converter");
      }
      if (symbolValue.toString() != expectedSymbol)
        throw std::runtime_error(
            ("The EMT palette component " + kind.toStdString() + " (" +
             title.toStdString() + ") must use " +
             expectedSymbol.toStdString() + " artwork, but resolves to " +
             symbolValue.toString().toStdString() + ".")
                .c_str());
      paletteSymbols.insert(symbolValue.toString());
    }
    QTextStream(stdout) << controller.emt3Components().size()
                        << " EMT palette components map across "
                        << paletteSymbols.size()
                        << " semantic SVG artwork types\n";
    // Exercise the symbols using the actual benchmark component blocks too.
    // This catches regressions where the component palette is correctly
    // mapped, but benchmark topology blocks all arrive with the same kind.
    const QStringList benchmarkIds{QStringLiteral("ieee9-pf"),
                                   QStringLiteral("ieee39"),
                                   QStringLiteral("ieee118")};
    for (const QString &benchmarkId : benchmarkIds) {
      controller.setTemplateId(benchmarkId);
      QCoreApplication::processEvents();
      waitForLayout();
      QVariantList blocks;
      if (!GuiQmlTestSupport::readNetworkDocumentSnapshot(
              root, "componentBlocksSnapshot", &blocks))
        throw std::runtime_error(
            "Could not read benchmark canvas component blocks.");
      QSet<QString> resolvedSymbols;
      QMap<QString, int> symbolsByKind;
      for (const QVariant &blockValue : blocks) {
        const QVariantMap block = blockValue.toMap();
        const QString kind = block.value(QStringLiteral("kind")).toString();
        const QString title = block.value(QStringLiteral("title")).toString();
        const QString symbolKind =
            block.value(QStringLiteral("symbolKind")).toString();
        if (symbolKind.isEmpty())
          throw std::runtime_error(
              (benchmarkId.toStdString() + " component " +
               block.value(QStringLiteral("id")).toString().toStdString() +
               " is missing its explicit artwork kind.")
                  .c_str());
        QVariant symbolValue;
        if (!QMetaObject::invokeMethod(geometryState, "componentArtworkName",
                                       Q_RETURN_ARG(QVariant, symbolValue),
                                       Q_ARG(QVariant, QVariant(kind)),
                                       Q_ARG(QVariant, QVariant(title)),
                                       Q_ARG(QVariant, QVariant(symbolKind))))
          throw std::runtime_error(
              ("Could not resolve canvas symbol for " + kind.toStdString())
                  .c_str());
        resolvedSymbols.insert(symbolValue.toString());
        symbolsByKind.insert(kind, symbolsByKind.value(kind) + 1);
        if (symbolValue.toString().isEmpty())
          throw std::runtime_error(
              (benchmarkId.toStdString() + " component " + kind.toStdString() +
               " (" + title.toStdString() + ") has no matching artwork.")
                  .c_str());
        if (symbolValue.toString() != symbolKind)
          throw std::runtime_error((benchmarkId.toStdString() + " component " +
                                    kind.toStdString() + " must render as " +
                                    symbolKind.toStdString() +
                                    " artwork, but resolves to " +
                                    symbolValue.toString().toStdString() + ".")
                                       .c_str());
      }
      if (resolvedSymbols.contains(QStringLiteral("line")) &&
          resolvedSymbols.size() == 1)
        throw std::runtime_error(
            (benchmarkId.toStdString() +
             " maps every component block to the line SVG.")
                .c_str());
      for (const QString &requiredKind :
           {QStringLiteral("line"), QStringLiteral("load"),
            QStringLiteral("transformer"), QStringLiteral("source")})
        if (symbolsByKind.value(requiredKind) == 0)
          throw std::runtime_error((benchmarkId.toStdString() + " is missing " +
                                    requiredKind.toStdString() +
                                    " blocks for symbol verification.")
                                       .c_str());
      QTextStream(stdout) << benchmarkId << ": " << blocks.size()
                          << " component blocks use "
                          << resolvedSymbols.values().join(QStringLiteral(", "))
                          << " SVG types\n";
    }
    const QStringList svgAssets{
        QStringLiteral("bus"),       QStringLiteral("capacitor"),
        QStringLiteral("converter"), QStringLiteral("generator"),
        QStringLiteral("inductor"),  QStringLiteral("line"),
        QStringLiteral("load"),      QStringLiteral("motor"),
        QStringLiteral("resistor"),  QStringLiteral("source"),
        QStringLiteral("switch"),    QStringLiteral("transformer")};
    SvgSymbolImageProvider tintedSymbols;
    const QString tintQuery = QStringLiteral("?tint=%23087e70");
    const QImage smallPaletteSymbol = tintedSymbols.requestImage(
        QStringLiteral("generator") + tintQuery, nullptr, QSize(16, 16));
    const QImage canvasGeneratorSymbol = tintedSymbols.requestImage(
        QStringLiteral("generator") + tintQuery, nullptr, QSize(176, 120));
    if (smallPaletteSymbol.isNull() || canvasGeneratorSymbol.isNull() ||
        canvasGeneratorSymbol.width() <= smallPaletteSymbol.width() * 4 ||
        canvasGeneratorSymbol.height() <= smallPaletteSymbol.height() * 4)
      throw std::runtime_error(
          "Canvas IEC symbols must be rasterized at canvas resolution, not "
          "reused from the small palette icon cache.");
    QSet<QByteArray> distinctArtwork;
    for (const QString &asset : svgAssets) {
      const QString assetPath =
          QStringLiteral(":/qt/qml/DPsim/Gui/data/symbols/%1.svg").arg(asset);
      if (!QFileInfo::exists(assetPath))
        throw std::runtime_error(
            ("The packaged " + asset.toStdString() +
             " SVG is missing from the application resources.")
                .c_str());
      if (asset == QStringLiteral("transformer")) {
        QFile transformerAsset(assetPath);
        if (!transformerAsset.open(QIODevice::ReadOnly) ||
            !transformerAsset.readAll().contains(
                QByteArrayLiteral("id=\"transformer-enclosure\"")))
          throw std::runtime_error(
              "The transformer SVG must retain its winding enclosure.");
      }
      QImageReader reader(assetPath);
      reader.setScaledSize(QSize(128, 88));
      const QImage rendered = reader.read();
      if (rendered.isNull())
        throw std::runtime_error(
            ("Qt cannot render the " + asset.toStdString() +
             " SVG asset: " + reader.errorString().toStdString())
                .c_str());
      bool containsArtwork = false;
      for (int y = 0; y < rendered.height() && !containsArtwork; ++y)
        for (int x = 0; x < rendered.width(); ++x)
          if (qAlpha(rendered.pixel(x, y)) != 0) {
            containsArtwork = true;
            break;
          }
      if (!containsArtwork)
        throw std::runtime_error(
            ("The " + asset.toStdString() + " SVG renders as empty.").c_str());
      const QImage tinted = tintedSymbols.requestImage(
          asset + QStringLiteral("?tint=%23087e70"), nullptr, QSize{});
      if (tinted.isNull())
        throw std::runtime_error(
            ("The " + asset.toStdString() + " tinted SVG did not render.")
                .c_str());
      const QColor expectedTint(QStringLiteral("#087e70"));
      bool containsTint = false;
      bool containsUntintedArtwork = false;
      for (int y = 0; y < tinted.height(); ++y)
        for (int x = 0; x < tinted.width(); ++x) {
          const QColor pixel = tinted.pixelColor(x, y);
          if (pixel.alpha() > 180 && pixel.red() == expectedTint.red() &&
              pixel.green() == expectedTint.green() &&
              pixel.blue() == expectedTint.blue()) {
            containsTint = true;
          }
          if (pixel.alpha() > 0 && (pixel.red() != expectedTint.red() ||
                                    pixel.green() != expectedTint.green() ||
                                    pixel.blue() != expectedTint.blue()))
            containsUntintedArtwork = true;
        }
      if (!containsTint)
        throw std::runtime_error(
            ("The " + asset.toStdString() +
             " SVG did not receive the requested theme tint.")
                .c_str());
      if (containsUntintedArtwork)
        throw std::runtime_error(
            ("The " + asset.toStdString() +
             " SVG contains strokes that were not recolored for the theme.")
                .c_str());
      QByteArray shape;
      shape.reserve(tinted.width() * tinted.height() + 24);
      shape.append(QByteArray::number(tinted.width()));
      shape.append('x');
      shape.append(QByteArray::number(tinted.height()));
      shape.append(':');
      for (int y = 0; y < tinted.height(); ++y)
        for (int x = 0; x < tinted.width(); ++x)
          shape.append(static_cast<char>(qAlpha(tinted.pixel(x, y))));
      distinctArtwork.insert(
          QCryptographicHash::hash(shape, QCryptographicHash::Sha256));
    }
    const QStringList orientedAssets{QStringLiteral("ac_source_horizontal"),
                                     QStringLiteral("ac_source_vertical"),
                                     QStringLiteral("busbar_horizontal"),
                                     QStringLiteral("busbar_vertical"),
                                     QStringLiteral("capacitor_horizontal"),
                                     QStringLiteral("capacitor_vertical"),
                                     QStringLiteral("converter_horizontal"),
                                     QStringLiteral("converter_vertical"),
                                     QStringLiteral("generator_horizontal"),
                                     QStringLiteral("generator_vertical"),
                                     QStringLiteral("inductor_horizontal"),
                                     QStringLiteral("inductor_vertical"),
                                     QStringLiteral("load_horizontal"),
                                     QStringLiteral("load_vertical"),
                                     QStringLiteral("pi_line_horizontal"),
                                     QStringLiteral("pi_line_vertical"),
                                     QStringLiteral("resistor_horizontal"),
                                     QStringLiteral("resistor_vertical"),
                                     QStringLiteral("transformer_horizontal"),
                                     QStringLiteral("transformer_vertical")};
    for (const QString &asset : orientedAssets) {
      const QString assetPath =
          QStringLiteral(":/qt/qml/DPsim/Gui/assets/%1.svg").arg(asset);
      QFile file(assetPath);
      if (!file.open(QIODevice::ReadOnly))
        throw std::runtime_error(
            ("The supplied oriented SVG asset is missing: " +
             asset.toStdString())
                .c_str());
      const QByteArray source = file.readAll();
      const bool piLine = asset.startsWith(QStringLiteral("pi_line_"));
      const bool vertical = asset.endsWith(QStringLiteral("_vertical"));
      const QByteArray expectedWidth =
          piLine
              ? (vertical ? QByteArrayLiteral("20") : QByteArrayLiteral("100"))
              : QByteArrayLiteral("100");
      const QByteArray expectedHeight =
          piLine
              ? (vertical ? QByteArrayLiteral("100") : QByteArrayLiteral("20"))
              : QByteArrayLiteral("100");
      const QByteArray expectedViewBox =
          piLine ? (vertical ? QByteArrayLiteral("viewBox=\"0 0 20 100\"")
                             : QByteArrayLiteral("viewBox=\"0 0 100 20\""))
                 : QByteArrayLiteral("viewBox=\"0 0 100 100\"");
      if (!source.contains(QByteArrayLiteral("width=\"") + expectedWidth +
                           QByteArrayLiteral("\"")) ||
          !source.contains(QByteArrayLiteral("height=\"") + expectedHeight +
                           QByteArrayLiteral("\"")) ||
          !source.contains(expectedViewBox))
        throw std::runtime_error(
            ("The " + asset.toStdString() +
             " SVG must retain its supplied orientation-specific viewBox.")
                .c_str());
      const QImage tinted = tintedSymbols.requestImage(
          QStringLiteral("iec_") + asset + QStringLiteral("?tint=%23087e70"),
          nullptr, QSize(100, 100));
      if (tinted.isNull())
        throw std::runtime_error(("Qt could not render/tint the supplied " +
                                  asset.toStdString() + " SVG.")
                                     .c_str());
      bool containsRequestedColor = false;
      for (int y = 0; y < tinted.height() && !containsRequestedColor; ++y)
        for (int x = 0; x < tinted.width(); ++x) {
          const QColor pixel = tinted.pixelColor(x, y);
          if (pixel.alpha() > 180 &&
              pixel == QColor(QStringLiteral("#087e70"))) {
            containsRequestedColor = true;
            break;
          }
        }
      if (!containsRequestedColor)
        throw std::runtime_error(
            ("The " + asset.toStdString() +
             " SVG did not receive the requested theme tint.")
                .c_str());
    }
    // Loads intentionally reuse the IEC resistor glyph; the remaining assets
    // must still keep distinct shapes to catch an accidental all-line mapping.
    if (distinctArtwork.size() < svgAssets.size() - 2)
      throw std::runtime_error(
          "Canvas SVG assets render as too few distinct shapes; component "
          "artwork may have collapsed to a generic line.");
    QTextStream(stdout)
        << "All " << svgAssets.size() << " legacy SVGs plus "
        << orientedAssets.size()
        << " supplied oriented assets render with requested tint; "
        << distinctArtwork.size()
        << " legacy shapes remain distinct (load/resistor share IEC "
           "artwork).\n";
    QTextStream(stdout) << "PiLine, passive, source, generator, transformer, "
                           "load, and converter "
                           "kinds map to their own SVG assets: passed\n";
    return EXIT_SUCCESS;
  }
  return EXIT_FAILURE;
}
} // namespace GuiSymbolAssetsVerifier
