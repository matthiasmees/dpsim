// Generated from the DPsim blank 3-phase EMT canvas.
#include <DPsim.h>
#include <algorithm>
#include <dpsim-models/EMT/EMT_Ph3_SSN_InductionMotor.h>
#include <dpsim-models/EMT/EMT_Ph3_SSN_Transformer.h>
#include <dpsim/Event.h>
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
  const Real frequency = 50;
  const Real timeStep = 5.0000000000000002e-05;
  const Real finalTime = 0.10000000000000001;
  const Real nominalVoltage = 400;
  const Real sourceVoltageRms = 400;
  const MatrixComp sourceVoltage =
      Math::singlePhaseVariableToThreePhase(Complex(sourceVoltageRms, 0.0));

  auto bus1PF = SimNode<Complex>::make("bus1", PhaseType::Single);
  auto bus2PF = SimNode<Complex>::make("bus2", PhaseType::Single);

  auto sourcePF = SP::Ph1::NetworkInjection::make("network-injection_1");
  sourcePF->setParameters(sourceVoltageRms);
  sourcePF->setBaseVoltage(400);
  sourcePF->modifyPowerFlowBusType(PowerflowBusType::VD);
  sourcePF->connect({bus1PF});
  auto ssn_pi_line_1PF = SP::Ph1::PiLine::make("ssn-pi-line_1");
  ssn_pi_line_1PF->setParameters(0.01, 0.0001, 9.9999999999999995e-07, 1e-6);
  ssn_pi_line_1PF->setBaseVoltage(400);
  ssn_pi_line_1PF->connect({bus1PF, bus2PF});
  auto ssn_impedance_load_1PF = SP::Ph1::Load::make("ssn-impedance-load_1");
  ssn_impedance_load_1PF->setParameters(30000, 15000, 400);
  ssn_impedance_load_1PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  ssn_impedance_load_1PF->connect({bus2PF});

  SystemComponentList componentsPF;
  componentsPF.push_back(sourcePF);
  componentsPF.push_back(ssn_pi_line_1PF);
  componentsPF.push_back(ssn_impedance_load_1PF);
  auto systemPF =
      SystemTopology(frequency, SystemNodeList{bus1PF, bus2PF}, componentsPF);
  Simulation simPF("Canvas_PF_Init", Logger::Level::off);
  simPF.setSystem(systemPF);
  simPF.setDomain(Domain::SP);
  simPF.setSolverType(Solver::Type::NRP);
  simPF.setSolverAndComponentBehaviour(Solver::Behaviour::Initialization);
  simPF.doInitFromNodesAndTerminals(true);
  simPF.setTimeStep(timeStep);
  simPF.setFinalTime(timeStep * 2.0);
  simPF.run();

  const Complex bus1Phasor = bus1PF->voltage()(0, 0);
  auto bus1EMT = EMT::SimNode::make(
      "bus1", PhaseType::ABC,
      std::vector<Complex>{bus1Phasor, bus1Phasor * SHIFT_TO_PHASE_B,
                           bus1Phasor * SHIFT_TO_PHASE_C});
  const Complex bus2Phasor = bus2PF->voltage()(0, 0);
  auto bus2EMT = EMT::SimNode::make(
      "bus2", PhaseType::ABC,
      std::vector<Complex>{bus2Phasor, bus2Phasor * SHIFT_TO_PHASE_B,
                           bus2Phasor * SHIFT_TO_PHASE_C});

  auto sourceEMT = EMT::Ph3::NetworkInjection::make("network-injection_1");
  sourceEMT->setParameters(sourceVoltage, frequency);
  sourceEMT->connect({bus1EMT});
  auto ssn_pi_line_1EMT = EMT::Ph3::SSN::PiLine::make("ssn-pi-line_1_EMT");
  ssn_pi_line_1EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(0.01),
      Math::singlePhaseParameterToThreePhase(0.0001),
      Math::singlePhaseParameterToThreePhase(9.9999999999999995e-07),
      Matrix::Identity(3, 3) * 1e-6);
  ssn_pi_line_1EMT->connect({bus1EMT, bus2EMT});
  auto ssn_impedance_load_1EMT =
      EMT::Ph3::SSN::ImpedanceLoad::make("ssn-impedance-load_1_EMT");
  ssn_impedance_load_1EMT->setParameters(30000, 15000, 400);
  ssn_impedance_load_1EMT->connect({bus2EMT});

  SystemComponentList componentsEMT;
  componentsEMT.push_back(sourceEMT);
  componentsEMT.push_back(ssn_pi_line_1EMT);
  componentsEMT.push_back(ssn_impedance_load_1EMT);
  auto systemEMT = SystemTopology(frequency, SystemNodeList{bus1EMT, bus2EMT},
                                  componentsEMT);
  systemEMT.initWithPowerflow(systemPF, Domain::EMT);
  Logger::setLogDir("logs");
  auto logger = DataLogger::make(String("Canvas_EMT"));
  logger->logAttribute("v_bus1", bus1EMT->attribute("v"));
  logger->logAttribute("v_bus2", bus2EMT->attribute("v"));
  logger->logAttribute("i_network-injection_1", sourceEMT->attribute("i_intf"));
  logger->logAttribute("i_ssn-pi-line_1",
                       ssn_pi_line_1EMT->attribute("i_intf"));
  logger->logAttribute("i_ssn-impedance-load_1",
                       ssn_impedance_load_1EMT->attribute("i_intf"));

  Simulation sim("Canvas_EMT", Logger::Level::off);
  sim.setSystem(systemEMT);
  sim.setDomain(Domain::EMT);
  sim.setSolverType(Solver::Type::MNA);
  sim.setTimeStep(timeStep);
  sim.setFinalTime(finalTime);
  sim.addLogger(logger);
  sim.start();
  const Int totalSteps = static_cast<Int>(finalTime / timeStep);
  const Int progressStride = std::max<Int>(1, totalSteps / 100);
  while (sim.time() < finalTime + DOUBLE_EPSILON) {
    sim.next();
    if (sim.timeStepCount() % progressStride == 0 || sim.time() >= finalTime) {
      const Int percent = static_cast<Int>(
          std::min<Real>(100.0, 100.0 * sim.time() / finalTime));
      std::cout << "DPsimGUI_PROGRESS=" << percent << std::endl;
    }
  }
  sim.stop();
  std::cout << "DPsimGUI_PROGRESS=100" << std::endl;
  return 0;
}
