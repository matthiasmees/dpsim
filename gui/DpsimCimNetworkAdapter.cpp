#include "DpsimCimNetworkAdapter.h"

#include "DpsimCimProfileAssessment.h"
#include "DpsimCimRdfReader.h"

#include <QMetaType>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace DpsimCimNetworkAdapter {

Result convert(const QMap<QString, DpsimCimRdfReader::Object> &objects,
               const QStringList &observedSchemas, qsizetype profileCount) {
  Result result;
  const DpsimCimProfileAssessment::Assessment profileAssessment =
      DpsimCimProfileAssessment::inspect(objects, observedSchemas);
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
  const auto enumValue = [](const QVariant &value) {
    QString text = value.toString().trimmed();
    const qsizetype hash = text.lastIndexOf(QLatin1Char('#'));
    if (hash >= 0)
      text = text.mid(hash + 1);
    const qsizetype separator = text.lastIndexOf(QLatin1Char('.'));
    if (separator >= 0)
      text = text.mid(separator + 1);
    return text;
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
  const QRegularExpression embeddedOpaqueId(
      QStringLiteral("(?:^|\\s)[0-9a-fA-F]{8}(?:-[0-9a-fA-F]{4}){3}-"
                     "[0-9a-fA-F]{12}(?:\\s|$)"));
  const auto displayNameFor = [&names, &embeddedOpaqueId](const QString &id) {
    const QString candidate = names.value(id).trimmed();
    return candidate.isEmpty() || embeddedOpaqueId.match(candidate).hasMatch()
               ? QString{}
               : candidate;
  };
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
  auto phaseTapShiftRad = [&](const QVariantMap &transformerEnd) {
    const QString tapChangerId =
        transformerEnd.value(QStringLiteral("PhaseTapChanger")).toString();
    if (tapChangerId.isEmpty())
      return 0.0;
    const QString tapChangerType = objects.value(tapChangerId).type;
    if (tapChangerType != QStringLiteral("PhaseTapChangerLinear")) {
      appendLog(
          QStringLiteral("Ignored unsupported CGMES phase tap changer %1 (%2); "
                         "its angle was not applied.")
              .arg(tapChangerId, tapChangerType));
      return 0.0;
    }
    const QVariantMap tapChanger = objectFields.value(tapChangerId);
    bool stepOk = false;
    const double step =
        tapChanger.value(QStringLiteral("step")).toString().toDouble(&stepOk);
    const double neutralStep =
        numeric(tapChanger, {QStringLiteral("neutralStep")}, 0.0);
    const double stepPhaseShiftIncrement =
        numeric(tapChanger, {QStringLiteral("stepPhaseShiftIncrement")});
    const double phaseDegrees = (step - neutralStep) * stepPhaseShiftIncrement;
    if (!stepOk || !std::isfinite(step) || !std::isfinite(neutralStep) ||
        !std::isfinite(stepPhaseShiftIncrement) ||
        !std::isfinite(phaseDegrees) || std::abs(phaseDegrees) > 360.0) {
      appendLog(
          QStringLiteral("Ignored unsupported CGMES phase tap changer %1: its "
                         "current phase angle could not be resolved.")
              .arg(tapChangerId));
      return 0.0;
    }
    return phaseDegrees * std::acos(-1.0) / 180.0;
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
    const QRegularExpressionMatch topologyNameMatch =
        numberedTechnicalNode.match(originalName.trimmed());
    const QString displayName =
        originalName.isEmpty() ||
                embeddedOpaqueId.match(originalName.trimmed()).hasMatch()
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
  QMap<QString, QVariantList> dcEquipmentTerminalRecords;
  QMap<QString, QString> dcNodeTopology;
  QMap<QString, QString> dcNodeDisplayNames;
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
    if (it->type == QStringLiteral("DCTopologicalNode")) {
      for (const QVariant &node :
           referenceList(it->fields.value(QStringLiteral("DCNode"))))
        dcNodeTopology.insert(node.toString(), it.key());
    }
  }
  for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
    if (it->type != QStringLiteral("DCNode"))
      continue;
    const QString topologyNode =
        it->fields.value(QStringLiteral("DCTopologicalNode")).toString();
    const QString node = topologyNode.isEmpty()
                             ? dcNodeTopology.value(it.key(), it.key())
                             : topologyNode;
    const QString name = displayNameFor(it.key());
    dcNodeDisplayNames.insert(
        node,
        name.isEmpty()
            ? QStringLiteral("DC node %1").arg(dcNodeDisplayNames.size() + 1)
            : name);
  }
  for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
    if (it->type == QStringLiteral("DCTerminal") ||
        it->type == QStringLiteral("ACDCConverterDCTerminal")) {
      QString dcNode =
          it->fields.value(QStringLiteral("DCTopologicalNode")).toString();
      if (dcNode.isEmpty())
        dcNode = it->fields.value(QStringLiteral("DCBaseTerminal.DCNode"))
                     .toString();
      const QString equipment =
          it->fields.value(QStringLiteral("DCConductingEquipment")).toString();
      const QString node =
          dcNode.isEmpty()
              ? it->fields.value(QStringLiteral("DCNode")).toString()
              : dcNode;
      if (!equipment.isEmpty() && !node.isEmpty()) {
        dcEquipmentTerminalRecords[equipment].push_back(QVariantMap{
            {QStringLiteral("terminalId"), it.key()},
            {QStringLiteral("node"), node},
            {QStringLiteral("sequenceNumber"),
             numeric(it->fields, {QStringLiteral("sequenceNumber")})},
            {QStringLiteral("name"), displayNameFor(it.key())}});
      }
    }
  }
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
  QMap<QString, double> regulatingVoltageTargetsByMachine;
  for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
    if (it->type.compare(QStringLiteral("RegulatingControl"),
                         Qt::CaseInsensitive) != 0)
      continue;
    const QVariantMap &fields = objectFields.value(it.key());
    const QString mode =
        fields.value(QStringLiteral("mode")).toString().trimmed();
    if (!mode.isEmpty() &&
        !mode.contains(QStringLiteral("voltage"), Qt::CaseInsensitive))
      continue;
    const double targetVoltage =
        numeric(fields, {QStringLiteral("targetValue")});
    if (!std::isfinite(targetVoltage) || targetVoltage <= 0.0)
      continue;
    const QVariant regulatedEquipment =
        fields.value(QStringLiteral("RegulatingCondEq"));
    QVariantList equipmentIds;
    if (regulatedEquipment.metaType().id() == QMetaType::QVariantList)
      equipmentIds = regulatedEquipment.toList();
    else if (regulatedEquipment.isValid())
      equipmentIds.push_back(regulatedEquipment);
    for (const QVariant &equipmentValue : equipmentIds) {
      QString equipmentId = equipmentValue.toString().trimmed();
      if (equipmentId.startsWith(QLatin1Char('#')))
        equipmentId.remove(0, 1);
      if (!equipmentId.isEmpty())
        regulatingVoltageTargetsByMachine.insert(equipmentId, targetVoltage);
    }
  }
  auto cgmesFields = [&names, &mrids](const QString &id) {
    return QVariantMap{{QStringLiteral("cgmesMRID"), mrids.value(id, id)},
                       {QStringLiteral("cgmesOriginalName"), names.value(id)}};
  };
  QMap<QString, int> linePairCounts, transformerPairCounts, loadBusCounts;
  QSet<QString> importedShuntIds;
  auto appendUniqueShuntId = [&importedShuntIds](QVariantMap &shunt,
                                                 const QString &preferredId) {
    QString id = preferredId;
    int suffix = 2;
    while (id.isEmpty() || importedShuntIds.contains(id))
      id = preferredId + QStringLiteral("_%1").arg(suffix++);
    importedShuntIds.insert(id);
    shunt.insert(QStringLiteral("id"), id);
  };
  struct CimMachine {
    QString id, mrid, name, bus;
    double rated = 0.0, active = 0.0, reactive = 0.0, voltage = 0.0,
           referencePriority = 0.0;
    QString modelKind = QStringLiteral("ssn-synchronous-generator");
    QVariantMap modelParameters;
    bool externalInjection = false;
    bool gridFollowingConverter = false;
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
    insertDynamicParameter(parameters, fields,
                           QStringLiteral("xDirectSubtrans"),
                           QStringLiteral("xdSubtransientPu"));
    insertDynamicParameter(parameters, fields, QStringLiteral("xQuadSubtrans"),
                           QStringLiteral("xqSubtransientPu"));
    insertDynamicParameter(parameters, fields, QStringLiteral("tppdo"),
                           QStringLiteral("td0SubtransientSeconds"));
    insertDynamicParameter(parameters, fields, QStringLiteral("tppqo"),
                           QStringLiteral("tq0SubtransientSeconds"));
    // Imported synchronous machines always use the palette's runnable
    // 4th-order SSN generator. Keep the CGMES subtransient parameters above as
    // import metadata for future model support, but do not silently route a
    // CIM network through the hidden, currently non-runnable full-order model.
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
      if (connected[0] == connected[1]) {
        appendLog(
            QStringLiteral(
                "Skipped ACLineSegment %1 because both terminals belong to the "
                "same topological bus.")
                .arg(it.key()));
        continue;
      }
      const double x = valueOf(it.key(), {QStringLiteral("x")}, 0.01);
      const double b =
          valueOf(it.key(), {QStringLiteral("bch"), QStringLiteral("bch1")});
      const double g =
          valueOf(it.key(), {QStringLiteral("gch"), QStringLiteral("gch1")});
      const double frequency = frequencyForEquipment(it.key());
      QString pairKey = connected[0] < connected[1]
                            ? connected[0] + QLatin1Char('|') + connected[1]
                            : connected[1] + QLatin1Char('|') + connected[0];
      const int parallelLineIndex = ++linePairCounts[pairKey];
      QString displayName = displayNameFor(it.key());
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
      line.insert(QStringLiteral("conductanceS"), g);
      lines.push_back(line);
    } else if ((type == QStringLiteral("EnergyConsumer") ||
                type == QStringLiteral("ConformLoad") ||
                type == QStringLiteral("NonConformLoad")) &&
               !connected.isEmpty()) {
      const int sameBusLoadIndex = ++loadBusCounts[connected.first()];
      QString displayName = displayNameFor(it.key());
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
                type == QStringLiteral("ExternalNetworkInjection") ||
                type == QStringLiteral("VsConverter") ||
                type == QStringLiteral("CsConverter")) &&
               !connected.isEmpty()) {
      const bool gridFollowingConverter =
          type == QStringLiteral("VsConverter") ||
          type == QStringLiteral("CsConverter");
      const double rated = cimApparentPowerVA(
          valueOf(it.key(), {QStringLiteral("ratedS"), QStringLiteral("baseS")},
                  100.0));
      const double active = cimPowerW(
          valueOf(it.key(), {QStringLiteral("p"), QStringLiteral("targetP")}));
      const double reactive = cimPowerW(
          valueOf(it.key(), {QStringLiteral("q"), QStringLiteral("targetQpcc"),
                             QStringLiteral("targetQ")}));
      double voltageTarget = valueOf(it.key(), {QStringLiteral("targetUpcc")});
      if (!(std::isfinite(voltageTarget) && voltageTarget > 0.0))
        voltageTarget = regulatingVoltageTargetsByMachine.value(it.key());
      if (!(std::isfinite(voltageTarget) && voltageTarget > 0.0))
        voltageTarget = valueOf(it.key(), {QStringLiteral("ratedU")});
      const double voltage = std::isfinite(voltageTarget) && voltageTarget > 0.0
                                 ? cimVoltageV(voltageTarget)
                                 : 0.0;
      const double activeSetpoint = std::max(0.0, -active);
      const double apparentSetpoint = std::hypot(activeSetpoint, reactive);
      CimMachine machine;
      machine.id = it.key();
      machine.mrid = mrids.value(it.key(), it.key());
      machine.name = displayNameFor(it.key());
      machine.bus = connected.first();
      machine.rated = std::max(rated, apparentSetpoint);
      machine.active = activeSetpoint;
      machine.reactive = -reactive;
      machine.voltage = voltage;
      machine.referencePriority =
          valueOf(it.key(), {QStringLiteral("referencePriority")});
      machine.modelParameters = synchronousMachineParameters.value(it.key());
      machine.modelKind =
          gridFollowingConverter
              ? QStringLiteral("ssn-gfl")
              : machine.modelParameters
                    .value(QStringLiteral("modelKind"),
                           QStringLiteral("ssn-synchronous-generator"))
                    .toString();
      machine.externalInjection =
          type == QStringLiteral("ExternalNetworkInjection");
      machine.gridFollowingConverter = gridFollowingConverter;
      if (gridFollowingConverter) {
        // The current CIM runner models a converter's AC terminal with the
        // SSN grid-following converter. Preserve its CGMES control metadata.
        // A voltagePcc Q controller is represented as a PV node during the
        // generic AC power-flow initialization; other controls remain PQ.
        // Dynamic runs still use the SSN GFL AC equivalent and do not model
        // the converter's DC-side control loop.
        machine.modelParameters.insert(QStringLiteral("cgmesConverterType"),
                                       type);
        const QString pControl =
            enumValue(f.value(QStringLiteral("pPccControl")));
        const QString qControl =
            enumValue(f.value(QStringLiteral("qPccControl")));
        if (!pControl.isEmpty())
          machine.modelParameters.insert(QStringLiteral("cgmesPControl"),
                                         pControl);
        if (!qControl.isEmpty())
          machine.modelParameters.insert(QStringLiteral("cgmesQControl"),
                                         qControl);
        if (qControl == QStringLiteral("voltagePcc"))
          machine.modelParameters.insert(QStringLiteral("powerFlowRole"),
                                         QStringLiteral("PV"));
        machine.modelParameters.insert(QStringLiteral("activePowerW"),
                                       machine.active);
        machine.modelParameters.insert(QStringLiteral("reactivePowerVar"),
                                       machine.reactive);
      }
      machines.push_back(machine);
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
            displayNameFor(it.key()).isEmpty()
                ? QStringLiteral("Shunt at %1")
                      .arg(busDisplayNames.value(connected.first(),
                                                 connected.first()))
                : displayNameFor(it.key());
        QVariantMap shunt = cgmesFields(it.key());
        appendUniqueShuntId(shunt, it.key());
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
      double windingRatedVoltagePrimary = primary;
      double windingRatedVoltageSecondary = secondary;
      double transformerRatioAbs = 1.0;
      double transformerPhaseShiftRad = 0.0;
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
        const auto endBaseVoltage = [&](const QVariantMap &end,
                                        const QString &node) {
          const QString baseVoltageId =
              end.value(QStringLiteral("BaseVoltage")).toString();
          const double voltage = numeric(objectFields.value(baseVoltageId),
                                         {QStringLiteral("nominalVoltage")});
          return voltage > 0.0 ? cimVoltageV(voltage)
                               : nominalVoltageForNode(node);
        };
        const QString firstNode = terminalBuses.value(
            first.value(QStringLiteral("Terminal")).toString());
        const QString secondNode = terminalBuses.value(
            second.value(QStringLiteral("Terminal")).toString());
        if (!firstNode.isEmpty() && !secondNode.isEmpty()) {
          fromBus = firstNode;
          toBus = secondNode;
          // Keep the nominal values of the connected buses here. A winding
          // ratedU is equipment nameplate data and can legitimately differ
          // from the bus BaseVoltage (for example 400 kV equipment connected
          // to a 380 kV system). The winding ratings are used below to form
          // the physical transformer ratio instead of treating them as bus
          // voltage declarations.
          primary = endBaseVoltage(first, firstNode);
          secondary = endBaseVoltage(second, secondNode);
        }
        const double primaryWindingVoltage = cimVoltageV(
            numeric(first, {QStringLiteral("ratedU")}, primary / 1000.0));
        const double secondaryWindingVoltage = cimVoltageV(
            numeric(second, {QStringLiteral("ratedU")}, secondary / 1000.0));
        windingRatedVoltagePrimary = primaryWindingVoltage;
        windingRatedVoltageSecondary = secondaryWindingVoltage;
        resistance = numeric(first, {QStringLiteral("r")}, resistance) +
                     numeric(second, {QStringLiteral("r")});
        reactance = numeric(first, {QStringLiteral("x")}, reactance) +
                    numeric(second, {QStringLiteral("x")});
        // SP::Ph1::Transformer expects the physical winding voltage ratio;
        // its per-unit conversion then divides by the nominal bus voltage
        // ratio.  Keeping only ratedU/baseVoltage here loses the winding
        // ratio on different-voltage sides (for example 345/138 kV).
        transformerRatioAbs = primaryWindingVoltage / secondaryWindingVoltage *
                              ratioTapFactor(first) / ratioTapFactor(second);
        transformerPhaseShiftRad =
            phaseTapShiftRad(first) - phaseTapShiftRad(second);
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
                                    .arg(displayNameFor(it.key()), winding,
                                         busDisplayNames.value(bus, bus));
          QVariantMap shunt = cgmesFields(endId.isEmpty() ? it.key() : endId);
          appendUniqueShuntId(shunt, shuntId);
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
      if (fromBus == toBus) {
        appendLog(
            QStringLiteral(
                "Skipped PowerTransformer %1 because both terminals belong to "
                "the same topological bus.")
                .arg(it.key()));
        continue;
      }
      const QString pairKey = fromBus < toBus
                                  ? fromBus + QLatin1Char('|') + toBus
                                  : toBus + QLatin1Char('|') + fromBus;
      const int samePairIndex = ++transformerPairCounts[pairKey];
      QString displayName = displayNameFor(it.key());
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
      transformer.insert(QStringLiteral("windingRatedVoltagePrimaryV"),
                         windingRatedVoltagePrimary);
      transformer.insert(QStringLiteral("windingRatedVoltageSecondaryV"),
                         windingRatedVoltageSecondary);
      transformer.insert(QStringLiteral("ratioAbs"), transformerRatioAbs);
      transformer.insert(QStringLiteral("phaseShiftRad"),
                         transformerPhaseShiftRad);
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

  // A few real CGMES profiles assign slightly different BaseVoltage values
  // (notably 220/225 kV) to buses that are directly joined by AC lines. They
  // are one electrical zone, so passing those conflicting values through to
  // the solver makes a valid profile set fail its base-voltage check. Resolve
  // the nominal voltage once per line-connected zone, using the most frequent
  // declared bus value, and apply it consistently to all devices on that zone.
  QMap<QString, QString> zoneParent;
  for (const QVariant &busValue : buses) {
    const QString id = busValue.toMap().value(QStringLiteral("id")).toString();
    zoneParent.insert(id, id);
  }
  const auto findZone = [&zoneParent](QString id) {
    QString root = id;
    while (zoneParent.value(root) != root)
      root = zoneParent.value(root);
    while (zoneParent.value(id) != id) {
      const QString parent = zoneParent.value(id);
      zoneParent.insert(id, root);
      id = parent;
    }
    return root;
  };
  for (const QVariant &lineValue : lines) {
    const QVariantMap line = lineValue.toMap();
    const QString from = line.value(QStringLiteral("from")).toString();
    const QString to = line.value(QStringLiteral("to")).toString();
    if (zoneParent.contains(from) && zoneParent.contains(to))
      zoneParent.insert(findZone(from), findZone(to));
  }
  QMap<QString, QList<double>> zoneVoltages;
  for (const QVariant &busValue : buses) {
    const QVariantMap bus = busValue.toMap();
    zoneVoltages[findZone(bus.value(QStringLiteral("id")).toString())]
        .push_back(bus.value(QStringLiteral("nominalVoltageV")).toDouble());
  }
  QMap<QString, double> nominalVoltageByZone;
  for (auto zone = zoneVoltages.cbegin(); zone != zoneVoltages.cend(); ++zone) {
    QMap<double, int> counts;
    for (double voltage : zone.value())
      ++counts[voltage];
    double selectedVoltage =
        zone.value().isEmpty() ? 20e3 : zone.value().first();
    int selectedCount = 0;
    for (auto candidate = counts.cbegin(); candidate != counts.cend();
         ++candidate) {
      if (candidate.value() > selectedCount) {
        selectedVoltage = candidate.key();
        selectedCount = candidate.value();
      }
    }
    nominalVoltageByZone.insert(zone.key(), selectedVoltage);
  }
  for (QVariant &busValue : buses) {
    QVariantMap bus = busValue.toMap();
    bus.insert(QStringLiteral("nominalVoltageV"),
               nominalVoltageByZone.value(
                   findZone(bus.value(QStringLiteral("id")).toString()),
                   bus.value(QStringLiteral("nominalVoltageV")).toDouble()));
    busValue = bus;
  }
  // `machine.voltage` is the CIM voltage target (targetUpcc, voltage control
  // target, or ratedU). Keep it as the PV setpoint. Only fill a missing target
  // from the connected zone base; the base is not a replacement for a target.
  for (CimMachine &machine : machines) {
    if (std::isfinite(machine.voltage) && machine.voltage > 0.0)
      continue;
    machine.voltage = nominalVoltageByZone.value(
        findZone(machine.bus), nominalVoltageForNode(machine.bus));
  }
  for (QVariant &transformerValue : transformers) {
    QVariantMap transformer = transformerValue.toMap();
    const QString from = transformer.value(QStringLiteral("from")).toString();
    const QString to = transformer.value(QStringLiteral("to")).toString();
    transformer.insert(
        QStringLiteral("nominalVoltagePrimaryV"),
        nominalVoltageByZone.value(
            findZone(from),
            transformer.value(QStringLiteral("nominalVoltagePrimaryV"))
                .toDouble()));
    transformer.insert(
        QStringLiteral("nominalVoltageSecondaryV"),
        nominalVoltageByZone.value(
            findZone(to),
            transformer.value(QStringLiteral("nominalVoltageSecondaryV"))
                .toDouble()));
    transformerValue = transformer;
  }

  // Keep the DC part of a CGMES HVDC station with the imported case even
  // though the current GUI simulation runners still assemble an AC
  // equivalent for the converter's AC terminal.  The explicit records avoid
  // silently throwing away the DC topology and converter control settings at
  // import time, and provide the data needed by the hybrid AC/DC runner.
  auto canonicalDcNode = [&objects, &dcNodeTopology](QString nodeId) {
    const QVariantMap fields = objects.value(nodeId).fields;
    QString directTopology =
        fields.value(QStringLiteral("DCTopologicalNode")).toString();
    if (directTopology.isEmpty())
      directTopology =
          fields.value(QStringLiteral("DCBaseTerminal.DCNode")).toString();
    if (!directTopology.isEmpty())
      return directTopology;
    return dcNodeTopology.value(nodeId, nodeId);
  };
  const auto orderedDcTerminalRecords =
      [&dcEquipmentTerminalRecords](const QString &equipmentId) {
        QVariantList records = dcEquipmentTerminalRecords.value(equipmentId);
        std::stable_sort(records.begin(), records.end(),
                         [](const QVariant &left, const QVariant &right) {
                           return left.toMap()
                                      .value(QStringLiteral("sequenceNumber"))
                                      .toDouble() <
                                  right.toMap()
                                      .value(QStringLiteral("sequenceNumber"))
                                      .toDouble();
                         });
        return records;
      };
  QMap<QString, QString> idealDcConnectionParent;
  for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
    if (it->type == QStringLiteral("DCNode")) {
      const QString node = canonicalDcNode(it.key());
      idealDcConnectionParent.insert(node, node);
    }
  }
  const auto findIdealDcRoot = [&idealDcConnectionParent](QString node) {
    QString root = node;
    while (idealDcConnectionParent.contains(root) &&
           idealDcConnectionParent.value(root) != root)
      root = idealDcConnectionParent.value(root);
    while (idealDcConnectionParent.contains(node) &&
           idealDcConnectionParent.value(node) != node) {
      const QString parent = idealDcConnectionParent.value(node);
      idealDcConnectionParent.insert(node, root);
      node = parent;
    }
    return root;
  };
  const auto connectIdealDcNodes = [&idealDcConnectionParent,
                                    &findIdealDcRoot](const QString &left,
                                                      const QString &right) {
    if (left.isEmpty() || right.isEmpty())
      return;
    const QString leftRoot = findIdealDcRoot(left);
    const QString rightRoot = findIdealDcRoot(right);
    if (leftRoot != rightRoot)
      idealDcConnectionParent.insert(rightRoot, leftRoot);
  };
  // DC busbars and closed DC switches are ideal connections in the CGMES
  // topological model. Contract them before building the resistive DC graph;
  // inserting an arbitrary tiny resistance here makes the PF ill-conditioned.
  for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
    const bool busbar = it->type == QStringLiteral("DCBusbar");
    const bool dcSwitch = it->type == QStringLiteral("DCSwitch") ||
                          it->type == QStringLiteral("DCBreaker") ||
                          it->type == QStringLiteral("DCDisconnector");
    if (!busbar && !dcSwitch)
      continue;
    if (dcSwitch) {
      const QString open = it->fields.value(QStringLiteral("open")).toString();
      const QString normallyOpen =
          it->fields.value(QStringLiteral("normalOpen")).toString();
      const bool isOpen =
          (open.compare(QStringLiteral("true"), Qt::CaseInsensitive) == 0) ||
          (open.isEmpty() && normallyOpen.compare(QStringLiteral("true"),
                                                  Qt::CaseInsensitive) == 0);
      if (isOpen)
        continue;
    }
    const QVariantList terminals = orderedDcTerminalRecords(it.key());
    if (terminals.size() < 2)
      continue;
    const QString first = canonicalDcNode(
        terminals.front().toMap().value(QStringLiteral("node")).toString());
    for (qsizetype i = 1; i < terminals.size(); ++i) {
      const QString next = canonicalDcNode(
          terminals[i].toMap().value(QStringLiteral("node")).toString());
      connectIdealDcNodes(first, next);
    }
  }
  const auto electricalDcNode = [&canonicalDcNode,
                                 &findIdealDcRoot](const QString &node) {
    return findIdealDcRoot(canonicalDcNode(node));
  };
  QVariantList dcBuses, dcLines, hvdcConverters;
  QSet<QString> listedDcBuses;
  QSet<QString> groundedDcBuses;
  for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
    if (it->type != QStringLiteral("DCGround"))
      continue;
    for (const QVariant &terminal :
         dcEquipmentTerminalRecords.value(it.key())) {
      const QString rawNode =
          terminal.toMap().value(QStringLiteral("node")).toString();
      if (!rawNode.isEmpty())
        groundedDcBuses.insert(electricalDcNode(rawNode));
    }
  }
  auto includeDcBus = [&](const QString &rawNodeId) {
    if (rawNodeId.isEmpty())
      return;
    const QString nodeId = electricalDcNode(rawNodeId);
    if (listedDcBuses.contains(nodeId))
      return;
    listedDcBuses.insert(nodeId);
    const QString name = dcNodeDisplayNames.value(
        nodeId, displayNameFor(rawNodeId).isEmpty()
                    ? QStringLiteral("DC node %1").arg(dcBuses.size() + 1)
                    : displayNameFor(rawNodeId));
    dcBuses.push_back(QVariantMap{
        {QStringLiteral("id"), nodeId},
        {QStringLiteral("name"), name},
        {QStringLiteral("cgmesMRID"), mrids.value(rawNodeId, rawNodeId)},
        {QStringLiteral("grounded"), groundedDcBuses.contains(nodeId)}});
  };
  for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
    if (it->type == QStringLiteral("DCNode"))
      includeDcBus(it.key());
  }
  for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
    if (it->type != QStringLiteral("DCLineSegment") &&
        it->type != QStringLiteral("DCSeriesDevice"))
      continue;
    const QVariantList terminalRecords = orderedDcTerminalRecords(it.key());
    if (terminalRecords.size() < 2)
      continue;
    const QString from = electricalDcNode(
        terminalRecords[0].toMap().value(QStringLiteral("node")).toString());
    const QString to = electricalDcNode(
        terminalRecords[1].toMap().value(QStringLiteral("node")).toString());
    if (from == to)
      continue;
    includeDcBus(from);
    includeDcBus(to);
    QString name = displayNameFor(it.key());
    if (name.isEmpty())
      name = it->type == QStringLiteral("DCSeriesDevice")
                 ? QStringLiteral("DC series device %1").arg(dcLines.size() + 1)
                 : QStringLiteral("DC line %1").arg(dcLines.size() + 1);
    dcLines.push_back(
        QVariantMap{{QStringLiteral("id"), it.key()},
                    {QStringLiteral("name"), name},
                    {QStringLiteral("from"), from},
                    {QStringLiteral("to"), to},
                    {QStringLiteral("resistanceOhm"),
                     numeric(it->fields, {QStringLiteral("resistance"),
                                          QStringLiteral("r")})},
                    {QStringLiteral("modelKind"), it->type},
                    {QStringLiteral("cgmesMRID"), mrids.value(it.key())}});
  }
  for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
    if (it->type != QStringLiteral("DCShunt"))
      continue;
    const QVariantList terminals = orderedDcTerminalRecords(it.key());
    if (terminals.isEmpty())
      continue;
    const double resistance = numeric(
        it->fields, {QStringLiteral("resistance"), QStringLiteral("r")});
    if (!(std::isfinite(resistance) && resistance > 0.0))
      continue;
    const QString node = electricalDcNode(
        terminals.front().toMap().value(QStringLiteral("node")).toString());
    includeDcBus(node);
    if (terminals.size() >= 2) {
      const QString other = electricalDcNode(
          terminals[1].toMap().value(QStringLiteral("node")).toString());
      if (node != other) {
        dcLines.push_back(
            QVariantMap{{QStringLiteral("id"), it.key()},
                        {QStringLiteral("name"), displayNameFor(it.key())},
                        {QStringLiteral("from"), node},
                        {QStringLiteral("to"), other},
                        {QStringLiteral("resistanceOhm"), resistance},
                        {QStringLiteral("modelKind"), it->type},
                        {QStringLiteral("cgmesMRID"), mrids.value(it.key())}});
        includeDcBus(other);
      }
    } else {
      for (qsizetype i = 0; i < dcBuses.size(); ++i) {
        QVariantMap bus = dcBuses[i].toMap();
        if (bus.value(QStringLiteral("id")).toString() != node)
          continue;
        const double existing =
            bus.value(QStringLiteral("shuntConductanceS")).toDouble();
        bus.insert(QStringLiteral("shuntConductanceS"),
                   existing + 1.0 / resistance);
        dcBuses[i] = bus;
        break;
      }
    }
  }
  for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
    if (it->type != QStringLiteral("VsConverter") &&
        it->type != QStringLiteral("CsConverter"))
      continue;
    const QStringList acNodes = equipmentBuses.value(it.key());
    const QVariantList dcTerminalRecords = orderedDcTerminalRecords(it.key());
    if (acNodes.isEmpty() || dcTerminalRecords.isEmpty())
      continue;
    QVariantList converterDcTerminals;
    for (const QVariant &terminalValue : dcTerminalRecords) {
      const QVariantMap terminal = terminalValue.toMap();
      const QString topologyNode =
          electricalDcNode(terminal.value(QStringLiteral("node")).toString());
      includeDcBus(topologyNode);
      converterDcTerminals.push_back(QVariantMap{
          {QStringLiteral("bus"), topologyNode},
          {QStringLiteral("sequenceNumber"),
           terminal.value(QStringLiteral("sequenceNumber"))},
          {QStringLiteral("name"), terminal.value(QStringLiteral("name"))}});
    }
    const QVariantMap &fields = it->fields;
    const double targetUdcV =
        cimVoltageV(numeric(fields, {QStringLiteral("targetUdc")}));
    const QVariantMap controls{
        {QStringLiteral("pPccControl"),
         enumValue(fields.value(QStringLiteral("pPccControl")))},
        {QStringLiteral("qPccControl"),
         enumValue(fields.value(QStringLiteral("qPccControl")))},
        {QStringLiteral("pPcc"), fields.value(QStringLiteral("pPcc"))},
        {QStringLiteral("qPcc"), fields.value(QStringLiteral("qPcc"))},
        {QStringLiteral("targetPpcc"),
         fields.value(QStringLiteral("targetPpcc"))},
        {QStringLiteral("targetUdc"),
         fields.value(QStringLiteral("targetUdc"))},
        {QStringLiteral("targetUdcV"), targetUdcV},
        {QStringLiteral("targetUpcc"),
         fields.value(QStringLiteral("targetUpcc"))},
        {QStringLiteral("targetIdc"),
         fields.value(QStringLiteral("targetIdc"))},
        {QStringLiteral("targetIdcA"),
         numeric(fields, {QStringLiteral("targetIdc")})},
        {QStringLiteral("operatingMode"),
         enumValue(fields.value(QStringLiteral("operatingMode")))}};
    hvdcConverters.push_back(QVariantMap{
        {QStringLiteral("id"), it.key()},
        {QStringLiteral("name"), displayNameFor(it.key())},
        {QStringLiteral("converterType"), it->type},
        {QStringLiteral("acBus"), acNodes.first()},
        {QStringLiteral("dcTerminals"), converterDcTerminals},
        {QStringLiteral("ratedPowerVA"),
         cimApparentPowerVA(numeric(fields, {QStringLiteral("baseS")}))},
        {QStringLiteral("ratedDcVoltageV"),
         cimVoltageV(numeric(fields, {QStringLiteral("ratedUdc")}))},
        {QStringLiteral("activePowerW"),
         cimPowerW(numeric(fields, {QStringLiteral("p")}))},
        // CIM ACDCConverter.p is positive from the AC terminal
        // into the converter. The DC power-flow injection uses
        // this convention too; AC-side generation is the
        // opposite sign used by the GUI's machine equivalent.
        {QStringLiteral("dcActivePowerInjectionW"),
         cimPowerW(numeric(fields, {QStringLiteral("p")}))},
        {QStringLiteral("activePowerInjectionW"),
         -cimPowerW(numeric(fields, {QStringLiteral("p")}))},
        {QStringLiteral("reactivePowerVar"),
         cimPowerW(numeric(fields, {QStringLiteral("q")}))},
        {QStringLiteral("controls"), controls},
        {QStringLiteral("cgmesMRID"), mrids.value(it.key())}});
  }

  if (!machines.empty()) {
    QMap<QString, qsizetype> branchDegree;
    const auto countBranchTerminals =
        [&branchDegree](const QVariantList &branches) {
          for (const QVariant &branchValue : branches) {
            const QVariantMap branch = branchValue.toMap();
            ++branchDegree[branch.value(QStringLiteral("from")).toString()];
            ++branchDegree[branch.value(QStringLiteral("to")).toString()];
          }
        };
    countBranchTerminals(lines);
    countBranchTerminals(transformers);
    const bool hasReferencePriority = std::any_of(
        machines.cbegin(), machines.cend(), [](const CimMachine &machine) {
          return machine.referencePriority > 0;
        });
    const auto slack = std::max_element(
        machines.cbegin(), machines.cend(),
        [hasReferencePriority, &branchDegree](const CimMachine &left,
                                              const CimMachine &right) {
          if (left.gridFollowingConverter != right.gridFollowingConverter)
            return left.gridFollowingConverter;
          const bool leftConnected = branchDegree.value(left.bus) > 0;
          const bool rightConnected = branchDegree.value(right.bus) > 0;
          if (leftConnected != rightConnected)
            return !leftConnected;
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
    sourceMachineOriginalName = names.value(slack->id);
    sourceMachineName = slack->name.isEmpty()
                            ? QStringLiteral("Network injection @ %1")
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
          {QStringLiteral("modelKind"), it->modelKind},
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
    // ENTSO-E publishes boundary profiles as standalone archives even though
    // they intentionally contain no runnable network or slack machine. Keep
    // their buses visible and inspectable on the canvas instead of treating
    // a valid supporting profile as a malformed import. Run validation still
    // rejects it with the normal actionable missing-source/branch message.
    if (!buses.isEmpty() && sourceBus.isEmpty() && lines.isEmpty() &&
        transformers.isEmpty()) {
      result.configuration = {
          {QStringLiteral("buses"), buses},
          {QStringLiteral("lines"), lines},
          {QStringLiteral("transformers"), transformers},
          {QStringLiteral("loads"), loads},
          {QStringLiteral("generators"), generators},
          {QStringLiteral("shunts"), shunts},
          {QStringLiteral("sourceBus"), QString{}},
          {QStringLiteral("frequencyHz"), systemFrequencyHz},
          {QStringLiteral("cgmesSupportOnly"), true},
          {QStringLiteral("cgmesFullModelCount"),
           profileAssessment.fullModelCount},
          {QStringLiteral("cgmesProfileUris"), profileAssessment.profileUris},
          {QStringLiteral("cgmesProfileReleases"), profileAssessment.releases},
          {QStringLiteral("cgmesObservedCimSchemas"), observedSchemas},
          {QStringLiteral("cgmesProfileAssessment"),
           profileAssessment.status()}};
      result.messages.push_back(
          QStringLiteral("Imported %1 as a boundary/support profile. Its %2 "
                         "bus(es) are shown on the canvas; select the related "
                         "complete CGMES case to run PF, DP, or EMT.")
              .arg(profileAssessment.profileUris.isEmpty()
                       ? QStringLiteral("CIM profile")
                       : profileAssessment.profileUris.join(
                             QStringLiteral(", ")))
              .arg(buses.size()));
      return result;
    }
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
      {QStringLiteral("dcBuses"), dcBuses},
      {QStringLiteral("dcLines"), dcLines},
      {QStringLiteral("hvdcConverters"), hvdcConverters},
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
      {QStringLiteral("cgmesFullModelCount"), profileAssessment.fullModelCount},
      {QStringLiteral("cgmesProfileUris"), profileAssessment.profileUris},
      {QStringLiteral("cgmesProfileReleases"), profileAssessment.releases},
      {QStringLiteral("cgmesObservedCimSchemas"), observedSchemas},
      {QStringLiteral("cgmesCompatibilityWarnings"),
       profileAssessment.warnings},
      {QStringLiteral("cgmesProfileAssessment"), profileAssessment.status()},
      {QStringLiteral("simulationTimeSeconds"), 1.0},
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
  if (profileAssessment.fullModelCount == 0) {
    result.messages.push_back(QStringLiteral(
        "CGMES compatibility: no FullModel profile metadata was declared; "
        "this legacy CIM import was checked from its available RDF/XML data."));
  } else {
    result.messages.push_back(
        QStringLiteral(
            "CGMES compatibility: declared profile release(s) %1; profiles: %2")
            .arg(profileAssessment.releases.isEmpty()
                     ? QStringLiteral("unidentified")
                     : profileAssessment.releases.join(QStringLiteral(", ")),
                 profileAssessment.profileUris.join(QStringLiteral(", "))));
    for (const QString &warning : profileAssessment.warnings)
      result.messages.push_back(
          QStringLiteral("CGMES profile review required: %1").arg(warning));
  }
  return result;
}

} // namespace DpsimCimNetworkAdapter
