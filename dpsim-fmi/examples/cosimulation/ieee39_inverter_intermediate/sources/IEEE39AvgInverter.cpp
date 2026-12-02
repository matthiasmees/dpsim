// SPDX-License-Identifier: MPL-2.0
// FMI 3 dual-interface averaged grid-following converter used as the IEEE39
// bus-30 generator replacement. Current outputs use passive sign convention.
#include <algorithm>
#include <array>
#include <cmath>
#include <fmi3Functions.h>
#include <new>

namespace {
struct Instance {
  std::array<double, 3> voltage{};
  std::array<double, 3> current{};
  double activePowerW = 125e6;
  double reactivePowerVar = 80.881e6;
  double time = 0.0;
  bool initialized = false;
  bool currentSetByHost = false;
  fmi3InstanceEnvironment instanceEnvironment = nullptr;
  fmi3IntermediateUpdateCallback intermediateUpdate = nullptr;
};

Instance *instance(fmi3Instance value) {
  return static_cast<Instance *>(value);
}

bool validReferences(const fmi3ValueReference references[], size_t count,
                     fmi3ValueReference maximum) {
  for (size_t i = 0; i < count; ++i)
    if (references[i] > maximum)
      return false;
  return true;
}

std::array<double, 3> passiveCurrentReference(const Instance *model) {
  // Clarke transform with amplitude-invariant phase conventions.
  constexpr double root3over2 = 0.86602540378443864676;
  const double alpha =
      (2.0 / 3.0) *
      (model->voltage[0] - 0.5 * model->voltage[1] - 0.5 * model->voltage[2]);
  const double beta =
      (2.0 / 3.0) * root3over2 * (model->voltage[1] - model->voltage[2]);
  const double voltageSquared = alpha * alpha + beta * beta;
  if (!std::isfinite(voltageSquared) || voltageSquared < 1.0)
    return {0.0, 0.0, 0.0};

  // IEEE39 generator 30 operating point, interpreted as positive power
  // injection. The FMU reports the opposite sign (current into the device).
  constexpr double nominalLineVoltageV = 345e3;
  constexpr double currentLimitPu = 1.20;
  constexpr double responseTimeS = 5e-3;
  (void)responseTimeS;
  const double factor = 2.0 / (3.0 * voltageSquared);
  double injectionAlpha =
      factor * (model->activePowerW * alpha + model->reactivePowerVar * beta);
  double injectionBeta =
      factor * (model->activePowerW * beta - model->reactivePowerVar * alpha);
  const double ratedPeak =
      std::sqrt(2.0) *
      std::hypot(model->activePowerW, model->reactivePowerVar) /
      (std::sqrt(3.0) * nominalLineVoltageV);
  const double magnitude = std::hypot(injectionAlpha, injectionBeta);
  const double maximum = currentLimitPu * ratedPeak;
  if (magnitude > maximum) {
    const double scale = maximum / magnitude;
    injectionAlpha *= scale;
    injectionBeta *= scale;
  }
  const double ia = injectionAlpha;
  const double ib = -0.5 * injectionAlpha + root3over2 * injectionBeta;
  const double ic = -0.5 * injectionAlpha - root3over2 * injectionBeta;
  return {-ia, -ib, -ic};
}

std::array<double, 3> derivatives(const Instance *model) {
  constexpr double responseTimeS = 5e-3;
  const auto target = passiveCurrentReference(model);
  std::array<double, 3> result{};
  for (size_t phase = 0; phase < 3; ++phase)
    result[phase] = (target[phase] - model->current[phase]) / responseTimeS;
  return result;
}
} // namespace

