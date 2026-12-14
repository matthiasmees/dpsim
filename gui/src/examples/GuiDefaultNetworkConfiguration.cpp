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
    // The IEEE9 canvas and solver use layoutBuses/baseComponents as their
    // authoritative topology. Drop the two-bus seed's placeholder topology
    // so it does not appear alongside the IEEE9 buses and branches in views
    // that inspect the complete configuration.
    result.insert(QStringLiteral("buses"), QVariantList{});
    result.insert(QStringLiteral("lines"), QVariantList{});
    result.insert(QStringLiteral("sourceBus"), QStringLiteral("BUS1"));
    result.insert(QStringLiteral("simulationTimeSeconds"), 1.0);
    // Keep the built-in canvas's normalized bus and component positions inside
    // an explicit scene so the first view fit shows the complete nine-bus grid.
    result.insert(QStringLiteral("diagramCanvasWidth"), 1600.0);
    result.insert(QStringLiteral("diagramCanvasHeight"), 900.0);
    result.insert(
        QStringLiteral("layoutBuses"),
        QVariantList{
            QVariantMap{{QStringLiteral("id"), QStringLiteral("BUS1")},
                        {QStringLiteral("name"), QStringLiteral("Bus 1")},
                        {QStringLiteral("x"), 0.4995442708333332},
                        {QStringLiteral("y"), 0.7806404320987654}},
            QVariantMap{{QStringLiteral("id"), QStringLiteral("BUS2")},
                        {QStringLiteral("name"), QStringLiteral("Bus 2")},
                        {QStringLiteral("x"), 0.14},
                        {QStringLiteral("y"), 0.23},
                        {QStringLiteral("rotationDeg"), 90}},
            QVariantMap{{QStringLiteral("id"), QStringLiteral("BUS3")},
                        {QStringLiteral("name"), QStringLiteral("Bus 3")},
                        {QStringLiteral("x"), 0.86},
                        {QStringLiteral("y"), 0.23},
                        {QStringLiteral("rotationDeg"), 90}},
            QVariantMap{{QStringLiteral("id"), QStringLiteral("BUS4")},
                        {QStringLiteral("name"), QStringLiteral("Bus 4")},
                        {QStringLiteral("x"), 0.50},
                        {QStringLiteral("y"), 0.6092158564814814}},
            QVariantMap{{QStringLiteral("id"), QStringLiteral("BUS5")},
                        {QStringLiteral("name"), QStringLiteral("Bus 5")},
                        {QStringLiteral("x"), 0.32},
                        {QStringLiteral("y"), 0.48}},
            QVariantMap{{QStringLiteral("id"), QStringLiteral("BUS6")},
                        {QStringLiteral("name"), QStringLiteral("Bus 6")},
                        {QStringLiteral("x"), 0.6763297526041668},
                        {QStringLiteral("y"), 0.48285493827160514}},
            QVariantMap{{QStringLiteral("id"), QStringLiteral("BUS7")},
                        {QStringLiteral("name"), QStringLiteral("Bus 7")},
                        {QStringLiteral("x"), 0.32},
                        {QStringLiteral("y"), 0.23},
                        {QStringLiteral("rotationDeg"), 90}},
            QVariantMap{{QStringLiteral("id"), QStringLiteral("BUS8")},
                        {QStringLiteral("name"), QStringLiteral("Bus 8")},
                        {QStringLiteral("x"), 0.5004584418402778},
                        {QStringLiteral("y"), 0.1503337191358024},
                        {QStringLiteral("rotationDeg"), 90}},
            QVariantMap{{QStringLiteral("id"), QStringLiteral("BUS9")},
                        {QStringLiteral("name"), QStringLiteral("Bus 9")},
                        {QStringLiteral("x"), 0.68},
                        {QStringLiteral("y"), 0.23},
                        {QStringLiteral("rotationDeg"), 90}}});
    result.insert(
        QStringLiteral("diagramPositions"),
        QVariantMap{{QStringLiteral("BUS8"),
                     QVariantMap{{QStringLiteral("rotationDeg"), 180}}},
                    {QStringLiteral("baseGenerator1"),
                     QVariantMap{{QStringLiteral("x"), 0.49917371961805607},
                                 {QStringLiteral("y"), 0.8545196759259265}}},
                    {QStringLiteral("baseLine75"),
                     QVariantMap{{QStringLiteral("rotationDeg"), 90},
                                 {QStringLiteral("x"), 0.31933810763888887},
                                 {QStringLiteral("y"), 0.3594608410493828}}},
                    {QStringLiteral("baseLine96"),
                     QVariantMap{{QStringLiteral("rotationDeg"), 90}}},
                    {QStringLiteral("baseLoad8"),
                     QVariantMap{{QStringLiteral("x"), 0.5004817708333337},
                                 {QStringLiteral("y"), 0.08}}},
                    {QStringLiteral("baseTransformer14"),
                     QVariantMap{{QStringLiteral("rotationDeg"), 90},
                                 {QStringLiteral("x"), 0.49999186197916684},
                                 {QStringLiteral("y"), 0.691675347222222}}}});
    result.insert(QStringLiteral("baseComponents"),
                  DpsimPowerFlow{}.ieee9BaseComponents());
    // The two-bus seed's placeholder load is not part of the IEEE9 network;
    // IEEE9 loads are represented by baseComponents and extraLoads.
    result.insert(QStringLiteral("loads"), QVariantList{});
    return result;
  }();
  return configuration;
}

