#include "Ieee9EditsVerifier.h"

#include "DpsimCanvasNetworkAdapter.h"
#include "DpsimNetworkRunner.h"
#include "DpsimPowerFlow.h"
#include "GuiController.h"
#include "SimulationAdapter.h"

#include <QEventLoop>
#include <QObject>
#include <QTimer>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <stdexcept>
#include <tuple>
#include <vector>

int verifyIeee9Edits() {
  try {
    GuiController startupDefaults;
    startupDefaults.setTemplateId(QStringLiteral("ieee9-pf"));
    if (startupDefaults.mode() != QStringLiteral("PF"))
      throw std::runtime_error(
          "A newly opened IEEE9 GUI did not select its supported PF mode.");
    GuiController staleEventController;
    staleEventController.setTemplateId(QStringLiteral("ieee9-pf"));
    const QString staleExtraLoad = staleEventController.createComponent(
        QStringLiteral("rx-load"), 0.4, 0.4);
    staleEventController.setTemplateId(QStringLiteral("ieee118"));
    if (staleEventController.mode() != QStringLiteral("PF"))
      throw std::runtime_error(
          "Selecting a benchmark changed the current PF mode.");
    const int ieee118LoadStep =
        staleEventController.addCanvasEvent(QStringLiteral("load-step"));
    const QVariantList ieee118Events = staleEventController.configuration()
                                           .value(QStringLiteral("events"))
                                           .toList();
    const QVariantList ieee118Loads = staleEventController.configuration()
                                          .value(QStringLiteral("loads"))
                                          .toList();
    if (ieee118LoadStep < 0 || ieee118Events.isEmpty() ||
        ieee118Events.last().toMap().value(QStringLiteral("target")) ==
            staleExtraLoad ||
        std::none_of(ieee118Loads.cbegin(), ieee118Loads.cend(),
                     [&ieee118Events](const QVariant &entry) {
                       return entry.toMap().value(QStringLiteral("id")) ==
                              ieee118Events.last().toMap().value(
                                  QStringLiteral("target"));
                     }))
      throw std::runtime_error(
          "Switching from IEEE 9 left an orphan load in the IEEE 118 event "
          "target list.");
    GuiController defaults;
    defaults.setTemplateId(QStringLiteral("ieee9-pf"));
    GuiController extraLoadEditor;
    extraLoadEditor.setTemplateId(QStringLiteral("ieee9-pf"));
    const QString extraLoadId =
        extraLoadEditor.createComponent(QStringLiteral("load"), 0.4, 0.4);
    if (extraLoadId.isEmpty() ||
        !extraLoadEditor.isComponentParameterEditable(
            extraLoadId, QStringLiteral("activePowerMw")) ||
        !extraLoadEditor.isComponentParameterEditable(
            extraLoadId, QStringLiteral("reactivePowerMvar")) ||
        !extraLoadEditor.setComponentValue(QStringLiteral("load"), extraLoadId,
                                           QStringLiteral("activePowerMw"),
                                           12.0))
      throw std::runtime_error(
          "The Parameter Overview did not expose supported IEEE9 extra-load "
          "P/Q fields as editable.");
    bool extraLoadEditPropagated = false;
    for (const QVariant &entry : extraLoadEditor.configuration()
                                     .value(QStringLiteral("extraLoads"))
                                     .toList()) {
      const QVariantMap load = entry.toMap();
      if (load.value(QStringLiteral("id")).toString() == extraLoadId)
        extraLoadEditPropagated =
            std::abs(load.value(QStringLiteral("activePowerMw")).toDouble() -
                     12.0) < 1e-12;
    }
    if (!extraLoadEditPropagated)
      throw std::runtime_error(
          "The IEEE9 extra-load edit did not reach the shared project model.");
    const QVariantMap baselineConfiguration = defaults.configuration();
    const QVariantMap baseline =
        DpsimPowerFlow{}.solveIeee9(baselineConfiguration);
    const QVariantList baselineVoltages =
        baseline.value(QStringLiteral("voltagePu")).toList();
    QVariantMap slackLoadConfiguration = baselineConfiguration;
    slackLoadConfiguration.insert(
        QStringLiteral("extraLoads"),
        QVariantList{
            QVariantMap{{QStringLiteral("id"), QStringLiteral("rx-load-test")},
                        {QStringLiteral("bus"), QStringLiteral("BUS1")},
                        {QStringLiteral("activePowerMw"), 3.0},
                        {QStringLiteral("reactivePowerMvar"), 0.015}}});
    const QVariantList slackLoadResults =
        DpsimPowerFlow{}
            .solveIeee9(slackLoadConfiguration)
            .value(QStringLiteral("loadConsumptionMw"))
            .toList();
    if (slackLoadResults.size() != baselineVoltages.size() ||
        std::abs(slackLoadResults[0].toDouble() + 3.0) > 1e-9)
      throw std::runtime_error(
          "An RX load on the IEEE 9 slack bus was not reflected in the "
          "load-consumption result series.");
    const auto baseValue = [&baselineConfiguration](const QString &id,
                                                    const QString &field) {
      for (const QVariant &entry :
           baselineConfiguration.value(QStringLiteral("baseComponents"))
               .toList()) {
        const QVariantMap component = entry.toMap();
        if (component.value(QStringLiteral("id")).toString() == id)
          return component.value(field).toDouble();
      }
      throw std::runtime_error(
          ("Missing IEEE 9-bus component " + id.toStdString()).c_str());
    };
    const auto verifyChange = [&baselineVoltages](
                                  GuiController &controller,
                                  const QString &kind, const QString &id,
                                  const QString &field, double changedValue) {
      const bool accepted =
          controller.setComponentValue(kind, id, field, changedValue);
      const QVariantMap changed =
          DpsimPowerFlow{}.solveIeee9(controller.configuration());
      const QVariantList voltages =
          changed.value(QStringLiteral("voltagePu")).toList();
      bool different = voltages.size() != baselineVoltages.size();
      double maximumDifference = 0.0;
      for (qsizetype i = 0; !different && i < voltages.size(); ++i)
        maximumDifference = std::max(
            maximumDifference,
            std::abs(voltages[i].toDouble() - baselineVoltages[i].toDouble()));
      different = different || maximumDifference > 1e-9;
      if (!different)
        throw std::runtime_error(
            QStringLiteral("%1 edit did not affect IEEE 9-bus PF results "
                           "(accepted=%2, value=%3, max ΔV=%4).")
                .arg(id)
                .arg(accepted)
                .arg(changedValue, 0, 'g', 12)
                .arg(maximumDifference, 0, 'g', 12)
                .toStdString());
    };
    std::vector<std::tuple<QString, QString, QString, double>> edits;
    for (const QVariant &entry :
         baselineConfiguration.value(QStringLiteral("baseComponents"))
             .toList()) {
      const QVariantMap component = entry.toMap();
      const QString kind = component.value(QStringLiteral("kind")).toString();
      const QString id = component.value(QStringLiteral("id")).toString();
      QString field;
      double value = 0.0;
      if (kind == QStringLiteral("load")) {
        field = QStringLiteral("activePowerMw");
        value = baseValue(id, field) * 1.5;
      } else if (kind == QStringLiteral("source") &&
                 component.value(QStringLiteral("busType")).toString() ==
                     QStringLiteral("Slack")) {
        field = QStringLiteral("voltageV");
        value = baseValue(id, field) * 1.01;
      } else if (kind == QStringLiteral("source")) {
        field = QStringLiteral("activePowerKw");
        value = baseValue(id, field) + 1000.0;
      } else if (kind == QStringLiteral("line")) {
        field = QStringLiteral("resistanceOhm");
        value = baseValue(id, field) * 1.5;
      } else if (kind == QStringLiteral("transformer")) {
        field = QStringLiteral("inductanceH");
        value = baseValue(id, field) * 1.5;
      }
      if (!field.isEmpty())
        edits.emplace_back(kind, id, field, value);
    }
    for (const auto &edit : edits) {
      GuiController edited;
      edited.setTemplateId(QStringLiteral("ieee9-pf"));
      const auto [kind, id, field, value] = edit;
      verifyChange(edited, kind, id, field, value);
      std::cout << "IEEE 9-bus " << kind.toStdString() << ' '
                << id.toStdString() << " edit changes PF results\n";
    }
    QVariantMap network = baselineConfiguration;
    QVariantList buses = network.value(QStringLiteral("layoutBuses")).toList();
    QVariantList lines, transformers, loads, generators;
    QVariantMap nominalVoltages;
    QString sourceBus;
    double sourceVoltage = 0.0;
    for (const QVariant &value :
         baselineConfiguration.value(QStringLiteral("baseComponents"))
             .toList()) {
      const QVariantMap component = value.toMap();
      const QString kind = component.value(QStringLiteral("kind")).toString();
      const QString id = component.value(QStringLiteral("id")).toString();
      if (kind == QStringLiteral("source")) {
        const QString bus = component.value(QStringLiteral("bus")).toString();
        const double voltage =
            component.value(QStringLiteral("voltageV")).toDouble();
        nominalVoltages.insert(bus, voltage);
        if (component.value(QStringLiteral("busType")).toString() ==
            QStringLiteral("Slack")) {
          sourceBus = bus;
          sourceVoltage = voltage;
        } else {
          const double activePowerW =
              component.value(QStringLiteral("activePowerKw")).toDouble() *
              1000.0;
          const double reactivePowerVar =
              component.value(QStringLiteral("reactivePowerKvar")).toDouble() *
              1000.0;
          generators.push_back(QVariantMap{
              {QStringLiteral("id"), id},
              {QStringLiteral("bus"), bus},
              {QStringLiteral("ratedPowerVA"),
               std::max(
                   component.value(QStringLiteral("ratedPowerKVA")).toDouble() *
                       1000.0,
                   std::hypot(activePowerW, reactivePowerVar) * 1.01)},
              {QStringLiteral("activePowerW"), activePowerW},
              {QStringLiteral("reactivePowerVar"), reactivePowerVar},
              {QStringLiteral("voltageV"), voltage}});
        }
      } else if (kind == QStringLiteral("load")) {
        loads.push_back(QVariantMap{
            {QStringLiteral("id"), id},
            {QStringLiteral("bus"), component.value(QStringLiteral("bus"))},
            {QStringLiteral("activePowerKw"),
             component.value(QStringLiteral("activePowerMw")).toDouble() *
                 1000.0},
            {QStringLiteral("reactivePowerKvar"),
             component.value(QStringLiteral("reactivePowerMvar")).toDouble() *
                 1000.0}});
      } else if (kind == QStringLiteral("line")) {
        lines.push_back(component);
      } else if (kind == QStringLiteral("transformer")) {
        QVariantMap transformer = component;
        transformer.insert(QStringLiteral("ratedPowerVA"), 100e6);
        transformers.push_back(transformer);
        nominalVoltages.insert(
            component.value(QStringLiteral("from")).toString(),
            component.value(QStringLiteral("nominalVoltagePrimaryV")));
        nominalVoltages.insert(
            component.value(QStringLiteral("to")).toString(),
            component.value(QStringLiteral("nominalVoltageSecondaryV")));
      }
    }
    for (QVariant &value : buses) {
      QVariantMap bus = value.toMap();
      bus.insert(QStringLiteral("nominalVoltageV"),
                 nominalVoltages.value(
                     bus.value(QStringLiteral("id")).toString(), 230000.0));
      value = bus;
    }
    network.insert(QStringLiteral("buses"), buses);
    network.insert(QStringLiteral("lines"), lines);
    network.insert(QStringLiteral("transformers"), transformers);
    network.insert(QStringLiteral("loads"), loads);
    network.insert(QStringLiteral("generators"), generators);
    network.insert(QStringLiteral("sourceBus"), sourceBus);
    network.insert(QStringLiteral("sourceVoltageKv"), sourceVoltage / 1000.0);
    network.insert(QStringLiteral("plotLine"), QStringLiteral("baseLine54"));
    network.insert(QStringLiteral("_mergeExistingNetwork"), true);
    network.insert(
        QStringLiteral("emt3Components"),
        QVariantList{QVariantMap{
            {QStringLiteral("id"), QStringLiteral("test_added_gfm")},
            {QStringLiteral("kind"), QStringLiteral("ssn-gfm")},
            {QStringLiteral("terminalCount"), 1},
            {QStringLiteral("connections"),
             QVariantList{QStringLiteral("BUS4")}},
            {QStringLiteral("parameters"),
             QVariantMap{{QStringLiteral("ratedApparentPowerVA"), 100e6},
                         {QStringLiteral("activePowerW"), 25e6},
                         {QStringLiteral("voltageV"), 230000.0}}}}});
    const QVariantMap translated =
        DpsimCanvasNetworkAdapter::toNetworkConfiguration(network);
    const QStringList translationErrors =
        translated.value(QStringLiteral("errors")).toStringList();
    if (!translationErrors.isEmpty())
      throw std::runtime_error(
          translationErrors.join(QLatin1Char('\n')).toStdString());
    network.insert(QStringLiteral("_canvasNetworkConfiguration"),
                   translated.value(QStringLiteral("configuration")));
    const QVariantMap addedResult = DpsimSimulationAdapter{}.run(
        QStringLiteral("PF"), QStringLiteral("ieee9-pf"), network);
    const QVariantList addedVoltages =
        addedResult.value(QStringLiteral("voltagePu")).toList();
    bool addedComponentChangedResults =
        addedVoltages.size() != baselineVoltages.size();
    for (qsizetype i = 0;
         !addedComponentChangedResults && i < addedVoltages.size(); ++i)
      addedComponentChangedResults =
          std::abs(addedVoltages[i].toDouble() -
                   baselineVoltages[i].toDouble()) > 1e-9;
    if (!addedComponentChangedResults)
      throw std::runtime_error(
          "IEEE 9-bus did not include the added GFM in the next PF run");
    QVariantMap rxLoadInput = network;
    rxLoadInput.remove(QStringLiteral("_canvasNetworkConfiguration"));
    rxLoadInput.insert(
        QStringLiteral("emt3Components"),
        QVariantList{QVariantMap{
            {QStringLiteral("id"), QStringLiteral("rx-load_1")},
            {QStringLiteral("kind"), QStringLiteral("rx-load")},
            {QStringLiteral("terminalCount"), 1},
            {QStringLiteral("connections"), QVariantList{sourceBus}},
            {QStringLiteral("parameters"),
             QVariantMap{{QStringLiteral("activePowerW"), 3e6},
                         {QStringLiteral("reactivePowerVar"), 15e3}}}}});
    const QVariantMap translatedRxLoad =
        DpsimCanvasNetworkAdapter::toNetworkConfiguration(rxLoadInput);
    const QStringList rxTranslationErrors =
        translatedRxLoad.value(QStringLiteral("errors")).toStringList();
    if (!rxTranslationErrors.isEmpty())
      throw std::runtime_error(
          rxTranslationErrors.join(QLatin1Char('\n')).toStdString());
    QVariantMap rxLoadNetwork =
        translatedRxLoad.value(QStringLiteral("configuration")).toMap();
    rxLoadNetwork.insert(QStringLiteral("timeStepSeconds"), 5e-5);
    rxLoadNetwork.insert(QStringLiteral("simulationTimeSeconds"), 0.1);
    const QVariantMap rxLoadEmt =
        DpsimNetworkRunner{}.run(QStringLiteral("EMT"), rxLoadNetwork);
    if (rxLoadEmt.value(QStringLiteral("sampleCount")).toInt() < 2)
      throw std::runtime_error(
          "IEEE 9-bus EMT did not return samples after adding an RX load.");
    GuiController rxLoadController;
    rxLoadController.setTemplateId(QStringLiteral("ieee9-pf"));
    rxLoadController.setMode(QStringLiteral("EMT"));
    rxLoadController.setConfigurationValue(QStringLiteral("timeStepSeconds"),
                                           5e-5);
    rxLoadController.setConfigurationValue(
        QStringLiteral("simulationTimeSeconds"), 0.1);
    const QString rxLoadId =
        rxLoadController.createComponent(QStringLiteral("rx-load"), 0.5, 0.5);
    rxLoadController.connectComponent(QStringLiteral("rx-load"), rxLoadId,
                                      QStringLiteral("BUS1"), 0);
    rxLoadController.setComponentValue(QStringLiteral("rx-load"), rxLoadId,
                                       QStringLiteral("activePowerW"), 3e6);
    rxLoadController.setComponentValue(QStringLiteral("rx-load"), rxLoadId,
                                       QStringLiteral("reactivePowerVar"),
                                       15e3);
    const int loadStepEvent =
        rxLoadController.addCanvasEvent(QStringLiteral("load-step"));
    if (loadStepEvent < 0)
      throw std::runtime_error(
          "The IEEE 9-bus model did not offer scheduled load events.");
    rxLoadController.updateCanvasEvent(loadStepEvent,
                                       QStringLiteral("timeSeconds"), 0.05);
    rxLoadController.updateCanvasEvent(loadStepEvent, QStringLiteral("target"),
                                       rxLoadId);
    rxLoadController.updateCanvasEvent(loadStepEvent,
                                       QStringLiteral("parameter"),
                                       QStringLiteral("activePowerW"));
    rxLoadController.updateCanvasEvent(loadStepEvent, QStringLiteral("value"),
                                       4e6);
    QEventLoop simulationLoop;
    QObject::connect(&rxLoadController, &GuiController::runningChanged,
                     &simulationLoop, [&]() {
                       if (!rxLoadController.running())
                         simulationLoop.quit();
                     });
    QTimer::singleShot(120000, &simulationLoop, &QEventLoop::quit);
    rxLoadController.runSimulation();
    if (rxLoadController.running())
      simulationLoop.exec();
    const QVariantMap guiRxResults = rxLoadController.results();
    if (!rxLoadController.errorTitle().isEmpty() ||
        guiRxResults.value(QStringLiteral("sampleCount")).toInt() < 2)
      throw std::runtime_error(("IEEE 9-bus GUI EMT with RX load failed: " +
                                rxLoadController.errorDetails().toStdString())
                                   .c_str());
    const QVariantList time =
        guiRxResults.value(QStringLiteral("time")).toList();
    const QVariantList active =
        guiRxResults.value(QStringLiteral("activePower")).toList();
    if (time.size() != active.size() || time.size() < 1500)
      throw std::runtime_error(
          "The scheduled IEEE 9-bus EMT run returned too few samples.");
    qsizetype beforeEvent = 0;
    qsizetype afterEvent = active.size() - 1;
    for (qsizetype i = 0; i < time.size(); ++i) {
      if (time[i].toDouble() < 0.045)
        beforeEvent = i;
      if (time[i].toDouble() < 0.095)
        afterEvent = i;
    }
    if (std::abs(active[afterEvent].toDouble() -
                 active[beforeEvent].toDouble()) < 0.1)
      throw std::runtime_error("The IEEE 9-bus load-step event did not "
                               "change logged active power.");
    const QVariantList series =
        guiRxResults.value(QStringLiteral("plotSeries")).toList();
    const bool hasRmsPu =
        std::any_of(series.cbegin(), series.cend(), [](const QVariant &entry) {
          const QVariantMap map = entry.toMap();
          return map.value(QStringLiteral("unit")).toString() ==
                     QStringLiteral("pu") &&
                 map.value(QStringLiteral("name"))
                     .toString()
                     .contains(QStringLiteral("Voltage RMS"));
        });
    if (!hasRmsPu)
      throw std::runtime_error("The IEEE 9-bus EMT plots did not include "
                               "selectable RMS voltage in per unit.");
    std::cout << "IEEE 9-bus added GFM changes the next PF results\n";
    std::cout << "IEEE 9-bus GUI load-step event changes EMT results; RMS "
                 "voltage in pu is available as a plot series\n";
    std::cout << "Selecting IEEE9 uses its supported PF domain and IEEE case "
                 "switching clears stale event targets\n";
    return EXIT_SUCCESS;
  } catch (const std::exception &error) {
    std::cerr << "IEEE 9-bus edit verification failed: " << error.what()
              << '\n';
    return EXIT_FAILURE;
  }
}
