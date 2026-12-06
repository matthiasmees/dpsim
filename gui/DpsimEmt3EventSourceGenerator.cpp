// SPDX-License-Identifier: MPL-2.0

#include "DpsimEmt3EventSourceGenerator.h"

#include "DpsimEmt3SourceFormatting.h"
#include "SimulationEventSupport.h"

#include <algorithm>
#include <cmath>

namespace DpsimEmt3EventSourceGenerator {

Result generate(const QVariantList &events, double duration,
                const DpsimEmt3CaseModel::Network &network) {
  Result result;
  const auto &loads = network.loads;
  const auto &lines = network.lines;
  const auto &inverters = network.pqInverters;
  const auto &generators = network.pvGenerators;
  using DpsimEmt3CaseModel::Component;
  using DpsimEmt3SourceFormatting::number;
  using DpsimEmt3SourceFormatting::safeId;
  for (const QVariant &eventValue : events) {
    const QVariantMap event = eventValue.toMap();
    const QString target = event.value(QStringLiteral("target")).toString();
    const QString type = event.value(QStringLiteral("type")).toString();
    const QString parameter =
        event.value(QStringLiteral("parameter")).toString();
    const double time = event.value(QStringLiteral("timeSeconds")).toDouble();
    const bool isLoad =
        std::any_of(loads.begin(), loads.end(), [&](const Component &load) {
          return load.id == target && (load.kind == QStringLiteral("pq-load") ||
                                       load.kind == QStringLiteral("rx-load"));
        });
    const bool isSwitch =
        std::any_of(lines.begin(), lines.end(), [&](const Component &branch) {
          return branch.id == target &&
                 (branch.kind == QStringLiteral("switch") ||
                  branch.kind == QStringLiteral("series-switch"));
        });
    const auto inverterTarget = std::find_if(
        inverters.begin(), inverters.end(), [&](const Component &inverter) {
          return inverter.id == target &&
                 (inverter.kind == QStringLiteral("vsi-average-dq") ||
                  inverter.kind == QStringLiteral("vsi-state-space") ||
                  inverter.kind.startsWith(QStringLiteral("ssn-gfl")));
        });
    const bool isSetpointInverter = inverterTarget != inverters.end();
    const auto gfmTarget = std::find_if(
        generators.begin(), generators.end(), [&](const Component &gen) {
          return gen.id == target && gen.kind == QStringLiteral("ssn-gfm");
        });
    const bool isSetpointGfm = gfmTarget != generators.end();
    const auto generatorTarget = std::find_if(
        generators.begin(), generators.end(), [&](const Component &gen) {
          return gen.id == target &&
                 SimulationEventSupport::
                     supportsGeneratedEmtMechanicalPowerSetpoint(gen.kind);
        });
    const bool isSetpointGenerator = generatorTarget != generators.end();
    if (!std::isfinite(time) || time <= 0.0 || time >= duration) {
      result.errors << QStringLiteral(
                           "Event on %1 must occur after 0 and before the "
                           "simulation ends.")
                           .arg(target);
      continue;
    }
    if ((type == QStringLiteral("load-step") ||
         type == QStringLiteral("setpoint")) &&
        isLoad &&
        (parameter == QStringLiteral("activePowerW") ||
         parameter == QStringLiteral("reactivePowerVar"))) {
      const double setpoint = event.value(QStringLiteral("value")).toDouble();
      if (!std::isfinite(setpoint) ||
          (parameter == QStringLiteral("activePowerW") && setpoint < 0.0)) {
        result.errors
            << QStringLiteral(
                   "Load event on %1 needs a finite setpoint; active power "
                   "cannot be negative.")
                   .arg(target);
        continue;
      }
      const QString attribute = parameter == QStringLiteral("activePowerW")
                                    ? QStringLiteral("mActivePower")
                                    : QStringLiteral("mReactivePower");
      const bool rxLoad =
          std::any_of(loads.begin(), loads.end(), [&](const Component &load) {
            return load.id == target && load.kind == QStringLiteral("rx-load");
          });
      if (rxLoad) {
        // RXLoad stores per-phase active/reactive power in diagonal 3x3
        // matrices, with each phase carrying one third of the total setpoint.
        result.source +=
            QStringLiteral(
                "  sim.addEvent(DPsim::AttributeEvent<Matrix>::make(%1, "
                "%2EMT->%3, Matrix::Identity(3, 3) * (%4 / 3.0)));\n")
                .arg(number(time), safeId(target), attribute, number(setpoint));
      } else {
        result.source +=
            QStringLiteral(
                "  sim.addEvent(DPsim::AttributeEvent<Real>::make(%1, "
                "%2EMT->%3, %4));\n")
                .arg(number(time), safeId(target), attribute, number(setpoint));
      }
    } else if (type == QStringLiteral("setpoint") && isSetpointInverter &&
               (parameter == QStringLiteral("activePowerW") ||
                parameter == QStringLiteral("reactivePowerVar"))) {
      const double setpoint = event.value(QStringLiteral("value")).toDouble();
      if (!std::isfinite(setpoint) ||
          (parameter == QStringLiteral("activePowerW") && setpoint < 0.0)) {
        result.errors
            << QStringLiteral(
                   "Inverter event on %1 needs a finite setpoint; active "
                   "power cannot be negative.")
                   .arg(target);
        continue;
      }
      if (inverterTarget->kind.startsWith(QStringLiteral("ssn-gfl")) ||
          inverterTarget->kind == QStringLiteral("vsi-state-space")) {
        const QString setter =
            parameter == QStringLiteral("activePowerW")
                ? QStringLiteral("setActivePowerReference")
                : QStringLiteral("setReactivePowerReference");
        result.source +=
            QStringLiteral(
                "  sim.addEvent(std::make_shared<CanvasCallbackEvent>(%1, "
                "[%2 = %3EMT, setpoint = %4]() { %2->%5(setpoint); }));\n")
                .arg(number(time), safeId(target), safeId(target),
                     number(setpoint), setter);
      } else {
        const QString attribute = parameter == QStringLiteral("activePowerW")
                                      ? QStringLiteral("mPref")
                                      : QStringLiteral("mQref");
        result.source +=
            QStringLiteral(
                "  sim.addEvent(DPsim::AttributeEvent<Real>::make(%1, "
                "%2EMT->%3, %4));\n")
                .arg(number(time), safeId(target), attribute, number(setpoint));
      }
    } else if (type == QStringLiteral("setpoint") && isSetpointGfm &&
               (parameter == QStringLiteral("activePowerW") ||
                parameter == QStringLiteral("reactivePowerVar"))) {
      const double setpoint = event.value(QStringLiteral("value")).toDouble();
      const double ratedPower =
          gfmTarget->parameters
              .value(QStringLiteral("ratedApparentPowerVA"), 100000.0)
              .toDouble();
      if (!std::isfinite(setpoint) ||
          (parameter == QStringLiteral("activePowerW") &&
           (setpoint < 0.0 || !std::isfinite(ratedPower) || ratedPower <= 0.0 ||
            setpoint > ratedPower))) {
        result.errors
            << QStringLiteral(
                   "SSN GFM event on %1 needs finite active/reactive power; "
                   "active power must be between zero and its rated power.")
                   .arg(target);
        continue;
      }
      const QString setter = parameter == QStringLiteral("activePowerW")
                                 ? QStringLiteral("setActivePowerReference")
                                 : QStringLiteral("setReactivePowerReference");
      result.source +=
          QStringLiteral(
              "  sim.addEvent(std::make_shared<CanvasCallbackEvent>(%1, "
              "[%2 = %3EMT, setpoint = %4]() { %2->%5(setpoint); }));\n")
              .arg(number(time), safeId(target), safeId(target),
                   number(setpoint), setter);
    } else if (type == QStringLiteral("setpoint") && isSetpointGenerator &&
               parameter == QStringLiteral("activePowerW")) {
      const double setpoint = event.value(QStringLiteral("value")).toDouble();
      const double ratedPower =
          generatorTarget->parameters
              .value(QStringLiteral("ratedApparentPowerVA"), 100000.0)
              .toDouble();
      if (!std::isfinite(setpoint) || setpoint < 0.0 ||
          !std::isfinite(ratedPower) || ratedPower <= 0.0 ||
          setpoint > ratedPower) {
        result.errors
            << QStringLiteral(
                   "Synchronous-generator event on %1 needs active power "
                   "between 0 and its positive rated apparent power (%2 W).")
                   .arg(target)
                   .arg(ratedPower);
        continue;
      }
      const QString attribute =
          SimulationEventSupport::generatedEmtMechanicalPowerAttribute(
              generatorTarget->kind);
      const double backendSetpoint =
          generatorTarget->kind ==
                  QStringLiteral("synchronous-generator-transient-stability")
              ? setpoint
              : setpoint / ratedPower;
      result.source +=
          QStringLiteral("  sim.addEvent(DPsim::AttributeEvent<Real>::make(%1, "
                         "%2EMT->%3, %4));\n")
              .arg(number(time), safeId(target), attribute,
                   number(backendSetpoint));
    } else if (type == QStringLiteral("switch") && isSwitch &&
               parameter == QStringLiteral("closed")) {
      const bool seriesSwitch =
          std::any_of(lines.begin(), lines.end(), [&](const Component &branch) {
            return branch.id == target &&
                   branch.kind == QStringLiteral("series-switch");
          });
      result.source +=
          QStringLiteral("  sim.addEvent(DPsim::%1::make(%2, %3EMT, %4));\n")
              .arg(seriesSwitch ? QStringLiteral("SwitchEvent")
                                : QStringLiteral("SwitchEvent3Ph"),
                   number(time), safeId(target),
                   event.value(QStringLiteral("value")).toBool()
                       ? QStringLiteral("true")
                       : QStringLiteral("false"));
    } else {
      result.errors << QStringLiteral(
                           "Event target %1 does not match a supported EMT "
                           "load, inverter, dynamic synchronous generator, "
                           "or three-phase switch.")
                           .arg(target);
    }
  }
  return result;
}

} // namespace DpsimEmt3EventSourceGenerator
