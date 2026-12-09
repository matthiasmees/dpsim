#include "DpsimCimExporter.h"

#include "DpsimCanvasNetworkAdapter.h"

#include <QMap>
#include <QPair>
#include <QRegularExpression>
#include <QSaveFile>
#include <QXmlStreamWriter>

#include <algorithm>
#include <cmath>

DpsimCimExporter::Result
DpsimCimExporter::exportNetwork(const QString &templateId,
                                const QVariantMap &configuration,
                                const QString &path) {
  Result result;
  const auto reportError = [&result](const QString &title,
                                     const QString &message,
                                     const QString &guidance) {
    result.title = title;
    result.message = message;
    result.guidance = guidance;
  };
  QVariantMap network = configuration;
  QVariantList buses, lines, transformers, loads, generators, shunts;
  QString sourceBus = network.value(QStringLiteral("sourceBus")).toString();
  double sourceVoltageV =
      network.value(QStringLiteral("sourceVoltageKv"), 20.0).toDouble() *
      1000.0;
  if (templateId == QStringLiteral("ieee9-pf")) {
    network.insert(QStringLiteral("frequencyHz"), 60.0);
    buses = network.value(QStringLiteral("layoutBuses")).toList();
    QVariantMap nominalVoltageByBus;
    for (const QVariant &entry :
         network.value(QStringLiteral("baseComponents")).toList()) {
      const QVariantMap component = entry.toMap();
      const QString kind = component.value(QStringLiteral("kind")).toString();
      if (kind == QStringLiteral("source")) {
        const QString bus = component.value(QStringLiteral("bus")).toString();
        if (component.value(QStringLiteral("busType")).toString() ==
            QStringLiteral("Slack")) {
          sourceBus = bus;
          sourceVoltageV =
              component.value(QStringLiteral("voltageV")).toDouble();
        }
        nominalVoltageByBus.insert(bus,
                                   component.value(QStringLiteral("voltageV")));
        generators.push_back(QVariantMap{
            {QStringLiteral("id"), component.value(QStringLiteral("id"))},
            {QStringLiteral("name"), component.value(QStringLiteral("id"))},
            {QStringLiteral("bus"), bus},
            {QStringLiteral("activePowerKw"),
             component.value(QStringLiteral("activePowerKw"))},
            {QStringLiteral("reactivePowerKvar"),
             component.value(QStringLiteral("reactivePowerKvar"))},
            {QStringLiteral("ratedPowerKVA"),
             component.value(QStringLiteral("ratedPowerKVA"))},
            {QStringLiteral("voltageV"),
             component.value(QStringLiteral("voltageV"))}});
      } else if (kind == QStringLiteral("load")) {
        loads.push_back(QVariantMap{
            {QStringLiteral("id"), component.value(QStringLiteral("id"))},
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
        transformers.push_back(component);
        nominalVoltageByBus.insert(
            component.value(QStringLiteral("from")).toString(),
            component.value(QStringLiteral("nominalVoltagePrimaryV")));
        nominalVoltageByBus.insert(
            component.value(QStringLiteral("to")).toString(),
            component.value(QStringLiteral("nominalVoltageSecondaryV")));
      }
    }
    for (QVariant &entry : buses) {
      QVariantMap bus = entry.toMap();
      bus.insert(QStringLiteral("nominalVoltageV"),
                 nominalVoltageByBus.value(
                     bus.value(QStringLiteral("id")).toString(), 230000.0));
      entry = bus;
    }
    lines.append(network.value(QStringLiteral("extraLines")).toList());
    transformers.append(
        network.value(QStringLiteral("extraTransformers")).toList());
    for (const QVariant &entry :
         network.value(QStringLiteral("extraLoads")).toList()) {
      QVariantMap load = entry.toMap();
      load.insert(QStringLiteral("activePowerKw"),
                  load.value(QStringLiteral("activePowerMw"), 10.0).toDouble() *
                      1000.0);
      load.insert(
          QStringLiteral("reactivePowerKvar"),
          load.value(QStringLiteral("reactivePowerMvar"), 5.0).toDouble() *
              1000.0);
      loads.push_back(load);
    }
  } else {
    buses = network.value(QStringLiteral("buses")).toList();
    lines = network.value(QStringLiteral("lines")).toList();
    transformers = network.value(QStringLiteral("transformers")).toList();
    loads = network.value(QStringLiteral("loads")).toList();
    generators = network.value(QStringLiteral("generators")).toList();
    shunts = network.value(QStringLiteral("shunts")).toList();
    if (buses.isEmpty() &&
        !network.value(QStringLiteral("emt3Components")).toList().isEmpty()) {
      const QVariantMap translated =
          DpsimCanvasNetworkAdapter::toNetworkConfiguration(network);
      const QStringList errors =
          translated.value(QStringLiteral("errors")).toStringList();
      if (!errors.isEmpty()) {
        reportError(
            QStringLiteral("Could not export CIM network"),
            errors.join(QLatin1Char('\n')),
            QStringLiteral(
                "Fix the highlighted component connections and try again."));
        return result;
      }
      network = translated.value(QStringLiteral("configuration")).toMap();
      buses = network.value(QStringLiteral("buses")).toList();
      lines = network.value(QStringLiteral("lines")).toList();
      transformers = network.value(QStringLiteral("transformers")).toList();
      loads = network.value(QStringLiteral("loads")).toList();
      generators = network.value(QStringLiteral("generators")).toList();
      shunts = network.value(QStringLiteral("shunts")).toList();
    }
  }
  if (buses.size() < 2) {
    reportError(
        QStringLiteral("Could not export CIM network"),
        QStringLiteral("The current case has fewer than two buses."),
        QStringLiteral("Add or import a connected network before exporting."));
    return result;
  }
  if (sourceBus.isEmpty() && !generators.isEmpty())
    sourceBus =
        generators.first().toMap().value(QStringLiteral("bus")).toString();
  if (sourceVoltageV <= 0.0) {
    for (const QVariant &entry : generators) {
      const QVariantMap generator = entry.toMap();
      if (generator.value(QStringLiteral("bus")).toString() == sourceBus) {
        sourceVoltageV = generator.value(QStringLiteral("voltageV")).toDouble();
        break;
      }
    }
  }
  if (sourceVoltageV <= 0.0)
    sourceVoltageV = buses.first()
                         .toMap()
                         .value(QStringLiteral("nominalVoltageV"), 20000.0)
                         .toDouble();
  const double frequency =
      network.value(QStringLiteral("frequencyHz"), 50.0).toDouble();

  auto cimId = [](QString id) {
    id.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_]")),
               QStringLiteral("_"));
    if (id.isEmpty() || id.front().isDigit())
      id.prepend(QStringLiteral("id_"));
    return id;
  };
  QSaveFile output(path);
  if (!output.open(QIODevice::WriteOnly | QIODevice::Text)) {
    reportError(QStringLiteral("Could not export CIM network"),
                output.errorString(),
                QStringLiteral("Choose a writable destination and try again."));
    return result;
  }
  QXmlStreamWriter xml(&output);
  xml.setAutoFormatting(true);
  xml.writeStartDocument();
  xml.writeStartElement(QStringLiteral("rdf:RDF"));
  xml.writeNamespace(
      QStringLiteral("http://www.w3.org/1999/02/22-rdf-syntax-ns#"),
      QStringLiteral("rdf"));
  xml.writeNamespace(
      QStringLiteral("http://iec.ch/TC57/2012/CIM-schema-cim16#"),
      QStringLiteral("cim"));
  xml.writeNamespace(
      QStringLiteral("http://iec.ch/TC57/61970-552/ModelDescription/1#"),
      QStringLiteral("md"));
  auto beginObject = [&xml, &cimId](const QString &type, const QString &id) {
    xml.writeStartElement(QStringLiteral("cim:") + type);
    xml.writeAttribute(QStringLiteral("rdf:ID"), cimId(id));
  };
  auto value = [&xml](const QString &property, const QVariant &v) {
    xml.writeTextElement(QStringLiteral("cim:") + property, v.toString());
  };
  auto writeMrid = [&value](const QVariantMap &object, const QString &id) {
    const QString mrid =
        object.value(QStringLiteral("cgmesMRID")).toString().trimmed();
    value(QStringLiteral("IdentifiedObject.mRID"), mrid.isEmpty() ? id : mrid);
  };
  auto writeIdentifiedName = [&value](const QVariantMap &object,
                                      const QString &id) {
    const bool importedNameMetadata =
        object.contains(QStringLiteral("cgmesOriginalName")) &&
        !object.value(QStringLiteral("cgmesMRID")).toString().isEmpty();
    const QString name =
        importedNameMetadata
            ? object.value(QStringLiteral("cgmesOriginalName"))
                  .toString()
                  .trimmed()
            : object
                  .value(QStringLiteral("displayName"),
                         object.value(QStringLiteral("name"), id))
                  .toString()
                  .trimmed();
    if (!name.isEmpty())
      value(QStringLiteral("IdentifiedObject.name"), name);
  };
  auto reference = [&xml](const QString &property, const QString &id) {
    xml.writeStartElement(QStringLiteral("cim:") + property);
    xml.writeAttribute(QStringLiteral("rdf:resource"),
                       QStringLiteral("#") + id);
    xml.writeEndElement();
  };
  beginObject(QStringLiteral("BaseFrequency"),
              QStringLiteral("baseFrequency_system"));
  value(QStringLiteral("IdentifiedObject.name"),
        QStringLiteral("%1 Hz system base").arg(frequency));
  value(QStringLiteral("BaseFrequency.nominalFrequency"), frequency);
  xml.writeEndElement();
  auto terminal = [&](const QString &equipment, const QString &bus, int index) {
    const QString terminalId =
        cimId(equipment) + QStringLiteral("_terminal%1").arg(index);
    beginObject(QStringLiteral("Terminal"), terminalId);
    value(QStringLiteral("IdentifiedObject.name"), terminalId);
    reference(QStringLiteral("Terminal.ConductingEquipment"), cimId(equipment));
    reference(QStringLiteral("Terminal.TopologicalNode"), cimId(bus));
    value(QStringLiteral("ACDCTerminal.connected"), QStringLiteral("true"));
    value(QStringLiteral("ACDCTerminal.sequenceNumber"), index);
    xml.writeEndElement();
    return terminalId;
  };
  const QList<QPair<QString, QString>> dynamicsProperties{
      {QStringLiteral("inertiaSeconds"),
       QStringLiteral("RotatingMachineDynamics.inertia")},
      {QStringLiteral("dampingPu"),
       QStringLiteral("RotatingMachineDynamics.damping")},
      {QStringLiteral("resistancePu"),
       QStringLiteral("RotatingMachineDynamics.statorResistance")},
      {QStringLiteral("xdPu"),
       QStringLiteral("SynchronousMachineTimeConstantReactance.xDirectSync")},
      {QStringLiteral("xqPu"),
       QStringLiteral("SynchronousMachineTimeConstantReactance.xQuadSync")},
      {QStringLiteral("xdTransientPu"),
       QStringLiteral("SynchronousMachineTimeConstantReactance.xDirectTrans")},
      {QStringLiteral("xqTransientPu"),
       QStringLiteral("SynchronousMachineTimeConstantReactance.xQuadTrans")},
      {QStringLiteral("td0TransientSeconds"),
       QStringLiteral("SynchronousMachineTimeConstantReactance.tpdo")},
      {QStringLiteral("tq0TransientSeconds"),
       QStringLiteral("SynchronousMachineTimeConstantReactance.tpqo")}};

  QMap<qint64, QString> baseVoltages;
  for (const QVariant &entry : buses) {
    const QVariantMap bus = entry.toMap();
    const qint64 voltage = qRound64(
        bus.value(QStringLiteral("nominalVoltageV"), 20000.0).toDouble());
    baseVoltages.insert(voltage, QStringLiteral("baseVoltage_%1").arg(voltage));
  }
  for (auto it = baseVoltages.cbegin(); it != baseVoltages.cend(); ++it) {
    beginObject(QStringLiteral("BaseVoltage"), it.value());
    value(QStringLiteral("IdentifiedObject.name"),
          QStringLiteral("%1 kV").arg(it.key() / 1000.0));
    value(QStringLiteral("BaseVoltage.nominalVoltage"), it.key() / 1000.0);
    xml.writeEndElement();
  }
  for (const QVariant &entry : buses) {
    const QVariantMap bus = entry.toMap();
    const QString id = bus.value(QStringLiteral("id")).toString();
    const qint64 voltage = qRound64(
        bus.value(QStringLiteral("nominalVoltageV"), 20000.0).toDouble());
    beginObject(QStringLiteral("TopologicalNode"), id);
    writeMrid(bus, id);
    writeIdentifiedName(bus, id);
    reference(QStringLiteral("TopologicalNode.BaseVoltage"),
              baseVoltages.value(voltage));
    xml.writeEndElement();
  }
  auto writeBranch = [&](const QVariant &entry, bool transformer) {
    const QVariantMap branch = entry.toMap();
    const QString id = branch.value(QStringLiteral("id")).toString();
    const QString from = branch.value(QStringLiteral("from")).toString();
    const QString to = branch.value(QStringLiteral("to")).toString();
    if (id.isEmpty() || from.isEmpty() || to.isEmpty())
      return false;
    beginObject(transformer ? QStringLiteral("PowerTransformer")
                            : QStringLiteral("ACLineSegment"),
                id);
    writeMrid(branch, id);
    writeIdentifiedName(branch, id);
    QString terminal1, terminal2;
    if (transformer) {
      xml.writeEndElement();
      terminal1 = terminal(id, from, 1);
      terminal2 = terminal(id, to, 2);
      const double rated =
          branch.value(QStringLiteral("ratedPowerVA"), 100e6).toDouble() / 1e6;
      const double r =
          branch.value(QStringLiteral("resistanceOhm"), 0.01).toDouble() / 2.0;
      const double x =
          2.0 * 3.14159265358979323846 * frequency *
          branch.value(QStringLiteral("inductanceH"), 1e-3).toDouble() / 2.0;
      const double fromV =
          branch.value(QStringLiteral("nominalVoltagePrimaryV"), 20000.0)
              .toDouble();
      const double toV =
          branch.value(QStringLiteral("nominalVoltageSecondaryV"), 20000.0)
              .toDouble();
      const double windingRatedFromV =
          branch.value(QStringLiteral("windingRatedVoltagePrimaryV"), fromV)
              .toDouble();
      const double windingRatedToV =
          branch.value(QStringLiteral("windingRatedVoltageSecondaryV"), toV)
              .toDouble();
      const double windingRatio = windingRatedFromV / windingRatedToV;
      const double tapFactor =
          windingRatio > 0.0
              ? branch.value(QStringLiteral("ratioAbs"), windingRatio)
                        .toDouble() /
                    windingRatio
              : 1.0;
      const bool hasTapChanger =
          std::isfinite(tapFactor) && std::abs(tapFactor - 1.0) > 1e-9;
      const QString tapChangerId = cimId(id) + QStringLiteral("_tap");
      const double phaseShiftRad =
          branch.value(QStringLiteral("phaseShiftRad"), 0.0).toDouble();
      const bool hasPhaseTapChanger =
          std::isfinite(phaseShiftRad) && std::abs(phaseShiftRad) > 1e-12;
      const QString phaseTapChangerId =
          cimId(id) + QStringLiteral("_phase_tap");
      for (int i = 1; i <= 2; ++i) {
        const QString endId = cimId(id) + QStringLiteral("_end%1").arg(i);
        beginObject(QStringLiteral("PowerTransformerEnd"), endId);
        reference(QStringLiteral("PowerTransformerEnd.PowerTransformer"),
                  cimId(id));
        reference(QStringLiteral("PowerTransformerEnd.Terminal"),
                  i == 1 ? terminal1 : terminal2);
        if (i == 1 && hasTapChanger)
          reference(QStringLiteral("PowerTransformerEnd.RatioTapChanger"),
                    tapChangerId);
        if (i == 1 && hasPhaseTapChanger)
          reference(QStringLiteral("PowerTransformerEnd.PhaseTapChanger"),
                    phaseTapChangerId);
        value(QStringLiteral("PowerTransformerEnd.endNumber"), i);
        value(QStringLiteral("PowerTransformerEnd.ratedU"),
              (i == 1 ? windingRatedFromV : windingRatedToV) / 1000.0);
        value(QStringLiteral("PowerTransformerEnd.ratedS"), rated);
        value(QStringLiteral("PowerTransformerEnd.r"), r);
        value(QStringLiteral("PowerTransformerEnd.x"), x);
        xml.writeEndElement();
      }
      if (hasTapChanger) {
        const int tapPosition = tapFactor >= 1.0 ? 1 : -1;
        beginObject(QStringLiteral("RatioTapChanger"), tapChangerId);
        value(QStringLiteral("TapChanger.neutralStep"), 0);
        value(QStringLiteral("TapChanger.normalStep"), 0);
        value(QStringLiteral("TapChanger.step"), tapPosition);
        value(QStringLiteral("RatioTapChanger.stepVoltageIncrement"),
              std::abs(tapFactor - 1.0) * 100.0);
        xml.writeEndElement();
      }
      if (hasPhaseTapChanger) {
        beginObject(QStringLiteral("PhaseTapChangerLinear"), phaseTapChangerId);
        value(QStringLiteral("TapChanger.neutralStep"), 0);
        value(QStringLiteral("TapChanger.normalStep"), 0);
        value(QStringLiteral("TapChanger.step"), 1);
        value(QStringLiteral("PhaseTapChangerLinear.stepPhaseShiftIncrement"),
              phaseShiftRad * 180.0 / 3.14159265358979323846);
        xml.writeEndElement();
      }
    } else {
      value(QStringLiteral("Conductor.length"), 1.0);
      value(QStringLiteral("ACLineSegment.r"),
            std::max(1e-6, branch.value(QStringLiteral("resistanceOhm"), 0.01)
                               .toDouble()));
      value(QStringLiteral("ACLineSegment.x"),
            2.0 * 3.14159265358979323846 * frequency *
                branch.value(QStringLiteral("inductanceH"), 1e-3).toDouble());
      value(QStringLiteral("ACLineSegment.bch"),
            2.0 * 3.14159265358979323846 * frequency *
                branch.value(QStringLiteral("capacitanceF"), 0.0).toDouble());
      value(QStringLiteral("ACLineSegment.gch"),
            branch.value(QStringLiteral("conductanceS"), 0.0).toDouble());
      xml.writeEndElement();
      terminal1 = terminal(id, from, 1);
      terminal2 = terminal(id, to, 2);
    }
    return true;
  };
  for (const QVariant &entry : lines)
    writeBranch(entry, false);
  for (const QVariant &entry : transformers)
    writeBranch(entry, true);

  for (const QVariant &entry : loads) {
    const QVariantMap load = entry.toMap();
    const QString id = load.value(QStringLiteral("id")).toString();
    const QString bus = load.value(QStringLiteral("bus")).toString();
    if (id.isEmpty() || bus.isEmpty())
      continue;
    beginObject(QStringLiteral("EnergyConsumer"), id);
    writeMrid(load, id);
    writeIdentifiedName(load, id);
    const double pMW =
        load.contains(QStringLiteral("activePowerW"))
            ? load.value(QStringLiteral("activePowerW")).toDouble() / 1e6
            : load.value(QStringLiteral("activePowerKw"), 0.0).toDouble() /
                  1000.0;
    const double qMvar =
        load.contains(QStringLiteral("reactivePowerVar"))
            ? load.value(QStringLiteral("reactivePowerVar")).toDouble() / 1e6
            : load.value(QStringLiteral("reactivePowerKvar"), 0.0).toDouble() /
                  1000.0;
    value(QStringLiteral("EnergyConsumer.pfixed"), pMW);
    value(QStringLiteral("EnergyConsumer.qfixed"), qMvar);
    xml.writeEndElement();
    terminal(id, bus, 1);
  }
  for (const QVariant &entry : shunts) {
    const QVariantMap shunt = entry.toMap();
    const QString id = shunt.value(QStringLiteral("id")).toString();
    const QString bus = shunt.value(QStringLiteral("bus")).toString();
    if (id.isEmpty() || bus.isEmpty())
      continue;
    beginObject(QStringLiteral("LinearShuntCompensator"), id);
    writeMrid(shunt, id);
    writeIdentifiedName(shunt, id);
    value(QStringLiteral("ShuntCompensator.normalSections"), 1);
    value(QStringLiteral("ShuntCompensator.sections"), 1);
    value(QStringLiteral("LinearShuntCompensator.gPerSection"),
          shunt.value(QStringLiteral("conductanceS"), 0.0));
    value(QStringLiteral("LinearShuntCompensator.bPerSection"),
          shunt.value(QStringLiteral("susceptanceS"), 0.0));
    xml.writeEndElement();
    terminal(id, bus, 1);
  }
  for (const QVariant &entry : generators) {
    const QVariantMap generator = entry.toMap();
    const QString id = generator.value(QStringLiteral("id")).toString();
    const QString bus = generator.value(QStringLiteral("bus")).toString();
    if (id.isEmpty() || bus.isEmpty())
      continue;
    const QVariantMap parameters =
        generator.value(QStringLiteral("modelParameters")).toMap();
    const QString converterType =
        parameters.value(QStringLiteral("cgmesConverterType")).toString();
    const bool isGridFollowingConverter =
        converterType == QStringLiteral("VsConverter") ||
        converterType == QStringLiteral("CsConverter");
    beginObject(isGridFollowingConverter ? converterType
                                         : QStringLiteral("SynchronousMachine"),
                id);
    writeMrid(generator, id);
    writeIdentifiedName(generator, id);
    const double pMW =
        generator.contains(QStringLiteral("activePowerW"))
            ? generator.value(QStringLiteral("activePowerW")).toDouble() / 1e6
            : generator.value(QStringLiteral("activePowerKw"), 0.0).toDouble() /
                  1000.0;
    const double qMvar =
        generator.contains(QStringLiteral("reactivePowerVar"))
            ? generator.value(QStringLiteral("reactivePowerVar")).toDouble() /
                  1e6
            : generator.value(QStringLiteral("reactivePowerKvar"), 0.0)
                      .toDouble() /
                  1000.0;
    const double ratedMVA =
        generator.contains(QStringLiteral("ratedPowerVA"))
            ? generator.value(QStringLiteral("ratedPowerVA")).toDouble() / 1e6
            : generator.value(QStringLiteral("ratedPowerKVA"), 100000.0)
                      .toDouble() /
                  1000.0;
    if (isGridFollowingConverter) {
      value(QStringLiteral("ACDCConverter.p"), -pMW);
      value(QStringLiteral("ACDCConverter.q"), -qMvar);
      value(QStringLiteral("ACDCConverter.baseS"), ratedMVA);
      value(QStringLiteral("VsConverter.targetUpcc"),
            generator.value(QStringLiteral("voltageV"), 20000.0).toDouble() /
                1000.0);
      const QString pControl =
          parameters.value(QStringLiteral("cgmesPControl")).toString();
      const QString qControl =
          parameters.value(QStringLiteral("cgmesQControl")).toString();
      if (!pControl.isEmpty())
        value(QStringLiteral("VsConverter.pPccControl"), pControl);
      if (!qControl.isEmpty())
        value(QStringLiteral("VsConverter.qPccControl"), qControl);
    } else {
      value(QStringLiteral("SynchronousMachine.p"), -pMW);
      value(QStringLiteral("SynchronousMachine.q"), -qMvar);
      value(QStringLiteral("RotatingMachine.ratedS"), ratedMVA);
      value(QStringLiteral("RotatingMachine.ratedU"),
            generator.value(QStringLiteral("voltageV"), 20000.0).toDouble() /
                1000.0);
    }
    xml.writeEndElement();
    terminal(id, bus, 1);
    bool hasDynamicsData =
        parameters.contains(QStringLiteral("cgmesModelType")) ||
        parameters.contains(QStringLiteral("cgmesRotorType"));
    for (const auto &property : dynamicsProperties)
      hasDynamicsData = hasDynamicsData || parameters.contains(property.first);
    if (hasDynamicsData) {
      const QString dynamicsId = id + QStringLiteral("_dynamics");
      beginObject(QStringLiteral("SynchronousMachineTimeConstantReactance"),
                  dynamicsId);
      const QVariantMap dynamicsIdentity{
          {QStringLiteral("cgmesMRID"),
           parameters.value(QStringLiteral("cgmesDynamicsMRID"), dynamicsId)},
          {QStringLiteral("cgmesOriginalName"),
           parameters.value(QStringLiteral("cgmesDynamicsOriginalName"))},
          {QStringLiteral("displayName"),
           QStringLiteral("Dynamics for %1")
               .arg(generator.value(QStringLiteral("displayName"), id)
                        .toString())}};
      writeMrid(dynamicsIdentity, dynamicsId);
      writeIdentifiedName(dynamicsIdentity, dynamicsId);
      reference(QStringLiteral("SynchronousMachineDynamics.synchronousMachine"),
                cimId(id));
      const QString modelType =
          parameters.value(QStringLiteral("cgmesModelType")).toString();
      const QString rotorType =
          parameters.value(QStringLiteral("cgmesRotorType")).toString();
      if (!modelType.isEmpty())
        value(
            QStringLiteral("SynchronousMachineTimeConstantReactance.modelType"),
            modelType);
      if (!rotorType.isEmpty())
        value(
            QStringLiteral("SynchronousMachineTimeConstantReactance.rotorType"),
            rotorType);
      for (const auto &property : dynamicsProperties) {
        if (!parameters.contains(property.first))
          continue;
        bool ok = false;
        const double parameter = parameters.value(property.first).toDouble(&ok);
        if (ok && std::isfinite(parameter))
          value(property.second, parameter);
      }
      xml.writeEndElement();
    }
  }
  if (!sourceBus.isEmpty()) {
    const QString id = network
                           .value(QStringLiteral("slackMachineId"),
                                  QStringLiteral("DPsimReferenceGrid"))
                           .toString();
    const QVariantMap sourceIdentity{
        {QStringLiteral("cgmesMRID"),
         network.value(QStringLiteral("slackMachineMRID"), id)},
        {QStringLiteral("cgmesOriginalName"),
         network.value(QStringLiteral("sourceOriginalName"))},
        {QStringLiteral("displayName"),
         network.value(QStringLiteral("sourceName"),
                       QStringLiteral("Reference grid"))}};
    beginObject(QStringLiteral("ExternalNetworkInjection"), id);
    writeMrid(sourceIdentity, id);
    writeIdentifiedName(sourceIdentity, id);
    value(QStringLiteral("ExternalNetworkInjection.p"), 0.0);
    value(QStringLiteral("ExternalNetworkInjection.q"), 0.0);
    value(QStringLiteral("RotatingMachine.ratedS"), 1000.0);
    value(QStringLiteral("RotatingMachine.ratedU"), sourceVoltageV / 1000.0);
    xml.writeEndElement();
    terminal(id, sourceBus, 1);
  }
  xml.writeEndElement();
  xml.writeEndDocument();
  if (!output.commit()) {
    reportError(QStringLiteral("Could not export CIM network"),
                output.errorString(),
                QStringLiteral(
                    "Check the destination folder and available disk space."));
    return result;
  }
  result.success = true;
  return result;
}