extern "C" {
const char *fmi3GetVersion(void) { return "3.0"; }

fmi3Status fmi3SetDebugLogging(fmi3Instance value, fmi3Boolean,
                               size_t categoryCount,
                               const fmi3String categories[]) {
  if (!value || (categoryCount > 0 && !categories))
    return fmi3Error;
  // This FMU intentionally emits no log categories; accept the standard
  // logging configuration call from hosts such as the Simulink FMU block.
  return fmi3OK;
}

fmi3Status fmi3Reset(fmi3Instance value) {
  if (!value)
    return fmi3Error;
  auto *model = instance(value);
  const auto environment = model->instanceEnvironment;
  const auto intermediateUpdate = model->intermediateUpdate;
  *model = Instance{};
  model->instanceEnvironment = environment;
  model->intermediateUpdate = intermediateUpdate;
  model->voltage = {288466.352188, -200716.863664, -87749.488524};
  return fmi3OK;
}

// The Co-Simulation model is a compact value type (terminal voltages, filter
// currents, and communication time), so it supports exact FMI checkpoint and
// replay for implicit electrical coupling.
fmi3Status fmi3GetFMUState(fmi3Instance value, fmi3FMUState *state) {
  if (!value || !state)
    return fmi3Error;
  try {
    *state = new Instance(*instance(value));
  } catch (...) {
    return fmi3Error;
  }
  return fmi3OK;
}

fmi3Status fmi3SetFMUState(fmi3Instance value, fmi3FMUState state) {
  if (!value || !state)
    return fmi3Error;
  *instance(value) = *static_cast<Instance *>(state);
  return fmi3OK;
}

fmi3Status fmi3FreeFMUState(fmi3Instance, fmi3FMUState *state) {
  if (!state || !*state)
    return fmi3Error;
  delete static_cast<Instance *>(*state);
  *state = nullptr;
  return fmi3OK;
}

fmi3Instance fmi3InstantiateModelExchange(fmi3String, fmi3String, fmi3String,
                                          fmi3Boolean, fmi3Boolean,
                                          fmi3InstanceEnvironment,
                                          fmi3LogMessageCallback) {
  return new (std::nothrow) Instance;
}

fmi3Instance fmi3InstantiateCoSimulation(
    fmi3String, fmi3String, fmi3String, fmi3Boolean, fmi3Boolean, fmi3Boolean,
    fmi3Boolean, const fmi3ValueReference[], size_t,
    fmi3InstanceEnvironment environment, fmi3LogMessageCallback,
    fmi3IntermediateUpdateCallback intermediateUpdate) {
  auto *model = new (std::nothrow) Instance;
  if (model) {
    model->instanceEnvironment = environment;
    model->intermediateUpdate = intermediateUpdate;
  }
  return model;
}

void fmi3FreeInstance(fmi3Instance value) { delete instance(value); }

fmi3Status fmi3EnterInitializationMode(fmi3Instance value, fmi3Boolean,
                                       fmi3Float64, fmi3Float64 startTime,
                                       fmi3Boolean, fmi3Float64) {
  if (!value || !std::isfinite(startTime))
    return fmi3Error;
  auto *model = instance(value);
  model->time = startTime;
  model->current.fill(0.0);
  model->currentSetByHost = false;
  model->initialized = false;
  return fmi3OK;
}

fmi3Status fmi3ExitInitializationMode(fmi3Instance value) {
  if (!value)
    return fmi3Error;
  auto *model = instance(value);
  // Derive the state from the initialization voltage unless the host supplied
  // an explicit current-state start value.
  if (!model->currentSetByHost)
    model->current = passiveCurrentReference(model);
  model->initialized = true;
  return fmi3OK;
}

fmi3Status fmi3UpdateDiscreteStates(fmi3Instance value, fmi3Boolean *again,
                                    fmi3Boolean *terminate,
                                    fmi3Boolean *nominalsChanged,
                                    fmi3Boolean *valuesChanged,
                                    fmi3Boolean *timeEvent,
                                    fmi3Float64 *nextTime) {
  if (!value || !again || !terminate || !nominalsChanged || !valuesChanged ||
      !timeEvent || !nextTime)
    return fmi3Error;
  *again = *terminate = *nominalsChanged = *valuesChanged = *timeEvent =
      fmi3False;
  *nextTime = 0.0;
  return fmi3OK;
}

fmi3Status fmi3EnterContinuousTimeMode(fmi3Instance value) {
  return value ? fmi3OK : fmi3Error;
}
fmi3Status fmi3EnterEventMode(fmi3Instance value) {
  return value ? fmi3OK : fmi3Error;
}
fmi3Status fmi3Terminate(fmi3Instance value) {
  return value ? fmi3OK : fmi3Error;
}

fmi3Status fmi3SetFloat64(fmi3Instance value,
                          const fmi3ValueReference references[], size_t count,
                          const fmi3Float64 values[], size_t valueCount) {
  if (!value)
    return fmi3Error;
  if (count == 0 && valueCount == 0)
    return fmi3OK;
  if (!references || !values || count != valueCount)
    return fmi3Error;
  auto *model = instance(value);
  for (size_t i = 0; i < count; ++i) {
    if (!std::isfinite(values[i]))
      return fmi3Error;
    if (references[i] < 3) {
      model->voltage[references[i]] = values[i];
    } else if (references[i] >= 6 && references[i] < 9) {
      model->current[references[i] - 6] = values[i];
      model->currentSetByHost = true;
    } else if (references[i] == 13) {
      model->activePowerW = values[i];
    } else if (references[i] == 14) {
      model->reactivePowerVar = values[i];
    } else {
      return fmi3Error;
    }
  }
  return fmi3OK;
}

fmi3Status fmi3GetFloat64(fmi3Instance value,
                          const fmi3ValueReference references[], size_t count,
                          fmi3Float64 values[], size_t valueCount) {
  if (!value)
    return fmi3Error;
  if (count == 0 && valueCount == 0)
    return fmi3OK;
  if (!instance(value)->initialized || !references || !values ||
      count != valueCount || !validReferences(references, count, 14))
    return fmi3Error;
  const auto *model = instance(value);
  const auto rates = derivatives(model);
  for (size_t i = 0; i < count; ++i) {
    const auto reference = references[i];
    if (reference < 3)
      values[i] = model->voltage[reference];
    else if (reference < 6)
      values[i] = model->current[reference - 3];
    else if (reference < 9)
      values[i] = model->current[reference - 6];
    else if (reference == 9)
      values[i] = model->time;
    else if (reference == 13)
      values[i] = model->activePowerW;
    else if (reference == 14)
      values[i] = model->reactivePowerVar;
    else
      values[i] = rates[reference - 10];
  }
  return fmi3OK;
}

// Required FMI 3 typed accessors are exported for host compatibility. This
// FMU declares only Float64 variables, so unsupported types accept empty
// requests and reject any non-empty request.
#define FMI3_EMPTY_GETTER(typeName, valueType)                                 \
  fmi3Status fmi3Get##typeName(fmi3Instance, const fmi3ValueReference[],       \
                               size_t count, valueType[], size_t valueCount) { \
    return count == 0 && valueCount == 0 ? fmi3OK : fmi3Error;                 \
  }
