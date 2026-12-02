#!/usr/bin/env python3
"""Run linear R-L convergence comparison against a fine RK4 reference."""
import argparse
import csv
import math
import subprocess
import tempfile
from pathlib import Path

STEP_S = [1e-6, 2e-6, 4e-6, 5e-6, 8e-6]
STABILITY_STEP_US = [10, 20, 25, 40, 50, 100, 200]
STOP_S = 0.8e-3
REFERENCE_STEP_S = 2e-9
PHASES = [0.0, -2.0 * math.pi / 3.0, 2.0 * math.pi / 3.0]
V_PEAK = math.sqrt(2.0) * 10.0
OMEGA = 2.0 * math.pi * 50.0
INDUCTANCE = 20e-6
DIRECT_CONDUCTANCE = 0.01
EFFECTIVE_R = 1.0 + 0.1 * (1.0 + DIRECT_CONDUCTANCE)
EFFECTIVE_L = INDUCTANCE * (1.0 + DIRECT_CONDUCTANCE)


def source_voltage(time_s, phase):
    ramp = min(1.0, max(0.0, time_s / 1e-3))
    return V_PEAK * ramp**4 * math.sin(OMEGA * time_s + PHASES[phase])


def reference_samples(step_s, phase):
    count = round(STOP_S / REFERENCE_STEP_S)
    stride = round(step_s / REFERENCE_STEP_S)
    current = 0.0
    samples = [current]

    def derivative(time_s, state):
        return (source_voltage(time_s, phase) - EFFECTIVE_R * state) / EFFECTIVE_L

    h = REFERENCE_STEP_S
    for index in range(count):
        time_s = index * h
        k1 = derivative(time_s, current)
        k2 = derivative(time_s + h / 2.0, current + h * k1 / 2.0)
        k3 = derivative(time_s + h / 2.0, current + h * k2 / 2.0)
        k4 = derivative(time_s + h, current + h * k3)
        current += h * (k1 + 2.0 * k2 + 2.0 * k3 + k4) / 6.0
        if (index + 1) % stride == 0:
            time_s += h
            terminal_voltage = (source_voltage(time_s, phase) - current) / (
                1.0 + DIRECT_CONDUCTANCE
            )
            samples.append(current + DIRECT_CONDUCTANCE * terminal_voltage)
    return samples


def reference_total_current(time_s, phase, state):
    terminal_voltage = (source_voltage(time_s, phase) - state) / (
        1.0 + DIRECT_CONDUCTANCE
    )
    return state + DIRECT_CONDUCTANCE * terminal_voltage


def reference_peak_current():
    peak = 0.0
    for phase in range(3):
        state = 0.0
        h = REFERENCE_STEP_S
        count = round(STOP_S / h)

        def derivative(time_s, current):
            return (source_voltage(time_s, phase) - EFFECTIVE_R * current) / EFFECTIVE_L

        for index in range(count + 1):
            time_s = index * h
            peak = max(peak, abs(reference_total_current(time_s, phase, state)))
            if index == count:
                break
            k1 = derivative(time_s, state)
            k2 = derivative(time_s + h / 2.0, state + h * k1 / 2.0)
            k3 = derivative(time_s + h / 2.0, state + h * k2 / 2.0)
            k4 = derivative(time_s + h, state + h * k3)
            state += h * (k1 + 2.0 * k2 + 2.0 * k3 + k4) / 6.0
    return peak


def read_trace(path):
    with path.open(newline="") as stream:
        return [
            {key.strip(): float(value) for key, value in row.items()}
            for row in csv.DictReader(stream, skipinitialspace=True)
        ]


def run_case(runner, mode, fmu, step_s):
    with tempfile.TemporaryDirectory(prefix="dpsim-cubic-order-") as temp:
        subprocess.run(
            [
                str(runner),
                mode,
                str(fmu) if mode != "native" else "-",
                f"{step_s:.17g}",
                f"{STOP_S:.17g}",
            ],
            cwd=temp,
            check=True,
            stdout=subprocess.DEVNULL,
            stderr=subprocess.PIPE,
            text=True,
        )
        trace = Path(temp) / "logs" / f"linear_rl_3ph_{mode}.csv"
        return read_trace(trace)


