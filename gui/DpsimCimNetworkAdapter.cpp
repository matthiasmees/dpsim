#include "DpsimCimNetworkAdapter.h"

#include "DpsimCimRdfReader.h"

#include <QMetaType>
#include <QRegularExpression>

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace DpsimCimNetworkAdapter {

Result convert(const QMap<QString, DpsimCimRdfReader::Object> &objects,
               const QStringList &observedSchemas, qsizetype profileCount) {
  Result result;
  const QStringList &observedCimSchemas = observedSchemas;
  const auto reportError = [&result](const QString &title,
                                     const QString &message,
                                     const QString &guidance) {
    result.errorTitle = title;
    result.errorMessage = message;
    result.errorGuidance = guidance;
  };
  const auto appendLog = [&result](const QString &message) {
    result.messages.push_back(message);
  };
  QStringList declaredCgmesProfiles;
  QStringList declaredCgmesReleases;
  QStringList unclassifiedCgmesProfiles;
  QStringList cgmesCompatibilityWarnings;
  qsizetype fullModelCount = 0;
  qsizetype fullModelsWithoutProfile = 0;
  bool hasEquipmentProfile = false;
  bool hasTopologyProfile = false;
  bool hasSteadyStateHypothesisProfile = false;
  const QRegularExpression cgmesReleaseExpression(
      QStringLiteral("/(\\d+\\.\\d+(?:\\.\\d+)?)(?:$|[/?#])"));
  for (auto object = objects.cbegin(); object != objects.cend(); ++object) {
    if (object->type.compare(QStringLiteral("FullModel"),
                             Qt::CaseInsensitive) != 0)
      continue;
    ++fullModelCount;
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
      if (!declaredCgmesProfiles.contains(profile))
        declaredCgmesProfiles.push_back(profile);
      const QString normalized = profile.toLower();
      if (normalized.contains(QStringLiteral("coreequipment")) ||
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
        unclassifiedCgmesProfiles.push_back(profile);
      const QRegularExpressionMatch releaseMatch =
          cgmesReleaseExpression.match(profile);
      if (releaseMatch.hasMatch()) {
        const QString release = releaseMatch.captured(1);
        if (!declaredCgmesReleases.contains(release))
          declaredCgmesReleases.push_back(release);
      }
    }
  }
  if (fullModelCount > 0) {
    if (fullModelsWithoutProfile > 0)
      cgmesCompatibilityWarnings.push_back(
          QStringLiteral("%1 FullModel object(s) do not declare Model.profile")
              .arg(fullModelsWithoutProfile));
    if (!hasEquipmentProfile)
      cgmesCompatibilityWarnings.push_back(QStringLiteral(
          "no declared Equipment/CoreEquipment profile was found"));
    if (!hasTopologyProfile)
      cgmesCompatibilityWarnings.push_back(
          QStringLiteral("no declared Topology profile was found"));
    if (!hasSteadyStateHypothesisProfile)
      cgmesCompatibilityWarnings.push_back(QStringLiteral(
          "no declared SteadyStateHypothesis profile was found"));
    if (declaredCgmesReleases.isEmpty())
      cgmesCompatibilityWarnings.push_back(
          QStringLiteral("profile release could not be identified from the "
                         "declared profile URIs"));
    else {
      for (const QString &release : declaredCgmesReleases)
        if (release != QStringLiteral("2.4.15") &&
            release != QStringLiteral("3.0"))
          cgmesCompatibilityWarnings.push_back(
              QStringLiteral("declared profile release %1 is outside the "
                             "verified 2.4.15/3.0 set")
                  .arg(release));
      if (declaredCgmesReleases.size() > 1)
        cgmesCompatibilityWarnings.push_back(
            QStringLiteral("multiple declared profile releases were found: %1")
                .arg(declaredCgmesReleases.join(QStringLiteral(", "))));
      if (observedCimSchemas.isEmpty())
        cgmesCompatibilityWarnings.push_back(QStringLiteral(
            "the RDF/XML CIM namespace could not be identified"));
      if (declaredCgmesReleases.contains(QStringLiteral("3.0")) &&
          observedCimSchemas.contains(QStringLiteral("CIM16")))
        cgmesCompatibilityWarnings.push_back(QStringLiteral(
            "a declared 3.0 profile is paired with the CIM16 RDF namespace"));
      if (declaredCgmesReleases.contains(QStringLiteral("2.4.15")) &&
          observedCimSchemas.contains(QStringLiteral("CIM100")))
        cgmesCompatibilityWarnings.push_back(
            QStringLiteral("a declared 2.4.15 profile is paired with the "
                           "CIM100 RDF namespace"));
    }
    if (!unclassifiedCgmesProfiles.isEmpty()) {
      unclassifiedCgmesProfiles.removeDuplicates();
      cgmesCompatibilityWarnings.push_back(
          QStringLiteral("unclassified profile URI(s) need review: %1")
              .arg(unclassifiedCgmesProfiles.join(QStringLiteral(", "))));
    }
  }
  auto numeric = [](const QVariantMap &map, const QStringList &keys,
                    double fallback = 0.0) {
    for (const QString &key : keys) {
      bool ok = false;
      const double value = map.value(key).toString().toDouble(&ok);
      if (ok && std::isfinite(value))
        return value;
    }
    return fallback;
  };
  QVariantList buses, lines, transformers, loads, generators, shunts;
  QMap<QString, QString> names;
  QMap<QString, QString> mrids;
  QMap<QString, QVariantMap> objectFields;
  for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
    names.insert(it.key(),
                 it->fields.value(QStringLiteral("name")).toString().trimmed());
    const QString mrid =
        it->fields.value(QStringLiteral("mRID")).toString().trimmed();
    mrids.insert(it.key(), mrid.isEmpty()
                               ? it.key()
                               : DpsimCimRdfReader::cleanReference(mrid));
    objectFields.insert(it.key(), it->fields);
  }
  QMap<QString, double> baseFrequencyById;
  for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
    if (it->type != QStringLiteral("BaseFrequency"))
      continue;
    const double frequency =
        numeric(it->fields, {QStringLiteral("nominalFrequency")});
    if (std::isfinite(frequency) && frequency > 0.0 && frequency <= 1000.0)
      baseFrequencyById.insert(it.key(), frequency);
  }
  auto equipmentFrequency = [&](const QString &equipmentId) {
    const QString baseFrequencyId = objectFields.value(equipmentId)
                                        .value(QStringLiteral("BaseFrequency"))
                                        .toString();
    return baseFrequencyById.value(baseFrequencyId, 0.0);
  };
  double systemFrequencyHz = 0.0;
  bool conflictingBaseFrequencies = false;
  auto includeSystemFrequency = [&](double frequency) {
    if (!(std::isfinite(frequency) && frequency > 0.0))
      return;
    if (systemFrequencyHz <= 0.0) {
      systemFrequencyHz = frequency;
    } else if (std::abs(systemFrequencyHz - frequency) > 1e-6) {
      conflictingBaseFrequencies = true;
    }
  };
  for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
    if (it->type == QStringLiteral("ACLineSegment") ||
        it->type == QStringLiteral("PowerTransformer"))
      includeSystemFrequency(equipmentFrequency(it.key()));
  }
  if (systemFrequencyHz <= 0.0 && baseFrequencyById.size() == 1)
    systemFrequencyHz = baseFrequencyById.cbegin().value();
  if (conflictingBaseFrequencies) {
    reportError(
        QStringLiteral("Inconsistent CGMES base frequencies"),
        QStringLiteral("Connected AC equipment references different base "
                       "frequencies; the GUI cannot convert their reactances "
                       "to one consistent network model."),
        QStringLiteral("Use a CGMES profile set with one consistent AC "
                       "system frequency."));
    return result;
  }
  if (systemFrequencyHz <= 0.0) {
    systemFrequencyHz = 50.0;
    appendLog(QStringLiteral(
        "CGMES does not specify BaseFrequency; using the 50 Hz default."));
  }
  auto frequencyForEquipment = [&](const QString &equipmentId) {
    const double frequency = equipmentFrequency(equipmentId);
    return frequency > 0.0 ? frequency : systemFrequencyHz;
  };
  auto ratioTapFactor = [&](const QVariantMap &transformerEnd) {
    const QString tapChangerId =
        transformerEnd.value(QStringLiteral("RatioTapChanger")).toString();
    if (tapChangerId.isEmpty())
      return 1.0;
    const QVariantMap tapChanger = objectFields.value(tapChangerId);
    bool stepOk = false;
    const double step =
        tapChanger.value(QStringLiteral("step")).toString().toDouble(&stepOk);
    const double neutralStep =
        numeric(tapChanger, {QStringLiteral("neutralStep")}, 0.0);
    const double stepVoltageIncrement =
        numeric(tapChanger, {QStringLiteral("stepVoltageIncrement")});
    double ratio = 0.0;
    if (stepOk && std::isfinite(step) && step > 0.5 && step < 1.5 &&
        std::abs(step - std::round(step)) > 1e-6) {
      // Some CIM exports encode the current ratio directly in `step`.
      ratio = step;
    } else if (stepOk && std::isfinite(step) &&
               std::isfinite(stepVoltageIncrement) &&
               stepVoltageIncrement > 0.0) {
      // In the CIM tap-position form, the step increment is expressed as a
      // percent per step relative to the neutral position.
      ratio = 1.0 + (step - neutralStep) * stepVoltageIncrement / 100.0;
    }
    if (!(std::isfinite(ratio) && ratio >= 0.5 && ratio <= 1.5)) {
      appendLog(
          QStringLiteral("Ignored unsupported CGMES ratio tap changer %1: "
                         "its current ratio could not be resolved.")
              .arg(tapChangerId));
      return 1.0;
    }
    return ratio;
  };
  auto nominalVoltageForNode = [&](const QString &nodeId) {
    const QVariantMap node = objectFields.value(nodeId);
    double voltage = numeric(
        node, {QStringLiteral("nominalVoltage"), QStringLiteral("voltage")});
    QString container =
        node.value(QStringLiteral("ConnectivityNodeContainer")).toString();
    if (container.isEmpty())
      container =
          node.value(QStringLiteral("ConnectivityNodeContainerId")).toString();
    QString baseVoltageId =
        node.value(QStringLiteral("BaseVoltage")).toString();
    QSet<QString> visitedContainers;
    for (int depth = 0; baseVoltageId.isEmpty() && !container.isEmpty() &&
                        depth < 5 && !visitedContainers.contains(container);
         ++depth) {
      visitedContainers.insert(container);
      const QVariantMap containerFields = objectFields.value(container);
      baseVoltageId =
          containerFields.value(QStringLiteral("BaseVoltage")).toString();
      QString parent =
          containerFields.value(QStringLiteral("ConnectivityNodeContainer"))
              .toString();
      if (parent.isEmpty())
        parent =
            containerFields.value(QStringLiteral("VoltageLevel")).toString();
      container = parent;
    }
    if (voltage <= 0)
      voltage = numeric(objectFields.value(baseVoltageId),
                        {QStringLiteral("nominalVoltage")});
    if (voltage > 0 && voltage <= 1000.0)
      voltage *= 1000.0; // CGMES BaseVoltage.nominalVoltage is in kV.
    return voltage > 0 ? voltage : 20e3;
  };
  bool hasTopologicalNodes = false;
  for (auto it = objects.cbegin(); it != objects.cend(); ++it)
    hasTopologicalNodes =
        hasTopologicalNodes || it->type == QStringLiteral("TopologicalNode");
  QMap<QString, QString> connectivityToTopology;
  for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
    if (it->type != QStringLiteral("ConnectivityNode"))
      continue;
    const QString topologicalNode =
        it->fields.value(QStringLiteral("TopologicalNode")).toString();
    if (!topologicalNode.isEmpty())
      connectivityToTopology.insert(it.key(), topologicalNode);
  }
  QStringList nodeIds;
  QMap<QString, QString> busDisplayNames;
  for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
    const bool isSelectedNode =
        hasTopologicalNodes
            ? (it->type == QStringLiteral("TopologicalNode") ||
               (it->type == QStringLiteral("ConnectivityNode") &&
                !connectivityToTopology.contains(it.key())))
            : it->type == QStringLiteral("ConnectivityNode");
    if (!isSelectedNode)
      continue;
    nodeIds.push_back(it.key());
    const double nominalV = nominalVoltageForNode(it.key());
    const QString originalName = names.value(it.key());
    static const QRegularExpression numberedTechnicalNode(
        QStringLiteral("^(?:TN|TOPOLOGICAL[_ ]?NODE|CONNECTIVITY[_ ]?NODE)"
                       "\\s*_?\\s*(\\d+)$"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression opaqueUuid(
        QStringLiteral("^[0-9a-fA-F]{8}(?:-[0-9a-fA-F]{4}){3}-"
                       "[0-9a-fA-F]{12}$"));
    const QRegularExpressionMatch topologyNameMatch =
        numberedTechnicalNode.match(originalName.trimmed());
    const QString displayName =
        originalName.isEmpty() ||
                opaqueUuid.match(originalName.trimmed()).hasMatch()
            ? QStringLiteral("Bus %1").arg(buses.size() + 1)
            : (topologyNameMatch.hasMatch()
                   ? QStringLiteral("Bus %1").arg(topologyNameMatch.captured(1))
                   : originalName);
    busDisplayNames.insert(it.key(), displayName);
    QVariantMap bus{{QStringLiteral("id"), it.key()},
                    {QStringLiteral("name"), displayName},
                    {QStringLiteral("displayName"), displayName},
                    {QStringLiteral("cgmesMRID"), mrids.value(it.key())},
                    {QStringLiteral("cgmesOriginalName"), originalName},
                    {QStringLiteral("nominalVoltageV"), nominalV}};
    buses.push_back(bus);
  }
  const double busCount = std::max<qsizetype>(1, nodeIds.size());
  for (qsizetype i = 0; i < buses.size(); ++i) {
    QVariantMap bus = buses[i].toMap();
    const double angle = 2.0 * 3.14159265358979323846 * i / busCount;
    bus.insert(QStringLiteral("x"), 0.5 + 0.39 * std::cos(angle));
    bus.insert(QStringLiteral("y"), 0.5 + 0.39 * std::sin(angle));
    buses[i] = bus;
  }
  QMap<QString, QStringList> equipmentBuses;
  QMap<QString, QString> terminalBuses;
  QMap<QString, QVariantList> transformerEnds;
  // CIM commonly writes the terminal-to-node relation only from the
  // TopologicalNode side (TopologicalNode.Terminal). Preserve and resolve
  // those repeated inverse links as well as the direct Terminal.TopologicalNode
  // property emitted by some CGMES exporters.
  auto referenceList = [](const QVariant &value) {
    const QVariantList values = value.toList();
    return values.isEmpty() && value.isValid() ? QVariantList{value} : values;
  };
  for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
    if (it->type != QStringLiteral("TopologicalNode") &&
        it->type != QStringLiteral("ConnectivityNode"))
      continue;
    for (const QVariant &terminal :
         referenceList(it->fields.value(QStringLiteral("Terminal"))))
      terminalBuses.insert(terminal.toString(), it.key());
  }
  for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
    if (it->type == QStringLiteral("PowerTransformerEnd")) {
      const QString transformer =
          it->fields.value(QStringLiteral("PowerTransformer")).toString();
      if (!transformer.isEmpty()) {
        QVariantMap endFields = it->fields;
        endFields.insert(QStringLiteral("_cimId"), it.key());
        transformerEnds[transformer].push_back(endFields);
      }
      continue;
    }
    if (it->type != QStringLiteral("Terminal"))
      continue;
    const QString equipment =
        it->fields.value(QStringLiteral("ConductingEquipment")).toString();
    const QString connected =
        it->fields.value(QStringLiteral("connected")).toString();
    if (connected.compare(QStringLiteral("false"), Qt::CaseInsensitive) == 0)
      continue;
    QString node =
        it->fields.value(QStringLiteral("TopologicalNode")).toString();
    if (node.isEmpty())
      node = it->fields.value(QStringLiteral("ConnectivityNode")).toString();
    if (node.isEmpty())
      node = terminalBuses.value(it.key());
    if (connectivityToTopology.contains(node))
      node = connectivityToTopology.value(node);
    if (!nodeIds.contains(node))
      continue; // Profile sets can reference terminals absent from their TP.
    if (!equipment.isEmpty() && !node.isEmpty()) {
      equipmentBuses[equipment].push_back(node);
      terminalBuses.insert(it.key(), node);
    }
  }
  auto valueOf = [&](const QString &id, const QStringList &keys,
                     double fallback = 0.0) {
    return numeric(objectFields.value(id), keys, fallback);
  };
  auto cimVoltageV = [](double value) {
    return value > 0 && value <= 1000.0 ? value * 1000.0 : value;
  };
  auto cimPowerW = [](double value) {
    return value * 1e6; // CIM ActivePower/ReactivePower values are MW/Mvar.
  };
  auto cimApparentPowerVA = [](double value) {
    return value > 0 && value <= 1e6 ? value * 1e6 : value;
  };
  auto cgmesFields = [&names, &mrids](const QString &id) {
    return QVariantMap{{QStringLiteral("cgmesMRID"), mrids.value(id, id)},
                       {QStringLiteral("cgmesOriginalName"), names.value(id)}};
  };
  QMap<QString, int> linePairCounts, transformerPairCounts, loadBusCounts;
  struct CimMachine {
    QString id, mrid, name, bus;
    double rated = 0.0, active = 0.0, reactive = 0.0, voltage = 0.0,
           referencePriority = 0.0;
    QVariantMap modelParameters;
    bool externalInjection = false;
  };
  // CGMES DY model objects carry machine parameters and refer back to the
  // equipment model through SynchronousMachineDynamics.synchronousMachine.
  // Resolve that link during import so DP and EMT receive the same SSN model
  // parameters; result processing must not alter simulated waveforms.
  QMap<QString, QVariantMap> synchronousMachineParameters;
  const auto insertDynamicParameter = [&](QVariantMap &parameters,
                                          const QVariantMap &fields,
                                          const QString &cimKey,
                                          const QString &modelKey,
                                          bool allowZero = false) {
    bool ok = false;
    const double value = fields.value(cimKey).toString().toDouble(&ok);
    if (ok && std::isfinite(value) && (allowZero ? value >= 0.0 : value > 0.0))
      parameters.insert(modelKey, value);
  };
  for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
    if (!it->type.startsWith(QStringLiteral("SynchronousMachine")))
      continue;
    const QVariantMap &fields = it->fields;
    const QString machineId =
        fields.value(QStringLiteral("synchronousMachine")).toString();
    if (machineId.isEmpty())
      continue;
    QVariantMap parameters = synchronousMachineParameters.value(machineId);
    const QString modelType =
        fields.value(QStringLiteral("modelType")).toString().trimmed();
    const QString rotorType =
        fields.value(QStringLiteral("rotorType")).toString().trimmed();
    if (!modelType.isEmpty())
      parameters.insert(QStringLiteral("cgmesModelType"), modelType);
    if (!rotorType.isEmpty())
      parameters.insert(QStringLiteral("cgmesRotorType"), rotorType);
    parameters.insert(QStringLiteral("cgmesDynamicsMRID"),
                      mrids.value(it.key(), it.key()));
    const QString dynamicsName = names.value(it.key()).trimmed();
    if (!dynamicsName.isEmpty())
      parameters.insert(QStringLiteral("cgmesDynamicsOriginalName"),
                        dynamicsName);
    insertDynamicParameter(parameters, fields, QStringLiteral("inertia"),
                           QStringLiteral("inertiaSeconds"));
    insertDynamicParameter(parameters, fields, QStringLiteral("damping"),
                           QStringLiteral("dampingPu"), true);
    insertDynamicParameter(parameters, fields,
                           QStringLiteral("statorResistance"),
                           QStringLiteral("resistancePu"), true);
    insertDynamicParameter(parameters, fields, QStringLiteral("xDirectSync"),
                           QStringLiteral("xdPu"));
    insertDynamicParameter(parameters, fields, QStringLiteral("xQuadSync"),
                           QStringLiteral("xqPu"));
    insertDynamicParameter(parameters, fields, QStringLiteral("xDirectTrans"),
                           QStringLiteral("xdTransientPu"));
    insertDynamicParameter(parameters, fields, QStringLiteral("xQuadTrans"),
                           QStringLiteral("xqTransientPu"));
    insertDynamicParameter(parameters, fields, QStringLiteral("tpdo"),
                           QStringLiteral("td0TransientSeconds"));
    insertDynamicParameter(parameters, fields, QStringLiteral("tpqo"),
                           QStringLiteral("tq0TransientSeconds"));
    if (!parameters.isEmpty())
      synchronousMachineParameters.insert(machineId, parameters);
  }
  std::vector<CimMachine> machines;
  QString sourceBus;
  QString sourceMachineId;
  QString sourceMachineMrid;
  QString sourceMachineName;
  QString sourceMachineOriginalName;
  double sourceVoltageKv = 20.0;
  int loadIndex = 0, generatorIndex = 0;
  for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
    const QStringList connected = equipmentBuses.value(it.key());
    const QString type = it->type;
    const QVariantMap f = it->fields;
    if (f.value(QStringLiteral("inService"))
            .toString()
            .compare(QStringLiteral("false"), Qt::CaseInsensitive) == 0)
      continue;
    if (type == QStringLiteral("ACLineSegment") && connected.size() >= 2) {
      const double x = valueOf(it.key(), {QStringLiteral("x")}, 0.01);
      const double b =
          valueOf(it.key(), {QStringLiteral("bch"), QStringLiteral("bch1")});
      const double frequency = frequencyForEquipment(it.key());
      QString pairKey = connected[0] < connected[1]
                            ? connected[0] + QLatin1Char('|') + connected[1]
                            : connected[1] + QLatin1Char('|') + connected[0];
      const int parallelLineIndex = ++linePairCounts[pairKey];
      QString displayName = names.value(it.key());
      if (displayName.isEmpty()) {
        displayName =
            QStringLiteral("Line %1%2–%3")
                .arg(parallelLineIndex > 1
                         ? QString::number(parallelLineIndex) + QLatin1Char(' ')
                         : QString{},
                     busDisplayNames.value(connected[0]),
                     busDisplayNames.value(connected[1]));
      }
      QVariantMap line = cgmesFields(it.key());
      line.insert(QStringLiteral("id"), it.key());
      line.insert(QStringLiteral("name"), displayName);
      line.insert(QStringLiteral("displayName"), displayName);
      line.insert(QStringLiteral("from"), connected[0]);
      line.insert(QStringLiteral("to"), connected[1]);
      line.insert(
          QStringLiteral("resistanceOhm"),
          std::max(1e-6, valueOf(it.key(), {QStringLiteral("r")}, 0.01)));
      line.insert(QStringLiteral("inductanceH"),
                  x / (2.0 * 3.14159265358979323846 * frequency));
      line.insert(QStringLiteral("capacitanceF"),
                  b / (2.0 * 3.14159265358979323846 * frequency));
      lines.push_back(line);
    } else if ((type == QStringLiteral("EnergyConsumer") ||
                type == QStringLiteral("ConformLoad") ||
                type == QStringLiteral("NonConformLoad")) &&
               !connected.isEmpty()) {
      const int sameBusLoadIndex = ++loadBusCounts[connected.first()];
      QString displayName = names.value(it.key());
      if (displayName.isEmpty())
        displayName = QStringLiteral("Load%1 @ %2")
                          .arg(sameBusLoadIndex > 1
                                   ? QStringLiteral(" %1").arg(sameBusLoadIndex)
                                   : QString{},
                               busDisplayNames.value(connected.first()));
      QVariantMap load = cgmesFields(it.key());
      load.insert(QStringLiteral("id"), it.key());
      load.insert(QStringLiteral("name"), displayName);
      load.insert(QStringLiteral("displayName"), displayName);
      load.insert(QStringLiteral("bus"), connected.first());
      load.insert(
          QStringLiteral("activePowerKw"),
          valueOf(it.key(), {QStringLiteral("pfixed"), QStringLiteral("p")}) *
              1000.0);
      load.insert(
          QStringLiteral("reactivePowerKvar"),
          valueOf(it.key(), {QStringLiteral("qfixed"), QStringLiteral("q")}) *
              1000.0);
      loads.push_back(load);
      ++loadIndex;
    } else if ((type == QStringLiteral("SynchronousMachine") ||
                type == QStringLiteral("EquivalentInjection") ||
                type == QStringLiteral("ExternalNetworkInjection")) &&
               !connected.isEmpty()) {
      const double rated = cimApparentPowerVA(
          valueOf(it.key(), {QStringLiteral("ratedS")}, 100.0));
      const double active = cimPowerW(
          valueOf(it.key(), {QStringLiteral("p"), QStringLiteral("targetP")}));
      const double reactive = cimPowerW(
          valueOf(it.key(), {QStringLiteral("q"), QStringLiteral("targetQ")}));
      const double voltage =
          cimVoltageV(valueOf(it.key(), {QStringLiteral("ratedU")},
                              nominalVoltageForNode(connected.first())));
      const double activeSetpoint = std::max(0.0, -active);
      const double apparentSetpoint = std::hypot(activeSetpoint, reactive);
      machines.push_back(
          {it.key(), mrids.value(it.key(), it.key()), names.value(it.key()),
           connected.first(), std::max(rated, apparentSetpoint), activeSetpoint,
           -reactive, voltage,
           valueOf(it.key(), {QStringLiteral("referencePriority")}),
           synchronousMachineParameters.value(it.key()),
           type == QStringLiteral("ExternalNetworkInjection")});
    } else if ((type == QStringLiteral("LinearShuntCompensator") ||
                type == QStringLiteral("NonlinearShuntCompensator") ||
                type == QStringLiteral("StaticVarCompensator") ||
                type == QStringLiteral("EquivalentShunt")) &&
               !connected.isEmpty()) {
      const double sections = numeric(
          f, {QStringLiteral("sections"), QStringLiteral("normalSections")},
          1.0);
      double conductance =
          numeric(f, {QStringLiteral("gPerSection"), QStringLiteral("g")});
      double susceptance =
          numeric(f, {QStringLiteral("bPerSection"), QStringLiteral("b")});
      if (type != QStringLiteral("StaticVarCompensator")) {
        conductance *= sections;
        susceptance *= sections;
      }
      if (std::abs(conductance) > 1e-15 || std::abs(susceptance) > 1e-15) {
        const QString displayName =
            names.value(it.key()).isEmpty()
                ? QStringLiteral("Shunt at %1")
                      .arg(busDisplayNames.value(connected.first(),
                                                 connected.first()))
                : names.value(it.key());
        QVariantMap shunt = cgmesFields(it.key());
        shunt.insert(QStringLiteral("id"), it.key());
        shunt.insert(QStringLiteral("name"), displayName);
        shunt.insert(QStringLiteral("displayName"), displayName);
        shunt.insert(QStringLiteral("bus"), connected.first());
        shunt.insert(QStringLiteral("conductanceS"), conductance);
        shunt.insert(QStringLiteral("susceptanceS"), susceptance);
        shunts.push_back(shunt);
      }
    } else if (type == QStringLiteral("PowerTransformer") &&
               connected.size() >= 2) {
      double primary = nominalVoltageForNode(connected[0]);
      double secondary = nominalVoltageForNode(connected[1]);
      QString fromBus = connected[0], toBus = connected[1];
      double resistance = 0.01, reactance = 1e-3, ratedPower = 100e6;
      double transformerRatioAbs = 1.0;
      QVariantList ends = transformerEnds.value(it.key());
      std::sort(
          ends.begin(), ends.end(),
          [](const QVariant &left, const QVariant &right) {
            return left.toMap().value(QStringLiteral("endNumber")).toInt() <
                   right.toMap().value(QStringLiteral("endNumber")).toInt();
          });
      if (ends.size() >= 2) {
        const QVariantMap first = ends[0].toMap();
        const QVariantMap second = ends[1].toMap();
        const QString firstNode = terminalBuses.value(
            first.value(QStringLiteral("Terminal")).toString());
        const QString secondNode = terminalBuses.value(
            second.value(QStringLiteral("Terminal")).toString());
        if (!firstNode.isEmpty() && !secondNode.isEmpty()) {
          fromBus = firstNode;
          toBus = secondNode;
          primary = nominalVoltageForNode(firstNode);
          secondary = nominalVoltageForNode(secondNode);
        }
        primary = cimVoltageV(
            numeric(first, {QStringLiteral("ratedU")}, primary / 1000.0));
        secondary = cimVoltageV(
            numeric(second, {QStringLiteral("ratedU")}, secondary / 1000.0));
        resistance = numeric(first, {QStringLiteral("r")}, resistance) +
                     numeric(second, {QStringLiteral("r")});
        reactance = numeric(first, {QStringLiteral("x")}, reactance) +
                    numeric(second, {QStringLiteral("x")});
        // SP::Ph1::Transformer expects the physical winding voltage ratio;
        // its per-unit conversion then divides by the nominal bus voltage
        // ratio.  Keeping only ratedU/baseVoltage here loses the winding
        // ratio on different-voltage sides (for example 345/138 kV).
        transformerRatioAbs = primary / secondary * ratioTapFactor(first) /
                              ratioTapFactor(second);
        const auto importEndShunt = [&](const QVariantMap &end,
                                        const QString &bus) {
          const double conductance = numeric(end, {QStringLiteral("g")});
          const double susceptance = numeric(end, {QStringLiteral("b")});
          if (bus.isEmpty() || (std::abs(conductance) <= 1e-15 &&
                                std::abs(susceptance) <= 1e-15))
            return;
          const QString endId = end.value(QStringLiteral("_cimId")).toString();
          const QString shuntId = endId.isEmpty()
                                      ? it.key() + QStringLiteral("_end_shunt")
                                      : endId + QStringLiteral("_shunt");
          const QString winding =
              end.value(QStringLiteral("endNumber")).toString();
          const QString label = QStringLiteral("%1 winding %2 shunt at %3")
                                    .arg(names.value(it.key()), winding,
                                         busDisplayNames.value(bus, bus));
          QVariantMap shunt = cgmesFields(endId.isEmpty() ? it.key() : endId);
          shunt.insert(QStringLiteral("id"), shuntId);
          shunt.insert(QStringLiteral("name"), label);
          shunt.insert(QStringLiteral("displayName"), label);
          shunt.insert(QStringLiteral("bus"), bus);
          shunt.insert(QStringLiteral("conductanceS"), conductance);
          shunt.insert(QStringLiteral("susceptanceS"), susceptance);
          shunts.push_back(shunt);
        };
        importEndShunt(first, firstNode);
        importEndShunt(second, secondNode);
        ratedPower = cimApparentPowerVA(
            std::max(numeric(first, {QStringLiteral("ratedS")}),
                     numeric(second, {QStringLiteral("ratedS")})));
        if (ratedPower <= 0)
          ratedPower = 100e6;
      }
      const QString pairKey = fromBus < toBus
                                  ? fromBus + QLatin1Char('|') + toBus
                                  : toBus + QLatin1Char('|') + fromBus;
      const int samePairIndex = ++transformerPairCounts[pairKey];
      QString displayName = names.value(it.key());
      if (displayName.isEmpty())
        displayName = QStringLiteral("Transformer%1 %2–%3")
                          .arg(samePairIndex > 1
                                   ? QStringLiteral(" %1").arg(samePairIndex)
                                   : QString{},
                               busDisplayNames.value(fromBus),
                               busDisplayNames.value(toBus));
      QVariantMap transformer = cgmesFields(it.key());
      transformer.insert(QStringLiteral("id"), it.key());
      transformer.insert(QStringLiteral("name"), displayName);
      transformer.insert(QStringLiteral("displayName"), displayName);
      transformer.insert(QStringLiteral("from"), fromBus);
      transformer.insert(QStringLiteral("to"), toBus);
      transformer.insert(QStringLiteral("nominalVoltagePrimaryV"), primary);
      transformer.insert(QStringLiteral("nominalVoltageSecondaryV"), secondary);
      transformer.insert(QStringLiteral("ratioAbs"), transformerRatioAbs);
      transformer.insert(QStringLiteral("ratedPowerVA"), ratedPower);
      transformer.insert(QStringLiteral("resistanceOhm"), resistance);
      transformer.insert(QStringLiteral("inductanceH"),
                         reactance / (2.0 * 3.14159265358979323846 *
                                      frequencyForEquipment(it.key())));
      // Do not invent a magnetizing admittance when the CIM transformer end
      // does not provide one.  A nearly open branch keeps the runner's
      // positive-parameter validation while matching series-only benchmark
      // equivalents such as MATPOWER cases.
      transformer.insert(QStringLiteral("noLoadCurrentPu"), 1e-9);
      transformer.insert(QStringLiteral("noLoadLossPu"), 1e-12);
      transformers.push_back(transformer);
    }
  }
  if (!machines.empty()) {
    const bool hasReferencePriority = std::any_of(
        machines.cbegin(), machines.cend(), [](const CimMachine &machine) {
          return machine.referencePriority > 0;
        });
    const auto slack = std::max_element(
        machines.cbegin(), machines.cend(),
        [hasReferencePriority](const CimMachine &left,
                               const CimMachine &right) {
          if (hasReferencePriority &&
              left.referencePriority != right.referencePriority)
            return left.referencePriority < right.referencePriority;
          if (!hasReferencePriority &&
              left.externalInjection != right.externalInjection)
            return !left.externalInjection;
          return left.rated < right.rated;
        });
    sourceBus = slack->bus;
    sourceMachineId = slack->id;
    sourceMachineMrid = slack->mrid;
    sourceMachineOriginalName = slack->name;
    sourceMachineName = slack->name.isEmpty()
                            ? QStringLiteral("Grid source @ %1")
                                  .arg(busDisplayNames.value(slack->bus))
                            : slack->name;
    sourceVoltageKv = slack->voltage / 1000.0;
    for (auto it = machines.cbegin(); it != machines.cend(); ++it) {
      if (it == slack || it->bus == slack->bus)
        continue;
      ++generatorIndex;
      const QString displayName = it->name.isEmpty()
                                      ? QStringLiteral("Generator %1 @ %2")
                                            .arg(generatorIndex)
                                            .arg(busDisplayNames.value(it->bus))
                                      : it->name;
      generators.push_back(QVariantMap{
          {QStringLiteral("id"), it->id},
          {QStringLiteral("name"), displayName},
          {QStringLiteral("displayName"), displayName},
          {QStringLiteral("cgmesMRID"), it->mrid},
          {QStringLiteral("cgmesOriginalName"), it->name},
          {QStringLiteral("bus"), it->bus},
          {QStringLiteral("ratedPowerVA"), it->rated},
          {QStringLiteral("activePowerW"), it->active},
          {QStringLiteral("reactivePowerVar"), it->reactive},
          {QStringLiteral("voltageV"), it->voltage},
          {QStringLiteral("modelParameters"), it->modelParameters}});
    }
  }
  QMap<QString, QStringList> networkAdjacency;
  auto addNetworkEdge = [&](const QVariantMap &branch) {
    const QString from = branch.value(QStringLiteral("from")).toString();
    const QString to = branch.value(QStringLiteral("to")).toString();
    networkAdjacency[from].push_back(to);
    networkAdjacency[to].push_back(from);
  };
  for (const QVariant &branch : lines)
    addNetworkEdge(branch.toMap());
  for (const QVariant &branch : transformers)
    addNetworkEdge(branch.toMap());
  QSet<QString> energizedBuses;
  if (!sourceBus.isEmpty()) {
    QStringList pending{sourceBus};
    while (!pending.isEmpty()) {
      const QString bus = pending.takeLast();
      if (energizedBuses.contains(bus))
        continue;
      energizedBuses.insert(bus);
      for (const QString &neighbor : networkAdjacency.value(bus))
        if (!energizedBuses.contains(neighbor))
          pending.push_back(neighbor);
    }
  }
  if (!energizedBuses.isEmpty()) {
    const qsizetype originalBusCount = buses.size();
    auto filterBranches = [&](QVariantList &branches) {
      QVariantList connected;
      for (const QVariant &value : branches) {
        const QVariantMap branch = value.toMap();
        if (energizedBuses.contains(
                branch.value(QStringLiteral("from")).toString()) &&
            energizedBuses.contains(
                branch.value(QStringLiteral("to")).toString()))
          connected.push_back(value);
      }
      branches = connected;
    };
    filterBranches(lines);
    filterBranches(transformers);
    auto filterDevices = [&](QVariantList &devices, const QString &busKey) {
      QVariantList connected;
      for (const QVariant &value : devices)
        if (energizedBuses.contains(value.toMap().value(busKey).toString()))
          connected.push_back(value);
      devices = connected;
    };
    filterDevices(loads, QStringLiteral("bus"));
    filterDevices(generators, QStringLiteral("bus"));
    filterDevices(shunts, QStringLiteral("bus"));
    QVariantList connectedBuses;
    for (const QVariant &value : buses)
      if (energizedBuses.contains(
              value.toMap().value(QStringLiteral("id")).toString()))
        connectedBuses.push_back(value);
    buses = connectedBuses;
    const qsizetype removedBuses = originalBusCount - buses.size();
    if (removedBuses > 0)
      appendLog(
          QStringLiteral("CIM import skipped %1 bus(es) outside the selected "
                         "reference-connected island.")
              .arg(removedBuses));
  }
  if (buses.size() < 2 || (lines.isEmpty() && transformers.isEmpty()) ||
      sourceBus.isEmpty()) {
    qsizetype topologicalNodeCount = 0;
    qsizetype terminalCount = 0;
    QStringList equipmentConnections;
    for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
      if (it->type == QStringLiteral("TopologicalNode"))
        ++topologicalNodeCount;
      if (it->type == QStringLiteral("Terminal"))
        ++terminalCount;
    }
    for (auto it = equipmentBuses.cbegin(); it != equipmentBuses.cend(); ++it)
      equipmentConnections.push_back(QStringLiteral("%1:%2")
                                         .arg(objects.value(it.key()).type)
                                         .arg(it.value().size()));
    reportError(
        QStringLiteral("CIM network is incomplete"),
        QStringLiteral(
            "Found %1 buses, %2 lines, %3 transformers, %4 loads, and %5 "
            "generators from %6 parsed objects (%7 topological nodes, %8 "
            "terminals, %9 linked equipment across %10 terminal-to-node "
            "links [%11]). A reference machine, two "
            "connected buses, and at least one line or transformer are "
            "required.")
            .arg(buses.size())
            .arg(lines.size())
            .arg(transformers.size())
            .arg(loadIndex)
            .arg(generatorIndex)
            .arg(objects.size())
            .arg(topologicalNodeCount)
            .arg(terminalCount)
            .arg(equipmentBuses.size())
            .arg(terminalBuses.size())
            .arg(equipmentConnections.join(QStringLiteral(", "))),
        QStringLiteral(
            "Check terminal to connectivity-node links, branch equipment, and "
            "the synchronous machine reference/slack designation."));
    return result;
  }
  QVariantMap config{
      {QStringLiteral("buses"), buses},
      {QStringLiteral("lines"), lines},
      {QStringLiteral("transformers"), transformers},
      {QStringLiteral("loads"), loads},
      {QStringLiteral("generators"), generators},
      {QStringLiteral("shunts"), shunts},
      {QStringLiteral("sourceBus"), sourceBus},
      {QStringLiteral("slackMachineId"), sourceMachineId},
      {QStringLiteral("slackMachineMRID"), sourceMachineMrid},
      {QStringLiteral("sourceName"), sourceMachineName},
      {QStringLiteral("sourceOriginalName"), sourceMachineOriginalName},
      {QStringLiteral("sourceVoltageKv"), sourceVoltageKv},
      {QStringLiteral("frequencyHz"), systemFrequencyHz},
      {QStringLiteral("cgmesFullModelCount"), fullModelCount},
      {QStringLiteral("cgmesProfileUris"), declaredCgmesProfiles},
      {QStringLiteral("cgmesProfileReleases"), declaredCgmesReleases},
      {QStringLiteral("cgmesObservedCimSchemas"), observedCimSchemas},
      {QStringLiteral("cgmesCompatibilityWarnings"),
       cgmesCompatibilityWarnings},
      {QStringLiteral("cgmesProfileAssessment"),
       fullModelCount == 0 ? QStringLiteral("legacy-no-profile-metadata")
       : cgmesCompatibilityWarnings.isEmpty()
           ? QStringLiteral("declared-profiles-reviewed")
           : QStringLiteral("review-required")},
      {QStringLiteral("simulationTimeSeconds"), 0.02},
      {QStringLiteral("timeStepSeconds"), 50e-6},
      {QStringLiteral("plotBus"), sourceBus},
      {QStringLiteral("plotLine"),
       lines.isEmpty() ? QString{}
                       : lines.first().toMap().value(QStringLiteral("id"))}};
  result.configuration = config;
  result.messages.push_back(
      QStringLiteral("Imported %1 CIM profile file(s): %2 buses, %3 "
                     "lines, %4 transformers, %5 loads, %6 generator "
                     "units.")
          .arg(profileCount)
          .arg(buses.size())
          .arg(lines.size())
          .arg(transformers.size())
          .arg(loads.size())
          .arg(generators.size()));
  if (fullModelCount == 0) {
    result.messages.push_back(QStringLiteral(
        "CGMES compatibility: no FullModel profile metadata was declared; "
        "this legacy CIM import was checked from its available RDF/XML data."));
  } else {
    result.messages.push_back(
        QStringLiteral(
            "CGMES compatibility: declared profile release(s) %1; profiles: %2")
            .arg(declaredCgmesReleases.isEmpty()
                     ? QStringLiteral("unidentified")
                     : declaredCgmesReleases.join(QStringLiteral(", ")),
                 declaredCgmesProfiles.join(QStringLiteral(", "))));
    for (const QString &warning : cgmesCompatibilityWarnings)
      result.messages.push_back(
          QStringLiteral("CGMES profile review required: %1").arg(warning));
  }
  return result;
}

} // namespace DpsimCimNetworkAdapter
