// SPDX-License-Identifier: MPL-2.0

#include "DpsimEmt3InverterSourceGenerator.h"

#include "DpsimEmt3SourceFormatting.h"

namespace DpsimEmt3InverterSourceGenerator {

QString generate(const DpsimEmt3CaseModel::Network &network, double frequency) {
  QString source;
  const auto &inverters = network.pqInverters;
  const auto &busVariables = network.busVariables;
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
              "  %1EMT->setParameters(%3, %4, %5, %6, %7, 0.25, 0.2, "
              "%7,\n"
              "      %8, %9, 0.05, 0.2, 0.25, 1.0);\n"
              "  %1EMT->connect({EMT::SimNode::GND, %10EMT});\n")
              .arg(variable, cppString(inverter.id + QStringLiteral("_EMT")),
                   number(lf), number(cf), number(rf), number(rc),
                   number(omega), number(active), number(reactive),
                   busVariable);
      continue;
    }

    // Legacy aliases in imported canvas files are translated to the same
    // SSN GFL model as the current SSN palette entry. The state-space VSI has
    // a dedicated SSN implementation above.
    const QString model = inverter.kind == QStringLiteral("ssn-gfl-split")
                              ? QStringLiteral("SSN_GFL_Split")
                              : QStringLiteral("SSN_GFL");
    const double lf =
        inverter.parameters.value(QStringLiteral("filterInductanceH"), 2e-3)
            .toDouble();
    const double cf =
        inverter.parameters.value(QStringLiteral("filterCapacitanceF"), 10e-6)
            .toDouble();
    const double rf =
        inverter.parameters.value(QStringLiteral("filterResistanceOhm"), 0.2)
            .toDouble();
    const double rc =
        inverter.parameters.value(QStringLiteral("couplingResistanceOhm"), 0.2)
            .toDouble();
    source +=
        QStringLiteral("  auto %1EMT = EMT::Ph3::%2::make(%3);\n"
                       "  %1EMT->setParameters(%4, %5, %6, %7, %8,\n"
                       "      0.25, 0.2, %8, %9, %10, 0.05, 0.2, 0.25, 1.0);\n"
                       "  %1EMT->connect({EMT::SimNode::GND, %11EMT});\n")
            .arg(variable, model,
                 cppString(inverter.id + QStringLiteral("_EMT")), number(lf),
                 number(cf), number(rf), number(rc), number(omega),
                 number(active), number(reactive), busVariable);
  }
  return source;
}

} // namespace DpsimEmt3InverterSourceGenerator
