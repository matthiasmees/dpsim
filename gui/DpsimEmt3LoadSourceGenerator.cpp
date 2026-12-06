// SPDX-License-Identifier: MPL-2.0

#include "DpsimEmt3LoadSourceGenerator.h"

#include "DpsimEmt3SourceFormatting.h"

namespace DpsimEmt3LoadSourceGenerator {

QString generate(const DpsimEmt3CaseModel::Network &network) {
  QString source;
  const auto &loads = network.loads;
  const auto &shunts = network.shunts;
  const auto &piecewiseInductors = network.piecewiseInductors;
  const auto &ssnPassives = network.ssnPassives;
  const auto &busVariables = network.busVariables;
  const auto &busNominalVoltages = network.busNominalVoltages;
  using DpsimEmt3CaseModel::Component;
  using DpsimEmt3SourceFormatting::cppString;
  using DpsimEmt3SourceFormatting::number;
  using DpsimEmt3SourceFormatting::safeId;
  for (const Component &load : loads) {
    const QString variable = safeId(load.id);
    const double active =
        load.parameters.value(QStringLiteral("activePowerW"), 30000.0)
            .toDouble();
    const double reactive =
        load.parameters.value(QStringLiteral("reactivePowerVar"), 15000.0)
            .toDouble();
    if (load.kind == QStringLiteral("ssn-induction-motor")) {
      const int polePairs =
          load.parameters.value(QStringLiteral("polePairs"), 2).toInt();
      const double rs =
          load.parameters.value(QStringLiteral("statorResistanceOhm"), 2.0)
              .toDouble();
      const double rr =
          load.parameters.value(QStringLiteral("rotorResistanceOhm"), 1.5)
              .toDouble();
      const double ls =
          load.parameters.value(QStringLiteral("statorInductanceH"), 0.16)
              .toDouble();
      const double lr =
          load.parameters.value(QStringLiteral("rotorInductanceH"), 0.16)
              .toDouble();
      const double lm =
          load.parameters.value(QStringLiteral("mutualInductanceH"), 0.15)
              .toDouble();
      const double inertia =
          load.parameters.value(QStringLiteral("rotorInertiaKgM2"), 0.05)
              .toDouble();
      const double damping =
          load.parameters.value(QStringLiteral("mechanicalDampingNmS"), 0.003)
              .toDouble();
      source += QStringLiteral(
                    "  auto %1EMT = EMT::Ph3::SSN_InductionMotor::make(%2);\n"
                    "  %1EMT->setParameters(frequency, %3, %4, %5, %6, %7, %8, "
                    "%9, %10, 0.0, 0.0, true);\n"
                    "  %1EMT->connect({EMT::SimNode::GND, %11EMT});\n")
                    .arg(variable, cppString(load.id))
                    .arg(polePairs)
                    .arg(number(rs))
                    .arg(number(rr))
                    .arg(number(ls))
                    .arg(number(lr))
                    .arg(number(lm))
                    .arg(number(inertia))
                    .arg(number(damping))
                    .arg(busVariables.at(load.connections.front()));
    } else if (load.kind == QStringLiteral("current-source")) {
      source +=
          QStringLiteral("  auto %1EMT = EMT::Ph3::CurrentSource::make(%2);\n"
                         "  %1EMT->connect({EMT::SimNode::GND, %3EMT});\n")
              .arg(variable, cppString(load.id),
                   busVariables.at(load.connections.front()));
    } else if (load.kind == QStringLiteral("controlled-current-source")) {
      source +=
          QStringLiteral(
              "  auto %1EMT = EMT::Ph3::ControlledCurrentSource::make(%2);\n"
              "  %1EMT->connect({EMT::SimNode::GND, %3EMT});\n")
              .arg(variable, cppString(load.id),
                   busVariables.at(load.connections.front()));
    } else if (load.kind == QStringLiteral("ssn-impedance-load")) {
      const double busVoltage = busNominalVoltages.at(load.connections.front());
      source += QStringLiteral(
                    "  auto %1EMT = EMT::Ph3::SSN::ImpedanceLoad::make(%2);\n"
                    "  %1EMT->setParameters(%3, %4, %5);\n")
                    .arg(variable, cppString(load.id + QStringLiteral("_EMT")),
                         number(active), number(reactive), number(busVoltage));
    } else if (load.kind == QStringLiteral("rx-load")) {
      source += QStringLiteral("  auto %1EMT = EMT::Ph3::RXLoad::make(%2);\n")
                    .arg(variable, cppString(load.id));
      source +=
          QStringLiteral(
              "  %1EMT->setParameters(Math::singlePhasePowerToThreePhase(%2),\n"
              "      Math::singlePhasePowerToThreePhase(%3), "
              "nominalVoltage);\n")
              .arg(variable, number(active), number(reactive));
    } else {
      source += QStringLiteral("  auto %1EMT = EMT::Ph3::PQLoad::make(%2);\n")
                    .arg(variable, cppString(load.id));
      source +=
          QStringLiteral("  %1EMT->setParameters(%2, %3, nominalVoltage);\n")
              .arg(variable, number(active), number(reactive));
    }
    if (load.kind != QStringLiteral("current-source") &&
        load.kind != QStringLiteral("controlled-current-source") &&
        load.kind != QStringLiteral("ssn-induction-motor"))
      source += QStringLiteral("  %1EMT->connect({%2EMT});\n")
                    .arg(variable, busVariables.at(load.connections.front()));
  }
  for (const Component &shunt : shunts) {
    const QString variable = safeId(shunt.id);
    const double conductance =
        shunt.parameters.value(QStringLiteral("conductanceS"), 1e-6).toDouble();
    const double susceptance =
        shunt.parameters.value(QStringLiteral("susceptanceS"), 0.0).toDouble();
    source += QStringLiteral("  auto %1EMT = EMT::Ph3::Shunt::make(%2);\n"
                             "  %1EMT->setParameters(%3, %4);\n"
                             "  %1EMT->connect({%5EMT});\n")
                  .arg(variable, cppString(shunt.id), number(conductance),
                       number(susceptance),
                       busVariables.at(shunt.connections.front()));
  }
  for (const Component &inductor : piecewiseInductors) {
    const QString variable = safeId(inductor.id);
    const double inductance =
        inductor.parameters.value(QStringLiteral("inductanceH"), 0.01)
            .toDouble();
    const double kneeCurrent =
        inductor.parameters.value(QStringLiteral("kneeCurrentA"), 100.0)
            .toDouble();
    const double saturationCurrent =
        inductor.parameters.value(QStringLiteral("saturationCurrentA"), 200.0)
            .toDouble();
    const double saturationInductance =
        inductor.parameters
            .value(QStringLiteral("saturationInductanceH"), 0.001)
            .toDouble();
    const double kneeFlux = inductance * kneeCurrent;
    const double saturationFlux =
        kneeFlux + saturationInductance * (saturationCurrent - kneeCurrent);
    source +=
        QStringLiteral(
            "  auto %1EMT = EMT::Ph3::PiecewiseLinearInductor::make(%2);\n"
            "  %1EMT->setParameters(std::vector<Real>{0.0, %3, %4},\n"
            "      std::vector<Real>{0.0, %5, %6});\n"
            "  %1EMT->connect({EMT::SimNode::GND, %7EMT});\n")
            .arg(variable, cppString(inductor.id + QStringLiteral("_EMT")),
                 number(kneeFlux), number(saturationFlux), number(kneeCurrent),
                 number(saturationCurrent),
                 busVariables.at(inductor.connections.front()));
  }
  for (const Component &passive : ssnPassives) {
    const QString variable = safeId(passive.id);
    const bool capacitor = passive.kind == QStringLiteral("ssn-capacitor");
    const QString parameter = capacitor ? QStringLiteral("capacitanceF")
                                        : QStringLiteral("inductanceH");
    const double value =
        passive.parameters.value(parameter, capacitor ? 10e-6 : 0.5).toDouble();
    const QString className =
        capacitor ? QStringLiteral("Capacitor") : QStringLiteral("Inductor");
    source +=
        QStringLiteral("  auto %1EMT = EMT::Ph3::SSN::%2::make(%3);\n"
                       "  %1EMT->setParameters(Matrix::Identity(3, 3) * %4);\n"
                       "  %1EMT->connect({EMT::SimNode::GND, %5EMT});\n")
            .arg(variable, className,
                 cppString(passive.id + QStringLiteral("_EMT")), number(value),
                 busVariables.at(passive.connections.front()));
  }
  return source;
}

} // namespace DpsimEmt3LoadSourceGenerator
