#!/usr/bin/env python3
"""Run matched ME/CS timestep sweeps and write paper-ready traces and metrics."""
from __future__ import annotations

import argparse
import csv
import json
import math
import platform
import shutil
import subprocess
from pathlib import Path

DEFAULT_STEPS_MS = [0.02, 0.05, 0.1, 0.25, 0.5, 1.0, 2.5, 5.0, 10.0]
STOP_S = 0.08
CURRENT_LIMIT_A = 150.0  # 3x the ideal 8-ohm branch peak at 230 Vrms/phase
VOLTAGE_LIMIT_V = 920.0  # 2x the 325.27 V phase peak
REFERENCE_STEP_MS = 0.02
RELATIVE_RMS_TOLERANCE = 0.01


def find_columns(header: list[str], prefix: str) -> list[str]:
    return [name for name in header if name.strip().startswith(prefix)]


def load_trace(path: Path) -> dict[str, list[float]]:
    with path.open(newline="") as handle:
        reader = csv.DictReader(handle, skipinitialspace=True)
        rows = list(reader)
        names = reader.fieldnames or []
    if not rows:
        raise ValueError(f"empty trace: {path}")
    return {name.strip(): [float(row[name]) for row in rows] for name in names}


def peak_of(trace: dict[str, list[float]], prefix: str) -> float:
    names = find_columns(list(trace), prefix)
    if not names:
        raise KeyError(f"no {prefix!r} columns in trace: {list(trace)}")
    return max(abs(value) for name in names for value in trace[name])


