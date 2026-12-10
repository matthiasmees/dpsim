// SPDX-License-Identifier: MPL-2.0

#include "DpsimNetworkRunner.h"
#include "DpsimNetworkCaseSpec.h"
#include "DpsimNetworkDcDpRunner.h"
#include "DpsimNetworkDcEmtRunner.h"
#include "DpsimNetworkDcPowerFlow.h"
#include "DpsimNetworkDpRunner.h"
#include "DpsimNetworkEmtRunner.h"
#include "DpsimNetworkPowerFlow.h"
#include "DpsimNetworkResultReader.h"
#include "DpsimNetworkRunPolicy.h"
#include "DpsimNetworkSpRunner.h"
#include "GuiPaths.h"

#include <DPsim.h>
#include <dpsim/PFSolver.h>

#include <QDir>
#include <QUuid>

#include <algorithm>
#include <cmath>
#include <functional>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using namespace DPsim;
using namespace CPS;
using namespace GuiNetworkCase;
using GuiNetworkResults::NetworkCsvResults;

QString safeName(const QString &value) {
  QString result;
  for (const QChar ch : value)
    result += ch.isLetterOrNumber() ? ch : QLatin1Char('_');
  return result;
}

QVariantMap runDynamic(const QString &mode, const CaseSpec &spec,
                       const QString &logDir, const QString &name,
                       const std::shared_ptr<std::atomic_bool> &stopRequested,
                       const std::function<void(double)> &progress) {
  if (mode == QStringLiteral("DP") || mode == QStringLiteral("EMT"))
    GuiNetworkRunPolicy::validateDynamicModelSupport(spec, mode);
  GuiNetworkPowerFlow::Model powerFlowModel = GuiNetworkPowerFlow::build(spec);
  const auto &pfNodes = powerFlowModel.nodes;
  SystemTopology &pfSystem = powerFlowModel.system;
  Logger::setLogDirPath(GuiPaths::nativePath(logDir));
  Simulation pf(name.toStdString() + "_PF", Logger::Level::off);
  pf.setSystem(pfSystem);
  pf.setTimeStep(0.01);
  pf.setFinalTime(0.01);
  pf.setDomain(Domain::SP);
  pf.setSolverType(Solver::Type::NRP);
  // Dynamic DP/EMT runs initialize from a PF solve too. Keep this path on the
  // sparse solver for the same large imported grids as standalone PF runs.
  pf.setPFSolverUseSparse(true);
  pf.setZeroSkipping(true);
  pf.run();
  QVariantList pfLabels, pfVoltage, pfActive, pfReactive;
  bool pfConverged = true;
  bool hasPfSolver = false;
  double pfMismatchPu = 0.0;
  double pfMismatchTolerancePu = 0.0;
  for (const auto &solver : pf.solvers()) {
    const auto pfSolver = std::dynamic_pointer_cast<PFSolver>(solver);
    if (!pfSolver)
      continue;
    hasPfSolver = true;
    pfConverged = pfConverged && pfSolver->converged();
    pfMismatchPu = std::max(pfMismatchPu, pfSolver->maximumPowerMismatchPu());
    pfMismatchTolerancePu =
        std::max(pfMismatchTolerancePu, pfSolver->powerMismatchTolerancePu());
  }
  for (std::size_t i = 0; i < pfNodes.size(); ++i) {
    const Complex voltage = pfNodes[i]->singleVoltage();
    const Complex power = (**pfNodes[i]->mApparentPower)(0, 0);
    pfLabels.push_back(spec.buses[i].name);
    pfVoltage.push_back(std::abs(voltage) / spec.buses[i].nominalVoltage);
    pfActive.push_back(power.real() / 1e6);
    pfReactive.push_back(power.imag() / 1e6);
  }
  const QVariantMap powerFlowInitialization{
      {"mode", "PF"},
      {"caseName", "Editable DPsim network"},
      {"xAxisLabel", "Bus number"},
      {"labels", pfLabels},
      {"voltagePu", pfVoltage},
      {"activePowerMw", pfActive},
      {"reactivePowerMvar", pfReactive},
      {"powerFlowMismatchPu", pfMismatchPu},
      {"powerFlowMismatchTolerancePu", pfMismatchTolerancePu},
      {"converged", hasPfSolver && pfConverged}};
  const Real duration = spec.duration;
  const Real step = spec.timeStep > 0.0
                        ? spec.timeStep
                        : (mode == QStringLiteral("DP") ? 0.001 : 0.0001);
  const Real requestedSteps = std::ceil(duration / step);
  constexpr Real maximumSteps = 10'000'000.0;
  if (!std::isfinite(requestedSteps) || requestedSteps < 1.0 ||
      requestedSteps > maximumSteps)
    throw std::invalid_argument(
        "Simulation requests too many steps. Increase the timestep or reduce "
        "the duration (maximum 10 million steps).");
  const int stepCount = static_cast<int>(requestedSteps);
  QString resultPath;
  int initializedCurrentSources = 0;
  // DP simulations in the GUI are always three-phase. Never choose the legacy
  // Ph1 assembly based on whether the canvas happens to contain an SSN part.
  if (mode == QStringLiteral("DP"))
    resultPath =
        GuiNetworkDpRunner::run(spec, logDir, name, stopRequested, progress,
                                step, duration, stepCount, powerFlowModel);
  else if (mode == QStringLiteral("EMT"))
    resultPath =
        GuiNetworkEmtRunner::run(spec, logDir, name, stopRequested, progress,
                                 step, duration, stepCount, powerFlowModel);

  const NetworkCsvResults samples =
      GuiNetworkResults::read(resultPath, spec, mode, step);
  const auto plotBus =
      spec.buses[GuiNetworkCase::busIndex(spec, spec.plotBus)].name;
  return {{"mode", mode},
          {"caseName", "Editable DPsim network"},
          {"powerFlowInitialization", powerFlowInitialization},
          {"time", samples.time},
          {"plotSeries", samples.plotSeries},
          {"voltage", samples.voltage},
          {"current", samples.current},
          {"activePower", samples.activePower},
          {"reactivePower", samples.reactivePower},
          {"rawDataSources",
           QVariantList{QVariantMap{{"path", resultPath},
                                    {"sampleCount", samples.sampleCount}}}},
          {"rawSampleCount", samples.sampleCount},
          {"initializedCurrentSources", initializedCurrentSources},
          {"frequency", samples.frequency},
          {"sampleCount", samples.sampleCount},
          {"plotBusName", plotBus},
          {"plotLineName", spec.plotLine},
          {"cancelled", stopRequested && stopRequested->load()}};
}

