#include "CimImportVerifier.h"

#include "DpsimCimNetworkAdapter.h"
#include "DpsimNetworkCaseSpec.h"
#include "DpsimNetworkDcPowerFlow.h"
#include "DpsimNetworkSignalNaming.h"
#include "DpsimTopologyLayout.h"
#include "GuiCimDemoCatalog.h"
#include "GuiCimImportJob.h"
#include "GuiController.h"
#include "GuiPaths.h"
#include "SimulationAdapter.h"

#include <QCoreApplication>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QMap>
#include <QRegularExpression>
#include <QSet>
#include <QTemporaryDir>
#include <QTextStream>
#include <QTimer>
#include <QUrl>

#include <algorithm>
#include <cmath>
#include <exception>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
void verifyVsConverterSsnMapping() {
  using DpsimCimRdfReader::Object;
  QMap<QString, Object> objects;
  objects.insert(QStringLiteral("bus1"),
                 {QStringLiteral("TopologicalNode"),
                  {{QStringLiteral("name"), QStringLiteral("AC bus 1")},
                   {QStringLiteral("nominalVoltage"), 400.0}}});
  objects.insert(QStringLiteral("bus2"),
                 {QStringLiteral("TopologicalNode"),
                  {{QStringLiteral("name"), QStringLiteral("AC bus 2")},
                   {QStringLiteral("nominalVoltage"), 400.0}}});
  objects.insert(QStringLiteral("slack"),
                 {QStringLiteral("ExternalNetworkInjection"),
                  {{QStringLiteral("p"), 0.0},
                   {QStringLiteral("q"), 0.0},
                   {QStringLiteral("ratedS"), 500.0}}});
  objects.insert(
      QStringLiteral("slack-terminal"),
      {QStringLiteral("Terminal"),
       {{QStringLiteral("ConductingEquipment"), QStringLiteral("slack")},
        {QStringLiteral("TopologicalNode"), QStringLiteral("bus1")},
        {QStringLiteral("connected"), QStringLiteral("true")}}});
  objects.insert(QStringLiteral("line"),
                 {QStringLiteral("ACLineSegment"),
                  {{QStringLiteral("name"),
                    QStringLiteral("0447c6f6-c766-11e1-8775-005056c00008 B")},
                   {QStringLiteral("r"), 1.0},
                   {QStringLiteral("x"), 10.0}}});
  objects.insert(
      QStringLiteral("line-terminal-1"),
      {QStringLiteral("Terminal"),
       {{QStringLiteral("ConductingEquipment"), QStringLiteral("line")},
        {QStringLiteral("TopologicalNode"), QStringLiteral("bus1")},
        {QStringLiteral("connected"), QStringLiteral("true")}}});
  objects.insert(
      QStringLiteral("line-terminal-2"),
      {QStringLiteral("Terminal"),
       {{QStringLiteral("ConductingEquipment"), QStringLiteral("line")},
        {QStringLiteral("TopologicalNode"), QStringLiteral("bus2")},
        {QStringLiteral("connected"), QStringLiteral("true")}}});
  objects.insert(QStringLiteral("vsc"),
                 {QStringLiteral("VsConverter"),
                  {{QStringLiteral("name"), QStringLiteral("VSC test")},
                   {QStringLiteral("p"), -40.0},
                   {QStringLiteral("q"), 12.0},
                   {QStringLiteral("baseS"), 100e6},
                   {QStringLiteral("targetUpcc"), 400.0},
                   {QStringLiteral("pPccControl"),
                    QStringLiteral("http://iec.ch/TC57/2013/CIM-schema-cim16#"
                                   "VsPpccControlKind.pPcc")},
                   {QStringLiteral("qPccControl"),
                    QStringLiteral("http://iec.ch/TC57/2013/CIM-schema-cim16#"
                                   "VsQpccControlKind.voltagePcc")}}});
  objects.insert(
      QStringLiteral("vsc-terminal"),
      {QStringLiteral("Terminal"),
       {{QStringLiteral("ConductingEquipment"), QStringLiteral("vsc")},
        {QStringLiteral("TopologicalNode"), QStringLiteral("bus2")},
        {QStringLiteral("connected"), QStringLiteral("true")}}});
  objects.insert(QStringLiteral("csc"),
                 {QStringLiteral("CsConverter"),
                  {{QStringLiteral("name"), QStringLiteral("CSC test")},
                   {QStringLiteral("p"), -10.0},
                   {QStringLiteral("q"), 2.0},
                   {QStringLiteral("baseS"), 30.0}}});
  objects.insert(
      QStringLiteral("csc-terminal"),
      {QStringLiteral("Terminal"),
       {{QStringLiteral("ConductingEquipment"), QStringLiteral("csc")},
        {QStringLiteral("TopologicalNode"), QStringLiteral("bus2")},
        {QStringLiteral("connected"), QStringLiteral("true")}}});
  objects.insert(QStringLiteral("shunt"),
                 {QStringLiteral("LinearShuntCompensator"),
                  {{QStringLiteral("name"), QStringLiteral("Shunt test")},
                   {QStringLiteral("gPerSection"), 1e-5},
                   {QStringLiteral("bPerSection"), 2e-5},
                   {QStringLiteral("normalSections"), 1.0}}});
  objects.insert(
      QStringLiteral("shunt-terminal"),
      {QStringLiteral("Terminal"),
       {{QStringLiteral("ConductingEquipment"), QStringLiteral("shunt")},
        {QStringLiteral("TopologicalNode"), QStringLiteral("bus2")},
        {QStringLiteral("connected"), QStringLiteral("true")}}});

  const auto converted = DpsimCimNetworkAdapter::convert(objects, {}, 1);
  if (!converted.errorTitle.isEmpty())
    throw std::runtime_error(
        (QStringLiteral("VSC CIM fixture failed to import: ") +
         converted.errorMessage)
            .toStdString());
  const QVariantList generators =
      converted.configuration.value(QStringLiteral("generators")).toList();
  const auto vsc = std::find_if(
      generators.cbegin(), generators.cend(), [](const QVariant &value) {
        return value.toMap().value(QStringLiteral("id")).toString() ==
               QStringLiteral("vsc");
      });
  if (vsc == generators.cend())
    throw std::runtime_error("CIM VsConverter was omitted from the AC model.");
  const QVariantMap generator = vsc->toMap();
  const QVariantMap parameters =
      generator.value(QStringLiteral("modelParameters")).toMap();
  if (generator.value(QStringLiteral("modelKind")).toString() !=
          QStringLiteral("ssn-gfl") ||
      generator.value(QStringLiteral("bus")).toString() !=
          QStringLiteral("bus2") ||
      std::abs(generator.value(QStringLiteral("activePowerW")).toDouble() -
               40e6) > 1.0 ||
      std::abs(generator.value(QStringLiteral("reactivePowerVar")).toDouble() +
               12e6) > 1.0 ||
      parameters.value(QStringLiteral("cgmesPControl")).toString() !=
          QStringLiteral("pPcc") ||
      parameters.value(QStringLiteral("cgmesQControl")).toString() !=
          QStringLiteral("voltagePcc") ||
      parameters.value(QStringLiteral("powerFlowRole")).toString() !=
          QStringLiteral("PV") ||
      parameters.value(QStringLiteral("cgmesConverterType")).toString() !=
          QStringLiteral("VsConverter"))
    throw std::runtime_error(
        "CIM VsConverter did not preserve its SSN GFL model, AC terminal, "
        "PQ setpoints, and control metadata.");

  QVariantMap staleDcTargetCase = converted.configuration;
  staleDcTargetCase.insert(
      QStringLiteral("dcBuses"),
      QVariantList{
          QVariantMap{{QStringLiteral("id"), QStringLiteral("dc+")},
                      {QStringLiteral("name"), QStringLiteral("DC+")}},
          QVariantMap{{QStringLiteral("id"), QStringLiteral("dc-")},
                      {QStringLiteral("name"), QStringLiteral("DC-")}}});
  QVariantMap voltageControlledConverter{
      {QStringLiteral("id"), QStringLiteral("vsc")},
      {QStringLiteral("name"), QStringLiteral("VSC test")},
      {QStringLiteral("converterType"), QStringLiteral("VsConverter")},
      {QStringLiteral("acBus"), QStringLiteral("bus2")},
      {QStringLiteral("ratedPowerVA"), 100e6},
      {QStringLiteral("ratedDcVoltageV"), 360e3},
      {QStringLiteral("dcActivePowerInjectionW"), 40e6},
      {QStringLiteral("dcTerminals"),
       QVariantList{QVariantMap{{QStringLiteral("bus"), QStringLiteral("dc+")},
                                {QStringLiteral("sequenceNumber"), 2}},
                    QVariantMap{{QStringLiteral("bus"), QStringLiteral("dc-")},
                                {QStringLiteral("sequenceNumber"), 3}}}},
      {QStringLiteral("controls"),
       QVariantMap{{QStringLiteral("pPccControl"), QStringLiteral("pPcc")},
                   {QStringLiteral("targetUdcV"), 360e3}}}};
  staleDcTargetCase.insert(QStringLiteral("hvdcConverters"),
                           QVariantList{voltageControlledConverter});
  const auto staleTargetParsed = GuiNetworkCase::parse(staleDcTargetCase);
  if (staleTargetParsed.hvdcConverters.size() != 1 ||
      staleTargetParsed.hvdcConverters.front().regulatesDcVoltage)
    throw std::runtime_error(
        "A stale targetUdc overrode the explicit VsConverter pPcc mode.");
  QVariantMap udcControls =
      voltageControlledConverter.value(QStringLiteral("controls")).toMap();
  udcControls.insert(QStringLiteral("pPccControl"), QStringLiteral("udc"));
  voltageControlledConverter.insert(QStringLiteral("controls"), udcControls);
  staleDcTargetCase.insert(QStringLiteral("hvdcConverters"),
                           QVariantList{voltageControlledConverter});
  const auto udcTargetParsed = GuiNetworkCase::parse(staleDcTargetCase);
  if (udcTargetParsed.hvdcConverters.size() != 1 ||
      !udcTargetParsed.hvdcConverters.front().regulatesDcVoltage)
    throw std::runtime_error(
        "VsConverter udc mode did not enable DC-voltage control.");

  const QVariantMap dcCurrentControlCase{
      {QStringLiteral("sourceBus"), QStringLiteral("ac1")},
      {QStringLiteral("buses"),
       QVariantList{
           QVariantMap{{QStringLiteral("id"), QStringLiteral("ac1")},
                       {QStringLiteral("name"), QStringLiteral("AC1")}},
           QVariantMap{{QStringLiteral("id"), QStringLiteral("ac2")},
                       {QStringLiteral("name"), QStringLiteral("AC2")}}}},
      {QStringLiteral("lines"),
       QVariantList{
           QVariantMap{{QStringLiteral("id"), QStringLiteral("ac-line")},
                       {QStringLiteral("from"), QStringLiteral("ac1")},
                       {QStringLiteral("to"), QStringLiteral("ac2")}}}},
      {QStringLiteral("dcBuses"),
       QVariantList{
           QVariantMap{{QStringLiteral("id"), QStringLiteral("dc+")},
                       {QStringLiteral("name"), QStringLiteral("DC+")}},
           QVariantMap{{QStringLiteral("id"), QStringLiteral("dc-")},
                       {QStringLiteral("name"), QStringLiteral("DC-")},
                       {QStringLiteral("grounded"), true}}}},
      {QStringLiteral("hvdcConverters"),
       QVariantList{
           QVariantMap{
               {QStringLiteral("id"), QStringLiteral("vdc-slack")},
               {QStringLiteral("name"), QStringLiteral("Vdc slack")},
               {QStringLiteral("converterType"), QStringLiteral("VsConverter")},
               {QStringLiteral("acBus"), QStringLiteral("ac1")},
               {QStringLiteral("ratedDcVoltageV"), 1000.0},
               {QStringLiteral("dcTerminals"),
                QVariantList{
                    QVariantMap{{QStringLiteral("bus"), QStringLiteral("dc+")},
                                {QStringLiteral("sequenceNumber"), 2}},
                    QVariantMap{{QStringLiteral("bus"), QStringLiteral("dc-")},
                                {QStringLiteral("sequenceNumber"), 3}}}},
               {QStringLiteral("controls"),
                QVariantMap{
                    {QStringLiteral("pPccControl"), QStringLiteral("udc")},
                    {QStringLiteral("targetUdcV"), 1000.0}}}},
           QVariantMap{
               {QStringLiteral("id"), QStringLiteral("csc-rectifier")},
               {QStringLiteral("name"), QStringLiteral("CSC rectifier")},
               {QStringLiteral("converterType"), QStringLiteral("CsConverter")},
               {QStringLiteral("acBus"), QStringLiteral("ac2")},
               {QStringLiteral("ratedDcVoltageV"), 1000.0},
               {QStringLiteral("dcTerminals"),
                QVariantList{
                    QVariantMap{{QStringLiteral("bus"), QStringLiteral("dc+")},
                                {QStringLiteral("sequenceNumber"), 2}},
                    QVariantMap{{QStringLiteral("bus"), QStringLiteral("dc-")},
                                {QStringLiteral("sequenceNumber"), 3}}}},
               {QStringLiteral("controls"),
                QVariantMap{{QStringLiteral("pPccControl"),
                             QStringLiteral("dcCurrent")},
                            {QStringLiteral("targetIdcA"), 2.0},
                            {QStringLiteral("operatingMode"),
                             QStringLiteral("rectifier")}}}},
           QVariantMap{
               {QStringLiteral("id"), QStringLiteral("csc-inverter")},
               {QStringLiteral("name"), QStringLiteral("CSC inverter")},
               {QStringLiteral("converterType"), QStringLiteral("CsConverter")},
               {QStringLiteral("acBus"), QStringLiteral("ac2")},
               {QStringLiteral("ratedDcVoltageV"), 1000.0},
               {QStringLiteral("dcTerminals"),
                QVariantList{
                    QVariantMap{{QStringLiteral("bus"), QStringLiteral("dc+")},
                                {QStringLiteral("sequenceNumber"), 2}},
                    QVariantMap{{QStringLiteral("bus"), QStringLiteral("dc-")},
                                {QStringLiteral("sequenceNumber"), 3}}}},
               {QStringLiteral("controls"),
                QVariantMap{{QStringLiteral("pPccControl"),
                             QStringLiteral("dcCurrent")},
                            {QStringLiteral("targetIdcA"), 0.5},
                            {QStringLiteral("operatingMode"),
                             QStringLiteral("inverter")}}}}}}};
  const GuiNetworkCase::CaseSpec dcCurrentSpec =
      GuiNetworkCase::parse(dcCurrentControlCase);
  const auto dcCurrentFlow = GuiNetworkDcPowerFlow::solve(dcCurrentSpec);
  if (!dcCurrentFlow.converged || dcCurrentFlow.busVoltagesV.size() != 2 ||
      std::abs(dcCurrentFlow.busVoltagesV.front() - 1000.0) > 1e-6 ||
      dcCurrentFlow.maxKclResidualA > 1e-9 ||
      std::abs(dcCurrentFlow.converterPowersW.at(1) - 2000.0) > 1e-6 ||
      std::abs(dcCurrentFlow.converterPowersW.at(2) + 500.0) > 1e-6 ||
      std::abs(dcCurrentFlow.converterPowersW.at(0) + 1500.0) > 1e-6)
    throw std::runtime_error(
        QStringLiteral("CIM DC-current-controlled rectifier/inverter test "
                       "failed (converged=%1, U=[%2], P=[%3], KCL=%4 A): %5")
            .arg(dcCurrentFlow.converged)
            .arg([&]() {
              QStringList values;
              for (double voltage : dcCurrentFlow.busVoltagesV)
                values.push_back(QString::number(voltage, 'g', 8));
              return values.join(QLatin1Char(','));
            }())
            .arg([&]() {
              QStringList values;
              for (double power : dcCurrentFlow.converterPowersW)
                values.push_back(QString::number(power, 'g', 8));
              return values.join(QLatin1Char(','));
            }())
            .arg(dcCurrentFlow.maxKclResidualA, 0, 'g', 8)
            .arg(dcCurrentFlow.error)
            .toStdString());

  const auto csc = std::find_if(
      generators.cbegin(), generators.cend(), [](const QVariant &value) {
        return value.toMap().value(QStringLiteral("id")).toString() ==
               QStringLiteral("csc");
      });
  if (csc == generators.cend() ||
      csc->toMap().value(QStringLiteral("modelKind")).toString() !=
          QStringLiteral("ssn-gfl") ||
      csc->toMap()
              .value(QStringLiteral("modelParameters"))
              .toMap()
              .value(QStringLiteral("cgmesConverterType"))
              .toString() != QStringLiteral("CsConverter"))
    throw std::runtime_error(
        "CIM CsConverter did not preserve its AC current-controlled SSN "
        "equivalent mapping.");
  const GuiNetworkCase::CaseSpec spec =
      GuiNetworkCase::parse(converted.configuration);
  if (spec.lines.empty() || spec.lines.front().name.contains(QStringLiteral(
                                "0447c6f6-c766-11e1-8775-005056c00008")))
    throw std::runtime_error(
        "Opaque CIM equipment identifiers were exposed as canvas/log names.");
  const GuiNetworkResults::SignalNameIndex signalNames(spec);
  const QString controllerSignal = signalNames.humanReadableSignalName(
      QStringLiteral("controller_vsc_active_power_integrator"), false);
  const QString shuntCurrent =
      signalNames.humanReadableSignalName(QStringLiteral("i_shunt_G_0"), false);
  if (!controllerSignal.contains(QStringLiteral("VSC test")) ||
      controllerSignal.contains(QStringLiteral("vsc_")) ||
      !shuntCurrent.contains(QStringLiteral("Shunt test")) ||
      shuntCurrent.contains(QStringLiteral("shunt_G")))
    throw std::runtime_error(
        "CIM converter or shunt logging did not use imported component "
        "names.");
}
} // namespace

