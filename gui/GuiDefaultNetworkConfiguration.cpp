// SPDX-License-Identifier: MPL-2.0

#include "GuiDefaultNetworkConfiguration.h"

#include "DpsimPowerFlow.h"

namespace GuiDefaultNetworkConfiguration {

QVariantMap editableTwoBusNetwork() {
  return {{QStringLiteral("sourceVoltageKv"), 20.0},
          {QStringLiteral("loadActiveKw"), 100.0},
          {QStringLiteral("loadReactiveKvar"), 50.0},
          {QStringLiteral("lineResistance"), 0.05},
          {QStringLiteral("sourceBus"), QStringLiteral("bus1")},
          {QStringLiteral("plotBus"), QStringLiteral("BUS5")},
          {QStringLiteral("buses"),
           QVariantList{
               QVariantMap{{QStringLiteral("id"), QStringLiteral("bus1")},
                           {QStringLiteral("name"), QStringLiteral("Bus 1")},
                           {QStringLiteral("x"), 0.18},
                           {QStringLiteral("y"), 0.5}},
               QVariantMap{{QStringLiteral("id"), QStringLiteral("bus2")},
                           {QStringLiteral("name"), QStringLiteral("Bus 2")},
                           {QStringLiteral("x"), 0.82},
                           {QStringLiteral("y"), 0.5}}}},
          {QStringLiteral("lines"),
           QVariantList{
               QVariantMap{{QStringLiteral("id"), QStringLiteral("line1")},
                           {QStringLiteral("from"), QStringLiteral("bus1")},
                           {QStringLiteral("to"), QStringLiteral("bus2")}}}},
          {QStringLiteral("loads"),
           QVariantList{
               QVariantMap{{QStringLiteral("id"), QStringLiteral("load1")},
                           {QStringLiteral("bus"), QStringLiteral("bus2")}}}},
          {QStringLiteral("extraLoads"), QVariantList{}},
          {QStringLiteral("extraLines"), QVariantList{}},
          {QStringLiteral("extraTransformers"), QVariantList{}},
          {QStringLiteral("diagramRoutes"), QVariantMap{}},
          {QStringLiteral("extraBuses"), QVariantList{}}};
}

QVariantMap ieee9Network() {
  static const QVariantMap configuration = [] {
    QVariantMap result = editableTwoBusNetwork();
    result.insert(QStringLiteral("simulationTimeSeconds"), 1.0);
    result.insert(
        QStringLiteral("layoutBuses"),
        QVariantList{
            QVariantMap{{QStringLiteral("id"), QStringLiteral("BUS1")},
                        {QStringLiteral("name"), QStringLiteral("Bus 1")},
                        {QStringLiteral("x"), 0.12},
                        {QStringLiteral("y"), 0.26}},
            QVariantMap{{QStringLiteral("id"), QStringLiteral("BUS2")},
                        {QStringLiteral("name"), QStringLiteral("Bus 2")},
                        {QStringLiteral("x"), 0.35},
                        {QStringLiteral("y"), 0.26}},
            QVariantMap{{QStringLiteral("id"), QStringLiteral("BUS3")},
                        {QStringLiteral("name"), QStringLiteral("Bus 3")},
                        {QStringLiteral("x"), 0.62},
                        {QStringLiteral("y"), 0.26}},
            QVariantMap{{QStringLiteral("id"), QStringLiteral("BUS4")},
                        {QStringLiteral("name"), QStringLiteral("Bus 4")},
                        {QStringLiteral("x"), 0.23},
                        {QStringLiteral("y"), 0.51}},
            QVariantMap{{QStringLiteral("id"), QStringLiteral("BUS5")},
                        {QStringLiteral("name"), QStringLiteral("Bus 5")},
                        {QStringLiteral("x"), 0.49},
                        {QStringLiteral("y"), 0.51}},
            QVariantMap{{QStringLiteral("id"), QStringLiteral("BUS6")},
                        {QStringLiteral("name"), QStringLiteral("Bus 6")},
                        {QStringLiteral("x"), 0.76},
                        {QStringLiteral("y"), 0.51}},
            QVariantMap{{QStringLiteral("id"), QStringLiteral("BUS7")},
                        {QStringLiteral("name"), QStringLiteral("Bus 7")},
                        {QStringLiteral("x"), 0.12},
                        {QStringLiteral("y"), 0.76}},
            QVariantMap{{QStringLiteral("id"), QStringLiteral("BUS8")},
                        {QStringLiteral("name"), QStringLiteral("Bus 8")},
                        {QStringLiteral("x"), 0.49},
                        {QStringLiteral("y"), 0.76}},
            QVariantMap{{QStringLiteral("id"), QStringLiteral("BUS9")},
                        {QStringLiteral("name"), QStringLiteral("Bus 9")},
                        {QStringLiteral("x"), 0.82},
                        {QStringLiteral("y"), 0.76}}});
    result.insert(QStringLiteral("baseComponents"),
                  DpsimPowerFlow{}.ieee9BaseComponents());
    return result;
  }();
  return configuration;
}

QVariantMap hvdcTransmissionNetwork() {
  // Compact, editable AC/DC point-to-point example. Each AC station has a
  // three-phase SSN converter model; the two DC poles use native SSN DC
  // branches. The receiving converter sets the bipolar DC voltage while the
  // sending converter injects a fixed DC power.
  const auto bus = [](const QString &id, const QString &name, double x,
                      double y) {
    return QVariantMap{{QStringLiteral("id"), id},
                       {QStringLiteral("name"), name},
                       {QStringLiteral("x"), x},
                       {QStringLiteral("y"), y},
                       {QStringLiteral("nominalVoltageV"), 400e3}};
  };
  const auto acLine = [](const QString &id, const QString &from,
                         const QString &to) {
    return QVariantMap{{QStringLiteral("id"), id},
                       {QStringLiteral("name"), id},
                       {QStringLiteral("from"), from},
                       {QStringLiteral("to"), to},
                       {QStringLiteral("modelKind"), QStringLiteral("rx-line")},
                       {QStringLiteral("resistanceOhm"), 0.4},
                       {QStringLiteral("inductanceH"), 0.02},
                       {QStringLiteral("capacitanceF"), 1e-6},
                       {QStringLiteral("conductanceS"), 0.0}};
  };
  const auto converter = [](const QString &id, const QString &name,
                            const QString &busId, double activePowerW,
                            bool controlsDcVoltage) {
    QVariantMap controls{
        {QStringLiteral("pPccControl"),
         controlsDcVoltage ? QStringLiteral("udc") : QStringLiteral("p")},
        {QStringLiteral("targetUdcV"), controlsDcVoltage ? 640e3 : 0.0}};
    return QVariantMap{
        {QStringLiteral("id"), id},
        {QStringLiteral("name"), name},
        {QStringLiteral("modelKind"), QStringLiteral("ssn-mmc")},
        {QStringLiteral("bus"), busId},
        {QStringLiteral("ratedPowerVA"), 25e6},
        {QStringLiteral("activePowerW"), -activePowerW},
        {QStringLiteral("reactivePowerVar"), 0.0},
        {QStringLiteral("voltageV"), 400e3},
        {QStringLiteral("modelParameters"),
         QVariantMap{{QStringLiteral("powerFlowRole"), QStringLiteral("PQ")},
                     {QStringLiteral("dcLinkCapacitanceF"), 1e-3},
                     {QStringLiteral("dcVoltageKpWPerV"), 1e-5},
                     {QStringLiteral("dcVoltageKiWPerVs"), 1e-3}}},
        {QStringLiteral("controls"), controls}};
  };
  const auto dcTerminal = [](const QString &busId, int sequence) {
    return QVariantMap{{QStringLiteral("bus"), busId},
                       {QStringLiteral("sequenceNumber"), sequence}};
  };
  const auto hvdcConverter = [&dcTerminal](
                                 const QString &id, const QString &name,
                                 const QString &acBus,
                                 const QString &positiveBus,
                                 const QString &negativeBus,
                                 double activePowerW, bool controlsDcVoltage) {
    return QVariantMap{
        {QStringLiteral("id"), id},
        {QStringLiteral("name"), name},
        {QStringLiteral("converterType"), QStringLiteral("VsConverter")},
        {QStringLiteral("acBus"), acBus},
        {QStringLiteral("ratedPowerVA"), 25e6},
        {QStringLiteral("ratedDcVoltageV"), 640e3},
        {QStringLiteral("dcActivePowerInjectionW"), activePowerW},
        {QStringLiteral("reactivePowerVar"), 0.0},
        {QStringLiteral("dcTerminals"),
         QVariantList{dcTerminal(positiveBus, 2), dcTerminal(negativeBus, 3)}},
        {QStringLiteral("controls"),
         QVariantMap{
             {QStringLiteral("pPccControl"),
              controlsDcVoltage ? QStringLiteral("udc") : QStringLiteral("p")},
             {QStringLiteral("targetUdcV"), controlsDcVoltage ? 640e3 : 0.0}}}};
  };

  const QString stationA = QStringLiteral("converter-a");
  const QString stationB = QStringLiteral("converter-b");
  QVariantMap configuration{
      {QStringLiteral("sourceBus"), QStringLiteral("ac-grid")},
      {QStringLiteral("sourceId"), QStringLiteral("ac-slack")},
      {QStringLiteral("sourceVoltageKv"), 400.0},
      {QStringLiteral("sourceResistanceOhm"), 0.05},
      {QStringLiteral("frequencyHz"), 50.0},
      {QStringLiteral("timeStepSeconds"), 20e-6},
      {QStringLiteral("simulationTimeSeconds"), 1.0},
      {QStringLiteral("plotBus"), QStringLiteral("ac-station-a")},
      {QStringLiteral("buses"),
       QVariantList{bus(QStringLiteral("ac-grid"), QStringLiteral("AC grid"),
                        0.08, 0.28),
                    bus(QStringLiteral("ac-station-a"),
                        QStringLiteral("Sending AC station"), 0.34, 0.28),
                    bus(QStringLiteral("ac-station-b"),
                        QStringLiteral("Receiving AC station"), 0.68, 0.28)}},
      {QStringLiteral("lines"),
       QVariantList{
           acLine(QStringLiteral("ac-line-a"), QStringLiteral("ac-grid"),
                  QStringLiteral("ac-station-a")),
           acLine(QStringLiteral("ac-line-b"), QStringLiteral("ac-station-a"),
                  QStringLiteral("ac-station-b"))}},
      {QStringLiteral("generators"),
       QVariantList{converter(stationA, QStringLiteral("Sending MMC"),
                              QStringLiteral("ac-station-a"), 20e6, true),
                    converter(stationB, QStringLiteral("Receiving MMC"),
                              QStringLiteral("ac-station-b"), -20e6, false)}},
      {QStringLiteral("dcBuses"),
       QVariantList{
           QVariantMap{{QStringLiteral("id"), QStringLiteral("ac-station-a+")},
                       {QStringLiteral("name"), QStringLiteral("DC pole A +")},
                       {QStringLiteral("x"), 0.34},
                       {QStringLiteral("y"), 0.68},
                       {QStringLiteral("nominalVoltageV"), 320e3}},
           QVariantMap{{QStringLiteral("id"), QStringLiteral("ac-station-b+")},
                       {QStringLiteral("name"), QStringLiteral("DC pole B +")},
                       {QStringLiteral("x"), 0.68},
                       {QStringLiteral("y"), 0.68},
                       {QStringLiteral("nominalVoltageV"), 320e3}},
           QVariantMap{{QStringLiteral("id"), QStringLiteral("ac-station-a-")},
                       {QStringLiteral("name"), QStringLiteral("DC pole A -")},
                       {QStringLiteral("x"), 0.34},
                       {QStringLiteral("y"), 0.88},
                       {QStringLiteral("nominalVoltageV"), 320e3},
                       {QStringLiteral("grounded"), true}},
           QVariantMap{{QStringLiteral("id"), QStringLiteral("ac-station-b-")},
                       {QStringLiteral("name"), QStringLiteral("DC pole B -")},
                       {QStringLiteral("x"), 0.68},
                       {QStringLiteral("y"), 0.88},
                       {QStringLiteral("nominalVoltageV"), 320e3}}}},
      {QStringLiteral("dcLines"),
       QVariantList{
           QVariantMap{
               {QStringLiteral("id"), QStringLiteral("dc-cable+")},
               {QStringLiteral("name"), QStringLiteral("Positive pole cable")},
               {QStringLiteral("from"), QStringLiteral("ac-station-a+")},
               {QStringLiteral("to"), QStringLiteral("ac-station-b+")},
               {QStringLiteral("modelKind"), QStringLiteral("ssn-pi-line")},
               {QStringLiteral("resistanceOhm"), 0.25},
               {QStringLiteral("inductanceH"), 7.5e-3}},
           QVariantMap{
               {QStringLiteral("id"), QStringLiteral("dc-cable-")},
               {QStringLiteral("name"), QStringLiteral("Negative pole cable")},
               {QStringLiteral("from"), QStringLiteral("ac-station-a-")},
               {QStringLiteral("to"), QStringLiteral("ac-station-b-")},
               {QStringLiteral("modelKind"), QStringLiteral("ssn-pi-line")},
               {QStringLiteral("resistanceOhm"), 0.25},
               {QStringLiteral("inductanceH"), 7.5e-3}}}},
      {QStringLiteral("hvdcConverters"),
       QVariantList{hvdcConverter(stationA, QStringLiteral("Sending MMC"),
                                  QStringLiteral("ac-station-a"),
                                  QStringLiteral("ac-station-a+"),
                                  QStringLiteral("ac-station-a-"), -20e6, true),
                    hvdcConverter(stationB, QStringLiteral("Receiving MMC"),
                                  QStringLiteral("ac-station-b"),
                                  QStringLiteral("ac-station-b+"),
                                  QStringLiteral("ac-station-b-"), 20e6,
                                  false)}}};
  return configuration;
}

} // namespace GuiDefaultNetworkConfiguration
