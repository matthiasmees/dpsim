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
  const Real frequency = 60;
  const Real timeStep = 5.0000000000000002e-05;
  const Real finalTime = 0.02;
  const Real nominalVoltage = 345000;
  const Real sourceVoltageRms = 345000;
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
  auto node10PF = SimNode<Complex>::make("node10", PhaseType::Single);
  auto node11PF = SimNode<Complex>::make("node11", PhaseType::Single);
  auto node12PF = SimNode<Complex>::make("node12", PhaseType::Single);
  auto node13PF = SimNode<Complex>::make("node13", PhaseType::Single);
  auto node14PF = SimNode<Complex>::make("node14", PhaseType::Single);
  auto node15PF = SimNode<Complex>::make("node15", PhaseType::Single);
  auto node16PF = SimNode<Complex>::make("node16", PhaseType::Single);
  auto node17PF = SimNode<Complex>::make("node17", PhaseType::Single);
  auto node18PF = SimNode<Complex>::make("node18", PhaseType::Single);
  auto node19PF = SimNode<Complex>::make("node19", PhaseType::Single);
  auto node20PF = SimNode<Complex>::make("node20", PhaseType::Single);
  auto node21PF = SimNode<Complex>::make("node21", PhaseType::Single);
  auto node22PF = SimNode<Complex>::make("node22", PhaseType::Single);
  auto node23PF = SimNode<Complex>::make("node23", PhaseType::Single);
  auto node24PF = SimNode<Complex>::make("node24", PhaseType::Single);
  auto node25PF = SimNode<Complex>::make("node25", PhaseType::Single);
  auto node26PF = SimNode<Complex>::make("node26", PhaseType::Single);
  auto node27PF = SimNode<Complex>::make("node27", PhaseType::Single);
  auto node28PF = SimNode<Complex>::make("node28", PhaseType::Single);
  auto node29PF = SimNode<Complex>::make("node29", PhaseType::Single);
  auto node30PF = SimNode<Complex>::make("node30", PhaseType::Single);
  auto node31PF = SimNode<Complex>::make("node31", PhaseType::Single);
  auto node32PF = SimNode<Complex>::make("node32", PhaseType::Single);
  auto node33PF = SimNode<Complex>::make("node33", PhaseType::Single);
  auto node34PF = SimNode<Complex>::make("node34", PhaseType::Single);
  auto node35PF = SimNode<Complex>::make("node35", PhaseType::Single);
  auto node36PF = SimNode<Complex>::make("node36", PhaseType::Single);
  auto node37PF = SimNode<Complex>::make("node37", PhaseType::Single);
  auto node38PF = SimNode<Complex>::make("node38", PhaseType::Single);
  auto node39PF = SimNode<Complex>::make("node39", PhaseType::Single);

  auto sourcePF = SP::Ph1::NetworkInjection::make("source1");
  sourcePF->setParameters(sourceVoltageRms);
  sourcePF->setBaseVoltage(345000);
  sourcePF->modifyPowerFlowBusType(PowerflowBusType::VD);
  sourcePF->connect({node25PF});
  auto generator1PF = SP::Ph1::SynchronGenerator::make("generator1");
  generator1PF->setParameters(1040000000, 345000, 250000000, 362215.5,
                              PowerflowBusType::PV);
  generator1PF->setBaseVoltage(345000);
  generator1PF->modifyPowerFlowBusType(PowerflowBusType::PV);
  generator1PF->connect({node24PF});
  auto generator2PF = SP::Ph1::SynchronGenerator::make("generator2");
  generator2PF->setParameters(1100000000, 345000, 1000000000, 355350,
                              PowerflowBusType::PV);
  generator2PF->setBaseVoltage(345000);
  generator2PF->modifyPowerFlowBusType(PowerflowBusType::PV);
  generator2PF->connect({node33PF});
  auto generator3PF = SP::Ph1::SynchronGenerator::make("generator3");
  generator3PF->setParameters(725000000, 345000, 650000000, 339514.5,
                              PowerflowBusType::PV);
  generator3PF->setBaseVoltage(345000);
  generator3PF->modifyPowerFlowBusType(PowerflowBusType::PV);
  generator3PF->connect({node26PF});
  auto generator4PF = SP::Ph1::SynchronGenerator::make("generator4");
  generator4PF->setParameters(652000000, 345000, 632000000, 344034,
                              PowerflowBusType::PV);
  generator4PF->setBaseVoltage(345000);
  generator4PF->modifyPowerFlowBusType(PowerflowBusType::PV);
  generator4PF->connect({node27PF});
  auto generator5PF = SP::Ph1::SynchronGenerator::make("generator5");
  generator5PF->setParameters(534648379.16522294, 345000, 508000000, 349243.5,
                              PowerflowBusType::PV);
  generator5PF->setBaseVoltage(345000);
  generator5PF->modifyPowerFlowBusType(PowerflowBusType::PV);
  generator5PF->connect({node28PF});
  auto generator6PF = SP::Ph1::SynchronGenerator::make("generator6");
  generator6PF->setParameters(687000000, 345000, 650000000, 362043.00000000006,
                              PowerflowBusType::PV);
  generator6PF->setBaseVoltage(345000);
  generator6PF->modifyPowerFlowBusType(PowerflowBusType::PV);
  generator6PF->connect({node29PF});
  auto generator7PF = SP::Ph1::SynchronGenerator::make("generator7");
  generator7PF->setParameters(580000000, 345000, 560000000, 366942,
                              PowerflowBusType::PV);
  generator7PF->setBaseVoltage(345000);
  generator7PF->modifyPowerFlowBusType(PowerflowBusType::PV);
  generator7PF->connect({node30PF});
  auto generator8PF = SP::Ph1::SynchronGenerator::make("generator8");
  generator8PF->setParameters(564000000, 345000, 540000000, 354487.5,
                              PowerflowBusType::PV);
  generator8PF->setBaseVoltage(345000);
  generator8PF->modifyPowerFlowBusType(PowerflowBusType::PV);
  generator8PF->connect({node31PF});
  auto generator9PF = SP::Ph1::SynchronGenerator::make("generator9");
  generator9PF->setParameters(865000000, 345000, 830000000, 354142.5,
                              PowerflowBusType::PV);
  generator9PF->setBaseVoltage(345000);
  generator9PF->modifyPowerFlowBusType(PowerflowBusType::PV);
  generator9PF->connect({node32PF});
  auto line1PF = SP::Ph1::PiLine::make("line1");
  line1PF->setParameters(4.1658749999999998, 0.129762407145363,
                         1.557117674694494e-06, 1e-6);
  line1PF->setBaseVoltage(345000);
  line1PF->connect({node1PF, node12PF});
  auto line2PF = SP::Ph1::PiLine::make("line2");
  line2PF->setParameters(0.23805000000000001, 0.008208814077322232,
                         9.6720920397511143e-08, 1e-6);
  line2PF->setBaseVoltage(345000);
  line2PF->connect({node35PF, node36PF});
  auto line3PF = SP::Ph1::PiLine::make("line3");
  line3PF->setParameters(0.95220000000000005, 0.035361045256157311,
                         3.2894027305697341e-07, 1e-6);
  line3PF->setBaseVoltage(345000);
  line3PF->connect({node35PF, node38PF});
  auto line4PF = SP::Ph1::PiLine::make("line4");
  line4PF->setParameters(0.71414999999999995, 0.029046572888986363,
                         2.5183096785527094e-07, 1e-6);
  line4PF->setBaseVoltage(345000);
  line4PF->connect({node36PF, node37PF});
  auto line5PF = SP::Ph1::PiLine::make("line5");
  line5PF->setParameters(0.833175, 0.025889336705400893, 3.0955151712475341e-07,
                         1e-6);
  line5PF->setBaseVoltage(345000);
  line5PF->connect({node36PF, node3PF});
  auto line6PF = SP::Ph1::PiLine::make("line6");
  line6PF->setParameters(0.47610000000000002, 0.014523286444493182,
                         1.7383022559921359e-07, 1e-6);
  line6PF->setBaseVoltage(345000);
  line6PF->connect({node37PF, node38PF});
  auto line7PF = SP::Ph1::PiLine::make("line7");
  line7PF->setParameters(2.7375750000000001, 0.11460767346415271,
                         8.4775663869154935e-07, 1e-6);
  line7PF->setBaseVoltage(345000);
  line7PF->connect({node38PF, node39PF});
  auto line8PF = SP::Ph1::PiLine::make("line8");
  line8PF->setParameters(1.19025, 0.078930904589636849, 2.6743111630648242e-06,
                         1e-6);
  line8PF->setBaseVoltage(345000);
  line8PF->connect({node39PF, node33PF});
  auto line9PF = SP::Ph1::PiLine::make("line9");
  line9PF->setParameters(0.47610000000000002, 0.013576115589417539,
                         1.6246440315618811e-07, 1e-6);
  line9PF->setBaseVoltage(345000);
  line9PF->connect({node2PF, node3PF});
  auto line10PF = SP::Ph1::PiLine::make("line10");
  line10PF->setParameters(0.47610000000000002, 0.013576115589417539,
                          1.6246440315618811e-07, 1e-6);
  line10PF->setBaseVoltage(345000);
  line10PF->connect({node2PF, node5PF});
  auto line11PF = SP::Ph1::PiLine::make("line11");
  line11PF->setParameters(1.19025, 0.078930904589636849, 1.6714444769155151e-06,
                          1e-6);
  line11PF->setBaseVoltage(345000);
  line11PF->connect({node1PF, node33PF});
  auto line12PF = SP::Ph1::PiLine::make("line12");
  line12PF->setParameters(1.0712249999999999, 0.031888085454213282,
                          3.8398651116339105e-07, 1e-6);
  line12PF->setBaseVoltage(345000);
  line12PF->connect({node5PF, node6PF});
  auto line13PF = SP::Ph1::PiLine::make("line13");
  line13PF->setParameters(2.1424499999999997, 0.068512025183804781,
                          8.1566490473477148e-07, 1e-6);
  line13PF->setBaseVoltage(345000);
  line13PF->connect({node6PF, node7PF});
  auto line14PF = SP::Ph1::PiLine::make("line14");
  line14PF->setParameters(1.0712249999999999, 0.029678020125703457,
                          3.8108934073673747e-07, 1e-6);
  line14PF->setBaseVoltage(345000);
  line14PF->connect({node7PF, node8PF});
  auto line15PF = SP::Ph1::PiLine::make("line15");
  line15PF->setParameters(0.833175, 0.02809940203391072, 2.9907713173608288e-07,
                          1e-6);
  line15PF->setBaseVoltage(345000);
  line15PF->connect({node8PF, node9PF});
  auto line16PF = SP::Ph1::PiLine::make("line16");
  line16PF->setParameters(1.9044000000000001, 0.061566105579916743,
                          6.7749216130975541e-07, 1e-6);
  line16PF->setBaseVoltage(345000);
  line16PF->connect({node8PF, node11PF});
  auto line17PF = SP::Ph1::PiLine::make("line17");
  line17PF->setParameters(0.95220000000000005, 0.042622688478403899,
                          5.6784540362409773e-07, 1e-6);
  line17PF->setBaseVoltage(345000);
  line17PF->connect({node8PF, node14PF});
  auto line18PF = SP::Ph1::PiLine::make("line18");
  line18PF->setParameters(0.35707499999999998, 0.018627693483154299,
                          1.5154429924034006e-07, 1e-6);
  line18PF->setBaseVoltage(345000);
  line18PF->connect({node8PF, node17PF});
  auto line19PF = SP::Ph1::PiLine::make("line19");
  line19PF->setParameters(1.5473249999999998, 0.047674266372140665,
                          5.7319402595022729e-07, 1e-6);
  line19PF->setBaseVoltage(345000);
  line19PF->connect({node12PF, node23PF});
  auto line20PF = SP::Ph1::PiLine::make("line20");
  line20PF->setParameters(0.833175, 0.025889336705400893,
                          2.9395136867354191e-07, 1e-6);
  line20PF->setBaseVoltage(345000);
  line20PF->connect({node9PF, node10PF});
  auto line21PF = SP::Ph1::PiLine::make("line21");
  line21PF->setParameters(1.5473249999999998, 0.054620185976028697,
                          7.1671539170137291e-07, 1e-6);
  line21PF->setBaseVoltage(345000);
  line21PF->connect({node9PF, node20PF});
  auto line22PF = SP::Ph1::PiLine::make("line22");
  line22PF->setParameters(0.95220000000000005, 0.044201306570196636,
                          5.7163401110510618e-07, 1e-6);
  line22PF->setBaseVoltage(345000);
  line22PF->connect({node14PF, node15PF});
  auto line23PF = SP::Ph1::PiLine::make("line23");
  line23PF->setParameters(0.71414999999999995, 0.030309467362420548,
                          4.1139820058480544e-07, 1e-6);
  line23PF->setBaseVoltage(345000);
  line23PF->connect({node15PF, node16PF});
  auto line24PF = SP::Ph1::PiLine::make("line24");
  line24PF->setParameters(2.6185500000000004, 0.1105032664254916,
                          8.0452194155533466e-07, 1e-6);
  line24PF->setBaseVoltage(345000);
  line24PF->connect({node16PF, node17PF});
  auto line25PF = SP::Ph1::PiLine::make("line25");
  line25PF->setParameters(0.59512500000000002, 0.085876824193524895,
                          9.9999999999999998e-13, 1e-6);
  line25PF->setBaseVoltage(345000);
  line25PF->connect({node16PF, node30PF});
  auto line26PF = SP::Ph1::PiLine::make("line26");
  line26PF->setParameters(8.3317499999999995, 0.027152231178835078,
                          3.2537452483955355e-07, 1e-6);
  line26PF->setBaseVoltage(345000);
  line26PF->connect({node12PF, node18PF});
  auto line27PF = SP::Ph1::PiLine::make("line27");
  line27PF->setParameters(3.8088000000000002, 0.10197872872981081,
                          1.1833826896561847e-06, 1e-6);
  line27PF->setBaseVoltage(345000);
  line27PF->connect({node18PF, node19PF});
  auto line28PF = SP::Ph1::PiLine::make("line28");
  line28PF->setParameters(1.66635, 0.04641137189870647, 5.339707955586099e-07,
                          1e-6);
  line28PF->setBaseVoltage(345000);
  line28PF->connect({node19PF, node20PF});
  auto line29PF = SP::Ph1::PiLine::make("line29");
  line29PF->setParameters(5.1180750000000002, 0.14965299510195146,
                          1.7387479745193133e-06, 1e-6);
  line29PF->setBaseVoltage(345000);
  line29PF->connect({node19PF, node21PF});
  auto line30PF = SP::Ph1::PiLine::make("line30");
  line30PF->setParameters(6.7844250000000006, 0.19732726147409213,
                          2.2932218223280864e-06, 1e-6);
  line30PF->setBaseVoltage(345000);
  line30PF->connect({node19PF, node22PF});
  auto line31PF = SP::Ph1::PiLine::make("line31");
  line31PF->setParameters(1.66635, 0.047674266372140665, 5.5491956633595096e-07,
                          1e-6);
  line31PF->setBaseVoltage(345000);
  line31PF->connect({node21PF, node22PF});
  auto line32PF = SP::Ph1::PiLine::make("line32");
  line32PF->setParameters(1.5473249999999998, 0.0672491307103706,
                          4.9341040958546014e-07, 1e-6);
  line32PF->setBaseVoltage(345000);
  line32PF->connect({node23PF, node34PF});
  auto line33PF = SP::Ph1::PiLine::make("line33");
  line33PF->setParameters(1.3092750000000002, 0.041991241241686801,
                          4.7647310555271617e-07, 1e-6);
  line33PF->setBaseVoltage(345000);
  line33PF->connect({node23PF, node10PF});
  auto line34PF = SP::Ph1::PiLine::make("line34");
  line34PF->setParameters(0.95220000000000005, 0.040412623149894071,
                          2.9907713173608288e-07, 1e-6);
  line34PF->setBaseVoltage(345000);
  line34PF->connect({node34PF, node35PF});
  auto line35PF = SP::Ph1::PiLine::make("line35");
  line35PF->setParameters(0.95220000000000005, 0.040728346768252613,
                          3.0799150227963225e-07, 1e-6);
  line35PF->setBaseVoltage(345000);
  line35PF->connect({node34PF, node6PF});
  auto transformer1PF = SP::Ph1::Transformer::make(
      "transformer1", "transformer1", Logger::Level::off, true);
  transformer1PF->setParameters(345000, 345000, 100000000, 1, 0,
                                1.9999999999999999e-07, 0.078930904589636849);
  transformer1PF->setBaseVoltage(345000);
  transformer1PF->connect({node36PF, node25PF});
  auto transformer2PF = SP::Ph1::Transformer::make(
      "transformer2", "transformer2", Logger::Level::off, true);
  transformer2PF->setParameters(345000, 345000, 100000000, 1, 0,
                                1.9999999999999999e-07, 0.06314472367170948);
  transformer2PF->setBaseVoltage(345000);
  transformer2PF->connect({node2PF, node26PF});
  auto transformer3PF = SP::Ph1::Transformer::make(
      "transformer3", "transformer3", Logger::Level::off, true);
  transformer3PF->setParameters(345000, 345000, 100000000, 1, 0,
                                1.9044000000000001, 0.13733977398596811);
  transformer3PF->setBaseVoltage(345000);
  transformer3PF->connect({node4PF, node3PF});
  auto transformer4PF = SP::Ph1::Transformer::make(
      "transformer4", "transformer4", Logger::Level::off, true);
  transformer4PF->setParameters(345000, 345000, 100000000, 1, 0,
                                1.9044000000000001, 0.13733977398596811);
  transformer4PF->setBaseVoltage(345000);
  transformer4PF->connect({node4PF, node5PF});
  auto transformer5PF = SP::Ph1::Transformer::make(
      "transformer5", "transformer5", Logger::Level::off, true);
  transformer5PF->setParameters(345000, 345000, 100000000, 1, 0, 0.833175,
                                0.043569859333479545);
  transformer5PF->setBaseVoltage(345000);
  transformer5PF->connect({node11PF, node13PF});
  auto transformer6PF = SP::Ph1::Transformer::make(
      "transformer6", "transformer6", Logger::Level::off, true);
  transformer6PF->setParameters(345000, 345000, 100000000, 1, 0, 0.833175,
                                0.044832753806913733);
  transformer6PF->setBaseVoltage(345000);
  transformer6PF->connect({node11PF, node27PF});
  auto transformer7PF = SP::Ph1::Transformer::make(
      "transformer7", "transformer7", Logger::Level::off, true);
  transformer7PF->setParameters(345000, 345000, 100000000, 1, 0,
                                1.0712249999999999, 0.056830251304538532);
  transformer7PF->setBaseVoltage(345000);
  transformer7PF->connect({node13PF, node28PF});
  auto transformer8PF = SP::Ph1::Transformer::make(
      "transformer8", "transformer8", Logger::Level::off, true);
  transformer8PF->setParameters(345000, 345000, 100000000, 1, 0,
                                1.9999999999999999e-07, 0.045148477425272282);
  transformer8PF->setBaseVoltage(345000);
  transformer8PF->connect({node15PF, node29PF});
  auto transformer9PF = SP::Ph1::Transformer::make(
      "transformer9", "transformer9", Logger::Level::off, true);
  transformer9PF->setParameters(345000, 345000, 100000000, 1, 0,
                                0.71414999999999995, 0.073247879459182999);
  transformer9PF->setBaseVoltage(345000);
  transformer9PF->connect({node18PF, node31PF});
  auto transformer10PF = SP::Ph1::Transformer::make(
      "transformer10", "transformer10", Logger::Level::off, true);
  transformer10PF->setParameters(345000, 345000, 100000000, 1, 0,
                                 0.95220000000000005, 0.049252884463933388);
  transformer10PF->setBaseVoltage(345000);
  transformer10PF->connect({node22PF, node32PF});
  auto transformer11PF = SP::Ph1::Transformer::make(
      "transformer11", "transformer11", Logger::Level::off, true);
  transformer11PF->setParameters(345000, 345000, 100000000, 1, 0,
                                 1.9999999999999999e-07, 0.057145974922897087);
  transformer11PF->setBaseVoltage(345000);
  transformer11PF->connect({node12PF, node24PF});
  auto load1PF = SP::Ph1::Load::make("load1");
  load1PF->setParameters(97600000, 44200000, 345000);
  load1PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load1PF->connect({node1PF});
  auto load2PF = SP::Ph1::Load::make("load2");
  load2PF->setParameters(8530000, 88000000, 345000);
  load2PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load2PF->connect({node4PF});
  auto load3PF = SP::Ph1::Load::make("load3");
  load3PF->setParameters(320000000, 153000000, 345000);
  load3PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load3PF->connect({node7PF});
  auto load4PF = SP::Ph1::Load::make("load4");
  load4PF->setParameters(329000000, 32299999.999999996, 345000);
  load4PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load4PF->connect({node8PF});
  auto load5PF = SP::Ph1::Load::make("load5");
  load5PF->setParameters(158000000, 30000000, 345000);
  load5PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load5PF->connect({node10PF});
  auto load6PF = SP::Ph1::Load::make("load6");
  load6PF->setParameters(680000000, 103000000, 345000);
  load6PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load6PF->connect({node13PF});
  auto load7PF = SP::Ph1::Load::make("load7");
  load7PF->setParameters(274000000, 115000000, 345000);
  load7PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load7PF->connect({node14PF});
  auto load8PF = SP::Ph1::Load::make("load8");
  load8PF->setParameters(247500000, 84600000, 345000);
  load8PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load8PF->connect({node16PF});
  auto load9PF = SP::Ph1::Load::make("load9");
  load9PF->setParameters(308600000, -92200000, 345000);
  load9PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load9PF->connect({node17PF});
  auto load10PF = SP::Ph1::Load::make("load10");
  load10PF->setParameters(224000000, 47200000, 345000);
  load10PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load10PF->connect({node18PF});
  auto load11PF = SP::Ph1::Load::make("load11");
  load11PF->setParameters(139000000, 17000000, 345000);
  load11PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load11PF->connect({node19PF});
  auto load12PF = SP::Ph1::Load::make("load12");
  load12PF->setParameters(281000000, 75500000, 345000);
  load12PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load12PF->connect({node20PF});
  auto load13PF = SP::Ph1::Load::make("load13");
  load13PF->setParameters(206000000, 27600000, 345000);
  load13PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load13PF->connect({node21PF});
  auto load14PF = SP::Ph1::Load::make("load14");
  load14PF->setParameters(283500000, 26900000, 345000);
  load14PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load14PF->connect({node22PF});
  auto load15PF = SP::Ph1::Load::make("load15");
  load15PF->setParameters(322000000, 2400000, 345000);
  load15PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load15PF->connect({node23PF});
  auto load16PF = SP::Ph1::Load::make("load16");
  load16PF->setParameters(9200000, 4600000, 345000);
  load16PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load16PF->connect({node25PF});
  auto load17PF = SP::Ph1::Load::make("load17");
  load17PF->setParameters(1104000000, 250000000, 345000);
  load17PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load17PF->connect({node33PF});
  auto load18PF = SP::Ph1::Load::make("load18");
  load18PF->setParameters(500000000, 184000000, 345000);
  load18PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load18PF->connect({node34PF});
  auto load19PF = SP::Ph1::Load::make("load19");
  load19PF->setParameters(233800000, 84000000, 345000);
  load19PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load19PF->connect({node37PF});
  auto load20PF = SP::Ph1::Load::make("load20");
  load20PF->setParameters(522000000, 176600000, 345000);
  load20PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load20PF->connect({node38PF});
  auto load21PF = SP::Ph1::Load::make("load21");
  load21PF->setParameters(6500000, -66600000, 345000);
  load21PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load21PF->connect({node39PF});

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
  componentsPF.push_back(line10PF);
  componentsPF.push_back(line11PF);
  componentsPF.push_back(line12PF);
  componentsPF.push_back(line13PF);
  componentsPF.push_back(line14PF);
  componentsPF.push_back(line15PF);
  componentsPF.push_back(line16PF);
  componentsPF.push_back(line17PF);
  componentsPF.push_back(line18PF);
  componentsPF.push_back(line19PF);
  componentsPF.push_back(line20PF);
  componentsPF.push_back(line21PF);
  componentsPF.push_back(line22PF);
  componentsPF.push_back(line23PF);
  componentsPF.push_back(line24PF);
  componentsPF.push_back(line25PF);
  componentsPF.push_back(line26PF);
  componentsPF.push_back(line27PF);
  componentsPF.push_back(line28PF);
  componentsPF.push_back(line29PF);
  componentsPF.push_back(line30PF);
  componentsPF.push_back(line31PF);
  componentsPF.push_back(line32PF);
  componentsPF.push_back(line33PF);
  componentsPF.push_back(line34PF);
  componentsPF.push_back(line35PF);
  componentsPF.push_back(transformer1PF);
  componentsPF.push_back(transformer2PF);
  componentsPF.push_back(transformer3PF);
  componentsPF.push_back(transformer4PF);
  componentsPF.push_back(transformer5PF);
  componentsPF.push_back(transformer6PF);
  componentsPF.push_back(transformer7PF);
  componentsPF.push_back(transformer8PF);
  componentsPF.push_back(transformer9PF);
  componentsPF.push_back(transformer10PF);
  componentsPF.push_back(transformer11PF);
  componentsPF.push_back(load1PF);
  componentsPF.push_back(load2PF);
  componentsPF.push_back(load3PF);
  componentsPF.push_back(load4PF);
  componentsPF.push_back(load5PF);
  componentsPF.push_back(load6PF);
  componentsPF.push_back(load7PF);
  componentsPF.push_back(load8PF);
  componentsPF.push_back(load9PF);
  componentsPF.push_back(load10PF);
  componentsPF.push_back(load11PF);
  componentsPF.push_back(load12PF);
  componentsPF.push_back(load13PF);
  componentsPF.push_back(load14PF);
  componentsPF.push_back(load15PF);
  componentsPF.push_back(load16PF);
  componentsPF.push_back(load17PF);
  componentsPF.push_back(load18PF);
  componentsPF.push_back(load19PF);
  componentsPF.push_back(load20PF);
  componentsPF.push_back(load21PF);
  componentsPF.push_back(generator1PF);
  componentsPF.push_back(generator2PF);
  componentsPF.push_back(generator3PF);
  componentsPF.push_back(generator4PF);
  componentsPF.push_back(generator5PF);
  componentsPF.push_back(generator6PF);
  componentsPF.push_back(generator7PF);
  componentsPF.push_back(generator8PF);
  componentsPF.push_back(generator9PF);
  auto systemPF = SystemTopology(
      frequency,
      SystemNodeList{node1PF,  node2PF,  node3PF,  node4PF,  node5PF,  node6PF,
                     node7PF,  node8PF,  node9PF,  node10PF, node11PF, node12PF,
                     node13PF, node14PF, node15PF, node16PF, node17PF, node18PF,
                     node19PF, node20PF, node21PF, node22PF, node23PF, node24PF,
                     node25PF, node26PF, node27PF, node28PF, node29PF, node30PF,
                     node31PF, node32PF, node33PF, node34PF, node35PF, node36PF,
                     node37PF, node38PF, node39PF},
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
  const Complex node10Phasor = node10PF->voltage()(0, 0);
  auto node10EMT = EMT::SimNode::make(
      "node10", PhaseType::ABC,
      std::vector<Complex>{node10Phasor, node10Phasor * SHIFT_TO_PHASE_B,
                           node10Phasor * SHIFT_TO_PHASE_C});
  const Complex node11Phasor = node11PF->voltage()(0, 0);
  auto node11EMT = EMT::SimNode::make(
      "node11", PhaseType::ABC,
      std::vector<Complex>{node11Phasor, node11Phasor * SHIFT_TO_PHASE_B,
                           node11Phasor * SHIFT_TO_PHASE_C});
  const Complex node12Phasor = node12PF->voltage()(0, 0);
  auto node12EMT = EMT::SimNode::make(
      "node12", PhaseType::ABC,
      std::vector<Complex>{node12Phasor, node12Phasor * SHIFT_TO_PHASE_B,
                           node12Phasor * SHIFT_TO_PHASE_C});
  const Complex node13Phasor = node13PF->voltage()(0, 0);
  auto node13EMT = EMT::SimNode::make(
      "node13", PhaseType::ABC,
      std::vector<Complex>{node13Phasor, node13Phasor * SHIFT_TO_PHASE_B,
                           node13Phasor * SHIFT_TO_PHASE_C});
  const Complex node14Phasor = node14PF->voltage()(0, 0);
  auto node14EMT = EMT::SimNode::make(
      "node14", PhaseType::ABC,
      std::vector<Complex>{node14Phasor, node14Phasor * SHIFT_TO_PHASE_B,
                           node14Phasor * SHIFT_TO_PHASE_C});
  const Complex node15Phasor = node15PF->voltage()(0, 0);
  auto node15EMT = EMT::SimNode::make(
      "node15", PhaseType::ABC,
      std::vector<Complex>{node15Phasor, node15Phasor * SHIFT_TO_PHASE_B,
                           node15Phasor * SHIFT_TO_PHASE_C});
  const Complex node16Phasor = node16PF->voltage()(0, 0);
  auto node16EMT = EMT::SimNode::make(
      "node16", PhaseType::ABC,
      std::vector<Complex>{node16Phasor, node16Phasor * SHIFT_TO_PHASE_B,
                           node16Phasor * SHIFT_TO_PHASE_C});
  const Complex node17Phasor = node17PF->voltage()(0, 0);
  auto node17EMT = EMT::SimNode::make(
      "node17", PhaseType::ABC,
      std::vector<Complex>{node17Phasor, node17Phasor * SHIFT_TO_PHASE_B,
                           node17Phasor * SHIFT_TO_PHASE_C});
  const Complex node18Phasor = node18PF->voltage()(0, 0);
  auto node18EMT = EMT::SimNode::make(
      "node18", PhaseType::ABC,
      std::vector<Complex>{node18Phasor, node18Phasor * SHIFT_TO_PHASE_B,
                           node18Phasor * SHIFT_TO_PHASE_C});
  const Complex node19Phasor = node19PF->voltage()(0, 0);
  auto node19EMT = EMT::SimNode::make(
      "node19", PhaseType::ABC,
      std::vector<Complex>{node19Phasor, node19Phasor * SHIFT_TO_PHASE_B,
                           node19Phasor * SHIFT_TO_PHASE_C});
  const Complex node20Phasor = node20PF->voltage()(0, 0);
  auto node20EMT = EMT::SimNode::make(
      "node20", PhaseType::ABC,
      std::vector<Complex>{node20Phasor, node20Phasor * SHIFT_TO_PHASE_B,
                           node20Phasor * SHIFT_TO_PHASE_C});
  const Complex node21Phasor = node21PF->voltage()(0, 0);
  auto node21EMT = EMT::SimNode::make(
      "node21", PhaseType::ABC,
      std::vector<Complex>{node21Phasor, node21Phasor * SHIFT_TO_PHASE_B,
                           node21Phasor * SHIFT_TO_PHASE_C});
  const Complex node22Phasor = node22PF->voltage()(0, 0);
  auto node22EMT = EMT::SimNode::make(
      "node22", PhaseType::ABC,
      std::vector<Complex>{node22Phasor, node22Phasor * SHIFT_TO_PHASE_B,
                           node22Phasor * SHIFT_TO_PHASE_C});
  const Complex node23Phasor = node23PF->voltage()(0, 0);
  auto node23EMT = EMT::SimNode::make(
      "node23", PhaseType::ABC,
      std::vector<Complex>{node23Phasor, node23Phasor * SHIFT_TO_PHASE_B,
                           node23Phasor * SHIFT_TO_PHASE_C});
  const Complex node24Phasor = node24PF->voltage()(0, 0);
  auto node24EMT = EMT::SimNode::make(
      "node24", PhaseType::ABC,
      std::vector<Complex>{node24Phasor, node24Phasor * SHIFT_TO_PHASE_B,
                           node24Phasor * SHIFT_TO_PHASE_C});
  const Complex node25Phasor = node25PF->voltage()(0, 0);
  auto node25EMT = EMT::SimNode::make(
      "node25", PhaseType::ABC,
      std::vector<Complex>{node25Phasor, node25Phasor * SHIFT_TO_PHASE_B,
                           node25Phasor * SHIFT_TO_PHASE_C});
  const Complex node26Phasor = node26PF->voltage()(0, 0);
  auto node26EMT = EMT::SimNode::make(
      "node26", PhaseType::ABC,
      std::vector<Complex>{node26Phasor, node26Phasor * SHIFT_TO_PHASE_B,
                           node26Phasor * SHIFT_TO_PHASE_C});
  const Complex node27Phasor = node27PF->voltage()(0, 0);
  auto node27EMT = EMT::SimNode::make(
      "node27", PhaseType::ABC,
      std::vector<Complex>{node27Phasor, node27Phasor * SHIFT_TO_PHASE_B,
                           node27Phasor * SHIFT_TO_PHASE_C});
  const Complex node28Phasor = node28PF->voltage()(0, 0);
  auto node28EMT = EMT::SimNode::make(
      "node28", PhaseType::ABC,
      std::vector<Complex>{node28Phasor, node28Phasor * SHIFT_TO_PHASE_B,
                           node28Phasor * SHIFT_TO_PHASE_C});
  const Complex node29Phasor = node29PF->voltage()(0, 0);
  auto node29EMT = EMT::SimNode::make(
      "node29", PhaseType::ABC,
      std::vector<Complex>{node29Phasor, node29Phasor * SHIFT_TO_PHASE_B,
                           node29Phasor * SHIFT_TO_PHASE_C});
  const Complex node30Phasor = node30PF->voltage()(0, 0);
  auto node30EMT = EMT::SimNode::make(
      "node30", PhaseType::ABC,
      std::vector<Complex>{node30Phasor, node30Phasor * SHIFT_TO_PHASE_B,
                           node30Phasor * SHIFT_TO_PHASE_C});
  const Complex node31Phasor = node31PF->voltage()(0, 0);
  auto node31EMT = EMT::SimNode::make(
      "node31", PhaseType::ABC,
      std::vector<Complex>{node31Phasor, node31Phasor * SHIFT_TO_PHASE_B,
                           node31Phasor * SHIFT_TO_PHASE_C});
  const Complex node32Phasor = node32PF->voltage()(0, 0);
  auto node32EMT = EMT::SimNode::make(
      "node32", PhaseType::ABC,
      std::vector<Complex>{node32Phasor, node32Phasor * SHIFT_TO_PHASE_B,
                           node32Phasor * SHIFT_TO_PHASE_C});
  const Complex node33Phasor = node33PF->voltage()(0, 0);
  auto node33EMT = EMT::SimNode::make(
      "node33", PhaseType::ABC,
      std::vector<Complex>{node33Phasor, node33Phasor * SHIFT_TO_PHASE_B,
                           node33Phasor * SHIFT_TO_PHASE_C});
  const Complex node34Phasor = node34PF->voltage()(0, 0);
  auto node34EMT = EMT::SimNode::make(
      "node34", PhaseType::ABC,
      std::vector<Complex>{node34Phasor, node34Phasor * SHIFT_TO_PHASE_B,
                           node34Phasor * SHIFT_TO_PHASE_C});
  const Complex node35Phasor = node35PF->voltage()(0, 0);
  auto node35EMT = EMT::SimNode::make(
      "node35", PhaseType::ABC,
      std::vector<Complex>{node35Phasor, node35Phasor * SHIFT_TO_PHASE_B,
                           node35Phasor * SHIFT_TO_PHASE_C});
  const Complex node36Phasor = node36PF->voltage()(0, 0);
  auto node36EMT = EMT::SimNode::make(
      "node36", PhaseType::ABC,
      std::vector<Complex>{node36Phasor, node36Phasor * SHIFT_TO_PHASE_B,
                           node36Phasor * SHIFT_TO_PHASE_C});
  const Complex node37Phasor = node37PF->voltage()(0, 0);
  auto node37EMT = EMT::SimNode::make(
      "node37", PhaseType::ABC,
      std::vector<Complex>{node37Phasor, node37Phasor * SHIFT_TO_PHASE_B,
                           node37Phasor * SHIFT_TO_PHASE_C});
  const Complex node38Phasor = node38PF->voltage()(0, 0);
  auto node38EMT = EMT::SimNode::make(
      "node38", PhaseType::ABC,
      std::vector<Complex>{node38Phasor, node38Phasor * SHIFT_TO_PHASE_B,
                           node38Phasor * SHIFT_TO_PHASE_C});
  const Complex node39Phasor = node39PF->voltage()(0, 0);
  auto node39EMT = EMT::SimNode::make(
      "node39", PhaseType::ABC,
      std::vector<Complex>{node39Phasor, node39Phasor * SHIFT_TO_PHASE_B,
                           node39Phasor * SHIFT_TO_PHASE_C});

  auto sourceEMT = EMT::Ph3::NetworkInjection::make("source1");
  sourceEMT->setParameters(sourceVoltage, frequency);
  sourceEMT->connect({node25EMT});
  auto generator1EMT = EMT::Ph3::SynchronGeneratorIdeal::make("generator1");
  generator1EMT->connect({node24EMT});
  auto generator2EMT = EMT::Ph3::SynchronGeneratorIdeal::make("generator2");
  generator2EMT->connect({node33EMT});
  auto generator3EMT = EMT::Ph3::SynchronGeneratorIdeal::make("generator3");
  generator3EMT->connect({node26EMT});
  auto generator4EMT = EMT::Ph3::SynchronGeneratorIdeal::make("generator4");
  generator4EMT->connect({node27EMT});
  auto generator5EMT = EMT::Ph3::SynchronGeneratorIdeal::make("generator5");
  generator5EMT->connect({node28EMT});
  auto generator6EMT = EMT::Ph3::SynchronGeneratorIdeal::make("generator6");
  generator6EMT->connect({node29EMT});
  auto generator7EMT = EMT::Ph3::SynchronGeneratorIdeal::make("generator7");
  generator7EMT->connect({node30EMT});
  auto generator8EMT = EMT::Ph3::SynchronGeneratorIdeal::make("generator8");
  generator8EMT->connect({node31EMT});
  auto generator9EMT = EMT::Ph3::SynchronGeneratorIdeal::make("generator9");
  generator9EMT->connect({node32EMT});
  auto line1EMT = EMT::Ph3::PiLine::make("line1");
  line1EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(4.1658749999999998),
      Math::singlePhaseParameterToThreePhase(0.129762407145363),
      Math::singlePhaseParameterToThreePhase(1.557117674694494e-06));
  line1EMT->connect({node1EMT, node12EMT});
  auto line2EMT = EMT::Ph3::PiLine::make("line2");
  line2EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(0.23805000000000001),
      Math::singlePhaseParameterToThreePhase(0.008208814077322232),
      Math::singlePhaseParameterToThreePhase(9.6720920397511143e-08));
  line2EMT->connect({node35EMT, node36EMT});
  auto line3EMT = EMT::Ph3::PiLine::make("line3");
  line3EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(0.95220000000000005),
      Math::singlePhaseParameterToThreePhase(0.035361045256157311),
      Math::singlePhaseParameterToThreePhase(3.2894027305697341e-07));
  line3EMT->connect({node35EMT, node38EMT});
  auto line4EMT = EMT::Ph3::PiLine::make("line4");
  line4EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(0.71414999999999995),
      Math::singlePhaseParameterToThreePhase(0.029046572888986363),
      Math::singlePhaseParameterToThreePhase(2.5183096785527094e-07));
  line4EMT->connect({node36EMT, node37EMT});
  auto line5EMT = EMT::Ph3::PiLine::make("line5");
  line5EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(0.833175),
      Math::singlePhaseParameterToThreePhase(0.025889336705400893),
      Math::singlePhaseParameterToThreePhase(3.0955151712475341e-07));
  line5EMT->connect({node36EMT, node3EMT});
  auto line6EMT = EMT::Ph3::PiLine::make("line6");
  line6EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(0.47610000000000002),
      Math::singlePhaseParameterToThreePhase(0.014523286444493182),
      Math::singlePhaseParameterToThreePhase(1.7383022559921359e-07));
  line6EMT->connect({node37EMT, node38EMT});
  auto line7EMT = EMT::Ph3::PiLine::make("line7");
  line7EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(2.7375750000000001),
      Math::singlePhaseParameterToThreePhase(0.11460767346415271),
      Math::singlePhaseParameterToThreePhase(8.4775663869154935e-07));
  line7EMT->connect({node38EMT, node39EMT});
  auto line8EMT = EMT::Ph3::PiLine::make("line8");
  line8EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(1.19025),
      Math::singlePhaseParameterToThreePhase(0.078930904589636849),
      Math::singlePhaseParameterToThreePhase(2.6743111630648242e-06));
  line8EMT->connect({node39EMT, node33EMT});
  auto line9EMT = EMT::Ph3::PiLine::make("line9");
  line9EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(0.47610000000000002),
      Math::singlePhaseParameterToThreePhase(0.013576115589417539),
      Math::singlePhaseParameterToThreePhase(1.6246440315618811e-07));
  line9EMT->connect({node2EMT, node3EMT});
  auto line10EMT = EMT::Ph3::PiLine::make("line10");
  line10EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(0.47610000000000002),
      Math::singlePhaseParameterToThreePhase(0.013576115589417539),
      Math::singlePhaseParameterToThreePhase(1.6246440315618811e-07));
  line10EMT->connect({node2EMT, node5EMT});
  auto line11EMT = EMT::Ph3::PiLine::make("line11");
  line11EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(1.19025),
      Math::singlePhaseParameterToThreePhase(0.078930904589636849),
      Math::singlePhaseParameterToThreePhase(1.6714444769155151e-06));
  line11EMT->connect({node1EMT, node33EMT});
  auto line12EMT = EMT::Ph3::PiLine::make("line12");
  line12EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(1.0712249999999999),
      Math::singlePhaseParameterToThreePhase(0.031888085454213282),
      Math::singlePhaseParameterToThreePhase(3.8398651116339105e-07));
  line12EMT->connect({node5EMT, node6EMT});
  auto line13EMT = EMT::Ph3::PiLine::make("line13");
  line13EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(2.1424499999999997),
      Math::singlePhaseParameterToThreePhase(0.068512025183804781),
      Math::singlePhaseParameterToThreePhase(8.1566490473477148e-07));
  line13EMT->connect({node6EMT, node7EMT});
  auto line14EMT = EMT::Ph3::PiLine::make("line14");
  line14EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(1.0712249999999999),
      Math::singlePhaseParameterToThreePhase(0.029678020125703457),
      Math::singlePhaseParameterToThreePhase(3.8108934073673747e-07));
  line14EMT->connect({node7EMT, node8EMT});
  auto line15EMT = EMT::Ph3::PiLine::make("line15");
  line15EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(0.833175),
      Math::singlePhaseParameterToThreePhase(0.02809940203391072),
      Math::singlePhaseParameterToThreePhase(2.9907713173608288e-07));
  line15EMT->connect({node8EMT, node9EMT});
  auto line16EMT = EMT::Ph3::PiLine::make("line16");
  line16EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(1.9044000000000001),
      Math::singlePhaseParameterToThreePhase(0.061566105579916743),
      Math::singlePhaseParameterToThreePhase(6.7749216130975541e-07));
  line16EMT->connect({node8EMT, node11EMT});
  auto line17EMT = EMT::Ph3::PiLine::make("line17");
  line17EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(0.95220000000000005),
      Math::singlePhaseParameterToThreePhase(0.042622688478403899),
      Math::singlePhaseParameterToThreePhase(5.6784540362409773e-07));
  line17EMT->connect({node8EMT, node14EMT});
  auto line18EMT = EMT::Ph3::PiLine::make("line18");
  line18EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(0.35707499999999998),
      Math::singlePhaseParameterToThreePhase(0.018627693483154299),
      Math::singlePhaseParameterToThreePhase(1.5154429924034006e-07));
  line18EMT->connect({node8EMT, node17EMT});
  auto line19EMT = EMT::Ph3::PiLine::make("line19");
  line19EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(1.5473249999999998),
      Math::singlePhaseParameterToThreePhase(0.047674266372140665),
      Math::singlePhaseParameterToThreePhase(5.7319402595022729e-07));
  line19EMT->connect({node12EMT, node23EMT});
  auto line20EMT = EMT::Ph3::PiLine::make("line20");
  line20EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(0.833175),
      Math::singlePhaseParameterToThreePhase(0.025889336705400893),
      Math::singlePhaseParameterToThreePhase(2.9395136867354191e-07));
  line20EMT->connect({node9EMT, node10EMT});
  auto line21EMT = EMT::Ph3::PiLine::make("line21");
  line21EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(1.5473249999999998),
      Math::singlePhaseParameterToThreePhase(0.054620185976028697),
      Math::singlePhaseParameterToThreePhase(7.1671539170137291e-07));
  line21EMT->connect({node9EMT, node20EMT});
  auto line22EMT = EMT::Ph3::PiLine::make("line22");
  line22EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(0.95220000000000005),
      Math::singlePhaseParameterToThreePhase(0.044201306570196636),
      Math::singlePhaseParameterToThreePhase(5.7163401110510618e-07));
  line22EMT->connect({node14EMT, node15EMT});
  auto line23EMT = EMT::Ph3::PiLine::make("line23");
  line23EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(0.71414999999999995),
      Math::singlePhaseParameterToThreePhase(0.030309467362420548),
      Math::singlePhaseParameterToThreePhase(4.1139820058480544e-07));
  line23EMT->connect({node15EMT, node16EMT});
  auto line24EMT = EMT::Ph3::PiLine::make("line24");
  line24EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(2.6185500000000004),
      Math::singlePhaseParameterToThreePhase(0.1105032664254916),
      Math::singlePhaseParameterToThreePhase(8.0452194155533466e-07));
  line24EMT->connect({node16EMT, node17EMT});
  auto line25EMT = EMT::Ph3::PiLine::make("line25");
  line25EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(0.59512500000000002),
      Math::singlePhaseParameterToThreePhase(0.085876824193524895),
      Math::singlePhaseParameterToThreePhase(9.9999999999999998e-13));
  line25EMT->connect({node16EMT, node30EMT});
  auto line26EMT = EMT::Ph3::PiLine::make("line26");
  line26EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(8.3317499999999995),
      Math::singlePhaseParameterToThreePhase(0.027152231178835078),
      Math::singlePhaseParameterToThreePhase(3.2537452483955355e-07));
  line26EMT->connect({node12EMT, node18EMT});
  auto line27EMT = EMT::Ph3::PiLine::make("line27");
  line27EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(3.8088000000000002),
      Math::singlePhaseParameterToThreePhase(0.10197872872981081),
      Math::singlePhaseParameterToThreePhase(1.1833826896561847e-06));
  line27EMT->connect({node18EMT, node19EMT});
  auto line28EMT = EMT::Ph3::PiLine::make("line28");
  line28EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(1.66635),
      Math::singlePhaseParameterToThreePhase(0.04641137189870647),
      Math::singlePhaseParameterToThreePhase(5.339707955586099e-07));
  line28EMT->connect({node19EMT, node20EMT});
  auto line29EMT = EMT::Ph3::PiLine::make("line29");
  line29EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(5.1180750000000002),
      Math::singlePhaseParameterToThreePhase(0.14965299510195146),
      Math::singlePhaseParameterToThreePhase(1.7387479745193133e-06));
  line29EMT->connect({node19EMT, node21EMT});
  auto line30EMT = EMT::Ph3::PiLine::make("line30");
  line30EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(6.7844250000000006),
      Math::singlePhaseParameterToThreePhase(0.19732726147409213),
      Math::singlePhaseParameterToThreePhase(2.2932218223280864e-06));
  line30EMT->connect({node19EMT, node22EMT});
  auto line31EMT = EMT::Ph3::PiLine::make("line31");
  line31EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(1.66635),
      Math::singlePhaseParameterToThreePhase(0.047674266372140665),
      Math::singlePhaseParameterToThreePhase(5.5491956633595096e-07));
  line31EMT->connect({node21EMT, node22EMT});
  auto line32EMT = EMT::Ph3::PiLine::make("line32");
  line32EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(1.5473249999999998),
      Math::singlePhaseParameterToThreePhase(0.0672491307103706),
      Math::singlePhaseParameterToThreePhase(4.9341040958546014e-07));
  line32EMT->connect({node23EMT, node34EMT});
  auto line33EMT = EMT::Ph3::PiLine::make("line33");
  line33EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(1.3092750000000002),
      Math::singlePhaseParameterToThreePhase(0.041991241241686801),
      Math::singlePhaseParameterToThreePhase(4.7647310555271617e-07));
  line33EMT->connect({node23EMT, node10EMT});
  auto line34EMT = EMT::Ph3::PiLine::make("line34");
  line34EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(0.95220000000000005),
      Math::singlePhaseParameterToThreePhase(0.040412623149894071),
      Math::singlePhaseParameterToThreePhase(2.9907713173608288e-07));
  line34EMT->connect({node34EMT, node35EMT});
  auto line35EMT = EMT::Ph3::PiLine::make("line35");
  line35EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(0.95220000000000005),
      Math::singlePhaseParameterToThreePhase(0.040728346768252613),
      Math::singlePhaseParameterToThreePhase(3.0799150227963225e-07));
  line35EMT->connect({node34EMT, node6EMT});
  auto transformer1EMT = EMT::Ph3::Transformer::make(
      "transformer1", "transformer1", Logger::Level::off, true);
  transformer1EMT->setParameters(
      345000, 345000, 100000000, 1, 0,
      Math::singlePhaseParameterToThreePhase(1.9999999999999999e-07),
      Math::singlePhaseParameterToThreePhase(0.078930904589636849));
  transformer1EMT->connect({node36EMT, node25EMT});
  auto transformer2EMT = EMT::Ph3::Transformer::make(
      "transformer2", "transformer2", Logger::Level::off, true);
  transformer2EMT->setParameters(
      345000, 345000, 100000000, 1, 0,
      Math::singlePhaseParameterToThreePhase(1.9999999999999999e-07),
      Math::singlePhaseParameterToThreePhase(0.06314472367170948));
  transformer2EMT->connect({node2EMT, node26EMT});
  auto transformer3EMT = EMT::Ph3::Transformer::make(
      "transformer3", "transformer3", Logger::Level::off, true);
  transformer3EMT->setParameters(
      345000, 345000, 100000000, 1, 0,
      Math::singlePhaseParameterToThreePhase(1.9044000000000001),
      Math::singlePhaseParameterToThreePhase(0.13733977398596811));
  transformer3EMT->connect({node4EMT, node3EMT});
  auto transformer4EMT = EMT::Ph3::Transformer::make(
      "transformer4", "transformer4", Logger::Level::off, true);
  transformer4EMT->setParameters(
      345000, 345000, 100000000, 1, 0,
      Math::singlePhaseParameterToThreePhase(1.9044000000000001),
      Math::singlePhaseParameterToThreePhase(0.13733977398596811));
  transformer4EMT->connect({node4EMT, node5EMT});
  auto transformer5EMT = EMT::Ph3::Transformer::make(
      "transformer5", "transformer5", Logger::Level::off, true);
  transformer5EMT->setParameters(
      345000, 345000, 100000000, 1, 0,
      Math::singlePhaseParameterToThreePhase(0.833175),
      Math::singlePhaseParameterToThreePhase(0.043569859333479545));
  transformer5EMT->connect({node11EMT, node13EMT});
  auto transformer6EMT = EMT::Ph3::Transformer::make(
      "transformer6", "transformer6", Logger::Level::off, true);
  transformer6EMT->setParameters(
      345000, 345000, 100000000, 1, 0,
      Math::singlePhaseParameterToThreePhase(0.833175),
      Math::singlePhaseParameterToThreePhase(0.044832753806913733));
  transformer6EMT->connect({node11EMT, node27EMT});
  auto transformer7EMT = EMT::Ph3::Transformer::make(
      "transformer7", "transformer7", Logger::Level::off, true);
  transformer7EMT->setParameters(
      345000, 345000, 100000000, 1, 0,
      Math::singlePhaseParameterToThreePhase(1.0712249999999999),
      Math::singlePhaseParameterToThreePhase(0.056830251304538532));
  transformer7EMT->connect({node13EMT, node28EMT});
  auto transformer8EMT = EMT::Ph3::Transformer::make(
      "transformer8", "transformer8", Logger::Level::off, true);
  transformer8EMT->setParameters(
      345000, 345000, 100000000, 1, 0,
      Math::singlePhaseParameterToThreePhase(1.9999999999999999e-07),
      Math::singlePhaseParameterToThreePhase(0.045148477425272282));
  transformer8EMT->connect({node15EMT, node29EMT});
  auto transformer9EMT = EMT::Ph3::Transformer::make(
      "transformer9", "transformer9", Logger::Level::off, true);
  transformer9EMT->setParameters(
      345000, 345000, 100000000, 1, 0,
      Math::singlePhaseParameterToThreePhase(0.71414999999999995),
      Math::singlePhaseParameterToThreePhase(0.073247879459182999));
  transformer9EMT->connect({node18EMT, node31EMT});
  auto transformer10EMT = EMT::Ph3::Transformer::make(
      "transformer10", "transformer10", Logger::Level::off, true);
  transformer10EMT->setParameters(
      345000, 345000, 100000000, 1, 0,
      Math::singlePhaseParameterToThreePhase(0.95220000000000005),
      Math::singlePhaseParameterToThreePhase(0.049252884463933388));
  transformer10EMT->connect({node22EMT, node32EMT});
  auto transformer11EMT = EMT::Ph3::Transformer::make(
      "transformer11", "transformer11", Logger::Level::off, true);
  transformer11EMT->setParameters(
      345000, 345000, 100000000, 1, 0,
      Math::singlePhaseParameterToThreePhase(1.9999999999999999e-07),
      Math::singlePhaseParameterToThreePhase(0.057145974922897087));
  transformer11EMT->connect({node12EMT, node24EMT});
  auto load1EMT = EMT::Ph3::PQLoad::make("load1");
  load1EMT->setParameters(97600000, 44200000, nominalVoltage);
  load1EMT->connect({node1EMT});
  auto load2EMT = EMT::Ph3::PQLoad::make("load2");
  load2EMT->setParameters(8530000, 88000000, nominalVoltage);
  load2EMT->connect({node4EMT});
  auto load3EMT = EMT::Ph3::PQLoad::make("load3");
  load3EMT->setParameters(320000000, 153000000, nominalVoltage);
  load3EMT->connect({node7EMT});
  auto load4EMT = EMT::Ph3::PQLoad::make("load4");
  load4EMT->setParameters(329000000, 32299999.999999996, nominalVoltage);
  load4EMT->connect({node8EMT});
  auto load5EMT = EMT::Ph3::PQLoad::make("load5");
  load5EMT->setParameters(158000000, 30000000, nominalVoltage);
  load5EMT->connect({node10EMT});
  auto load6EMT = EMT::Ph3::PQLoad::make("load6");
  load6EMT->setParameters(680000000, 103000000, nominalVoltage);
  load6EMT->connect({node13EMT});
  auto load7EMT = EMT::Ph3::PQLoad::make("load7");
  load7EMT->setParameters(274000000, 115000000, nominalVoltage);
  load7EMT->connect({node14EMT});
  auto load8EMT = EMT::Ph3::PQLoad::make("load8");
  load8EMT->setParameters(247500000, 84600000, nominalVoltage);
  load8EMT->connect({node16EMT});
  auto load9EMT = EMT::Ph3::PQLoad::make("load9");
  load9EMT->setParameters(308600000, -92200000, nominalVoltage);
  load9EMT->connect({node17EMT});
  auto load10EMT = EMT::Ph3::PQLoad::make("load10");
  load10EMT->setParameters(224000000, 47200000, nominalVoltage);
  load10EMT->connect({node18EMT});
  auto load11EMT = EMT::Ph3::PQLoad::make("load11");
  load11EMT->setParameters(139000000, 17000000, nominalVoltage);
  load11EMT->connect({node19EMT});
  auto load12EMT = EMT::Ph3::PQLoad::make("load12");
  load12EMT->setParameters(281000000, 75500000, nominalVoltage);
  load12EMT->connect({node20EMT});
  auto load13EMT = EMT::Ph3::PQLoad::make("load13");
  load13EMT->setParameters(206000000, 27600000, nominalVoltage);
  load13EMT->connect({node21EMT});
  auto load14EMT = EMT::Ph3::PQLoad::make("load14");
  load14EMT->setParameters(283500000, 26900000, nominalVoltage);
  load14EMT->connect({node22EMT});
  auto load15EMT = EMT::Ph3::PQLoad::make("load15");
  load15EMT->setParameters(322000000, 2400000, nominalVoltage);
  load15EMT->connect({node23EMT});
  auto load16EMT = EMT::Ph3::PQLoad::make("load16");
  load16EMT->setParameters(9200000, 4600000, nominalVoltage);
  load16EMT->connect({node25EMT});
  auto load17EMT = EMT::Ph3::PQLoad::make("load17");
  load17EMT->setParameters(1104000000, 250000000, nominalVoltage);
  load17EMT->connect({node33EMT});
  auto load18EMT = EMT::Ph3::PQLoad::make("load18");
  load18EMT->setParameters(500000000, 184000000, nominalVoltage);
  load18EMT->connect({node34EMT});
  auto load19EMT = EMT::Ph3::PQLoad::make("load19");
  load19EMT->setParameters(233800000, 84000000, nominalVoltage);
  load19EMT->connect({node37EMT});
  auto load20EMT = EMT::Ph3::PQLoad::make("load20");
  load20EMT->setParameters(522000000, 176600000, nominalVoltage);
  load20EMT->connect({node38EMT});
  auto load21EMT = EMT::Ph3::PQLoad::make("load21");
  load21EMT->setParameters(6500000, -66600000, nominalVoltage);
  load21EMT->connect({node39EMT});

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
  componentsEMT.push_back(line10EMT);
  componentsEMT.push_back(line11EMT);
  componentsEMT.push_back(line12EMT);
  componentsEMT.push_back(line13EMT);
  componentsEMT.push_back(line14EMT);
  componentsEMT.push_back(line15EMT);
  componentsEMT.push_back(line16EMT);
  componentsEMT.push_back(line17EMT);
  componentsEMT.push_back(line18EMT);
  componentsEMT.push_back(line19EMT);
  componentsEMT.push_back(line20EMT);
  componentsEMT.push_back(line21EMT);
  componentsEMT.push_back(line22EMT);
  componentsEMT.push_back(line23EMT);
  componentsEMT.push_back(line24EMT);
  componentsEMT.push_back(line25EMT);
  componentsEMT.push_back(line26EMT);
  componentsEMT.push_back(line27EMT);
  componentsEMT.push_back(line28EMT);
  componentsEMT.push_back(line29EMT);
  componentsEMT.push_back(line30EMT);
  componentsEMT.push_back(line31EMT);
  componentsEMT.push_back(line32EMT);
  componentsEMT.push_back(line33EMT);
  componentsEMT.push_back(line34EMT);
  componentsEMT.push_back(line35EMT);
  componentsEMT.push_back(transformer1EMT);
  componentsEMT.push_back(transformer2EMT);
  componentsEMT.push_back(transformer3EMT);
  componentsEMT.push_back(transformer4EMT);
  componentsEMT.push_back(transformer5EMT);
  componentsEMT.push_back(transformer6EMT);
  componentsEMT.push_back(transformer7EMT);
  componentsEMT.push_back(transformer8EMT);
  componentsEMT.push_back(transformer9EMT);
  componentsEMT.push_back(transformer10EMT);
  componentsEMT.push_back(transformer11EMT);
  componentsEMT.push_back(load1EMT);
  componentsEMT.push_back(load2EMT);
  componentsEMT.push_back(load3EMT);
  componentsEMT.push_back(load4EMT);
  componentsEMT.push_back(load5EMT);
  componentsEMT.push_back(load6EMT);
  componentsEMT.push_back(load7EMT);
  componentsEMT.push_back(load8EMT);
  componentsEMT.push_back(load9EMT);
  componentsEMT.push_back(load10EMT);
  componentsEMT.push_back(load11EMT);
  componentsEMT.push_back(load12EMT);
  componentsEMT.push_back(load13EMT);
  componentsEMT.push_back(load14EMT);
  componentsEMT.push_back(load15EMT);
  componentsEMT.push_back(load16EMT);
  componentsEMT.push_back(load17EMT);
  componentsEMT.push_back(load18EMT);
  componentsEMT.push_back(load19EMT);
  componentsEMT.push_back(load20EMT);
  componentsEMT.push_back(load21EMT);
  componentsEMT.push_back(generator1EMT);
  componentsEMT.push_back(generator2EMT);
  componentsEMT.push_back(generator3EMT);
  componentsEMT.push_back(generator4EMT);
  componentsEMT.push_back(generator5EMT);
  componentsEMT.push_back(generator6EMT);
  componentsEMT.push_back(generator7EMT);
  componentsEMT.push_back(generator8EMT);
  componentsEMT.push_back(generator9EMT);
  auto systemEMT = SystemTopology(
      frequency,
      SystemNodeList{node1EMT,  node2EMT,  node3EMT,  node4EMT,  node5EMT,
                     node6EMT,  node7EMT,  node8EMT,  node9EMT,  node10EMT,
                     node11EMT, node12EMT, node13EMT, node14EMT, node15EMT,
                     node16EMT, node17EMT, node18EMT, node19EMT, node20EMT,
                     node21EMT, node22EMT, node23EMT, node24EMT, node25EMT,
                     node26EMT, node27EMT, node28EMT, node29EMT, node30EMT,
                     node31EMT, node32EMT, node33EMT, node34EMT, node35EMT,
                     node36EMT, node37EMT, node38EMT, node39EMT},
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
  logger->logAttribute("v_node10", node10EMT->attribute("v"));
  logger->logAttribute("v_node11", node11EMT->attribute("v"));
  logger->logAttribute("v_node12", node12EMT->attribute("v"));
  logger->logAttribute("v_node13", node13EMT->attribute("v"));
  logger->logAttribute("v_node14", node14EMT->attribute("v"));
  logger->logAttribute("v_node15", node15EMT->attribute("v"));
  logger->logAttribute("v_node16", node16EMT->attribute("v"));
  logger->logAttribute("v_node17", node17EMT->attribute("v"));
  logger->logAttribute("v_node18", node18EMT->attribute("v"));
  logger->logAttribute("v_node19", node19EMT->attribute("v"));
  logger->logAttribute("v_node20", node20EMT->attribute("v"));
  logger->logAttribute("v_node21", node21EMT->attribute("v"));
  logger->logAttribute("v_node22", node22EMT->attribute("v"));
  logger->logAttribute("v_node23", node23EMT->attribute("v"));
  logger->logAttribute("v_node24", node24EMT->attribute("v"));
  logger->logAttribute("v_node25", node25EMT->attribute("v"));
  logger->logAttribute("v_node26", node26EMT->attribute("v"));
  logger->logAttribute("v_node27", node27EMT->attribute("v"));
  logger->logAttribute("v_node28", node28EMT->attribute("v"));
  logger->logAttribute("v_node29", node29EMT->attribute("v"));
  logger->logAttribute("v_node30", node30EMT->attribute("v"));
  logger->logAttribute("v_node31", node31EMT->attribute("v"));
  logger->logAttribute("v_node32", node32EMT->attribute("v"));
  logger->logAttribute("v_node33", node33EMT->attribute("v"));
  logger->logAttribute("v_node34", node34EMT->attribute("v"));
  logger->logAttribute("v_node35", node35EMT->attribute("v"));
  logger->logAttribute("v_node36", node36EMT->attribute("v"));
  logger->logAttribute("v_node37", node37EMT->attribute("v"));
  logger->logAttribute("v_node38", node38EMT->attribute("v"));
  logger->logAttribute("v_node39", node39EMT->attribute("v"));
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
  logger->logAttribute("i_line10", line10EMT->attribute("i_intf"));
  logger->logAttribute("i_line11", line11EMT->attribute("i_intf"));
  logger->logAttribute("i_line12", line12EMT->attribute("i_intf"));
  logger->logAttribute("i_line13", line13EMT->attribute("i_intf"));
  logger->logAttribute("i_line14", line14EMT->attribute("i_intf"));
  logger->logAttribute("i_line15", line15EMT->attribute("i_intf"));
  logger->logAttribute("i_line16", line16EMT->attribute("i_intf"));
  logger->logAttribute("i_line17", line17EMT->attribute("i_intf"));
  logger->logAttribute("i_line18", line18EMT->attribute("i_intf"));
  logger->logAttribute("i_line19", line19EMT->attribute("i_intf"));
  logger->logAttribute("i_line20", line20EMT->attribute("i_intf"));
  logger->logAttribute("i_line21", line21EMT->attribute("i_intf"));
  logger->logAttribute("i_line22", line22EMT->attribute("i_intf"));
  logger->logAttribute("i_line23", line23EMT->attribute("i_intf"));
  logger->logAttribute("i_line24", line24EMT->attribute("i_intf"));
  logger->logAttribute("i_line25", line25EMT->attribute("i_intf"));
  logger->logAttribute("i_line26", line26EMT->attribute("i_intf"));
  logger->logAttribute("i_line27", line27EMT->attribute("i_intf"));
  logger->logAttribute("i_line28", line28EMT->attribute("i_intf"));
  logger->logAttribute("i_line29", line29EMT->attribute("i_intf"));
  logger->logAttribute("i_line30", line30EMT->attribute("i_intf"));
  logger->logAttribute("i_line31", line31EMT->attribute("i_intf"));
  logger->logAttribute("i_line32", line32EMT->attribute("i_intf"));
  logger->logAttribute("i_line33", line33EMT->attribute("i_intf"));
  logger->logAttribute("i_line34", line34EMT->attribute("i_intf"));
  logger->logAttribute("i_line35", line35EMT->attribute("i_intf"));
  logger->logAttribute("i_transformer1", transformer1EMT->attribute("i_intf"));
  logger->logAttribute("i_transformer2", transformer2EMT->attribute("i_intf"));
  logger->logAttribute("i_transformer3", transformer3EMT->attribute("i_intf"));
  logger->logAttribute("i_transformer4", transformer4EMT->attribute("i_intf"));
  logger->logAttribute("i_transformer5", transformer5EMT->attribute("i_intf"));
  logger->logAttribute("i_transformer6", transformer6EMT->attribute("i_intf"));
  logger->logAttribute("i_transformer7", transformer7EMT->attribute("i_intf"));
  logger->logAttribute("i_transformer8", transformer8EMT->attribute("i_intf"));
  logger->logAttribute("i_transformer9", transformer9EMT->attribute("i_intf"));
  logger->logAttribute("i_transformer10",
                       transformer10EMT->attribute("i_intf"));
  logger->logAttribute("i_transformer11",
                       transformer11EMT->attribute("i_intf"));
  logger->logAttribute("i_load1", load1EMT->attribute("i_intf"));
  logger->logAttribute("p_load1", load1EMT->attribute("P"));
  logger->logAttribute("q_load1", load1EMT->attribute("Q"));
  logger->logAttribute("i_load2", load2EMT->attribute("i_intf"));
  logger->logAttribute("p_load2", load2EMT->attribute("P"));
  logger->logAttribute("q_load2", load2EMT->attribute("Q"));
  logger->logAttribute("i_load3", load3EMT->attribute("i_intf"));
  logger->logAttribute("p_load3", load3EMT->attribute("P"));
  logger->logAttribute("q_load3", load3EMT->attribute("Q"));
  logger->logAttribute("i_load4", load4EMT->attribute("i_intf"));
  logger->logAttribute("p_load4", load4EMT->attribute("P"));
  logger->logAttribute("q_load4", load4EMT->attribute("Q"));
  logger->logAttribute("i_load5", load5EMT->attribute("i_intf"));
  logger->logAttribute("p_load5", load5EMT->attribute("P"));
  logger->logAttribute("q_load5", load5EMT->attribute("Q"));
  logger->logAttribute("i_load6", load6EMT->attribute("i_intf"));
  logger->logAttribute("p_load6", load6EMT->attribute("P"));
  logger->logAttribute("q_load6", load6EMT->attribute("Q"));
  logger->logAttribute("i_load7", load7EMT->attribute("i_intf"));
  logger->logAttribute("p_load7", load7EMT->attribute("P"));
  logger->logAttribute("q_load7", load7EMT->attribute("Q"));
  logger->logAttribute("i_load8", load8EMT->attribute("i_intf"));
  logger->logAttribute("p_load8", load8EMT->attribute("P"));
  logger->logAttribute("q_load8", load8EMT->attribute("Q"));
  logger->logAttribute("i_load9", load9EMT->attribute("i_intf"));
  logger->logAttribute("p_load9", load9EMT->attribute("P"));
  logger->logAttribute("q_load9", load9EMT->attribute("Q"));
  logger->logAttribute("i_load10", load10EMT->attribute("i_intf"));
  logger->logAttribute("p_load10", load10EMT->attribute("P"));
  logger->logAttribute("q_load10", load10EMT->attribute("Q"));
  logger->logAttribute("i_load11", load11EMT->attribute("i_intf"));
  logger->logAttribute("p_load11", load11EMT->attribute("P"));
  logger->logAttribute("q_load11", load11EMT->attribute("Q"));
  logger->logAttribute("i_load12", load12EMT->attribute("i_intf"));
  logger->logAttribute("p_load12", load12EMT->attribute("P"));
  logger->logAttribute("q_load12", load12EMT->attribute("Q"));
  logger->logAttribute("i_load13", load13EMT->attribute("i_intf"));
  logger->logAttribute("p_load13", load13EMT->attribute("P"));
  logger->logAttribute("q_load13", load13EMT->attribute("Q"));
  logger->logAttribute("i_load14", load14EMT->attribute("i_intf"));
  logger->logAttribute("p_load14", load14EMT->attribute("P"));
  logger->logAttribute("q_load14", load14EMT->attribute("Q"));
  logger->logAttribute("i_load15", load15EMT->attribute("i_intf"));
  logger->logAttribute("p_load15", load15EMT->attribute("P"));
  logger->logAttribute("q_load15", load15EMT->attribute("Q"));
  logger->logAttribute("i_load16", load16EMT->attribute("i_intf"));
  logger->logAttribute("p_load16", load16EMT->attribute("P"));
  logger->logAttribute("q_load16", load16EMT->attribute("Q"));
  logger->logAttribute("i_load17", load17EMT->attribute("i_intf"));
  logger->logAttribute("p_load17", load17EMT->attribute("P"));
  logger->logAttribute("q_load17", load17EMT->attribute("Q"));
  logger->logAttribute("i_load18", load18EMT->attribute("i_intf"));
  logger->logAttribute("p_load18", load18EMT->attribute("P"));
  logger->logAttribute("q_load18", load18EMT->attribute("Q"));
  logger->logAttribute("i_load19", load19EMT->attribute("i_intf"));
  logger->logAttribute("p_load19", load19EMT->attribute("P"));
  logger->logAttribute("q_load19", load19EMT->attribute("Q"));
  logger->logAttribute("i_load20", load20EMT->attribute("i_intf"));
  logger->logAttribute("p_load20", load20EMT->attribute("P"));
  logger->logAttribute("q_load20", load20EMT->attribute("Q"));
  logger->logAttribute("i_load21", load21EMT->attribute("i_intf"));
  logger->logAttribute("p_load21", load21EMT->attribute("P"));
  logger->logAttribute("q_load21", load21EMT->attribute("Q"));
  logger->logAttribute("i_generator1", generator1EMT->attribute("i_intf"));
  logger->logAttribute("i_generator2", generator2EMT->attribute("i_intf"));
  logger->logAttribute("i_generator3", generator3EMT->attribute("i_intf"));
  logger->logAttribute("i_generator4", generator4EMT->attribute("i_intf"));
  logger->logAttribute("i_generator5", generator5EMT->attribute("i_intf"));
  logger->logAttribute("i_generator6", generator6EMT->attribute("i_intf"));
  logger->logAttribute("i_generator7", generator7EMT->attribute("i_intf"));
  logger->logAttribute("i_generator8", generator8EMT->attribute("i_intf"));
  logger->logAttribute("i_generator9", generator9EMT->attribute("i_intf"));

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
