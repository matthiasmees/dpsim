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
  const Real finalTime = 0.02;
  const Real nominalVoltage = 230000;
  const Real sourceVoltageRms = 230000;
  const MatrixComp sourceVoltage =
      Math::singlePhaseVariableToThreePhase(Complex(sourceVoltageRms, 0.0));

  auto node1PF = SimNode<Complex>::make("node1", PhaseType::Single);
  auto node2PF = SimNode<Complex>::make("node2", PhaseType::Single);
  auto node3PF = SimNode<Complex>::make("node3", PhaseType::Single);
  auto node4PF = SimNode<Complex>::make("node4", PhaseType::Single);
  auto node5PF = SimNode<Complex>::make("node5", PhaseType::Single);
  auto node6PF = SimNode<Complex>::make("node6", PhaseType::Single);
  auto node7PF = SimNode<Complex>::make("node7", PhaseType::Single);
  auto node8PF = SimNode<Complex>::make("node8", PhaseType::Single);
  auto node9PF = SimNode<Complex>::make("node9", PhaseType::Single);

  auto sourcePF = SP::Ph1::NetworkInjection::make("source1");
  sourcePF->setParameters(sourceVoltageRms);
  sourcePF->setBaseVoltage(230000);
  sourcePF->modifyPowerFlowBusType(PowerflowBusType::VD);
  sourcePF->connect({node1PF});
  auto generator1PF = SP::Ph1::SynchronGenerator::make("generator1");
  generator1PF->setParameters(163137641.27263823, 230000, 163000000, 230000,
                              PowerflowBusType::PV);
  generator1PF->setBaseVoltage(230000);
  generator1PF->modifyPowerFlowBusType(PowerflowBusType::PV);
  generator1PF->connect({node2PF});
  auto generator2PF = SP::Ph1::SynchronGenerator::make("generator2");
  generator2PF->setParameters(85696032.580277607, 230000, 85000000, 230000,
                              PowerflowBusType::PV);
  generator2PF->setBaseVoltage(230000);
  generator2PF->modifyPowerFlowBusType(PowerflowBusType::PV);
  generator2PF->connect({node3PF});
  auto line1PF = SP::Ph1::PiLine::make("line1");
  line1PF->setParameters(9.9999999999999995e-07, 0.096990295559745754, 0, 1e-6);
  line1PF->setBaseVoltage(230000);
  line1PF->connect({node1PF, node4PF});
  auto line2PF = SP::Ph1::PiLine::make("line2");
  line2PF->setParameters(8.9930000000000003, 0.15491505540792724,
                         9.5071761979934608e-07, 1e-6);
  line2PF->setBaseVoltage(230000);
  line2PF->connect({node4PF, node5PF});
  auto line3PF = SP::Ph1::PiLine::make("line3");
  line3PF->setParameters(20.631, 0.28625608064508296, 2.1541576411146171e-06,
                         1e-6);
  line3PF->setBaseVoltage(230000);
  line3PF->connect({node5PF, node6PF});
  auto line4PF = SP::Ph1::PiLine::make("line4");
  line4PF->setParameters(9.9999999999999995e-07, 0.098674154857658014, 0, 1e-6);
  line4PF->setBaseVoltage(230000);
  line4PF->connect({node3PF, node6PF});
  auto line5PF = SP::Ph1::PiLine::make("line5");
  line5PF->setParameters(6.2950999999999997, 0.16973301722955506,
                         1.2575948239137542e-06, 1e-6);
  line5PF->setBaseVoltage(230000);
  line5PF->connect({node6PF, node7PF});
  auto line6PF = SP::Ph1::PiLine::make("line6");
  line6PF->setParameters(4.4965000000000002, 0.12123786944968219,
                         8.9656281720086299e-07, 1e-6);
  line6PF->setBaseVoltage(230000);
  line6PF->connect({node7PF, node8PF});
  auto line7PF = SP::Ph1::PiLine::make("line7");
  line7PF->setParameters(9.9999999999999995e-07, 0.10524120611951579, 0, 1e-6);
  line7PF->setBaseVoltage(230000);
  line7PF->connect({node8PF, node2PF});
  auto line8PF = SP::Ph1::PiLine::make("line8");
  line8PF->setParameters(16.928000000000001, 0.27110134696387267,
                         1.8412632342357455e-06, 1e-6);
  line8PF->setBaseVoltage(230000);
  line8PF->connect({node8PF, node9PF});
  auto line9PF = SP::Ph1::PiLine::make("line9");
  line9PF->setParameters(5.29, 0.14312804032254148, 1.0590272218132136e-06,
                         1e-6);
  line9PF->setBaseVoltage(230000);
  line9PF->connect({node9PF, node4PF});
  auto load1PF = SP::Ph1::Load::make("load1");
  load1PF->setParameters(90000000, 30000000, 230000);
  load1PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load1PF->connect({node5PF});
  auto load2PF = SP::Ph1::Load::make("load2");
  load2PF->setParameters(100000000, 35000000, 230000);
  load2PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load2PF->connect({node7PF});
  auto load3PF = SP::Ph1::Load::make("load3");
  load3PF->setParameters(125000000, 50000000, 230000);
  load3PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load3PF->connect({node9PF});

  SystemComponentList componentsPF;
  componentsPF.push_back(sourcePF);
  componentsPF.push_back(line1PF);
  componentsPF.push_back(line2PF);
  componentsPF.push_back(line3PF);
  componentsPF.push_back(line4PF);
  componentsPF.push_back(line5PF);
  componentsPF.push_back(line6PF);
  componentsPF.push_back(line7PF);
  componentsPF.push_back(line8PF);
  componentsPF.push_back(line9PF);
  componentsPF.push_back(load1PF);
  componentsPF.push_back(load2PF);
  componentsPF.push_back(load3PF);
  componentsPF.push_back(generator1PF);
  componentsPF.push_back(generator2PF);
  auto systemPF =
      SystemTopology(frequency,
                     SystemNodeList{node1PF, node2PF, node3PF, node4PF, node5PF,
                                    node6PF, node7PF, node8PF, node9PF},
                     componentsPF);
  Simulation simPF("Canvas_PF_Init", Logger::Level::off);
  simPF.setSystem(systemPF);
  simPF.setDomain(Domain::SP);
  simPF.setSolverType(Solver::Type::NRP);
  simPF.setSolverAndComponentBehaviour(Solver::Behaviour::Initialization);
  simPF.doInitFromNodesAndTerminals(true);
  simPF.setTimeStep(timeStep);
  simPF.setFinalTime(timeStep * 2.0);
  simPF.run();

  const Complex node1Phasor = node1PF->voltage()(0, 0);
  auto node1EMT = EMT::SimNode::make(
      "node1", PhaseType::ABC,
      std::vector<Complex>{node1Phasor, node1Phasor * SHIFT_TO_PHASE_B,
                           node1Phasor * SHIFT_TO_PHASE_C});
  const Complex node2Phasor = node2PF->voltage()(0, 0);
  auto node2EMT = EMT::SimNode::make(
      "node2", PhaseType::ABC,
      std::vector<Complex>{node2Phasor, node2Phasor * SHIFT_TO_PHASE_B,
                           node2Phasor * SHIFT_TO_PHASE_C});
  const Complex node3Phasor = node3PF->voltage()(0, 0);
  auto node3EMT = EMT::SimNode::make(
      "node3", PhaseType::ABC,
      std::vector<Complex>{node3Phasor, node3Phasor * SHIFT_TO_PHASE_B,
                           node3Phasor * SHIFT_TO_PHASE_C});
  const Complex node4Phasor = node4PF->voltage()(0, 0);
  auto node4EMT = EMT::SimNode::make(
      "node4", PhaseType::ABC,
      std::vector<Complex>{node4Phasor, node4Phasor * SHIFT_TO_PHASE_B,
                           node4Phasor * SHIFT_TO_PHASE_C});
  const Complex node5Phasor = node5PF->voltage()(0, 0);
  auto node5EMT = EMT::SimNode::make(
      "node5", PhaseType::ABC,
      std::vector<Complex>{node5Phasor, node5Phasor * SHIFT_TO_PHASE_B,
                           node5Phasor * SHIFT_TO_PHASE_C});
  const Complex node6Phasor = node6PF->voltage()(0, 0);
  auto node6EMT = EMT::SimNode::make(
      "node6", PhaseType::ABC,
      std::vector<Complex>{node6Phasor, node6Phasor * SHIFT_TO_PHASE_B,
                           node6Phasor * SHIFT_TO_PHASE_C});
  const Complex node7Phasor = node7PF->voltage()(0, 0);
  auto node7EMT = EMT::SimNode::make(
      "node7", PhaseType::ABC,
      std::vector<Complex>{node7Phasor, node7Phasor * SHIFT_TO_PHASE_B,
                           node7Phasor * SHIFT_TO_PHASE_C});
  const Complex node8Phasor = node8PF->voltage()(0, 0);
  auto node8EMT = EMT::SimNode::make(
      "node8", PhaseType::ABC,
      std::vector<Complex>{node8Phasor, node8Phasor * SHIFT_TO_PHASE_B,
                           node8Phasor * SHIFT_TO_PHASE_C});
  const Complex node9Phasor = node9PF->voltage()(0, 0);
  auto node9EMT = EMT::SimNode::make(
      "node9", PhaseType::ABC,
      std::vector<Complex>{node9Phasor, node9Phasor * SHIFT_TO_PHASE_B,
                           node9Phasor * SHIFT_TO_PHASE_C});

  auto sourceEMT = EMT::Ph3::NetworkInjection::make("source1");
  sourceEMT->setParameters(sourceVoltage, frequency);
  sourceEMT->connect({node1EMT});
  auto generator1EMT = EMT::Ph3::SynchronGeneratorIdeal::make("generator1");
  generator1EMT->connect({node2EMT});
  auto generator2EMT = EMT::Ph3::SynchronGeneratorIdeal::make("generator2");
  generator2EMT->connect({node3EMT});
  auto line1EMT = EMT::Ph3::PiLine::make("line1");
  line1EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(9.9999999999999995e-07),
      Math::singlePhaseParameterToThreePhase(0.096990295559745754),
      Math::singlePhaseParameterToThreePhase(0));
  line1EMT->connect({node1EMT, node4EMT});
  auto line2EMT = EMT::Ph3::PiLine::make("line2");
  line2EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(8.9930000000000003),
      Math::singlePhaseParameterToThreePhase(0.15491505540792724),
      Math::singlePhaseParameterToThreePhase(9.5071761979934608e-07));
  line2EMT->connect({node4EMT, node5EMT});
  auto line3EMT = EMT::Ph3::PiLine::make("line3");
  line3EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(20.631),
      Math::singlePhaseParameterToThreePhase(0.28625608064508296),
      Math::singlePhaseParameterToThreePhase(2.1541576411146171e-06));
  line3EMT->connect({node5EMT, node6EMT});
  auto line4EMT = EMT::Ph3::PiLine::make("line4");
  line4EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(9.9999999999999995e-07),
      Math::singlePhaseParameterToThreePhase(0.098674154857658014),
      Math::singlePhaseParameterToThreePhase(0));
  line4EMT->connect({node3EMT, node6EMT});
  auto line5EMT = EMT::Ph3::PiLine::make("line5");
  line5EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(6.2950999999999997),
      Math::singlePhaseParameterToThreePhase(0.16973301722955506),
      Math::singlePhaseParameterToThreePhase(1.2575948239137542e-06));
  line5EMT->connect({node6EMT, node7EMT});
  auto line6EMT = EMT::Ph3::PiLine::make("line6");
  line6EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(4.4965000000000002),
      Math::singlePhaseParameterToThreePhase(0.12123786944968219),
      Math::singlePhaseParameterToThreePhase(8.9656281720086299e-07));
  line6EMT->connect({node7EMT, node8EMT});
  auto line7EMT = EMT::Ph3::PiLine::make("line7");
  line7EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(9.9999999999999995e-07),
      Math::singlePhaseParameterToThreePhase(0.10524120611951579),
      Math::singlePhaseParameterToThreePhase(0));
  line7EMT->connect({node8EMT, node2EMT});
  auto line8EMT = EMT::Ph3::PiLine::make("line8");
  line8EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(16.928000000000001),
      Math::singlePhaseParameterToThreePhase(0.27110134696387267),
      Math::singlePhaseParameterToThreePhase(1.8412632342357455e-06));
  line8EMT->connect({node8EMT, node9EMT});
  auto line9EMT = EMT::Ph3::PiLine::make("line9");
  line9EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(5.29),
      Math::singlePhaseParameterToThreePhase(0.14312804032254148),
      Math::singlePhaseParameterToThreePhase(1.0590272218132136e-06));
  line9EMT->connect({node9EMT, node4EMT});
  auto load1EMT = EMT::Ph3::PQLoad::make("load1");
  load1EMT->setParameters(90000000, 30000000, nominalVoltage);
  load1EMT->connect({node5EMT});
  auto load2EMT = EMT::Ph3::PQLoad::make("load2");
  load2EMT->setParameters(100000000, 35000000, nominalVoltage);
  load2EMT->connect({node7EMT});
  auto load3EMT = EMT::Ph3::PQLoad::make("load3");
  load3EMT->setParameters(125000000, 50000000, nominalVoltage);
  load3EMT->connect({node9EMT});

  SystemComponentList componentsEMT;
  componentsEMT.push_back(sourceEMT);
  componentsEMT.push_back(line1EMT);
  componentsEMT.push_back(line2EMT);
  componentsEMT.push_back(line3EMT);
  componentsEMT.push_back(line4EMT);
  componentsEMT.push_back(line5EMT);
  componentsEMT.push_back(line6EMT);
  componentsEMT.push_back(line7EMT);
  componentsEMT.push_back(line8EMT);
  componentsEMT.push_back(line9EMT);
  componentsEMT.push_back(load1EMT);
  componentsEMT.push_back(load2EMT);
  componentsEMT.push_back(load3EMT);
  componentsEMT.push_back(generator1EMT);
  componentsEMT.push_back(generator2EMT);
  auto systemEMT = SystemTopology(frequency,
                                  SystemNodeList{node1EMT, node2EMT, node3EMT,
                                                 node4EMT, node5EMT, node6EMT,
                                                 node7EMT, node8EMT, node9EMT},
                                  componentsEMT);
  systemEMT.initWithPowerflow(systemPF, Domain::EMT);
  Logger::setLogDir("logs");
  auto logger = DataLogger::make(String("Canvas_EMT"));
  logger->logAttribute("v_node1", node1EMT->attribute("v"));
  logger->logAttribute("v_node2", node2EMT->attribute("v"));
  logger->logAttribute("v_node3", node3EMT->attribute("v"));
  logger->logAttribute("v_node4", node4EMT->attribute("v"));
  logger->logAttribute("v_node5", node5EMT->attribute("v"));
  logger->logAttribute("v_node6", node6EMT->attribute("v"));
  logger->logAttribute("v_node7", node7EMT->attribute("v"));
  logger->logAttribute("v_node8", node8EMT->attribute("v"));
  logger->logAttribute("v_node9", node9EMT->attribute("v"));
  logger->logAttribute("i_source1", sourceEMT->attribute("i_intf"));
  logger->logAttribute("i_line1", line1EMT->attribute("i_intf"));
  logger->logAttribute("i_line2", line2EMT->attribute("i_intf"));
  logger->logAttribute("i_line3", line3EMT->attribute("i_intf"));
  logger->logAttribute("i_line4", line4EMT->attribute("i_intf"));
  logger->logAttribute("i_line5", line5EMT->attribute("i_intf"));
  logger->logAttribute("i_line6", line6EMT->attribute("i_intf"));
  logger->logAttribute("i_line7", line7EMT->attribute("i_intf"));
  logger->logAttribute("i_line8", line8EMT->attribute("i_intf"));
  logger->logAttribute("i_line9", line9EMT->attribute("i_intf"));
  logger->logAttribute("i_load1", load1EMT->attribute("i_intf"));
  logger->logAttribute("p_load1", load1EMT->attribute("P"));
  logger->logAttribute("q_882fda19-21bf-11ea-9a19-0242ac110002",
                       load1EMT->attribute("Q"));
  logger->logAttribute("i_load2", load2EMT->attribute("i_intf"));
  logger->logAttribute("p_load2", load2EMT->attribute("P"));
  logger->logAttribute("q_882fde1c-21bf-11ea-9e1c-0242ac110002",
                       load2EMT->attribute("Q"));
  logger->logAttribute("i_load3", load3EMT->attribute("i_intf"));
  logger->logAttribute("p_load3", load3EMT->attribute("P"));
  logger->logAttribute("q_882fe230-21bf-11ea-a230-0242ac110002",
                       load3EMT->attribute("Q"));
  logger->logAttribute("i_generator1", generator1EMT->attribute("i_intf"));
  logger->logAttribute("i_generator2", generator2EMT->attribute("i_intf"));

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