int verifyCimImport(const QStringList &arguments) {
  const int cimVerifyIndex =
      arguments.indexOf(QStringLiteral("--verify-cim-import"));
  if (cimVerifyIndex < 0)
    return EXIT_FAILURE;
  try {
    verifyVsConverterSsnMapping();
    GuiController controller;
    QVariantList inputFiles;
    for (int i = cimVerifyIndex + 1; i < arguments.size(); ++i) {
      if (arguments[i].startsWith(QLatin1Char('-')))
        break;
      inputFiles.push_back(QUrl::fromLocalFile(arguments[i]));
    }
    const bool realProfiles = !inputFiles.isEmpty();
    if (!realProfiles) {
      const QString fixture =
          GuiPaths::dataFile(QStringLiteral("test-cim.xml"));
      inputFiles.push_back(QUrl::fromLocalFile(fixture));
    }
    QEventLoop importLoop;
    QObject::connect(&controller, &GuiController::cimImportingChanged,
                     &importLoop, [&controller, &importLoop]() {
                       if (!controller.cimImporting())
                         importLoop.quit();
                     });
    QTimer::singleShot(240000, &importLoop, &QEventLoop::quit);
    controller.importCimFilesAsync(inputFiles);
    if (controller.cimImporting())
      importLoop.exec();
    if (controller.cimImporting())
      throw std::runtime_error("CIM import did not finish before timeout.");
    if (!controller.errorTitle().isEmpty())
      throw std::runtime_error((controller.errorTitle() + QStringLiteral(": ") +
                                controller.errorDetails())
                                   .toStdString());
    const auto exportCimAndWait = [](GuiController &exporter,
                                     const QString &path) {
      QEventLoop exportLoop;
      QObject::connect(&exporter, &GuiController::cimExportingChanged,
                       &exportLoop, [&exporter, &exportLoop]() {
                         if (!exporter.cimExporting())
                           exportLoop.quit();
                       });
      QTimer::singleShot(240000, &exportLoop, &QEventLoop::quit);
      exporter.exportCimAsync(QUrl::fromLocalFile(path));
      if (exporter.cimExporting())
        exportLoop.exec();
      if (exporter.cimExporting())
        throw std::runtime_error("CIM export did not finish before timeout.");
    };
    QVariantMap configuration = controller.configuration();
    QVariantMap logging =
        configuration.value(QStringLiteral("guiLoggingOptions")).toMap();
    logging.insert(QStringLiteral("voltageRms"), true);
    logging.insert(QStringLiteral("currentRms"), true);
    logging.insert(QStringLiteral("powerMeasurements"), true);
    logging.insert(QStringLiteral("powerSetpoints"), true);
    configuration.insert(QStringLiteral("guiLoggingOptions"), logging);
    const qsizetype busCount =
        configuration.value(QStringLiteral("buses")).toList().size();
    const qsizetype lineCount =
        configuration.value(QStringLiteral("lines")).toList().size();
    const qsizetype loadCount =
        configuration.value(QStringLiteral("loads")).toList().size();
    const QVariantList buses =
        configuration.value(QStringLiteral("buses")).toList();
    const QVariantList lines =
        configuration.value(QStringLiteral("lines")).toList();
    const QVariantList transformers =
        configuration.value(QStringLiteral("transformers")).toList();
    const QVariantList loads =
        configuration.value(QStringLiteral("loads")).toList();
    const QVariantList generators =
        configuration.value(QStringLiteral("generators")).toList();
    const QVariantList shunts =
        configuration.value(QStringLiteral("shunts")).toList();
    const QVariantList dcBuses =
        configuration.value(QStringLiteral("dcBuses")).toList();
    const QVariantList dcLines =
        configuration.value(QStringLiteral("dcLines")).toList();
    const QVariantList hvdcConverters =
        configuration.value(QStringLiteral("hvdcConverters")).toList();
    const QString cgmesAssessment =
        configuration.value(QStringLiteral("cgmesProfileAssessment"))
            .toString();
    const QStringList declaredReleases =
        configuration.value(QStringLiteral("cgmesProfileReleases"))
            .toStringList();
    const QStringList declaredProfiles =
        configuration.value(QStringLiteral("cgmesProfileUris")).toStringList();
    if (cgmesAssessment.isEmpty())
      throw std::runtime_error("CIM import did not report a CGMES profile "
                               "compatibility assessment.");
    if (!hvdcConverters.isEmpty()) {
      QSet<QString> importedDcBusIds;
      for (const QVariant &bus : dcBuses)
        importedDcBusIds.insert(
            bus.toMap().value(QStringLiteral("id")).toString());
      for (const QVariant &line : dcLines) {
        const QVariantMap branch = line.toMap();
        if (!importedDcBusIds.contains(
                branch.value(QStringLiteral("from")).toString()) ||
            !importedDcBusIds.contains(
                branch.value(QStringLiteral("to")).toString()))
          throw std::runtime_error(
              "Imported CIM DC line references a missing DC bus.");
      }
      for (const QVariant &converterValue : hvdcConverters) {
        const QVariantMap converter = converterValue.toMap();
        const QString converterId =
            converter.value(QStringLiteral("id")).toString();
        const QVariantMap controls =
            converter.value(QStringLiteral("controls")).toMap();
        if (controls.value(QStringLiteral("qPccControl")).toString() ==
                QStringLiteral("voltagePcc") &&
            converterId != configuration.value(QStringLiteral("slackMachineId"))
                               .toString()) {
          const QVariantList importedGenerators =
              configuration.value(QStringLiteral("generators")).toList();
          const auto generator = std::find_if(
              importedGenerators.cbegin(), importedGenerators.cend(),
              [&converterId](const QVariant &candidate) {
                return candidate.toMap().value(QStringLiteral("id")) ==
                       converterId;
              });
          if (generator == importedGenerators.cend() ||
              generator->toMap()
                      .value(QStringLiteral("modelParameters"))
                      .toMap()
                      .value(QStringLiteral("powerFlowRole"))
                      .toString() != QStringLiteral("PV"))
            throw std::runtime_error(
                "CIM VSC voltagePcc control was not imported as a PV node.");
        }
        const QVariantList terminals =
            converter.value(QStringLiteral("dcTerminals")).toList();
        if (converter.value(QStringLiteral("acBus")).toString().isEmpty() ||
            terminals.isEmpty())
          throw std::runtime_error(
              (QStringLiteral("Imported CIM converter %1 lost its AC/DC "
                              "terminal mapping (AC bus %2, DC terminals %3).")
                   .arg(converter.value(QStringLiteral("id")).toString(),
                        converter.value(QStringLiteral("acBus")).toString())
                   .arg(terminals.size()))
                  .toStdString());
        for (const QVariant &terminal : terminals)
          if (!importedDcBusIds.contains(
                  terminal.toMap().value(QStringLiteral("bus")).toString()))
            throw std::runtime_error(
                "Imported CIM converter terminal references a missing DC bus.");
      }
    }
    if (!realProfiles &&
        (cgmesAssessment != QStringLiteral("declared-profiles-reviewed") ||
         !declaredReleases.contains(QStringLiteral("3.0")) ||
         configuration.value(QStringLiteral("cgmesFullModelCount")).toInt() !=
             3 ||
         !std::any_of(declaredProfiles.cbegin(), declaredProfiles.cend(),
                      [](const QString &profile) {
                        return profile.contains(
                            QStringLiteral("CoreEquipment"));
                      }) ||
         !configuration.value(QStringLiteral("cgmesCompatibilityWarnings"))
              .toStringList()
              .isEmpty()))
      throw std::runtime_error("CGMES profile compatibility metadata was not "
                               "classified correctly for the v3.0 fixture.");
    if (!realProfiles) {
      QFile fixtureFile(GuiPaths::dataFile(QStringLiteral("test-cim.xml")));
      if (!fixtureFile.open(QIODevice::ReadOnly))
        throw std::runtime_error(
            "Could not read the CGMES profile policy fixture.");
      const QByteArray completeFixture = fixtureFile.readAll();
      fixtureFile.close();
      QTemporaryDir profilePolicyDirectory;
      if (!profilePolicyDirectory.isValid())
        throw std::runtime_error(
            "Could not create the CGMES profile policy test directory.");
      const auto checkMissingRequiredProfile = [&completeFixture,
                                                &profilePolicyDirectory](
                                                   const QString &profile,
                                                   const QString &profileName) {
        QByteArray incompleteFixture = completeFixture;
        const QByteArray declaration = "    <md:Model.profile>" +
                                       profile.toUtf8() +
                                       "</md:Model.profile>\n";
        if (!incompleteFixture.contains(declaration))
          throw std::runtime_error(("CGMES test fixture is missing the " +
                                    profileName.toStdString() + " declaration.")
                                       .c_str());
        incompleteFixture.replace(declaration, QByteArray{});
        const QString path = profilePolicyDirectory.filePath(
            QStringLiteral("missing-%1-profile.xml")
                .arg(profileName.toLower().replace(QLatin1Char(' '),
                                                   QLatin1Char('-'))));
        QFile incompleteFile(path);
        if (!incompleteFile.open(QIODevice::WriteOnly) ||
            incompleteFile.write(incompleteFixture) !=
                incompleteFixture.size() ||
            !incompleteFile.flush())
          throw std::runtime_error(("Could not write the missing " +
                                    profileName.toStdString() + " fixture.")
                                       .c_str());
        incompleteFile.close();
        GuiController incompleteController;
        incompleteController.importCim(QUrl::fromLocalFile(path));
        if (!incompleteController.errorTitle().isEmpty())
          throw std::runtime_error(
              ("Missing " + profileName.toStdString() +
               " fixture import failed: " +
               incompleteController.errorDetails().toStdString())
                  .c_str());
        const QVariantMap incompleteConfiguration =
            incompleteController.configuration();
        const QStringList warnings =
            incompleteConfiguration
                .value(QStringLiteral("cgmesCompatibilityWarnings"))
                .toStringList();
        const QString expectedWarning =
            QStringLiteral("no declared %1 profile was found").arg(profileName);
        if (incompleteConfiguration
                    .value(QStringLiteral("cgmesProfileAssessment"))
                    .toString() != QStringLiteral("review-required") ||
            !std::any_of(warnings.cbegin(), warnings.cend(),
                         [&expectedWarning](const QString &warning) {
                           return warning.contains(expectedWarning);
                         }))
          throw std::runtime_error(
              ("Missing " + profileName.toStdString() +
               " profile did not require compatibility review.")
                  .c_str());
      };
      checkMissingRequiredProfile(
          QStringLiteral("http://iec.ch/TC57/ns/CIM/Topology-EU/3.0"),
          QStringLiteral("Topology"));
      checkMissingRequiredProfile(
          QStringLiteral(
              "http://iec.ch/TC57/ns/CIM/SteadyStateHypothesis-EU/3.0"),
          QStringLiteral("SteadyStateHypothesis"));
    }
    if (!declaredProfiles.isEmpty()) {
      std::cout
          << "CGMES profile assessment: " << cgmesAssessment.toStdString()
          << "; release(s): "
          << (declaredReleases.isEmpty()
                  ? "unidentified"
                  : declaredReleases.join(QStringLiteral(", ")).toStdString())
          << "; profile URIs: "
          << declaredProfiles.join(QStringLiteral(", ")).toStdString() << '\n';
      for (const QString &warning :
           configuration.value(QStringLiteral("cgmesCompatibilityWarnings"))
               .toStringList())
        std::cout << "CGMES profile review required: " << warning.toStdString()
                  << '\n';
    }
    QSet<QString> busIds;
    for (const QVariant &busValue : buses) {
      const QVariantMap bus = busValue.toMap();
      const QString id = bus.value(QStringLiteral("id")).toString();
      const double voltage =
          bus.value(QStringLiteral("nominalVoltageV")).toDouble();
      if (id.isEmpty() || busIds.contains(id))
        throw std::runtime_error(
            ("CIM import produced an empty or duplicate bus id: " +
             id.toStdString())
                .c_str());
      if (!std::isfinite(voltage) || voltage <= 0.0)
        throw std::runtime_error(
            ("CIM import produced an invalid nominal voltage for bus " +
             id.toStdString() + ": " + std::to_string(voltage))
                .c_str());
      busIds.insert(id);
    }
    const auto verifyBranches = [&busIds](const QVariantList &branches,
                                          const QString &kind) {
      for (const QVariant &branchValue : branches) {
        const QVariantMap branch = branchValue.toMap();
        const QString from = branch.value(QStringLiteral("from")).toString();
        const QString to = branch.value(QStringLiteral("to")).toString();
        if (from.isEmpty() || to.isEmpty() || from == to ||
            !busIds.contains(from) || !busIds.contains(to))
          throw std::runtime_error(
              ("CIM " + kind.toStdString() +
               " has missing or invalid terminal-to-bus connectivity (from='" +
               from.toStdString() + "', to='" + to.toStdString() +
               "', imported buses=" + std::to_string(busIds.size()) + ").")
                  .c_str());
      }
    };
    verifyBranches(lines, QStringLiteral("line"));
    verifyBranches(transformers, QStringLiteral("transformer"));
    const QString sourceBus =
        configuration.value(QStringLiteral("sourceBus")).toString();
    const QString slackMachineId =
        configuration.value(QStringLiteral("slackMachineId")).toString();
    const double sourceVoltageKv =
        configuration.value(QStringLiteral("sourceVoltageKv")).toDouble();
    if (!busIds.contains(sourceBus) || slackMachineId.isEmpty() ||
        !std::isfinite(sourceVoltageKv) || sourceVoltageKv <= 0.0)
      throw std::runtime_error(
          "CIM import did not preserve a connected slack/reference machine.");
    const auto verifyDeviceBuses = [&busIds](const QVariantList &devices,
                                             const QString &kind) {
      for (const QVariant &deviceValue : devices) {
        const QVariantMap device = deviceValue.toMap();
        if (!busIds.contains(device.value(QStringLiteral("bus")).toString()))
          throw std::runtime_error(
              ("CIM " + kind.toStdString() +
               " is disconnected from the imported bus topology.")
                  .c_str());
      }
    };
    verifyDeviceBuses(loads, QStringLiteral("load"));
    verifyDeviceBuses(generators, QStringLiteral("generator"));
    verifyDeviceBuses(shunts, QStringLiteral("shunt"));
    if (controller.templateId() != QStringLiteral("cim-import") ||
        busCount < 2 || (lineCount == 0 && transformers.isEmpty()))
      throw std::runtime_error(
          QStringLiteral("CIM import produced %1 buses, %2 lines, %3 loads, "
                         "%4 generators, and %5 transformers; status: %6; "
                         "error: %7")
              .arg(busCount)
              .arg(lineCount)
              .arg(loadCount)
              .arg(generators.size())
              .arg(transformers.size())
              .arg(controller.status(), controller.errorDetails())
              .toStdString());
    if (!realProfiles && (busCount != 2 || lineCount != 1 || loadCount != 1))
      throw std::runtime_error(
          "CIM fixture did not produce the expected network.");
    if (!realProfiles &&
        configuration.value(QStringLiteral("slackMachineId")).toString() !=
            QStringLiteral("external_grid"))
      throw std::runtime_error(
          "CIM fallback did not select the external network injection as "
          "the reference source.");
    if (!realProfiles && (shunts.size() != 1 ||
                          std::abs(shunts.first()
                                       .toMap()
                                       .value(QStringLiteral("susceptanceS"))
                                       .toDouble() -
                                   0.00002) > 1e-12))
      throw std::runtime_error(
          "CIM shunt susceptance was not mapped to the connected bus.");
    if (realProfiles) {
      const bool hasValidTransformer = std::any_of(
          transformers.cbegin(), transformers.cend(), [](const QVariant &v) {
            const QVariantMap transformer = v.toMap();
            return transformer.value(QStringLiteral("nominalVoltagePrimaryV"))
                           .toDouble() > 0.0 &&
                   transformer.value(QStringLiteral("nominalVoltageSecondaryV"))
                           .toDouble() > 0.0 &&
                   transformer.value(QStringLiteral("ratedPowerVA"))
                           .toDouble() > 0.0;
          });
      const bool hasRatedGenerator = std::any_of(
          generators.cbegin(), generators.cend(), [](const QVariant &v) {
            return v.toMap().value(QStringLiteral("ratedPowerVA")).toDouble() >
                   0.0;
          });
      if ((!transformers.isEmpty() && !hasValidTransformer) ||
          (!generators.isEmpty() && !hasRatedGenerator))
        throw std::runtime_error(
            "Real CGMES profiles did not map valid transformer nameplates or "
            "generator ratings into connected equipment.");
    }
    if (realProfiles && !generators.isEmpty()) {
      const QString generatorId =
          generators.first().toMap().value(QStringLiteral("id")).toString();
      for (const QString &dynamicMode :
           {QStringLiteral("DP"), QStringLiteral("EMT")}) {
        controller.setMode(dynamicMode);
        const int eventIndex =
            controller.addCanvasEvent(QStringLiteral("setpoint"));
        if (eventIndex < 0)
          throw std::runtime_error(
              ("CIM " + dynamicMode.toStdString() +
               " canvas did not offer the mapped SSN synchronous-generator "
               "mechanical-power event.")
                  .c_str());
        controller.updateCanvasEvent(eventIndex, QStringLiteral("target"),
                                     generatorId);
        const QVariantList guiEvents =
            controller.configuration().value(QStringLiteral("events")).toList();
        const QVariantMap event = guiEvents.at(eventIndex).toMap();
        if (event.value(QStringLiteral("target")).toString() != generatorId ||
            event.value(QStringLiteral("parameter")).toString() !=
                QStringLiteral("activePowerW"))
          throw std::runtime_error(
              ("CIM " + dynamicMode.toStdString() +
               " canvas selected the wrong synchronous-generator event "
               "target.")
                  .c_str());
        controller.removeCanvasEvent(eventIndex);
      }
    }
    DpsimSimulationAdapter adapter;
    const QStringList modes{QStringLiteral("PF"), QStringLiteral("SP"),
                            QStringLiteral("DP"), QStringLiteral("EMT")};
    for (const QString &mode : modes) {
      QVariantMap modeConfiguration = configuration;
      if (mode == QStringLiteral("DP") || mode == QStringLiteral("EMT")) {
        const double frequency =
            configuration.value(QStringLiteral("frequencyHz"), 50.0).toDouble();
        if (mode == QStringLiteral("DP")) {
          // A short positive-sequence run is sufficient to verify DP output;
          // unlike EMT, DP magnitudes and power are already phasor quantities.
          modeConfiguration.insert(QStringLiteral("timeStepSeconds"), 1e-3);
          modeConfiguration.insert(QStringLiteral("simulationTimeSeconds"),
                                   0.02);
        } else {
          // Keep two full cycles for EMT RMS and measured-power verification,
          // with at least 40 samples per cycle for stable window estimates.
          const double safeFrequency = std::max(1.0, frequency);
          const double step = std::min(5e-4, 1.0 / (40.0 * safeFrequency));
          modeConfiguration.insert(QStringLiteral("timeStepSeconds"), step);
          modeConfiguration.insert(QStringLiteral("simulationTimeSeconds"),
                                   2.0 / safeFrequency);
        }
      }
      const QVariantMap result =
          adapter.run(mode, controller.templateId(), modeConfiguration);
      if (mode == QStringLiteral("SP")) {
        const QVariantList voltagePu =
            result.value(QStringLiteral("voltagePu")).toList();
        if (voltagePu.size() != buses.size() ||
            !result.value(QStringLiteral("converged")).toBool())
          throw std::runtime_error(
              "CIM import produced incomplete SP voltage results.");
        for (const QVariant &sample : voltagePu) {
          const double value = sample.toDouble();
          if (!std::isfinite(value) || value <= 0.0)
            throw std::runtime_error(
                "SP returned an invalid CIM bus-voltage magnitude.");
        }
        continue;
      }
      const bool hasResults =
          mode == QStringLiteral("PF")
              ? !result.value(QStringLiteral("voltagePu")).toList().isEmpty()
              : !result.value(QStringLiteral("plotSeries")).toList().isEmpty();
      if (!hasResults)
        throw std::runtime_error(
            ("CIM import produced no " + mode.toStdString() + " plot data.")
                .c_str());
      if (mode != QStringLiteral("PF")) {
        const QVariantList series =
            result.value(QStringLiteral("plotSeries")).toList();
        bool hasFiniteElectricalWaveform = false;
        bool hasCimNamedLoadSignal = loads.isEmpty();
        bool hasMeasuredActivePower = loads.isEmpty();
        bool hasMeasuredReactivePower = loads.isEmpty();
        bool hasVoltageRmsPu = false;
        bool hasVoltageRmsSi = false;
        bool hasCurrentRmsPu = false;
        bool hasCurrentRmsSi = false;
        QStringList loadDisplayNames;
        for (const QVariant &loadValue : loads) {
          const QVariantMap load = loadValue.toMap();
          const QString loadName =
              load.value(QStringLiteral("displayName"),
                         load.value(QStringLiteral("name")))
                  .toString()
                  .trimmed();
          if (!loadName.isEmpty() &&
              !QRegularExpression(
                   QStringLiteral("[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-"
                                  "[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-"
                                  "[0-9a-fA-F]{12}"))
                   .match(loadName)
                   .hasMatch())
            loadDisplayNames.push_back(loadName);
        }
        for (const QVariant &entry : series) {
          const QVariantMap signal = entry.toMap();
          const QString signalName =
              signal.value(QStringLiteral("name")).toString();
          const QVariantList values =
              signal.value(QStringLiteral("values")).toList();
          if (values.size() >= 2) {
            hasVoltageRmsPu |=
                signalName.startsWith(QStringLiteral("Voltage RMS · pu · "));
            hasVoltageRmsSi |=
                signalName.startsWith(QStringLiteral("Voltage RMS · V · "));
            hasCurrentRmsPu |=
                signalName.startsWith(QStringLiteral("Current RMS · pu · "));
            hasCurrentRmsSi |=
                signalName.startsWith(QStringLiteral("Current RMS · A · "));
            if (signalName.startsWith(QStringLiteral("Voltage RMS · ")) ||
                signalName.startsWith(QStringLiteral("Current RMS · "))) {
              for (const QVariant &sample : values)
                if (!std::isfinite(sample.toDouble()) ||
                    sample.toDouble() < 0.0)
                  throw std::runtime_error(
                      ("CIM " + mode.toStdString() +
                       " produced an invalid RMS magnitude for " +
                       signalName.toStdString())
                          .c_str());
            }
          }
          const bool loadPowerSignal =
              signalName.startsWith(QStringLiteral("Active power · ")) ||
              signalName.startsWith(QStringLiteral("Reactive power · ")) ||
              signalName.startsWith(
                  QStringLiteral("Measured active power · ")) ||
              signalName.startsWith(
                  QStringLiteral("Measured reactive power · "));
          if (loadPowerSignal &&
              std::any_of(loadDisplayNames.cbegin(), loadDisplayNames.cend(),
                          [&signalName](const QString &loadName) {
                            return signalName.contains(loadName,
                                                       Qt::CaseInsensitive);
                          }))
            hasCimNamedLoadSignal = true;
          const bool namesImportedLoad = std::any_of(
              loadDisplayNames.cbegin(), loadDisplayNames.cend(),
              [&signalName](const QString &loadName) {
                return signalName.contains(loadName, Qt::CaseInsensitive);
              });
          if (namesImportedLoad &&
              signalName.startsWith(QStringLiteral("Measured active power · ")))
            hasMeasuredActivePower = true;
          if (namesImportedLoad && signalName.startsWith(QStringLiteral(
                                       "Measured reactive power · ")))
            hasMeasuredReactivePower = true;
          const bool electricalSignal =
              signalName.startsWith(QStringLiteral("Voltage at ")) ||
              signalName.startsWith(QStringLiteral("Current in ")) ||
              signalName.startsWith(QStringLiteral("Current from "));
          if (!electricalSignal)
            continue;
          if (values.size() < 2)
            continue;
          double minimum = std::numeric_limits<double>::infinity();
          double maximum = -std::numeric_limits<double>::infinity();
          for (const QVariant &sample : values) {
            const double value = sample.toDouble();
            if (!std::isfinite(value))
              throw std::runtime_error(("CIM " + mode.toStdString() +
                                        " produced a non-finite waveform for " +
                                        signalName.toStdString())
                                           .c_str());
            minimum = std::min(minimum, value);
            maximum = std::max(maximum, value);
          }
          hasFiniteElectricalWaveform |= maximum - minimum > 1e-12;
        }
        if (result.value(QStringLiteral("sampleCount")).toInt() < 2 ||
            !hasFiniteElectricalWaveform || !hasCimNamedLoadSignal ||
            !hasMeasuredActivePower || !hasMeasuredReactivePower ||
            !hasVoltageRmsPu || !hasVoltageRmsSi || !hasCurrentRmsPu ||
            !hasCurrentRmsSi)
          throw std::runtime_error(
              ("CIM " + mode.toStdString() +
               " run did not produce a finite, varying electrical SSN "
               "waveform, per-unit and SI voltage/current RMS magnitudes, and "
               "measured active/reactive power signals for the imported loads.")
                  .c_str());
      }
      if (realProfiles && mode == QStringLiteral("PF") &&
          !result.value(QStringLiteral("converged")).toBool())
        throw std::runtime_error(
            ("The real CGMES CIM power flow did not converge (mismatch " +
             std::to_string(result.value(QStringLiteral("powerFlowMismatchPu"))
                                .toDouble()) +
             " pu, tolerance " +
             std::to_string(
                 result.value(QStringLiteral("powerFlowMismatchTolerancePu"))
                     .toDouble()) +
             ").")
                .c_str());
      std::cout << "CIM " << (realProfiles ? "real profiles " : "fixture ")
                << mode.toStdString() << ": "
                << result.value(QStringLiteral("sampleCount")).toInt()
                << " samples, " << busCount << " buses, " << lineCount
                << " lines, " << loadCount << " loads, " << generators.size()
                << " generators, " << transformers.size() << " transformers"
                << (result.contains(QStringLiteral("converged"))
                        ? (result.value(QStringLiteral("converged")).toBool()
                               ? ", converged\n"
                               : ", not converged (last iterate plotted)\n")
                        : "\n");
    }
    QTemporaryDir roundTripFolder;
    if (!roundTripFolder.isValid())
      throw std::runtime_error("Could not create a temporary folder for the "
                               "CIM round-trip check.");
    const QString exportedPath =
        roundTripFolder.filePath(QStringLiteral("round-trip.xml"));
    QString phaseTestTransformerId;
    if (!transformers.isEmpty()) {
      phaseTestTransformerId =
          transformers.first().toMap().value(QStringLiteral("id")).toString();
      constexpr double phaseTestValue = 0.125;
      if (phaseTestTransformerId.isEmpty() ||
          !controller.setComponentValue(
              QStringLiteral("transformer"), phaseTestTransformerId,
              QStringLiteral("phaseShiftRad"), phaseTestValue))
        throw std::runtime_error(
            "CIM transformer phase shift could not be edited before export.");
      bool phaseValueFound = false;
      for (const QVariant &entry : controller.configuration()
                                       .value(QStringLiteral("transformers"))
                                       .toList()) {
        const QVariantMap transformer = entry.toMap();
        if (transformer.value(QStringLiteral("id")).toString() ==
                phaseTestTransformerId &&
            std::abs(
                transformer.value(QStringLiteral("phaseShiftRad")).toDouble() -
                phaseTestValue) < 1e-12) {
          phaseValueFound = true;
          break;
        }
      }
      if (!phaseValueFound)
        throw std::runtime_error(
            "CIM transformer phase shift edit was not stored in the case.");
    }
    const QVariantMap roundTripSourceConfiguration = controller.configuration();
    exportCimAndWait(controller, exportedPath);
    if (!controller.errorTitle().isEmpty() || !QFileInfo::exists(exportedPath))
      throw std::runtime_error(
          ("CIM export failed: " + controller.errorDetails()).toStdString());
    GuiController roundTripController;
    roundTripController.importCim(QUrl::fromLocalFile(exportedPath));
    if (!roundTripController.errorTitle().isEmpty())
      throw std::runtime_error(
          ("CIM re-import failed: " + roundTripController.errorDetails())
              .toStdString());
    const QVariantMap roundTrip = roundTripController.configuration();
    for (const QString &key :
         {QStringLiteral("buses"), QStringLiteral("lines"),
          QStringLiteral("transformers"), QStringLiteral("loads"),
          QStringLiteral("generators"), QStringLiteral("shunts")}) {
      const QVariantList originalItems =
          roundTripSourceConfiguration.value(key).toList();
      const QVariantList roundTripItems = roundTrip.value(key).toList();
      if (roundTripItems.size() != originalItems.size())
        throw std::runtime_error(
            ("CIM round-trip changed the " + key.toStdString() + " count.")
                .c_str());
      const auto indexByStableIdentity = [&key](const QVariantList &items) {
        QMap<QString, QVariantMap> indexed;
        for (const QVariant &value : items) {
          const QVariantMap item = value.toMap();
          QString identity =
              item.value(QStringLiteral("cgmesMRID")).toString().trimmed();
          if (identity.isEmpty())
            identity = item.value(QStringLiteral("id")).toString().trimmed();
          if (identity.isEmpty() || indexed.contains(identity))
            throw std::runtime_error(
                ("CIM round-trip cannot uniquely identify a " +
                 key.toStdString() + " item.")
                    .c_str());
          indexed.insert(identity, item);
        }
        return indexed;
      };
      const QMap<QString, QVariantMap> originalByIdentity =
          indexByStableIdentity(originalItems);
      const QMap<QString, QVariantMap> restoredByIdentity =
          indexByStableIdentity(roundTripItems);
      if (originalByIdentity.keys() != restoredByIdentity.keys())
        throw std::runtime_error(
            ("CIM round-trip changed stable identities in the " +
             key.toStdString() + " collection.")
                .c_str());
      for (auto originalIt = originalByIdentity.cbegin();
           originalIt != originalByIdentity.cend(); ++originalIt) {
        const QVariantMap original = originalIt.value();
        const QVariantMap restored = restoredByIdentity.value(originalIt.key());
        if (original.value(QStringLiteral("cgmesMRID")) !=
                restored.value(QStringLiteral("cgmesMRID")) ||
            original.value(QStringLiteral("cgmesOriginalName")) !=
                restored.value(QStringLiteral("cgmesOriginalName")))
          throw std::runtime_error(("CIM round-trip changed the source mRID "
                                    "or original name for " +
                                    key.toStdString() + " item " +
                                    originalIt.key().toStdString() + ".")
                                       .c_str());
        if (key == QStringLiteral("generators") &&
            original.value(QStringLiteral("modelParameters")) !=
                restored.value(QStringLiteral("modelParameters")))
          throw std::runtime_error(
              ("CIM round-trip changed dynamic "
               "parameters or DY identity for " +
               original.value(QStringLiteral("name")).toString().toStdString())
                  .c_str());
        if (key == QStringLiteral("transformers") &&
            std::abs(original.value(QStringLiteral("ratioAbs")).toDouble() -
                     restored.value(QStringLiteral("ratioAbs")).toDouble()) >
                1e-8)
          throw std::runtime_error(
              ("CIM round-trip changed winding ratio for " +
               original.value(QStringLiteral("name")).toString().toStdString())
                  .c_str());
        if (key == QStringLiteral("transformers") &&
            std::abs(
                original.value(QStringLiteral("phaseShiftRad")).toDouble() -
                restored.value(QStringLiteral("phaseShiftRad")).toDouble()) >
                1e-10)
          throw std::runtime_error(
              ("CIM round-trip changed phase shift for " +
               original.value(QStringLiteral("name")).toString().toStdString())
                  .c_str());
        if (key == QStringLiteral("lines") &&
            std::abs(
                original.value(QStringLiteral("conductanceS")).toDouble() -
                restored.value(QStringLiteral("conductanceS")).toDouble()) >
                1e-12)
          throw std::runtime_error(
              ("CIM round-trip changed line shunt conductance for " +
               original.value(QStringLiteral("name")).toString().toStdString() +
               " (" +
               std::to_string(
                   original.value(QStringLiteral("conductanceS")).toDouble()) +
               " -> " +
               std::to_string(
                   restored.value(QStringLiteral("conductanceS")).toDouble()) +
               ")")
                  .c_str());
        if (key == QStringLiteral("shunts") &&
            (std::abs(
                 original.value(QStringLiteral("conductanceS")).toDouble() -
                 restored.value(QStringLiteral("conductanceS")).toDouble()) >
                 1e-12 ||
             std::abs(
                 original.value(QStringLiteral("susceptanceS")).toDouble() -
                 restored.value(QStringLiteral("susceptanceS")).toDouble()) >
                 1e-12))
          throw std::runtime_error(
              ("CIM round-trip changed shunt admittance for " +
               original.value(QStringLiteral("name")).toString().toStdString())
                  .c_str());
      }
    }
    if (roundTrip.value(QStringLiteral("slackMachineMRID")) !=
            configuration.value(QStringLiteral("slackMachineMRID")) ||
        roundTrip.value(QStringLiteral("sourceOriginalName")) !=
            configuration.value(QStringLiteral("sourceOriginalName")) ||
        std::abs(
            roundTrip.value(QStringLiteral("frequencyHz")).toDouble() -
            configuration.value(QStringLiteral("frequencyHz")).toDouble()) >
            1e-9)
      throw std::runtime_error(
          "CIM round-trip changed the reference machine, original name, or "
          "system frequency.");
    const QString unnamedProfilePath =
        roundTripFolder.filePath(QStringLiteral("unnamed-topology.xml"));
    const QByteArray unnamedProfile = R"xml(<?xml version="1.0"?>
<rdf:RDF xmlns:rdf="http://www.w3.org/1999/02/22-rdf-syntax-ns#"
 xmlns:cim="http://iec.ch/TC57/CIM-schema-cim16#">
 <cim:BaseVoltage rdf:ID="base20"><cim:BaseVoltage.nominalVoltage>20</cim:BaseVoltage.nominalVoltage></cim:BaseVoltage>
 <cim:VoltageLevel rdf:ID="level"><cim:VoltageLevel.BaseVoltage rdf:resource="#base20"/></cim:VoltageLevel>
 <cim:ConnectivityNode rdf:ID="node_a"><cim:ConnectivityNode.ConnectivityNodeContainer rdf:resource="#level"/></cim:ConnectivityNode>
 <cim:ConnectivityNode rdf:ID="node_b"><cim:ConnectivityNode.ConnectivityNodeContainer rdf:resource="#level"/></cim:ConnectivityNode>
 <cim:ExternalNetworkInjection rdf:ID="grid"><cim:ExternalNetworkInjection.ratedU>20</cim:ExternalNetworkInjection.ratedU></cim:ExternalNetworkInjection>
 <cim:ACLineSegment rdf:ID="branch"><cim:ACLineSegment.r>0.05</cim:ACLineSegment.r><cim:ACLineSegment.x>0.3</cim:ACLineSegment.x></cim:ACLineSegment>
 <cim:EnergyConsumer rdf:ID="consumer"><cim:EnergyConsumer.pfixed>5</cim:EnergyConsumer.pfixed><cim:EnergyConsumer.qfixed>1</cim:EnergyConsumer.qfixed></cim:EnergyConsumer>
 <cim:Terminal rdf:ID="t_grid"><cim:Terminal.ConductingEquipment rdf:resource="#grid"/><cim:Terminal.ConnectivityNode rdf:resource="#node_a"/></cim:Terminal>
 <cim:Terminal rdf:ID="t_branch_a"><cim:Terminal.ConductingEquipment rdf:resource="#branch"/><cim:Terminal.ConnectivityNode rdf:resource="#node_a"/></cim:Terminal>
 <cim:Terminal rdf:ID="t_branch_b"><cim:Terminal.ConductingEquipment rdf:resource="#branch"/><cim:Terminal.ConnectivityNode rdf:resource="#node_b"/></cim:Terminal>
 <cim:Terminal rdf:ID="t_consumer"><cim:Terminal.ConductingEquipment rdf:resource="#consumer"/><cim:Terminal.ConnectivityNode rdf:resource="#node_b"/></cim:Terminal>
</rdf:RDF>)xml";
    QFile unnamedProfileFile(unnamedProfilePath);
    if (!unnamedProfileFile.open(QIODevice::WriteOnly) ||
        unnamedProfileFile.write(unnamedProfile) != unnamedProfile.size() ||
        !unnamedProfileFile.flush())
      throw std::runtime_error("Could not write the unnamed CGMES fixture.");
    unnamedProfileFile.close();
    GuiController unnamedController;
    unnamedController.importCim(QUrl::fromLocalFile(unnamedProfilePath));
    if (!unnamedController.errorTitle().isEmpty())
      throw std::runtime_error(("Unnamed CGMES fixture import failed: " +
                                unnamedController.errorDetails().toStdString())
                                   .c_str());
    const QVariantMap unnamedConfiguration = unnamedController.configuration();
    const QVariantList unnamedBuses =
        unnamedConfiguration.value(QStringLiteral("buses")).toList();
    const QVariantList unnamedLines =
        unnamedConfiguration.value(QStringLiteral("lines")).toList();
    const QVariantList unnamedLoads =
        unnamedConfiguration.value(QStringLiteral("loads")).toList();
    if (unnamedBuses.size() != 2 || unnamedLines.size() != 1 ||
        unnamedLoads.size() != 1 ||
        unnamedBuses.first().toMap().value(QStringLiteral("name")) !=
            QStringLiteral("Bus 1") ||
        unnamedBuses.last().toMap().value(QStringLiteral("name")) !=
            QStringLiteral("Bus 2") ||
        unnamedLines.first().toMap().value(QStringLiteral("name")) !=
            QStringLiteral("Line Bus 1–Bus 2") ||
        unnamedLoads.first().toMap().value(QStringLiteral("name")) !=
            QStringLiteral("Load @ Bus 2") ||
        unnamedConfiguration.value(QStringLiteral("sourceName")) !=
            QStringLiteral("Network injection @ Bus 1"))
      throw std::runtime_error(
          "CGMES naming did not derive readable labels from topology.");
    const QString unnamedExportPath =
        roundTripFolder.filePath(QStringLiteral("unnamed-round-trip.xml"));
    exportCimAndWait(unnamedController, unnamedExportPath);
    if (!unnamedController.errorTitle().isEmpty() ||
        !QFileInfo::exists(unnamedExportPath))
      throw std::runtime_error(
          "Unnamed CGMES export did not write its RDF/XML profile.");
    GuiController unnamedRoundTripController;
    unnamedRoundTripController.importCim(
        QUrl::fromLocalFile(unnamedExportPath));
    const QVariantMap unnamedRoundTrip =
        unnamedRoundTripController.configuration();
    if (!unnamedRoundTripController.errorTitle().isEmpty() ||
        unnamedRoundTrip.value(QStringLiteral("sourceName")) !=
            unnamedConfiguration.value(QStringLiteral("sourceName")))
      throw std::runtime_error(
          "CGMES export/re-import did not preserve generated display names.");
    for (const QString &key : {QStringLiteral("buses"), QStringLiteral("lines"),
                               QStringLiteral("loads")}) {
      const QVariantList originalItems =
          unnamedConfiguration.value(key).toList();
      const QVariantList restoredItems = unnamedRoundTrip.value(key).toList();
      if (originalItems.size() != restoredItems.size())
        throw std::runtime_error(("Unnamed CGMES round-trip changed the " +
                                  key.toStdString() + " count.")
                                     .c_str());
      for (qsizetype item = 0; item < originalItems.size(); ++item) {
        const QVariantMap original = originalItems.at(item).toMap();
        const QVariantMap restored = restoredItems.at(item).toMap();
        if (original.value(QStringLiteral("cgmesMRID")) !=
                restored.value(QStringLiteral("cgmesMRID")) ||
            original.value(QStringLiteral("name")) !=
                restored.value(QStringLiteral("name")))
          throw std::runtime_error(
              ("Unnamed CGMES round-trip changed IDs or labels for " +
               key.toStdString() + ".")
                  .c_str());
      }
    }
    const QVariantMap roundTripPowerFlow = adapter.run(
        QStringLiteral("PF"), QStringLiteral("cim-import"), roundTrip);
    const QVariantList roundTripVoltages =
        roundTripPowerFlow.value(QStringLiteral("voltagePu")).toList();
    const bool hasFiniteRoundTripVoltages =
        std::any_of(roundTripVoltages.cbegin(), roundTripVoltages.cend(),
                    [](const QVariant &voltage) {
                      return std::isfinite(voltage.toDouble());
                    });
    if (roundTripVoltages.size() != buses.size() || !hasFiniteRoundTripVoltages)
      throw std::runtime_error(
          "CIM export/re-import did not produce a voltage result for every "
          "bus.");
    if (!phaseTestTransformerId.isEmpty()) {
      QVariantMap phaseFreeConfiguration = roundTrip;
      QVariantList phaseFreeTransformers =
          phaseFreeConfiguration.value(QStringLiteral("transformers")).toList();
      // Round-trip object IDs may be normalized from a source UUID to its
      // stable mRID by the exporter. Keep using the imported object ID after
      // re-import instead of assuming the pre-export ID survived verbatim.
      const QString roundTripTransformerId =
          phaseFreeTransformers.isEmpty() ? QString{}
                                          : phaseFreeTransformers.first()
                                                .toMap()
                                                .value(QStringLiteral("id"))
                                                .toString();
      bool phaseWasCleared = false;
      for (QVariant &entry : phaseFreeTransformers) {
        QVariantMap transformer = entry.toMap();
        if (transformer.value(QStringLiteral("id")).toString() !=
            roundTripTransformerId)
          continue;
        transformer.insert(QStringLiteral("phaseShiftRad"), 0.0);
        entry = transformer;
        phaseWasCleared = true;
        break;
      }
      if (!phaseWasCleared)
        throw std::runtime_error(
            "The round-tripped transformer phase shift could not be isolated "
            "for the power-flow check.");
      phaseFreeConfiguration.insert(QStringLiteral("transformers"),
                                    phaseFreeTransformers);
      const QVariantMap phaseFreePowerFlow =
          adapter.run(QStringLiteral("PF"), QStringLiteral("cim-import"),
                      phaseFreeConfiguration);
      const QVariantList phaseAngles =
          roundTripPowerFlow.value(QStringLiteral("voltageAngleDeg")).toList();
      const QVariantList phaseFreeAngles =
          phaseFreePowerFlow.value(QStringLiteral("voltageAngleDeg")).toList();
      const qsizetype comparableAngles =
          std::min(phaseAngles.size(), phaseFreeAngles.size());
      double maximumPhaseEffectDeg = 0.0;
      for (qsizetype i = 0; i < comparableAngles; ++i) {
        maximumPhaseEffectDeg = std::max(
            maximumPhaseEffectDeg, std::abs(phaseAngles.at(i).toDouble() -
                                            phaseFreeAngles.at(i).toDouble()));
      }
      if (phaseAngles.size() != buses.size() ||
          phaseFreeAngles.size() != buses.size() ||
          !std::isfinite(maximumPhaseEffectDeg) || maximumPhaseEffectDeg < 1e-4)
        throw std::runtime_error(
            "The edited CIM transformer phase shift did not affect the "
            "power-flow voltage angles.");
    }
    QEventLoop pfRunLoop;
    QObject::connect(&controller, &GuiController::runningChanged, &pfRunLoop,
                     [&controller, &pfRunLoop]() {
                       if (!controller.running())
                         pfRunLoop.quit();
                     });
    QTimer::singleShot(120000, &pfRunLoop, &QEventLoop::quit);
    controller.setMode(QStringLiteral("PF"));
    controller.runSimulation();
    if (controller.running())
      pfRunLoop.exec();
    if (controller.running() || !controller.errorTitle().isEmpty())
      throw std::runtime_error(
          controller.errorDetails().isEmpty()
              ? "The imported CIM power-flow run did not finish."
              : controller.errorDetails().toStdString());
    const bool converged =
        controller.results().value(QStringLiteral("converged")).toBool();
    const QString expectedStatus =
        converged ? QStringLiteral("Power flow converged")
                  : QStringLiteral("Power flow did not converge");
    if (!controller.status().contains(expectedStatus))
      throw std::runtime_error(
          ("The GUI status did not distinguish the CIM power-flow "
           "convergence state. Expected '" +
           expectedStatus + "', got '" + controller.status() + "'.")
              .toStdString());
    return EXIT_SUCCESS;
  } catch (const std::exception &error) {
    std::cerr << "CIM import verification failed: " << error.what() << '\n';
    return EXIT_FAILURE;
  }
}