#define FMI3_EMPTY_SETTER(typeName, valueType)                                 \
  fmi3Status fmi3Set##typeName(fmi3Instance, const fmi3ValueReference[],       \
                               size_t count, const valueType[],                \
                               size_t valueCount) {                            \
    return count == 0 && valueCount == 0 ? fmi3OK : fmi3Error;                 \
  }
FMI3_EMPTY_GETTER(Float32, fmi3Float32)
FMI3_EMPTY_GETTER(Int8, fmi3Int8)
FMI3_EMPTY_GETTER(UInt8, fmi3UInt8)
FMI3_EMPTY_GETTER(Int16, fmi3Int16)
FMI3_EMPTY_GETTER(UInt16, fmi3UInt16)
FMI3_EMPTY_GETTER(Int32, fmi3Int32)
FMI3_EMPTY_GETTER(UInt32, fmi3UInt32)
FMI3_EMPTY_GETTER(Int64, fmi3Int64)
FMI3_EMPTY_GETTER(UInt64, fmi3UInt64)
FMI3_EMPTY_GETTER(Boolean, fmi3Boolean)
FMI3_EMPTY_GETTER(String, fmi3String)
FMI3_EMPTY_SETTER(Float32, fmi3Float32)
FMI3_EMPTY_SETTER(Int8, fmi3Int8)
FMI3_EMPTY_SETTER(UInt8, fmi3UInt8)
FMI3_EMPTY_SETTER(Int16, fmi3Int16)
FMI3_EMPTY_SETTER(UInt16, fmi3UInt16)
FMI3_EMPTY_SETTER(Int32, fmi3Int32)
FMI3_EMPTY_SETTER(UInt32, fmi3UInt32)
FMI3_EMPTY_SETTER(Int64, fmi3Int64)
FMI3_EMPTY_SETTER(UInt64, fmi3UInt64)
FMI3_EMPTY_SETTER(Boolean, fmi3Boolean)
FMI3_EMPTY_SETTER(String, fmi3String)
#undef FMI3_EMPTY_GETTER
#undef FMI3_EMPTY_SETTER