def max_rms_error(rows, reference, delayed):
    errors = []
    names = ["i_abc_A_0", "i_abc_A_1", "i_abc_A_2"]
    for row_index, row in enumerate(rows[1:], start=1):
        reference_index = row_index - int(delayed)
        for phase, name in enumerate(names):
            errors.append(row[name] - reference[phase][reference_index])
    return max(map(abs, errors)), math.sqrt(
        sum(error * error for error in errors) / len(errors)
    )


def native_max_rms_error(rows, reference):
    errors = []
    for row_index, row in enumerate(rows[1:], start=1):
        time_s = row["time"]
        for phase in range(3):
            pcc_voltage = row[f"u_abc_V_{phase}"]
            total_current = (source_voltage(time_s, phase) - pcc_voltage) / 1.0
            errors.append(total_current - reference[phase][row_index])
    return max(map(abs, errors)), math.sqrt(
        sum(error * error for error in errors) / len(errors)
    )


def peak_current(rows, native):
    peak = 0.0
    for row in rows:
        if native:
            time_s = row["time"]
            currents = [
                (source_voltage(time_s, phase) - row[f"u_abc_V_{phase}"]) / 1.0
                for phase in range(3)
            ]
        else:
            currents = [row[f"i_abc_A_{phase}"] for phase in range(3)]
        peak = max(peak, *(abs(current) for current in currents))
    return peak


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--runner", type=Path, required=True)
    parser.add_argument("--fmu", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--stability-output", type=Path)
    args = parser.parse_args()
    results = []

    for step_s in STEP_S:
        cubic = run_case(
            args.runner.resolve(), "cs-hermite-paper", args.fmu.resolve(), step_s
        )
        native = run_case(args.runner.resolve(), "native", args.fmu.resolve(), step_s)
        reference = [reference_samples(step_s, phase) for phase in range(3)]
        cubic_max, cubic_rms = max_rms_error(cubic, reference, delayed=True)
        native_max, native_rms = native_max_rms_error(native, reference)
        results.append(
            {
                "timestep_us": step_s * 1e6,
                "steps": len(native) - 1,
                "cubic_max_abs_current_error_A": cubic_max,
                "cubic_rms_current_error_A": cubic_rms,
                "native_max_abs_current_error_A": native_max,
                "native_rms_current_error_A": native_rms,
                "cubic_max_newton_iterations": max(
                    row["newton_iterations"] for row in cubic
                ),
            }
        )

    for index, result in enumerate(results):
        result["cubic_observed_order"] = ""
        result["native_observed_order"] = ""
        if index:
            previous = results[index - 1]
            ratio = previous["timestep_us"] / result["timestep_us"]
            result["cubic_observed_order"] = math.log(
                previous["cubic_max_abs_current_error_A"]
                / result["cubic_max_abs_current_error_A"]
            ) / math.log(ratio)
            result["native_observed_order"] = math.log(
                previous["native_max_abs_current_error_A"]
                / result["native_max_abs_current_error_A"]
            ) / math.log(ratio)

    args.output.parent.mkdir(parents=True, exist_ok=True)
    with args.output.open("w", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=results[0].keys())
        writer.writeheader()
        writer.writerows(results)
    print(args.output)

    reference_peak = reference_peak_current()
    stability = []
    for timestep_us in STABILITY_STEP_US:
        step_s = timestep_us * 1e-6
        cubic = run_case(
            args.runner.resolve(), "cs-hermite-paper", args.fmu.resolve(), step_s
        )
        native = run_case(args.runner.resolve(), "native", args.fmu.resolve(), step_s)
        cubic_peak = peak_current(cubic, native=False)
        native_peak = peak_current(native, native=True)
        stability.append(
            {
                "timestep_us": timestep_us,
                "reference_peak_abs_current_A": reference_peak,
                "native_peak_abs_current_A": native_peak,
                "cubic_peak_abs_current_A": cubic_peak,
                "cubic_peak_over_reference": cubic_peak / reference_peak,
                "classification": (
                    "bounded" if cubic_peak < 2.0 * reference_peak else "unstable"
                ),
            }
        )
    stability_output = args.stability_output or args.output.with_name(
        "linear_cubic_stability.csv"
    )
    stability_output.parent.mkdir(parents=True, exist_ok=True)
    with stability_output.open("w", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=stability[0].keys())
        writer.writeheader()
        writer.writerows(stability)
    print(stability_output)


if __name__ == "__main__":
    main()
