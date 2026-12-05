#include "NetworkValidatorVerifier.h"

#include "DpsimEmt3CaseGenerator.h"
#include "GuiController.h"
#include "NetworkValidator.h"

#include <algorithm>
#include <cstdlib>
#include <iostream>

int verifyNetworkValidator() {
  const QVariantMap validConfiguration{
      {QStringLiteral("timeStepSeconds"), 0.001},
      {QStringLiteral("simulationTimeSeconds"), 0.1},
      {QStringLiteral("buses"),
       QVariantList{
           QVariantMap{{QStringLiteral("id"), QStringLiteral("bus1")}}}},
      {QStringLiteral("loads"),
       QVariantList{
           QVariantMap{{QStringLiteral("id"), QStringLiteral("load1")},
                       {QStringLiteral("bus"), QStringLiteral("bus1")}}}},
      {QStringLiteral("generators"),
       QVariantList{
           QVariantMap{{QStringLiteral("id"), QStringLiteral("generator1")},
                       {QStringLiteral("bus"), QStringLiteral("bus1")}}}}};
  const QVariantMap valid = NetworkValidator::validate(
      QStringLiteral("EMT"), QStringLiteral("test"), validConfiguration);
  QVariantMap badEvent{
      {QStringLiteral("type"), QStringLiteral("load-step")},
      {QStringLiteral("target"), QStringLiteral("ghost")},
      {QStringLiteral("parameter"), QStringLiteral("activePowerW")},
      {QStringLiteral("value"), 100.0},
      {QStringLiteral("timeSeconds"), 0.15}};
  QVariantMap invalidConfiguration = validConfiguration;
  invalidConfiguration.insert(QStringLiteral("timeStepSeconds"), 0.0);
  invalidConfiguration.insert(QStringLiteral("events"), QVariantList{badEvent});
  const QVariantMap invalid = NetworkValidator::validate(
      QStringLiteral("EMT"), QStringLiteral("test"), invalidConfiguration);
  const QVariantMap powerFlowEvents = NetworkValidator::validate(
      QStringLiteral("PF"), QStringLiteral("test"), invalidConfiguration);
  QVariantMap excessiveStepsConfiguration = validConfiguration;
  excessiveStepsConfiguration.insert(QStringLiteral("timeStepSeconds"), 1e-8);
  excessiveStepsConfiguration.insert(QStringLiteral("simulationTimeSeconds"),
                                     1.0);
  const QVariantMap excessiveSteps =
      NetworkValidator::validate(QStringLiteral("EMT"), QStringLiteral("test"),
                                 excessiveStepsConfiguration);
  const QVariantMap invalidTopology = NetworkValidator::validate(
      QStringLiteral("EMT"), QStringLiteral("emt3-canvas"),
      QVariantMap{{QStringLiteral("buses"),
                   QVariantList{QVariantMap{
                       {QStringLiteral("id"), QStringLiteral("bus1")}}}},
                  {QStringLiteral("emt3Components"),
                   QVariantList{QVariantMap{
                       {QStringLiteral("id"), QStringLiteral("line_fault")},
                       {QStringLiteral("kind"), QStringLiteral("pi-line")},
                       {QStringLiteral("terminalCount"), 2},
                       {QStringLiteral("connections"),
                        QVariantList{QStringLiteral("bus1"),
                                     QStringLiteral("missing_bus")}}}}}});
  const QVariantMap groundedBranch = NetworkValidator::validate(
      QStringLiteral("EMT"), QStringLiteral("emt3-canvas"),
      QVariantMap{{QStringLiteral("buses"),
                   QVariantList{QVariantMap{
                       {QStringLiteral("id"), QStringLiteral("bus1")}}}},
                  {QStringLiteral("emt3Components"),
                   QVariantList{QVariantMap{
                       {QStringLiteral("id"), QStringLiteral("line_grounded")},
                       {QStringLiteral("kind"), QStringLiteral("pi-line")},
                       {QStringLiteral("terminalCount"), 2},
                       {QStringLiteral("connections"),
                        QVariantList{QStringLiteral("bus1"), QString{}}}}}}});
  const QVariantMap danglingBenchmarkBranch = NetworkValidator::validate(
      QStringLiteral("PF"), QStringLiteral("ieee-test"),
      QVariantMap{
          {QStringLiteral("buses"),
           QVariantList{
               QVariantMap{{QStringLiteral("id"), QStringLiteral("bus1")}},
               QVariantMap{{QStringLiteral("id"), QStringLiteral("bus2")}},
               QVariantMap{{QStringLiteral("id"), QStringLiteral("bus3")}}}},
          {QStringLiteral("lines"),
           QVariantList{QVariantMap{
               {QStringLiteral("id"), QStringLiteral("line_bad")},
               {QStringLiteral("from"), QStringLiteral("bus1")},
               {QStringLiteral("to"), QStringLiteral("missing_bus")}}}},
          {QStringLiteral("transformers"),
           QVariantList{QVariantMap{
               {QStringLiteral("id"), QStringLiteral("transformer1")},
               {QStringLiteral("from"), QStringLiteral("bus1")},
               {QStringLiteral("to"), QStringLiteral("bus2")}}}},
          {QStringLiteral("loads"),
           QVariantList{
               QVariantMap{{QStringLiteral("id"), QStringLiteral("load1")},
                           {QStringLiteral("bus"), QStringLiteral("bus1")}}}},
          {QStringLiteral("generators"),
           QVariantList{
               QVariantMap{{QStringLiteral("id"), QStringLiteral("generator1")},
                           {QStringLiteral("bus"), QStringLiteral("bus2")}}}}});
  QVariantMap missingReferenceConfiguration = validConfiguration;
  missingReferenceConfiguration.remove(QStringLiteral("generators"));
  const QVariantMap missingPowerFlowReference = NetworkValidator::validate(
      QStringLiteral("PF"), QStringLiteral("editable"),
      missingReferenceConfiguration);
  QVariantMap gfmReferenceConfiguration = missingReferenceConfiguration;
  gfmReferenceConfiguration.insert(
      QStringLiteral("emt3Components"),
      QVariantList{
          QVariantMap{{QStringLiteral("id"), QStringLiteral("gfm1")},
                      {QStringLiteral("kind"), QStringLiteral("ssn-gfm")},
                      {QStringLiteral("terminalCount"), 1},
                      {QStringLiteral("connections"),
                       QVariantList{QStringLiteral("bus1")}}}});
  const QVariantMap gfmPowerFlowReference = NetworkValidator::validate(
      QStringLiteral("PF"), QStringLiteral("editable"),
      gfmReferenceConfiguration);
  const QVariantMap unsupportedComponent = NetworkValidator::validate(
      QStringLiteral("EMT"), QStringLiteral("emt3-canvas"),
      QVariantMap{
          {QStringLiteral("buses"),
           QVariantList{
               QVariantMap{{QStringLiteral("id"), QStringLiteral("bus1")}}}},
          {QStringLiteral("emt3Components"),
           QVariantList{QVariantMap{
               {QStringLiteral("id"), QStringLiteral("gen_unavailable")},
               {QStringLiteral("kind"),
                QStringLiteral("synchronous-generator-dq")},
               {QStringLiteral("terminalCount"), 1},
               {QStringLiteral("connections"),
                QVariantList{QStringLiteral("bus1")}}}}}});
  QVariantMap inverterEventConfiguration = validConfiguration;
  inverterEventConfiguration.insert(
      QStringLiteral("buses"),
      QVariantList{
          QVariantMap{{QStringLiteral("id"), QStringLiteral("bus1")}}});
  inverterEventConfiguration.insert(
      QStringLiteral("emt3Components"),
      QVariantList{QVariantMap{
          {QStringLiteral("id"), QStringLiteral("inv1")},
          {QStringLiteral("kind"), QStringLiteral("vsi-average-dq")},
          {QStringLiteral("terminalCount"), 1},
          {QStringLiteral("connections"),
           QVariantList{QStringLiteral("bus1")}}}});
  inverterEventConfiguration.insert(
      QStringLiteral("events"),
      QVariantList{QVariantMap{
          {QStringLiteral("type"), QStringLiteral("setpoint")},
          {QStringLiteral("target"), QStringLiteral("inv1")},
          {QStringLiteral("parameter"), QStringLiteral("reactivePowerVar")},
          {QStringLiteral("value"), -250.0},
          {QStringLiteral("timeSeconds"), 0.05}}});
  const bool inverterEventAccepted =
      NetworkValidator::validate(QStringLiteral("EMT"), QStringLiteral("test"),
                                 inverterEventConfiguration)
          .value(QStringLiteral("errors"))
          .toStringList()
          .isEmpty();
  const bool inverterEventRejectedInDp =
      !NetworkValidator::validate(QStringLiteral("DP"), QStringLiteral("test"),
                                  inverterEventConfiguration)
           .value(QStringLiteral("errors"))
           .toStringList()
           .isEmpty();
  QVariantMap gfmEventConfiguration = inverterEventConfiguration;
  QVariantList gfmComponents =
      gfmEventConfiguration.value(QStringLiteral("emt3Components")).toList();
  QVariantMap gfmComponent = gfmComponents.first().toMap();
  gfmComponent.insert(QStringLiteral("kind"), QStringLiteral("ssn-gfm"));
  gfmComponent.insert(
      QStringLiteral("parameters"),
      QVariantMap{{QStringLiteral("activePowerW"), 10000.0},
                  {QStringLiteral("reactivePowerVar"), 5000.0},
                  {QStringLiteral("ratedApparentPowerVA"), 100000.0}});
  gfmComponents[0] = gfmComponent;
  gfmEventConfiguration.insert(QStringLiteral("emt3Components"), gfmComponents);
  const bool gfmEventAccepted =
      NetworkValidator::validate(QStringLiteral("EMT"),
                                 QStringLiteral("emt3-canvas"),
                                 gfmEventConfiguration)
          .value(QStringLiteral("errors"))
          .toStringList()
          .isEmpty();
  QVariantMap benchmarkGfmEventConfiguration = validConfiguration;
  QVariantList benchmarkGenerators =
      benchmarkGfmEventConfiguration.value(QStringLiteral("generators"))
          .toList();
  benchmarkGenerators.push_back(
      QVariantMap{{QStringLiteral("id"), QStringLiteral("benchmark_gfm")},
                  {QStringLiteral("bus"), QStringLiteral("bus1")},
                  {QStringLiteral("modelKind"), QStringLiteral("ssn-gfm")},
                  {QStringLiteral("ratedPowerVA"), 100000.0}});
  benchmarkGfmEventConfiguration.insert(QStringLiteral("generators"),
                                        benchmarkGenerators);
  benchmarkGfmEventConfiguration.insert(
      QStringLiteral("events"),
      QVariantList{QVariantMap{
          {QStringLiteral("type"), QStringLiteral("setpoint")},
          {QStringLiteral("target"), QStringLiteral("benchmark_gfm")},
          {QStringLiteral("parameter"), QStringLiteral("reactivePowerVar")},
          {QStringLiteral("value"), -250.0},
          {QStringLiteral("timeSeconds"), 0.05}}});
  const bool benchmarkGfmEventAccepted =
      NetworkValidator::validate(QStringLiteral("EMT"),
                                 QStringLiteral("ieee39"),
                                 benchmarkGfmEventConfiguration)
          .value(QStringLiteral("errors"))
          .toStringList()
          .isEmpty();
  const bool benchmarkGfmEventRejectedInDp =
      !NetworkValidator::validate(QStringLiteral("DP"),
                                  QStringLiteral("ieee39"),
                                  benchmarkGfmEventConfiguration)
           .value(QStringLiteral("errors"))
           .toStringList()
           .isEmpty();
  QVariantMap invalidCanvasGfmConfiguration = gfmEventConfiguration;
  invalidCanvasGfmConfiguration.remove(QStringLiteral("events"));
  QVariantList invalidCanvasGfmComponents =
      invalidCanvasGfmConfiguration.value(QStringLiteral("emt3Components"))
          .toList();
  QVariantMap invalidCanvasGfm = invalidCanvasGfmComponents.first().toMap();
  QVariantMap invalidCanvasGfmParameters =
      invalidCanvasGfm.value(QStringLiteral("parameters")).toMap();
  invalidCanvasGfmParameters.insert(QStringLiteral("powerFilterCutoffHz"),
                                    0.0);
  invalidCanvasGfm.insert(QStringLiteral("parameters"),
                          invalidCanvasGfmParameters);
  invalidCanvasGfmComponents[0] = invalidCanvasGfm;
  invalidCanvasGfmConfiguration.insert(QStringLiteral("emt3Components"),
                                       invalidCanvasGfmComponents);
  const QStringList invalidCanvasGfmErrors =
      NetworkValidator::validate(QStringLiteral("DP"),
                                 QStringLiteral("emt3-canvas"),
                                 invalidCanvasGfmConfiguration)
          .value(QStringLiteral("errors"))
          .toStringList();
  QVariantMap invalidNetworkGfmConfiguration = benchmarkGfmEventConfiguration;
  invalidNetworkGfmConfiguration.remove(QStringLiteral("events"));
  QVariantList invalidNetworkGfmGenerators =
      invalidNetworkGfmConfiguration.value(QStringLiteral("generators"))
          .toList();
  QVariantMap invalidNetworkGfm = invalidNetworkGfmGenerators.last().toMap();
  invalidNetworkGfm.insert(
      QStringLiteral("modelParameters"),
      QVariantMap{{QStringLiteral("activeDampingGain"), -1.0}});
  invalidNetworkGfmGenerators.last() = invalidNetworkGfm;
  invalidNetworkGfmConfiguration.insert(QStringLiteral("generators"),
                                        invalidNetworkGfmGenerators);
  const QStringList invalidNetworkGfmErrors =
      NetworkValidator::validate(QStringLiteral("EMT"),
                                 QStringLiteral("ieee39"),
                                 invalidNetworkGfmConfiguration)
          .value(QStringLiteral("errors"))
          .toStringList();
  const bool invalidCanvasGfmControllerRejected =
      invalidCanvasGfmErrors.join(QLatin1Char('\n'))
          .contains(QStringLiteral("GFM 'inv1' has invalid controller"));
  const bool invalidNetworkGfmControllerRejected =
      invalidNetworkGfmErrors.join(QLatin1Char('\n'))
          .contains(QStringLiteral("GFM 'benchmark_gfm' has invalid controller"));
  const QStringList invalidErrors =
      invalid.value(QStringLiteral("errors")).toStringList();
  const QStringList invalidComponentIds =
      invalid.value(QStringLiteral("errorComponentIds")).toStringList();
  const bool validAccepted =
      valid.value(QStringLiteral("errors")).toStringList().isEmpty();
  const bool invalidRejected =
      invalidErrors.size() >= 2 &&
      invalidComponentIds.contains(QStringLiteral("ghost"));
  const bool pfEventRejected =
      powerFlowEvents.value(QStringLiteral("errors"))
          .toStringList()
          .contains(
              QStringLiteral("Scheduled events require DP or EMT because power "
                             "flow has no time axis."));
  const bool excessiveStepsRejected =
      excessiveSteps.value(QStringLiteral("errors"))
          .toStringList()
          .contains(QStringLiteral(
              "Timestep and Runtime require more than 10 million steps, "
              "which exceeds the backend limit. Increase Timestep or "
              "reduce Runtime."));
  const bool danglingBusRejected =
      invalidTopology.value(QStringLiteral("errors"))
          .toStringList()
          .join(QLatin1Char('\n'))
          .contains(QStringLiteral("missing bus 'missing_bus'")) &&
      invalidTopology.value(QStringLiteral("errorComponentIds"))
          .toStringList()
          .contains(QStringLiteral("line_fault"));
  const bool oneBusGroundingAccepted =
      groundedBranch.value(QStringLiteral("errors")).toStringList().isEmpty();
  const bool danglingBenchmarkReferenceRejected =
      danglingBenchmarkBranch.value(QStringLiteral("errors"))
          .toStringList()
          .join(QLatin1Char('\n'))
          .contains(QStringLiteral("Line 'line_bad' references missing bus")) &&
      danglingBenchmarkBranch.value(QStringLiteral("errorComponentIds"))
          .toStringList()
          .contains(QStringLiteral("line_bad")) &&
      danglingBenchmarkBranch.value(QStringLiteral("warnings"))
          .toStringList()
          .join(QLatin1Char('\n'))
          .contains(QStringLiteral("Bus 'bus3' has no connected"));
  GuiController benchmarkValidator;
  QStringList benchmarkValidationErrors;
  for (const QString &benchmarkId :
       {QStringLiteral("ieee9-pf"), QStringLiteral("ieee39"),
        QStringLiteral("ieee118")}) {
    benchmarkValidator.setTemplateId(benchmarkId);
    for (const QString &domain :
         {QStringLiteral("PF"), QStringLiteral("DP"), QStringLiteral("EMT")}) {
      const QVariantMap findings = NetworkValidator::validate(
          domain, benchmarkId, benchmarkValidator.configuration());
      const QStringList errors =
          findings.value(QStringLiteral("errors")).toStringList();
      if (!errors.isEmpty())
        benchmarkValidationErrors
            << QStringLiteral("%1/%2: %3")
                   .arg(benchmarkId, domain, errors.join(QStringLiteral("; ")));
    }
  }
  const bool missingPowerFlowReferenceRejected =
      missingPowerFlowReference.value(QStringLiteral("errors"))
          .toStringList()
          .join(QLatin1Char('\n'))
          .contains(QStringLiteral("Power flow needs a voltage reference"));
  const bool gfmPowerFlowReferenceAccepted =
      gfmPowerFlowReference.value(QStringLiteral("errors"))
          .toStringList()
          .isEmpty();
  const bool unsupportedComponentRejected =
      unsupportedComponent.value(QStringLiteral("errors"))
          .toStringList()
          .join(QLatin1Char('\n'))
          .contains(QStringLiteral("unavailable in the current EMT")) &&
      unsupportedComponent.value(QStringLiteral("errorComponentIds"))
          .toStringList()
          .contains(QStringLiteral("gen_unavailable"));
  GuiController preflightController;
  preflightController.setMode(QStringLiteral("EMT"));
  preflightController.setConfigurationValue(QStringLiteral("timeStepSeconds"),
                                            -1.0);
  preflightController.runSimulation();
  const QStringList preflightLogs = preflightController.logs();
  const bool rejectedBeforeLaunch =
      !preflightController.running() &&
      preflightController.errorTitle() ==
          QStringLiteral("Check the model before running") &&
      preflightController.errorDetails().contains(
          QStringLiteral("Timestep must be a finite number greater than 0")) &&
      std::none_of(preflightLogs.cbegin(), preflightLogs.cend(),
                   [](const QString &line) {
                     return line.contains(QStringLiteral("Starting run "));
                   });
  GuiController disconnectedComponentController;
  disconnectedComponentController.setTemplateId(QStringLiteral("emt3-canvas"));
  disconnectedComponentController.createComponent(QStringLiteral("bus"), 0.25,
                                                  0.5);
  disconnectedComponentController.createComponent(QStringLiteral("bus"), 0.75,
                                                  0.5);
  const QString disconnectedLine =
      disconnectedComponentController.createComponent(QStringLiteral("pi-line"),
                                                      0.5, 0.5);
  disconnectedComponentController.runSimulation();
  const bool disconnectedComponentHighlighted =
      !disconnectedComponentController.running() &&
      disconnectedComponentController.validationComponentIds().contains(
          disconnectedLine);
  GuiController invalidParameterController;
  invalidParameterController.setTemplateId(QStringLiteral("emt3-canvas"));
  const QString parameterBus = invalidParameterController.createComponent(
      QStringLiteral("bus"), 0.5, 0.5);
  const QString invalidSource = invalidParameterController.createComponent(
      QStringLiteral("voltage-source-norton"), 0.5, 0.25);
  invalidParameterController.connectComponent(
      QStringLiteral("voltage-source-norton"), invalidSource, parameterBus, 0);
  invalidParameterController.setComponentValue(
      QStringLiteral("voltage-source-norton"), invalidSource,
      QStringLiteral("resistanceOhm"), 0.0);
  invalidParameterController.runSimulation();
  const bool invalidParameterHighlighted =
      !invalidParameterController.running() &&
      invalidParameterController.validationComponentIds().contains(
          invalidSource) &&
      invalidParameterController.errorDetails().contains(invalidSource);
  GuiController signedPhaseShiftController;
  signedPhaseShiftController.setTemplateId(QStringLiteral("emt3-canvas"));
  const QString phaseBusA = signedPhaseShiftController.createComponent(
      QStringLiteral("bus"), 0.3, 0.5);
  const QString phaseBusB = signedPhaseShiftController.createComponent(
      QStringLiteral("bus"), 0.7, 0.5);
  const QString phaseSource = signedPhaseShiftController.createComponent(
      QStringLiteral("voltage-source"), 0.3, 0.2);
  signedPhaseShiftController.connectComponent(QStringLiteral("voltage-source"),
                                              phaseSource, phaseBusA, 0);
  const QString phaseTransformer = signedPhaseShiftController.createComponent(
      QStringLiteral("transformer"), 0.5, 0.5);
  signedPhaseShiftController.connectComponent(QStringLiteral("transformer"),
                                              phaseTransformer, phaseBusA, 0);
  signedPhaseShiftController.connectComponent(QStringLiteral("transformer"),
                                              phaseTransformer, phaseBusB, 1);
  const QString phaseLine = signedPhaseShiftController.createComponent(
      QStringLiteral("pi-line"), 0.5, 0.3);
  signedPhaseShiftController.connectComponent(QStringLiteral("pi-line"),
                                              phaseLine, phaseBusA, 0);
  signedPhaseShiftController.connectComponent(QStringLiteral("pi-line"),
                                              phaseLine, phaseBusB, 1);
  const bool signedPhaseShiftAccepted =
      signedPhaseShiftController.setComponentValue(
          QStringLiteral("transformer"), phaseTransformer,
          QStringLiteral("phaseShiftRad"), -0.25);
  const bool invalidComponentEditReported =
      !signedPhaseShiftController.setComponentValue(
          QStringLiteral("transformer"), phaseTransformer,
          QStringLiteral("unsupportedParameter"), 1.0) &&
      signedPhaseShiftController.logs()
          .join(QLatin1Char('\n'))
          .contains(QStringLiteral("unsupportedParameter"));
  const QVariantMap phaseNetwork =
      DpsimEmt3CaseGenerator::toNetworkConfiguration(
          signedPhaseShiftController.configuration());
  const QVariantMap translatedConfiguration =
      phaseNetwork.value(QStringLiteral("configuration")).toMap();
  const QVariantList translatedTransformers =
      translatedConfiguration.value(QStringLiteral("transformers")).toList();
  QStringList phaseComponentSummary;
  for (const QVariant &entry : signedPhaseShiftController.configuration()
                                   .value(QStringLiteral("emt3Components"))
                                   .toList()) {
    const QVariantMap component = entry.toMap();
    phaseComponentSummary
        << QStringLiteral("%1:%2:%3")
               .arg(component.value(QStringLiteral("kind")).toString(),
                    component.value(QStringLiteral("id")).toString(),
                    component.value(QStringLiteral("connections"))
                        .toStringList()
                        .join(QLatin1Char(',')));
  }
  const bool signedPhaseShiftPropagated =
      signedPhaseShiftAccepted &&
      phaseNetwork.value(QStringLiteral("errors")).toStringList().isEmpty() &&
      translatedTransformers.size() == 1 &&
      translatedTransformers.front()
              .toMap()
              .value(QStringLiteral("phaseShiftRad"))
              .toDouble() == -0.25;
  if (!validAccepted || !invalidRejected || !pfEventRejected ||
      !excessiveStepsRejected || !rejectedBeforeLaunch ||
      !inverterEventAccepted || !inverterEventRejectedInDp ||
      !gfmEventAccepted || !benchmarkGfmEventAccepted ||
      !benchmarkGfmEventRejectedInDp || !danglingBusRejected ||
      !invalidCanvasGfmControllerRejected ||
      !invalidNetworkGfmControllerRejected ||
      !oneBusGroundingAccepted || !danglingBenchmarkReferenceRejected ||
      !missingPowerFlowReferenceRejected || !gfmPowerFlowReferenceAccepted ||
      !benchmarkValidationErrors.isEmpty() || !unsupportedComponentRejected ||
      !disconnectedComponentHighlighted || !invalidParameterHighlighted ||
      !signedPhaseShiftPropagated || !invalidComponentEditReported) {
    std::cerr
        << "Network validator failed: valid=" << validAccepted
        << ", invalid=" << invalidRejected << ", PF events=" << pfEventRejected
        << ", step limit=" << excessiveStepsRejected
        << ", preflight launch guard=" << rejectedBeforeLaunch
        << ", EMT inverter event=" << inverterEventAccepted
        << ", EMT GFM event=" << gfmEventAccepted
        << ", benchmark generator-list GFM event=" << benchmarkGfmEventAccepted
        << ", benchmark DP GFM rejection=" << benchmarkGfmEventRejectedInDp
        << ", invalid canvas GFM settings="
        << invalidCanvasGfmControllerRejected
        << ", invalid network GFM settings="
        << invalidNetworkGfmControllerRejected
        << ", DP inverter rejection=" << inverterEventRejectedInDp
        << ", dangling bus=" << danglingBusRejected
        << ", one-bus grounded branch=" << oneBusGroundingAccepted
        << ", benchmark dangling references="
        << danglingBenchmarkReferenceRejected << ", valid IEEE cases="
        << benchmarkValidationErrors.join(QStringLiteral(" | ")).toStdString()
        << ", missing PF reference rejected="
        << missingPowerFlowReferenceRejected
        << ", GFM PF reference accepted=" << gfmPowerFlowReferenceAccepted
        << ", unsupported block=" << unsupportedComponentRejected
        << ", disconnected component highlighted="
        << disconnectedComponentHighlighted
        << ", invalid parameter highlighted=" << invalidParameterHighlighted
        << ", signed transformer phase shift propagated="
        << signedPhaseShiftPropagated
        << ", rejected component edit reported=" << invalidComponentEditReported
        << ", phase connections=" << phaseBusA.toStdString() << ","
        << phaseBusB.toStdString() << ", source=" << phaseSource.toStdString()
        << ", transformer=" << phaseTransformer.toStdString()
        << ", translated errors="
        << phaseNetwork.value(QStringLiteral("errors"))
               .toStringList()
               .join(QStringLiteral(" | "))
               .toStdString()
        << ", translated transformer count=" << translatedTransformers.size()
        << ", canvas components="
        << phaseComponentSummary.join(QStringLiteral("; ")).toStdString()
        << '\n';
    return EXIT_FAILURE;
  }
  std::cout << "Network validator: invalid time/events, dangling bus "
               "references in benchmark and native topologies, and "
               "unsupported blocks rejected with component "
               "IDs and highlighted before launch; generator parameter "
               "errors also identify/highlight their component; one-bus "
               "grounded branches accepted; oversized runs rejected before "
               "PF reference sources validated; "
               "solver start; IEEE 9/39/118 pass PF/DP/EMT preflight; "
               "supported VSI/GFM P/Q setpoints accepted in EMT only; signed "
               "transformer phase shift reaches PF/DP network input\n";
  return EXIT_SUCCESS;
}
