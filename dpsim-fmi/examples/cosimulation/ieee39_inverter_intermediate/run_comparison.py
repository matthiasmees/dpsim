#!/usr/bin/env python3
"""Compare native, rollback-Newton, and Acosta coupling on IEEE39."""
import argparse
import csv
import math
import subprocess
import tempfile
from pathlib import Path

STEP_US = [20, 50, 100]
STOP_S = 0.2
EVENT_S = 0.1
EVENT_BUS = 39
EVENT_KIND = "load"
EVENT_VALUE_MW = 100.0
VOLTAGE_COLUMNS = ["N30.V_0", "N30.V_1", "N30.V_2"]
CURRENT_COLUMNS = ["inverter.i_0", "inverter.i_1", "inverter.i_2"]


def run_case(runner, fmu, mode, timestep_us):
    step_s = timestep_us * 1e-6
    command = [
        str(runner),
        mode,
        str(fmu),
        str(STOP_S),
        str(step_s),
        str(EVENT_S),
        str(EVENT_BUS),
        EVENT_KIND,
        str(EVENT_VALUE_MW),
    ]
    with tempfile.TemporaryDirectory(prefix="ieee39-acosta-") as temp:
        subprocess.run(
            command,
            cwd=temp,
            check=True,
            stdout=subprocess.DEVNULL,
            stderr=subprocess.PIPE,
            text=True,
        )
        name = f"IEEE39_Inverter_{mode}"
        trace = Path(temp) / "logs" / name / f"{name}.csv"
        with trace.open(newline="") as stream:
            return list(csv.DictReader(stream, skipinitialspace=True))


def max_rms_error(values, reference, columns):
    errors = [
        float(values[index][column]) - float(reference[index][column])
        for index in range(1, min(len(values), len(reference)))
        for column in columns
    ]
    return max(map(abs, errors)), math.sqrt(
        sum(error * error for error in errors) / len(errors)
    )


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--runner", type=Path, required=True)
    parser.add_argument("--fmu", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    rows = []

    for timestep_us in STEP_US:
        traces = {
            mode: run_case(args.runner.resolve(), args.fmu.resolve(), mode, timestep_us)
            for mode in ["native", "cs", "cs-acosta"]
        }
        result = {"timestep_us": timestep_us}
        for mode in ["cs", "cs-acosta"]:
            label = "acosta" if mode == "cs-acosta" else mode
            for quantity, columns in [
                ("N30_voltage", VOLTAGE_COLUMNS),
                ("inverter_current", CURRENT_COLUMNS),
            ]:
                maximum, rms = max_rms_error(traces[mode], traces["native"], columns)
                result[f"{label}_{quantity}_max_abs_error"] = maximum
                result[f"{label}_{quantity}_rms_error"] = rms
        result["acosta_max_newton_iterations"] = max(
            float(row["newton_iterations"]) for row in traces["cs-acosta"]
        )
        rows.append(result)

    args.output.parent.mkdir(parents=True, exist_ok=True)
    with args.output.open("w", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=rows[0].keys())
        writer.writeheader()
        writer.writerows(rows)
    print(args.output)


if __name__ == "__main__":
    main()
