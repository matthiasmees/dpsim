// SPDX-License-Identifier: MPL-2.0

#include "DpsimCimProfileAssessment.h"

#include <QMetaType>
#include <QRegularExpression>

#include <algorithm>

namespace DpsimCimProfileAssessment {

Assessment inspect(const QMap<QString, DpsimCimRdfReader::Object> &objects,
                   const QStringList &observedSchemas) {
  Assessment assessment;
  QStringList unclassifiedProfiles;
  qsizetype fullModelsWithoutProfile = 0;
  bool hasEquipmentProfile = false;
  bool hasTopologyProfile = false;
  bool hasSteadyStateHypothesisProfile = false;
  const QRegularExpression releaseExpression(
      QStringLiteral("/(\\d+\\.\\d+(?:\\.\\d+)?)(?:$|[/?#])"));

  for (auto object = objects.cbegin(); object != objects.cend(); ++object) {
    if (object->type.compare(QStringLiteral("FullModel"),
                             Qt::CaseInsensitive) != 0)
      continue;
    ++assessment.fullModelCount;
    QStringList profiles;
    const QVariant profileValue =
        object->fields.value(QStringLiteral("profile"));
    if (profileValue.metaType().id() == QMetaType::QVariantList) {
      for (const QVariant &entry : profileValue.toList())
        if (!entry.toString().trimmed().isEmpty())
          profiles.push_back(entry.toString().trimmed());
    } else if (!profileValue.toString().trimmed().isEmpty()) {
      profiles.push_back(profileValue.toString().trimmed());
    }
    if (profiles.isEmpty()) {
      ++fullModelsWithoutProfile;
      continue;
    }

    for (const QString &profile : profiles) {
      if (!assessment.profileUris.contains(profile))
        assessment.profileUris.push_back(profile);
      const QString normalized = profile.toLower();
      if (normalized.contains(QStringLiteral("coreequipment")) ||
          normalized.contains(QStringLiteral("equipmentcore")) ||
          normalized.contains(QStringLiteral("/equipment")))
        hasEquipmentProfile = true;
      if (normalized.contains(QStringLiteral("topology")))
        hasTopologyProfile = true;
      if (normalized.contains(QStringLiteral("steadystatehypothesis")))
        hasSteadyStateHypothesisProfile = true;
      const auto knownProfile = [&normalized](const QStringList &tokens) {
        return std::any_of(tokens.cbegin(), tokens.cend(),
                           [&normalized](const QString &token) {
                             return normalized.contains(token);
                           });
      };
      if (!knownProfile(
              {QStringLiteral("equipment"), QStringLiteral("topology"),
               QStringLiteral("steadystatehypothesis"),
               QStringLiteral("statevariables"), QStringLiteral("dynamics"),
               QStringLiteral("diagramlayout"), QStringLiteral("boundary"),
               QStringLiteral("operationalschedule"),
               QStringLiteral("shortcircuit"), QStringLiteral("geographical"),
               QStringLiteral("measurement")}))
        unclassifiedProfiles.push_back(profile);

      const QRegularExpressionMatch releaseMatch =
          releaseExpression.match(profile);
      if (releaseMatch.hasMatch()) {
        const QString release = releaseMatch.captured(1);
        if (!assessment.releases.contains(release))
          assessment.releases.push_back(release);
      }
    }
  }

  if (assessment.fullModelCount == 0)
    return assessment;
  if (fullModelsWithoutProfile > 0)
    assessment.warnings.push_back(
        QStringLiteral("%1 FullModel object(s) do not declare Model.profile")
            .arg(fullModelsWithoutProfile));
  if (!hasEquipmentProfile)
    assessment.warnings.push_back(QStringLiteral(
        "no declared Equipment/CoreEquipment profile was found"));
  if (!hasTopologyProfile)
    assessment.warnings.push_back(
        QStringLiteral("no declared Topology profile was found"));
  if (!hasSteadyStateHypothesisProfile)
    assessment.warnings.push_back(
        QStringLiteral("no declared SteadyStateHypothesis profile was found"));
  if (assessment.releases.isEmpty()) {
    // CGMES 2.4.15 profiles commonly use URIs ending in /3/1 or /4/1;
    // those path numbers identify profile revisions, not the CGMES release.
    // The RDF namespace is the reliable release discriminator in those
    // packages.
    if (observedSchemas.contains(QStringLiteral("CIM16")))
      assessment.releases.push_back(QStringLiteral("2.4.15"));
    else if (observedSchemas.contains(QStringLiteral("CIM100")))
      assessment.releases.push_back(QStringLiteral("3.0"));
    else
      assessment.warnings.push_back(
          QStringLiteral("profile release could not be identified from the "
                         "declared profile URIs or RDF namespace"));
  } else {
    for (const QString &release : assessment.releases)
      if (release != QStringLiteral("2.4.15") &&
          release != QStringLiteral("3.0"))
        assessment.warnings.push_back(
            QStringLiteral("declared profile release %1 is outside the "
                           "verified 2.4.15/3.0 set")
                .arg(release));
    if (assessment.releases.size() > 1)
      assessment.warnings.push_back(
          QStringLiteral("multiple declared profile releases were found: %1")
              .arg(assessment.releases.join(QStringLiteral(", "))));
    if (observedSchemas.isEmpty())
      assessment.warnings.push_back(
          QStringLiteral("the RDF/XML CIM namespace could not be identified"));
    if (assessment.releases.contains(QStringLiteral("3.0")) &&
        observedSchemas.contains(QStringLiteral("CIM16")))
      assessment.warnings.push_back(QStringLiteral(
          "a declared 3.0 profile is paired with the CIM16 RDF namespace"));
    if (assessment.releases.contains(QStringLiteral("2.4.15")) &&
        observedSchemas.contains(QStringLiteral("CIM100")))
      assessment.warnings.push_back(
          QStringLiteral("a declared 2.4.15 profile is paired with the "
                         "CIM100 RDF namespace"));
  }
  if (!unclassifiedProfiles.isEmpty()) {
    unclassifiedProfiles.removeDuplicates();
    assessment.warnings.push_back(
        QStringLiteral("unclassified profile URI(s) need review: %1")
            .arg(unclassifiedProfiles.join(QStringLiteral(", "))));
  }
  return assessment;
}

QString Assessment::status() const {
  if (fullModelCount == 0)
    return QStringLiteral("legacy-no-profile-metadata");
  return warnings.isEmpty() ? QStringLiteral("declared-profiles-reviewed")
                            : QStringLiteral("review-required");
}

} // namespace DpsimCimProfileAssessment
