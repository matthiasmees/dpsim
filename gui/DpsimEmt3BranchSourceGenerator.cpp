// SPDX-License-Identifier: MPL-2.0

#include "DpsimEmt3BranchSourceGenerator.h"

#include "DpsimEmt3SourceFormatting.h"

namespace DpsimEmt3BranchSourceGenerator {

QString generate(const DpsimEmt3CaseModel::Network &network,
                 double nominalVoltage) {
  QString source;
  const auto &branches = network.lines;
  const auto &busVariables = network.busVariables;
  using DpsimEmt3CaseModel::Component;
  using DpsimEmt3SourceFormatting::cppString;
  using DpsimEmt3SourceFormatting::number;
  using DpsimEmt3SourceFormatting::safeId;
  const auto emtTerminal = [&busVariables](const Component &component,
                                           int port) {
    const QString bus = component.connections.value(port);
    return bus.isEmpty() ? QStringLiteral("EMT::SimNode::GND")
                         : busVariables.at(bus) + QStringLiteral("EMT");
  };
  for (const Component &line : branches) {
    const QString variable = safeId(line.id);
    if (line.kind == QStringLiteral("half-decoupling-line")) {
      const double resistance =
          line.parameters.value(QStringLiteral("resistanceOhm"), 0.5)
              .toDouble();
      const double inductance =
          line.parameters.value(QStringLiteral("inductanceH"), 0.01).toDouble();
      const double capacitance =
          line.parameters.value(QStringLiteral("capacitanceF"), 1e-4)
              .toDouble();
      source +=
          QStringLiteral(
              "  auto %1EMT = EMT::Ph3::HalfDecouplingLine::make(%2);\n"
              "  auto %1EMT_B = EMT::Ph3::HalfDecouplingLine::make(%3);\n"
              "  const Matrix %1R = Matrix::Identity(3, 3) * %4;\n"
              "  const Matrix %1L = Matrix::Identity(3, 3) * %5;\n"
              "  const Matrix %1C = Matrix::Identity(3, 3) * %6;\n"
              "  %1EMT->setParameters(%1R, %1L, %1C);\n"
              "  %1EMT_B->setParameters(%1R, %1L, %1C);\n"
              "  %1EMT->connect({%7});\n"
              "  %1EMT_B->connect({%8});\n"
              "  %1EMT->setCouplingSource(%1EMT_B->mSendingVolt, "
              "%1EMT_B->mSendingCur);\n"
              "  %1EMT_B->setCouplingSource(%1EMT->mSendingVolt, "
              "%1EMT->mSendingCur);\n")
              .arg(variable, cppString(line.id + QStringLiteral("_A")),
                   cppString(line.id + QStringLiteral("_B")),
                   number(resistance), number(inductance), number(capacitance),
                   emtTerminal(line, 0), emtTerminal(line, 1));
      continue;
    }
    if (line.kind == QStringLiteral("transformer")) {
      const double primary =
          line.parameters
              .value(QStringLiteral("nominalVoltagePrimaryV"), nominalVoltage)
              .toDouble();
      const double secondary =
          line.parameters
              .value(QStringLiteral("nominalVoltageSecondaryV"), nominalVoltage)
              .toDouble();
      const double rated =
          line.parameters.value(QStringLiteral("ratedPowerVA"), 100000.0)
              .toDouble();
      const double ratio =
          line.parameters.value(QStringLiteral("ratioAbs"), primary / secondary)
              .toDouble();
      const double phase =
          line.parameters.value(QStringLiteral("phaseShiftRad"), 0.0)
              .toDouble();
      const double resistance =
          line.parameters.value(QStringLiteral("resistanceOhm"), 0.01)
              .toDouble();
      const double inductance =
          line.parameters.value(QStringLiteral("inductanceH"), 0.1e-3)
              .toDouble();
      source +=
          QStringLiteral("  auto %1EMT = EMT::Ph3::Transformer::make(%2, %2, "
                         "Logger::Level::off, true);\n"
                         "  %1EMT->setParameters(%3, %4, %5, %6, %7,\n"
                         "      Math::singlePhaseParameterToThreePhase(%8),\n"
                         "      Math::singlePhaseParameterToThreePhase(%9));\n"
                         "  %1EMT->connect({%10, %11});\n")
              .arg(variable, cppString(line.id), number(primary),
                   number(secondary), number(rated), number(ratio),
                   number(phase), number(resistance), number(inductance),
                   emtTerminal(line, 0), emtTerminal(line, 1));
      continue;
    }
    if (line.kind == QStringLiteral("ssn-transformer")) {
      const double primary =
          line.parameters
              .value(QStringLiteral("nominalVoltagePrimaryV"), nominalVoltage)
              .toDouble();
      const double secondary =
          line.parameters
              .value(QStringLiteral("nominalVoltageSecondaryV"), nominalVoltage)
              .toDouble();
      const double rated =
          line.parameters.value(QStringLiteral("ratedPowerVA"), 100000.0)
              .toDouble();
      const double ratio =
          line.parameters.value(QStringLiteral("ratioAbs"), primary / secondary)
              .toDouble();
      const double resistance =
          line.parameters.value(QStringLiteral("resistanceOhm"), 0.01)
              .toDouble();
      const double inductance =
          line.parameters.value(QStringLiteral("inductanceH"), 0.1e-3)
              .toDouble();
      const double noLoadCurrent =
          line.parameters.value(QStringLiteral("noLoadCurrentPu"), 0.01)
              .toDouble();
      const double noLoadLoss =
          line.parameters.value(QStringLiteral("noLoadLossPu"), 0.001)
              .toDouble();
      source += QStringLiteral(
                    "  auto %1EMT = EMT::Ph3::SSN::Transformer::make(%2, %2, "
                    "Logger::Level::off, true);\n"
                    "  %1EMT->setParameters(%3, %4, %5, %6, 0.0,\n"
                    "      Math::singlePhaseParameterToThreePhase(%7),\n"
                    "      Math::singlePhaseParameterToThreePhase(%8));\n"
                    "  %1EMT->setMagnetizingBranch(%9, %10);\n"
                    "  %1EMT->connect({%11, %12});\n")
                    .arg(variable, cppString(line.id), number(primary),
                         number(secondary), number(rated), number(ratio),
                         number(resistance), number(inductance),
                         number(noLoadCurrent), number(noLoadLoss),
                         emtTerminal(line, 0), emtTerminal(line, 1));
      continue;
    }
    const bool ssnRlc = line.kind == QStringLiteral("ssn-rlc");
    const double resistance =
        line.parameters
            .value(QStringLiteral("resistanceOhm"),
                   ssnRlc ? 10.0
                          : ((line.kind == QStringLiteral("resistor") ||
                              line.kind == QStringLiteral("series-resistor"))
                                 ? 10.0
                                 : 0.01))
            .toDouble();
    const double inductance =
        line.parameters
            .value(QStringLiteral("inductanceH"),
                   ssnRlc ? 0.05
                          : (line.kind == QStringLiteral("inductor") ? 0.01
                                                                     : 0.1e-3))
            .toDouble();
    const double capacitance =
        line.parameters
            .value(QStringLiteral("capacitanceF"), ssnRlc ? 15e-6 : 1e-6)
            .toDouble();
    if (line.kind == QStringLiteral("ssn-pi-line")) {
      source +=
          QStringLiteral("  auto %1EMT = EMT::Ph3::SSN::PiLine::make(%2);\n"
                         "  %1EMT->setParameters(\n"
                         "      Math::singlePhaseParameterToThreePhase(%3),\n"
                         "      Math::singlePhaseParameterToThreePhase(%4),\n"
                         "      Math::singlePhaseParameterToThreePhase(%5),\n"
                         "      Matrix::Identity(3, 3) * 1e-6);\n")
              .arg(variable, cppString(line.id + QStringLiteral("_EMT")),
                   number(resistance), number(inductance), number(capacitance));
    } else if (line.kind == QStringLiteral("ssn-rlc")) {
      source +=
          QStringLiteral(
              "  auto %1EMT = EMT::Ph3::SSN::Full_Serial_RLC::make(%2);\n"
              "  %1EMT->setParameters(\n"
              "      Matrix::Identity(3, 3) * %3,\n"
              "      Matrix::Identity(3, 3) * %4,\n"
              "      Matrix::Identity(3, 3) * %5);\n")
              .arg(variable, cppString(line.id + QStringLiteral("_EMT")),
                   number(resistance), number(inductance), number(capacitance));
    } else if (line.kind == QStringLiteral("pi-line")) {
      source += QStringLiteral("  auto %1EMT = EMT::Ph3::PiLine::make(%2);\n")
                    .arg(variable, cppString(line.id));
      source +=
          QStringLiteral("  %1EMT->setParameters(\n"
                         "      Math::singlePhaseParameterToThreePhase(%2),\n"
                         "      Math::singlePhaseParameterToThreePhase(%3),\n"
                         "      Math::singlePhaseParameterToThreePhase(%4));\n")
              .arg(variable, number(resistance), number(inductance),
                   number(capacitance));
    } else if (line.kind == QStringLiteral("rx-line")) {
      source += QStringLiteral("  auto %1EMT = EMT::Ph3::RxLine::make(%2);\n")
                    .arg(variable, cppString(line.id));
      source +=
          QStringLiteral("  %1EMT->setParameters(\n"
                         "      Math::singlePhaseParameterToThreePhase(%2),\n"
                         "      Math::singlePhaseParameterToThreePhase(%3),\n"
                         "      Matrix::Zero(3, 3), Matrix::Zero(3, 3));\n")
              .arg(variable, number(resistance), number(inductance));
    } else if (line.kind == QStringLiteral("resistor")) {
      source += QStringLiteral("  auto %1EMT = EMT::Ph3::Resistor::make(%2);\n"
                               "  "
                               "%1EMT->setParameters(Math::"
                               "singlePhaseParameterToThreePhase(%3));\n")
                    .arg(variable, cppString(line.id), number(resistance));
    } else if (line.kind == QStringLiteral("series-resistor")) {
      source +=
          QStringLiteral("  auto %1EMT = EMT::Ph3::SeriesResistor::make(%2);\n"
                         "  %1EMT->setParameters(%3);\n")
              .arg(variable, cppString(line.id), number(resistance));
    } else if (line.kind == QStringLiteral("inductor")) {
      source += QStringLiteral("  auto %1EMT = EMT::Ph3::Inductor::make(%2);\n"
                               "  "
                               "%1EMT->setParameters(Math::"
                               "singlePhaseParameterToThreePhase(%3));\n")
                    .arg(variable, cppString(line.id), number(inductance));
    } else if (line.kind == QStringLiteral("series-switch")) {
      const double openResistance =
          line.parameters.value(QStringLiteral("openResistanceOhm"), 1e6)
              .toDouble();
      const double closedResistance =
          line.parameters.value(QStringLiteral("closedResistanceOhm"), 1e-3)
              .toDouble();
      const bool closed =
          line.parameters.value(QStringLiteral("closed"), true).toBool();
      source +=
          QStringLiteral("  auto %1EMT = EMT::Ph3::SeriesSwitch::make(%2);\n"
                         "  %1EMT->setParameters(%3, %4, %5);\n")
              .arg(variable, cppString(line.id), number(openResistance),
                   number(closedResistance),
                   closed ? QStringLiteral("true") : QStringLiteral("false"));
    } else if (line.kind == QStringLiteral("switch")) {
      const double openResistance =
          line.parameters.value(QStringLiteral("openResistanceOhm"), 1e6)
              .toDouble();
      const double closedResistance =
          line.parameters.value(QStringLiteral("closedResistanceOhm"), 1e-3)
              .toDouble();
      const bool closed =
          line.parameters.value(QStringLiteral("closed"), true).toBool();
      source +=
          QStringLiteral("  auto %1EMT = EMT::Ph3::Switch::make(%2);\n"
                         "  %1EMT->setParameters(Matrix::Identity(3, 3) * %3, "
                         "Matrix::Identity(3, 3) * %4, %5);\n"
                         "  "
                         "%1EMT->setSwitchingMode(EMT::Ph3::Switch::"
                         "SwitchingMode::Ideal);\n")
              .arg(variable, cppString(line.id), number(openResistance),
                   number(closedResistance),
                   closed ? QStringLiteral("true") : QStringLiteral("false"));
    } else {
      source += QStringLiteral("  auto %1EMT = EMT::Ph3::Capacitor::make(%2);\n"
                               "  "
                               "%1EMT->setParameters(Math::"
                               "singlePhaseParameterToThreePhase(%3));\n")
                    .arg(variable, cppString(line.id), number(capacitance));
    }
    source += QStringLiteral("  %1EMT->connect({%2, %3});\n")
                  .arg(variable, emtTerminal(line, 0), emtTerminal(line, 1));
  }
  return source;
}

} // namespace DpsimEmt3BranchSourceGenerator