int verifyCimTestArchiveSuite() {
  QTextStream output(stdout);
  QTextStream errors(stderr);
  const QStringList commandLine = QCoreApplication::arguments();
  const int archiveFilterIndex =
      commandLine.indexOf(QStringLiteral("--cim-test-archive-filter"));
  const QString archiveFilter =
      archiveFilterIndex >= 0 && archiveFilterIndex + 1 < commandLine.size()
          ? commandLine.at(archiveFilterIndex + 1)
          : QString{};
  const int emtStepIndex =
      commandLine.indexOf(QStringLiteral("--cim-test-emt-step"));
  bool emtStepOverrideValid = false;
  const double emtStepOverride =
      emtStepIndex >= 0 && emtStepIndex + 1 < commandLine.size()
          ? commandLine.at(emtStepIndex + 1).toDouble(&emtStepOverrideValid)
          : 0.0;
  if (emtStepOverrideValid &&
      (!std::isfinite(emtStepOverride) || emtStepOverride <= 0.0))
    throw std::runtime_error("CIM archive EMT timestep must be positive.");
  DpsimSimulationAdapter simulationAdapter;
  bool cimImportSupportsSp = false;
  for (const QVariant &templateValue : simulationAdapter.templates()) {
    const QVariantMap entry = templateValue.toMap();
    if (entry.value(QStringLiteral("id")).toString() ==
        QStringLiteral("cim-import")) {
      cimImportSupportsSp = entry.value(QStringLiteral("modes"))
                                .toStringList()
                                .contains(QStringLiteral("SP"));
      break;
    }
  }
  QSet<QString> cimDemoIdsWithSp;
  for (const QVariant &entryValue :
       GuiCimDemoCatalog::networkLibraryEntries()) {
    const QVariantMap entry = entryValue.toMap();
    if (!entry.value(QStringLiteral("isCimDemo")).toBool())
      continue;
    if (!entry.value(QStringLiteral("availableModes"))
             .toStringList()
             .contains(QStringLiteral("SP")))
      throw std::runtime_error(
          (entry.value(QStringLiteral("name")).toString() +
           QStringLiteral(" does not advertise its validated SP mode."))
              .toStdString());
    cimDemoIdsWithSp.insert(
        entry.value(QStringLiteral("cimDemoId")).toString());
  }
  if (!cimImportSupportsSp ||
      cimDemoIdsWithSp != QSet<QString>{QStringLiteral("ieee9"),
                                        QStringLiteral("ieee39"),
                                        QStringLiteral("ieee118")})
    throw std::runtime_error(
        "The CIM import simulation mode and all three built-in CIM demos must "
        "advertise SP.");
  int archiveCount = 0;
  int validatedCount = 0;
  int supportArchiveCount = 0;
  QStringList failures;
  for (const QVariant &entryValue :
       GuiCimDemoCatalog::networkLibraryEntries()) {
    const QVariantMap entry = entryValue.toMap();
    if (!entry.value(QStringLiteral("isCimTestArchive")).toBool())
      continue;
    ++archiveCount;
    const QString name = entry.value(QStringLiteral("name")).toString();
    const QString path = entry.value(QStringLiteral("path")).toString();
    if (!archiveFilter.isEmpty() &&
        !name.contains(archiveFilter, Qt::CaseInsensitive) &&
        !path.contains(archiveFilter, Qt::CaseInsensitive)) {
      --archiveCount;
      continue;
    }
    output << "Checking CIM archive: " << name << '\n';
    output.flush();
    try {
      const auto imported = GuiCimImportJob::run({QUrl::fromLocalFile(path)});
      if (!imported.errorTitle.isEmpty())
        throw std::runtime_error(
            (imported.errorTitle + QStringLiteral(": ") + imported.errorMessage)
                .toStdString());
      QVariantMap configuration = imported.configuration;
      const QVariantList buses =
          configuration.value(QStringLiteral("buses")).toList();
      const QVariantList loads =
          configuration.value(QStringLiteral("loads")).toList();
      if (buses.size() < 2)
        throw std::runtime_error(
            "the imported network has fewer than two buses");

      QVariantMap logging =
          configuration.value(QStringLiteral("guiLoggingOptions")).toMap();
      logging.insert(QStringLiteral("busVoltages"), true);
      logging.insert(QStringLiteral("componentCurrents"), true);
      logging.insert(QStringLiteral("powerMeasurements"), true);
      logging.insert(QStringLiteral("powerSetpoints"), true);
      logging.insert(QStringLiteral("voltageRms"), true);
      logging.insert(QStringLiteral("currentRms"), true);
      configuration.insert(QStringLiteral("guiLoggingOptions"), logging);

      const QVariantMap layout = DpsimTopologyLayout{}.renderLayout(
          QStringLiteral("cim-import"), configuration,
          QStringLiteral("Grid-aware Graphviz"), 1600.0, 900.0);
      if (layout.value(QStringLiteral("positions")).toMap().size() <
          buses.size())
        throw std::runtime_error("the canvas layout omitted imported buses");
      const QVariantList importedHvdcConverters =
          configuration.value(QStringLiteral("hvdcConverters")).toList();
      if (!importedHvdcConverters.isEmpty()) {
        const GuiNetworkCase::CaseSpec hybridCase =
            GuiNetworkCase::parse(configuration);
        int dcVoltageControlledConverters = 0;
        int powerControlledConverters = 0;
        for (const QVariant &converterValue : importedHvdcConverters) {
          const QVariantMap converterMap = converterValue.toMap();
          const QString converterId =
              converterMap.value(QStringLiteral("id")).toString();
          const QString converterType =
              converterMap.value(QStringLiteral("converterType")).toString();
          const QString activeControl =
              converterMap.value(QStringLiteral("controls"))
                  .toMap()
                  .value(QStringLiteral("pPccControl"))
                  .toString();
          const bool expectsDcVoltageControl =
              (converterType == QStringLiteral("VsConverter") &&
               activeControl == QStringLiteral("udc")) ||
              (converterType == QStringLiteral("CsConverter") &&
               activeControl == QStringLiteral("dcVoltage"));
          const auto parsedConverter = std::find_if(
              hybridCase.hvdcConverters.cbegin(),
              hybridCase.hvdcConverters.cend(),
              [&converterId](const GuiNetworkCase::HvdcConverterSpec &item) {
                return item.id == converterId;
              });
          if (parsedConverter == hybridCase.hvdcConverters.cend() ||
              parsedConverter->regulatesDcVoltage != expectsDcVoltageControl ||
              (expectsDcVoltageControl &&
               parsedConverter->dcVoltageSetpoint <= 0.0))
            throw std::runtime_error(
                "CIM converter active-power control mode was not honored by "
                "the DC power-flow model.");
          if (expectsDcVoltageControl)
            ++dcVoltageControlledConverters;
          else if (activeControl == QStringLiteral("pPcc") ||
                   activeControl == QStringLiteral("activePower") ||
                   (converterType == QStringLiteral("CsConverter") &&
                    activeControl == QStringLiteral("dcCurrent")))
            ++powerControlledConverters;
        }
        if (dcVoltageControlledConverters == 0 ||
            powerControlledConverters == 0)
          throw std::runtime_error(
              "HVDC test profile did not exercise a DC-voltage controller and "
              "a power/current-controlled converter.");
        const GuiNetworkDcPowerFlow::Result dcPowerFlow =
            GuiNetworkDcPowerFlow::solve(hybridCase);
        if (!dcPowerFlow.converged || dcPowerFlow.maxKclResidualA > 1e-3)
          throw std::runtime_error(
              (QStringLiteral("Imported CIM DC operating point did not "
                              "converge: %1 (KCL residual %2 A).")
                   .arg(dcPowerFlow.error)
                   .arg(dcPowerFlow.maxKclResidualA, 0, 'g', 8))
                  .toStdString());
        if (hybridCase.dcBuses.size() !=
                static_cast<std::size_t>(
                    configuration.value(QStringLiteral("dcBuses"))
                        .toList()
                        .size()) ||
            hybridCase.dcLines.size() !=
                static_cast<std::size_t>(
                    configuration.value(QStringLiteral("dcLines"))
                        .toList()
                        .size()) ||
            hybridCase.hvdcConverters.size() !=
                static_cast<std::size_t>(importedHvdcConverters.size()))
          throw std::runtime_error(
              "Imported HVDC topology was not retained by the shared case "
              "specification.");
        bool hasResistiveDcSeriesDevice = false;
        bool hasDcShunt = false;
        for (const auto &line : hybridCase.dcLines) {
          if (!(std::isfinite(line.resistance) && line.resistance > 0.0))
            throw std::runtime_error(
                "Imported DC line or series device has invalid resistance.");
          hasResistiveDcSeriesDevice =
              hasResistiveDcSeriesDevice ||
              line.modelKind == QStringLiteral("DCSeriesDevice");
        }
        for (const auto &bus : hybridCase.dcBuses)
          hasDcShunt = hasDcShunt || bus.shuntConductance > 0.0;
        if (name.contains(QStringLiteral("FullGridTestConfiguration_BB_BE_v1"),
                          Qt::CaseInsensitive) &&
            (!hasResistiveDcSeriesDevice || !hasDcShunt))
          throw std::runtime_error(
              "FullGrid DC breaker, series device, or shunt equipment was not "
              "retained in the imported DC network.");
        bool hasGroundReference = false;
        for (std::size_t i = 0; i < hybridCase.dcBuses.size(); ++i) {
          const auto &bus = hybridCase.dcBuses[i];
          hasGroundReference = hasGroundReference || bus.grounded;
          if (!std::isfinite(dcPowerFlow.busVoltagesV[i]) ||
              (bus.grounded && std::abs(dcPowerFlow.busVoltagesV[i]) > 1e-6))
            throw std::runtime_error(
                "Imported CIM DC ground or solved voltage was not preserved.");
        }
        if (!hasGroundReference)
          throw std::runtime_error(
              "Imported HVDC converter network has no DC ground reference.");
        const auto dcBusIndex = [&hybridCase](const QString &id) {
          const auto it = std::find_if(
              hybridCase.dcBuses.cbegin(), hybridCase.dcBuses.cend(),
              [&id](const GuiNetworkCase::DcBusSpec &bus) {
                return bus.id == id;
              });
          if (it == hybridCase.dcBuses.cend())
            throw std::runtime_error(
                "Solved HVDC converter references an unknown DC bus.");
          return static_cast<std::size_t>(
              std::distance(hybridCase.dcBuses.cbegin(), it));
        };
        for (const auto &converter : hybridCase.hvdcConverters)
          if (converter.acBus.isEmpty() || converter.positiveDcBus.isEmpty() ||
              converter.negativeDcBus.isEmpty() ||
              converter.positiveDcBus == converter.negativeDcBus)
            throw std::runtime_error(
                "Imported HVDC converter lost its AC/DC pole mapping in the "
                "shared case specification.");
        for (std::size_t i = 0; i < hybridCase.hvdcConverters.size(); ++i) {
          const auto &converter = hybridCase.hvdcConverters[i];
          const double terminalVoltage =
              dcPowerFlow.busVoltagesV[dcBusIndex(converter.positiveDcBus)] -
              dcPowerFlow.busVoltagesV[dcBusIndex(converter.negativeDcBus)];
          if (!(terminalVoltage > 0.0) || !std::isfinite(terminalVoltage))
            throw std::runtime_error(
                "Imported HVDC converter has a nonpositive solved DC voltage.");
          if (converter.regulatesDcVoltage &&
              std::abs(terminalVoltage - converter.dcVoltageSetpoint) >
                  std::max(1e-3, converter.dcVoltageSetpoint * 1e-8))
            throw std::runtime_error(
                "Imported HVDC DC-voltage controller missed its setpoint.");
          if (!std::isfinite(dcPowerFlow.converterPowersW[i]))
            throw std::runtime_error(
                "Imported HVDC converter operating power is non-finite.");
          if (!converter.regulatesDcVoltage) {
            const bool dcCurrentControlled =
                converter.converterType == QStringLiteral("CsConverter") &&
                converter.controls.value(QStringLiteral("pPccControl"))
                        .toString() == QStringLiteral("dcCurrent");
            double expectedPowerW = converter.activePower;
            if (dcCurrentControlled) {
              bool ok = false;
              double targetIdcA =
                  converter.controls.value(QStringLiteral("targetIdcA"))
                      .toDouble(&ok);
              if (!ok)
                targetIdcA =
                    converter.controls.value(QStringLiteral("targetIdc"))
                        .toDouble(&ok);
              if (ok && std::isfinite(targetIdcA)) {
                const QString operatingMode =
                    converter.controls.value(QStringLiteral("operatingMode"))
                        .toString();
                if (operatingMode == QStringLiteral("rectifier"))
                  targetIdcA = std::abs(targetIdcA);
                else if (operatingMode == QStringLiteral("inverter"))
                  targetIdcA = -std::abs(targetIdcA);
                expectedPowerW = targetIdcA * terminalVoltage;
              }
            }
            if (std::abs(dcPowerFlow.converterPowersW[i] - expectedPowerW) >
                std::max(1.0, std::abs(expectedPowerW) * 1e-9))
              throw std::runtime_error(
                  dcCurrentControlled
                      ? "Imported HVDC DC-current setpoint was not retained."
                      : "Imported HVDC active-power setpoint was not "
                        "retained.");
          }
        }
        double scheduledDcPowerW = 0.0;
        for (double power : dcPowerFlow.converterPowersW)
          scheduledDcPowerW += power;
        double dcLineLossW = 0.0;
        for (const auto &line : hybridCase.dcLines) {
          const double voltageDifference =
              dcPowerFlow.busVoltagesV[dcBusIndex(line.from)] -
              dcPowerFlow.busVoltagesV[dcBusIndex(line.to)];
          dcLineLossW +=
              voltageDifference * voltageDifference / line.resistance;
        }
        if (std::abs(scheduledDcPowerW - dcLineLossW) >
            std::max(1.0, dcLineLossW * 1e-6))
          throw std::runtime_error(
              "Imported HVDC converter dispatch does not balance DC line "
              "losses (DC injections " +
              std::to_string(scheduledDcPowerW) + " W; line losses " +
              std::to_string(dcLineLossW) + " W).");
        output << "Solved DC operating point: "
               << hybridCase.hvdcConverters.size() << " converters, "
               << std::count_if(hybridCase.dcBuses.cbegin(),
                                hybridCase.dcBuses.cend(),
                                [](const GuiNetworkCase::DcBusSpec &bus) {
                                  return bus.grounded;
                                })
               << " grounded return nodes, max KCL residual "
               << dcPowerFlow.maxKclResidualA << " A\n";
      }
      if (configuration.value(QStringLiteral("cgmesSupportOnly")).toBool()) {
        ++supportArchiveCount;
        output << "Imported support archive (canvas only): " << name << " ("
               << buses.size() << " buses; no standalone PF/DP/EMT model)\n";
        output.flush();
        continue;
      }

      DpsimSimulationAdapter adapter;
      const QVariantMap powerFlow = adapter.run(
          QStringLiteral("PF"), QStringLiteral("cim-import"), configuration);
      if (!powerFlow.value(QStringLiteral("converged")).toBool())
        throw std::runtime_error("PF did not converge");

      const QVariantMap singlePhase = adapter.run(
          QStringLiteral("SP"), QStringLiteral("cim-import"), configuration);
      const QVariantList singlePhaseVoltagePu =
          singlePhase.value(QStringLiteral("voltagePu")).toList();
      if (!singlePhase.value(QStringLiteral("converged")).toBool() ||
          singlePhaseVoltagePu.size() != buses.size())
        throw std::runtime_error(
            "SP did not return a voltage magnitude for every imported bus.");
      for (const QVariant &sample : singlePhaseVoltagePu) {
        const double value = sample.toDouble();
        if (!std::isfinite(value) || value <= 0.0)
          throw std::runtime_error(
              "SP returned an invalid CIM bus-voltage magnitude.");
      }

      const double frequency = std::max(
          1.0,
          configuration.value(QStringLiteral("frequencyHz"), 50.0).toDouble());
      const auto inspectLogging = [&loads](const QVariantMap &candidate,
                                           const QString &domain) {
        bool hasMeasuredActivePower = loads.isEmpty();
        bool hasMeasuredReactivePower = loads.isEmpty();
        bool hasVoltageRmsPu = false;
        bool hasVoltageRmsSi = false;
        bool hasCurrentRmsPu = false;
        bool hasCurrentRmsSi = false;
        qsizetype maxMeasuredActivePowerSamples = 0;
        qsizetype maxMeasuredReactivePowerSamples = 0;
        for (const QVariant &signalValue :
             candidate.value(QStringLiteral("plotSeries")).toList()) {
          const QVariantMap signal = signalValue.toMap();
          const QString signalName =
              signal.value(QStringLiteral("name")).toString();
          const QVariantList values =
              signal.value(QStringLiteral("values")).toList();
          if (signalName.startsWith(QStringLiteral("Measured active power · ")))
            maxMeasuredActivePowerSamples =
                std::max(maxMeasuredActivePowerSamples, values.size());
          if (signalName.startsWith(
                  QStringLiteral("Measured reactive power · ")))
            maxMeasuredReactivePowerSamples =
                std::max(maxMeasuredReactivePowerSamples, values.size());
          if (values.size() < 2)
            continue;
          hasVoltageRmsPu |=
              signalName.startsWith(QStringLiteral("Voltage RMS · pu · "));
          hasVoltageRmsSi |=
              signalName.startsWith(QStringLiteral("Voltage RMS · V · "));
          hasCurrentRmsPu |=
              signalName.startsWith(QStringLiteral("Current RMS · pu · "));
          hasCurrentRmsSi |=
              signalName.startsWith(QStringLiteral("Current RMS · A · "));
          for (const QVariant &sample : values)
            if (!std::isfinite(sample.toDouble()) ||
                ((signalName.startsWith(QStringLiteral("Voltage RMS · ")) ||
                  signalName.startsWith(QStringLiteral("Current RMS · "))) &&
                 sample.toDouble() < 0.0))
              throw std::runtime_error(
                  (domain + QStringLiteral(" logged invalid values in ") +
                   signalName)
                      .toStdString());
          hasMeasuredActivePower |=
              signalName.startsWith(QStringLiteral("Measured active power · "));
          hasMeasuredReactivePower |= signalName.startsWith(
              QStringLiteral("Measured reactive power · "));
        }
        const bool complete = hasMeasuredActivePower &&
                              hasMeasuredReactivePower && hasVoltageRmsPu &&
                              hasVoltageRmsSi && hasCurrentRmsPu &&
                              hasCurrentRmsSi;
        return QVariantMap{
            {QStringLiteral("complete"), complete},
            {QStringLiteral("measuredP"), hasMeasuredActivePower},
            {QStringLiteral("measuredQ"), hasMeasuredReactivePower},
            {QStringLiteral("voltagePu"), hasVoltageRmsPu},
            {QStringLiteral("voltageSi"), hasVoltageRmsSi},
            {QStringLiteral("currentPu"), hasCurrentRmsPu},
            {QStringLiteral("currentSi"), hasCurrentRmsSi},
            {QStringLiteral("maxP"), maxMeasuredActivePowerSamples},
            {QStringLiteral("maxQ"), maxMeasuredReactivePowerSamples}};
      };
      for (const QString &mode :
           {QStringLiteral("DP"), QStringLiteral("EMT")}) {
        QVariantMap dynamicConfiguration = configuration;
        if (mode == QStringLiteral("DP")) {
          dynamicConfiguration.insert(QStringLiteral("timeStepSeconds"), 1e-3);
          dynamicConfiguration.insert(QStringLiteral("simulationTimeSeconds"),
                                      0.02);
        } else {
          const double step = emtStepOverrideValid
                                  ? emtStepOverride
                                  : std::min(5e-4, 1.0 / (40.0 * frequency));
          dynamicConfiguration.insert(QStringLiteral("timeStepSeconds"), step);
          dynamicConfiguration.insert(QStringLiteral("simulationTimeSeconds"),
                                      2.0 / frequency);
        }
        QVariantMap dynamic = adapter.run(mode, QStringLiteral("cim-import"),
                                          dynamicConfiguration);
        QVariantMap logging = inspectLogging(dynamic, mode);
        if (mode == QStringLiteral("EMT")) {
          double step =
              dynamicConfiguration.value(QStringLiteral("timeStepSeconds"))
                  .toDouble();
          for (int retry = 0;
               retry < 2 && !logging.value(QStringLiteral("complete")).toBool();
               ++retry) {
            // Some imported networks need a finer EMT integration step for
            // stable phase-resolved power measurements. Retry only when the
            // current result is incomplete, without archive-specific rules.
            step *= 0.2;
            dynamicConfiguration.insert(QStringLiteral("timeStepSeconds"),
                                        step);
            dynamic = adapter.run(mode, QStringLiteral("cim-import"),
                                  dynamicConfiguration);
            logging = inspectLogging(dynamic, mode);
          }
        }
        const QVariantList series =
            dynamic.value(QStringLiteral("plotSeries")).toList();
        if (dynamic.value(QStringLiteral("sampleCount")).toInt() < 2 ||
            series.isEmpty())
          throw std::runtime_error(
              (mode + QStringLiteral(" produced no time-series results."))
                  .toStdString());
        if (!logging.value(QStringLiteral("complete")).toBool())
          throw std::runtime_error(
              (mode +
               QStringLiteral(" omitted measured power or per-unit/SI "
                              "voltage/current RMS magnitudes (measured "
                              "P=%1, measured Q=%2, voltage pu=%3, "
                              "voltage V=%4, current pu=%5, current A=%6).")
                   .arg(logging.value(QStringLiteral("measuredP")).toBool())
                   .arg(logging.value(QStringLiteral("measuredQ")).toBool())
                   .arg(logging.value(QStringLiteral("voltagePu")).toBool())
                   .arg(logging.value(QStringLiteral("voltageSi")).toBool())
                   .arg(logging.value(QStringLiteral("currentPu")).toBool())
                   .arg(logging.value(QStringLiteral("currentSi")).toBool()) +
               QStringLiteral(" Max measured P/Q samples: %1/%2.")
                   .arg(logging.value(QStringLiteral("maxP")).toLongLong())
                   .arg(logging.value(QStringLiteral("maxQ")).toLongLong()))
                  .toStdString());
      }
      ++validatedCount;
      output << "Validated CIM archive: " << name << " (" << buses.size()
             << " buses)\n";
      output.flush();
    } catch (const std::exception &error) {
      failures.push_back(name + QStringLiteral(": ") +
                         QString::fromUtf8(error.what()));
      errors << "Failed CIM archive: " << name << ": " << error.what() << '\n';
      errors.flush();
    }
  }
  output << "CIM test archive validation: " << validatedCount
         << " runnable cases passed; " << supportArchiveCount
         << " support profiles imported and laid out; " << archiveCount
         << " archives scanned.\n";
  for (const QString &failure : failures)
    output << "Unvalidated: " << failure << '\n';
  return archiveCount > 0 && failures.isEmpty() ? EXIT_SUCCESS : EXIT_FAILURE;
}
