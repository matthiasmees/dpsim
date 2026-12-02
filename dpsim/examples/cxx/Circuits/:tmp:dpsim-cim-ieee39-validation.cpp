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
  const Real finalTime = 0.01;
  const Real nominalVoltage = 345000;
  const Real sourceVoltageRms = 345000;
  const MatrixComp sourceVoltage =
      Math::singlePhaseVariableToThreePhase(Complex(sourceVoltageRms, 0.0));

  auto bus1PF = SimNode<Complex>::make("bus1", PhaseType::Single);
  auto bus2PF = SimNode<Complex>::make("bus2", PhaseType::Single);
  auto bus3PF = SimNode<Complex>::make("bus3", PhaseType::Single);
  auto bus4PF = SimNode<Complex>::make("bus4", PhaseType::Single);
  auto bus5PF = SimNode<Complex>::make("bus5", PhaseType::Single);
  auto bus6PF = SimNode<Complex>::make("bus6", PhaseType::Single);
  auto bus7PF = SimNode<Complex>::make("bus7", PhaseType::Single);
  auto bus8PF = SimNode<Complex>::make("bus8", PhaseType::Single);
  auto bus9PF = SimNode<Complex>::make("bus9", PhaseType::Single);
  auto bus10PF = SimNode<Complex>::make("bus10", PhaseType::Single);
  auto bus11PF = SimNode<Complex>::make("bus11", PhaseType::Single);
  auto bus12PF = SimNode<Complex>::make("bus12", PhaseType::Single);
  auto bus13PF = SimNode<Complex>::make("bus13", PhaseType::Single);
  auto bus14PF = SimNode<Complex>::make("bus14", PhaseType::Single);
  auto bus15PF = SimNode<Complex>::make("bus15", PhaseType::Single);
  auto bus16PF = SimNode<Complex>::make("bus16", PhaseType::Single);
  auto bus17PF = SimNode<Complex>::make("bus17", PhaseType::Single);
  auto bus18PF = SimNode<Complex>::make("bus18", PhaseType::Single);
  auto bus19PF = SimNode<Complex>::make("bus19", PhaseType::Single);
  auto bus20PF = SimNode<Complex>::make("bus20", PhaseType::Single);
  auto bus21PF = SimNode<Complex>::make("bus21", PhaseType::Single);
  auto bus22PF = SimNode<Complex>::make("bus22", PhaseType::Single);
  auto bus23PF = SimNode<Complex>::make("bus23", PhaseType::Single);
  auto bus24PF = SimNode<Complex>::make("bus24", PhaseType::Single);
  auto bus25PF = SimNode<Complex>::make("bus25", PhaseType::Single);
  auto bus26PF = SimNode<Complex>::make("bus26", PhaseType::Single);
  auto bus27PF = SimNode<Complex>::make("bus27", PhaseType::Single);
  auto bus28PF = SimNode<Complex>::make("bus28", PhaseType::Single);
  auto bus29PF = SimNode<Complex>::make("bus29", PhaseType::Single);
  auto bus30PF = SimNode<Complex>::make("bus30", PhaseType::Single);
  auto bus31PF = SimNode<Complex>::make("bus31", PhaseType::Single);
  auto bus32PF = SimNode<Complex>::make("bus32", PhaseType::Single);
  auto bus33PF = SimNode<Complex>::make("bus33", PhaseType::Single);
  auto bus34PF = SimNode<Complex>::make("bus34", PhaseType::Single);
  auto bus35PF = SimNode<Complex>::make("bus35", PhaseType::Single);
  auto bus36PF = SimNode<Complex>::make("bus36", PhaseType::Single);
  auto bus37PF = SimNode<Complex>::make("bus37", PhaseType::Single);
  auto bus38PF = SimNode<Complex>::make("bus38", PhaseType::Single);
  auto bus39PF = SimNode<Complex>::make("bus39", PhaseType::Single);

  auto sourcePF = SP::Ph1::NetworkInjection::make("grid_reference");
  sourcePF->setParameters(sourceVoltageRms);
  sourcePF->setBaseVoltage(345000);
  sourcePF->modifyPowerFlowBusType(PowerflowBusType::VD);
  sourcePF->connect({bus31PF});
  auto generator1PF = SP::Ph1::SynchronGenerator::make("generator1");
  generator1PF->setParameters(1040000000, 345000, 250000000, 362215.5,
                              PowerflowBusType::PV);
  generator1PF->setBaseVoltage(345000);
  generator1PF->modifyPowerFlowBusType(PowerflowBusType::PV);
  generator1PF->connect({bus30PF});
  auto generator3PF = SP::Ph1::SynchronGenerator::make("generator3");
  generator3PF->setParameters(725000000, 345000, 650000000, 339514.5,
                              PowerflowBusType::PV);
  generator3PF->setBaseVoltage(345000);
  generator3PF->modifyPowerFlowBusType(PowerflowBusType::PV);
  generator3PF->connect({bus32PF});
  auto generator4PF = SP::Ph1::SynchronGenerator::make("generator4");
  generator4PF->setParameters(652000000, 345000, 632000000, 344034,
                              PowerflowBusType::PV);
  generator4PF->setBaseVoltage(345000);
  generator4PF->modifyPowerFlowBusType(PowerflowBusType::PV);
  generator4PF->connect({bus33PF});
  auto generator5PF = SP::Ph1::SynchronGenerator::make("generator5");
  generator5PF->setParameters(508000000, 345000, 508000000, 349243.5,
                              PowerflowBusType::PV);
  generator5PF->setBaseVoltage(345000);
  generator5PF->modifyPowerFlowBusType(PowerflowBusType::PV);
  generator5PF->connect({bus34PF});
  auto generator6PF = SP::Ph1::SynchronGenerator::make("generator6");
  generator6PF->setParameters(687000000, 345000, 650000000, 362043.00000000006,
                              PowerflowBusType::PV);
  generator6PF->setBaseVoltage(345000);
  generator6PF->modifyPowerFlowBusType(PowerflowBusType::PV);
  generator6PF->connect({bus35PF});
  auto generator7PF = SP::Ph1::SynchronGenerator::make("generator7");
  generator7PF->setParameters(580000000, 345000, 560000000, 366942,
                              PowerflowBusType::PV);
  generator7PF->setBaseVoltage(345000);
  generator7PF->modifyPowerFlowBusType(PowerflowBusType::PV);
  generator7PF->connect({bus36PF});
  auto generator8PF = SP::Ph1::SynchronGenerator::make("generator8");
  generator8PF->setParameters(564000000, 345000, 540000000, 354487.5,
                              PowerflowBusType::PV);
  generator8PF->setBaseVoltage(345000);
  generator8PF->modifyPowerFlowBusType(PowerflowBusType::PV);
  generator8PF->connect({bus37PF});
  auto generator9PF = SP::Ph1::SynchronGenerator::make("generator9");
  generator9PF->setParameters(865000000, 345000, 830000000, 354142.5,
                              PowerflowBusType::PV);
  generator9PF->setBaseVoltage(345000);
  generator9PF->modifyPowerFlowBusType(PowerflowBusType::PV);
  generator9PF->connect({bus38PF});
  auto generator10PF = SP::Ph1::SynchronGenerator::make("generator10");
  generator10PF->setParameters(1100000000, 345000, 1000000000, 355350,
                               PowerflowBusType::PV);
  generator10PF->setBaseVoltage(345000);
  generator10PF->modifyPowerFlowBusType(PowerflowBusType::PV);
  generator10PF->connect({bus39PF});
  auto line1PF = SP::Ph1::PiLine::make("line1");
  line1PF->setParameters(4.1658749999999998, 0.129762407145363,
                         1.557117674694494e-06, 1e-6);
  line1PF->setBaseVoltage(345000);
  line1PF->connect({bus1PF, bus2PF});
  auto line2PF = SP::Ph1::PiLine::make("line2");
  line2PF->setParameters(1.19025, 0.078930904589636849, 1.6714444769155151e-06,
                         1e-6);
  line2PF->setBaseVoltage(345000);
  line2PF->connect({bus1PF, bus39PF});
  auto line3PF = SP::Ph1::PiLine::make("line3");
  line3PF->setParameters(1.5473249999999998, 0.047674266372140665,
                         5.7319402595022729e-07, 1e-6);
  line3PF->setBaseVoltage(345000);
  line3PF->connect({bus2PF, bus3PF});
  auto line4PF = SP::Ph1::PiLine::make("line4");
  line4PF->setParameters(8.3317499999999995, 0.027152231178835078,
                         3.2537452483955355e-07, 1e-6);
  line4PF->setBaseVoltage(345000);
  line4PF->connect({bus2PF, bus25PF});
  auto line6PF = SP::Ph1::PiLine::make("line6");
  line6PF->setParameters(1.5473249999999998, 0.0672491307103706,
                         4.9341040958546014e-07, 1e-6);
  line6PF->setBaseVoltage(345000);
  line6PF->connect({bus3PF, bus4PF});
  auto line7PF = SP::Ph1::PiLine::make("line7");
  line7PF->setParameters(1.3092750000000002, 0.041991241241686801,
                         4.7647310555271617e-07, 1e-6);
  line7PF->setBaseVoltage(345000);
  line7PF->connect({bus3PF, bus18PF});
  auto line8PF = SP::Ph1::PiLine::make("line8");
  line8PF->setParameters(0.95220000000000005, 0.040412623149894071,
                         2.9907713173608288e-07, 1e-6);
  line8PF->setBaseVoltage(345000);
  line8PF->connect({bus4PF, bus5PF});
  auto line9PF = SP::Ph1::PiLine::make("line9");
  line9PF->setParameters(0.95220000000000005, 0.040728346768252613,
                         3.0799150227963225e-07, 1e-6);
  line9PF->setBaseVoltage(345000);
  line9PF->connect({bus4PF, bus14PF});
  auto line10PF = SP::Ph1::PiLine::make("line10");
  line10PF->setParameters(0.23805000000000001, 0.008208814077322232,
                          9.6720920397511143e-08, 1e-6);
  line10PF->setBaseVoltage(345000);
  line10PF->connect({bus5PF, bus6PF});
  auto line11PF = SP::Ph1::PiLine::make("line11");
  line11PF->setParameters(0.95220000000000005, 0.035361045256157311,
                          3.2894027305697341e-07, 1e-6);
  line11PF->setBaseVoltage(345000);
  line11PF->connect({bus5PF, bus8PF});
  auto line12PF = SP::Ph1::PiLine::make("line12");
  line12PF->setParameters(0.71414999999999995, 0.029046572888986363,
                          2.5183096785527094e-07, 1e-6);
  line12PF->setBaseVoltage(345000);
  line12PF->connect({bus6PF, bus7PF});
  auto line13PF = SP::Ph1::PiLine::make("line13");
  line13PF->setParameters(0.833175, 0.025889336705400893,
                          3.0955151712475341e-07, 1e-6);
  line13PF->setBaseVoltage(345000);
  line13PF->connect({bus6PF, bus11PF});
  auto line15PF = SP::Ph1::PiLine::make("line15");
  line15PF->setParameters(0.47610000000000002, 0.014523286444493182,
                          1.7383022559921359e-07, 1e-6);
  line15PF->setBaseVoltage(345000);
  line15PF->connect({bus7PF, bus8PF});
  auto line16PF = SP::Ph1::PiLine::make("line16");
  line16PF->setParameters(2.7375750000000001, 0.11460767346415271,
                          8.4775663869154935e-07, 1e-6);
  line16PF->setBaseVoltage(345000);
  line16PF->connect({bus8PF, bus9PF});
  auto line17PF = SP::Ph1::PiLine::make("line17");
  line17PF->setParameters(1.19025, 0.078930904589636849, 2.6743111630648242e-06,
                          1e-6);
  line17PF->setBaseVoltage(345000);
  line17PF->connect({bus9PF, bus39PF});
  auto line18PF = SP::Ph1::PiLine::make("line18");
  line18PF->setParameters(0.47610000000000002, 0.013576115589417539,
                          1.6246440315618811e-07, 1e-6);
  line18PF->setBaseVoltage(345000);
  line18PF->connect({bus10PF, bus11PF});
  auto line19PF = SP::Ph1::PiLine::make("line19");
  line19PF->setParameters(0.47610000000000002, 0.013576115589417539,
                          1.6246440315618811e-07, 1e-6);
  line19PF->setBaseVoltage(345000);
  line19PF->connect({bus10PF, bus13PF});
  auto line23PF = SP::Ph1::PiLine::make("line23");
  line23PF->setParameters(1.0712249999999999, 0.031888085454213282,
                          3.8398651116339105e-07, 1e-6);
  line23PF->setBaseVoltage(345000);
  line23PF->connect({bus13PF, bus14PF});
  auto line24PF = SP::Ph1::PiLine::make("line24");
  line24PF->setParameters(2.1424499999999997, 0.068512025183804781,
                          8.1566490473477148e-07, 1e-6);
  line24PF->setBaseVoltage(345000);
  line24PF->connect({bus14PF, bus15PF});
  auto line25PF = SP::Ph1::PiLine::make("line25");
  line25PF->setParameters(1.0712249999999999, 0.029678020125703457,
                          3.8108934073673747e-07, 1e-6);
  line25PF->setBaseVoltage(345000);
  line25PF->connect({bus15PF, bus16PF});
  auto line26PF = SP::Ph1::PiLine::make("line26");
  line26PF->setParameters(0.833175, 0.02809940203391072, 2.9907713173608288e-07,
                          1e-6);
  line26PF->setBaseVoltage(345000);
  line26PF->connect({bus16PF, bus17PF});
  auto line27PF = SP::Ph1::PiLine::make("line27");
  line27PF->setParameters(1.9044000000000001, 0.061566105579916743,
                          6.7749216130975541e-07, 1e-6);
  line27PF->setBaseVoltage(345000);
  line27PF->connect({bus16PF, bus19PF});
  auto line28PF = SP::Ph1::PiLine::make("line28");
  line28PF->setParameters(0.95220000000000005, 0.042622688478403899,
                          5.6784540362409773e-07, 1e-6);
  line28PF->setBaseVoltage(345000);
  line28PF->connect({bus16PF, bus21PF});
  auto line29PF = SP::Ph1::PiLine::make("line29");
  line29PF->setParameters(0.35707499999999998, 0.018627693483154299,
                          1.5154429924034006e-07, 1e-6);
  line29PF->setBaseVoltage(345000);
  line29PF->connect({bus16PF, bus24PF});
  auto line30PF = SP::Ph1::PiLine::make("line30");
  line30PF->setParameters(0.833175, 0.025889336705400893,
                          2.9395136867354191e-07, 1e-6);
  line30PF->setBaseVoltage(345000);
  line30PF->connect({bus17PF, bus18PF});
  auto line31PF = SP::Ph1::PiLine::make("line31");
  line31PF->setParameters(1.5473249999999998, 0.054620185976028697,
                          7.1671539170137291e-07, 1e-6);
  line31PF->setBaseVoltage(345000);
  line31PF->connect({bus17PF, bus27PF});
  auto line35PF = SP::Ph1::PiLine::make("line35");
  line35PF->setParameters(0.95220000000000005, 0.044201306570196636,
                          5.7163401110510618e-07, 1e-6);
  line35PF->setBaseVoltage(345000);
  line35PF->connect({bus21PF, bus22PF});
  auto line36PF = SP::Ph1::PiLine::make("line36");
  line36PF->setParameters(0.71414999999999995, 0.030309467362420548,
                          4.1139820058480544e-07, 1e-6);
  line36PF->setBaseVoltage(345000);
  line36PF->connect({bus22PF, bus23PF});
  auto line38PF = SP::Ph1::PiLine::make("line38");
  line38PF->setParameters(2.6185500000000004, 0.1105032664254916,
                          8.0452194155533466e-07, 1e-6);
  line38PF->setBaseVoltage(345000);
  line38PF->connect({bus23PF, bus24PF});
  auto line39PF = SP::Ph1::PiLine::make("line39");
  line39PF->setParameters(0.59512500000000002, 0.085876824193524895,
                          9.9999999999999998e-13, 1e-6);
  line39PF->setBaseVoltage(345000);
  line39PF->connect({bus23PF, bus36PF});
  auto line40PF = SP::Ph1::PiLine::make("line40");
  line40PF->setParameters(3.8088000000000002, 0.10197872872981081,
                          1.1833826896561847e-06, 1e-6);
  line40PF->setBaseVoltage(345000);
  line40PF->connect({bus25PF, bus26PF});
  auto line42PF = SP::Ph1::PiLine::make("line42");
  line42PF->setParameters(1.66635, 0.04641137189870647, 5.339707955586099e-07,
                          1e-6);
  line42PF->setBaseVoltage(345000);
  line42PF->connect({bus26PF, bus27PF});
  auto line43PF = SP::Ph1::PiLine::make("line43");
  line43PF->setParameters(5.1180750000000002, 0.14965299510195146,
                          1.7387479745193133e-06, 1e-6);
  line43PF->setBaseVoltage(345000);
  line43PF->connect({bus26PF, bus28PF});
  auto line44PF = SP::Ph1::PiLine::make("line44");
  line44PF->setParameters(6.7844250000000006, 0.19732726147409213,
                          2.2932218223280864e-06, 1e-6);
  line44PF->setBaseVoltage(345000);
  line44PF->connect({bus26PF, bus29PF});
  auto line45PF = SP::Ph1::PiLine::make("line45");
  line45PF->setParameters(1.66635, 0.047674266372140665, 5.5491956633595096e-07,
                          1e-6);
  line45PF->setBaseVoltage(345000);
  line45PF->connect({bus28PF, bus29PF});
  auto transformer5PF = SP::Ph1::Transformer::make(
      "transformer5", "transformer5", Logger::Level::off, true);
  transformer5PF->setParameters(345000, 345000, 100000000, 1, 0,
                                1.0000000000000001e-09, 0.057145974922897087);
  transformer5PF->setBaseVoltage(345000);
  transformer5PF->connect({bus2PF, bus30PF});
  auto transformer14PF = SP::Ph1::Transformer::make(
      "transformer14", "transformer14", Logger::Level::off, true);
  transformer14PF->setParameters(345000, 345000, 100000000, 1, 0,
                                 1.0000000000000001e-09, 0.078930904589636849);
  transformer14PF->setBaseVoltage(345000);
  transformer14PF->connect({bus6PF, bus31PF});
  auto transformer20PF = SP::Ph1::Transformer::make(
      "transformer20", "transformer20", Logger::Level::off, true);
  transformer20PF->setParameters(345000, 345000, 100000000, 1, 0,
                                 1.0000000000000001e-09, 0.06314472367170948);
  transformer20PF->setBaseVoltage(345000);
  transformer20PF->connect({bus10PF, bus32PF});
  auto transformer21PF = SP::Ph1::Transformer::make(
      "transformer21", "transformer21", Logger::Level::off, true);
  transformer21PF->setParameters(345000, 345000, 100000000, 1, 0,
                                 1.9044000000000001, 0.13733977398596811);
  transformer21PF->setBaseVoltage(345000);
  transformer21PF->connect({bus12PF, bus11PF});
  auto transformer22PF = SP::Ph1::Transformer::make(
      "transformer22", "transformer22", Logger::Level::off, true);
  transformer22PF->setParameters(345000, 345000, 100000000, 1, 0,
                                 1.9044000000000001, 0.13733977398596811);
  transformer22PF->setBaseVoltage(345000);
  transformer22PF->connect({bus12PF, bus13PF});
  auto transformer32PF = SP::Ph1::Transformer::make(
      "transformer32", "transformer32", Logger::Level::off, true);
  transformer32PF->setParameters(345000, 345000, 100000000, 1, 0, 0.833175,
                                 0.043569859333479545);
  transformer32PF->setBaseVoltage(345000);
  transformer32PF->connect({bus19PF, bus20PF});
  auto transformer33PF = SP::Ph1::Transformer::make(
      "transformer33", "transformer33", Logger::Level::off, true);
  transformer33PF->setParameters(345000, 345000, 100000000, 1, 0, 0.833175,
                                 0.044832753806913733);
  transformer33PF->setBaseVoltage(345000);
  transformer33PF->connect({bus19PF, bus33PF});
  auto transformer34PF = SP::Ph1::Transformer::make(
      "transformer34", "transformer34", Logger::Level::off, true);
  transformer34PF->setParameters(345000, 345000, 100000000, 1, 0,
                                 1.0712249999999999, 0.056830251304538532);
  transformer34PF->setBaseVoltage(345000);
  transformer34PF->connect({bus20PF, bus34PF});
  auto transformer37PF = SP::Ph1::Transformer::make(
      "transformer37", "transformer37", Logger::Level::off, true);
  transformer37PF->setParameters(345000, 345000, 100000000, 1, 0,
                                 1.0000000000000001e-09, 0.045148477425272282);
  transformer37PF->setBaseVoltage(345000);
  transformer37PF->connect({bus22PF, bus35PF});
  auto transformer41PF = SP::Ph1::Transformer::make(
      "transformer41", "transformer41", Logger::Level::off, true);
  transformer41PF->setParameters(345000, 345000, 100000000, 1, 0,
                                 0.71414999999999995, 0.073247879459182999);
  transformer41PF->setBaseVoltage(345000);
  transformer41PF->connect({bus25PF, bus37PF});
  auto transformer46PF = SP::Ph1::Transformer::make(
      "transformer46", "transformer46", Logger::Level::off, true);
  transformer46PF->setParameters(345000, 345000, 100000000, 1, 0,
                                 0.95220000000000005, 0.049252884463933388);
  transformer46PF->setBaseVoltage(345000);
  transformer46PF->connect({bus29PF, bus38PF});
  auto load_bus1PF = SP::Ph1::Load::make("load_bus1");
  load_bus1PF->setParameters(97600000, 44200000, 345000);
  load_bus1PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load_bus1PF->connect({bus1PF});
  auto load_bus3PF = SP::Ph1::Load::make("load_bus3");
  load_bus3PF->setParameters(322000000, 2400000, 345000);
  load_bus3PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load_bus3PF->connect({bus3PF});
  auto load_bus4PF = SP::Ph1::Load::make("load_bus4");
  load_bus4PF->setParameters(500000000, 184000000, 345000);
  load_bus4PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load_bus4PF->connect({bus4PF});
  auto load_bus7PF = SP::Ph1::Load::make("load_bus7");
  load_bus7PF->setParameters(233800000, 84000000, 345000);
  load_bus7PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load_bus7PF->connect({bus7PF});
  auto load_bus8PF = SP::Ph1::Load::make("load_bus8");
  load_bus8PF->setParameters(522000000, 176600000, 345000);
  load_bus8PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load_bus8PF->connect({bus8PF});
  auto load_bus9PF = SP::Ph1::Load::make("load_bus9");
  load_bus9PF->setParameters(6500000, -66600000, 345000);
  load_bus9PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load_bus9PF->connect({bus9PF});
  auto load_bus12PF = SP::Ph1::Load::make("load_bus12");
  load_bus12PF->setParameters(8530000, 88000000, 345000);
  load_bus12PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load_bus12PF->connect({bus12PF});
  auto load_bus15PF = SP::Ph1::Load::make("load_bus15");
  load_bus15PF->setParameters(320000000, 153000000, 345000);
  load_bus15PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load_bus15PF->connect({bus15PF});
  auto load_bus16PF = SP::Ph1::Load::make("load_bus16");
  load_bus16PF->setParameters(329000000, 32299999.999999996, 345000);
  load_bus16PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load_bus16PF->connect({bus16PF});
  auto load_bus18PF = SP::Ph1::Load::make("load_bus18");
  load_bus18PF->setParameters(158000000, 30000000, 345000);
  load_bus18PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load_bus18PF->connect({bus18PF});
  auto load_bus20PF = SP::Ph1::Load::make("load_bus20");
  load_bus20PF->setParameters(680000000, 103000000, 345000);
  load_bus20PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load_bus20PF->connect({bus20PF});
  auto load_bus21PF = SP::Ph1::Load::make("load_bus21");
  load_bus21PF->setParameters(274000000, 115000000, 345000);
  load_bus21PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load_bus21PF->connect({bus21PF});
  auto load_bus23PF = SP::Ph1::Load::make("load_bus23");
  load_bus23PF->setParameters(247500000, 84600000, 345000);
  load_bus23PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load_bus23PF->connect({bus23PF});
  auto load_bus24PF = SP::Ph1::Load::make("load_bus24");
  load_bus24PF->setParameters(308600000, -92200000, 345000);
  load_bus24PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load_bus24PF->connect({bus24PF});
  auto load_bus25PF = SP::Ph1::Load::make("load_bus25");
  load_bus25PF->setParameters(224000000, 47200000, 345000);
  load_bus25PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load_bus25PF->connect({bus25PF});
  auto load_bus26PF = SP::Ph1::Load::make("load_bus26");
  load_bus26PF->setParameters(139000000, 17000000, 345000);
  load_bus26PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load_bus26PF->connect({bus26PF});
  auto load_bus27PF = SP::Ph1::Load::make("load_bus27");
  load_bus27PF->setParameters(281000000, 75500000, 345000);
  load_bus27PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load_bus27PF->connect({bus27PF});
  auto load_bus28PF = SP::Ph1::Load::make("load_bus28");
  load_bus28PF->setParameters(206000000, 27600000, 345000);
  load_bus28PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load_bus28PF->connect({bus28PF});
  auto load_bus29PF = SP::Ph1::Load::make("load_bus29");
  load_bus29PF->setParameters(283500000, 26900000, 345000);
  load_bus29PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load_bus29PF->connect({bus29PF});
  auto load_bus31PF = SP::Ph1::Load::make("load_bus31");
  load_bus31PF->setParameters(9200000, 4600000, 345000);
  load_bus31PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load_bus31PF->connect({bus31PF});
  auto load_bus39PF = SP::Ph1::Load::make("load_bus39");
  load_bus39PF->setParameters(1104000000, 250000000, 345000);
  load_bus39PF->modifyPowerFlowBusType(PowerflowBusType::PQ);
  load_bus39PF->connect({bus39PF});

  SystemComponentList componentsPF;
  componentsPF.push_back(sourcePF);
  componentsPF.push_back(line1PF);
  componentsPF.push_back(line2PF);
  componentsPF.push_back(line3PF);
  componentsPF.push_back(line4PF);
  componentsPF.push_back(line6PF);
  componentsPF.push_back(line7PF);
  componentsPF.push_back(line8PF);
  componentsPF.push_back(line9PF);
  componentsPF.push_back(line10PF);
  componentsPF.push_back(line11PF);
  componentsPF.push_back(line12PF);
  componentsPF.push_back(line13PF);
  componentsPF.push_back(line15PF);
  componentsPF.push_back(line16PF);
  componentsPF.push_back(line17PF);
  componentsPF.push_back(line18PF);
  componentsPF.push_back(line19PF);
  componentsPF.push_back(line23PF);
  componentsPF.push_back(line24PF);
  componentsPF.push_back(line25PF);
  componentsPF.push_back(line26PF);
  componentsPF.push_back(line27PF);
  componentsPF.push_back(line28PF);
  componentsPF.push_back(line29PF);
  componentsPF.push_back(line30PF);
  componentsPF.push_back(line31PF);
  componentsPF.push_back(line35PF);
  componentsPF.push_back(line36PF);
  componentsPF.push_back(line38PF);
  componentsPF.push_back(line39PF);
  componentsPF.push_back(line40PF);
  componentsPF.push_back(line42PF);
  componentsPF.push_back(line43PF);
  componentsPF.push_back(line44PF);
  componentsPF.push_back(line45PF);
  componentsPF.push_back(transformer5PF);
  componentsPF.push_back(transformer14PF);
  componentsPF.push_back(transformer20PF);
  componentsPF.push_back(transformer21PF);
  componentsPF.push_back(transformer22PF);
  componentsPF.push_back(transformer32PF);
  componentsPF.push_back(transformer33PF);
  componentsPF.push_back(transformer34PF);
  componentsPF.push_back(transformer37PF);
  componentsPF.push_back(transformer41PF);
  componentsPF.push_back(transformer46PF);
  componentsPF.push_back(load_bus1PF);
  componentsPF.push_back(load_bus3PF);
  componentsPF.push_back(load_bus4PF);
  componentsPF.push_back(load_bus7PF);
  componentsPF.push_back(load_bus8PF);
  componentsPF.push_back(load_bus9PF);
  componentsPF.push_back(load_bus12PF);
  componentsPF.push_back(load_bus15PF);
  componentsPF.push_back(load_bus16PF);
  componentsPF.push_back(load_bus18PF);
  componentsPF.push_back(load_bus20PF);
  componentsPF.push_back(load_bus21PF);
  componentsPF.push_back(load_bus23PF);
  componentsPF.push_back(load_bus24PF);
  componentsPF.push_back(load_bus25PF);
  componentsPF.push_back(load_bus26PF);
  componentsPF.push_back(load_bus27PF);
  componentsPF.push_back(load_bus28PF);
  componentsPF.push_back(load_bus29PF);
  componentsPF.push_back(load_bus31PF);
  componentsPF.push_back(load_bus39PF);
  componentsPF.push_back(generator1PF);
  componentsPF.push_back(generator3PF);
  componentsPF.push_back(generator4PF);
  componentsPF.push_back(generator5PF);
  componentsPF.push_back(generator6PF);
  componentsPF.push_back(generator7PF);
  componentsPF.push_back(generator8PF);
  componentsPF.push_back(generator9PF);
  componentsPF.push_back(generator10PF);
  auto systemPF = SystemTopology(
      frequency,
      SystemNodeList{bus1PF,  bus2PF,  bus3PF,  bus4PF,  bus5PF,  bus6PF,
                     bus7PF,  bus8PF,  bus9PF,  bus10PF, bus11PF, bus12PF,
                     bus13PF, bus14PF, bus15PF, bus16PF, bus17PF, bus18PF,
                     bus19PF, bus20PF, bus21PF, bus22PF, bus23PF, bus24PF,
                     bus25PF, bus26PF, bus27PF, bus28PF, bus29PF, bus30PF,
                     bus31PF, bus32PF, bus33PF, bus34PF, bus35PF, bus36PF,
                     bus37PF, bus38PF, bus39PF},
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
  const Complex bus3Phasor = bus3PF->voltage()(0, 0);
  auto bus3EMT = EMT::SimNode::make(
      "bus3", PhaseType::ABC,
      std::vector<Complex>{bus3Phasor, bus3Phasor * SHIFT_TO_PHASE_B,
                           bus3Phasor * SHIFT_TO_PHASE_C});
  const Complex bus4Phasor = bus4PF->voltage()(0, 0);
  auto bus4EMT = EMT::SimNode::make(
      "bus4", PhaseType::ABC,
      std::vector<Complex>{bus4Phasor, bus4Phasor * SHIFT_TO_PHASE_B,
                           bus4Phasor * SHIFT_TO_PHASE_C});
  const Complex bus5Phasor = bus5PF->voltage()(0, 0);
  auto bus5EMT = EMT::SimNode::make(
      "bus5", PhaseType::ABC,
      std::vector<Complex>{bus5Phasor, bus5Phasor * SHIFT_TO_PHASE_B,
                           bus5Phasor * SHIFT_TO_PHASE_C});
  const Complex bus6Phasor = bus6PF->voltage()(0, 0);
  auto bus6EMT = EMT::SimNode::make(
      "bus6", PhaseType::ABC,
      std::vector<Complex>{bus6Phasor, bus6Phasor * SHIFT_TO_PHASE_B,
                           bus6Phasor * SHIFT_TO_PHASE_C});
  const Complex bus7Phasor = bus7PF->voltage()(0, 0);
  auto bus7EMT = EMT::SimNode::make(
      "bus7", PhaseType::ABC,
      std::vector<Complex>{bus7Phasor, bus7Phasor * SHIFT_TO_PHASE_B,
                           bus7Phasor * SHIFT_TO_PHASE_C});
  const Complex bus8Phasor = bus8PF->voltage()(0, 0);
  auto bus8EMT = EMT::SimNode::make(
      "bus8", PhaseType::ABC,
      std::vector<Complex>{bus8Phasor, bus8Phasor * SHIFT_TO_PHASE_B,
                           bus8Phasor * SHIFT_TO_PHASE_C});
  const Complex bus9Phasor = bus9PF->voltage()(0, 0);
  auto bus9EMT = EMT::SimNode::make(
      "bus9", PhaseType::ABC,
      std::vector<Complex>{bus9Phasor, bus9Phasor * SHIFT_TO_PHASE_B,
                           bus9Phasor * SHIFT_TO_PHASE_C});
  const Complex bus10Phasor = bus10PF->voltage()(0, 0);
  auto bus10EMT = EMT::SimNode::make(
      "bus10", PhaseType::ABC,
      std::vector<Complex>{bus10Phasor, bus10Phasor * SHIFT_TO_PHASE_B,
                           bus10Phasor * SHIFT_TO_PHASE_C});
  const Complex bus11Phasor = bus11PF->voltage()(0, 0);
  auto bus11EMT = EMT::SimNode::make(
      "bus11", PhaseType::ABC,
      std::vector<Complex>{bus11Phasor, bus11Phasor * SHIFT_TO_PHASE_B,
                           bus11Phasor * SHIFT_TO_PHASE_C});
  const Complex bus12Phasor = bus12PF->voltage()(0, 0);
  auto bus12EMT = EMT::SimNode::make(
      "bus12", PhaseType::ABC,
      std::vector<Complex>{bus12Phasor, bus12Phasor * SHIFT_TO_PHASE_B,
                           bus12Phasor * SHIFT_TO_PHASE_C});
  const Complex bus13Phasor = bus13PF->voltage()(0, 0);
  auto bus13EMT = EMT::SimNode::make(
      "bus13", PhaseType::ABC,
      std::vector<Complex>{bus13Phasor, bus13Phasor * SHIFT_TO_PHASE_B,
                           bus13Phasor * SHIFT_TO_PHASE_C});
  const Complex bus14Phasor = bus14PF->voltage()(0, 0);
  auto bus14EMT = EMT::SimNode::make(
      "bus14", PhaseType::ABC,
      std::vector<Complex>{bus14Phasor, bus14Phasor * SHIFT_TO_PHASE_B,
                           bus14Phasor * SHIFT_TO_PHASE_C});
  const Complex bus15Phasor = bus15PF->voltage()(0, 0);
  auto bus15EMT = EMT::SimNode::make(
      "bus15", PhaseType::ABC,
      std::vector<Complex>{bus15Phasor, bus15Phasor * SHIFT_TO_PHASE_B,
                           bus15Phasor * SHIFT_TO_PHASE_C});
  const Complex bus16Phasor = bus16PF->voltage()(0, 0);
  auto bus16EMT = EMT::SimNode::make(
      "bus16", PhaseType::ABC,
      std::vector<Complex>{bus16Phasor, bus16Phasor * SHIFT_TO_PHASE_B,
                           bus16Phasor * SHIFT_TO_PHASE_C});
  const Complex bus17Phasor = bus17PF->voltage()(0, 0);
  auto bus17EMT = EMT::SimNode::make(
      "bus17", PhaseType::ABC,
      std::vector<Complex>{bus17Phasor, bus17Phasor * SHIFT_TO_PHASE_B,
                           bus17Phasor * SHIFT_TO_PHASE_C});
  const Complex bus18Phasor = bus18PF->voltage()(0, 0);
  auto bus18EMT = EMT::SimNode::make(
      "bus18", PhaseType::ABC,
      std::vector<Complex>{bus18Phasor, bus18Phasor * SHIFT_TO_PHASE_B,
                           bus18Phasor * SHIFT_TO_PHASE_C});
  const Complex bus19Phasor = bus19PF->voltage()(0, 0);
  auto bus19EMT = EMT::SimNode::make(
      "bus19", PhaseType::ABC,
      std::vector<Complex>{bus19Phasor, bus19Phasor * SHIFT_TO_PHASE_B,
                           bus19Phasor * SHIFT_TO_PHASE_C});
  const Complex bus20Phasor = bus20PF->voltage()(0, 0);
  auto bus20EMT = EMT::SimNode::make(
      "bus20", PhaseType::ABC,
      std::vector<Complex>{bus20Phasor, bus20Phasor * SHIFT_TO_PHASE_B,
                           bus20Phasor * SHIFT_TO_PHASE_C});
  const Complex bus21Phasor = bus21PF->voltage()(0, 0);
  auto bus21EMT = EMT::SimNode::make(
      "bus21", PhaseType::ABC,
      std::vector<Complex>{bus21Phasor, bus21Phasor * SHIFT_TO_PHASE_B,
                           bus21Phasor * SHIFT_TO_PHASE_C});
  const Complex bus22Phasor = bus22PF->voltage()(0, 0);
  auto bus22EMT = EMT::SimNode::make(
      "bus22", PhaseType::ABC,
      std::vector<Complex>{bus22Phasor, bus22Phasor * SHIFT_TO_PHASE_B,
                           bus22Phasor * SHIFT_TO_PHASE_C});
  const Complex bus23Phasor = bus23PF->voltage()(0, 0);
  auto bus23EMT = EMT::SimNode::make(
      "bus23", PhaseType::ABC,
      std::vector<Complex>{bus23Phasor, bus23Phasor * SHIFT_TO_PHASE_B,
                           bus23Phasor * SHIFT_TO_PHASE_C});
  const Complex bus24Phasor = bus24PF->voltage()(0, 0);
  auto bus24EMT = EMT::SimNode::make(
      "bus24", PhaseType::ABC,
      std::vector<Complex>{bus24Phasor, bus24Phasor * SHIFT_TO_PHASE_B,
                           bus24Phasor * SHIFT_TO_PHASE_C});
  const Complex bus25Phasor = bus25PF->voltage()(0, 0);
  auto bus25EMT = EMT::SimNode::make(
      "bus25", PhaseType::ABC,
      std::vector<Complex>{bus25Phasor, bus25Phasor * SHIFT_TO_PHASE_B,
                           bus25Phasor * SHIFT_TO_PHASE_C});
  const Complex bus26Phasor = bus26PF->voltage()(0, 0);
  auto bus26EMT = EMT::SimNode::make(
      "bus26", PhaseType::ABC,
      std::vector<Complex>{bus26Phasor, bus26Phasor * SHIFT_TO_PHASE_B,
                           bus26Phasor * SHIFT_TO_PHASE_C});
  const Complex bus27Phasor = bus27PF->voltage()(0, 0);
  auto bus27EMT = EMT::SimNode::make(
      "bus27", PhaseType::ABC,
      std::vector<Complex>{bus27Phasor, bus27Phasor * SHIFT_TO_PHASE_B,
                           bus27Phasor * SHIFT_TO_PHASE_C});
  const Complex bus28Phasor = bus28PF->voltage()(0, 0);
  auto bus28EMT = EMT::SimNode::make(
      "bus28", PhaseType::ABC,
      std::vector<Complex>{bus28Phasor, bus28Phasor * SHIFT_TO_PHASE_B,
                           bus28Phasor * SHIFT_TO_PHASE_C});
  const Complex bus29Phasor = bus29PF->voltage()(0, 0);
  auto bus29EMT = EMT::SimNode::make(
      "bus29", PhaseType::ABC,
      std::vector<Complex>{bus29Phasor, bus29Phasor * SHIFT_TO_PHASE_B,
                           bus29Phasor * SHIFT_TO_PHASE_C});
  const Complex bus30Phasor = bus30PF->voltage()(0, 0);
  auto bus30EMT = EMT::SimNode::make(
      "bus30", PhaseType::ABC,
      std::vector<Complex>{bus30Phasor, bus30Phasor * SHIFT_TO_PHASE_B,
                           bus30Phasor * SHIFT_TO_PHASE_C});
  const Complex bus31Phasor = bus31PF->voltage()(0, 0);
  auto bus31EMT = EMT::SimNode::make(
      "bus31", PhaseType::ABC,
      std::vector<Complex>{bus31Phasor, bus31Phasor * SHIFT_TO_PHASE_B,
                           bus31Phasor * SHIFT_TO_PHASE_C});
  const Complex bus32Phasor = bus32PF->voltage()(0, 0);
  auto bus32EMT = EMT::SimNode::make(
      "bus32", PhaseType::ABC,
      std::vector<Complex>{bus32Phasor, bus32Phasor * SHIFT_TO_PHASE_B,
                           bus32Phasor * SHIFT_TO_PHASE_C});
  const Complex bus33Phasor = bus33PF->voltage()(0, 0);
  auto bus33EMT = EMT::SimNode::make(
      "bus33", PhaseType::ABC,
      std::vector<Complex>{bus33Phasor, bus33Phasor * SHIFT_TO_PHASE_B,
                           bus33Phasor * SHIFT_TO_PHASE_C});
  const Complex bus34Phasor = bus34PF->voltage()(0, 0);
  auto bus34EMT = EMT::SimNode::make(
      "bus34", PhaseType::ABC,
      std::vector<Complex>{bus34Phasor, bus34Phasor * SHIFT_TO_PHASE_B,
                           bus34Phasor * SHIFT_TO_PHASE_C});
  const Complex bus35Phasor = bus35PF->voltage()(0, 0);
  auto bus35EMT = EMT::SimNode::make(
      "bus35", PhaseType::ABC,
      std::vector<Complex>{bus35Phasor, bus35Phasor * SHIFT_TO_PHASE_B,
                           bus35Phasor * SHIFT_TO_PHASE_C});
  const Complex bus36Phasor = bus36PF->voltage()(0, 0);
  auto bus36EMT = EMT::SimNode::make(
      "bus36", PhaseType::ABC,
      std::vector<Complex>{bus36Phasor, bus36Phasor * SHIFT_TO_PHASE_B,
                           bus36Phasor * SHIFT_TO_PHASE_C});
  const Complex bus37Phasor = bus37PF->voltage()(0, 0);
  auto bus37EMT = EMT::SimNode::make(
      "bus37", PhaseType::ABC,
      std::vector<Complex>{bus37Phasor, bus37Phasor * SHIFT_TO_PHASE_B,
                           bus37Phasor * SHIFT_TO_PHASE_C});
  const Complex bus38Phasor = bus38PF->voltage()(0, 0);
  auto bus38EMT = EMT::SimNode::make(
      "bus38", PhaseType::ABC,
      std::vector<Complex>{bus38Phasor, bus38Phasor * SHIFT_TO_PHASE_B,
                           bus38Phasor * SHIFT_TO_PHASE_C});
  const Complex bus39Phasor = bus39PF->voltage()(0, 0);
  auto bus39EMT = EMT::SimNode::make(
      "bus39", PhaseType::ABC,
      std::vector<Complex>{bus39Phasor, bus39Phasor * SHIFT_TO_PHASE_B,
                           bus39Phasor * SHIFT_TO_PHASE_C});

  auto sourceEMT = EMT::Ph3::NetworkInjection::make("grid_reference");
  sourceEMT->setParameters(sourceVoltage, frequency);
  sourceEMT->connect({bus31EMT});
  auto generator1EMT = EMT::Ph3::SynchronGeneratorIdeal::make("generator1");
  generator1EMT->connect({bus30EMT});
  auto generator3EMT = EMT::Ph3::SynchronGeneratorIdeal::make("generator3");
  generator3EMT->connect({bus32EMT});
  auto generator4EMT = EMT::Ph3::SynchronGeneratorIdeal::make("generator4");
  generator4EMT->connect({bus33EMT});
  auto generator5EMT = EMT::Ph3::SynchronGeneratorIdeal::make("generator5");
  generator5EMT->connect({bus34EMT});
  auto generator6EMT = EMT::Ph3::SynchronGeneratorIdeal::make("generator6");
  generator6EMT->connect({bus35EMT});
  auto generator7EMT = EMT::Ph3::SynchronGeneratorIdeal::make("generator7");
  generator7EMT->connect({bus36EMT});
  auto generator8EMT = EMT::Ph3::SynchronGeneratorIdeal::make("generator8");
  generator8EMT->connect({bus37EMT});
  auto generator9EMT = EMT::Ph3::SynchronGeneratorIdeal::make("generator9");
  generator9EMT->connect({bus38EMT});
  auto generator10EMT = EMT::Ph3::SynchronGeneratorIdeal::make("generator10");
  generator10EMT->connect({bus39EMT});
  auto line1EMT = EMT::Ph3::PiLine::make("line1");
  line1EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(4.1658749999999998),
      Math::singlePhaseParameterToThreePhase(0.129762407145363),
      Math::singlePhaseParameterToThreePhase(1.557117674694494e-06));
  line1EMT->connect({bus1EMT, bus2EMT});
  auto line2EMT = EMT::Ph3::PiLine::make("line2");
  line2EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(1.19025),
      Math::singlePhaseParameterToThreePhase(0.078930904589636849),
      Math::singlePhaseParameterToThreePhase(1.6714444769155151e-06));
  line2EMT->connect({bus1EMT, bus39EMT});
  auto line3EMT = EMT::Ph3::PiLine::make("line3");
  line3EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(1.5473249999999998),
      Math::singlePhaseParameterToThreePhase(0.047674266372140665),
      Math::singlePhaseParameterToThreePhase(5.7319402595022729e-07));
  line3EMT->connect({bus2EMT, bus3EMT});
  auto line4EMT = EMT::Ph3::PiLine::make("line4");
  line4EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(8.3317499999999995),
      Math::singlePhaseParameterToThreePhase(0.027152231178835078),
      Math::singlePhaseParameterToThreePhase(3.2537452483955355e-07));
  line4EMT->connect({bus2EMT, bus25EMT});
  auto line6EMT = EMT::Ph3::PiLine::make("line6");
  line6EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(1.5473249999999998),
      Math::singlePhaseParameterToThreePhase(0.0672491307103706),
      Math::singlePhaseParameterToThreePhase(4.9341040958546014e-07));
  line6EMT->connect({bus3EMT, bus4EMT});
  auto line7EMT = EMT::Ph3::PiLine::make("line7");
  line7EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(1.3092750000000002),
      Math::singlePhaseParameterToThreePhase(0.041991241241686801),
      Math::singlePhaseParameterToThreePhase(4.7647310555271617e-07));
  line7EMT->connect({bus3EMT, bus18EMT});
  auto line8EMT = EMT::Ph3::PiLine::make("line8");
  line8EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(0.95220000000000005),
      Math::singlePhaseParameterToThreePhase(0.040412623149894071),
      Math::singlePhaseParameterToThreePhase(2.9907713173608288e-07));
  line8EMT->connect({bus4EMT, bus5EMT});
  auto line9EMT = EMT::Ph3::PiLine::make("line9");
  line9EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(0.95220000000000005),
      Math::singlePhaseParameterToThreePhase(0.040728346768252613),
      Math::singlePhaseParameterToThreePhase(3.0799150227963225e-07));
  line9EMT->connect({bus4EMT, bus14EMT});
  auto line10EMT = EMT::Ph3::PiLine::make("line10");
  line10EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(0.23805000000000001),
      Math::singlePhaseParameterToThreePhase(0.008208814077322232),
      Math::singlePhaseParameterToThreePhase(9.6720920397511143e-08));
  line10EMT->connect({bus5EMT, bus6EMT});
  auto line11EMT = EMT::Ph3::PiLine::make("line11");
  line11EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(0.95220000000000005),
      Math::singlePhaseParameterToThreePhase(0.035361045256157311),
      Math::singlePhaseParameterToThreePhase(3.2894027305697341e-07));
  line11EMT->connect({bus5EMT, bus8EMT});
  auto line12EMT = EMT::Ph3::PiLine::make("line12");
  line12EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(0.71414999999999995),
      Math::singlePhaseParameterToThreePhase(0.029046572888986363),
      Math::singlePhaseParameterToThreePhase(2.5183096785527094e-07));
  line12EMT->connect({bus6EMT, bus7EMT});
  auto line13EMT = EMT::Ph3::PiLine::make("line13");
  line13EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(0.833175),
      Math::singlePhaseParameterToThreePhase(0.025889336705400893),
      Math::singlePhaseParameterToThreePhase(3.0955151712475341e-07));
  line13EMT->connect({bus6EMT, bus11EMT});
  auto line15EMT = EMT::Ph3::PiLine::make("line15");
  line15EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(0.47610000000000002),
      Math::singlePhaseParameterToThreePhase(0.014523286444493182),
      Math::singlePhaseParameterToThreePhase(1.7383022559921359e-07));
  line15EMT->connect({bus7EMT, bus8EMT});
  auto line16EMT = EMT::Ph3::PiLine::make("line16");
  line16EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(2.7375750000000001),
      Math::singlePhaseParameterToThreePhase(0.11460767346415271),
      Math::singlePhaseParameterToThreePhase(8.4775663869154935e-07));
  line16EMT->connect({bus8EMT, bus9EMT});
  auto line17EMT = EMT::Ph3::PiLine::make("line17");
  line17EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(1.19025),
      Math::singlePhaseParameterToThreePhase(0.078930904589636849),
      Math::singlePhaseParameterToThreePhase(2.6743111630648242e-06));
  line17EMT->connect({bus9EMT, bus39EMT});
  auto line18EMT = EMT::Ph3::PiLine::make("line18");
  line18EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(0.47610000000000002),
      Math::singlePhaseParameterToThreePhase(0.013576115589417539),
      Math::singlePhaseParameterToThreePhase(1.6246440315618811e-07));
  line18EMT->connect({bus10EMT, bus11EMT});
  auto line19EMT = EMT::Ph3::PiLine::make("line19");
  line19EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(0.47610000000000002),
      Math::singlePhaseParameterToThreePhase(0.013576115589417539),
      Math::singlePhaseParameterToThreePhase(1.6246440315618811e-07));
  line19EMT->connect({bus10EMT, bus13EMT});
  auto line23EMT = EMT::Ph3::PiLine::make("line23");
  line23EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(1.0712249999999999),
      Math::singlePhaseParameterToThreePhase(0.031888085454213282),
      Math::singlePhaseParameterToThreePhase(3.8398651116339105e-07));
  line23EMT->connect({bus13EMT, bus14EMT});
  auto line24EMT = EMT::Ph3::PiLine::make("line24");
  line24EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(2.1424499999999997),
      Math::singlePhaseParameterToThreePhase(0.068512025183804781),
      Math::singlePhaseParameterToThreePhase(8.1566490473477148e-07));
  line24EMT->connect({bus14EMT, bus15EMT});
  auto line25EMT = EMT::Ph3::PiLine::make("line25");
  line25EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(1.0712249999999999),
      Math::singlePhaseParameterToThreePhase(0.029678020125703457),
      Math::singlePhaseParameterToThreePhase(3.8108934073673747e-07));
  line25EMT->connect({bus15EMT, bus16EMT});
  auto line26EMT = EMT::Ph3::PiLine::make("line26");
  line26EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(0.833175),
      Math::singlePhaseParameterToThreePhase(0.02809940203391072),
      Math::singlePhaseParameterToThreePhase(2.9907713173608288e-07));
  line26EMT->connect({bus16EMT, bus17EMT});
  auto line27EMT = EMT::Ph3::PiLine::make("line27");
  line27EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(1.9044000000000001),
      Math::singlePhaseParameterToThreePhase(0.061566105579916743),
      Math::singlePhaseParameterToThreePhase(6.7749216130975541e-07));
  line27EMT->connect({bus16EMT, bus19EMT});
  auto line28EMT = EMT::Ph3::PiLine::make("line28");
  line28EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(0.95220000000000005),
      Math::singlePhaseParameterToThreePhase(0.042622688478403899),
      Math::singlePhaseParameterToThreePhase(5.6784540362409773e-07));
  line28EMT->connect({bus16EMT, bus21EMT});
  auto line29EMT = EMT::Ph3::PiLine::make("line29");
  line29EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(0.35707499999999998),
      Math::singlePhaseParameterToThreePhase(0.018627693483154299),
      Math::singlePhaseParameterToThreePhase(1.5154429924034006e-07));
  line29EMT->connect({bus16EMT, bus24EMT});
  auto line30EMT = EMT::Ph3::PiLine::make("line30");
  line30EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(0.833175),
      Math::singlePhaseParameterToThreePhase(0.025889336705400893),
      Math::singlePhaseParameterToThreePhase(2.9395136867354191e-07));
  line30EMT->connect({bus17EMT, bus18EMT});
  auto line31EMT = EMT::Ph3::PiLine::make("line31");
  line31EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(1.5473249999999998),
      Math::singlePhaseParameterToThreePhase(0.054620185976028697),
      Math::singlePhaseParameterToThreePhase(7.1671539170137291e-07));
  line31EMT->connect({bus17EMT, bus27EMT});
  auto line35EMT = EMT::Ph3::PiLine::make("line35");
  line35EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(0.95220000000000005),
      Math::singlePhaseParameterToThreePhase(0.044201306570196636),
      Math::singlePhaseParameterToThreePhase(5.7163401110510618e-07));
  line35EMT->connect({bus21EMT, bus22EMT});
  auto line36EMT = EMT::Ph3::PiLine::make("line36");
  line36EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(0.71414999999999995),
      Math::singlePhaseParameterToThreePhase(0.030309467362420548),
      Math::singlePhaseParameterToThreePhase(4.1139820058480544e-07));
  line36EMT->connect({bus22EMT, bus23EMT});
  auto line38EMT = EMT::Ph3::PiLine::make("line38");
  line38EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(2.6185500000000004),
      Math::singlePhaseParameterToThreePhase(0.1105032664254916),
      Math::singlePhaseParameterToThreePhase(8.0452194155533466e-07));
  line38EMT->connect({bus23EMT, bus24EMT});
  auto line39EMT = EMT::Ph3::PiLine::make("line39");
  line39EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(0.59512500000000002),
      Math::singlePhaseParameterToThreePhase(0.085876824193524895),
      Math::singlePhaseParameterToThreePhase(9.9999999999999998e-13));
  line39EMT->connect({bus23EMT, bus36EMT});
  auto line40EMT = EMT::Ph3::PiLine::make("line40");
  line40EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(3.8088000000000002),
      Math::singlePhaseParameterToThreePhase(0.10197872872981081),
      Math::singlePhaseParameterToThreePhase(1.1833826896561847e-06));
  line40EMT->connect({bus25EMT, bus26EMT});
  auto line42EMT = EMT::Ph3::PiLine::make("line42");
  line42EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(1.66635),
      Math::singlePhaseParameterToThreePhase(0.04641137189870647),
      Math::singlePhaseParameterToThreePhase(5.339707955586099e-07));
  line42EMT->connect({bus26EMT, bus27EMT});
  auto line43EMT = EMT::Ph3::PiLine::make("line43");
  line43EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(5.1180750000000002),
      Math::singlePhaseParameterToThreePhase(0.14965299510195146),
      Math::singlePhaseParameterToThreePhase(1.7387479745193133e-06));
  line43EMT->connect({bus26EMT, bus28EMT});
  auto line44EMT = EMT::Ph3::PiLine::make("line44");
  line44EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(6.7844250000000006),
      Math::singlePhaseParameterToThreePhase(0.19732726147409213),
      Math::singlePhaseParameterToThreePhase(2.2932218223280864e-06));
  line44EMT->connect({bus26EMT, bus29EMT});
  auto line45EMT = EMT::Ph3::PiLine::make("line45");
  line45EMT->setParameters(
      Math::singlePhaseParameterToThreePhase(1.66635),
      Math::singlePhaseParameterToThreePhase(0.047674266372140665),
      Math::singlePhaseParameterToThreePhase(5.5491956633595096e-07));
  line45EMT->connect({bus28EMT, bus29EMT});
  auto transformer5EMT = EMT::Ph3::Transformer::make(
      "transformer5", "transformer5", Logger::Level::off, true);
  transformer5EMT->setParameters(
      345000, 345000, 100000000, 1, 0,
      Math::singlePhaseParameterToThreePhase(1.0000000000000001e-09),
      Math::singlePhaseParameterToThreePhase(0.057145974922897087));
  transformer5EMT->connect({bus2EMT, bus30EMT});
  auto transformer14EMT = EMT::Ph3::Transformer::make(
      "transformer14", "transformer14", Logger::Level::off, true);
  transformer14EMT->setParameters(
      345000, 345000, 100000000, 1, 0,
      Math::singlePhaseParameterToThreePhase(1.0000000000000001e-09),
      Math::singlePhaseParameterToThreePhase(0.078930904589636849));
  transformer14EMT->connect({bus6EMT, bus31EMT});
  auto transformer20EMT = EMT::Ph3::Transformer::make(
      "transformer20", "transformer20", Logger::Level::off, true);
  transformer20EMT->setParameters(
      345000, 345000, 100000000, 1, 0,
      Math::singlePhaseParameterToThreePhase(1.0000000000000001e-09),
      Math::singlePhaseParameterToThreePhase(0.06314472367170948));
  transformer20EMT->connect({bus10EMT, bus32EMT});
  auto transformer21EMT = EMT::Ph3::Transformer::make(
      "transformer21", "transformer21", Logger::Level::off, true);
  transformer21EMT->setParameters(
      345000, 345000, 100000000, 1, 0,
      Math::singlePhaseParameterToThreePhase(1.9044000000000001),
      Math::singlePhaseParameterToThreePhase(0.13733977398596811));
  transformer21EMT->connect({bus12EMT, bus11EMT});
  auto transformer22EMT = EMT::Ph3::Transformer::make(
      "transformer22", "transformer22", Logger::Level::off, true);
  transformer22EMT->setParameters(
      345000, 345000, 100000000, 1, 0,
      Math::singlePhaseParameterToThreePhase(1.9044000000000001),
      Math::singlePhaseParameterToThreePhase(0.13733977398596811));
  transformer22EMT->connect({bus12EMT, bus13EMT});
  auto transformer32EMT = EMT::Ph3::Transformer::make(
      "transformer32", "transformer32", Logger::Level::off, true);
  transformer32EMT->setParameters(
      345000, 345000, 100000000, 1, 0,
      Math::singlePhaseParameterToThreePhase(0.833175),
      Math::singlePhaseParameterToThreePhase(0.043569859333479545));
  transformer32EMT->connect({bus19EMT, bus20EMT});
  auto transformer33EMT = EMT::Ph3::Transformer::make(
      "transformer33", "transformer33", Logger::Level::off, true);
  transformer33EMT->setParameters(
      345000, 345000, 100000000, 1, 0,
      Math::singlePhaseParameterToThreePhase(0.833175),
      Math::singlePhaseParameterToThreePhase(0.044832753806913733));
  transformer33EMT->connect({bus19EMT, bus33EMT});
  auto transformer34EMT = EMT::Ph3::Transformer::make(
      "transformer34", "transformer34", Logger::Level::off, true);
  transformer34EMT->setParameters(
      345000, 345000, 100000000, 1, 0,
      Math::singlePhaseParameterToThreePhase(1.0712249999999999),
      Math::singlePhaseParameterToThreePhase(0.056830251304538532));
  transformer34EMT->connect({bus20EMT, bus34EMT});
  auto transformer37EMT = EMT::Ph3::Transformer::make(
      "transformer37", "transformer37", Logger::Level::off, true);
  transformer37EMT->setParameters(
      345000, 345000, 100000000, 1, 0,
      Math::singlePhaseParameterToThreePhase(1.0000000000000001e-09),
      Math::singlePhaseParameterToThreePhase(0.045148477425272282));
  transformer37EMT->connect({bus22EMT, bus35EMT});
  auto transformer41EMT = EMT::Ph3::Transformer::make(
      "transformer41", "transformer41", Logger::Level::off, true);
  transformer41EMT->setParameters(
      345000, 345000, 100000000, 1, 0,
      Math::singlePhaseParameterToThreePhase(0.71414999999999995),
      Math::singlePhaseParameterToThreePhase(0.073247879459182999));
  transformer41EMT->connect({bus25EMT, bus37EMT});
  auto transformer46EMT = EMT::Ph3::Transformer::make(
      "transformer46", "transformer46", Logger::Level::off, true);
  transformer46EMT->setParameters(
      345000, 345000, 100000000, 1, 0,
      Math::singlePhaseParameterToThreePhase(0.95220000000000005),
      Math::singlePhaseParameterToThreePhase(0.049252884463933388));
  transformer46EMT->connect({bus29EMT, bus38EMT});
  auto load_bus1EMT = EMT::Ph3::PQLoad::make("load_bus1");
  load_bus1EMT->setParameters(97600000, 44200000, nominalVoltage);
  load_bus1EMT->connect({bus1EMT});
  auto load_bus3EMT = EMT::Ph3::PQLoad::make("load_bus3");
  load_bus3EMT->setParameters(322000000, 2400000, nominalVoltage);
  load_bus3EMT->connect({bus3EMT});
  auto load_bus4EMT = EMT::Ph3::PQLoad::make("load_bus4");
  load_bus4EMT->setParameters(500000000, 184000000, nominalVoltage);
  load_bus4EMT->connect({bus4EMT});
  auto load_bus7EMT = EMT::Ph3::PQLoad::make("load_bus7");
  load_bus7EMT->setParameters(233800000, 84000000, nominalVoltage);
  load_bus7EMT->connect({bus7EMT});
  auto load_bus8EMT = EMT::Ph3::PQLoad::make("load_bus8");
  load_bus8EMT->setParameters(522000000, 176600000, nominalVoltage);
  load_bus8EMT->connect({bus8EMT});
  auto load_bus9EMT = EMT::Ph3::PQLoad::make("load_bus9");
  load_bus9EMT->setParameters(6500000, -66600000, nominalVoltage);
  load_bus9EMT->connect({bus9EMT});
  auto load_bus12EMT = EMT::Ph3::PQLoad::make("load_bus12");
  load_bus12EMT->setParameters(8530000, 88000000, nominalVoltage);
  load_bus12EMT->connect({bus12EMT});
  auto load_bus15EMT = EMT::Ph3::PQLoad::make("load_bus15");
  load_bus15EMT->setParameters(320000000, 153000000, nominalVoltage);
  load_bus15EMT->connect({bus15EMT});
  auto load_bus16EMT = EMT::Ph3::PQLoad::make("load_bus16");
  load_bus16EMT->setParameters(329000000, 32299999.999999996, nominalVoltage);
  load_bus16EMT->connect({bus16EMT});
  auto load_bus18EMT = EMT::Ph3::PQLoad::make("load_bus18");
  load_bus18EMT->setParameters(158000000, 30000000, nominalVoltage);
  load_bus18EMT->connect({bus18EMT});
  auto load_bus20EMT = EMT::Ph3::PQLoad::make("load_bus20");
  load_bus20EMT->setParameters(680000000, 103000000, nominalVoltage);
  load_bus20EMT->connect({bus20EMT});
  auto load_bus21EMT = EMT::Ph3::PQLoad::make("load_bus21");
  load_bus21EMT->setParameters(274000000, 115000000, nominalVoltage);
  load_bus21EMT->connect({bus21EMT});
  auto load_bus23EMT = EMT::Ph3::PQLoad::make("load_bus23");
  load_bus23EMT->setParameters(247500000, 84600000, nominalVoltage);
  load_bus23EMT->connect({bus23EMT});
  auto load_bus24EMT = EMT::Ph3::PQLoad::make("load_bus24");
  load_bus24EMT->setParameters(308600000, -92200000, nominalVoltage);
  load_bus24EMT->connect({bus24EMT});
  auto load_bus25EMT = EMT::Ph3::PQLoad::make("load_bus25");
  load_bus25EMT->setParameters(224000000, 47200000, nominalVoltage);
  load_bus25EMT->connect({bus25EMT});
  auto load_bus26EMT = EMT::Ph3::PQLoad::make("load_bus26");
  load_bus26EMT->setParameters(139000000, 17000000, nominalVoltage);
  load_bus26EMT->connect({bus26EMT});
  auto load_bus27EMT = EMT::Ph3::PQLoad::make("load_bus27");
  load_bus27EMT->setParameters(281000000, 75500000, nominalVoltage);
  load_bus27EMT->connect({bus27EMT});
  auto load_bus28EMT = EMT::Ph3::PQLoad::make("load_bus28");
  load_bus28EMT->setParameters(206000000, 27600000, nominalVoltage);
  load_bus28EMT->connect({bus28EMT});
  auto load_bus29EMT = EMT::Ph3::PQLoad::make("load_bus29");
  load_bus29EMT->setParameters(283500000, 26900000, nominalVoltage);
  load_bus29EMT->connect({bus29EMT});
  auto load_bus31EMT = EMT::Ph3::PQLoad::make("load_bus31");
  load_bus31EMT->setParameters(9200000, 4600000, nominalVoltage);
  load_bus31EMT->connect({bus31EMT});
  auto load_bus39EMT = EMT::Ph3::PQLoad::make("load_bus39");
  load_bus39EMT->setParameters(1104000000, 250000000, nominalVoltage);
  load_bus39EMT->connect({bus39EMT});

  SystemComponentList componentsEMT;
  componentsEMT.push_back(sourceEMT);
  componentsEMT.push_back(line1EMT);
  componentsEMT.push_back(line2EMT);
  componentsEMT.push_back(line3EMT);
  componentsEMT.push_back(line4EMT);
  componentsEMT.push_back(line6EMT);
  componentsEMT.push_back(line7EMT);
  componentsEMT.push_back(line8EMT);
  componentsEMT.push_back(line9EMT);
  componentsEMT.push_back(line10EMT);
  componentsEMT.push_back(line11EMT);
  componentsEMT.push_back(line12EMT);
  componentsEMT.push_back(line13EMT);
  componentsEMT.push_back(line15EMT);
  componentsEMT.push_back(line16EMT);
  componentsEMT.push_back(line17EMT);
  componentsEMT.push_back(line18EMT);
  componentsEMT.push_back(line19EMT);
  componentsEMT.push_back(line23EMT);
  componentsEMT.push_back(line24EMT);
  componentsEMT.push_back(line25EMT);
  componentsEMT.push_back(line26EMT);
  componentsEMT.push_back(line27EMT);
  componentsEMT.push_back(line28EMT);
  componentsEMT.push_back(line29EMT);
  componentsEMT.push_back(line30EMT);
  componentsEMT.push_back(line31EMT);
  componentsEMT.push_back(line35EMT);
  componentsEMT.push_back(line36EMT);
  componentsEMT.push_back(line38EMT);
  componentsEMT.push_back(line39EMT);
  componentsEMT.push_back(line40EMT);
  componentsEMT.push_back(line42EMT);
  componentsEMT.push_back(line43EMT);
  componentsEMT.push_back(line44EMT);
  componentsEMT.push_back(line45EMT);
  componentsEMT.push_back(transformer5EMT);
  componentsEMT.push_back(transformer14EMT);
  componentsEMT.push_back(transformer20EMT);
  componentsEMT.push_back(transformer21EMT);
  componentsEMT.push_back(transformer22EMT);
  componentsEMT.push_back(transformer32EMT);
  componentsEMT.push_back(transformer33EMT);
  componentsEMT.push_back(transformer34EMT);
  componentsEMT.push_back(transformer37EMT);
  componentsEMT.push_back(transformer41EMT);
  componentsEMT.push_back(transformer46EMT);
  componentsEMT.push_back(load_bus1EMT);
  componentsEMT.push_back(load_bus3EMT);
  componentsEMT.push_back(load_bus4EMT);
  componentsEMT.push_back(load_bus7EMT);
  componentsEMT.push_back(load_bus8EMT);
  componentsEMT.push_back(load_bus9EMT);
  componentsEMT.push_back(load_bus12EMT);
  componentsEMT.push_back(load_bus15EMT);
  componentsEMT.push_back(load_bus16EMT);
  componentsEMT.push_back(load_bus18EMT);
  componentsEMT.push_back(load_bus20EMT);
  componentsEMT.push_back(load_bus21EMT);
  componentsEMT.push_back(load_bus23EMT);
  componentsEMT.push_back(load_bus24EMT);
  componentsEMT.push_back(load_bus25EMT);
  componentsEMT.push_back(load_bus26EMT);
  componentsEMT.push_back(load_bus27EMT);
  componentsEMT.push_back(load_bus28EMT);
  componentsEMT.push_back(load_bus29EMT);
  componentsEMT.push_back(load_bus31EMT);
  componentsEMT.push_back(load_bus39EMT);
  componentsEMT.push_back(generator1EMT);
  componentsEMT.push_back(generator3EMT);
  componentsEMT.push_back(generator4EMT);
  componentsEMT.push_back(generator5EMT);
  componentsEMT.push_back(generator6EMT);
  componentsEMT.push_back(generator7EMT);
  componentsEMT.push_back(generator8EMT);
  componentsEMT.push_back(generator9EMT);
  componentsEMT.push_back(generator10EMT);
  auto systemEMT = SystemTopology(
      frequency,
      SystemNodeList{bus1EMT,  bus2EMT,  bus3EMT,  bus4EMT,  bus5EMT,  bus6EMT,
                     bus7EMT,  bus8EMT,  bus9EMT,  bus10EMT, bus11EMT, bus12EMT,
                     bus13EMT, bus14EMT, bus15EMT, bus16EMT, bus17EMT, bus18EMT,
                     bus19EMT, bus20EMT, bus21EMT, bus22EMT, bus23EMT, bus24EMT,
                     bus25EMT, bus26EMT, bus27EMT, bus28EMT, bus29EMT, bus30EMT,
                     bus31EMT, bus32EMT, bus33EMT, bus34EMT, bus35EMT, bus36EMT,
                     bus37EMT, bus38EMT, bus39EMT},
      componentsEMT);
  systemEMT.initWithPowerflow(systemPF, Domain::EMT);
  Logger::setLogDir("logs");
  auto logger = DataLogger::make(String("Canvas_EMT"));
  logger->logAttribute("v_bus1", bus1EMT->attribute("v"));
  logger->logAttribute("v_bus2", bus2EMT->attribute("v"));
  logger->logAttribute("v_bus3", bus3EMT->attribute("v"));
  logger->logAttribute("v_bus4", bus4EMT->attribute("v"));
  logger->logAttribute("v_bus5", bus5EMT->attribute("v"));
  logger->logAttribute("v_bus6", bus6EMT->attribute("v"));
  logger->logAttribute("v_bus7", bus7EMT->attribute("v"));
  logger->logAttribute("v_bus8", bus8EMT->attribute("v"));
  logger->logAttribute("v_bus9", bus9EMT->attribute("v"));
  logger->logAttribute("v_bus10", bus10EMT->attribute("v"));
  logger->logAttribute("v_bus11", bus11EMT->attribute("v"));
  logger->logAttribute("v_bus12", bus12EMT->attribute("v"));
  logger->logAttribute("v_bus13", bus13EMT->attribute("v"));
  logger->logAttribute("v_bus14", bus14EMT->attribute("v"));
  logger->logAttribute("v_bus15", bus15EMT->attribute("v"));
  logger->logAttribute("v_bus16", bus16EMT->attribute("v"));
  logger->logAttribute("v_bus17", bus17EMT->attribute("v"));
  logger->logAttribute("v_bus18", bus18EMT->attribute("v"));
  logger->logAttribute("v_bus19", bus19EMT->attribute("v"));
  logger->logAttribute("v_bus20", bus20EMT->attribute("v"));
  logger->logAttribute("v_bus21", bus21EMT->attribute("v"));
  logger->logAttribute("v_bus22", bus22EMT->attribute("v"));
  logger->logAttribute("v_bus23", bus23EMT->attribute("v"));
  logger->logAttribute("v_bus24", bus24EMT->attribute("v"));
  logger->logAttribute("v_bus25", bus25EMT->attribute("v"));
  logger->logAttribute("v_bus26", bus26EMT->attribute("v"));
  logger->logAttribute("v_bus27", bus27EMT->attribute("v"));
  logger->logAttribute("v_bus28", bus28EMT->attribute("v"));
  logger->logAttribute("v_bus29", bus29EMT->attribute("v"));
  logger->logAttribute("v_bus30", bus30EMT->attribute("v"));
  logger->logAttribute("v_bus31", bus31EMT->attribute("v"));
  logger->logAttribute("v_bus32", bus32EMT->attribute("v"));
  logger->logAttribute("v_bus33", bus33EMT->attribute("v"));
  logger->logAttribute("v_bus34", bus34EMT->attribute("v"));
  logger->logAttribute("v_bus35", bus35EMT->attribute("v"));
  logger->logAttribute("v_bus36", bus36EMT->attribute("v"));
  logger->logAttribute("v_bus37", bus37EMT->attribute("v"));
  logger->logAttribute("v_bus38", bus38EMT->attribute("v"));
  logger->logAttribute("v_bus39", bus39EMT->attribute("v"));
  logger->logAttribute("i_grid_reference", sourceEMT->attribute("i_intf"));
  logger->logAttribute("i_line1", line1EMT->attribute("i_intf"));
  logger->logAttribute("i_line2", line2EMT->attribute("i_intf"));
  logger->logAttribute("i_line3", line3EMT->attribute("i_intf"));
  logger->logAttribute("i_line4", line4EMT->attribute("i_intf"));
  logger->logAttribute("i_line6", line6EMT->attribute("i_intf"));
  logger->logAttribute("i_line7", line7EMT->attribute("i_intf"));
  logger->logAttribute("i_line8", line8EMT->attribute("i_intf"));
  logger->logAttribute("i_line9", line9EMT->attribute("i_intf"));
  logger->logAttribute("i_line10", line10EMT->attribute("i_intf"));
  logger->logAttribute("i_line11", line11EMT->attribute("i_intf"));
  logger->logAttribute("i_line12", line12EMT->attribute("i_intf"));
  logger->logAttribute("i_line13", line13EMT->attribute("i_intf"));
  logger->logAttribute("i_line15", line15EMT->attribute("i_intf"));
  logger->logAttribute("i_line16", line16EMT->attribute("i_intf"));
  logger->logAttribute("i_line17", line17EMT->attribute("i_intf"));
  logger->logAttribute("i_line18", line18EMT->attribute("i_intf"));
  logger->logAttribute("i_line19", line19EMT->attribute("i_intf"));
  logger->logAttribute("i_line23", line23EMT->attribute("i_intf"));
  logger->logAttribute("i_line24", line24EMT->attribute("i_intf"));
  logger->logAttribute("i_line25", line25EMT->attribute("i_intf"));
  logger->logAttribute("i_line26", line26EMT->attribute("i_intf"));
  logger->logAttribute("i_line27", line27EMT->attribute("i_intf"));
  logger->logAttribute("i_line28", line28EMT->attribute("i_intf"));
  logger->logAttribute("i_line29", line29EMT->attribute("i_intf"));
  logger->logAttribute("i_line30", line30EMT->attribute("i_intf"));
  logger->logAttribute("i_line31", line31EMT->attribute("i_intf"));
  logger->logAttribute("i_line35", line35EMT->attribute("i_intf"));
  logger->logAttribute("i_line36", line36EMT->attribute("i_intf"));
  logger->logAttribute("i_line38", line38EMT->attribute("i_intf"));
  logger->logAttribute("i_line39", line39EMT->attribute("i_intf"));
  logger->logAttribute("i_line40", line40EMT->attribute("i_intf"));
  logger->logAttribute("i_line42", line42EMT->attribute("i_intf"));
  logger->logAttribute("i_line43", line43EMT->attribute("i_intf"));
  logger->logAttribute("i_line44", line44EMT->attribute("i_intf"));
  logger->logAttribute("i_line45", line45EMT->attribute("i_intf"));
  logger->logAttribute("i_transformer5", transformer5EMT->attribute("i_intf"));
  logger->logAttribute("i_transformer14",
                       transformer14EMT->attribute("i_intf"));
  logger->logAttribute("i_transformer20",
                       transformer20EMT->attribute("i_intf"));
  logger->logAttribute("i_transformer21",
                       transformer21EMT->attribute("i_intf"));
  logger->logAttribute("i_transformer22",
                       transformer22EMT->attribute("i_intf"));
  logger->logAttribute("i_transformer32",
                       transformer32EMT->attribute("i_intf"));
  logger->logAttribute("i_transformer33",
                       transformer33EMT->attribute("i_intf"));
  logger->logAttribute("i_transformer34",
                       transformer34EMT->attribute("i_intf"));
  logger->logAttribute("i_transformer37",
                       transformer37EMT->attribute("i_intf"));
  logger->logAttribute("i_transformer41",
                       transformer41EMT->attribute("i_intf"));
  logger->logAttribute("i_transformer46",
                       transformer46EMT->attribute("i_intf"));
  logger->logAttribute("i_load_bus1", load_bus1EMT->attribute("i_intf"));
  logger->logAttribute("p_load_bus1", load_bus1EMT->attribute("P"));
  logger->logAttribute("q_load_bus1", load_bus1EMT->attribute("Q"));
  logger->logAttribute("i_load_bus3", load_bus3EMT->attribute("i_intf"));
  logger->logAttribute("p_load_bus3", load_bus3EMT->attribute("P"));
  logger->logAttribute("q_load_bus3", load_bus3EMT->attribute("Q"));
  logger->logAttribute("i_load_bus4", load_bus4EMT->attribute("i_intf"));
  logger->logAttribute("p_load_bus4", load_bus4EMT->attribute("P"));
  logger->logAttribute("q_load_bus4", load_bus4EMT->attribute("Q"));
  logger->logAttribute("i_load_bus7", load_bus7EMT->attribute("i_intf"));
  logger->logAttribute("p_load_bus7", load_bus7EMT->attribute("P"));
  logger->logAttribute("q_load_bus7", load_bus7EMT->attribute("Q"));
  logger->logAttribute("i_load_bus8", load_bus8EMT->attribute("i_intf"));
  logger->logAttribute("p_load_bus8", load_bus8EMT->attribute("P"));
  logger->logAttribute("q_load_bus8", load_bus8EMT->attribute("Q"));
  logger->logAttribute("i_load_bus9", load_bus9EMT->attribute("i_intf"));
  logger->logAttribute("p_load_bus9", load_bus9EMT->attribute("P"));
  logger->logAttribute("q_load_bus9", load_bus9EMT->attribute("Q"));
  logger->logAttribute("i_load_bus12", load_bus12EMT->attribute("i_intf"));
  logger->logAttribute("p_load_bus12", load_bus12EMT->attribute("P"));
  logger->logAttribute("q_load_bus12", load_bus12EMT->attribute("Q"));
  logger->logAttribute("i_load_bus15", load_bus15EMT->attribute("i_intf"));
  logger->logAttribute("p_load_bus15", load_bus15EMT->attribute("P"));
  logger->logAttribute("q_load_bus15", load_bus15EMT->attribute("Q"));
  logger->logAttribute("i_load_bus16", load_bus16EMT->attribute("i_intf"));
  logger->logAttribute("p_load_bus16", load_bus16EMT->attribute("P"));
  logger->logAttribute("q_load_bus16", load_bus16EMT->attribute("Q"));
  logger->logAttribute("i_load_bus18", load_bus18EMT->attribute("i_intf"));
  logger->logAttribute("p_load_bus18", load_bus18EMT->attribute("P"));
  logger->logAttribute("q_load_bus18", load_bus18EMT->attribute("Q"));
  logger->logAttribute("i_load_bus20", load_bus20EMT->attribute("i_intf"));
  logger->logAttribute("p_load_bus20", load_bus20EMT->attribute("P"));
  logger->logAttribute("q_load_bus20", load_bus20EMT->attribute("Q"));
  logger->logAttribute("i_load_bus21", load_bus21EMT->attribute("i_intf"));
  logger->logAttribute("p_load_bus21", load_bus21EMT->attribute("P"));
  logger->logAttribute("q_load_bus21", load_bus21EMT->attribute("Q"));
  logger->logAttribute("i_load_bus23", load_bus23EMT->attribute("i_intf"));
  logger->logAttribute("p_load_bus23", load_bus23EMT->attribute("P"));
  logger->logAttribute("q_load_bus23", load_bus23EMT->attribute("Q"));
  logger->logAttribute("i_load_bus24", load_bus24EMT->attribute("i_intf"));
  logger->logAttribute("p_load_bus24", load_bus24EMT->attribute("P"));
  logger->logAttribute("q_load_bus24", load_bus24EMT->attribute("Q"));
  logger->logAttribute("i_load_bus25", load_bus25EMT->attribute("i_intf"));
  logger->logAttribute("p_load_bus25", load_bus25EMT->attribute("P"));
  logger->logAttribute("q_load_bus25", load_bus25EMT->attribute("Q"));
  logger->logAttribute("i_load_bus26", load_bus26EMT->attribute("i_intf"));
  logger->logAttribute("p_load_bus26", load_bus26EMT->attribute("P"));
  logger->logAttribute("q_load_bus26", load_bus26EMT->attribute("Q"));
  logger->logAttribute("i_load_bus27", load_bus27EMT->attribute("i_intf"));
  logger->logAttribute("p_load_bus27", load_bus27EMT->attribute("P"));
  logger->logAttribute("q_load_bus27", load_bus27EMT->attribute("Q"));
  logger->logAttribute("i_load_bus28", load_bus28EMT->attribute("i_intf"));
  logger->logAttribute("p_load_bus28", load_bus28EMT->attribute("P"));
  logger->logAttribute("q_load_bus28", load_bus28EMT->attribute("Q"));
  logger->logAttribute("i_load_bus29", load_bus29EMT->attribute("i_intf"));
  logger->logAttribute("p_load_bus29", load_bus29EMT->attribute("P"));
  logger->logAttribute("q_load_bus29", load_bus29EMT->attribute("Q"));
  logger->logAttribute("i_load_bus31", load_bus31EMT->attribute("i_intf"));
  logger->logAttribute("p_load_bus31", load_bus31EMT->attribute("P"));
  logger->logAttribute("q_load_bus31", load_bus31EMT->attribute("Q"));
  logger->logAttribute("i_load_bus39", load_bus39EMT->attribute("i_intf"));
  logger->logAttribute("p_load_bus39", load_bus39EMT->attribute("P"));
  logger->logAttribute("q_load_bus39", load_bus39EMT->attribute("Q"));
  logger->logAttribute("i_generator1", generator1EMT->attribute("i_intf"));
  logger->logAttribute("i_generator3", generator3EMT->attribute("i_intf"));
  logger->logAttribute("i_generator4", generator4EMT->attribute("i_intf"));
  logger->logAttribute("i_generator5", generator5EMT->attribute("i_intf"));
  logger->logAttribute("i_generator6", generator6EMT->attribute("i_intf"));
  logger->logAttribute("i_generator7", generator7EMT->attribute("i_intf"));
  logger->logAttribute("i_generator8", generator8EMT->attribute("i_intf"));
  logger->logAttribute("i_generator9", generator9EMT->attribute("i_intf"));
  logger->logAttribute("i_generator10", generator10EMT->attribute("i_intf"));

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