fmi3Status fmi3GetBinary(fmi3Instance, const fmi3ValueReference[], size_t count,
                         size_t[], fmi3Binary[], size_t valueCount) {
  return count == 0 && valueCount == 0 ? fmi3OK : fmi3Error;
}
fmi3Status fmi3SetBinary(fmi3Instance, const fmi3ValueReference[], size_t count,
                         const size_t[], const fmi3Binary[],
                         size_t valueCount) {
  return count == 0 && valueCount == 0 ? fmi3OK : fmi3Error;
}
fmi3Status fmi3GetClock(fmi3Instance, const fmi3ValueReference[], size_t count,
                        fmi3Clock[]) {
  return count == 0 ? fmi3OK : fmi3Error;
}
fmi3Status fmi3SetClock(fmi3Instance, const fmi3ValueReference[], size_t count,
                        const fmi3Clock[]) {
  return count == 0 ? fmi3OK : fmi3Error;
}
fmi3Status fmi3GetIntervalDecimal(fmi3Instance, const fmi3ValueReference[],
                                  size_t count, fmi3Float64[],
                                  fmi3IntervalQualifier[]) {
  return count == 0 ? fmi3OK : fmi3Error;
}
fmi3Status fmi3GetIntervalFraction(fmi3Instance, const fmi3ValueReference[],
                                   size_t count, fmi3UInt64[], fmi3UInt64[],
                                   fmi3IntervalQualifier[]) {
  return count == 0 ? fmi3OK : fmi3Error;
}
fmi3Status fmi3GetShiftDecimal(fmi3Instance, const fmi3ValueReference[],
                               size_t count, fmi3Float64[]) {
  return count == 0 ? fmi3OK : fmi3Error;
}
fmi3Status fmi3GetShiftFraction(fmi3Instance, const fmi3ValueReference[],
                                size_t count, fmi3UInt64[], fmi3UInt64[]) {
  return count == 0 ? fmi3OK : fmi3Error;
}
fmi3Status fmi3SetIntervalDecimal(fmi3Instance, const fmi3ValueReference[],
                                  size_t count, const fmi3Float64[]) {
  return count == 0 ? fmi3OK : fmi3Error;
}
fmi3Status fmi3SetIntervalFraction(fmi3Instance, const fmi3ValueReference[],
                                   size_t count, const fmi3UInt64[],
                                   const fmi3UInt64[]) {
  return count == 0 ? fmi3OK : fmi3Error;
}
fmi3Status fmi3SetShiftDecimal(fmi3Instance, const fmi3ValueReference[],
                               size_t count, const fmi3Float64[]) {
  return count == 0 ? fmi3OK : fmi3Error;
}
fmi3Status fmi3SetShiftFraction(fmi3Instance, const fmi3ValueReference[],
                                size_t count, const fmi3UInt64[],
                                const fmi3UInt64[]) {
  return count == 0 ? fmi3OK : fmi3Error;
}
fmi3Status fmi3EnterConfigurationMode(fmi3Instance value) {
  return value ? fmi3OK : fmi3Error;
}
fmi3Status fmi3ExitConfigurationMode(fmi3Instance value) {
  return value ? fmi3OK : fmi3Error;
}

fmi3Status fmi3SetTime(fmi3Instance value, fmi3Float64 time) {
  if (!value || !instance(value)->initialized || !std::isfinite(time))
    return fmi3Error;
  instance(value)->time = time;
  return fmi3OK;
}

