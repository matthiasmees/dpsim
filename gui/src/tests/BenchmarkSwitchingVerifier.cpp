// SPDX-License-Identifier: MPL-2.0

#include "BenchmarkSwitchingVerifier.h"

#include "GuiController.h"
#include "GuiProjectStore.h"
#include "GuiQmlTestSupport.h"

#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QMetaObject>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QTextStream>
#include <QUrl>
#include <QVariant>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <thread>

int verifyBenchmarkSwitching(GuiController &controller,
                             QQmlApplicationEngine &engine) {
  const QString originalBenchmarkSymbolStyle = controller.symbolStyle();
  controller.setSymbolStyle(QStringLiteral("IEC"));
  auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
  QObject *geometryState =
      window ? window->property("canvasGeometryState").value<QObject *>()
             : nullptr;
  QObject *selectionState =
      window ? window->property("canvasSelectionState").value<QObject *>()
             : nullptr;
  QObject *networkDocumentState =
      window ? window->property("networkDocumentStateOwner").value<QObject *>()
             : nullptr;
  const double guiBlockSizeScale =
      window ? window->property("blockSizeScale").toDouble() : 1.0;
  QQuickItem *canvas =
      window ? GuiQmlTestSupport::findVisualItem(
                   window->contentItem(), QStringLiteral("networkCanvas"))
             : nullptr;
  QQuickItem *hitArea =
      window ? GuiQmlTestSupport::findVisualItem(
                   window->contentItem(), QStringLiteral("largeNetworkHitArea"))
             : nullptr;
  QObject *busRepeater =
      window
          ? window->findChild<QObject *>(QStringLiteral("networkBusRepeater"))
          : nullptr;
  QObject *componentRepeater =
      window ? window->findChild<QObject *>(
                   QStringLiteral("networkComponentRepeater"))
             : nullptr;
  QStringList failures;
  QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
  const QVariantMap terminalFixture{
      {QStringLiteral("kind"), QStringLiteral("line")},
      {QStringLiteral("terminalCount"), 2},
      {QStringLiteral("connections"),
       QVariantList{QStringLiteral("BUS1"), QStringLiteral("BUS4")}},
      {QStringLiteral("x"), 0.3},
      {QStringLiteral("y"), 0.3},
      {QStringLiteral("rotationDeg"), 0}};
  const auto terminalSide = [window, geometryState,
                             &terminalFixture](int terminal) {
    QVariant result;
    if (!window ||
        !QMetaObject::invokeMethod(
            geometryState, "componentPortSide", Q_RETURN_ARG(QVariant, result),
            Q_ARG(QVariant, QVariant::fromValue(terminalFixture)),
            Q_ARG(QVariant, terminal)))
      return -1;
    return result.toInt();
  };
  const int terminalZeroSide = terminalSide(0);
  const int terminalOneSide = terminalSide(1);
  QVariantMap rotatedTerminalFixture = terminalFixture;
  rotatedTerminalFixture.insert(QStringLiteral("rotationDeg"), 90);
  QVariant rotatedTerminalZero, rotatedTerminalOne;
  const bool rotationQueriesWorked =
      window &&
      QMetaObject::invokeMethod(
          geometryState, "componentPortSide",
          Q_RETURN_ARG(QVariant, rotatedTerminalZero),
          Q_ARG(QVariant, QVariant::fromValue(rotatedTerminalFixture)),
          Q_ARG(QVariant, 0)) &&
      QMetaObject::invokeMethod(
          geometryState, "componentPortSide",
          Q_RETURN_ARG(QVariant, rotatedTerminalOne),
          Q_ARG(QVariant, QVariant::fromValue(rotatedTerminalFixture)),
          Q_ARG(QVariant, 1));
  const int oppositeSides[] = {1, 0, 3, 2};
  const int rotatedSides[] = {2, 3, 1, 0};
  const int testRotations[] = {0, 90, 180, 270, 360, -90};
  const int expectedRotationSteps[] = {0, 1, 2, 3, 0, 3};
  bool sharedRotationRulesCorrect = true;
  for (int rotationIndex = 0; rotationIndex < 6; ++rotationIndex) {
    const int rotation = testRotations[rotationIndex];
    const int steps = expectedRotationSteps[rotationIndex];
    sharedRotationRulesCorrect = sharedRotationRulesCorrect &&
                                 controller.rotationSteps(rotation) == steps;
    QVariantMap busFixture{{QStringLiteral("rotationDeg"), rotation}};
    QVariant qmlSteps;
    sharedRotationRulesCorrect =
        sharedRotationRulesCorrect && window &&
        QMetaObject::invokeMethod(
            geometryState, "busRotationSteps", Q_RETURN_ARG(QVariant, qmlSteps),
            Q_ARG(QVariant, QVariant::fromValue(busFixture))) &&
        qmlSteps.toInt() == steps;
    for (int side = 0; side < 4; ++side) {
      int expectedSide = side;
      for (int step = 0; step < steps; ++step)
        expectedSide = rotatedSides[expectedSide];
      QVariant qmlSide;
      sharedRotationRulesCorrect =
          sharedRotationRulesCorrect &&
          controller.rotatePortSide(side, rotation) == expectedSide &&
          QMetaObject::invokeMethod(
              geometryState, "rotatePortSide", Q_RETURN_ARG(QVariant, qmlSide),
              Q_ARG(QVariant, side), Q_ARG(QVariant, rotation)) &&
          qmlSide.toInt() == expectedSide &&
          controller.componentPortsAreVertical(false, rotation) ==
              (steps % 2 != 0) &&
          controller.componentPortsAreVertical(true, rotation) ==
              (steps % 2 == 0);
    }
  }
  if (!sharedRotationRulesCorrect)
    failures.push_back(QStringLiteral("Shared C++/QML rotation and port-side "
                                      "rules disagree for quarter turns."));
  const bool validTerminalSides = terminalZeroSide >= 0 &&
                                  terminalZeroSide < 4 &&
                                  terminalOneSide >= 0 && terminalOneSide < 4;
  const bool opposingTerminalSides =
      validTerminalSides && terminalOneSide == oppositeSides[terminalZeroSide];
  const bool rotationPreservesTerminalIdentity =
      validTerminalSides && rotationQueriesWorked &&
      rotatedTerminalZero.toInt() == rotatedSides[terminalZeroSide] &&
      rotatedTerminalOne.toInt() == rotatedSides[terminalOneSide];
  const auto busPortsForRotation = [window, geometryState](int rotation) {
    const QVariantMap fixture{{QStringLiteral("id"), QStringLiteral("testBus")},
                              {QStringLiteral("x"), 0.5},
                              {QStringLiteral("y"), 0.5},
                              {QStringLiteral("rotationDeg"), rotation}};
    QVariant result;
    if (!window ||
        !QMetaObject::invokeMethod(
            geometryState, "busPortIndices", Q_RETURN_ARG(QVariant, result),
            Q_ARG(QVariant, QVariant::fromValue(fixture))))
      return QVariantList{};
    return result.toList();
  };
  const auto busPortSideFor = [window, geometryState](int rotation, double x,
                                                      double y) {
    const QVariantMap fixture{{QStringLiteral("id"), QStringLiteral("testBus")},
                              {QStringLiteral("x"), 0.5},
                              {QStringLiteral("y"), 0.5},
                              {QStringLiteral("rotationDeg"), rotation}};
    QVariant result;
    if (!window ||
        !QMetaObject::invokeMethod(
            geometryState, "busPortSide", Q_RETURN_ARG(QVariant, result),
            Q_ARG(QVariant, QVariant::fromValue(fixture)), Q_ARG(QVariant, x),
            Q_ARG(QVariant, y)))
      return -1;
    return result.toInt();
  };
  const auto busPortOffsetFor = [window, geometryState](int rotation,
                                                        int side) {
    const QVariantMap fixture{{QStringLiteral("id"), QStringLiteral("testBus")},
                              {QStringLiteral("rotationDeg"), rotation}};
    QVariant result;
    if (!window ||
        !QMetaObject::invokeMethod(
            geometryState, "busPortOffset", Q_RETURN_ARG(QVariant, result),
            Q_ARG(QVariant, QVariant::fromValue(fixture)),
            Q_ARG(QVariant, side), Q_ARG(QVariant, 1.0)))
      return QPointF{};
    return result.toPointF();
  };
  const auto busSymbolForRotation = [window, geometryState](int rotation) {
    const QVariantMap fixture{{QStringLiteral("id"), QStringLiteral("testBus")},
                              {QStringLiteral("rotationDeg"), rotation}};
    QVariant result;
    if (!window ||
        !QMetaObject::invokeMethod(
            geometryState, "busSymbolUrl", Q_RETURN_ARG(QVariant, result),
            Q_ARG(QVariant, QVariant::fromValue(fixture))))
      return QString{};
    return result.toString();
  };
  const auto busConnectionBendFor = [window, geometryState](int rotation,
                                                            QPointF busPoint,
                                                            QPointF nextPoint) {
    const QVariantMap fixture{{QStringLiteral("id"), QStringLiteral("testBus")},
                              {QStringLiteral("rotationDeg"), rotation}};
    QVariant result;
    if (!window ||
        !QMetaObject::invokeMethod(
            geometryState, "busConnectionBend", Q_RETURN_ARG(QVariant, result),
            Q_ARG(QVariant, QVariant::fromValue(fixture)),
            Q_ARG(QVariant, QVariant::fromValue(busPoint)),
            Q_ARG(QVariant, QVariant::fromValue(nextPoint))))
      return QPointF{};
    return result.toPointF();
  };
  const bool busApproachIsPerpendicularAndCentered =
      busConnectionBendFor(0, QPointF(100.0, 104.0), QPointF(132.0, 250.0)) ==
          QPointF(100.0, 250.0) &&
      busConnectionBendFor(90, QPointF(104.0, 100.0), QPointF(250.0, 132.0)) ==
          QPointF(250.0, 100.0);
  const bool longSideBusPortsCorrect =
      busPortsForRotation(0) == QVariantList{2, 3} &&
      busPortsForRotation(90) == QVariantList{0, 1} &&
      busPortsForRotation(180) == QVariantList{2, 3} &&
      busPortsForRotation(270) == QVariantList{0, 1} &&
      busPortSideFor(0, 0.5, 0.4) == 2 && busPortSideFor(0, 0.5, 0.6) == 3 &&
      busPortSideFor(90, 0.4, 0.5) == 0 && busPortSideFor(90, 0.6, 0.5) == 1 &&
      busPortOffsetFor(0, 2) == QPointF(0.0, -4.0 * guiBlockSizeScale) &&
      busPortOffsetFor(0, 3) == QPointF(0.0, 4.0 * guiBlockSizeScale) &&
      busPortOffsetFor(90, 0) == QPointF(-4.0 * guiBlockSizeScale, 0.0) &&
      busPortOffsetFor(90, 1) == QPointF(4.0 * guiBlockSizeScale, 0.0) &&
      busSymbolForRotation(0) == QStringLiteral("iec_busbar_vertical") &&
      busSymbolForRotation(90) == QStringLiteral("iec_busbar_horizontal") &&
      busApproachIsPerpendicularAndCentered;
  if (!longSideBusPortsCorrect)
    failures.push_back(QStringLiteral(
        "IEC bus ports must attach at the long-side midpoint and rotate "
        "with the busbar (top/bottom for horizontal, left/right for "
        "vertical)."));
  controller.setTemplateId(QStringLiteral("ieee9-pf"));
  QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
  const QVariantMap portTestConfiguration = controller.configuration();
  const QVariantList configuredBuses =
      controller.templateId() == QStringLiteral("ieee9-pf")
          ? portTestConfiguration.value(QStringLiteral("layoutBuses")).toList()
          : portTestConfiguration.value(QStringLiteral("buses")).toList();
  const auto oneTerminalPortFor = [window,
                                   geometryState](const QVariantMap &fixture) {
    QVariant result;
    if (!window ||
        !QMetaObject::invokeMethod(
            geometryState, "onePortSide", Q_RETURN_ARG(QVariant, result),
            Q_ARG(QVariant, QVariant::fromValue(fixture))))
      return -1;
    return result.toInt();
  };
  const auto renderedComponentPortFor = [window, geometryState](
                                            const QVariantMap &fixture) {
    QVariant result;
    if (!window ||
        !QMetaObject::invokeMethod(
            geometryState, "componentPortSide", Q_RETURN_ARG(QVariant, result),
            Q_ARG(QVariant, QVariant::fromValue(fixture)), Q_ARG(QVariant, 0)))
      return -1;
    return result.toInt();
  };
  const auto oneTerminalSymbolFor = [window, geometryState](
                                        const QVariantMap &fixture) {
    QVariant result;
    if (!window ||
        !QMetaObject::invokeMethod(
            geometryState, "componentSymbolUrl", Q_RETURN_ARG(QVariant, result),
            Q_ARG(QVariant, fixture.value(QStringLiteral("kind"))),
            Q_ARG(QVariant, QString{}),
            Q_ARG(QVariant, fixture.value(QStringLiteral("symbolKind"))),
            Q_ARG(QVariant, 0), Q_ARG(QVariant, QVariant::fromValue(fixture))))
      return QString{};
    return result.toString();
  };
  QVariantMap oneTerminalPortFixture{
      {QStringLiteral("kind"), QStringLiteral("source")},
      {QStringLiteral("symbolKind"), QStringLiteral("generator")},
      {QStringLiteral("terminalCount"), 1},
      {QStringLiteral("rotationDeg"), 0}};
  bool oneTerminalPortsFaceBus = !configuredBuses.isEmpty();
  bool oneTerminalRotationWorks = false;
  QStringList oneTerminalPortDiagnostics;
  if (oneTerminalPortsFaceBus) {
    const QString busId =
        configuredBuses.first().toMap().value(QStringLiteral("id")).toString();
    QVariant liveBusValue;
    const bool liveBusFound =
        networkDocumentState &&
        QMetaObject::invokeMethod(networkDocumentState, "findBus",
                                  Q_RETURN_ARG(QVariant, liveBusValue),
                                  Q_ARG(QVariant, busId));
    const QVariantMap bus = liveBusValue.toMap();
    const double busX = bus.value(QStringLiteral("x")).toDouble();
    const double busY = bus.value(QStringLiteral("y")).toDouble();
    oneTerminalPortsFaceBus = liveBusFound && !bus.isEmpty();
    oneTerminalPortFixture.insert(QStringLiteral("bus"), busId);
    auto checkOneTerminalPort = [&](const double blockX, const double blockY,
                                    const int side, const QString &asset) {
      oneTerminalPortFixture.insert(QStringLiteral("x"), blockX);
      oneTerminalPortFixture.insert(QStringLiteral("y"), blockY);
      const int actualSide = oneTerminalPortFor(oneTerminalPortFixture);
      const int renderedSide = renderedComponentPortFor(oneTerminalPortFixture);
      const QString actualAsset = oneTerminalSymbolFor(oneTerminalPortFixture);
      oneTerminalPortDiagnostics.push_back(
          QStringLiteral("expected %1/%2, got %3/%4 (renderer side %5)")
              .arg(side)
              .arg(asset)
              .arg(actualSide)
              .arg(actualAsset)
              .arg(renderedSide));
      return actualSide == side && renderedSide == side && actualAsset == asset;
    };
    oneTerminalPortsFaceBus =
        checkOneTerminalPort(busX + 0.1, busY, 0,
                             QStringLiteral("iec_generator_horizontal")) &&
        checkOneTerminalPort(busX - 0.1, busY, 1,
                             QStringLiteral("iec_generator_horizontal")) &&
        checkOneTerminalPort(busX, busY + 0.1, 2,
                             QStringLiteral("iec_generator_vertical")) &&
        checkOneTerminalPort(busX, busY - 0.1, 3,
                             QStringLiteral("iec_generator_vertical"));
    oneTerminalPortFixture.insert(QStringLiteral("rotationDeg"), 90);
    oneTerminalRotationWorks = checkOneTerminalPort(
        busX - 0.1, busY, 3, QStringLiteral("iec_generator_vertical"));
    oneTerminalPortFixture.insert(QStringLiteral("rotationDeg"), 180);
    oneTerminalRotationWorks =
        checkOneTerminalPort(busX - 0.1, busY, 0,
                             QStringLiteral("iec_generator_horizontal")) &&
        oneTerminalRotationWorks;
    oneTerminalPortFixture.insert(QStringLiteral("rotationDeg"), 270);
    oneTerminalRotationWorks =
        checkOneTerminalPort(busX - 0.1, busY, 2,
                             QStringLiteral("iec_generator_vertical")) &&
        oneTerminalRotationWorks;
  }
  if (!oneTerminalPortsFaceBus)
    failures.push_back(
        QStringLiteral(
            "IEC one-terminal source/generator ports must face their bus and "
            "use the matching horizontal or vertical artwork, so cables end "
            "at "
            "the glyph edge instead of crossing the symbol. Bus fixtures=%1; "
            "%2")
            .arg(configuredBuses.size())
            .arg(oneTerminalPortDiagnostics.join(QStringLiteral("; "))));
  if (!oneTerminalRotationWorks)
    failures.push_back(QStringLiteral(
        "A quarter-turn must rotate an IEC one-terminal source symbol and "
        "its rendered port together."));
  const auto symbolSide = [window, geometryState](const QString &kind,
                                                  int rotation, int terminal) {
    QVariantMap fixture{{QStringLiteral("kind"), kind},
                        {QStringLiteral("terminalCount"), 2},
                        {QStringLiteral("x"), 0.3},
                        {QStringLiteral("y"), 0.3},
                        {QStringLiteral("rotationDeg"), rotation}};
    QVariant result;
    if (!window ||
        !QMetaObject::invokeMethod(
            geometryState, "componentPortSide", Q_RETURN_ARG(QVariant, result),
            Q_ARG(QVariant, QVariant::fromValue(fixture)),
            Q_ARG(QVariant, terminal)))
      return -1;
    return result.toInt();
  };
  const auto symbolBoxDimension =
      [window, geometryState](const QString &kind, const QString &dimension,
                              int rotation) {
        const QVariantMap fixture{{QStringLiteral("kind"), kind},
                                  {QStringLiteral("rotationDeg"), rotation}};
        QVariant result;
        if (!window || !QMetaObject::invokeMethod(
                           geometryState, dimension.toUtf8().constData(),
                           Q_RETURN_ARG(QVariant, result),
                           Q_ARG(QVariant, QVariant::fromValue(fixture))))
          return -1.0;
        return result.toDouble();
      };
  const auto symbolUrlFor = [window, geometryState](const QString &kind,
                                                    int rotation) {
    QVariant result;
    if (!window || !QMetaObject::invokeMethod(
                       geometryState, "componentSymbolUrl",
                       Q_RETURN_ARG(QVariant, result), Q_ARG(QVariant, kind),
                       Q_ARG(QVariant, QString{}), Q_ARG(QVariant, QString{}),
                       Q_ARG(QVariant, rotation), Q_ARG(QVariant, QVariant{})))
      return QString{};
    return result.toString();
  };
  const auto symbolRotationFor = [window, geometryState](const QString &kind,
                                                         int rotation) {
    QVariant result;
    if (!window || !QMetaObject::invokeMethod(
                       geometryState, "componentSymbolRotation",
                       Q_RETURN_ARG(QVariant, result), Q_ARG(QVariant, kind),
                       Q_ARG(QVariant, QString{}), Q_ARG(QVariant, QString{}),
                       Q_ARG(QVariant, rotation)))
      return -1.0;
    return result.toDouble();
  };
  const auto symbolPortOffset = [window, geometryState,
                                 &symbolSide](const QString &kind, int rotation,
                                              int terminal, int forcedSide = -1,
                                              double additionalScale = 1.0) {
    const QVariantMap fixture{{QStringLiteral("kind"), kind},
                              {QStringLiteral("terminalCount"), 2},
                              {QStringLiteral("x"), 0.5},
                              {QStringLiteral("y"), 0.5},
                              {QStringLiteral("rotationDeg"), rotation}};
    QVariant result;
    const int side =
        forcedSide >= 0 ? forcedSide : symbolSide(kind, rotation, terminal);
    if (!window || !QMetaObject::invokeMethod(
                       geometryState, "componentPortOffset",
                       Q_RETURN_ARG(QVariant, result),
                       Q_ARG(QVariant, QVariant::fromValue(fixture)),
                       Q_ARG(QVariant, terminal),
                       Q_ARG(QVariant, additionalScale), Q_ARG(QVariant, side)))
      return QPointF(0.0, 0.0);
    return result.toPointF();
  };
  const double transformerGlyphWidth = symbolBoxDimension(
      QStringLiteral("transformer"), QStringLiteral("componentGlyphWidth"), 0);
  const double transformerGlyphHeight = symbolBoxDimension(
      QStringLiteral("transformer"), QStringLiteral("componentGlyphHeight"), 0);
  const double rotatedTransformerWidth = symbolBoxDimension(
      QStringLiteral("transformer"), QStringLiteral("componentGlyphWidth"), 90);
  const double rotatedTransformerHeight =
      symbolBoxDimension(QStringLiteral("transformer"),
                         QStringLiteral("componentGlyphHeight"), 90);
  const double piLineHorizontalWidth = symbolBoxDimension(
      QStringLiteral("line"), QStringLiteral("componentGlyphWidth"), 0);
  const double piLineHorizontalHeight = symbolBoxDimension(
      QStringLiteral("line"), QStringLiteral("componentGlyphHeight"), 0);
  const double piLineVerticalWidth = symbolBoxDimension(
      QStringLiteral("line"), QStringLiteral("componentGlyphWidth"), 90);
  const double piLineVerticalHeight = symbolBoxDimension(
      QStringLiteral("line"), QStringLiteral("componentGlyphHeight"), 90);
  const QPointF horizontalTransformerPort =
      symbolPortOffset(QStringLiteral("transformer"), 0, 0);
  const QPointF verticalTransformerPort =
      symbolPortOffset(QStringLiteral("transformer"), 90, 0);
  controller.setSymbolStyle(QStringLiteral("Rectangle"));
  QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
  bool rectanglePortOffsetsUseSharedGeometry = true;
  for (const int rotation : {0, 90, 180, 270}) {
    for (int side = 0; side < 4; ++side) {
      const QPointF qmlOffset = symbolPortOffset(QStringLiteral("transformer"),
                                                 rotation, 0, side, 1.25);
      const QPointF cppOffset =
          controller.componentPortOffset(false, false, rotation, side, 1.25);
      rectanglePortOffsetsUseSharedGeometry =
          rectanglePortOffsetsUseSharedGeometry &&
          std::abs(qmlOffset.x() - cppOffset.x()) < 1e-9 &&
          std::abs(qmlOffset.y() - cppOffset.y()) < 1e-9;
    }
  }
  controller.setSymbolStyle(QStringLiteral("IEC"));
  QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
  const bool symbolAxesCorrect =
      symbolUrlFor(QStringLiteral("resistor"), 0) ==
          QStringLiteral("iec_resistor_horizontal") &&
      symbolUrlFor(QStringLiteral("resistor"), 90) ==
          QStringLiteral("iec_resistor_vertical") &&
      symbolUrlFor(QStringLiteral("generator"), 0) ==
          QStringLiteral("iec_generator_vertical") &&
      symbolUrlFor(QStringLiteral("generator"), 90) ==
          QStringLiteral("iec_generator_horizontal") &&
      symbolUrlFor(QStringLiteral("transformer"), 0) ==
          QStringLiteral("iec_transformer_horizontal") &&
      symbolUrlFor(QStringLiteral("transformer"), 90) ==
          QStringLiteral("iec_transformer_vertical") &&
      symbolUrlFor(QStringLiteral("transformer"), 180) ==
          QStringLiteral("iec_transformer_horizontal") &&
      symbolUrlFor(QStringLiteral("transformer"), 270) ==
          QStringLiteral("iec_transformer_vertical") &&
      symbolRotationFor(QStringLiteral("transformer"), 0) == 0.0 &&
      symbolRotationFor(QStringLiteral("transformer"), 90) == 0.0 &&
      symbolRotationFor(QStringLiteral("transformer"), 180) == 180.0 &&
      symbolRotationFor(QStringLiteral("transformer"), 270) == 180.0 &&
      symbolRotationFor(QStringLiteral("converter"), 0) == 0.0 &&
      symbolRotationFor(QStringLiteral("converter"), 90) == 0.0 &&
      symbolRotationFor(QStringLiteral("converter"), 180) == 180.0 &&
      symbolRotationFor(QStringLiteral("converter"), 270) == 180.0 &&
      symbolRotationFor(QStringLiteral("source"), 180) == 0.0 &&
      symbolUrlFor(QStringLiteral("line"), 0) ==
          QStringLiteral("iec_pi_line_horizontal") &&
      symbolUrlFor(QStringLiteral("line"), 90) ==
          QStringLiteral("iec_pi_line_vertical") &&
      symbolSide(QStringLiteral("resistor"), 0, 0) == 0 &&
      symbolSide(QStringLiteral("resistor"), 0, 1) == 1 &&
      symbolSide(QStringLiteral("load"), 0, 0) == 0 &&
      symbolSide(QStringLiteral("load"), 0, 1) == 1 &&
      symbolSide(QStringLiteral("resistor"), 90, 0) == 2 &&
      symbolSide(QStringLiteral("resistor"), 90, 1) == 3 &&
      symbolSide(QStringLiteral("transformer"), 0, 0) == 0 &&
      symbolSide(QStringLiteral("transformer"), 0, 1) == 1 &&
      symbolSide(QStringLiteral("transformer"), 90, 0) == 2 &&
      symbolSide(QStringLiteral("transformer"), 90, 1) == 3 &&
      symbolSide(QStringLiteral("line"), 0, 0) == 0 &&
      symbolSide(QStringLiteral("line"), 0, 1) == 1 &&
      symbolSide(QStringLiteral("line"), 90, 0) == 2 &&
      symbolSide(QStringLiteral("line"), 90, 1) == 3 &&
      std::abs(transformerGlyphWidth - 100.0 * guiBlockSizeScale) < 1e-9 &&
      std::abs(transformerGlyphHeight - 100.0 * guiBlockSizeScale) < 1e-9 &&
      std::abs(rotatedTransformerWidth - transformerGlyphHeight) < 1e-9 &&
      std::abs(rotatedTransformerHeight - transformerGlyphWidth) < 1e-9 &&
      std::abs(piLineHorizontalWidth - 100.0 * guiBlockSizeScale) < 1e-9 &&
      std::abs(piLineHorizontalHeight - 20.0 * guiBlockSizeScale) < 1e-9 &&
      std::abs(piLineVerticalWidth - 20.0 * guiBlockSizeScale) < 1e-9 &&
      std::abs(piLineVerticalHeight - 100.0 * guiBlockSizeScale) < 1e-9 &&
      horizontalTransformerPort.x() < 0.0 &&
      std::abs(horizontalTransformerPort.x() + 50.0 * guiBlockSizeScale) <
          1e-9 &&
      std::abs(horizontalTransformerPort.y()) < 1e-9 &&
      std::abs(verticalTransformerPort.x()) < 1e-9 &&
      std::abs(verticalTransformerPort.y() + 50.0 * guiBlockSizeScale) < 1e-9 &&
      rectanglePortOffsetsUseSharedGeometry &&
      symbolSide(QStringLiteral("generator"), 0, 0) == 2 &&
      symbolSide(QStringLiteral("generator"), 0, 1) == 3 &&
      symbolSide(QStringLiteral("generator"), 90, 0) == 1 &&
      symbolSide(QStringLiteral("generator"), 90, 1) == 0 &&
      symbolSide(QStringLiteral("resistor"), 180, 0) == 1 &&
      symbolSide(QStringLiteral("resistor"), 180, 1) == 0 &&
      symbolSide(QStringLiteral("resistor"), 270, 0) == 3 &&
      symbolSide(QStringLiteral("resistor"), 270, 1) == 2 &&
      symbolSide(QStringLiteral("generator"), 180, 0) == 3 &&
      symbolSide(QStringLiteral("generator"), 180, 1) == 2 &&
      symbolSide(QStringLiteral("generator"), 270, 0) == 0 &&
      symbolSide(QStringLiteral("generator"), 270, 1) == 1;
  if (!symbolAxesCorrect) {
    const auto axisDiagnostic = [&](const QString &kind) {
      return QStringLiteral("%1 assets=%2/%3, sides=%4/%5,%6/%7")
          .arg(kind)
          .arg(symbolUrlFor(kind, 0), symbolUrlFor(kind, 90))
          .arg(symbolSide(kind, 0, 0))
          .arg(symbolSide(kind, 0, 1))
          .arg(symbolSide(kind, 90, 0))
          .arg(symbolSide(kind, 90, 1));
    };
    failures.push_back(
        QStringLiteral(
            "IEC terminal/artwork axis mismatch: %1; %2; %3; %4; "
            "transformer dimensions=%5x%6/%7x%8, PiLine=%9x%10/%11x%12, "
            "transformer port offsets=%13/%14")
            .arg(axisDiagnostic(QStringLiteral("resistor")),
                 axisDiagnostic(QStringLiteral("load")),
                 axisDiagnostic(QStringLiteral("generator")),
                 axisDiagnostic(QStringLiteral("transformer")))
            .arg(transformerGlyphWidth)
            .arg(transformerGlyphHeight)
            .arg(rotatedTransformerWidth)
            .arg(rotatedTransformerHeight)
            .arg(piLineHorizontalWidth)
            .arg(piLineHorizontalHeight)
            .arg(piLineVerticalWidth)
            .arg(piLineVerticalHeight)
            .arg(horizontalTransformerPort.x())
            .arg(verticalTransformerPort.y()));
  }
  if (!opposingTerminalSides || !rotationPreservesTerminalIdentity) {
    if (!rotationPreservesTerminalIdentity)
      failures.push_back(
          QStringLiteral("Two-terminal symbol anchors changed identity "
                         "during rotation (base %1/%2, rotated %3/%4).")
              .arg(terminalZeroSide)
              .arg(terminalOneSide)
              .arg(rotatedTerminalZero.toInt())
              .arg(rotatedTerminalOne.toInt()));
    else
      failures.push_back(
          QStringLiteral(
              "Two-terminal symbol anchors are not opposing (base %1/%2).")
              .arg(terminalZeroSide)
              .arg(terminalOneSide));
  }
  bool repeatedBenchmarkLayoutVerified = false;
  for (const QString &templateId :
       {QStringLiteral("ieee39"), QStringLiteral("ieee118"),
        QStringLiteral("ieee9-pf")}) {
    controller.setTemplateId(templateId);
    // Let the canvas consume the template/configuration signals before
    // reading its scene dimensions or starting the layout. Otherwise a
    // rapid benchmark switch can request layout with the previous case's
    // viewport state.
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    controller.autoLayoutAsync(
        QStringLiteral("Quadratic"),
        canvas ? canvas->property("sceneWidth").toDouble() : 1600.0,
        canvas ? canvas->property("sceneHeight").toDouble() : 900.0);
    const bool isIeee9 = templateId == QStringLiteral("ieee9-pf");
    const auto layoutDeadline =
        std::chrono::steady_clock::now() + std::chrono::seconds(20);
    while (!isIeee9 && controller.layouting() &&
           std::chrono::steady_clock::now() < layoutDeadline) {
      QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    if (!isIeee9 && controller.layouting())
      failures.push_back(
          QStringLiteral("Auto layout did not finish within 20 seconds for %1.")
              .arg(templateId));
    const QVariantMap config = controller.configuration();
    const qsizetype expectedBuses =
        isIeee9 ? config.value(QStringLiteral("layoutBuses")).toList().size()
                : config.value(QStringLiteral("buses")).toList().size();
    bool busRectanglesSeparated = true;
    bool componentRectanglesSeparated = true;
    bool componentsHaveLayout = true;
    bool componentOrientationsCorrect = true;
    bool benchmarkRoutesComplete = true;
    QStringList missingComponentIds;
    QString firstBusCollision;
    QString firstComponentCollision;
    const double sceneWidth =
        canvas ? canvas->property("sceneWidth").toDouble() : 1600.0;
    const double sceneHeight =
        canvas ? canvas->property("sceneHeight").toDouble() : 900.0;
    if (!isIeee9) {
      const QVariantList buses = config.value(QStringLiteral("buses")).toList();
      const QVariantMap positions =
          config.value(QStringLiteral("diagramPositions")).toMap();
      QVariantList componentPoints;
      const QVariantMap benchmarkRoutes =
          config.value(QStringLiteral("diagramRoutes")).toMap();
      for (auto route = benchmarkRoutes.cbegin();
           route != benchmarkRoutes.cend(); ++route) {
        if (route.value().toList().size() < 2) {
          benchmarkRoutesComplete = false;
          break;
        }
      }
      const double profileWidth =
          config.value(QStringLiteral("diagramCanvasWidth")).toDouble();
      const double profileHeight =
          config.value(QStringLiteral("diagramCanvasHeight")).toDouble();
      const auto componentWidth = [](const QVariantMap &component) {
        return std::abs(
                   component.value(QStringLiteral("rotationDeg")).toInt()) %
                           180 ==
                       90
                   ? 40.0
                   : 86.0;
      };
      const auto componentHeight = [](const QVariantMap &component) {
        return std::abs(
                   component.value(QStringLiteral("rotationDeg")).toInt()) %
                           180 ==
                       90
                   ? 86.0
                   : 40.0;
      };
      for (const QString &group :
           {QStringLiteral("lines"), QStringLiteral("transformers"),
            QStringLiteral("generators"), QStringLiteral("loads")}) {
        for (const QVariant &value : config.value(group).toList()) {
          const QString id =
              value.toMap().value(QStringLiteral("id")).toString();
          QVariantMap point = positions.value(id).toMap();
          if (point.isEmpty()) {
            componentsHaveLayout = false;
            if (missingComponentIds.size() < 5)
              missingComponentIds.push_back(id);
            continue;
          }
          const QVariantMap component = value.toMap();
          int expectedRotation = 0;
          if (group == QStringLiteral("loads") ||
              group == QStringLiteral("generators")) {
            const QString busId =
                component.value(QStringLiteral("bus")).toString();
            const auto bus = std::find_if(
                buses.cbegin(), buses.cend(), [&](const QVariant &value) {
                  return value.toMap().value(QStringLiteral("id")).toString() ==
                         busId;
                });
            if (bus == buses.cend()) {
              componentOrientationsCorrect = false;
            } else {
              const QVariantMap busPosition = bus->toMap();
              const double dx =
                  (busPosition.value(QStringLiteral("x")).toDouble() -
                   point.value(QStringLiteral("x")).toDouble()) *
                  profileWidth;
              const double dy =
                  (busPosition.value(QStringLiteral("y")).toDouble() -
                   point.value(QStringLiteral("y")).toDouble()) *
                  profileHeight;
              const bool verticalBranch = std::abs(dy) > std::abs(dx);
              const bool verticalArtwork =
                  group == QStringLiteral("generators");
              expectedRotation = verticalBranch == verticalArtwork ? 0 : 90;
            }
          }
          if (group == QStringLiteral("lines") ||
              group == QStringLiteral("transformers")) {
            QVariantMap fromBus, toBus;
            for (const QVariant &busValue : buses) {
              const QVariantMap bus = busValue.toMap();
              const QString busId = bus.value(QStringLiteral("id")).toString();
              if (busId == component.value(QStringLiteral("from")).toString())
                fromBus = bus;
              if (busId == component.value(QStringLiteral("to")).toString())
                toBus = bus;
            }
            if (fromBus.isEmpty() || toBus.isEmpty()) {
              componentOrientationsCorrect = false;
            } else {
              const double dx = toBus.value(QStringLiteral("x")).toDouble() -
                                fromBus.value(QStringLiteral("x")).toDouble();
              const double dy = toBus.value(QStringLiteral("y")).toDouble() -
                                fromBus.value(QStringLiteral("y")).toDouble();
              expectedRotation =
                  std::abs(dy) * profileHeight > std::abs(dx) * profileWidth
                      ? 90
                      : 0;
            }
          }
          if (std::abs(point.value(QStringLiteral("rotationDeg")).toInt()) %
                  180 !=
              expectedRotation)
            componentOrientationsCorrect = false;
          QVariantList connectedBusIds;
          for (const QString &field :
               {QStringLiteral("bus"), QStringLiteral("from"),
                QStringLiteral("to")}) {
            const QString busId = component.value(field).toString().trimmed();
            if (!busId.isEmpty())
              connectedBusIds.push_back(busId);
          }
          for (const QVariant &connection :
               component.value(QStringLiteral("connections")).toList()) {
            const QString busId = connection.toString().trimmed();
            if (!busId.isEmpty() && !connectedBusIds.contains(busId))
              connectedBusIds.push_back(busId);
          }
          point.insert(QStringLiteral("id"), id);
          point.insert(QStringLiteral("connectedBusIds"), connectedBusIds);
          componentPoints.push_back(point);
        }
      }
      const QVariantMap sourcePoint =
          positions.value(QStringLiteral("source")).toMap();
      if (!sourcePoint.isEmpty()) {
        QVariantMap point = sourcePoint;
        point.insert(QStringLiteral("id"), QStringLiteral("source"));
        point.insert(QStringLiteral("connectedBusIds"),
                     QVariantList{config.value(QStringLiteral("sourceBus"))});
        componentPoints.push_back(point);
      } else {
        componentsHaveLayout = false;
      }
      for (qsizetype i = 0; i < buses.size(); ++i) {
        const QVariantMap first = buses[i].toMap();
        for (qsizetype j = i + 1; j < buses.size(); ++j) {
          const QVariantMap second = buses[j].toMap();
          const bool overlapsX =
              std::abs(first.value(QStringLiteral("x")).toDouble() -
                       second.value(QStringLiteral("x")).toDouble()) *
                  sceneWidth <
              112.0;
          const bool overlapsY =
              std::abs(first.value(QStringLiteral("y")).toDouble() -
                       second.value(QStringLiteral("y")).toDouble()) *
                  sceneHeight <
              52.0;
          if (overlapsX && overlapsY) {
            busRectanglesSeparated = false;
            if (firstBusCollision.isEmpty())
              firstBusCollision =
                  QStringLiteral("%1/%2@%3x%4")
                      .arg(first.value(QStringLiteral("id")).toString(),
                           second.value(QStringLiteral("id")).toString())
                      .arg(std::abs(
                               first.value(QStringLiteral("x")).toDouble() -
                               second.value(QStringLiteral("x")).toDouble()) *
                           sceneWidth)
                      .arg(std::abs(
                               first.value(QStringLiteral("y")).toDouble() -
                               second.value(QStringLiteral("y")).toDouble()) *
                           sceneHeight);
          }
        }
        for (const QVariant &componentValue : componentPoints) {
          const QVariantMap component = componentValue.toMap();
          if (component.value(QStringLiteral("connectedBusIds"))
                  .toList()
                  .contains(first.value(QStringLiteral("id"))))
            continue;
          const bool overlapsBusX =
              std::abs(first.value(QStringLiteral("x")).toDouble() -
                       component.value(QStringLiteral("x")).toDouble()) *
                  sceneWidth <
              componentWidth(component) / 2.0 + 56.0;
          const bool overlapsBusY =
              std::abs(first.value(QStringLiteral("y")).toDouble() -
                       component.value(QStringLiteral("y")).toDouble()) *
                  sceneHeight <
              componentHeight(component) / 2.0 + 26.0;
          if (overlapsBusX && overlapsBusY) {
            componentRectanglesSeparated = false;
            if (firstComponentCollision.isEmpty())
              firstComponentCollision =
                  QStringLiteral("%1/%2@%3x%4")
                      .arg(first.value(QStringLiteral("id")).toString(),
                           component.value(QStringLiteral("id")).toString())
                      .arg(
                          std::abs(
                              first.value(QStringLiteral("x")).toDouble() -
                              component.value(QStringLiteral("x")).toDouble()) *
                          sceneWidth)
                      .arg(
                          std::abs(
                              first.value(QStringLiteral("y")).toDouble() -
                              component.value(QStringLiteral("y")).toDouble()) *
                          sceneHeight);
          }
        }
      }
      for (qsizetype i = 0; i < componentPoints.size(); ++i) {
        const QVariantMap first = componentPoints[i].toMap();
        for (qsizetype j = i + 1; j < componentPoints.size(); ++j) {
          const QVariantMap second = componentPoints[j].toMap();
          const bool overlapsX =
              std::abs(first.value(QStringLiteral("x")).toDouble() -
                       second.value(QStringLiteral("x")).toDouble()) *
                  sceneWidth <
              (componentWidth(first) + componentWidth(second)) / 2.0;
          const bool overlapsY =
              std::abs(first.value(QStringLiteral("y")).toDouble() -
                       second.value(QStringLiteral("y")).toDouble()) *
                  sceneHeight <
              (componentHeight(first) + componentHeight(second)) / 2.0;
          if (overlapsX && overlapsY) {
            componentRectanglesSeparated = false;
            if (firstComponentCollision.isEmpty())
              firstComponentCollision = QStringLiteral("%1/%2").arg(
                  first.value(QStringLiteral("id")).toString(),
                  second.value(QStringLiteral("id")).toString());
          }
        }
      }
    }
    const bool canvasReady =
        controller.templateId() == templateId && canvas &&
        canvas->isVisible() && hitArea && hitArea->isVisible() != isIeee9 &&
        busRepeater && componentRepeater &&
        (isIeee9
             ? expectedBuses == 9 &&
                   busRepeater->property("count").toInt() == 9 &&
                   componentRepeater->property("count").toInt() > 0
             : expectedBuses ==
                       (templateId == QStringLiteral("ieee118") ? 118 : 39) &&
                   busRectanglesSeparated && componentsHaveLayout &&
                   componentRectanglesSeparated &&
                   componentOrientationsCorrect && benchmarkRoutesComplete &&
                   sceneWidth >= (templateId == QStringLiteral("ieee118")
                                      ? 5720
                                      : 3640) &&
                   sceneHeight >= (templateId == QStringLiteral("ieee118")
                                       ? 3960
                                       : 2160) &&
                   canvas->property("viewportTiled").toBool() &&
                   canvas->width() < sceneWidth &&
                   canvas->height() < sceneHeight &&
                   canvas->width() * canvas->height() <
                       sceneWidth * sceneHeight / 2.0 &&
                   canvas->property("overviewComponentCount").toInt() >
                       expectedBuses &&
                   busRepeater->property("count").toInt() == 0 &&
                   componentRepeater->property("count").toInt() == 0);
    if (!canvasReady)
      failures.push_back(
          QStringLiteral("%1 (%2x%3, %4 blocks, buses=%5, visible=%6, "
                         "hit-area=%7, repeaters=%8/%9, buses-separated=%10, "
                         "components-present=%11, components-separated=%12, "
                         "orientations=%13, local-routes=%14, positions=%15, "
                         "routes=%16, missing=%17, "
                         "bus-collision=%16, component-collision=%17, "
                         "scene=%18x%19 config=%20x%21, layout-error=%22)")
              .arg(templateId)
              .arg(canvas ? canvas->width() : 0)
              .arg(canvas ? canvas->height() : 0)
              .arg(canvas ? canvas->property("overviewComponentCount").toInt()
                          : 0)
              .arg(expectedBuses)
              .arg(canvas && canvas->isVisible())
              .arg(hitArea && hitArea->isVisible())
              .arg(busRepeater ? busRepeater->property("count").toInt() : -1)
              .arg(componentRepeater
                       ? componentRepeater->property("count").toInt()
                       : -1)
              .arg(busRectanglesSeparated)
              .arg(componentsHaveLayout)
              .arg(componentRectanglesSeparated)
              .arg(componentOrientationsCorrect)
              .arg(benchmarkRoutesComplete)
              .arg(config.value(QStringLiteral("diagramPositions"))
                       .toMap()
                       .size())
              .arg(config.value(QStringLiteral("diagramRoutes")).toMap().size())
              .arg(missingComponentIds.join(QLatin1Char(',')))
              .arg(firstBusCollision)
              .arg(firstComponentCollision)
              .arg(sceneWidth)
              .arg(sceneHeight)
              .arg(
                  config.value(QStringLiteral("diagramCanvasWidth")).toDouble())
              .arg(config.value(QStringLiteral("diagramCanvasHeight"))
                       .toDouble())
              .arg(controller.errorDetails()));
    if (!canvasReady && templateId == QStringLiteral("ieee118")) {
      const QStringList recentLogs =
          controller.logs().mid(qMax(0, controller.logs().size() - 12));
      failures.push_back(
          QStringLiteral("IEEE118 layout trace (template=%1, layouting=%2, "
                         "buses=%3, lines=%4, positions=%5, routes=%6, "
                         "recent logs=%7)")
              .arg(controller.templateId())
              .arg(controller.layouting())
              .arg(config.value(QStringLiteral("buses")).toList().size())
              .arg(config.value(QStringLiteral("lines")).toList().size())
              .arg(config.value(QStringLiteral("diagramPositions"))
                       .toMap()
                       .size())
              .arg(config.value(QStringLiteral("diagramRoutes")).toMap().size())
              .arg(recentLogs.join(QStringLiteral(" | "))));
    }
    if (templateId == QStringLiteral("ieee118") &&
        !repeatedBenchmarkLayoutVerified && canvas) {
      controller.autoLayoutAsync(QStringLiteral("Legacy mode ignored"),
                                 canvas->property("sceneWidth").toDouble(),
                                 canvas->property("sceneHeight").toDouble());
      const auto repeatDeadline =
          std::chrono::steady_clock::now() + std::chrono::seconds(20);
      while (controller.layouting() &&
             std::chrono::steady_clock::now() < repeatDeadline) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
      }
      QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
      const QVariantMap repeated = controller.configuration();
      const bool stable =
          !controller.layouting() &&
          repeated.value(QStringLiteral("buses")) ==
              config.value(QStringLiteral("buses")) &&
          repeated.value(QStringLiteral("diagramPositions")) ==
              config.value(QStringLiteral("diagramPositions")) &&
          repeated.value(QStringLiteral("diagramRoutes")) ==
              config.value(QStringLiteral("diagramRoutes")) &&
          repeated.value(QStringLiteral("diagramCanvasWidth")) ==
              config.value(QStringLiteral("diagramCanvasWidth")) &&
          repeated.value(QStringLiteral("diagramCanvasHeight")) ==
              config.value(QStringLiteral("diagramCanvasHeight"));
      if (!stable)
        failures.push_back(QStringLiteral(
            "IEEE118 auto layout changed on an identical repeated request."));
      repeatedBenchmarkLayoutVerified = true;
    }
  }
  const auto rotateBuiltInThroughGui = [&controller, window, selectionState,
                                        canvas](const QString &templateId) {
    controller.setTemplateId(templateId);
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    if (canvas)
      canvas->forceActiveFocus(Qt::OtherFocusReason);
    QVariantList blocksValue;
    if (!GuiQmlTestSupport::readNetworkDocumentSnapshot(
            window, "componentBlocksSnapshot", &blocksValue))
      return false;
    QVariantMap selectedBlock;
    for (const QVariant &blockValue : blocksValue) {
      const QVariantMap block = blockValue.toMap();
      if (block.value(QStringLiteral("rotationSupported")).toBool()) {
        selectedBlock = block;
        break;
      }
    }
    if (selectedBlock.isEmpty())
      return false;
    const QString componentId =
        selectedBlock.value(QStringLiteral("id")).toString();
    const int originalRotation =
        selectedBlock.value(QStringLiteral("rotationDeg")).toInt();
    if (!QMetaObject::invokeMethod(
            selectionState, "selectComponent",
            Q_ARG(QVariant, QVariant::fromValue(selectedBlock))))
      return false;
    QVariant actionAvailable;
    const bool canRotate =
        QMetaObject::invokeMethod(selectionState, "canRotateSelectedComponent",
                                  Q_RETURN_ARG(QVariant, actionAvailable)) &&
        actionAvailable.toBool();
    QVariant actionTriggered;
    const bool triggered =
        canRotate &&
        QMetaObject::invokeMethod(selectionState, "rotateSelectedComponent",
                                  Q_RETURN_ARG(QVariant, actionTriggered)) &&
        actionTriggered.toBool();
    const QVariantMap position = controller.configuration()
                                     .value(QStringLiteral("diagramPositions"))
                                     .toMap()
                                     .value(componentId)
                                     .toMap();
    return triggered && position.value(QStringLiteral("rotationDeg")).toInt() ==
                            ((originalRotation % 360 + 360) % 360 + 90) % 360;
  };
  bool builtInGuiRotation = true;
  for (const QString &templateId :
       {QStringLiteral("ieee9-pf"), QStringLiteral("slack-piline-load")}) {
    const bool rotated = rotateBuiltInThroughGui(templateId);
    builtInGuiRotation = builtInGuiRotation && rotated;
    if (!rotated)
      failures.push_back(QStringLiteral("The shared GUI rotate action did "
                                        "not rotate a component in %1.")
                             .arg(templateId));
  }
  controller.setTemplateId(QStringLiteral("slack-piline-load"));
  const auto extendedLayoutDeadline =
      std::chrono::steady_clock::now() + std::chrono::seconds(20);
  while (controller.layouting() &&
         std::chrono::steady_clock::now() < extendedLayoutDeadline) {
    QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  const QVariantList buses =
      controller.configuration().value(QStringLiteral("buses")).toList();
  bool extendedComponentRotation = buses.size() >= 2 && !controller.layouting();
  QStringList extendedRotationDetails;
  if (controller.layouting())
    extendedRotationDetails.push_back(
        QStringLiteral("benchmark layout did not finish before fixture load"));
  if (extendedComponentRotation) {
    const QString firstBus =
        buses.first().toMap().value(QStringLiteral("id")).toString();
    const QString secondBus =
        buses[1].toMap().value(QStringLiteral("id")).toString();
    QVariantMap extendedConfiguration = controller.configuration();
    extendedConfiguration.insert(
        QStringLiteral("currentSources"),
        QVariantList{QVariantMap{
            {QStringLiteral("id"), QStringLiteral("testCurrentSource")},
            {QStringLiteral("bus"), firstBus},
            {QStringLiteral("activePowerKw"), 2.0}}});
    extendedConfiguration.insert(
        QStringLiteral("switches"),
        QVariantList{
            QVariantMap{{QStringLiteral("id"), QStringLiteral("testSwitch")},
                        {QStringLiteral("from"), firstBus},
                        {QStringLiteral("to"), secondBus}}});
    extendedConfiguration.insert(
        QStringLiteral("resistors"),
        QVariantList{
            QVariantMap{{QStringLiteral("id"), QStringLiteral("testResistor")},
                        {QStringLiteral("from"), firstBus},
                        {QStringLiteral("to"), secondBus},
                        {QStringLiteral("resistanceOhm"), 4.0}}});
    extendedConfiguration.insert(
        QStringLiteral("passives"),
        QVariantList{
            QVariantMap{{QStringLiteral("id"), QStringLiteral("testPassive")},
                        {QStringLiteral("kind"), QStringLiteral("capacitor")},
                        {QStringLiteral("bus"), firstBus},
                        {QStringLiteral("value"), 1e-6}}});
    QTemporaryDir extendedCaseDirectory;
    GuiProjectStore::Error projectError;
    const QString extendedCasePath =
        QDir(extendedCaseDirectory.path())
            .filePath(QStringLiteral("components.sim"));
    const bool projectSaved =
        extendedCaseDirectory.isValid() &&
        GuiProjectStore::save(extendedCasePath,
                              QStringLiteral("slack-piline-load"),
                              controller.mode(), extendedConfiguration, {},
                              controller.symbolStyle(), &projectError);
    const bool projectLoaded =
        projectSaved &&
        controller.loadCase(QUrl::fromLocalFile(extendedCasePath));
    extendedComponentRotation = projectLoaded;
    if (!projectSaved)
      extendedRotationDetails.push_back(
          QStringLiteral("test project save failed: %1")
              .arg(projectError.message));
    else if (!projectLoaded)
      extendedRotationDetails.push_back(
          QStringLiteral("test project load failed: %1")
              .arg(controller.errorDetails()));
    QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    QVariantList blocksValue;
    extendedComponentRotation = GuiQmlTestSupport::readNetworkDocumentSnapshot(
        window, "componentBlocksSnapshot", &blocksValue);
    for (const QString &id :
         {QStringLiteral("testCurrentSource"), QStringLiteral("testSwitch"),
          QStringLiteral("testResistor"), QStringLiteral("testPassive")}) {
      QVariantMap selectedBlock;
      for (const QVariant &blockValue : blocksValue) {
        const QVariantMap block = blockValue.toMap();
        if (block.value(QStringLiteral("id")).toString() == id &&
            block.value(QStringLiteral("rotationSupported")).toBool()) {
          selectedBlock = block;
          break;
        }
      }
      if (selectedBlock.isEmpty())
        extendedRotationDetails.push_back(
            QStringLiteral("no projected, rotatable block for %1 (%2 blocks)")
                .arg(id)
                .arg(blocksValue.size()));
      QVariant available;
      QVariant triggered;
      const bool selected =
          !selectedBlock.isEmpty() &&
          QMetaObject::invokeMethod(
              selectionState, "selectComponent",
              Q_ARG(QVariant, QVariant::fromValue(selectedBlock)));
      const bool canRotate = selected &&
                             QMetaObject::invokeMethod(
                                 selectionState, "canRotateSelectedComponent",
                                 Q_RETURN_ARG(QVariant, available)) &&
                             available.toBool();
      const bool rotated =
          canRotate &&
          QMetaObject::invokeMethod(selectionState, "rotateSelectedComponent",
                                    Q_RETURN_ARG(QVariant, triggered)) &&
          triggered.toBool();
      const int appliedRotation = controller.configuration()
                                      .value(QStringLiteral("diagramPositions"))
                                      .toMap()
                                      .value(id)
                                      .toMap()
                                      .value(QStringLiteral("rotationDeg"))
                                      .toInt();
      if (!rotated)
        extendedRotationDetails.push_back(
            QStringLiteral("GUI rotate action failed for %1 (selected=%2, "
                           "canRotate=%3, triggered=%4, rotation=%5)")
                .arg(id)
                .arg(selected)
                .arg(canRotate)
                .arg(triggered.toBool())
                .arg(appliedRotation));
      extendedComponentRotation =
          extendedComponentRotation && rotated && appliedRotation == 90;
    }
  }
  if (!extendedComponentRotation)
    failures.push_back(
        QStringLiteral(
            "Built-in source/switch/passive component rotation failed: %1")
            .arg(extendedRotationDetails.join(QStringLiteral("; "))));
  controller.loadCimDemo(QStringLiteral("ieee118"));
  controller.autoLayoutAsync(
      QStringLiteral("Quadratic"),
      canvas ? canvas->property("sceneWidth").toDouble() : 1600.0,
      canvas ? canvas->property("sceneHeight").toDouble() : 900.0);
  const auto importedLayoutDeadline =
      std::chrono::steady_clock::now() + std::chrono::seconds(20);
  while (controller.layouting() &&
         std::chrono::steady_clock::now() < importedLayoutDeadline) {
    QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
  const QVariantMap importedLayoutConfig = controller.configuration();
  const QVariantList importedBuses =
      importedLayoutConfig.value(QStringLiteral("buses")).toList();
  const QVariantMap importedPositions =
      importedLayoutConfig.value(QStringLiteral("diagramPositions")).toMap();
  const double importedSceneWidth =
      importedLayoutConfig.value(QStringLiteral("diagramCanvasWidth"))
          .toDouble();
  const double importedSceneHeight =
      importedLayoutConfig.value(QStringLiteral("diagramCanvasHeight"))
          .toDouble();
  bool importedBusesSeparated =
      importedSceneWidth > 0.0 && importedSceneHeight > 0.0;
  for (qsizetype first = 0; first < importedBuses.size(); ++first) {
    const QVariantMap firstBus = importedBuses[first].toMap();
    for (qsizetype second = first + 1; second < importedBuses.size();
         ++second) {
      const QVariantMap secondBus = importedBuses[second].toMap();
      const bool overlapsX =
          std::abs(firstBus.value(QStringLiteral("x")).toDouble() -
                   secondBus.value(QStringLiteral("x")).toDouble()) *
              importedSceneWidth <
          112.0;
      const bool overlapsY =
          std::abs(firstBus.value(QStringLiteral("y")).toDouble() -
                   secondBus.value(QStringLiteral("y")).toDouble()) *
              importedSceneHeight <
          52.0;
      if (overlapsX && overlapsY)
        importedBusesSeparated = false;
    }
  }
  const bool importedGridLayoutReady =
      !controller.layouting() &&
      controller.templateId() == QStringLiteral("cim-import") &&
      importedBuses.size() == 118 && importedPositions.size() >= 200 &&
      importedLayoutConfig.value(QStringLiteral("diagramRoutes"))
              .toMap()
              .size() >= 200 &&
      importedBusesSeparated;
  if (!importedGridLayoutReady)
    failures.push_back(
        QStringLiteral("imported IEEE118 layout (buses=%1, positions=%2, "
                       "routes=%3, separated=%4, busy=%5, error=%6)")
            .arg(importedBuses.size())
            .arg(importedPositions.size())
            .arg(importedLayoutConfig.value(QStringLiteral("diagramRoutes"))
                     .toMap()
                     .size())
            .arg(importedBusesSeparated)
            .arg(controller.layouting())
            .arg(controller.errorDetails()));
  QTextStream(stdout) << "Benchmark canvas switching: "
                      << (failures.isEmpty() ? "passed" : "failed");
  QTextStream(stdout) << "; built-in GUI rotate action: "
                      << (builtInGuiRotation ? "passed" : "failed");
  if (!failures.isEmpty())
    QTextStream(stdout) << " (canvas failed after: " << failures.join(", ")
                        << ')';
  QTextStream(stdout) << '\n';
  controller.setSymbolStyle(originalBenchmarkSymbolStyle);
  return failures.isEmpty() ? EXIT_SUCCESS : EXIT_FAILURE;
}
