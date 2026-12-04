// SPDX-License-Identifier: MPL-2.0

#include "EmtSimulationMatrixVerifier.h"

#ifdef DPSIM_GUI_ENABLE_QML_TESTS
#include "GuiController.h"

#include <dpsim-models/DP/DP_Ph3_SSN_Capacitor.h>
#include <dpsim-models/DP/DP_Ph3_SSN_Inductor.h>

#include <QCoreApplication>
#include <QEventLoop>
#include <QMetaObject>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTextStream>
#include <QTimer>

#include <algorithm>
#include <cstdlib>
#include <functional>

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

int verifyEmtSimulationMatrix(GuiController &controller,
                              QQmlApplicationEngine &engine) {
  struct Scenario {
    QString name;
    std::function<void()> build;
  };
  const auto addBus = [&controller](double x, double y) {
    return controller.createComponent(QStringLiteral("bus"), x, y);
  };
  const auto addComponent = [&controller](const char *kind, double x,
                                          double y) {
    return controller.createComponent(QString::fromLatin1(kind), x, y);
  };
  const auto connect = [&controller](const char *kind,
                                     const QString &component,
                                     const QString &bus, int port) {
    controller.connectComponent(QString::fromLatin1(kind), component, bus,
                                port);
  };
  const auto connectTwo = [&controller](
                              const char *kind, const QString &component,
                              const QString &from, const QString &to) {
    controller.connectComponent(QString::fromLatin1(kind), component, from,
                                0);
    controller.connectComponent(QString::fromLatin1(kind), component, to, 1);
  };
  const QList<Scenario> scenarios{
      {QStringLiteral("SSN source, PiLine and load-step event"),
       [&]() {
         const QString bus1 = addBus(0.25, 0.5);
         const QString bus2 = addBus(0.75, 0.5);
         const QString source = addComponent("network-injection", 0.15, 0.5);
         const QString line = addComponent("ssn-pi-line", 0.5, 0.5);
         const QString load = addComponent("ssn-impedance-load", 0.85, 0.5);
         connect("network-injection", source, bus1, 0);
         connectTwo("ssn-pi-line", line, bus1, bus2);
         connect("ssn-impedance-load", load, bus2, 0);
         const int eventIndex = controller.addCanvasEvent("load-step");
         controller.updateCanvasEvent(eventIndex, "timeSeconds", 1e-4);
         controller.updateCanvasEvent(eventIndex, "target", load);
         controller.updateCanvasEvent(eventIndex, "value", 45000.0);
       }},
      {QStringLiteral("SSN source, PiLine and impedance load"),
       [&]() {
         const QString bus1 = addBus(0.25, 0.5);
         const QString bus2 = addBus(0.75, 0.5);
         const QString source = addComponent("network-injection", 0.15, 0.5);
         const QString line = addComponent("ssn-pi-line", 0.5, 0.5);
         const QString load = addComponent("ssn-impedance-load", 0.85, 0.5);
         connect("network-injection", source, bus1, 0);
         connectTwo("ssn-pi-line", line, bus1, bus2);
         connect("ssn-impedance-load", load, bus2, 0);
       }},
      {QStringLiteral("SSN source, line, switch and impedance load"),
       [&]() {
         const QString bus1 = addBus(0.18, 0.5);
         const QString bus2 = addBus(0.5, 0.5);
         const QString bus3 = addBus(0.82, 0.5);
         const QString source = addComponent("network-injection", 0.1, 0.25);
         const QString line = addComponent("ssn-pi-line", 0.35, 0.5);
         const QString sw = addComponent("switch", 0.65, 0.5);
         const QString load = addComponent("ssn-impedance-load", 0.9, 0.5);
         connect("network-injection", source, bus1, 0);
         connectTwo("ssn-pi-line", line, bus1, bus2);
         connectTwo("switch", sw, bus2, bus3);
         connect("ssn-impedance-load", load, bus3, 0);
         const int eventIndex = controller.addCanvasEvent("switch");
         controller.updateCanvasEvent(eventIndex, "timeSeconds", 1e-4);
         controller.updateCanvasEvent(eventIndex, "target", sw);
         controller.updateCanvasEvent(eventIndex, "value", false);
       }},
      {QStringLiteral("SSN source, transformer and impedance load"),
       [&]() {
         const QString high = addBus(0.25, 0.5);
         const QString low = addBus(0.75, 0.5);
         const QString source = addComponent("network-injection", 0.15, 0.5);
         const QString transformer =
             addComponent("ssn-transformer", 0.5, 0.5);
         const QString load = addComponent("ssn-impedance-load", 0.85, 0.5);
         connect("network-injection", source, high, 0);
         connectTwo("ssn-transformer", transformer, high, low);
         connect("ssn-impedance-load", load, low, 0);
       }},
      {QStringLiteral("SSN source, line, grounded resistor and load"),
       [&]() {
         const QString bus1 = addBus(0.25, 0.5);
         const QString bus2 = addBus(0.75, 0.5);
         const QString source = addComponent("network-injection", 0.15, 0.5);
         const QString line = addComponent("ssn-pi-line", 0.5, 0.5);
         const QString resistor = addComponent("resistor", 0.75, 0.25);
         const QString load = addComponent("ssn-impedance-load", 0.85, 0.5);
         connect("network-injection", source, bus1, 0);
         connectTwo("ssn-pi-line", line, bus1, bus2);
         connect("resistor", resistor, bus2, 0);
         connect("ssn-impedance-load", load, bus2, 0);
       }},
      {QStringLiteral("SSN source, line, grid-forming inverter and load"),
       [&]() {
         const QString bus1 = addBus(0.25, 0.5);
         const QString bus2 = addBus(0.75, 0.5);
         const QString source = addComponent("network-injection", 0.1, 0.25);
         const QString line = addComponent("ssn-pi-line", 0.4, 0.5);
         const QString gfm = addComponent("ssn-gfm", 0.25, 0.5);
         const QString load = addComponent("ssn-impedance-load", 0.75, 0.5);
         controller.setComponentValue("ssn-gfm", gfm, "virtualInertia", 0.3);
         controller.setComponentValue("ssn-gfm", gfm, "dampingCoefficient",
                                      24.5);
         controller.setComponentValue("ssn-gfm", gfm, "voltageDroopGain",
                                      0.08);
         controller.setComponentValue("ssn-gfm", gfm, "reactiveIntegralGain",
                                      0.35);
         controller.setComponentValue("ssn-gfm", gfm,
                                      "reactivePowerDroopGain", 0.07);
         controller.setComponentValue("ssn-gfm", gfm, "reactiveDroopCutoffHz",
                                      12.0);
         connect("network-injection", source, bus1, 0);
         connectTwo("ssn-pi-line", line, bus1, bus2);
         connect("ssn-gfm", gfm, bus2, 0);
         connect("ssn-impedance-load", load, bus2, 0);
       }},
      {QStringLiteral("SSN source, line, synchronous generator and load"),
       [&]() {
         const QString bus1 = addBus(0.25, 0.5);
         const QString bus2 = addBus(0.75, 0.5);
         const QString source = addComponent("network-injection", 0.1, 0.25);
         const QString line = addComponent("ssn-pi-line", 0.4, 0.5);
         const QString generator =
             addComponent("ssn-synchronous-generator", 0.6, 0.5);
         const QString load = addComponent("ssn-impedance-load", 0.85, 0.5);
         connect("network-injection", source, bus1, 0);
         connectTwo("ssn-pi-line", line, bus1, bus2);
         connect("ssn-synchronous-generator", generator, bus2, 0);
         connect("ssn-impedance-load", load, bus2, 0);
       }}};
  QStringList passedScenarios;
  QStringList failedScenarios;
  for (const Scenario &scenario : scenarios) {
    controller.createNewModel();
    controller.setMode(QStringLiteral("EMT"));
    controller.setConfigurationValue(QStringLiteral("timeStepSeconds"),
                                     50e-6);
    controller.setConfigurationValue(QStringLiteral("simulationTimeSeconds"),
                                     0.02);
    scenario.build();
    bool propertiesPanelWorked = true;
    int visibleGfmProperties = 0;
    if (scenario.name.contains(QStringLiteral("grid-forming inverter"))) {
      auto *window =
          qobject_cast<QQuickWindow *>(engine.rootObjects().first());
      const QVariantList components =
          controller.configuration()
              .value(QStringLiteral("emt3Components"))
              .toList();
      QString gfmId;
      for (const QVariant &value : components) {
        const QVariantMap component = value.toMap();
        if (component.value(QStringLiteral("kind")).toString() ==
            QStringLiteral("ssn-gfm"))
          gfmId = component.value(QStringLiteral("id")).toString();
      }
      if (window) {
        window->setWidth(1200);
        window->setProperty("selectedComponentId", gfmId);
        window->setProperty("selectedComponentKind",
                            QStringLiteral("ssn-gfm"));
      }
      QCoreApplication::processEvents();
      for (const QString &key : {QStringLiteral("virtualInertia"),
                                 QStringLiteral("dampingCoefficient"),
                                 QStringLiteral("voltageDroopGain"),
                                 QStringLiteral("reactiveIntegralGain"),
                                 QStringLiteral("reactivePowerDroopGain"),
                                 QStringLiteral("reactiveDroopCutoffHz")}) {
        QQuickItem *field =
            window ? findVisualItem(window->contentItem(),
                                    QStringLiteral("gfmParameter_") + key)
                   : nullptr;
        if (field)
          ++visibleGfmProperties;
        propertiesPanelWorked = propertiesPanelWorked && field &&
                                field->property("visible").toBool();
      }
    }
    QObject *eventsPopup = nullptr;
    bool eventPanelWorked = true;
    if (!controller.configuration()
             .value(QStringLiteral("events"))
             .toList()
             .isEmpty()) {
      auto *window =
          qobject_cast<QQuickWindow *>(engine.rootObjects().first());
      QQuickItem *eventsButton =
          window ? findVisualItem(window->contentItem(),
                                  QStringLiteral("eventsPanelButton"))
                 : nullptr;
      if (eventsButton)
        QMetaObject::invokeMethod(eventsButton, "click");
      QCoreApplication::processEvents();
      eventsPopup =
          window ? window->findChild<QObject *>(QStringLiteral("eventsPopup"))
                 : nullptr;
      QQuickItem *canvas =
          window ? findVisualItem(window->contentItem(),
                                  QStringLiteral("networkCanvas"))
                 : nullptr;
      QQuickItem *resultsDock =
          window ? findVisualItem(window->contentItem(),
                                  QStringLiteral("resultsDock"))
                 : nullptr;
      eventPanelWorked = eventsPopup &&
                         eventsPopup->property("visible").toBool() &&
                         canvas && canvas->isVisible() && resultsDock &&
                         resultsDock->isVisible();
    }
    QEventLoop runLoop;
    QTimer timeout;
    timeout.setSingleShot(true);
    QObject::connect(&controller, &GuiController::runningChanged, &runLoop,
                     [&controller, &runLoop]() {
                       if (!controller.running())
                         runLoop.quit();
                     });
    QObject::connect(&timeout, &QTimer::timeout, &runLoop, &QEventLoop::quit);
    controller.runSimulation();
    if (controller.running()) {
      timeout.start(120000);
      runLoop.exec();
    }
    const QVariantMap results = controller.results();
    const QVariantList plotSeries =
        results.value(QStringLiteral("plotSeries")).toList();
    const bool hasRmsVoltagePu = std::any_of(
        plotSeries.cbegin(), plotSeries.cend(), [](const QVariant &entry) {
          const QVariantMap series = entry.toMap();
          return series.value(QStringLiteral("unit")).toString() ==
                     QStringLiteral("pu") &&
                 series.value(QStringLiteral("name"))
                     .toString()
                     .contains(QStringLiteral("Voltage RMS"));
        });
    const bool hasPlottedResults =
        eventPanelWorked && propertiesPanelWorked && !controller.running() &&
        results.value(QStringLiteral("sampleCount")).toInt() > 1 &&
        !plotSeries.isEmpty() && hasRmsVoltagePu;
    if (hasPlottedResults)
      passedScenarios.push_back(scenario.name);
    else {
      const QStringList activity = controller.logs();
      const QStringList recentActivity =
          activity.mid(qMax(0, activity.size() - 12));
      const QString failure =
          QStringLiteral("%1: %2\nStatus: %3\nSamples: %4\nSignals: %5\n"
                         "Event panel: %6\nRecent activity:\n%7")
              .arg(scenario.name, controller.errorDetails(),
                   controller.status())
              .arg(results.value(QStringLiteral("sampleCount")).toInt())
              .arg(
                  results.value(QStringLiteral("plotSeries")).toList().size())
              .arg(eventPanelWorked ? QStringLiteral("visible")
                                    : QStringLiteral("not visible"),
                   recentActivity.join(QLatin1Char('\n')));
      failedScenarios.push_back(failure);
      if (!propertiesPanelWorked)
        failedScenarios.last().append(
            QStringLiteral("\nGFM droop properties: found %1 of 6")
                .arg(visibleGfmProperties));
      if (QObject *dialog =
              engine.rootObjects().first()->findChild<QObject *>(
                  QStringLiteral("simulationErrorDialog")))
        QMetaObject::invokeMethod(dialog, "close");
    }
    if (timeout.isActive())
      timeout.stop();
    if (eventsPopup)
      QMetaObject::invokeMethod(eventsPopup, "close");
  }
  controller.createNewModel();
  controller.setMode(QStringLiteral("EMT"));
  const QString invalidBus = addBus(0.5, 0.5);
  const QString invalidSource = addComponent("network-injection", 0.2, 0.5);
  const QString unsupportedGfl = addComponent("gfl", 0.8, 0.5);
  connect("network-injection", invalidSource, invalidBus, 0);
  connect("gfl", unsupportedGfl, invalidBus, 0);
  controller.runSimulation();
  const bool usefulFailure =
      !controller.running() &&
      controller.errorDetails().contains(unsupportedGfl) &&
      !controller.logs().isEmpty() &&
      controller.logs().first().contains(unsupportedGfl);
  if (QObject *dialog = engine.rootObjects().first()->findChild<QObject *>(
          QStringLiteral("simulationErrorDialog")))
    QMetaObject::invokeMethod(dialog, "close");
  QTextStream output(passedScenarios.isEmpty() ? stderr : stdout);
  output << "GUI EMT simulation matrix: "
         << (failedScenarios.isEmpty() && usefulFailure ? "passed" : "failed")
         << " (" << passedScenarios.size() << "/" << scenarios.size()
         << " produced plotted results)\n"
         << "  " << (usefulFailure ? "PASS" : "FAIL")
         << "  disconnected load gives actionable validation\n";
  if (!usefulFailure)
    output << "  validation details: " << controller.errorDetails() << '\n';
  for (const QString &name : passedScenarios)
    output << "  PASS  " << name << '\n';
  for (const QString &name : failedScenarios)
    output << "  FAIL  " << name << '\n';
  return failedScenarios.isEmpty() && usefulFailure ? EXIT_SUCCESS
                                                    : EXIT_FAILURE;

}
#endif