fmi3Status fmi3GetNumberOfContinuousStates(fmi3Instance, size_t *count) {
  if (!count)
    return fmi3Error;
  *count = 3;
  return fmi3OK;
}
fmi3Status fmi3GetNumberOfEventIndicators(fmi3Instance, size_t *count) {
  if (!count)
    return fmi3Error;
  *count = 0;
  return fmi3OK;
}
fmi3Status fmi3GetEventIndicators(fmi3Instance, fmi3Float64[], size_t count) {
  return count == 0 ? fmi3OK : fmi3Error;
}
fmi3Status fmi3GetContinuousStates(fmi3Instance value, fmi3Float64 states[],
                                   size_t count) {
  if (!value || !states || count != 3)
    return fmi3Error;
  std::copy(instance(value)->current.begin(), instance(value)->current.end(),
            states);
  return fmi3OK;
}
fmi3Status fmi3SetContinuousStates(fmi3Instance value,
                                   const fmi3Float64 states[], size_t count) {
  if (!value || !states || count != 3)
    return fmi3Error;
  std::copy(states, states + 3, instance(value)->current.begin());
  return fmi3OK;
}
fmi3Status fmi3GetContinuousStateDerivatives(fmi3Instance value,
                                             fmi3Float64 states[],
                                             size_t count) {
  if (!value || !states || count != 3)
    return fmi3Error;
  const auto rates = derivatives(instance(value));
  std::copy(rates.begin(), rates.end(), states);
  return fmi3OK;
}
fmi3Status fmi3GetNominalsOfContinuousStates(fmi3Instance, fmi3Float64 values[],
                                             size_t count) {
  if (!values || count != 3)
    return fmi3Error;
  std::fill(values, values + count, 1.0);
  return fmi3OK;
}
fmi3Status fmi3CompletedIntegratorStep(fmi3Instance value, fmi3Boolean,
                                       fmi3Boolean *eventHandlingNeeded,
                                       fmi3Boolean *terminateSimulation) {
  if (!value || !eventHandlingNeeded || !terminateSimulation)
    return fmi3Error;
  *eventHandlingNeeded = *terminateSimulation = fmi3False;
  return fmi3OK;
}

fmi3Status fmi3DoStep(fmi3Instance value, fmi3Float64 currentTime,
                      fmi3Float64 stepSize, fmi3Boolean,
                      fmi3Boolean *eventHandlingNeeded,
                      fmi3Boolean *terminateSimulation,
                      fmi3Boolean *earlyReturn,
                      fmi3Float64 *lastSuccessfulTime) {
  if (!value || !instance(value)->initialized || !eventHandlingNeeded ||
      !terminateSimulation || !earlyReturn || !lastSuccessfulTime ||
      !std::isfinite(currentTime) || !std::isfinite(stepSize) || stepSize <= 0)
    return fmi3Error;
  auto *model = instance(value);
  if (std::abs(currentTime - model->time) >
      1e-10 * std::max(1.0, std::abs(model->time)))
    return fmi3Error;
  constexpr double responseTimeS = 5e-3;
  constexpr double internalStepS = 1e-6;
  const double endTime = currentTime + stepSize;
  while (model->time < endTime - 1e-14 * std::max(1.0, std::abs(endTime))) {
    const double h = std::min(internalStepS, endTime - model->time);
    const auto target = passiveCurrentReference(model);
    const double decay = std::exp(-h / responseTimeS);
    for (size_t phase = 0; phase < 3; ++phase)
      model->current[phase] =
          target[phase] + (model->current[phase] - target[phase]) * decay;
    model->time += h;
    if (model->intermediateUpdate && model->time < endTime) {
      fmi3Boolean earlyReturnRequested = fmi3False;
      fmi3Float64 earlyReturnTime = model->time;
      model->intermediateUpdate(model->instanceEnvironment, model->time,
                                fmi3True, fmi3False, fmi3True, fmi3False,
                                &earlyReturnRequested, &earlyReturnTime);
      if (earlyReturnRequested)
        return fmi3Error;
    }
  }
  model->time = endTime;
  *eventHandlingNeeded = *terminateSimulation = *earlyReturn = fmi3False;
  *lastSuccessfulTime = model->time;
  return fmi3OK;
}
} // extern "C"