void initializeAcConverterSetpointsFromDcPowerFlow(CaseSpec &spec) {
  if (spec.hvdcConverters.empty())
    return;
  const GuiNetworkDcPowerFlow::Result dcPowerFlow =
      GuiNetworkDcPowerFlow::solve(spec);
  if (!dcPowerFlow.converged)
    throw std::runtime_error("HVDC power-flow initialization failed: " +
                             dcPowerFlow.error.toStdString());

  for (std::size_t converterIndex = 0;
       converterIndex < spec.hvdcConverters.size(); ++converterIndex) {
    const HvdcConverterSpec &converter = spec.hvdcConverters[converterIndex];
    auto generator =
        std::find_if(spec.generators.begin(), spec.generators.end(),
                     [&converter](const GeneratorSpec &candidate) {
                       return candidate.id == converter.id;
                     });
    const bool acBusImported = std::any_of(
        spec.buses.cbegin(), spec.buses.cend(),
        [&converter](const BusSpec &bus) { return bus.id == converter.acBus; });
    if (generator == spec.generators.end() && !acBusImported)
      continue; // this converter's AC island was excluded as de-energized
    if (generator == spec.generators.end() && converter.acBus == spec.sourceBus)
      continue; // the AC slack on this bus supplies the solved P imbalance
    if (generator == spec.generators.end())
      throw std::runtime_error(
          "HVDC converter '" + converter.name.toStdString() + "' (id '" +
          converter.id.toStdString() + "', AC bus '" +
          converter.acBus.toStdString() +
          "') has no registered AC-side "
          "converter model for PF initialization; selected slack is '" +
          spec.sourceId.toStdString() + "' on bus '" +
          spec.sourceBus.toStdString() + "'.");

    // CIM converter active power is positive into the converter at its AC
    // terminal. The solved DC value is positive into the DC network, so the
    // AC and DC side references have opposite signs. This also supplies the
    // previously unknown AC dispatch of a DC-voltage-controlling converter.
    generator->activePower = -dcPowerFlow.converterPowersW[converterIndex];
    generator->modelParameters.insert(QStringLiteral("activePowerW"),
                                      generator->activePower);
    generator->ratedPower =
        std::max(generator->ratedPower,
                 std::hypot(generator->activePower, generator->reactivePower));
  }
}
} // namespace

QVariantMap
DpsimNetworkRunner::run(const QString &mode, const QVariantMap &configuration,
                        const std::shared_ptr<std::atomic_bool> &stopRequested,
                        const std::function<void(double)> &progress) const {
  GuiNetworkCase::CaseSpec spec = GuiNetworkCase::parse(configuration);
  if (mode == QStringLiteral("PF") || mode == QStringLiteral("SP") ||
      mode == QStringLiteral("DP") || mode == QStringLiteral("EMT"))
    initializeAcConverterSetpointsFromDcPowerFlow(spec);
  GuiNetworkRunPolicy::validateRunEvents(spec, mode);
  const QString logDir = GuiPaths::resultsDirectory();
  if (!QDir().mkpath(logDir))
    throw std::runtime_error("Could not create the DPsim results folder.");
  // DPsim creates component loggers while the model is being assembled, so
  // choose a writable destination before constructing any components.
  Logger::setLogDirPath(GuiPaths::nativePath(logDir));
  const QString name =
      QStringLiteral("DPsimGUI_Editable_%1_%2")
          .arg(safeName(mode),
               QUuid::createUuid().toString(QUuid::WithoutBraces));
  if (mode == QStringLiteral("PF"))
    return GuiNetworkPowerFlow::run(spec, logDir, name);
  if (mode == QStringLiteral("SP"))
    return GuiNetworkSp::run(spec, logDir, name);
  if (mode == QStringLiteral("EMT-DC"))
    return GuiNetworkDcEmtRunner::run(spec, logDir, name, stopRequested,
                                      progress);
  if (mode == QStringLiteral("DP-DC"))
    return GuiNetworkDcDpRunner::run(spec, logDir, name, stopRequested,
                                     progress);
  if (mode == QStringLiteral("DP") || mode == QStringLiteral("EMT"))
    return runDynamic(mode, spec, logDir, name, stopRequested, progress);
  throw std::invalid_argument("Unknown simulation mode.");
}
