// SPDX-License-Identifier: MPL-2.0

#include "GuiSimulationPreflight.h"

#include "DpsimCanvasInProcessEmtAdapter.h"
#include "DpsimCanvasNetworkAdapter.h"
#include "DpsimIeee9NetworkAdapter.h"
#include "NetworkValidator.h"

#include <QSet>
#include <QVariantList>

GuiSimulationPreflight::Result
GuiSimulationPreflight::prepare(const QString &mode, const QString &templateId,
                                const QVariantMap &sourceConfiguration,
                                const QVariantMap &loggingOptions) {
  Result result;
  result.configuration = sourceConfiguration;
  result.configuration.insert(QStringLiteral("guiLoggingOptions"),
                              loggingOptions);

  result.validation =
      NetworkValidator::validate(mode, templateId, result.configuration);
  result.warnings =
      result.validation.value(QStringLiteral("warnings")).toStringList();
  result.errors =
      result.validation.value(QStringLiteral("errors")).toStringList();

  if ((mode == QStringLiteral("DP") || mode == QStringLiteral("EMT")) &&
      templateId == QStringLiteral("cim-import")) {
    const QStringList requiredParameters{QStringLiteral("inertiaSeconds"),
                                         QStringLiteral("resistancePu"),
                                         QStringLiteral("xdTransientPu"),
                                         QStringLiteral("xqTransientPu"),
                                         QStringLiteral("xdPu"),
                                         QStringLiteral("xqPu"),
                                         QStringLiteral("td0TransientSeconds"),
                                         QStringLiteral("tq0TransientSeconds"),
                                         QStringLiteral("dampingPu")};
    QStringList affectedGenerators;
    QSet<QString> missingParameters;
    for (const QVariant &value :
         result.configuration.value(QStringLiteral("generators")).toList()) {
      const QVariantMap generator = value.toMap();
      const QVariantMap parameters =
          generator.value(QStringLiteral("modelParameters")).toMap();
      QStringList missing;
      for (const QString &key : requiredParameters)
        if (!parameters.contains(key) || !parameters.value(key).isValid()) {
          missing.push_back(key);
          missingParameters.insert(key);
        }
      if (missing.isEmpty())
        continue;
      const QString label = generator
                                .value(QStringLiteral("displayName"),
                                       generator.value(QStringLiteral("name")))
                                .toString();
      affectedGenerators.push_back(
          label.isEmpty() ? generator.value(QStringLiteral("id")).toString()
                          : label);
    }
    if (!affectedGenerators.isEmpty()) {
      affectedGenerators.sort(Qt::CaseInsensitive);
      QStringList shownGenerators = affectedGenerators.mid(0, 5);
      if (affectedGenerators.size() > shownGenerators.size())
        shownGenerators.push_back(
            QStringLiteral("and %1 more")
                .arg(affectedGenerators.size() - shownGenerators.size()));
      QStringList shownParameters = missingParameters.values();
      shownParameters.sort(Qt::CaseInsensitive);
      result.warnings.push_back(
          QStringLiteral(
              "imported CGMES generator dynamics are incomplete. Missing SSN "
              "machine parameters (%1) affect %2. DP/EMT keeps using the "
              "runner's built-in SSN defaults; confirm these values against "
              "the machine data before interpreting transient results.")
              .arg(shownParameters.join(QStringLiteral(", ")),
                   shownGenerators.join(QStringLiteral(", "))));
    }
  }

  if (!result.errors.isEmpty()) {
    result.failureKind = FailureKind::NetworkValidation;
    return result;
  }

  if (templateId == QStringLiteral("emt3-canvas")) {
    if (mode == QStringLiteral("EMT") || mode == QStringLiteral("EMT-DC")) {
      const QVariantMap translated =
          DpsimCanvasInProcessEmtAdapter::toNetworkConfiguration(
              result.configuration);
      result.errors = translated.value(QStringLiteral("errors")).toStringList();
      if (!result.errors.isEmpty()) {
        result.failureKind = FailureKind::CanvasEmtTranslation;
        return result;
      }
      result.configuration.insert(
          QStringLiteral("_inProcessEmtNetworkConfiguration"),
          translated.value(QStringLiteral("configuration")));
    } else {
      const QVariantMap translated =
          DpsimCanvasNetworkAdapter::toNetworkConfiguration(
              result.configuration);
      result.errors = translated.value(QStringLiteral("errors")).toStringList();
      if (!result.errors.isEmpty()) {
        result.failureKind = FailureKind::CanvasNetworkTranslation;
        return result;
      }
      result.configuration.insert(
          QStringLiteral("_canvasNetworkConfiguration"),
          translated.value(QStringLiteral("configuration")));
    }
  }

  const bool benchmarkNetwork = templateId == QStringLiteral("ieee9-pf") ||
                                templateId == QStringLiteral("ieee39") ||
                                templateId == QStringLiteral("ieee118") ||
                                templateId == QStringLiteral("cim-import");
  const bool hasAddedComponents =
      !result.configuration.value(QStringLiteral("emt3Components"))
           .toList()
           .isEmpty();
  const bool hasScheduledEvents =
      !result.configuration.value(QStringLiteral("events")).toList().isEmpty();
  const bool useNetworkBackendForIeee9Dynamic =
      templateId == QStringLiteral("ieee9-pf") && mode != QStringLiteral("PF");
  if (benchmarkNetwork && (hasAddedComponents || hasScheduledEvents ||
                           useNetworkBackendForIeee9Dynamic)) {
    const QVariantMap networkInput =
        templateId == QStringLiteral("ieee9-pf")
            ? DpsimIeee9NetworkAdapter::dynamicNetworkInput(
                  result.configuration)
            : result.configuration;
    QVariantMap mergeInput = networkInput;
    mergeInput.insert(QStringLiteral("_mergeExistingNetwork"), true);
    const QVariantMap translated =
        DpsimCanvasNetworkAdapter::toNetworkConfiguration(mergeInput);
    result.errors = translated.value(QStringLiteral("errors")).toStringList();
    if (!result.errors.isEmpty()) {
      result.failureKind = FailureKind::BenchmarkNetworkTranslation;
      return result;
    }
    result.configuration.insert(
        QStringLiteral("_canvasNetworkConfiguration"),
        translated.value(QStringLiteral("configuration")));
    result.benchmarkComponentCount =
        result.configuration.value(QStringLiteral("emt3Components"))
            .toList()
            .size();
    result.benchmarkNetworkTranslated = true;
  }

  return result;
}
