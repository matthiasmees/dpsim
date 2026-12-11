#include "Ieee118OpenVerifier.h"

#include "GuiController.h"
#include "GuiQmlTestSupport.h"

#include <QCoreApplication>
#include <QEventLoop>
#include <QMetaObject>
#include <QObject>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTextStream>
#include <QVariant>

#include <chrono>

int verifyIeee118Open(GuiController &controller,
                      QQmlApplicationEngine &engine) {
  const auto started = std::chrono::steady_clock::now();
  controller.setTemplateId(QStringLiteral("ieee118"));
  QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
  auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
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
  const QVariantMap openConfiguration = controller.configuration();
  const QVariantList openBuses =
      openConfiguration.value(QStringLiteral("buses")).toList();
  const qsizetype buses = openBuses.size();
  QSet<int> previewColumns;
  QSet<int> previewRows;
  for (const QVariant &value : openBuses) {
    const QVariantMap bus = value.toMap();
    previewColumns.insert(
        qRound(bus.value(QStringLiteral("x")).toDouble() * 1000.0));
    previewRows.insert(
        qRound(bus.value(QStringLiteral("y")).toDouble() * 1000.0));
  }
  const bool readableInitialGrid =
      previewColumns.size() >= 8 && previewRows.size() >= 8;
  const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                           std::chrono::steady_clock::now() - started)
                           .count();
  const bool responsive =
      controller.templateId() == QStringLiteral("ieee118") && buses == 118 &&
      readableInitialGrid && canvas && canvas->isVisible() && hitArea &&
      hitArea->isVisible() && busRepeater &&
      busRepeater->property("count").toInt() == 0 && componentRepeater &&
      componentRepeater->property("count").toInt() == 0 && elapsed < 6000;
  QObject *parameterTableState =
      window ? window->property("parameterTableState").value<QObject *>()
             : nullptr;
  QVariant parameterRowsValue;
  const bool parameterRowsRead =
      QMetaObject::invokeMethod(parameterTableState, "allParameterTableRows",
                                Q_RETURN_ARG(QVariant, parameterRowsValue));
  bool ieee118LoadParametersVisible = false;
  bool ieee118GeneratorParametersVisible = false;
  for (const QVariant &rowValue : parameterRowsValue.toList()) {
    const QVariantMap row = rowValue.toMap();
    const int category = row.value(QStringLiteral("category")).toInt();
    const QString id = row.value(QStringLiteral("id")).toString();
    const QVariantList editable =
        row.value(QStringLiteral("editable")).toList();
    QSet<QString> keys;
    for (const QVariant &parameter : editable)
      keys.insert(parameter.toMap().value(QStringLiteral("key")).toString());
    if (category == 3 && id == QStringLiteral("load_bus1"))
      ieee118LoadParametersVisible =
          keys.contains(QStringLiteral("activePowerKw")) &&
          keys.contains(QStringLiteral("reactivePowerKvar"));
    if (category == 4 && id == QStringLiteral("generator1"))
      ieee118GeneratorParametersVisible =
          keys.contains(QStringLiteral("activePowerKw")) &&
          keys.contains(QStringLiteral("reactivePowerKvar")) &&
          keys.contains(QStringLiteral("voltageV")) &&
          keys.contains(QStringLiteral("ratedPowerKVA"));
  }
  const bool ieee118OperatingDataVisible = parameterRowsRead &&
                                           ieee118LoadParametersVisible &&
                                           ieee118GeneratorParametersVisible;
  QTextStream(stdout)
      << "IEEE 118 benchmark canvas open: "
      << (responsive && ieee118OperatingDataVisible ? "passed" : "failed")
      << " (" << buses << " buses, " << elapsed << " ms; canvas visible while "
      << (controller.layouting() ? "layout continues" : "layout is ready")
      << "; initial grid " << (readableInitialGrid ? "visible" : "missing")
      << "; lightweight canvas "
      << (hitArea && hitArea->isVisible() ? "visible" : "missing")
      << "; load/generator P, Q and ratings "
      << (ieee118OperatingDataVisible ? "visible" : "missing") << ")\n";
  return responsive && ieee118OperatingDataVisible ? EXIT_SUCCESS
                                                   : EXIT_FAILURE;
}