QVariantMap hvdcTransmissionNetwork() {
  // Mixed AC/DC point-to-point network: each MMC is connected through its
  // own 400/333-kV transformer, and the receiving side has a second AC grid
  // behind its grid impedance. Each station is one three-terminal MMC block.
  const auto bus = [](const QString &id, const QString &name, double x,
                      double y, double nominalVoltage) {
    return QVariantMap{{QStringLiteral("id"), id},
                       {QStringLiteral("name"), name},
                       {QStringLiteral("x"), x},
                       {QStringLiteral("y"), y},
                       {QStringLiteral("nominalVoltageV"), nominalVoltage}};
  };
  const auto transformer = [](const QString &id, const QString &name,
                              const QString &from, const QString &to,
                              double primaryVoltage, double secondaryVoltage) {
    return QVariantMap{
        {QStringLiteral("id"), id},
        {QStringLiteral("name"), name},
        {QStringLiteral("from"), from},
        {QStringLiteral("to"), to},
        {QStringLiteral("modelKind"), QStringLiteral("ssn-transformer")},
        {QStringLiteral("nominalVoltagePrimaryV"), primaryVoltage},
        {QStringLiteral("nominalVoltageSecondaryV"), secondaryVoltage},
        {QStringLiteral("ratedPowerVA"), 1e9},
        {QStringLiteral("ratioAbs"), primaryVoltage / secondaryVoltage},
        {QStringLiteral("resistanceOhm"),
         0.003 * primaryVoltage * primaryVoltage / 1e9},
        {QStringLiteral("inductanceH"), 0.12 * primaryVoltage * primaryVoltage /
                                            (1e9 * 2.0 * 3.141592653589793)}};
  };
  const auto converter = [](const QString &id, const QString &name,
                            const QString &busId, double activePowerW,
                            bool controlsDcVoltage) {
    QVariantMap controls{
        {QStringLiteral("pPccControl"),
         controlsDcVoltage ? QStringLiteral("udc") : QStringLiteral("p")},
        {QStringLiteral("targetUdcV"), controlsDcVoltage ? 640e3 : 0.0}};
    QVariantMap result{
        {QStringLiteral("id"), id},
        {QStringLiteral("name"), name},
        {QStringLiteral("modelKind"), QStringLiteral("ssn-mmc")},
        {QStringLiteral("bus"), busId},
        {QStringLiteral("ratedPowerVA"), 1e9},
        {QStringLiteral("activePowerW"), -activePowerW},
        {QStringLiteral("reactivePowerVar"), 0.0},
        {QStringLiteral("voltageV"), 333e3},
        {QStringLiteral("modelParameters"),
         QVariantMap{{QStringLiteral("powerFlowRole"), QStringLiteral("PQ")},
                     {QStringLiteral("dcLinkCapacitanceF"), 1e-3},
                     {QStringLiteral("dcVoltageKpWPerV"), 1e-5},
                     {QStringLiteral("dcVoltageKiWPerVs"), 1e-3},
                     {QStringLiteral("submodulesPerArm"), 36},
                     {QStringLiteral("submoduleCapacitanceF"), 1.758e-3}}},
        {QStringLiteral("controls"), controls}};
    if (controlsDcVoltage)
      result.insert(QStringLiteral("dcVoltageSetpointV"), 640e3);
    return result;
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
      {QStringLiteral("sourceResistanceOhm"), 0.001},
      {QStringLiteral("frequencyHz"), 50.0},
      {QStringLiteral("timeStepSeconds"), 20e-6},
      {QStringLiteral("simulationTimeSeconds"), 1.0},
      {QStringLiteral("diagramCanvasWidth"), 3010.0},
      {QStringLiteral("diagramCanvasHeight"), 1800.0},
      {QStringLiteral("plotBus"), QStringLiteral("ac-station-a")},
      {QStringLiteral("buses"),
       QVariantList{bus(QStringLiteral("ac-grid"), QStringLiteral("AC grid"),
                        0.1839204330838323, 0.6327855147281928, 400e3),
                    bus(QStringLiteral("ac-station-a"),
                        QStringLiteral("Sending AC station"),
                        0.26886053390931447, 0.6320543698552872, 333e3),
                    bus(QStringLiteral("ac-station-b"),
                        QStringLiteral("Receiving AC station"),
                        0.6148718923144079, 0.6338327239917751, 333e3),
                    bus(QStringLiteral("grid-b-transformer"),
                        QStringLiteral("Grid B transformer bus"),
                        0.6965455744441568, 0.6336114287858758, 400e3),
                    bus(QStringLiteral("grid-b"), QStringLiteral("AC grid B"),
                        0.8230139137766173, 0.6331835979560889, 400e3)}},
      {QStringLiteral("transformers"),
       QVariantList{transformer(QStringLiteral("transformer-a"),
                                QStringLiteral("Grid A transformer"),
                                QStringLiteral("ac-grid"),
                                QStringLiteral("ac-station-a"), 400e3, 333e3),
                    transformer(QStringLiteral("transformer-b"),
                                QStringLiteral("Grid B transformer"),
                                QStringLiteral("ac-station-b"),
                                QStringLiteral("grid-b-transformer"), 333e3,
                                400e3)}},
      {QStringLiteral("lines"),
       QVariantList{QVariantMap{
           {QStringLiteral("id"), QStringLiteral("grid-b-impedance")},
           {QStringLiteral("name"), QStringLiteral("Grid B impedance")},
           {QStringLiteral("from"), QStringLiteral("grid-b-transformer")},
           {QStringLiteral("to"), QStringLiteral("grid-b")},
           {QStringLiteral("modelKind"), QStringLiteral("rx-line")},
           {QStringLiteral("resistanceOhm"), 0.8929},
           {QStringLiteral("inductanceH"), 16.58e-3},
           {QStringLiteral("capacitanceF"), 1e-12},
           {QStringLiteral("conductanceS"), 0.0}}}},
      {QStringLiteral("generators"),
       QVariantList{
           converter(stationA, QStringLiteral("Sending MMC"),
                     QStringLiteral("ac-station-a"), 20e6, true),
           converter(stationB, QStringLiteral("Receiving MMC"),
                     QStringLiteral("ac-station-b"), -20e6, false),
           QVariantMap{
               {QStringLiteral("id"), QStringLiteral("grid-b-source")},
               {QStringLiteral("name"), QStringLiteral("Grid B source")},
               {QStringLiteral("bus"), QStringLiteral("grid-b")},
               {QStringLiteral("modelKind"),
                QStringLiteral("ssn-grid-equivalent")},
               {QStringLiteral("ratedPowerVA"), 1e9},
               {QStringLiteral("activePowerW"), 0.0},
               {QStringLiteral("reactivePowerVar"), 0.0},
               {QStringLiteral("voltageV"), 400e3},
               {QStringLiteral("modelParameters"),
                QVariantMap{
                    {QStringLiteral("powerFlowRole"), QStringLiteral("Slack")},
                    {QStringLiteral("inertiaSeconds"), 10.0},
                    {QStringLiteral("resistancePu"), 0.003},
                    {QStringLiteral("xdTransientPu"), 0.3},
                    {QStringLiteral("xqTransientPu"), 0.55},
                    {QStringLiteral("xdPu"), 1.8},
                    {QStringLiteral("xqPu"), 1.7},
                    {QStringLiteral("td0TransientSeconds"), 8.0},
                    {QStringLiteral("tq0TransientSeconds"), 0.4}}}}}},
      {QStringLiteral("dcBuses"),
       QVariantList{
           QVariantMap{{QStringLiteral("id"), QStringLiteral("ac-station-a+")},
                       {QStringLiteral("name"), QStringLiteral("DC pole A +")},
                       {QStringLiteral("x"), 0.3957880239464881},
                       {QStringLiteral("y"), 0.583380517668611},
                       {QStringLiteral("nominalVoltageV"), 320e3}},
           QVariantMap{{QStringLiteral("id"), QStringLiteral("ac-station-b+")},
                       {QStringLiteral("name"), QStringLiteral("DC pole B +")},
                       {QStringLiteral("x"), 0.49429952121193566},
                       {QStringLiteral("y"), 0.5828906497243921},
                       {QStringLiteral("nominalVoltageV"), 320e3}},
           QVariantMap{{QStringLiteral("id"), QStringLiteral("ac-station-a-")},
                       {QStringLiteral("name"), QStringLiteral("DC pole A -")},
                       {QStringLiteral("x"), 0.3959880834585912},
                       {QStringLiteral("y"), 0.6893457857095664},
                       {QStringLiteral("nominalVoltageV"), 320e3},
                       {QStringLiteral("grounded"), true}},
           QVariantMap{{QStringLiteral("id"), QStringLiteral("ac-station-b-")},
                       {QStringLiteral("name"), QStringLiteral("DC pole B -")},
                       {QStringLiteral("x"), 0.49357311465013226},
                       {QStringLiteral("y"), 0.6893179070460743},
                       {QStringLiteral("nominalVoltageV"), 320e3}}}},
      {QStringLiteral("loads"),
       QVariantList{
           QVariantMap{
               {QStringLiteral("id"), QStringLiteral("left-primary-load")},
               {QStringLiteral("name"), QStringLiteral("Left grid load")},
               {QStringLiteral("bus"), QStringLiteral("ac-grid")},
               {QStringLiteral("modelKind"),
                QStringLiteral("ssn-impedance-load")},
               {QStringLiteral("activePowerKw"), 13333.333333},
               {QStringLiteral("reactivePowerKvar"), 0.0}},
           QVariantMap{
               {QStringLiteral("id"), QStringLiteral("left-station-load")},
               {QStringLiteral("name"), QStringLiteral("Sending station load")},
               {QStringLiteral("bus"), QStringLiteral("ac-station-a")},
               {QStringLiteral("modelKind"),
                QStringLiteral("ssn-impedance-load")},
               {QStringLiteral("activePowerKw"), 10.0},
               {QStringLiteral("reactivePowerKvar"), 0.0}},
           QVariantMap{
               {QStringLiteral("id"), QStringLiteral("right-station-load")},
               {QStringLiteral("name"),
                QStringLiteral("Receiving station load")},
               {QStringLiteral("bus"), QStringLiteral("ac-station-b")},
               {QStringLiteral("modelKind"),
                QStringLiteral("ssn-impedance-load")},
               {QStringLiteral("activePowerKw"), 10.0},
               {QStringLiteral("reactivePowerKvar"), 0.0}},
           QVariantMap{
               {QStringLiteral("id"), QStringLiteral("right-primary-load")},
               {QStringLiteral("name"), QStringLiteral("Right grid load")},
               {QStringLiteral("bus"), QStringLiteral("grid-b-transformer")},
               {QStringLiteral("modelKind"),
                QStringLiteral("ssn-impedance-load")},
               {QStringLiteral("activePowerKw"), 13333.333333},
               {QStringLiteral("reactivePowerKvar"), 0.0}}}},
      {QStringLiteral("dcLines"),
       QVariantList{
           QVariantMap{
               {QStringLiteral("id"), QStringLiteral("dc-cable+")},
               {QStringLiteral("name"), QStringLiteral("Positive pole cable")},
               {QStringLiteral("from"), QStringLiteral("ac-station-a+")},
               {QStringLiteral("to"), QStringLiteral("ac-station-b+")},
               {QStringLiteral("modelKind"), QStringLiteral("ssn-pi-line")},
               {QStringLiteral("resistanceOhm"), 0.5},
               {QStringLiteral("inductanceH"), 15e-3}},
           QVariantMap{
               {QStringLiteral("id"), QStringLiteral("dc-cable-")},
               {QStringLiteral("name"), QStringLiteral("Negative pole cable")},
               {QStringLiteral("from"), QStringLiteral("ac-station-a-")},
               {QStringLiteral("to"), QStringLiteral("ac-station-b-")},
               {QStringLiteral("modelKind"), QStringLiteral("ssn-pi-line")},
               {QStringLiteral("resistanceOhm"), 0.5},
               {QStringLiteral("inductanceH"), 15e-3}}}},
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
  configuration.insert(
      QStringLiteral("diagramPositions"),
      QVariantMap{{QStringLiteral("source"),
                   QVariantMap{{QStringLiteral("x"), 0.11978504481113589},
                               {QStringLiteral("y"), 0.6324953765387236}}},
                  {QStringLiteral("transformer-a"),
                   QVariantMap{{QStringLiteral("x"), 0.22465153763744233},
                               {QStringLiteral("y"), 0.6325659468351147}}},
                  {QStringLiteral("converter-a"),
                   QVariantMap{{QStringLiteral("x"), 0.32070331111250616},
                               {QStringLiteral("y"), 0.6338651894122914}}},
                  {QStringLiteral("dc-cable+"),
                   QVariantMap{{QStringLiteral("x"), 0.4388240652475754},
                               {QStringLiteral("y"), 0.5841651029126048}}},
                  {QStringLiteral("dc-cable-"),
                   QVariantMap{{QStringLiteral("x"), 0.44047693788328507},
                               {QStringLiteral("y"), 0.6892083837252124}}},
                  {QStringLiteral("converter-b"),
                   QVariantMap{{QStringLiteral("x"), 0.5557897463636206},
                               {QStringLiteral("y"), 0.6335635110492035},
                               {QStringLiteral("flipHorizontal"), true}}},
                  {QStringLiteral("transformer-b"),
                   QVariantMap{{QStringLiteral("x"), 0.6499513973432461},
                               {QStringLiteral("y"), 0.6338520049629667}}},
                  {QStringLiteral("grid-b-impedance"),
                   QVariantMap{{QStringLiteral("x"), 0.7693011528517768},
                               {QStringLiteral("y"), 0.6334871172146886}}},
                  {QStringLiteral("grid-b-source"),
                   QVariantMap{{QStringLiteral("x"), 0.8774748622610158},
                               {QStringLiteral("y"), 0.6332481772368496}}},
                  {QStringLiteral("left-primary-load"),
                   QVariantMap{{QStringLiteral("x"), 0.16590146456427643},
                               {QStringLiteral("y"), 0.7233176950280421}}},
                  {QStringLiteral("left-station-load"),
                   QVariantMap{{QStringLiteral("x"), 0.2883070646124577},
                               {QStringLiteral("y"), 0.7295553914569631}}},
                  {QStringLiteral("right-station-load"),
                   QVariantMap{{QStringLiteral("x"), 0.5909303330375529},
                               {QStringLiteral("y"), 0.7131012870141987}}},
                  {QStringLiteral("right-primary-load"),
                   QVariantMap{{QStringLiteral("x"), 0.713190079699612},
                               {QStringLiteral("y"), 0.714363596650928}}},
                  {QStringLiteral("ac-grid"),
                   QVariantMap{{QStringLiteral("rotationDeg"), 90}}},
                  {QStringLiteral("ac-station-a"),
                   QVariantMap{{QStringLiteral("rotationDeg"), 90}}},
                  {QStringLiteral("ac-station-b"),
                   QVariantMap{{QStringLiteral("rotationDeg"), 90}}},
                  {QStringLiteral("grid-b-transformer"),
                   QVariantMap{{QStringLiteral("rotationDeg"), 90}}},
                  {QStringLiteral("grid-b"),
                   QVariantMap{{QStringLiteral("rotationDeg"), 90}}},
                  {QStringLiteral("ac-station-a+"),
                   QVariantMap{{QStringLiteral("rotationDeg"), 90}}},
                  {QStringLiteral("ac-station-a-"),
                   QVariantMap{{QStringLiteral("rotationDeg"), 90}}},
                  {QStringLiteral("ac-station-b+"),
                   QVariantMap{{QStringLiteral("rotationDeg"), 90}}},
                  {QStringLiteral("ac-station-b-"),
                   QVariantMap{{QStringLiteral("rotationDeg"), 90}}}});
  return configuration;
}

} // namespace GuiDefaultNetworkConfiguration
