// SPDX-License-Identifier: MPL-2.0

#include "DpsimEmt3CaseGenerator.h"
#include "DpsimCanvasCaseSupport.h"
#include "DpsimEmt3BranchSourceGenerator.h"
#include "DpsimEmt3CaseModel.h"
#include "DpsimEmt3CaseValidator.h"
#include "DpsimEmt3EventSourceGenerator.h"
#include "DpsimEmt3GeneratorSourceGenerator.h"
#include "DpsimEmt3GfmSourceGenerator.h"
#include "DpsimEmt3InverterSourceGenerator.h"
#include "DpsimEmt3LoadSourceGenerator.h"
#include "DpsimEmt3PowerFlowSourceGenerator.h"
#include "DpsimEmt3RuntimeSourceGenerator.h"
#include "DpsimEmt3SourceFormatting.h"
#include "DpsimEmt3SourceNameNormalizer.h"

#include <map>
#include <vector>

namespace {
using DpsimCanvasCaseSupport::isTransformerKind;
using DpsimEmt3CaseModel::Bus;
using DpsimEmt3CaseModel::Component;
using DpsimEmt3SourceFormatting::cppString;
using DpsimEmt3SourceFormatting::number;

} // namespace

QVariantMap DpsimEmt3CaseGenerator::generate(const QVariantMap &configuration) {
  const DpsimEmt3CaseModel::PreparedCase prepared =
      DpsimEmt3CaseValidator::prepare(configuration);
  if (!prepared.errors.isEmpty())
    return {{QStringLiteral("runnable"), false},
            {QStringLiteral("errors"), prepared.errors},
            {QStringLiteral("warnings"), prepared.warnings}};

  const DpsimEmt3CaseModel::Network &network = prepared.network;
  const auto &busVariables = network.busVariables;
  const auto &sources = network.sources;
  const auto &pvGenerators = network.pvGenerators;
  const auto &pqInverters = network.pqInverters;
  const auto &lines = network.lines;
  const auto &loads = network.loads;
  const auto &shunts = network.shunts;
  const auto &piecewiseInductors = network.piecewiseInductors;
  const auto &ssnPassives = network.ssnPassives;
  const double frequency = prepared.frequencyHz;
  const double timeStep = prepared.timeStepSeconds;
  const double duration = prepared.durationSeconds;
  const double nominalVoltage = prepared.nominalVoltageV;
  const double sourceVoltage = prepared.sourceVoltageV;
  QStringList errors;
  const QStringList warnings = prepared.warnings;
  // Keep the generated example readable even when its source model uses UUIDs
  // (as CIM imports commonly do). These names are only applied to the emitted
  // C++ text; the original IDs remain the keys for connections and events.
  std::map<QString, QString> generatedComponentNames;
  std::map<QString, int> generatedNameCounts;
  const auto nameComponent = [&](const Component &component,
                                 const QString &prefix) {
    const int index = ++generatedNameCounts[prefix];
    generatedComponentNames[component.id] = prefix + QString::number(index);
  };
  const auto nameComponents = [&](const std::vector<Component> &items,
                                  const QString &prefix) {
    for (const Component &component : items)
      nameComponent(component, prefix);
  };
  nameComponents(sources, QStringLiteral("source"));
  nameComponents(pvGenerators, QStringLiteral("generator"));
  nameComponents(pqInverters, QStringLiteral("inverter"));
  for (const Component &line : lines)
    nameComponent(line, isTransformerKind(line.kind)
                            ? QStringLiteral("transformer")
                            : QStringLiteral("line"));
  nameComponents(loads, QStringLiteral("load"));
  nameComponents(shunts, QStringLiteral("shunt"));
  nameComponents(piecewiseInductors, QStringLiteral("inductor"));
  for (const Component &passive : ssnPassives)
    nameComponent(passive, passive.kind == QStringLiteral("ssn-capacitor")
                               ? QStringLiteral("capacitor")
                               : QStringLiteral("inductor"));

  QString code = QString::fromUtf8(
                     R"CPP(// Generated from the DPsim blank 3-phase EMT canvas.
#include <DPsim.h>
#include <dpsim/Event.h>
#include <dpsim-models/EMT/EMT_Ph3_SSN_InductionMotor.h>
#include <dpsim-models/EMT/EMT_Ph3_SSN_PiLine.h>
#include <dpsim-models/EMT/EMT_Ph3_SSN_Transformer.h>
#include <algorithm>
#include <functional>
#include <iostream>
#include <utility>

using namespace CPS;
using namespace DPsim;

class CanvasCallbackEvent final : public Event {
public:
  CanvasCallbackEvent(Real time, std::function<void()> callback)
      : Event(time), mCallback(std::move(callback)) {}
  void execute() override { mCallback(); }

private:
  std::function<void()> mCallback;
};

int main() {
  const Real frequency = %1;
  const Real timeStep = %2;
  const Real finalTime = %3;
  const Real nominalVoltage = %4;
  const Real sourceVoltageRms = %5;
  const MatrixComp sourceVoltage = Math::singlePhaseVariableToThreePhase(
      Complex(sourceVoltageRms, 0.0));

)CPP")
                     .arg(number(frequency), number(timeStep), number(duration),
                          number(nominalVoltage), number(sourceVoltage));

  code += DpsimEmt3PowerFlowSourceGenerator::generate(
      network, frequency, timeStep, nominalVoltage, sourceVoltage,
      prepared.slackGeneratorId);
  if (!sources.empty() &&
      sources.front().kind == QStringLiteral("voltage-source"))
    code += QStringLiteral(
                "\n  auto sourceEMT = EMT::Ph3::VoltageSource::make(%1);\n")
                .arg(cppString(sources.front().id));
  else if (!sources.empty() &&
           sources.front().kind == QStringLiteral("controlled-voltage-source"))
    code += QStringLiteral("\n  auto sourceEMT = "
                           "EMT::Ph3::ControlledVoltageSource::make(%1);\n")
                .arg(cppString(sources.front().id));
  else if (!sources.empty() &&
           sources.front().kind == QStringLiteral("voltage-source-norton"))
    code +=
        QStringLiteral(
            "\n  auto sourceEMT = EMT::Ph3::VoltageSourceNorton::make(%1);\n")
            // Keep the EMT Norton source out of the name-based PF attribute
            // copy: it is paired with a PF network injection, a different
            // model whose internal voltage/current matrices do not match.
            .arg(cppString(sources.front().id + QStringLiteral("_EMT")));
  else if (!sources.empty())
    code += QStringLiteral(
                "\n  auto sourceEMT = EMT::Ph3::NetworkInjection::make(%1);\n")
                .arg(cppString(sources.front().id));
  if (!sources.empty() &&
      sources.front().kind == QStringLiteral("controlled-voltage-source"))
    code += QStringLiteral("  sourceEMT->setParameters((RMS3PH_TO_PEAK1PH * "
                           "Math::singlePhaseVariableToThreePhase(Complex("
                           "sourceVoltageRms, 0.0))).real());\n");
  else if (!sources.empty() &&
           sources.front().kind == QStringLiteral("voltage-source-norton")) {
    const double resistance =
        sources.front()
            .parameters.value(QStringLiteral("resistanceOhm"), 0.1)
            .toDouble();
    code +=
        QStringLiteral("  sourceEMT->setParameters(Complex(RMS3PH_TO_PEAK1PH * "
                       "sourceVoltageRms, 0.0), frequency, %1);\n")
            .arg(number(resistance));
  } else if (!sources.empty())
    code += QStringLiteral(
        "  sourceEMT->setParameters(sourceVoltage, frequency);\n");
  if (!sources.empty() &&
      (sources.front().kind == QStringLiteral("voltage-source") ||
       sources.front().kind == QStringLiteral("controlled-voltage-source") ||
       sources.front().kind == QStringLiteral("voltage-source-norton")))
    code +=
        QStringLiteral("  sourceEMT->connect({EMT::SimNode::GND, %1EMT});\n")
            .arg(busVariables.at(sources.front().connections.front()));
  else if (!sources.empty())
    code += QStringLiteral("  sourceEMT->connect({%1EMT});\n")
                .arg(busVariables.at(sources.front().connections.front()));
  code += DpsimEmt3GeneratorSourceGenerator::generate(network, frequency);
  code += DpsimEmt3InverterSourceGenerator::generate(network, frequency);
  code += DpsimEmt3BranchSourceGenerator::generate(network, nominalVoltage);
  code += DpsimEmt3LoadSourceGenerator::generate(network);
  const DpsimEmt3RuntimeSourceGenerator::Result runtimeSource =
      DpsimEmt3RuntimeSourceGenerator::generate(
          network, configuration.value(QStringLiteral("events")).toList(),
          duration, timeStep);
  errors += runtimeSource.errors;
  if (!errors.isEmpty())
    return {{QStringLiteral("runnable"), false},
            {QStringLiteral("errors"), errors},
            {QStringLiteral("warnings"), warnings}};
  code += runtimeSource.source;

  DpsimEmt3SourceNameNormalizer::normalize(code, network,
                                           generatedComponentNames);

  return {{QStringLiteral("runnable"), true},
          {QStringLiteral("source"), code},
          {QStringLiteral("warnings"), warnings},
          {QStringLiteral("errors"), errors}};
}
