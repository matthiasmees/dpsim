// SPDX-License-Identifier: MPL-2.0

#include "DpsimEmt3InverterSourceGenerator.h"

#include "DpsimEmt3SourceFormatting.h"

namespace DpsimEmt3InverterSourceGenerator {

QString generate(const DpsimEmt3CaseModel::Network &network, double frequency) {
  QString source;
  const auto &inverters = network.pqInverters;
  const auto &busVariables = network.busVariables;
  const auto &busNominalVoltages = network.busNominalVoltages;
  using DpsimEmt3CaseModel::Component;
  using DpsimEmt3SourceFormatting::cppString;
  using DpsimEmt3SourceFormatting::number;
  using DpsimEmt3SourceFormatting::safeId;
  for (const Component &inverter : inverters) {
    const QString variable = safeId(inverter.id);
    const double active =
        inverter.parameters.value(QStringLiteral("activePowerW"), 10000.0)
            .toDouble();
    const double reactive =
        inverter.parameters.value(QStringLiteral("reactivePowerVar"), 5000.0)
            .toDouble();
    const double omega = 2.0 * 3.14159265358979323846 * frequency;
    const double voltage = busNominalVoltages.at(inverter.connections.front());
    const QString busVariable = busVariables.at(inverter.connections.front());
    if (inverter.kind == QStringLiteral("vsi-state-space")) {
      const double lf =
          inverter.parameters.value(QStringLiteral("filterInductanceH"), 2e-3)
              .toDouble();
      const double cf =
          inverter.parameters.value(QStringLiteral("filterCapacitanceF"), 10e-6)
              .toDouble();
      const double rf =
          inverter.parameters.value(QStringLiteral("filterResistanceOhm"), 0.2)
              .toDouble();
      const double rc = inverter.parameters
                            .value(QStringLiteral("couplingResistanceOhm"), 0.2)
                            .toDouble();
      source +=
          QStringLiteral(
              "  auto %1EMT = "
              "EMT::Ph3::AvVoltSourceInverterStateSpace::make(%2);\n"
              "  %1EMT->setParameters(%3, %4, %5, %6, %7, 0.25, 0.2, %7,\n"
              "      %8, %9, 0.05, 0.2, 0.25, 1.0);\n"
              "  %1EMT->connect({EMT::SimNode::GND, %10EMT});\n")
              .arg(variable, cppString(inverter.id + QStringLiteral("_EMT")),
                   number(lf), number(cf), number(rf), number(rc),
                   number(omega), number(active), number(reactive),
                   busVariable);
    } else if (inverter.kind == QStringLiteral("vsi-average-dq")) {
      source +=
          QStringLiteral(
              "  auto %1EMT = EMT::Ph3::AvVoltageSourceInverterDQ::make(%2, "
              "%2, Logger::Level::off, false);\n"
              "  %1EMT->setParameters(%3, %4, %5, %6);\n"
              "  %1EMT->setControllerParameters(0.25, 0.2, 0.05, 0.2, 0.25, "
              "1.0, %3);\n"
              "  %1EMT->setFilterParameters(2e-3, 10e-6, 0.2, 0.2);\n"
              "  %1EMT->withControl(true);\n"
              "  %1EMT->connect({%7EMT});\n")
              .arg(variable, cppString(inverter.id + QStringLiteral("_EMT")),
                   number(omega), number(voltage), number(active),
                   number(reactive), busVariable);
    } else if (inverter.kind == QStringLiteral("gfl")) {
      source +=
          QStringLiteral("  auto %1EMT = EMT::Ph3::GFL::make(%2);\n"
                         "  %1EMT->setParameters(%3, %4, %5, %6);\n"
                         "  %1EMT->setControllerParameters(0.25, 0.2, 0.05, "
                         "0.2, 0.25, 1.0, %3);\n"
                         "  %1EMT->setFilterParameters(2e-3, 10e-6, 0.2);\n"
                         "  %1EMT->withControl(true);\n"
                         "  %1EMT->connect({%7EMT});\n")
              .arg(variable, cppString(inverter.id + QStringLiteral("_EMT")),
                   number(omega), number(voltage), number(active),
                   number(reactive), busVariable);
    } else {
      const QString model = inverter.kind == QStringLiteral("ssn-gfl")
                                ? QStringLiteral("SSN_GFL")
                                : QStringLiteral("SSN_GFL_Split");
      source +=
          QStringLiteral("  auto %1EMT = EMT::Ph3::%2::make(%3);\n"
                         "  %1EMT->setParameters(2e-3, 10e-6, 0.2, 0.2, %4,\n"
                         "      0.25, 0.2, %4, %5, %6, 0.05, 0.2, 0.25, 1.0);\n"
                         "  %1EMT->connect({EMT::SimNode::GND, %7EMT});\n")
              .arg(variable, model,
                   cppString(inverter.id + QStringLiteral("_EMT")),
                   number(omega), number(active), number(reactive),
                   busVariable);
    }
  }
  return source;
}

} // namespace DpsimEmt3InverterSourceGenerator
