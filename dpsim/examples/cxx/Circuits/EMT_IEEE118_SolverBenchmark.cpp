// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0

#include <DPsim.h>
#ifdef WITH_OPENMP
#include <dpsim/OpenMPLevelScheduler.h>
#endif
#include <dpsim-models/EMT/EMT_Ph3_AvVoltSourceInverterStateSpace.h>
#include <dpsim-models/EMT/EMT_Ph3_SSN_GFM.h>
#include <dpsim-models/EMT/EMT_Ph3_SSN_SynchronGenerator4Order.h>
#include <dpsim/SequentialScheduler.h>

#include "IEEE118Data.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>

using namespace DPsim;
using namespace CPS;

namespace {
DirectLinearSolverImpl solverFromName(const std::string &name) {
  if (name == "KLU")
    return DirectLinearSolverImpl::KLU;
  if (name == "SparseLU")
    return DirectLinearSolverImpl::SparseLU;
  if (name == "DenseLU")
    return DirectLinearSolverImpl::DenseLU;
  if (name == "SuperLU")
    return DirectLinearSolverImpl::SuperLU;
  if (name == "PARDISO")
    return DirectLinearSolverImpl::PARDISO;
  throw std::invalid_argument(
      "solver must be KLU, SparseLU, DenseLU, SuperLU, or PARDISO");
}
} // namespace

