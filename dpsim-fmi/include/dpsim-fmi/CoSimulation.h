// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <dpsim-fmi/ModelExchange.h>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace DPsim::FMI {

/// Options for importing an FMI 2.0 or FMI 3.0 Co-Simulation FMU.
struct CoSimulationOptions {
  bool loggingOn = false;
  /// Reinitialize the FMU with terminal voltages transferred from the
  /// connected network's initialized nodes (for example after
  /// SystemTopology::initWithPowerflow). The FMU's own initialization
  /// equations determine its internal state; additional operating-point
  /// inputs must be supplied through the normal FMU input configuration.
  /// Requires the FMU to export Reset.
  bool initializeFromPowerflow = false;
  /// Permit checkpoint/replay of CS communication steps. The FMU must export
  /// get/set/free FMU-state functions and advertise canGetAndSetFMUState.
  bool enableRollback = false;
};

/// Persistent FMI Co-Simulation instance. Inputs are set at a communication
/// point and `doStep` advances the FMU exactly once over the requested
/// interval. Optional FMU-state checkpoints let an electrical component
/// replay trial steps during implicit network coupling; they do not expose the
/// FMU's internal continuous states to DPsim.
class CoSimulation final {
public:
  class Backend;
  using Ptr = std::shared_ptr<CoSimulation>;

private:
  std::unique_ptr<Backend> mImpl;
  bool mInitializeFromPowerflow = false;

public:
  explicit CoSimulation(const std::string &path,
                        CoSimulationOptions options = {});
  CoSimulation(const std::string &path, const std::vector<ScalarInput> &inputs,
               CoSimulationOptions options = {});
  ~CoSimulation();
  CoSimulation(const CoSimulation &) = delete;
  CoSimulation &operator=(const CoSimulation &) = delete;

  const ModelDescription &description() const;
  bool initializeFromPowerflow() const { return mInitializeFromPowerflow; }
  const CPS::Matrix &inputs() const;
  const CPS::Matrix &outputs() const;
  double time() const;
  bool supportsRollback() const;
  /// Save, restore repeatedly, and discard one accepted CS communication
  /// point. These calls are opt-in; ordinary doStep behavior is unchanged.
  void saveCheckpoint();
  void restoreCheckpoint();
  void discardCheckpoint();
  void setInputs(const CPS::Matrix &inputs);
  void setInput(const std::string &name, double value);
  /// Whether this FMI 3 FMU declares every input for intermediate updates.
  bool supportsIntermediateInputUpdates() const;
  /// Reset and re-enter FMI initialization mode with a new vector of inputs.
  /// This is intended for network-derived initial conditions before stepping.
  void reinitializeFromInputs(const CPS::Matrix &inputs);
  /// Advance from currentCommunicationPoint by communicationStepSize. The
  /// next output vector is returned in modelDescription output order.
  const CPS::Matrix &doStep(double currentCommunicationPoint,
                            double communicationStepSize);
  /// Advance one communication step while evaluating and setting all inputs
  /// at FMI intermediate-update times. The FMU must declare the inputs with
  /// intermediateUpdate="true" and provide intermediate updates.
  const CPS::Matrix &
  doStepInterpolated(double currentCommunicationPoint,
                     double communicationStepSize,
                     std::function<CPS::Matrix(double)> inputAtTime);
};

} // namespace DPsim::FMI
