// SPDX-License-Identifier: MPL-2.0

#include "DpsimNetworkDcPowerFlow.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <set>
#include <vector>

namespace GuiNetworkDcPowerFlow {
namespace {
using namespace GuiNetworkCase;
using DenseMatrix = std::vector<std::vector<Real>>;

bool solveLinear(DenseMatrix matrix, std::vector<Real> rhs,
                 std::vector<Real> &solution) {
  const std::size_t n = rhs.size();
  for (std::size_t col = 0; col < n; ++col) {
    std::size_t pivot = col;
    for (std::size_t row = col + 1; row < n; ++row)
      if (std::abs(matrix[row][col]) > std::abs(matrix[pivot][col]))
        pivot = row;
    if (std::abs(matrix[pivot][col]) < 1e-14)
      return false;
    std::swap(matrix[pivot], matrix[col]);
    std::swap(rhs[pivot], rhs[col]);
    const Real diagonal = matrix[col][col];
    for (std::size_t j = col; j < n; ++j)
      matrix[col][j] /= diagonal;
    rhs[col] /= diagonal;
    for (std::size_t row = 0; row < n; ++row) {
      if (row == col)
        continue;
      const Real factor = matrix[row][col];
      if (factor == 0.0)
        continue;
      for (std::size_t j = col; j < n; ++j)
        matrix[row][j] -= factor * matrix[col][j];
      rhs[row] -= factor * rhs[col];
    }
  }
  solution = std::move(rhs);
  return true;
}

bool isDcCurrentControlled(const HvdcConverterSpec &converter) {
  return converter.converterType == QStringLiteral("CsConverter") &&
         converter.controls.value(QStringLiteral("pPccControl")).toString() ==
             QStringLiteral("dcCurrent");
}

Real dcCurrentSetpointA(const HvdcConverterSpec &converter) {
  bool ok = false;
  Real current =
      converter.controls.value(QStringLiteral("targetIdcA")).toDouble(&ok);
  if (!ok || !std::isfinite(current))
    current =
        converter.controls.value(QStringLiteral("targetIdc")).toDouble(&ok);
  if (!ok || !std::isfinite(current))
    return 0.0;
  const QString operatingMode =
      converter.controls.value(QStringLiteral("operatingMode")).toString();
  if (operatingMode == QStringLiteral("rectifier"))
    return std::abs(current);
  if (operatingMode == QStringLiteral("inverter"))
    return -std::abs(current);
  return current;
}

} // namespace

Result solve(const CaseSpec &spec) {
  Result result;
  result.busVoltagesV.assign(spec.dcBuses.size(), 0.0);
  result.converterPowersW.assign(spec.hvdcConverters.size(), 0.0);
  if (spec.hvdcConverters.empty()) {
    result.converged = true;
    return result;
  }

  std::map<QString, std::size_t> busIndex;
  for (std::size_t i = 0; i < spec.dcBuses.size(); ++i)
    busIndex.emplace(spec.dcBuses[i].id, i);
  std::vector<std::vector<std::size_t>> graph(spec.dcBuses.size());
  for (const DcLineSpec &line : spec.dcLines) {
    const std::size_t from = busIndex.at(line.from);
    const std::size_t to = busIndex.at(line.to);
    graph[from].push_back(to);
    graph[to].push_back(from);
  }
  for (const HvdcConverterSpec &converter : spec.hvdcConverters) {
    const std::size_t positive = busIndex.at(converter.positiveDcBus);
    const std::size_t negative = busIndex.at(converter.negativeDcBus);
    graph[positive].push_back(negative);
    graph[negative].push_back(positive);
  }

  std::vector<int> component(spec.dcBuses.size(), -1);
  std::vector<std::vector<std::size_t>> components;
  for (std::size_t start = 0; start < component.size(); ++start) {
    if (component[start] >= 0)
      continue;
    const int componentId = static_cast<int>(components.size());
    components.emplace_back();
    std::vector<std::size_t> pending{start};
    component[start] = componentId;
    while (!pending.empty()) {
      const std::size_t bus = pending.back();
      pending.pop_back();
      components.back().push_back(bus);
      for (std::size_t next : graph[bus])
        if (component[next] < 0) {
          component[next] = componentId;
          pending.push_back(next);
        }
    }
  }

  std::vector<std::vector<std::size_t>> convertersByComponent(
      components.size());
  for (std::size_t c = 0; c < spec.hvdcConverters.size(); ++c) {
    const auto &converter = spec.hvdcConverters[c];
    const int positive = component[busIndex.at(converter.positiveDcBus)];
    const int negative = component[busIndex.at(converter.negativeDcBus)];
    if (positive != negative) {
      result.error =
          QStringLiteral("Converter '%1' crosses disconnected DC "
                         "islands.")
              .arg(converter.name.isEmpty() ? converter.id : converter.name);
      return result;
    }
    convertersByComponent[static_cast<std::size_t>(positive)].push_back(c);
  }

  for (std::size_t componentId = 0; componentId < components.size();
       ++componentId) {
    const auto &buses = components[componentId];
    const auto &converterIds = convertersByComponent[componentId];
    if (converterIds.empty())
      continue;
    std::vector<std::size_t> voltageControllers;
    for (std::size_t id : converterIds)
      if (spec.hvdcConverters[id].regulatesDcVoltage &&
          spec.hvdcConverters[id].dcVoltageSetpoint > 0.0)
        voltageControllers.push_back(id);
    if (voltageControllers.empty()) {
      QStringList converterControls;
      for (std::size_t id : converterIds) {
        const HvdcConverterSpec &converter = spec.hvdcConverters[id];
        converterControls.push_back(
            QStringLiteral("%1 (%2, P control '%3', Udc setpoint %4 V)")
                .arg(converter.name.isEmpty() ? converter.id : converter.name,
                     converter.converterType,
                     converter.controls.value(QStringLiteral("pPccControl"))
                         .toString())
                .arg(converter.dcVoltageSetpoint, 0, 'g', 8));
      }
      result.error = QStringLiteral("DC island containing '%1' has no "
                                    "converter with a positive DC-voltage "
                                    "setpoint. Parsed converters: %2.")
                         .arg(spec.dcBuses[buses.front()].name,
                              converterControls.join(QStringLiteral("; ")));
      return result;
    }

    std::map<std::size_t, std::size_t> localIndex;
    for (std::size_t i = 0; i < buses.size(); ++i)
      localIndex.emplace(buses[i], i);
    const std::size_t firstController = voltageControllers.front();
    std::vector<bool> fixedReference(buses.size(), false);
    for (std::size_t i = 0; i < buses.size(); ++i)
      fixedReference[i] = spec.dcBuses[buses[i]].grounded;
    // Some CIM profiles omit explicit DCGround objects. In that case use
    // the first voltage-regulating converter's return terminal as reference.
    if (std::none_of(fixedReference.cbegin(), fixedReference.cend(),
                     [](bool value) { return value; }))
      fixedReference[localIndex.at(busIndex.at(
          spec.hvdcConverters[firstController].negativeDcBus))] = true;
    std::vector<int> stateIndex(buses.size(), -1);
    std::size_t stateCount = 0;
    for (std::size_t i = 0; i < buses.size(); ++i)
      if (!fixedReference[i])
        stateIndex[i] = static_cast<int>(stateCount++);
    const std::size_t voltageStateCount = stateCount;
    std::map<std::size_t, std::size_t> slackCurrentState;
    for (std::size_t id : voltageControllers)
      slackCurrentState.emplace(id, stateCount++);
    for (const auto &[converterId, slot] : slackCurrentState) {
      (void)converterId;
      if (slot >= stateCount)
        throw std::runtime_error("DC PF slack-current state index is invalid.");
    }
    std::vector<Real> state(stateCount, 0.0);
    std::vector<Real> voltage(buses.size(), 0.0);

    // Seed positive and negative poles from the first declared DC-voltage
    // controller, then carry each pole across resistive line segments.
    const auto &referenceConverter = spec.hvdcConverters[firstController];
    const std::size_t positiveSeed =
        localIndex.at(busIndex.at(referenceConverter.positiveDcBus));
    for (std::size_t i = 0; i < buses.size(); ++i)
      if (fixedReference[i])
        voltage[i] = 0.0;
    voltage[positiveSeed] = referenceConverter.dcVoltageSetpoint;
    std::vector<bool> assigned(buses.size(), false);
    for (std::size_t i = 0; i < buses.size(); ++i)
      assigned[i] = fixedReference[i];
    assigned[positiveSeed] = true;
    bool changed = true;
    while (changed) {
      changed = false;
      for (const DcLineSpec &line : spec.dcLines) {
        const auto fromGlobal = busIndex.at(line.from);
        const auto toGlobal = busIndex.at(line.to);
        if (component[fromGlobal] != static_cast<int>(componentId))
          continue;
        const auto from = localIndex.at(fromGlobal);
        const auto to = localIndex.at(toGlobal);
        if (assigned[from] && !assigned[to]) {
          voltage[to] = voltage[from];
          assigned[to] = true;
          changed = true;
        } else if (assigned[to] && !assigned[from]) {
          voltage[from] = voltage[to];
          assigned[from] = true;
          changed = true;
        }
      }
    }
    for (std::size_t c : converterIds) {
      const auto &converter = spec.hvdcConverters[c];
      const std::size_t p = localIndex.at(busIndex.at(converter.positiveDcBus));
      const std::size_t n = localIndex.at(busIndex.at(converter.negativeDcBus));
      if (!assigned[p] && assigned[n]) {
        voltage[p] = voltage[n] + referenceConverter.dcVoltageSetpoint;
        assigned[p] = true;
      }
      if (!assigned[n] && assigned[p]) {
        voltage[n] = voltage[p] - referenceConverter.dcVoltageSetpoint;
        assigned[n] = true;
      }
    }
    for (std::size_t i = 0; i < buses.size(); ++i) {
      if (!assigned[i])
        voltage[i] = 0.0;
      if (!fixedReference[i])
        state[static_cast<std::size_t>(stateIndex[i])] = voltage[i];
    }
    Real maximumPower = 1.0;
    for (std::size_t id : converterIds) {
      const auto &converter = spec.hvdcConverters[id];
      maximumPower = std::max(
          maximumPower, isDcCurrentControlled(converter)
                            ? std::abs(dcCurrentSetpointA(converter)) *
                                  std::max(referenceConverter.dcVoltageSetpoint,
                                           converter.ratedDcVoltage)
                            : std::abs(converter.activePower));
    }
    const Real currentBase = std::max<Real>(
        1.0, maximumPower /
                 std::max<Real>(1.0, referenceConverter.dcVoltageSetpoint));
    const Real voltageBase =
        std::max<Real>(1.0, referenceConverter.dcVoltageSetpoint);

    auto unpack = [&](const std::vector<Real> &x, std::vector<Real> &v) {
      v.assign(buses.size(), 0.0);
      for (std::size_t i = 0; i < buses.size(); ++i)
        if (fixedReference[i])
          v[i] = 0.0;
      for (std::size_t i = 0; i < buses.size(); ++i)
        if (!fixedReference[i])
          v[i] = x[static_cast<std::size_t>(stateIndex[i])];
    };
    auto equations = [&](const std::vector<Real> &x, DenseMatrix *jacobian) {
      std::vector<Real> v;
      unpack(x, v);
      const std::size_t equationCount = stateCount;
      std::vector<Real> f(equationCount, 0.0);
      if (jacobian)
        *jacobian =
            DenseMatrix(equationCount, std::vector<Real>(stateCount, 0.0));
      QStringList stateMap;
      for (std::size_t i = 0; i < stateIndex.size(); ++i)
        stateMap.push_back(QString::number(stateIndex[i]));
      const auto addJacobian = [&](std::size_t row, std::size_t column,
                                   Real value, const QString &source) {
        if (!jacobian)
          return;
        if (row >= equationCount || column >= stateCount ||
            jacobian->size() != equationCount ||
            jacobian->at(row).size() != stateCount)
          throw std::runtime_error(
              QStringLiteral("DC PF Jacobian index (%1,%2) is outside %3x%4 "
                             "state dimensions (stateCount=%5; local map=%6; "
                             "term=%7).")
                  .arg(row)
                  .arg(column)
                  .arg(jacobian->size())
                  .arg(row < jacobian->size() ? jacobian->at(row).size() : 0)
                  .arg(stateCount)
                  .arg(stateMap.join(QLatin1Char(',')), source)
                  .toStdString());
        jacobian->at(row).at(column) += value;
      };
      for (const DcLineSpec &line : spec.dcLines) {
        const std::size_t fromGlobal = busIndex.at(line.from);
        const std::size_t toGlobal = busIndex.at(line.to);
        if (component[fromGlobal] != static_cast<int>(componentId))
          continue;
        const std::size_t from = localIndex.at(fromGlobal);
        const std::size_t to = localIndex.at(toGlobal);
        const Real conductance = 1.0 / line.resistance;
        const Real current = conductance * (v[from] - v[to]);
        const auto addNodeEquation = [&](std::size_t local, Real sign) {
          if (fixedReference[local])
            return;
          const std::size_t row = static_cast<std::size_t>(stateIndex[local]);
          f.at(row) += sign * current / currentBase;
          if (!fixedReference[from])
            addJacobian(row, static_cast<std::size_t>(stateIndex[from]),
                        sign * conductance / currentBase,
                        QStringLiteral("line from"));
          if (!fixedReference[to])
            addJacobian(row, static_cast<std::size_t>(stateIndex[to]),
                        -sign * conductance / currentBase,
                        QStringLiteral("line to"));
        };
        addNodeEquation(from, 1.0);
        addNodeEquation(to, -1.0);
      }
      for (std::size_t i = 0; i < buses.size(); ++i) {
        const Real conductance = spec.dcBuses[buses[i]].shuntConductance;
        if (conductance <= 0.0 || fixedReference[i])
          continue;
        const std::size_t row = static_cast<std::size_t>(stateIndex[i]);
        f.at(row) += conductance * v[i] / currentBase;
        addJacobian(row, static_cast<std::size_t>(stateIndex[i]),
                    conductance / currentBase, QStringLiteral("bus shunt"));
      }
      for (std::size_t id : converterIds) {
        const auto &converter = spec.hvdcConverters[id];
        const std::size_t positive =
            localIndex.at(busIndex.at(converter.positiveDcBus));
        const std::size_t negative =
            localIndex.at(busIndex.at(converter.negativeDcBus));
        const Real dcVoltage = v[positive] - v[negative];
        if (!(dcVoltage > 1.0))
          return std::vector<Real>(equationCount,
                                   std::numeric_limits<Real>::infinity());
        const auto slack = slackCurrentState.find(id);
        const bool currentControlled = isDcCurrentControlled(converter);
        const Real current = slack != slackCurrentState.end() ? x[slack->second]
                             : currentControlled
                                 ? dcCurrentSetpointA(converter)
                                 : converter.activePower / dcVoltage;
        const auto addInjection = [&](std::size_t local, Real sign) {
          if (fixedReference[local])
            return;
          const std::size_t row = static_cast<std::size_t>(stateIndex[local]);
          f.at(row) -= sign * current / currentBase;
          if (slack == slackCurrentState.end() && currentControlled) {
            // A prescribed current is constant with respect to the DC-bus
            // voltage; it has no Jacobian derivative.
          } else if (slack == slackCurrentState.end()) {
            const Real derivative =
                converter.activePower / (dcVoltage * dcVoltage);
            if (!fixedReference[positive])
              addJacobian(row, static_cast<std::size_t>(stateIndex[positive]),
                          sign * derivative / currentBase,
                          QStringLiteral("converter positive"));
            if (!fixedReference[negative])
              addJacobian(row, static_cast<std::size_t>(stateIndex[negative]),
                          -sign * derivative / currentBase,
                          QStringLiteral("converter negative"));
          } else {
            addJacobian(row, slack->second, -sign / currentBase,
                        QStringLiteral("converter slack"));
          }
        };
        addInjection(positive, 1.0);
        addInjection(negative, -1.0);
      }
      std::size_t row = voltageStateCount;
      for (std::size_t id : voltageControllers) {
        const auto &converter = spec.hvdcConverters[id];
        const std::size_t positive =
            localIndex.at(busIndex.at(converter.positiveDcBus));
        const std::size_t negative =
            localIndex.at(busIndex.at(converter.negativeDcBus));
        f.at(row) = (v[positive] - v[negative] - converter.dcVoltageSetpoint) /
                    voltageBase;
        if (!fixedReference[positive])
          addJacobian(row, static_cast<std::size_t>(stateIndex[positive]),
                      1.0 / voltageBase, QStringLiteral("voltage control +"));
        if (!fixedReference[negative])
          addJacobian(row, static_cast<std::size_t>(stateIndex[negative]),
                      -1.0 / voltageBase, QStringLiteral("voltage control -"));
        ++row;
      }
      return f;
    };

    bool converged = false;
    Real finalResidual = std::numeric_limits<Real>::infinity();
    QString failureReason = QStringLiteral("Newton iteration stalled");
    for (int iteration = 0; iteration < 50; ++iteration) {
      DenseMatrix jacobian;
      const std::vector<Real> f = equations(state, &jacobian);
      const Real norm =
          f.empty()
              ? 0.0
              : *std::max_element(f.cbegin(), f.cend(), [](Real a, Real b) {
                  return std::abs(a) < std::abs(b);
                });
      if (!std::isfinite(norm)) {
        failureReason = QStringLiteral("non-finite Newton residual");
        break;
      }
      finalResidual = std::abs(norm);
      if (std::abs(norm) < 1e-9) {
        converged = true;
        result.iterations = std::max(result.iterations, iteration);
        break;
      }
      std::vector<Real> rhs = f;
      for (Real &entry : rhs)
        entry = -entry;
      std::vector<Real> delta;
      if (!solveLinear(jacobian, std::move(rhs), delta)) {
        failureReason = QStringLiteral("singular Newton Jacobian");
        break;
      }
      bool accepted = false;
      Real alpha = 1.0;
      for (int lineSearch = 0; lineSearch < 16; ++lineSearch) {
        std::vector<Real> candidate = state;
        for (std::size_t i = 0; i < state.size(); ++i)
          candidate[i] += alpha * delta[i];
        const auto candidateF = equations(candidate, nullptr);
        const Real candidateNorm =
            candidateF.empty()
                ? 0.0
                : *std::max_element(
                      candidateF.cbegin(), candidateF.cend(),
                      [](Real a, Real b) { return std::abs(a) < std::abs(b); });
        if (std::isfinite(candidateNorm) &&
            std::abs(candidateNorm) < std::abs(norm)) {
          state = std::move(candidate);
          accepted = true;
          break;
        }
        alpha *= 0.5;
      }
      if (!accepted) {
        failureReason = QStringLiteral("line search rejected every step");
        break;
      }
      result.iterations = std::max(result.iterations, iteration + 1);
    }
    if (!converged) {
      unpack(state, voltage);
      QStringList voltageSummary;
      for (std::size_t i = 0; i < buses.size(); ++i)
        voltageSummary.push_back(QStringLiteral("%1=%2")
                                     .arg(spec.dcBuses[buses[i]].name)
                                     .arg(voltage[i], 0, 'g', 6));
      QStringList converterSummary;
      for (std::size_t id : converterIds) {
        const auto &converter = spec.hvdcConverters[id];
        converterSummary.push_back(
            QStringLiteral("%1 P=%2 W Vset=%3 V")
                .arg(converter.name.isEmpty() ? converter.id : converter.name)
                .arg(converter.activePower, 0, 'g', 6)
                .arg(converter.dcVoltageSetpoint, 0, 'g', 6));
      }
      result.error = QStringLiteral("DC power flow did not converge for the "
                                    "island containing '%1': %2 (scaled "
                                    "residual %3; %4 buses, %5 converters, "
                                    "%6 voltage controllers; %7; U=[%8]).")
                         .arg(spec.dcBuses[buses.front()].name, failureReason)
                         .arg(finalResidual, 0, 'g', 8)
                         .arg(buses.size())
                         .arg(converterIds.size())
                         .arg(voltageControllers.size())
                         .arg(converterSummary.join(QStringLiteral("; ")))
                         .arg(voltageSummary.join(QLatin1Char(',')));
      return result;
    }
    unpack(state, voltage);
    for (std::size_t i = 0; i < buses.size(); ++i)
      result.busVoltagesV[buses[i]] = voltage[i];
    for (std::size_t id : converterIds) {
      const auto &converter = spec.hvdcConverters[id];
      const auto slack = slackCurrentState.find(id);
      const Real dcVoltage =
          voltage[localIndex.at(busIndex.at(converter.positiveDcBus))] -
          voltage[localIndex.at(busIndex.at(converter.negativeDcBus))];
      if (slack != slackCurrentState.end())
        result.converterPowersW[id] = state[slack->second] * dcVoltage;
      else if (isDcCurrentControlled(converter))
        result.converterPowersW[id] = dcCurrentSetpointA(converter) * dcVoltage;
      else
        result.converterPowersW[id] = converter.activePower;
    }
  }
  std::vector<Real> kcl(spec.dcBuses.size(), 0.0);
  for (const DcLineSpec &line : spec.dcLines) {
    const std::size_t from = busIndex.at(line.from);
    const std::size_t to = busIndex.at(line.to);
    const Real current =
        (result.busVoltagesV[from] - result.busVoltagesV[to]) / line.resistance;
    kcl[from] += current;
    kcl[to] -= current;
  }
  for (std::size_t i = 0; i < spec.dcBuses.size(); ++i)
    kcl[i] += spec.dcBuses[i].shuntConductance * result.busVoltagesV[i];
  for (std::size_t id = 0; id < spec.hvdcConverters.size(); ++id) {
    const auto &converter = spec.hvdcConverters[id];
    const std::size_t positive = busIndex.at(converter.positiveDcBus);
    const std::size_t negative = busIndex.at(converter.negativeDcBus);
    const Real voltage =
        result.busVoltagesV[positive] - result.busVoltagesV[negative];
    if (voltage <= 1.0) {
      result.error =
          QStringLiteral("Converter '%1' has nonpositive DC "
                         "terminal voltage.")
              .arg(converter.name.isEmpty() ? converter.id : converter.name);
      return result;
    }
    const Real current = result.converterPowersW[id] / voltage;
    kcl[positive] -= current;
    kcl[negative] += current;
  }
  for (std::size_t i = 0; i < kcl.size(); ++i)
    if (!spec.dcBuses[i].grounded)
      result.maxKclResidualA =
          std::max(result.maxKclResidualA, std::abs(kcl[i]));
  result.converged = true;
  return result;
}

} // namespace GuiNetworkDcPowerFlow