int main(int argc, char **argv) {
  // Usage: EMT_IEEE118_SolverBenchmark [KLU|SparseLU|DenseLU|SuperLU|PARDISO]
  //        [duration seconds] [time step seconds]
  //        [--profile|--deep-profile] [--ssn-count=N|--gfl-count=N|--sync-count=N]
  //        [--klu-refactor=path|restart|full] [--klu-order=amd|amd-nv|amd-ra]
  //        [--klu-btf=on|off] [--klu-scaling=max|sum|none] [--threads=N]
  //        [final voltage output path]
  const std::string solverName = argc > 1 ? argv[1] : "KLU";
  const Real finalTime = argc > 2 ? std::stod(argv[2]) : 0.01;
  const Real timeStep = argc > 3 ? std::stod(argv[3]) : 10e-6;
  std::string profileMode;
  std::string voltageOutputPath;
  std::string kluRefactorMode;
  std::string kluOrdering;
  std::string kluBtf;
  std::string kluScaling;
  std::size_t gfmCount = 0;
  std::size_t gflCount = 0;
  std::size_t syncCount = 0;
  Int schedulerThreads = 0;
  for (int arg = 4; arg < argc; ++arg) {
    const std::string option = argv[arg];
    if (option == "--profile" || option == "--deep-profile") {
      profileMode = option;
    } else if (option.rfind("--ssn-count=", 0) == 0) {
      gfmCount = std::stoul(option.substr(12));
    } else if (option.rfind("--gfm-count=", 0) == 0) {
      gfmCount = std::stoul(option.substr(12));
    } else if (option.rfind("--gfl-count=", 0) == 0) {
      gflCount = std::stoul(option.substr(12));
    } else if (option.rfind("--sync-count=", 0) == 0) {
      syncCount = std::stoul(option.substr(13));
    } else if (option.rfind("--klu-refactor=", 0) == 0) {
      kluRefactorMode = option.substr(15);
    } else if (option.rfind("--klu-order=", 0) == 0) {
      kluOrdering = option.substr(12);
    } else if (option.rfind("--klu-btf=", 0) == 0) {
      kluBtf = option.substr(10);
    } else if (option.rfind("--klu-scaling=", 0) == 0) {
      kluScaling = option.substr(14);
    } else if (option.rfind("--threads=", 0) == 0) {
      schedulerThreads = std::stoi(option.substr(10));
      if (schedulerThreads < 1)
        throw std::invalid_argument("--threads must be at least 1");
    } else if (voltageOutputPath.empty()) {
      voltageOutputPath = option;
    } else {
      throw std::invalid_argument("unrecognized optional argument: " + option);
    }
  }
  const bool enableTaskProfile = profileMode == "--profile";
  const bool enableDeepProfile = profileMode == "--deep-profile";
  if (!profileMode.empty() && !enableTaskProfile && !enableDeepProfile)
    throw std::invalid_argument(
        "profile mode must be --profile or --deep-profile");
  if (finalTime <= 0 || timeStep <= 0)
    throw std::invalid_argument("duration and time step must be positive");

  constexpr Real frequency = 60.0;
  constexpr Real baseMVA = 100.0;
  // This is a solver benchmark equivalent, not a full validated IEEE-118 EMT
  // model: buses share one voltage base; transformer ratios, reactive demand,
  // and line charging are intentionally omitted.
  // Keep the passive control at its existing 138 kV scale. For SSN cases, use
  // the 18 kV base of the IEEE9 GFM set; the network per-unit values are
  // unchanged, and the other SSN models are rebased to this voltage base.
  const std::size_t totalSsnCount = gfmCount + gflCount + syncCount;
  const Real benchmarkBaseKV = totalSsnCount > 0 ? 18.0 : 138.0;
  constexpr Real omega = 2.0 * PI * frequency;
  const Real baseImpedance = benchmarkBaseKV * benchmarkBaseKV / baseMVA;
  const Real phaseVoltagePeak = benchmarkBaseKV * 1000.0 * std::sqrt(2.0 / 3.0);
  const Real phaseVoltageRms = benchmarkBaseKV * 1000.0 / std::sqrt(3.0);
  const Complex phaseB = std::polar(phaseVoltageRms, -2.0 * PI / 3.0);
  const Complex phaseC = std::polar(phaseVoltageRms, 2.0 * PI / 3.0);
  MatrixComp initialVoltage(3, 1);
  initialVoltage << Complex(phaseVoltageRms, 0.0), phaseB, phaseC;

  CPS::SimNode<Real>::List nodes;
  nodes.reserve(IEEE118::buses.size());
  for (std::size_t bus = 0; bus < IEEE118::buses.size(); ++bus) {
    nodes.push_back(
        SimNode<Real>::make("bus" + std::to_string(bus + 1), PhaseType::ABC));
    nodes.back()->setInitialVoltage(initialVoltage);
  }

  SystemComponentList components;
  components.reserve(IEEE118::branches.size() + IEEE118::buses.size() + 1 +
                     totalSsnCount);

  auto source = EMT::Ph3::VoltageSource::make("slack_source");
  source->setParameters(
      Math::singlePhaseVariableToThreePhase(Complex(phaseVoltagePeak, 0.0)),
      frequency);
  source->connect({SimNode<Real>::GND, nodes.front()});
  components.push_back(source);

  for (std::size_t index = 0; index < IEEE118::branches.size(); ++index) {
    const auto &branch = IEEE118::branches[index];
    auto line = EMT::Ph3::PiLine::make("line" + std::to_string(index), false);
    // The direct PiLine model stamps 1/R. MATPOWER's ideal transformer
    // equivalents have R=0, so retain their X with a small benchmark-only
    // series resistance floor instead of introducing infinite coefficients.
    const Real resistance = std::max(branch.resistancePU, 1e-4) * baseImpedance;
    const Real inductance = branch.reactancePU * baseImpedance / omega;
    line->setParameters(resistance * Matrix::Identity(3, 3),
                        inductance * Matrix::Identity(3, 3));
    line->connect({nodes.at(static_cast<std::size_t>(branch.from)),
                   nodes.at(static_cast<std::size_t>(branch.to))});
    components.push_back(line);
  }

  for (std::size_t bus = 0; bus < IEEE118::buses.size(); ++bus) {
    const Real loadMW = IEEE118::buses[bus].activeLoadMW;
    if (loadMW <= 0)
      continue;
    // Constant-impedance approximation at this run's voltage and power base.
    const Real conductance = loadMW / (baseMVA * baseImpedance);
    auto load = EMT::Ph3::Shunt::make("load" + std::to_string(bus + 1), false);
    load->setParameters(conductance * Matrix::Identity(3, 3),
                        Matrix::Zero(3, 3));
    load->connect({nodes[bus]});
    components.push_back(load);
  }

  // Add three-phase SSN devices at the largest load buses. Keep the
  // constant-impedance loads; each device uses a modest operating point to
  // create a repeatable component workload.
  std::vector<std::size_t> converterBuses;
  for (std::size_t bus = 1; bus < IEEE118::buses.size(); ++bus) {
    if (IEEE118::buses[bus].activeLoadMW > 0)
      converterBuses.push_back(bus);
  }
  std::stable_sort(converterBuses.begin(), converterBuses.end(),
                   [](std::size_t lhs, std::size_t rhs) {
                     return IEEE118::buses[lhs].activeLoadMW >
                            IEEE118::buses[rhs].activeLoadMW;
                   });
  if (std::max({gfmCount, gflCount, syncCount}) > converterBuses.size())
    throw std::invalid_argument("SSN count exceeds available load buses");

  constexpr Real referenceBaseVoltage = 18e3;
  const Real impedanceRebase =
      baseImpedance / (referenceBaseVoltage * referenceBaseVoltage / baseMVA);
  constexpr Real referenceLf = 6.694215e-4;
  constexpr Real referenceCf = 6.224280e-5;
  constexpr Real referenceRf = 1.338843e-2;
  constexpr Real currentBandwidth = 1683.03;
  constexpr Real voltageNaturalFrequency = 65.865;
  constexpr Real voltageDamping = 1.0 / std::sqrt(2.0);
  const Real converterLf = referenceLf * impedanceRebase;
  const Real converterCf = referenceCf / impedanceRebase;
  const Real converterRf = referenceRf * impedanceRebase;
  const Real kpCurrent = converterLf * currentBandwidth;
  const Real kiCurrent = converterRf * currentBandwidth;
  const Real kpVoltage =
      2.0 * voltageDamping * voltageNaturalFrequency * converterCf;
  const Real kiVoltage =
      voltageNaturalFrequency * voltageNaturalFrequency * converterCf;
  for (std::size_t index = 0; index < gfmCount; ++index) {
    const std::size_t bus = converterBuses[index];
    auto inverter = EMT::Ph3::SSN_GFM::make(
        "ssn_gfm_bus" + std::to_string(bus + 1), Logger::Level::off);
    inverter->setNumericalLinearizationParameters(1e-6, 1e-8);
    inverter->setParameters(
        converterLf, converterCf, converterRf, converterRf, phaseVoltagePeak,
        omega, 1.0e6, 0.0, 1157.407407, 3.0e6, 1.0 / 15.0, 1.700559e-3,
        kpVoltage, kiVoltage, kpCurrent, kiCurrent, 0.0, 100.0, 20e3 / 1.5);
    inverter->setGridCurrentFeedforward(0.0);
    inverter->setReactivePowerDroop(1.0e-5, 100.0);
    inverter->connect({SimNode<Real>::GND, nodes[bus]});
    components.push_back(inverter);
  }

  // GFL design values from the IEEE9 averaged VSI example are originally on
  // a 13.8 kV / 100 MVA base. Rebase electrical values and controller gains
  // while preserving the per-unit controller behavior.
  constexpr Real gflReferenceVoltage = 13.8e3;
  const Real gflVoltageRatio = benchmarkBaseKV * 1000.0 / gflReferenceVoltage;
  const Real gflImpedanceRatio = gflVoltageRatio * gflVoltageRatio;
  constexpr Real gflLf = 1.98375e-4;
  constexpr Real gflCf = 7.00133e-5;
  constexpr Real gflRf = 2.38050e-2;
  constexpr Real gflKpPll = 7.246377e-3;
  constexpr Real gflKiPll = 5.797101e-3;
  constexpr Real gflKpPower = 1.449275e-3;
  constexpr Real gflKiPower = 5.797101e-3;
  constexpr Real gflKpCurrent = 2.975625e-2;
  constexpr Real gflKiCurrent = 1.190250e-1;
  for (std::size_t index = 0; index < gflCount; ++index) {
    const std::size_t bus = converterBuses[index];
    auto inverter = EMT::Ph3::AvVoltSourceInverterStateSpace::make(
        "ssn_gfl_bus" + std::to_string(bus + 1), Logger::Level::off);
    inverter->setParameters(
        gflLf * gflImpedanceRatio, gflCf / gflImpedanceRatio,
        gflRf * gflImpedanceRatio, gflRf * gflImpedanceRatio, omega,
        gflKpPll / gflVoltageRatio, gflKiPll / gflVoltageRatio, omega, 1.0e6,
        0.0, gflKpPower / gflVoltageRatio, gflKiPower / gflVoltageRatio,
        gflKpCurrent * gflImpedanceRatio, gflKiCurrent * gflImpedanceRatio);
    inverter->connect({SimNode<Real>::GND, nodes[bus]});
    components.push_back(inverter);
  }

  // Fourth-order nonlinear synchronous-generator SSN with IEEE9 generator-2
  // per-unit machine constants and a 1 MW active-power initialization.
  for (std::size_t index = 0; index < syncCount; ++index) {
    const std::size_t bus = converterBuses[index];
    auto machine = EMT::Ph3::SSN::SynchronGenerator4Order::make(
        "ssn_sync_bus" + std::to_string(bus + 1), Logger::Level::off);
    machine->setParametersOperationalPerUnit(
        baseMVA * 1.0e6, benchmarkBaseKV * 1000.0, frequency, 6.40, 0.000125,
        0.1198, 0.1969, 0.8958, 0.8645, 6.0, 0.535, 0.0);
    machine->setPowerflowInitialValues(1.0e6 / (baseMVA * 1.0e6), 0.0, 1.0,
                                       0.0);
    machine->connect({SimNode<Real>::GND, nodes[bus]});
    components.push_back(machine);
  }

  SystemNodeList topologyNodes(nodes.begin(), nodes.end());
  SystemTopology system(frequency, topologyNodes, components);
  const String simulationName = "EMT_IEEE118_SolverBenchmark_" + solverName;
  if (!profileMode.empty())
    Logger::setLogDir("logs");
  Simulation simulation(simulationName, Logger::Level::off);
  simulation.setDomain(Domain::EMT);
  simulation.setSystem(system);
  simulation.setTimeStep(timeStep);
  simulation.setFinalTime(finalTime);
  simulation.setDirectLinearSolverImplementation(solverFromName(solverName));
  if (!kluRefactorMode.empty() || !kluOrdering.empty() || !kluBtf.empty() ||
      !kluScaling.empty()) {
    if (solverName != "KLU")
      throw std::invalid_argument(
          "--klu-* options can only be used with the KLU solver");
    DirectLinearSolverConfiguration configuration;
    if (kluRefactorMode.empty() || kluRefactorMode == "path") {
      configuration.setPartialRefactorizationMethod(
          PARTIAL_REFACTORIZATION_METHOD::FACTORIZATION_PATH);
    } else if (kluRefactorMode == "restart") {
      configuration.setPartialRefactorizationMethod(
          PARTIAL_REFACTORIZATION_METHOD::REFACTORIZATION_RESTART);
    } else if (kluRefactorMode == "full") {
      configuration.setPartialRefactorizationMethod(
          PARTIAL_REFACTORIZATION_METHOD::NO_PARTIAL_REFACTORIZATION);
    } else {
      throw std::invalid_argument(
          "--klu-refactor must be path, restart, or full");
    }
    if (kluOrdering == "amd")
      configuration.setFillInReductionMethod(FILL_IN_REDUCTION_METHOD::AMD);
    else if (kluOrdering == "amd-nv")
      configuration.setFillInReductionMethod(FILL_IN_REDUCTION_METHOD::AMD_NV);
    else if (kluOrdering == "amd-ra")
      configuration.setFillInReductionMethod(FILL_IN_REDUCTION_METHOD::AMD_RA);
    else if (!kluOrdering.empty())
      throw std::invalid_argument("--klu-order must be amd, amd-nv, or amd-ra");

    if (kluBtf == "on")
      configuration.setBTF(USE_BTF::DO_BTF);
    else if (kluBtf == "off")
      configuration.setBTF(USE_BTF::NO_BTF);
    else if (!kluBtf.empty())
      throw std::invalid_argument("--klu-btf must be on or off");

    if (kluScaling == "max")
      configuration.setScalingMethod(SCALING_METHOD::MAX_SCALING);
    else if (kluScaling == "sum")
      configuration.setScalingMethod(SCALING_METHOD::SUM_SCALING);
    else if (kluScaling == "none")
      configuration.setScalingMethod(SCALING_METHOD::NO_SCALING);
    else if (!kluScaling.empty())
      throw std::invalid_argument("--klu-scaling must be max, sum, or none");

    simulation.setDirectLinearSolverConfiguration(configuration);
  }
  simulation.setLogStepTimes(enableDeepProfile);
  if (schedulerThreads > 0) {
#ifdef WITH_OPENMP
    const String taskTimingFile =
        (enableTaskProfile || enableDeepProfile)
            ? "logs/" + simulationName + "_TaskTimes.csv"
            : String();
    simulation.setScheduler(std::make_shared<OpenMPLevelScheduler>(
        schedulerThreads, taskTimingFile));
#else
    throw std::runtime_error("--threads requires a build with OpenMP enabled");
#endif
  } else if (enableTaskProfile) {
    simulation.setScheduler(std::make_shared<SequentialScheduler>(
        "logs/" + simulationName + "_TaskTimes.csv", Logger::Level::off));
  }
  simulation.doSteadyStateInit(false);
  // A nonlinear SSN converter updates its discrete equivalent every step;
  // refresh/factor the system matrix whenever such converters are present.
  simulation.doSystemMatrixRecomputation(totalSsnCount > 0);

  const auto start = std::chrono::steady_clock::now();
  simulation.run();
  const auto stop = std::chrono::steady_clock::now();
  const std::chrono::duration<double> elapsed = stop - start;
  if (enableDeepProfile) {
    simulation.logStepTimes(simulationName + "_StepTimes");
    simulation.logLUTimes();
  }
  const Matrix finalVoltage = **nodes.back()->mVoltage;
  if (!finalVoltage.allFinite())
    throw std::runtime_error("simulation produced non-finite bus voltage");
  if (!voltageOutputPath.empty()) {
    std::ofstream voltageOutput(voltageOutputPath);
    if (!voltageOutput)
      throw std::runtime_error("could not open final voltage output file");
    voltageOutput << std::setprecision(17);
    for (std::size_t bus = 0; bus < nodes.size(); ++bus) {
      const Matrix &voltage = **nodes[bus]->mVoltage;
      for (Eigen::Index phase = 0; phase < voltage.rows(); ++phase)
        voltageOutput << bus << ',' << phase << ',' << voltage(phase, 0)
                      << '\n';
    }
  }
  std::cout << "solver=" << solverName << " buses=" << nodes.size()
            << " branches=" << IEEE118::branches.size() << " steps="
            << static_cast<long long>(std::ceil(finalTime / timeStep))
            << " wall_seconds=" << elapsed.count()
            << " nonlinear_gfm_count=" << gfmCount
            << " nonlinear_gfl_count=" << gflCount
            << " nonlinear_sync_count=" << syncCount << " klu_refactor_mode="
            << (kluRefactorMode.empty() ? "default" : kluRefactorMode)
            << " klu_order=" << (kluOrdering.empty() ? "default" : kluOrdering)
            << " klu_btf=" << (kluBtf.empty() ? "default" : kluBtf)
            << " klu_scaling=" << (kluScaling.empty() ? "default" : kluScaling)
            << " scheduler_threads=" << schedulerThreads
            << " final_voltage_norm=" << finalVoltage.norm()
            << " task_profile=" << enableTaskProfile
            << " deep_profile=" << enableDeepProfile << '\n';
  return 0;
}
