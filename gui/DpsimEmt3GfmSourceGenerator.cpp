// SPDX-License-Identifier: MPL-2.0

#include "DpsimEmt3GfmSourceGenerator.h"

#include "DpsimEmt3SourceFormatting.h"
#include "GfmParameterScaling.h"

#include <cmath>

namespace {
using DpsimEmt3SourceFormatting::cppString;
using DpsimEmt3SourceFormatting::number;
using DpsimEmt3SourceFormatting::safeId;

} // namespace

QString generateGfmEmtSource(const QString &generatorId,
                             const QString &busVariable,
                             double busNominalVoltageV, double frequencyHz,
                             const QVariantMap &parameters) {
  const QString variable = safeId(generatorId);
  const double activePowerW = parameters
                                  .value(QStringLiteral("activePowerW"),
                                         GfmParameterDefaults::activePowerW)
                                  .toDouble();
  const double voltageV =
      parameters.value(QStringLiteral("voltageV"), busNominalVoltageV)
          .toDouble();
  const double ratedApparentPowerVA =
      parameters
          .value(QStringLiteral("ratedApparentPowerVA"),
                 GfmParameterDefaults::ratedApparentPowerVA)
          .toDouble();
  const double nominalPeakPhaseVoltage = std::sqrt(2.0 / 3.0) * voltageV;
  const double omega = 2.0 * 3.14159265358979323846 * frequencyHz;
  const GfmPhysicalParameters physical = scaleGfmParameters(
      parameters, voltageV, ratedApparentPowerVA, frequencyHz);
  const GfmControllerParameters controller =
      scaleGfmControllerParameters(parameters, physical);
  const double voltageDroopGain =
      parameters
          .value(QStringLiteral("voltageDroopGain"),
                 GfmParameterDefaults::voltageDroopGain)
          .toDouble();
  const double reactiveIntegralGain =
      parameters
          .value(QStringLiteral("reactiveIntegralGain"),
                 GfmParameterDefaults::reactiveIntegralGain)
          .toDouble();
  return QStringLiteral(
             "  const Real %1ReactivePowerFromPF = "
             "%1PF->getApparentPower().imag();\n"
             "  auto %1EMT = EMT::Ph3::SSN_GFM::make(%2);\n"
             "  const Real %1Lf = %13;\n"
             "  const Real %1Cf = %14;\n"
             "  const Real %1Rf = %15;\n"
             "  const Real %1Rc = %16;\n"
             "  const Real %1Omega = %12;\n"
             "  const Real %1KpVoltage = %17;\n"
             "  const Real %1KiVoltage = %18;\n"
             "  const Real %1KpCurrent = %19;\n"
             "  const Real %1KiCurrent = %20;\n"
             "  %1EMT->setNumericalLinearizationParameters(1e-6, 1e-8);\n"
             "  %1EMT->setParameters(%1Lf, %1Cf, %1Rf, %1Rc, %3, %1Omega, "
             "%4,\n"
             "      %1ReactivePowerFromPF, %6, %7, %8, %9,\n"
             "      %1KpVoltage, %1KiVoltage, %1KpCurrent, %1KiCurrent,\n"
             "      %21, %22, %23);\n"
             "  %1EMT->setGridCurrentFeedforward(%24);\n"
             "  %1EMT->setVirtualImpedance(%25, %26);\n"
             "  %1EMT->setReactivePowerDroop(%10, %11);\n"
             "  %1EMT->connect({EMT::SimNode::GND, %5EMT});\n")
      .arg(variable)
      .arg(cppString(generatorId + QStringLiteral("_EMT")))
      .arg(number(nominalPeakPhaseVoltage))
      .arg(number(activePowerW))
      .arg(busVariable)
      .arg(number(physical.virtualInertiaKgM2))
      .arg(number(physical.dampingCoefficient))
      .arg(number(voltageDroopGain))
      .arg(number(reactiveIntegralGain))
      .arg(number(physical.reactivePowerDroopVoltsPerVar))
      .arg(number(controller.reactiveDroopCutoffRadPerSecond))
      .arg(number(omega))
      .arg(number(physical.filterInductanceH))
      .arg(number(physical.filterCapacitanceF))
      .arg(number(physical.filterResistanceOhm))
      .arg(number(physical.converterResistanceOhm))
      .arg(number(controller.kpVoltage))
      .arg(number(controller.kiVoltage))
      .arg(number(controller.kpCurrent))
      .arg(number(controller.kiCurrent))
      .arg(number(controller.activeDampingGain))
      .arg(number(controller.powerFilterCutoffRadPerSecond))
      .arg(number(controller.delayBandwidthRadPerSecond))
      .arg(number(controller.gridCurrentFeedforward))
      .arg(number(controller.virtualResistanceOhm))
      .arg(number(controller.virtualReactanceOhm));
}
