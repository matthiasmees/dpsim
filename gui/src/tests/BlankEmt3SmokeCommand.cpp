#include "BlankEmt3SmokeCommand.h"

#include "SimulationAdapter.h"

#include <QDebug>
#include <QTextStream>

#include <atomic>
#include <cmath>
#include <cstdlib>
#include <exception>
#include <memory>
#include <utility>
#include <vector>

int runBlankEmt3Smoke() {
  QVariantMap configuration{
      {QStringLiteral("frequencyHz"), 50.0},
      {QStringLiteral("timeStepSeconds"), 50e-6},
      {QStringLiteral("simulationTimeSeconds"), 2e-4},
      {QStringLiteral("nominalVoltageV"), 400.0},
      {QStringLiteral("_guiForceGeneratedEmtForVerification"), true},
      {QStringLiteral("buses"),
       QVariantList{
           QVariantMap{{QStringLiteral("id"), QStringLiteral("bus1")}},
           QVariantMap{{QStringLiteral("id"), QStringLiteral("bus2")}},
           QVariantMap{{QStringLiteral("id"), QStringLiteral("bus3")}},
           QVariantMap{{QStringLiteral("id"), QStringLiteral("bus4")}},
           QVariantMap{{QStringLiteral("id"), QStringLiteral("bus5")}},
           QVariantMap{{QStringLiteral("id"), QStringLiteral("bus6")}},
           QVariantMap{{QStringLiteral("id"), QStringLiteral("bus7")}},
           QVariantMap{{QStringLiteral("id"), QStringLiteral("bus8")}},
           QVariantMap{{QStringLiteral("id"), QStringLiteral("bus9")}},
           QVariantMap{{QStringLiteral("id"), QStringLiteral("bus10")}},
           QVariantMap{{QStringLiteral("id"), QStringLiteral("bus11")}},
           QVariantMap{{QStringLiteral("id"), QStringLiteral("bus12")}},
           QVariantMap{{QStringLiteral("id"), QStringLiteral("bus13")}}}},
      {QStringLiteral("emt3Components"),
       QVariantList{
           QVariantMap{{QStringLiteral("id"),
                        QStringLiteral("controlled-voltage-source_1")},
                       {QStringLiteral("kind"),
                        QStringLiteral("controlled-voltage-source")},
                       {QStringLiteral("terminalCount"), 1},
                       {QStringLiteral("connections"),
                        QStringList{QStringLiteral("bus1")}},
                       {QStringLiteral("parameters"),
                        QVariantMap{{QStringLiteral("voltageV"), 400.0}}}},
           QVariantMap{
               {QStringLiteral("id"), QStringLiteral("pi-line_1")},
               {QStringLiteral("kind"), QStringLiteral("pi-line")},
               {QStringLiteral("terminalCount"), 2},
               {QStringLiteral("connections"),
                QStringList{QStringLiteral("bus1"), QStringLiteral("bus2")}},
               {QStringLiteral("parameters"),
                QVariantMap{{QStringLiteral("resistanceOhm"), 0.05},
                            {QStringLiteral("inductanceH"), 0.1e-3},
                            {QStringLiteral("capacitanceF"), 1e-6}}}},
           QVariantMap{
               {QStringLiteral("id"), QStringLiteral("rx-line_1")},
               {QStringLiteral("kind"), QStringLiteral("rx-line")},
               {QStringLiteral("terminalCount"), 2},
               {QStringLiteral("connections"),
                QStringList{QStringLiteral("bus1"), QStringLiteral("bus2")}},
               {QStringLiteral("parameters"),
                QVariantMap{{QStringLiteral("resistanceOhm"), 0.02},
                            {QStringLiteral("inductanceH"), 0.2e-3}}}},
           QVariantMap{
               {QStringLiteral("id"), QStringLiteral("resistor_1")},
               {QStringLiteral("kind"), QStringLiteral("resistor")},
               {QStringLiteral("terminalCount"), 2},
               {QStringLiteral("connections"),
                QStringList{QStringLiteral("bus1"), QStringLiteral("bus2")}},
               {QStringLiteral("parameters"),
                QVariantMap{{QStringLiteral("resistanceOhm"), 100.0}}}},
           QVariantMap{
               {QStringLiteral("id"), QStringLiteral("inductor_1")},
               {QStringLiteral("kind"), QStringLiteral("inductor")},
               {QStringLiteral("terminalCount"), 2},
               {QStringLiteral("connections"),
                QStringList{QStringLiteral("bus1"), QStringLiteral("bus2")}},
               {QStringLiteral("parameters"),
                QVariantMap{{QStringLiteral("inductanceH"), 0.5e-3}}}},
           QVariantMap{
               {QStringLiteral("id"), QStringLiteral("capacitor_1")},
               {QStringLiteral("kind"), QStringLiteral("capacitor")},
               {QStringLiteral("terminalCount"), 2},
               {QStringLiteral("connections"),
                QStringList{QStringLiteral("bus1"), QStringLiteral("bus2")}},
               {QStringLiteral("parameters"),
                QVariantMap{{QStringLiteral("capacitanceF"), 1e-6}}}},
           QVariantMap{
               {QStringLiteral("id"), QStringLiteral("rx-load_1")},
               {QStringLiteral("kind"), QStringLiteral("rx-load")},
               {QStringLiteral("terminalCount"), 1},
               {QStringLiteral("connections"),
                QStringList{QStringLiteral("bus2")}},
               {QStringLiteral("parameters"),
                QVariantMap{{QStringLiteral("activePowerW"), 30000.0},
                            {QStringLiteral("reactivePowerVar"), 15000.0}}}}}}};
  QVariantList smokeComponents =
      configuration.value(QStringLiteral("emt3Components")).toList();
#ifdef WITH_SUNDIALS
  QVariantList smokeBuses =
      configuration.value(QStringLiteral("buses")).toList();
  smokeBuses.push_back(
      QVariantMap{{QStringLiteral("id"), QStringLiteral("bus14")}});
  configuration.insert(QStringLiteral("buses"), smokeBuses);
#endif
  smokeComponents.push_back(QVariantMap{
      {QStringLiteral("id"), QStringLiteral("shunt_1")},
      {QStringLiteral("kind"), QStringLiteral("shunt")},
      {QStringLiteral("terminalCount"), 1},
      {QStringLiteral("connections"), QStringList{QStringLiteral("bus2")}},
      {QStringLiteral("parameters"),
       QVariantMap{{QStringLiteral("conductanceS"), 1e-6},
                   {QStringLiteral("susceptanceS"), 1e-6}}}});
  smokeComponents.push_back(
      QVariantMap{{QStringLiteral("id"), QStringLiteral("series-switch_1")},
                  {QStringLiteral("kind"), QStringLiteral("series-switch")},
                  {QStringLiteral("terminalCount"), 2},
                  {QStringLiteral("connections"),
                   QStringList{QStringLiteral("bus1"), QStringLiteral("bus2")}},
                  {QStringLiteral("parameters"),
                   QVariantMap{{QStringLiteral("openResistanceOhm"), 1e6},
                               {QStringLiteral("closedResistanceOhm"), 1e-3},
                               {QStringLiteral("closed"), true}}}});
  smokeComponents.push_back(QVariantMap{
      {QStringLiteral("id"), QStringLiteral("ssn-gfm_1")},
      {QStringLiteral("kind"), QStringLiteral("ssn-gfm")},
      {QStringLiteral("terminalCount"), 1},
      {QStringLiteral("connections"), QStringList{QStringLiteral("bus2")}},
      {QStringLiteral("parameters"),
       QVariantMap{{QStringLiteral("ratedApparentPowerVA"), 100000.0},
                   {QStringLiteral("activePowerW"), 10000.0},
                   {QStringLiteral("voltageV"), 400.0}}}});
  smokeComponents.push_back(
      QVariantMap{{QStringLiteral("id"), QStringLiteral("pi-line_2")},
                  {QStringLiteral("kind"), QStringLiteral("pi-line")},
                  {QStringLiteral("terminalCount"), 2},
                  {QStringLiteral("connections"),
                   QStringList{QStringLiteral("bus2"), QStringLiteral("bus3")}},
                  {QStringLiteral("parameters"),
                   QVariantMap{{QStringLiteral("resistanceOhm"), 0.05},
                               {QStringLiteral("inductanceH"), 0.1e-3},
                               {QStringLiteral("capacitanceF"), 1e-6}}}});
  smokeComponents.push_back(QVariantMap{
      {QStringLiteral("id"), QStringLiteral("ssn-synchronous-generator_1")},
      {QStringLiteral("kind"), QStringLiteral("ssn-synchronous-generator")},
      {QStringLiteral("terminalCount"), 1},
      {QStringLiteral("connections"), QStringList{QStringLiteral("bus3")}},
      {QStringLiteral("parameters"),
       QVariantMap{{QStringLiteral("ratedApparentPowerVA"), 100000.0},
                   {QStringLiteral("activePowerW"), 20000.0},
                   {QStringLiteral("voltageV"), 400.0}}}});
  smokeComponents.push_back(QVariantMap{
      {QStringLiteral("id"), QStringLiteral("vsi-average-dq_1")},
      {QStringLiteral("kind"), QStringLiteral("vsi-average-dq")},
      {QStringLiteral("terminalCount"), 1},
      {QStringLiteral("connections"), QStringList{QStringLiteral("bus2")}},
      {QStringLiteral("parameters"),
       QVariantMap{{QStringLiteral("activePowerW"), 1000.0},
                   {QStringLiteral("reactivePowerVar"), 200.0}}}});
  smokeComponents.push_back(QVariantMap{
      {QStringLiteral("id"), QStringLiteral("vsi-state-space_1")},
      {QStringLiteral("kind"), QStringLiteral("vsi-state-space")},
      {QStringLiteral("terminalCount"), 1},
      {QStringLiteral("connections"), QStringList{QStringLiteral("bus2")}},
      {QStringLiteral("parameters"),
       QVariantMap{{QStringLiteral("activePowerW"), 1000.0},
                   {QStringLiteral("reactivePowerVar"), 200.0},
                   {QStringLiteral("filterInductanceH"), 2e-3},
                   {QStringLiteral("filterCapacitanceF"), 10e-6},
                   {QStringLiteral("filterResistanceOhm"), 0.2},
                   {QStringLiteral("couplingResistanceOhm"), 0.2}}}});
  smokeComponents.push_back(
      QVariantMap{{QStringLiteral("id"), QStringLiteral("pi-line_3")},
                  {QStringLiteral("kind"), QStringLiteral("pi-line")},
                  {QStringLiteral("terminalCount"), 2},
                  {QStringLiteral("connections"),
                   QStringList{QStringLiteral("bus2"), QStringLiteral("bus4")}},
                  {QStringLiteral("parameters"),
                   QVariantMap{{QStringLiteral("resistanceOhm"), 0.05},
                               {QStringLiteral("inductanceH"), 0.1e-3},
                               {QStringLiteral("capacitanceF"), 1e-6}}}});
  smokeComponents.push_back(QVariantMap{
      {QStringLiteral("id"),
       QStringLiteral("synchronous-generator-transient-stability_1")},
      {QStringLiteral("kind"),
       QStringLiteral("synchronous-generator-transient-stability")},
      {QStringLiteral("terminalCount"), 1},
      {QStringLiteral("connections"), QStringList{QStringLiteral("bus4")}},
      {QStringLiteral("parameters"),
       QVariantMap{{QStringLiteral("ratedApparentPowerVA"), 100000.0},
                   {QStringLiteral("activePowerW"), 10000.0},
                   {QStringLiteral("voltageV"), 400.0},
                   {QStringLiteral("inertiaSeconds"), 3.5},
                   {QStringLiteral("resistancePu"), 0.003},
                   {QStringLiteral("transientReactancePu"), 0.3},
                   {QStringLiteral("dampingPu"), 1.0}}}});
  smokeComponents.push_back(
      QVariantMap{{QStringLiteral("id"), QStringLiteral("pi-line_4")},
                  {QStringLiteral("kind"), QStringLiteral("pi-line")},
                  {QStringLiteral("terminalCount"), 2},
                  {QStringLiteral("connections"),
                   QStringList{QStringLiteral("bus2"), QStringLiteral("bus5")}},
                  {QStringLiteral("parameters"),
                   QVariantMap{{QStringLiteral("resistanceOhm"), 0.05},
                               {QStringLiteral("inductanceH"), 0.1e-3},
                               {QStringLiteral("capacitanceF"), 1e-6}}}});
  smokeComponents.push_back(QVariantMap{
      {QStringLiteral("id"), QStringLiteral("vsi-voltage-control-vco_1")},
      {QStringLiteral("kind"), QStringLiteral("vsi-voltage-control-vco")},
      {QStringLiteral("terminalCount"), 1},
      {QStringLiteral("connections"), QStringList{QStringLiteral("bus5")}},
      {QStringLiteral("parameters"),
       QVariantMap{{QStringLiteral("ratedApparentPowerVA"), 100000.0},
                   {QStringLiteral("activePowerW"), 5000.0},
                   {QStringLiteral("voltageV"), 400.0},
                   {QStringLiteral("filterInductanceH"), 100e-6},
                   {QStringLiteral("filterCapacitanceF"), 2.5e-3},
                   {QStringLiteral("filterResistanceOhm"), 2.07e-3},
                   {QStringLiteral("couplingResistanceOhm"), 10e-6}}}});
  smokeComponents.push_back(QVariantMap{
      {QStringLiteral("id"), QStringLiteral("ssn-transformer_1")},
      {QStringLiteral("kind"), QStringLiteral("ssn-transformer")},
      {QStringLiteral("terminalCount"), 2},
      {QStringLiteral("connections"),
       QStringList{QStringLiteral("bus2"), QStringLiteral("bus3")}},
      {QStringLiteral("parameters"),
       QVariantMap{{QStringLiteral("nominalVoltagePrimaryV"), 400.0},
                   {QStringLiteral("nominalVoltageSecondaryV"), 400.0},
                   {QStringLiteral("ratedPowerVA"), 100000.0},
                   {QStringLiteral("ratioAbs"), 1.0},
                   {QStringLiteral("phaseShiftRad"), 0.0},
                   {QStringLiteral("resistanceOhm"), 0.01},
                   {QStringLiteral("inductanceH"), 0.1e-3},
                   {QStringLiteral("noLoadCurrentPu"), 0.01},
                   {QStringLiteral("noLoadLossPu"), 0.001}}}});
  smokeComponents.push_back(QVariantMap{
      {QStringLiteral("id"), QStringLiteral("ssn-induction-motor_1")},
      {QStringLiteral("kind"), QStringLiteral("ssn-induction-motor")},
      {QStringLiteral("terminalCount"), 1},
      {QStringLiteral("connections"), QStringList{QStringLiteral("bus1")}},
      {QStringLiteral("parameters"),
       QVariantMap{
           {QStringLiteral("activePowerW"), 2818.25588286459},
           {QStringLiteral("reactivePowerVar"), 3282.7396512536484},
           {QStringLiteral("polePairs"), 2},
           {QStringLiteral("statorResistanceOhm"), 2.0},
           {QStringLiteral("rotorResistanceOhm"), 1.5},
           {QStringLiteral("statorInductanceH"), 0.16},
           {QStringLiteral("rotorInductanceH"), 0.16},
           {QStringLiteral("mutualInductanceH"), 0.15},
           {QStringLiteral("rotorInertiaKgM2"), 0.05},
           {QStringLiteral("mechanicalDampingNmS"), 0.003183098861837907}}}});
  smokeComponents.push_back(
      QVariantMap{{QStringLiteral("id"), QStringLiteral("pi-line_5")},
                  {QStringLiteral("kind"), QStringLiteral("pi-line")},
                  {QStringLiteral("terminalCount"), 2},
                  {QStringLiteral("connections"),
                   QStringList{QStringLiteral("bus5"), QStringLiteral("bus6")}},
                  {QStringLiteral("parameters"),
                   QVariantMap{{QStringLiteral("resistanceOhm"), 0.05},
                               {QStringLiteral("inductanceH"), 0.1e-3},
                               {QStringLiteral("capacitanceF"), 1e-6}}}});
  smokeComponents.push_back(QVariantMap{
      {QStringLiteral("id"), QStringLiteral("synchronous-generator-4vbr_1")},
      {QStringLiteral("kind"), QStringLiteral("synchronous-generator-4vbr")},
      {QStringLiteral("terminalCount"), 1},
      {QStringLiteral("connections"), QStringList{QStringLiteral("bus6")}},
      {QStringLiteral("parameters"),
       QVariantMap{{QStringLiteral("ratedApparentPowerVA"), 100000.0},
                   {QStringLiteral("activePowerW"), 5000.0},
                   {QStringLiteral("voltageV"), 400.0},
                   {QStringLiteral("inertiaSeconds"), 3.5},
                   {QStringLiteral("xdPu"), 1.8},
                   {QStringLiteral("xqPu"), 1.7},
                   {QStringLiteral("x0Pu"), 0.1},
                   {QStringLiteral("xdTransientPu"), 0.3},
                   {QStringLiteral("xqTransientPu"), 0.55},
                   {QStringLiteral("td0TransientSeconds"), 8.0},
                   {QStringLiteral("tq0TransientSeconds"), 0.4}}}});
  QString previousGeneratorBus = QStringLiteral("bus6");
  int vbrIndex = 0;
  for (const auto &model : std::vector<std::pair<QString, QString>>{
           {QStringLiteral("bus7"),
            QStringLiteral("synchronous-generator-3vbr")},
           {QStringLiteral("bus8"),
            QStringLiteral("synchronous-generator-5vbr")},
           {QStringLiteral("bus9"),
            QStringLiteral("synchronous-generator-6avbr")},
           {QStringLiteral("bus10"),
            QStringLiteral("synchronous-generator-6bvbr")},
           {QStringLiteral("bus11"),
            QStringLiteral("synchronous-generator-4pcm")},
           {QStringLiteral("bus12"),
            QStringLiteral("synchronous-generator-dq-trapezoidal")},
#ifdef WITH_SUNDIALS
           {QStringLiteral("bus13"),
            QStringLiteral("synchronous-generator-dq-ode")},
           {QStringLiteral("bus14"),
            QStringLiteral("synchronous-generator-vbr")}}) {
#else
           {QStringLiteral("bus13"),
            QStringLiteral("synchronous-generator-vbr")}}) {
#endif
    const QString lineId = QStringLiteral("vbr-line-%1").arg(++vbrIndex);
    smokeComponents.push_back(
        QVariantMap{{QStringLiteral("id"), lineId},
                    {QStringLiteral("kind"), QStringLiteral("pi-line")},
                    {QStringLiteral("terminalCount"), 2},
                    {QStringLiteral("connections"),
                     QStringList{previousGeneratorBus, model.first}},
                    {QStringLiteral("parameters"),
                     QVariantMap{{QStringLiteral("resistanceOhm"), 0.05},
                                 {QStringLiteral("inductanceH"), 0.1e-3},
                                 {QStringLiteral("capacitanceF"), 1e-6}}}});
    const QString id = model.second + QStringLiteral("_1");
    smokeComponents.push_back(QVariantMap{
        {QStringLiteral("id"), id},
        {QStringLiteral("kind"), model.second},
        {QStringLiteral("terminalCount"), 1},
        {QStringLiteral("connections"), QStringList{model.first}},
        {QStringLiteral("parameters"),
         QVariantMap{{QStringLiteral("ratedApparentPowerVA"), 100000.0},
                     {QStringLiteral("activePowerW"), 1000.0},
                     {QStringLiteral("voltageV"), 400.0}}}});
    previousGeneratorBus = model.first;
  }
  for (const auto &inverter : std::vector<std::pair<QString, QString>>{
           {QStringLiteral("gfl_1"), QStringLiteral("gfl")},
           {QStringLiteral("ssn-gfl_1"), QStringLiteral("ssn-gfl")},
           {QStringLiteral("ssn-gfl-split_1"),
            QStringLiteral("ssn-gfl-split")}}) {
    smokeComponents.push_back(QVariantMap{
        {QStringLiteral("id"), inverter.first},
        {QStringLiteral("kind"), inverter.second},
        {QStringLiteral("terminalCount"), 1},
        {QStringLiteral("connections"), QStringList{QStringLiteral("bus2")}},
        {QStringLiteral("parameters"),
         QVariantMap{{QStringLiteral("activePowerW"), 1000.0},
                     {QStringLiteral("reactivePowerVar"), 200.0}}}});
  }
  smokeComponents.push_back(
      QVariantMap{{QStringLiteral("id"), QStringLiteral("series-resistor_1")},
                  {QStringLiteral("kind"), QStringLiteral("series-resistor")},
                  {QStringLiteral("terminalCount"), 2},
                  {QStringLiteral("connections"),
                   QStringList{QStringLiteral("bus1"), QStringLiteral("bus2")}},
                  {QStringLiteral("parameters"),
                   QVariantMap{{QStringLiteral("resistanceOhm"), 50.0}}}});
  smokeComponents.push_back(QVariantMap{
      {QStringLiteral("id"), QStringLiteral("half-decoupling-line_1")},
      {QStringLiteral("kind"), QStringLiteral("half-decoupling-line")},
      {QStringLiteral("terminalCount"), 2},
      {QStringLiteral("connections"),
       QStringList{QStringLiteral("bus1"), QStringLiteral("bus2")}},
      {QStringLiteral("parameters"),
       QVariantMap{{QStringLiteral("resistanceOhm"), 0.5},
                   {QStringLiteral("inductanceH"), 0.01},
                   {QStringLiteral("capacitanceF"), 1e-4}}}});
  smokeComponents.push_back(
      QVariantMap{{QStringLiteral("id"), QStringLiteral("switch_1")},
                  {QStringLiteral("kind"), QStringLiteral("switch")},
                  {QStringLiteral("terminalCount"), 2},
                  {QStringLiteral("connections"),
                   QStringList{QStringLiteral("bus1"), QStringLiteral("bus2")}},
                  {QStringLiteral("parameters"),
                   QVariantMap{{QStringLiteral("openResistanceOhm"), 1e6},
                               {QStringLiteral("closedResistanceOhm"), 1e-3},
                               {QStringLiteral("closed"), false}}}});
  smokeComponents.push_back(QVariantMap{
      {QStringLiteral("id"), QStringLiteral("current-source_1")},
      {QStringLiteral("kind"), QStringLiteral("current-source")},
      {QStringLiteral("terminalCount"), 1},
      {QStringLiteral("connections"), QStringList{QStringLiteral("bus2")}},
      {QStringLiteral("parameters"),
       QVariantMap{{QStringLiteral("activePowerW"), 5000.0},
                   {QStringLiteral("reactivePowerVar"), 1000.0}}}});
  smokeComponents.push_back(QVariantMap{
      {QStringLiteral("id"), QStringLiteral("controlled-current-source_1")},
      {QStringLiteral("kind"), QStringLiteral("controlled-current-source")},
      {QStringLiteral("terminalCount"), 1},
      {QStringLiteral("connections"), QStringList{QStringLiteral("bus2")}},
      {QStringLiteral("parameters"),
       QVariantMap{{QStringLiteral("activePowerW"), 5000.0},
                   {QStringLiteral("reactivePowerVar"), 1000.0}}}});
  smokeComponents.push_back(QVariantMap{
      {QStringLiteral("id"), QStringLiteral("transformer_1")},
      {QStringLiteral("kind"), QStringLiteral("transformer")},
      {QStringLiteral("terminalCount"), 2},
      {QStringLiteral("connections"),
       QStringList{QStringLiteral("bus1"), QStringLiteral("bus2")}},
      {QStringLiteral("parameters"),
       QVariantMap{{QStringLiteral("nominalVoltagePrimaryV"), 400.0},
                   {QStringLiteral("nominalVoltageSecondaryV"), 400.0},
                   {QStringLiteral("ratedPowerVA"), 100000.0},
                   {QStringLiteral("ratioAbs"), 1.0},
                   {QStringLiteral("phaseShiftRad"), 0.0},
                   {QStringLiteral("resistanceOhm"), 0.01},
                   {QStringLiteral("inductanceH"), 0.1e-3}}}});
  smokeComponents.push_back(
      QVariantMap{{QStringLiteral("id"), QStringLiteral("ssn_pi_line_1")},
                  {QStringLiteral("kind"), QStringLiteral("ssn-pi-line")},
                  {QStringLiteral("terminalCount"), 2},
                  {QStringLiteral("connections"),
                   QStringList{QStringLiteral("bus1"), QStringLiteral("bus2")}},
                  {QStringLiteral("parameters"),
                   QVariantMap{{QStringLiteral("resistanceOhm"), 0.05},
                               {QStringLiteral("inductanceH"), 0.1e-3},
                               {QStringLiteral("capacitanceF"), 1e-6}}}});
  smokeComponents.push_back(
      QVariantMap{{QStringLiteral("id"), QStringLiteral("ssn_rlc_1")},
                  {QStringLiteral("kind"), QStringLiteral("ssn-rlc")},
                  {QStringLiteral("terminalCount"), 2},
                  {QStringLiteral("connections"),
                   QStringList{QStringLiteral("bus1"), QStringLiteral("bus2")}},
                  {QStringLiteral("parameters"),
                   QVariantMap{{QStringLiteral("resistanceOhm"), 10.0},
                               {QStringLiteral("inductanceH"), 0.05},
                               {QStringLiteral("capacitanceF"), 15e-6}}}});
  configuration.insert(QStringLiteral("emt3Components"), smokeComponents);
  try {
    const QVariantMap results = DpsimSimulationAdapter{}.run(
        QStringLiteral("EMT"), QStringLiteral("emt3-canvas"), configuration,
        std::make_shared<std::atomic_bool>(false));
    const auto series = results.value(QStringLiteral("plotSeries")).toList();
    const int samples = results.value(QStringLiteral("sampleCount")).toInt();
    bool idealCurrentInitialized = false;
    bool controlledCurrentInitialized = false;
    bool ssnPiLineInitialized = false;
    bool ssnRlcInitialized = false;
    bool ssnGfmInitialized = false;
    bool gflInitialized = false;
    bool ssnGflInitialized = false;
    bool ssnGflSplitInitialized = false;
    bool ssnSynchronousGeneratorInitialized = false;
    bool averageDqVsiInitialized = false;
    bool stateSpaceVsiInitialized = false;
    bool transientStabilityGeneratorInitialized = false;
    bool voltageControlVcoInitialized = false;
    bool reducedOrderVbrGeneratorInitialized = false;
    bool vbr3Initialized = false;
    bool vbr5Initialized = false;
    bool vbr6aInitialized = false;
    bool vbr6bInitialized = false;
    bool pcm4Initialized = false;
    bool dqTrapezoidalGeneratorInitialized = false;
    [[maybe_unused]] bool dqOdeGeneratorInitialized = false;
    bool genericVbrGeneratorInitialized = false;
    bool ssnTransformerInitialized = false;
    bool ssnInductionMotorInitialized = false;
    const auto hasFiniteNonzeroSeries = [&series](const QString &needle) {
      for (const QVariant &entry : series) {
        const QVariantMap plot = entry.toMap();
        if (!plot.value(QStringLiteral("name")).toString().contains(needle))
          continue;
        const QVariantList values =
            plot.value(QStringLiteral("values")).toList();
        bool finite = !values.isEmpty();
        bool nonzero = false;
        for (const QVariant &value : values) {
          bool ok = false;
          const double sample = value.toDouble(&ok);
          finite = finite && ok && std::isfinite(sample);
          nonzero = nonzero || (ok && std::abs(sample) > 1e-6);
        }
        if (finite && nonzero)
          return true;
      }
      return false;
    };
    idealCurrentInitialized = hasFiniteNonzeroSeries(QStringLiteral("i_load3"));
    controlledCurrentInitialized =
        hasFiniteNonzeroSeries(QStringLiteral("i_load4"));
    ssnPiLineInitialized = hasFiniteNonzeroSeries(QStringLiteral("i_line21_0"));
    ssnRlcInitialized = hasFiniteNonzeroSeries(QStringLiteral("i_line22_0"));
    ssnGfmInitialized =
        hasFiniteNonzeroSeries(QStringLiteral("i_generator1_0"));
    gflInitialized = hasFiniteNonzeroSeries(QStringLiteral("i_inverter3_0"));
    ssnGflInitialized = hasFiniteNonzeroSeries(QStringLiteral("i_inverter4_0"));
    ssnGflSplitInitialized =
        hasFiniteNonzeroSeries(QStringLiteral("i_inverter5_0"));
    ssnSynchronousGeneratorInitialized =
        hasFiniteNonzeroSeries(QStringLiteral("i_generator2_0"));
    averageDqVsiInitialized =
        hasFiniteNonzeroSeries(QStringLiteral("i_inverter1_0"));
    stateSpaceVsiInitialized =
        hasFiniteNonzeroSeries(QStringLiteral("i_inverter2_0"));
    transientStabilityGeneratorInitialized = hasFiniteNonzeroSeries(
        QStringLiteral("p_mech_synchronous-generator-transient-stability_1"));
    voltageControlVcoInitialized =
        hasFiniteNonzeroSeries(QStringLiteral("i_generator4_0"));
    reducedOrderVbrGeneratorInitialized =
        hasFiniteNonzeroSeries(QStringLiteral("i_generator5_0"));
    vbr3Initialized = hasFiniteNonzeroSeries(QStringLiteral("i_generator6_0"));
    vbr5Initialized = hasFiniteNonzeroSeries(QStringLiteral("i_generator7_0"));
    vbr6aInitialized = hasFiniteNonzeroSeries(QStringLiteral("i_generator8_0"));
    vbr6bInitialized = hasFiniteNonzeroSeries(QStringLiteral("i_generator9_0"));
    pcm4Initialized = hasFiniteNonzeroSeries(QStringLiteral("i_generator10_0"));
    dqTrapezoidalGeneratorInitialized =
        hasFiniteNonzeroSeries(QStringLiteral("i_generator11_0"));
#ifdef WITH_SUNDIALS
    dqOdeGeneratorInitialized =
        hasFiniteNonzeroSeries(QStringLiteral("i_generator12_0"));
    genericVbrGeneratorInitialized =
        hasFiniteNonzeroSeries(QStringLiteral("i_generator13_0"));
#else
    genericVbrGeneratorInitialized =
        hasFiniteNonzeroSeries(QStringLiteral("i_generator12_0"));
#endif
    ssnTransformerInitialized =
        hasFiniteNonzeroSeries(QStringLiteral("i_transformer2_0"));
    ssnInductionMotorInitialized =
        hasFiniteNonzeroSeries(QStringLiteral("i_load2"));

    QTextStream(stdout)
        << "Generated EMT canvas case completed with " << samples
        << " samples and " << series.size()
        << " plotted signals; current-source PF initialization "
        << (idealCurrentInitialized && controlledCurrentInitialized ? "passed"
                                                                    : "failed")
        << "; SSN PiLine initialization "
        << (ssnPiLineInitialized ? "passed" : "failed")
        << "; SSN series RLC initialization "
        << (ssnRlcInitialized ? "passed" : "failed")
        << "; SSN GFM initialization "
        << (ssnGfmInitialized ? "passed" : "failed")
        << "; GFL family initialization "
        << (gflInitialized && ssnGflInitialized && ssnGflSplitInitialized
                ? "passed"
                : "failed")
        << "; SSN synchronous generator initialization "
        << (ssnSynchronousGeneratorInitialized ? "passed" : "failed")
        << "; average-value VSI initialization "
        << (averageDqVsiInitialized ? "passed" : "failed")
        << "; state-space VSI initialization "
        << (stateSpaceVsiInitialized ? "passed" : "failed")
        << "; transient-stability generator initialization "
        << (transientStabilityGeneratorInitialized ? "passed" : "failed")
        << "; voltage-control VCO initialization "
        << (voltageControlVcoInitialized ? "passed" : "failed")
        << "; fourth-order VBR generator initialization "
        << (reducedOrderVbrGeneratorInitialized ? "passed" : "failed")
        << "; 3rd/5th/6th-order VBR generator initialization "
        << (vbr3Initialized && vbr5Initialized && vbr6aInitialized &&
                    vbr6bInitialized
                ? "passed"
                : "failed")
        << "; fourth-order PCM generator initialization "
        << (pcm4Initialized ? "passed" : "failed")
        << "; dq trapezoidal generator initialization "
        << (dqTrapezoidalGeneratorInitialized ? "passed" : "failed")
#ifdef WITH_SUNDIALS
        << "; dq ODE generator initialization "
        << (dqOdeGeneratorInitialized ? "passed" : "failed")
#endif
        << "; generic VBR generator initialization "
        << (genericVbrGeneratorInitialized ? "passed" : "failed")
        << "; SSN transformer initialization "
        << (ssnTransformerInitialized ? "passed" : "failed")
        << "; SSN induction-motor initialization "
        << (ssnInductionMotorInitialized ? "passed" : "failed") << ".\n";
    return samples > 0 && !series.isEmpty() && idealCurrentInitialized &&
                   controlledCurrentInitialized && ssnPiLineInitialized &&
                   ssnRlcInitialized && ssnGfmInitialized && gflInitialized &&
                   ssnGflInitialized && ssnGflSplitInitialized &&
                   ssnSynchronousGeneratorInitialized &&
                   averageDqVsiInitialized && stateSpaceVsiInitialized &&
                   transientStabilityGeneratorInitialized &&
                   voltageControlVcoInitialized &&
                   reducedOrderVbrGeneratorInitialized && vbr3Initialized &&
                   vbr5Initialized && vbr6aInitialized && vbr6bInitialized &&
                   pcm4Initialized && dqTrapezoidalGeneratorInitialized &&
#ifdef WITH_SUNDIALS
                   dqOdeGeneratorInitialized &&
#endif
                   genericVbrGeneratorInitialized &&
                   ssnTransformerInitialized && ssnInductionMotorInitialized
               ? EXIT_SUCCESS
               : EXIT_FAILURE;
  } catch (const std::exception &error) {
    qCritical().noquote() << "Generated EMT canvas smoke run failed:"
                          << error.what();
    QTextStream(stderr) << "Generated EMT canvas smoke run failed: "
                        << error.what() << '\n';
    return EXIT_FAILURE;
  }
}
