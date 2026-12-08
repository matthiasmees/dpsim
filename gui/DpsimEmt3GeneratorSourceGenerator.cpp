// SPDX-License-Identifier: MPL-2.0

#include "DpsimEmt3GeneratorSourceGenerator.h"

#include "DpsimEmt3GfmSourceGenerator.h"
#include "DpsimEmt3SourceFormatting.h"

#include <cmath>

namespace DpsimEmt3GeneratorSourceGenerator {

QString generate(const DpsimEmt3CaseModel::Network &network, double frequency) {
  QString source;
  const auto &generators = network.pvGenerators;
  const auto &busVariables = network.busVariables;
  const auto &busNominalVoltages = network.busNominalVoltages;
  using DpsimEmt3CaseModel::Component;
  using DpsimEmt3SourceFormatting::cppString;
  using DpsimEmt3SourceFormatting::number;
  using DpsimEmt3SourceFormatting::safeId;
  for (const Component &generator : generators) {
    const QString variable = safeId(generator.id);
    if (generator.kind == QStringLiteral("ssn-gfm") ||
        generator.kind == QStringLiteral("vsi-voltage-control-vco")) {
      source += generateGfmEmtSource(
          generator.id, busVariables.at(generator.connections.front()),
          busNominalVoltages.at(generator.connections.front()), frequency,
          generator.parameters);
    } else if (generator.kind ==
               QStringLiteral("ssn-synchronous-generator-full-order")) {
      const auto value = [&generator](const QString &key, double fallback) {
        return generator.parameters.value(key, fallback).toDouble();
      };
      const QString bus = busVariables.at(generator.connections.front());
      source +=
          QStringLiteral(
              "  auto %1EMT = "
              "EMT::Ph3::SSN::SynchronGeneratorFullOrder::make(%2);\n"
              "  %1EMT->setParametersOperationalPerUnit(\n"
              "      %3, %4, frequency, %5, %6, %7, %8, %9, %10, %11, %12, "
              "%13, %14, %15, %16, %17, %18, %19);\n"
              "  %1EMT->connect({EMT::SimNode::GND, %20EMT});\n")
              .arg(variable, cppString(generator.id + QStringLiteral("_EMT")))
              .arg(number(
                  value(QStringLiteral("ratedApparentPowerVA"), 100000.)))
              .arg(number(
                  value(QStringLiteral("voltageV"),
                        busNominalVoltages.at(generator.connections.front()))))
              .arg(number(value(QStringLiteral("poleNumber"), 2.)))
              .arg(number(value(QStringLiteral("nominalFieldCurrentA"), 1300.)))
              .arg(number(value(QStringLiteral("resistancePu"), 0.003)))
              .arg(number(value(QStringLiteral("xdPu"), 1.8)))
              .arg(number(value(QStringLiteral("xqPu"), 1.7)))
              .arg(number(value(QStringLiteral("xdTransientPu"), 0.3)))
              .arg(number(value(QStringLiteral("xqTransientPu"), 0.55)))
              .arg(number(value(QStringLiteral("xdSubtransientPu"), 0.2)))
              .arg(number(value(QStringLiteral("xqSubtransientPu"), 0.2)))
              .arg(number(value(QStringLiteral("leakageInductancePu"), 0.15)))
              .arg(number(value(QStringLiteral("td0TransientSeconds"), 8.)))
              .arg(number(value(QStringLiteral("tq0TransientSeconds"), 0.4)))
              .arg(
                  number(value(QStringLiteral("td0SubtransientSeconds"), 0.03)))
              .arg(
                  number(value(QStringLiteral("tq0SubtransientSeconds"), 0.05)))
              .arg(number(value(QStringLiteral("inertiaSeconds"), 3.5)))
              .arg(bus);
      if (generator.parameters.value(QStringLiteral("governorEnabled"))
              .toBool())
        source +=
            QStringLiteral(
                "  %1EMT->setGovernorTurbineParameters(%2, %3, %4);\n")
                .arg(variable)
                .arg(number(value(QStringLiteral("governorDroop"), 0.05)))
                .arg(number(
                    value(QStringLiteral("governorTimeConstantSeconds"), 0.2)))
                .arg(number(
                    value(QStringLiteral("turbineTimeConstantSeconds"), 0.5)));
    } else if (generator.kind == QStringLiteral("ssn-synchronous-generator") ||
               generator.kind.contains(QStringLiteral("synchronous-generator"),
                                       Qt::CaseInsensitive)) {
      const double rated =
          generator.parameters
              .value(QStringLiteral("ratedApparentPowerVA"), 100000.0)
              .toDouble();
      const double voltage =
          generator.parameters
              .value(QStringLiteral("voltageV"),
                     busNominalVoltages.at(generator.connections.front()))
              .toDouble();
      const double inertia =
          generator.parameters.value(QStringLiteral("inertiaSeconds"), 3.5)
              .toDouble();
      const double resistance =
          generator.parameters.value(QStringLiteral("resistancePu"), 0.003)
              .toDouble();
      const double xdTransient =
          generator.parameters.value(QStringLiteral("xdTransientPu"), 0.3)
              .toDouble();
      const double xqTransient =
          generator.parameters.value(QStringLiteral("xqTransientPu"), 0.55)
              .toDouble();
      const double xd =
          generator.parameters.value(QStringLiteral("xdPu"), 1.8).toDouble();
      const double xq =
          generator.parameters.value(QStringLiteral("xqPu"), 1.7).toDouble();
      const double td0Transient =
          generator.parameters.value(QStringLiteral("td0TransientSeconds"), 8.0)
              .toDouble();
      const double tq0Transient =
          generator.parameters.value(QStringLiteral("tq0TransientSeconds"), 0.4)
              .toDouble();
      const double damping =
          generator.parameters.value(QStringLiteral("dampingPu"), 1.0)
              .toDouble();
      const QString bus = busVariables.at(generator.connections.front());
      source +=
          QStringLiteral(
              "  const Complex %1SolvedVoltage = %2PF->voltage()(0, 0);\n")
              .arg(variable, bus);
      source +=
          QStringLiteral(
              "  const Complex %1SolvedPower = %1PF->getApparentPower();\n"
              "  auto %1EMT = "
              "EMT::Ph3::SSN::SynchronGenerator4Order::make(%2);\n")
              .arg(variable, cppString(generator.id + QStringLiteral("_EMT")));
      QString parameters = QStringLiteral(
          "  %1EMT->setParametersOperationalPerUnit(%2, %3, frequency, %4, %5, "
          "%6, %7, %8, %9, %10, %11, %12);\n");
      parameters = parameters.arg(variable)
                       .arg(number(rated))
                       .arg(number(voltage))
                       .arg(number(inertia))
                       .arg(number(resistance))
                       .arg(number(xdTransient))
                       .arg(number(xqTransient))
                       .arg(number(xd))
                       .arg(number(xq))
                       .arg(number(td0Transient))
                       .arg(number(tq0Transient))
                       .arg(number(damping));
      source += parameters;
      if (generator.parameters.value(QStringLiteral("governorEnabled"))
              .toBool()) {
        source +=
            QStringLiteral(
                "  %1EMT->setGovernorTurbineParameters(%2, %3, %4);\n")
                .arg(variable)
                .arg(number(generator.parameters
                                .value(QStringLiteral("governorDroop"), 0.05)
                                .toDouble()))
                .arg(number(
                    generator.parameters
                        .value(QStringLiteral("governorTimeConstantSeconds"),
                               0.2)
                        .toDouble()))
                .arg(number(
                    generator.parameters
                        .value(QStringLiteral("turbineTimeConstantSeconds"),
                               0.5)
                        .toDouble()));
      }
      QString initialValues = QStringLiteral(
          "  %1EMT->setPowerflowInitialValues(%1SolvedPower.real() / %2, "
          "%1SolvedPower.imag() / %2,\n"
          "      std::abs(%1SolvedVoltage) / %3, "
          "std::arg(%1SolvedVoltage));\n");
      initialValues =
          initialValues.arg(variable).arg(number(rated)).arg(number(voltage));
      source += initialValues;
      source +=
          QStringLiteral("  %1EMT->connect({EMT::SimNode::GND, %2EMT});\n")
              .arg(variable, bus);
    } else if (generator.kind == QStringLiteral("vsi-voltage-control-vco")) {
      const double voltage =
          generator.parameters
              .value(QStringLiteral("voltageV"),
                     busNominalVoltages.at(generator.connections.front()))
              .toDouble();
      const double lf = generator.parameters
                            .value(QStringLiteral("filterInductanceH"), 100e-6)
                            .toDouble();
      const double cf = generator.parameters
                            .value(QStringLiteral("filterCapacitanceF"), 2.5e-3)
                            .toDouble();
      const double rf =
          generator.parameters
              .value(QStringLiteral("filterResistanceOhm"), 2.07e-3)
              .toDouble();
      const double rc =
          generator.parameters
              .value(QStringLiteral("couplingResistanceOhm"), 10e-6)
              .toDouble();
      source +=
          QStringLiteral(
              "  auto %1EMT = EMT::Ph3::VSIVoltageControlVCO::make(%2, %2, "
              "Logger::Level::off, false);\n"
              "  %1EMT->setParameters(2.0 * 3.14159265358979323846 * "
              "frequency, %3, 0.0);\n"
              "  %1EMT->setControllerParameters(0.25, 0.2, 0.25, 1.0, 2.0 "
              "* 3.14159265358979323846 * frequency);\n"
              "  %1EMT->setFilterParameters(%4, %5, %6, %7);\n"
              "  %1EMT->withControl(true);\n"
              "  %1EMT->connect({%8EMT});\n")
              .arg(variable, cppString(generator.id),
                   number(voltage * std::sqrt(3.0 / 2.0)), number(lf),
                   number(cf), number(rf), number(rc),
                   busVariables.at(generator.connections.front()));
    } else if (generator.kind ==
               QStringLiteral("synchronous-generator-transient-stability")) {
      const double rated =
          generator.parameters
              .value(QStringLiteral("ratedApparentPowerVA"), 100000.0)
              .toDouble();
      const double voltage =
          generator.parameters
              .value(QStringLiteral("voltageV"),
                     busNominalVoltages.at(generator.connections.front()))
              .toDouble();
      const double inertia =
          generator.parameters.value(QStringLiteral("inertiaSeconds"), 3.5)
              .toDouble();
      const double resistance =
          generator.parameters.value(QStringLiteral("resistancePu"), 0.003)
              .toDouble();
      const double transientReactance =
          generator.parameters
              .value(QStringLiteral("transientReactancePu"), 0.3)
              .toDouble();
      const double damping =
          generator.parameters.value(QStringLiteral("dampingPu"), 1.0)
              .toDouble();
      const QString bus = busVariables.at(generator.connections.front());
      source +=
          QStringLiteral(
              "  const Complex %1SolvedPower = %1PF->getApparentPower();\n"
              "  auto %1EMT = EMT::Ph3::SynchronGeneratorTrStab::make(%2);\n"
              "  %1EMT->setStandardParametersPU(%3, %4, frequency, %5, %6, %7, "
              "%8);\n"
              "  %1EMT->setInitialValues(%1SolvedPower, "
              "%1SolvedPower.real());\n"
              "  %1EMT->connect({%9EMT});\n")
              .arg(variable)
              .arg(cppString(generator.id))
              .arg(number(rated))
              .arg(number(voltage))
              .arg(number(transientReactance))
              .arg(number(inertia))
              .arg(number(resistance))
              .arg(number(damping))
              .arg(bus);
    } else if (generator.kind == QStringLiteral("synchronous-generator-4pcm")) {
      const double rated =
          generator.parameters
              .value(QStringLiteral("ratedApparentPowerVA"), 100000.0)
              .toDouble();
      const double voltage =
          generator.parameters
              .value(QStringLiteral("voltageV"),
                     busNominalVoltages.at(generator.connections.front()))
              .toDouble();
      const double inertia =
          generator.parameters.value(QStringLiteral("inertiaSeconds"), 3.5)
              .toDouble();
      const double xd =
          generator.parameters.value(QStringLiteral("xdPu"), 1.8).toDouble();
      const double xq =
          generator.parameters.value(QStringLiteral("xqPu"), 1.7).toDouble();
      const double x0 =
          generator.parameters.value(QStringLiteral("x0Pu"), 0.1).toDouble();
      const double xdt =
          generator.parameters.value(QStringLiteral("xdTransientPu"), 0.3)
              .toDouble();
      const double xqt =
          generator.parameters.value(QStringLiteral("xqTransientPu"), 0.55)
              .toDouble();
      const double td =
          generator.parameters.value(QStringLiteral("td0TransientSeconds"), 8.0)
              .toDouble();
      const double tq =
          generator.parameters.value(QStringLiteral("tq0TransientSeconds"), 0.4)
              .toDouble();
      const QString bus = busVariables.at(generator.connections.front());
      source +=
          QStringLiteral(
              "  auto %1EMT = EMT::Ph3::SynchronGenerator4OrderPCM::make(%2);\n"
              "  %1EMT->setOperationalParametersPerUnit(%3, %4, frequency, %5, "
              "%6, %7, %8, %9, %10, %11, %12);\n"
              "  %1EMT->setDamping(%13);\n"
              "  %1EMT->connect({%14EMT});\n")
              .arg(variable, cppString(generator.id))
              .arg(number(rated))
              .arg(number(voltage))
              .arg(number(inertia))
              .arg(number(xd))
              .arg(number(xq))
              .arg(number(x0))
              .arg(number(xdt))
              .arg(number(xqt))
              .arg(number(td))
              .arg(number(tq))
              .arg(number(
                  generator.parameters.value(QStringLiteral("dampingPu"), 0.0)
                      .toDouble()))
              .arg(bus);
    } else if (generator.kind ==
                   QStringLiteral("synchronous-generator-dq-trapezoidal") ||
               generator.kind ==
                   QStringLiteral("synchronous-generator-dq-ode")) {
      const double rated =
          generator.parameters
              .value(QStringLiteral("ratedApparentPowerVA"), 100000.0)
              .toDouble();
      const double voltage =
          generator.parameters
              .value(QStringLiteral("voltageV"),
                     busNominalVoltages.at(generator.connections.front()))
              .toDouble();
      const double inertia =
          generator.parameters.value(QStringLiteral("inertiaSeconds"), 3.7)
              .toDouble();
      const int poles =
          generator.parameters.value(QStringLiteral("poleNumber"), 2).toInt();
      const double fieldCurrent =
          generator.parameters
              .value(QStringLiteral("nominalFieldCurrentA"), 1300.0)
              .toDouble();
      const double statorResistance =
          generator.parameters
              .value(QStringLiteral("statorResistancePu"), 0.003)
              .toDouble();
      const double leakageInductance =
          generator.parameters
              .value(QStringLiteral("leakageInductancePu"), 0.15)
              .toDouble();
      const QString bus = busVariables.at(generator.connections.front());
      const QString modelClass =
          generator.kind == QStringLiteral("synchronous-generator-dq-ode")
              ? QStringLiteral("SynchronGeneratorDQODE")
              : QStringLiteral("SynchronGeneratorDQTrapez");
      source +=
          QStringLiteral("  auto %1EMT = EMT::Ph3::%2::make(%3);\n"
                         "  %1EMT->setParametersOperationalPerUnit(%4, %5, "
                         "frequency, %6, %7, %8,\n"
                         "      %9, %10, %11, %12, %13, %14, %15, %16, %17, "
                         "%18, %19, %20);\n"
                         "  %1EMT->connect({%21EMT});\n")
              .arg(variable, modelClass, cppString(generator.id))
              .arg(number(rated))
              .arg(number(voltage))
              .arg(poles)
              .arg(number(fieldCurrent))
              .arg(number(statorResistance))
              .arg(number(
                  generator.parameters.value(QStringLiteral("xdPu"), 1.8099)
                      .toDouble()))
              .arg(number(
                  generator.parameters.value(QStringLiteral("xqPu"), 1.7600)
                      .toDouble()))
              .arg(number(generator.parameters
                              .value(QStringLiteral("xdTransientPu"), 0.2999)
                              .toDouble()))
              .arg(number(generator.parameters
                              .value(QStringLiteral("xqTransientPu"), 0.6500)
                              .toDouble()))
              .arg(number(generator.parameters
                              .value(QStringLiteral("xdSubtransientPu"), 0.2299)
                              .toDouble()))
              .arg(number(generator.parameters
                              .value(QStringLiteral("xqSubtransientPu"), 0.2500)
                              .toDouble()))
              .arg(number(leakageInductance))
              .arg(number(generator.parameters
                              .value(QStringLiteral("td0TransientSeconds"), 8.0)
                              .toDouble()))
              .arg(number(
                  generator.parameters
                      .value(QStringLiteral("tq0TransientSeconds"), 0.9991)
                      .toDouble()))
              .arg(number(
                  generator.parameters
                      .value(QStringLiteral("td0SubtransientSeconds"), 0.0300)
                      .toDouble()))
              .arg(number(
                  generator.parameters
                      .value(QStringLiteral("tq0SubtransientSeconds"), 0.0700)
                      .toDouble()))
              .arg(number(inertia))
              .arg(bus);
    } else if (generator.kind.endsWith(QStringLiteral("vbr"))) {
      const double rated =
          generator.parameters
              .value(QStringLiteral("ratedApparentPowerVA"), 100000.0)
              .toDouble();
      const double voltage =
          generator.parameters
              .value(QStringLiteral("voltageV"),
                     busNominalVoltages.at(generator.connections.front()))
              .toDouble();
      const double inertia =
          generator.parameters.value(QStringLiteral("inertiaSeconds"), 3.5)
              .toDouble();
      const double xd =
          generator.parameters.value(QStringLiteral("xdPu"), 1.8).toDouble();
      const double xq =
          generator.parameters.value(QStringLiteral("xqPu"), 1.7).toDouble();
      const double x0 =
          generator.parameters.value(QStringLiteral("x0Pu"), 0.1).toDouble();
      const double xdt =
          generator.parameters.value(QStringLiteral("xdTransientPu"), 0.3)
              .toDouble();
      const double xqt =
          generator.parameters.value(QStringLiteral("xqTransientPu"), 0.55)
              .toDouble();
      const double td =
          generator.parameters.value(QStringLiteral("td0TransientSeconds"), 8.0)
              .toDouble();
      const double tq =
          generator.parameters.value(QStringLiteral("tq0TransientSeconds"), 0.4)
              .toDouble();
      const double xds =
          generator.parameters.value(QStringLiteral("xdSubtransientPu"), 0.2)
              .toDouble();
      const double xqs =
          generator.parameters.value(QStringLiteral("xqSubtransientPu"), 0.2)
              .toDouble();
      const double tds =
          generator.parameters
              .value(QStringLiteral("td0SubtransientSeconds"), 0.03)
              .toDouble();
      const double tqs =
          generator.parameters
              .value(QStringLiteral("tq0SubtransientSeconds"), 0.05)
              .toDouble();
      const QString bus = busVariables.at(generator.connections.front());
      QString model = QStringLiteral("SynchronGenerator3OrderVBR");
      if (generator.kind == QStringLiteral("synchronous-generator-vbr"))
        model = QStringLiteral("SynchronGeneratorVBR");
      else if (generator.kind == QStringLiteral("synchronous-generator-4vbr"))
        model = QStringLiteral("SynchronGenerator4OrderVBR");
      else if (generator.kind == QStringLiteral("synchronous-generator-5vbr"))
        model = QStringLiteral("SynchronGenerator5OrderVBR");
      else if (generator.kind == QStringLiteral("synchronous-generator-6avbr"))
        model = QStringLiteral("SynchronGenerator6aOrderVBR");
      else if (generator.kind == QStringLiteral("synchronous-generator-6bvbr"))
        model = QStringLiteral("SynchronGenerator6bOrderVBR");
      source += QStringLiteral("  auto %1EMT = EMT::Ph3::%2::make(%3);\n")
                    .arg(variable, model, cppString(generator.id));
      if (generator.kind == QStringLiteral("synchronous-generator-vbr")) {
        const int poles =
            generator.parameters.value(QStringLiteral("poleNumber"), 2).toInt();
        const double fieldCurrent =
            generator.parameters
                .value(QStringLiteral("nominalFieldCurrentA"), 1300.0)
                .toDouble();
        const double statorResistance =
            generator.parameters
                .value(QStringLiteral("statorResistancePu"), 0.003)
                .toDouble();
        const double leakageInductance =
            generator.parameters
                .value(QStringLiteral("leakageInductancePu"), 0.15)
                .toDouble();
        source +=
            QStringLiteral(
                "  %1EMT->setBaseAndOperationalPerUnitParameters(%2, %3, "
                "frequency, %4, %5, %6,\n"
                "      %7, %8, %9, %10, %11, %12, %13, %14, %15, %16, %17, "
                "%18);\n")
                .arg(variable)
                .arg(number(rated))
                .arg(number(voltage))
                .arg(poles)
                .arg(number(fieldCurrent))
                .arg(number(statorResistance))
                .arg(number(
                    generator.parameters.value(QStringLiteral("xdPu"), 1.8099)
                        .toDouble()))
                .arg(number(
                    generator.parameters.value(QStringLiteral("xqPu"), 1.7600)
                        .toDouble()))
                .arg(number(generator.parameters
                                .value(QStringLiteral("xdTransientPu"), 0.2999)
                                .toDouble()))
                .arg(number(generator.parameters
                                .value(QStringLiteral("xqTransientPu"), 0.6500)
                                .toDouble()))
                .arg(number(
                    generator.parameters
                        .value(QStringLiteral("xdSubtransientPu"), 0.2299)
                        .toDouble()))
                .arg(number(
                    generator.parameters
                        .value(QStringLiteral("xqSubtransientPu"), 0.2500)
                        .toDouble()))
                .arg(number(leakageInductance))
                .arg(number(
                    generator.parameters
                        .value(QStringLiteral("td0TransientSeconds"), 8.0669)
                        .toDouble()))
                .arg(number(
                    generator.parameters
                        .value(QStringLiteral("tq0TransientSeconds"), 0.9991)
                        .toDouble()))
                .arg(number(
                    generator.parameters
                        .value(QStringLiteral("td0SubtransientSeconds"), 0.0300)
                        .toDouble()))
                .arg(number(
                    generator.parameters
                        .value(QStringLiteral("tq0SubtransientSeconds"), 0.0700)
                        .toDouble()))
                .arg(number(inertia));
      } else if (generator.kind ==
                 QStringLiteral("synchronous-generator-3vbr")) {
        source += QStringLiteral("  %1EMT->setOperationalParametersPerUnit(%2, "
                                 "%3, frequency, %4, %5, %6, %7, %8, %9);\n")
                      .arg(variable)
                      .arg(number(rated))
                      .arg(number(voltage))
                      .arg(number(inertia))
                      .arg(number(xd))
                      .arg(number(xq))
                      .arg(number(x0))
                      .arg(number(xdt))
                      .arg(number(td));
      } else if (generator.kind ==
                 QStringLiteral("synchronous-generator-4vbr")) {
        source +=
            QStringLiteral("  %1EMT->setOperationalParametersPerUnit(%2, %3, "
                           "frequency, %4, %5, %6, %7, %8, %9, %10, %11);\n")
                .arg(variable)
                .arg(number(rated))
                .arg(number(voltage))
                .arg(number(inertia))
                .arg(number(xd))
                .arg(number(xq))
                .arg(number(x0))
                .arg(number(xdt))
                .arg(number(xqt))
                .arg(number(td))
                .arg(number(tq));
      } else {
        source +=
            QStringLiteral(
                "  %1EMT->setOperationalParametersPerUnit(%2, %3, frequency, "
                "%4, %5, %6, %7, %8, %9, %10, %11, %12, %13, %14, %15, 0.0);\n")
                .arg(variable)
                .arg(number(rated))
                .arg(number(voltage))
                .arg(number(inertia))
                .arg(number(xd))
                .arg(number(xq))
                .arg(number(x0))
                .arg(number(xdt))
                .arg(number(xqt))
                .arg(number(td))
                .arg(number(tq))
                .arg(number(xds))
                .arg(number(xqs))
                .arg(number(tds))
                .arg(number(tqs));
      }
      if (generator.kind != QStringLiteral("synchronous-generator-vbr"))
        source += QStringLiteral("  %1EMT->setDamping(%2);\n")
                      .arg(variable)
                      .arg(number(generator.parameters
                                      .value(QStringLiteral("dampingPu"), 0.0)
                                      .toDouble()));
      source +=
          QStringLiteral("  %1EMT->connect({%2EMT});\n").arg(variable, bus);
    } else {
      source +=
          QStringLiteral(
              "  auto %1EMT = EMT::Ph3::SynchronGeneratorIdeal::make(%2);\n"
              "  %1EMT->connect({%3EMT});\n")
              .arg(variable, cppString(generator.id),
                   busVariables.at(generator.connections.front()));
    }
  }
  return source;
}

} // namespace DpsimEmt3GeneratorSourceGenerator