def write_waveform_svg(path: Path, traces: dict[tuple[str, float], dict[str, list[float]]], steps_ms: list[float], stop_s: float) -> None:
    width, height, left, right = 1200, 820, 90, 1150
    panel_h, gap = 300, 90
    colors = ["#276FBF", "#D1495B", "#2A9D8F", "#E9C46A", "#7B2CBF", "#F77F00", "#577590", "#43AA8B", "#BC6C25"]
    panels = [("fmu_i_0", "Phase A branch current (A)", CURRENT_LIMIT_A), ("pcc_v_0", "Phase A PCC voltage (V)", VOLTAGE_LIMIT_V)]
    out = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{height}" viewBox="0 0 {width} {height}">', '<rect width="100%" height="100%" fill="white"/>', '<text x="600" y="30" text-anchor="middle" font-family="sans-serif" font-size="20">Dual-interface R-L FMU: ME vs explicit CS timestep sweep</text>']
    for panel, (key, label, bound) in enumerate(panels):
        top = 60 + panel * (panel_h + gap)
        center = top + panel_h / 2
        out.append(f'<text x="20" y="{center}" transform="rotate(-90 20 {center})" text-anchor="middle" font-family="sans-serif" font-size="14">{label}</text>')
        out.append(f'<rect x="{left}" y="{top}" width="{right-left}" height="{panel_h}" fill="none" stroke="#222"/>')
        for tick in (-bound, 0, bound):
            y = top + panel_h * (0.5 - tick / (2 * bound))
            out.append(f'<line x1="{left}" y1="{y:.1f}" x2="{right}" y2="{y:.1f}" stroke="#ddd"/>')
            out.append(f'<text x="{left-8}" y="{y+5:.1f}" text-anchor="end" font-family="sans-serif" font-size="11">{tick:g}</text>')
        for tick in (-bound, bound):
            y = top + panel_h * (0.5 - tick / (2 * bound))
            out.append(f'<line x1="{left}" y1="{y:.1f}" x2="{right}" y2="{y:.1f}" stroke="#b42318" stroke-dasharray="6,4" stroke-width="1.5"/>')
        for i in range(5):
            x, t = left + (right-left)*i/4, stop_s*i/4
            out.append(f'<line x1="{x:.1f}" y1="{top}" x2="{x:.1f}" y2="{top+panel_h}" stroke="#eee"/>')
            out.append(f'<text x="{x:.1f}" y="{top+panel_h+18}" text-anchor="middle" font-family="sans-serif" font-size="11">{t*1000:g}</text>')
        out.append(f'<text x="{right}" y="{top+panel_h+38}" text-anchor="end" font-family="sans-serif" font-size="12">Time (ms)</text>')
        for mode in ("me", "cs"):
            for step_ms in steps_ms:
                trace = traces.get((mode, step_ms))
                if trace is None or key not in trace:
                    continue
                tname = find_columns(list(trace), "time")[0]
                xs, ys = trace[tname], trace[key]
                stride = max(1, len(xs)//5000)
                points = []
                for t, value in zip(xs[::stride], ys[::stride]):
                    x = left + (right-left)*t/stop_s
                    y = top + panel_h*(0.5 - max(-bound, min(bound, value))/(2*bound))
                    points.append(f"{x:.1f},{y:.1f}")
                color = colors[steps_ms.index(step_ms) % len(colors)]
                dash = ' stroke-dasharray="5,3"' if mode == "cs" else ""
                out.append(f'<polyline fill="none" stroke="{color}" stroke-width="1" opacity="0.85"{dash} points="{" ".join(points)}"/>')
    for i, step_ms in enumerate(steps_ms):
        x, y, color = 100 + (i % 5) * 210, height - 22 - (i // 5) * 18, colors[i % len(colors)]
        out.append(f'<line x1="{x}" y1="{y}" x2="{x+24}" y2="{y}" stroke="{color}" stroke-width="2"/><text x="{x+30}" y="{y+4}" font-family="sans-serif" font-size="11">{step_ms:g} ms (ME solid / CS dashed)</text>')
    out.insert(2, '<text x="1150" y="48" text-anchor="end" font-family="sans-serif" font-size="11" fill="#b42318">Red dashed lines: numerical bounds; excursions are clipped</text>')
    out.append("</svg>")
    path.write_text("\n".join(out))


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--runner", type=Path, default=Path("build-macos-fmi/dpsim-fmi/FMI_EMT_Ph3_DualInterfaceRL"))
    parser.add_argument("--fmu", type=Path, default=Path("build-macos-fmi/dual-interface-rl-fmu/ThreePhaseRL.fmu"))
    parser.add_argument("--output", type=Path, default=Path("build-macos-fmi/dual-interface-rl/results"))
    parser.add_argument("--steps-ms", type=float, nargs="+", default=DEFAULT_STEPS_MS)
    parser.add_argument("--stop-time", type=float, default=STOP_S)
    args = parser.parse_args()
    root = Path.cwd()
    resolve = lambda p: p if p.is_absolute() else root / p
    runner, fmu, output = map(resolve, (args.runner, args.fmu, args.output))
    for required in (runner, fmu):
        if not required.is_file():
            raise FileNotFoundError(f"Missing {required}; build the runner and FMU first")
    steps_ms = sorted(set(args.steps_ms))
    if not steps_ms or any(step <= 0 for step in steps_ms):
        raise ValueError("step sizes must be positive")
    # Sag transitions at 40 and 60 ms, and the ramp end at 10 ms, must lie on grid.
    for step_ms in steps_ms:
        for event_ms in (10.0, 40.0, 60.0, args.stop_time * 1000):
            if abs(event_ms / step_ms - round(event_ms / step_ms)) > 1e-8:
                raise ValueError(f"{step_ms:g} ms does not align with {event_ms:g} ms event")

    raw = output / "raw"
    raw.mkdir(parents=True, exist_ok=True)
    summary: list[dict[str, object]] = []
    traces: dict[tuple[str, float], dict[str, list[float]]] = {}
    fmu_hash = subprocess.check_output(["shasum", "-a", "256", str(fmu)], text=True).split()[0]
    for step_ms in steps_ms:
        step_s = step_ms * 1e-3
        for mode in ("me", "cs"):
            run_dir = output / "runs" / f"{mode}_{step_ms:g}ms"
            if run_dir.exists():
                shutil.rmtree(run_dir)
            run_dir.mkdir(parents=True)
            result = subprocess.run(
                [str(runner), mode, str(fmu), f"{args.stop_time:.17g}", f"{step_s:.17g}", "1"],
                cwd=run_dir, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
            )
            (run_dir / "runner.log").write_text(result.stdout)
            trace_path = run_dir / "logs" / f"dual_interface_rl_{mode}.csv"
            status = "completed" if result.returncode == 0 and trace_path.is_file() else "failed"
            item: dict[str, object] = {
                "mode": mode, "step_ms": step_ms, "step_s": step_s,
                "return_code": result.returncode, "run_status": status,
                "trace_csv": "", "failure": "" if status == "completed" else result.stdout[-1500:],
            }
            if status == "completed":
                destination = raw / f"{mode}_{step_ms:g}ms.csv"
                shutil.copy2(trace_path, destination)
                trace = load_trace(destination)
                traces[(mode, step_ms)] = trace
                finite = all(math.isfinite(value) for values in trace.values() for value in values)
                peak_i = peak_of(trace, "fmu_i")
                peak_v = peak_of(trace, "pcc_v")
                max_newton = max(trace.get("newton_iterations", [math.nan]))
                max_residual = max(abs(value) for value in trace.get("newton_residual", [math.nan]))
                do_steps = max(trace.get("fmi_do_steps", [math.nan]))
                stable = finite and peak_i <= CURRENT_LIMIT_A and peak_v <= VOLTAGE_LIMIT_V
                item.update({
                    "finite": finite, "peak_abs_branch_current_A": peak_i,
                    "peak_abs_pcc_phase_voltage_V": peak_v,
                    "max_newton_iterations": max_newton,
                    "max_newton_residual": max_residual,
                    "fmi_do_steps_logged": do_steps,
                    "stability_class": "stable_by_bound" if stable else "unstable_by_bound",
                    "trace_csv": str(destination.relative_to(output)),
                })
            else:
                item.update({"finite": False, "peak_abs_branch_current_A": math.nan,
                             "peak_abs_pcc_phase_voltage_V": math.nan,
                             "max_newton_iterations": math.nan, "max_newton_residual": math.nan,
                             "fmi_do_steps_logged": math.nan, "stability_class": "failed"})
            summary.append(item)

    # Compare every trace with the finest ME result at matching sample times.
    reference = traces.get(("me", REFERENCE_STEP_MS))
    if reference:
        tref = reference["time"]
        iref = [reference[f"fmu_i_{phase}"] for phase in range(3)]
        vref = [reference[f"pcc_v_{phase}"] for phase in range(3)]
        ref_index = {round(time, 12): i for i, time in enumerate(tref)}
        i_scale = max(abs(value) for phase in iref for value in phase)
        v_scale = max(abs(value) for phase in vref for value in phase)
        for row in summary:
            trace = traces.get((str(row["mode"]), float(row["step_ms"])))
            if trace is None:
                continue
            common = [(idx, ref_index.get(round(time, 12))) for idx, time in enumerate(trace["time"])]
            common = [(idx, refidx) for idx, refidx in common if refidx is not None]
            current_err = [trace[f"fmu_i_{p}"][idx] - iref[p][ridx] for idx, ridx in common for p in range(3)]
            voltage_err = [trace[f"pcc_v_{p}"][idx] - vref[p][ridx] for idx, ridx in common for p in range(3)]
            irms = math.sqrt(sum(error * error for error in current_err) / len(current_err))
            vrms = math.sqrt(sum(error * error for error in voltage_err) / len(voltage_err))
            row["max_abs_delta_current_to_20us_ME_A"] = max(map(abs, current_err))
            row["rms_delta_current_to_20us_ME_A"] = irms
            row["rms_delta_current_relative_to_reference"] = irms / i_scale
            row["max_abs_delta_pcc_voltage_to_20us_ME_V"] = max(map(abs, voltage_err))
            row["rms_delta_pcc_voltage_to_20us_ME_V"] = vrms
            row["rms_delta_pcc_voltage_relative_to_reference"] = vrms / v_scale
            row["accuracy_class"] = ("within_1pct_rms_reference" if irms / i_scale <= RELATIVE_RMS_TOLERANCE
                                     and vrms / v_scale <= RELATIVE_RMS_TOLERANCE
                                     else "accuracy_degraded_vs_20us_ME")

    fields = list(dict.fromkeys(key for row in summary for key in row))
    with (output / "summary.csv").open("w", newline="") as handle:
        writer = csv.DictWriter(handle, fieldnames=fields)
        writer.writeheader(); writer.writerows(summary)

    write_waveform_svg(output / "waveforms.svg", traces, steps_ms, args.stop_time)

    metadata = {
        "repository_revision": subprocess.check_output(["git", "rev-parse", "HEAD"], text=True).strip(),
        "fmu_sha256": fmu_hash,
        "fmu_source_sha256": subprocess.check_output(["shasum", "-a", "256", "dpsim-fmi/examples/cosimulation/dual_interface_rl/sources/ThreePhaseRL.cpp"], text=True).split()[0],
        "host": platform.platform(), "machine": platform.machine(),
        "compiler": subprocess.check_output(["c++", "--version"], text=True).splitlines()[0],
        "stop_time_s": args.stop_time, "step_sizes_ms": steps_ms,
        "fine_me_accuracy_reference_step_ms": REFERENCE_STEP_MS,
        "relative_rms_accuracy_tolerance": RELATIVE_RMS_TOLERANCE,
        "events_s": {"ramp_end": 0.01, "sag_start": 0.04, "sag_end": 0.06},
        "same_fmu_network_initial_conditions_and_events": True,
        "stability_criterion": {
            "finite_values_required": True,
            "max_abs_phase_current_A": CURRENT_LIMIT_A,
            "max_abs_phase_voltage_V": VOLTAGE_LIMIT_V,
            "interpretation": "Exceeding either bound or a failed/non-finite run is a numerical instability classification. Error below the bounds is accuracy degradation, not instability.",
        },
        "results": "summary.csv and raw/*.csv; waveforms.svg",
    }
    (output / "metadata.json").write_text(json.dumps(metadata, indent=2) + "\n")
    print(f"Wrote sweep to {output}")


if __name__ == "__main__":
    main()
