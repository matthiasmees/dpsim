#!/usr/bin/env python3
"""Copy reduced, provenance-preserving plot tables from the recorded sweeps."""
import csv
import hashlib
import json
import math
import platform
import re
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
OUT = Path(__file__).resolve().parent
DATA = OUT / "data"
DATA.mkdir(exist_ok=True)
RL = ROOT / "build-macos-fmi/dual-interface-rl/results"
IEEE = ROOT / "build-macos-fmi/ieee39-inverter/ieee39-inverter-macos-bus4-1000MW-5s-timestep-sweep"


def read_csv(path):
    with open(path, newline="") as f:
        return list(csv.DictReader(f, skipinitialspace=True))


def write_csv(path, fields, rows):
    with open(path, "w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=fields)
        w.writeheader()
        w.writerows(rows)


def finite_float(row, key):
    try:
        x = float(row[key])
        return x if math.isfinite(x) else float("nan")
    except (ValueError, KeyError):
        return float("nan")


# R-L CS stability and accuracy summary; use all measured step sizes.
rows = read_csv(RL / "summary.csv")
steps = sorted({finite_float(r, "step_ms") for r in rows})
out = []
for step in steps:
    pair = {r["mode"].lower(): r for r in rows if finite_float(r, "step_ms") == step}
    me, cs = pair["me"], pair["cs"]
    out.append({"step_us": step * 1000,
                "me_rel_i_rms_pct": 100 * finite_float(me, "rms_delta_current_relative_to_reference"),
                "cs_rel_i_rms_pct": 100 * finite_float(cs, "rms_delta_current_relative_to_reference"),
                "me_peak_i_A": me["peak_abs_branch_current_A"],
                "cs_peak_i_A": cs["peak_abs_branch_current_A"],
                "me_peak_v_V": me["peak_abs_pcc_phase_voltage_V"],
                "cs_peak_v_V": cs["peak_abs_pcc_phase_voltage_V"],
                "cs_bounded": 1 if cs["stability_class"] == "stable_by_bound" else 0})
write_csv(DATA / "rl_timestep.csv", list(out[0]), out)

# R-L transient at the sag edges (20-us reference) and the 500-us CS runaway.
me20 = read_csv(RL / "raw/me_0.02ms.csv")
cs20 = read_csv(RL / "raw/cs_0.02ms.csv")
cs500 = read_csv(RL / "raw/cs_0.5ms.csv")
def indexed(rows): return {round(finite_float(r, "time"), 9): r for r in rows}
mi, ci = indexed(me20), indexed(cs20)
common = sorted(set(mi) & set(ci))
sel = [t for t in common if 0.035 <= t <= 0.08]
stride = max(1, len(sel)//1200)
trace=[]
for t in sel[::stride]:
    a,b=mi[t],ci[t]
    trace.append({"time_ms":t*1000,"me_v_a_V":finite_float(a,"pcc_v_0"),
                  "cs_v_a_V":finite_float(b,"pcc_v_0"),
                  "me_i_a_A":finite_float(a,"fmu_i_0"),
                  "cs_i_a_A":finite_float(b,"fmu_i_0")})
write_csv(DATA/"rl_waveform_fine.csv",list(trace[0]),trace)
trace=[]
for r in cs500:
    t=finite_float(r,"time")
    if 0.035 <= t <= 0.08:
        trace.append({"time_ms":t*1000,"cs500_v_a_V":abs(finite_float(r,"pcc_v_0")),
                      "cs500_i_a_A":abs(finite_float(r,"fmu_i_0"))})
write_csv(DATA/"rl_waveform_cs500us.csv",list(trace[0]),trace)

# IEEE39 load-step voltage envelopes from the 50-us run. Sliding RMS is
# calculated from the phase-a instantaneous waveforms over one 60-Hz cycle.
zoom = read_csv(IEEE / "dt_50us/me/me_load_step_zoom.csv")
zoom_me = {round(finite_float(r,"time_s"),9):r for r in zoom}
zoom_cs = {round(finite_float(r,"time_s"),9):r for r in
           read_csv(IEEE / "dt_50us/cs/cs_load_step_zoom.csv")}
zoom_explicit = {round(finite_float(r,"time_s"),9):r for r in
           read_csv(IEEE / "dt_50us/cs-explicit/cs-explicit_load_step_zoom.csv")}
period = 1/60
ts = [finite_float(r,"time_s") for r in zoom]
def rms_window(index, key, source_rows, source_key):
    lo = ts[index] - period
    vals = [finite_float(source_rows.get(round(ts[j],9),{}),source_key)
            for j in range(index+1) if ts[j] >= lo]
    if len(vals) < int(0.99 * period / (ts[1]-ts[0])): return float("nan")
    # Phase-a RMS is a useful local voltage envelope; window lengths here
    # contain a full cycle except at the left edge, which is discarded.
    return math.sqrt(sum(v*v for v in vals)/len(vals))
rows=[]
for i,r in enumerate(zoom):
    if ts[i] < 2.495 or ts[i] > 2.525: continue
    vals={"time_ms_from_event":(ts[i]-2.5)*1000}
    source_maps = {
        "native": (zoom_me, "native_event_bus_v_a_V", "native_v_a_V"),
        "me": (zoom_me, "me_event_bus_v_a_V", "me_v_a_V"),
        "rollback": (zoom_cs, "cs_event_bus_v_a_V", "cs_v_a_V"),
        "explicit": (zoom_explicit, "cs-explicit_event_bus_v_a_V", "cs-explicit_v_a_V"),
    }
    for method,(source_rows,bus_key,pcc_key) in source_maps.items():
        vals[f"bus4_{method}_rms_kV"]=rms_window(i,bus_key,source_rows,bus_key)/1000
        vals[f"bus30_{method}_rms_kV"]=rms_window(i,pcc_key,source_rows,pcc_key)/1000
    rows.append(vals)
write_csv(DATA/"ieee39_event_rms.csv",list(rows[0]),rows)

# Full-run native/ME/CS current traces, reduced to a few thousand points.
base=IEEE/"dt_50us"
frames={"native":read_csv(base/"native/native_trace.csv"),
        "me":read_csv(base/"me/me_trace.csv"),"cs":read_csv(base/"cs/cs_trace.csv"),
        "explicit":read_csv(base/"cs-explicit/cs-explicit_trace.csv")}
ix={k:{round(finite_float(r,"time_s"),9):r for r in v} for k,v in frames.items()}
common=sorted(set(ix["native"]) & set(ix["me"]) & set(ix["cs"]))
stride=max(1,len(common)//1400)
rows=[]
for t in common[::stride]:
    rr={"time_s":t}
    for k in ("native","me","cs","explicit"):
        r=ix[k][t]
        rr[k+"_bus4_v_a_kV"]=finite_float(r,"event_bus_v_a_V")/1000
        rr[k+"_bus30_i_a_A"]=finite_float(r,"current_a_A")
    rows.append(rr)
write_csv(DATA/"ieee39_fulltrace_50us.csv",list(rows[0]),rows)

# Timestep accuracy and Newton statistics from the machine-readable run record.
metrics=json.load(open(IEEE/"metrics.json"))
rows=[]
for step,c in metrics["cases"].items():
    n=float(step)
    rows.append({"step_us":n,
                 "me_current_error_pct":max(1e-10,c["comparisons"]["me"]["full_run"]["current_rms_error_percent"]),
                 "cs_current_error_pct":c["comparisons"]["cs"]["full_run"]["current_rms_error_percent"],
                 "explicit_current_error_pct":c["comparisons"]["cs-explicit"]["full_run"]["current_rms_error_percent"],
                 "me_max_scaled_residual":c["runtimes"]["me"]["newton_metrics"]["max_scaled_residual"],
                 "me_max_newton_iterations":c["runtimes"]["me"]["newton_metrics"]["max_iterations"]})
rows.sort(key=lambda r:r["step_us"])
write_csv(DATA/"ieee39_timestep.csv",list(rows[0]),rows)

# Topology edges and layout come directly from the source branch list. Graphviz
# supplies only the coordinates; TikZ redraws the case as a conventional
# single-line diagram with busbars and generator symbols.
source=(ROOT/"dpsim-fmi/examples/ieee39_inverter/IEEE39_AvgInverter.cpp").read_text()
block=re.search(r"const Branch branches\[\] = \{(.*?)\n\};",source,re.S).group(1)
edges=[(int(a),int(b)) for a,b in re.findall(r"\{\s*(\d+)\s*,\s*(\d+)\s*,",block)]
dot='graph ieee39 {\n  graph [overlap=false, outputorder=edgesfirst, sep=0.35, K=0.5];\n  node [shape=point, width=0.03];\n'
dot+=''.join(f'  {i};\n' for i in range(1,40))
dot+=''.join(f'  {a} -- {b};\n' for a,b in edges)+'}\n'
plain=subprocess.check_output(["neato","-Gmode=KK","-Gstart=17","-Tplain"],input=dot.encode()).decode().splitlines()
pos={}
for line in plain:
    q=line.split()
    if q and q[0]=="node": pos[int(q[1])]=(float(q[2]),float(q[3]))
xs=[x for x,y in pos.values()]; ys=[y for x,y in pos.values()]
minx,maxx,miny,maxy=min(xs),max(xs),min(ys),max(ys)
coords={i:(0.45+6.80*(x-minx)/(maxx-minx),0.45+4.80*(y-miny)/(maxy-miny)) for i,(x,y) in pos.items()}
with open(DATA/"ieee39_topology_tikz.tex","w") as f:
    f.write("% Generated from the IEEE39_AvgInverter.cpp branch array.\n")
    f.write("\\begin{tikzpicture}[x=1cm,y=1cm,line cap=round,line join=round]\n")
    # Branches terminate at short busbars, rather than at circular graph nodes.
    for a,b in edges:
        f.write(f"\\draw[black!62,line width=0.38pt] ({coords[a][0]:.3f},{coords[a][1]:.3f}) -- ({coords[b][0]:.3f},{coords[b][1]:.3f});\n")
    generators={30,31,32,33,34,35,36,37,38,39}
    cx=sum(x for x,y in coords.values())/39
    cy=sum(y for x,y in coords.values())/39
    for i,(x,y) in coords.items():
        color="meblue" if i==30 else "eventred" if i==4 else "black!80"
        f.write(f"\\draw[{color},line width=0.9pt] ({x-0.075:.3f},{y:.3f}) -- ({x+0.075:.3f},{y:.3f});\n")
        f.write(f"\\node[font=\\sffamily\\fontsize{{5.5}}{{6}}\\selectfont,anchor=south,inner sep=0.35pt,text={color}] at ({x:.3f},{y+0.025:.3f}) {{{i}}};\n")
        if i in generators:
            dx=x-cx; dy=y-cy; norm=max((dx*dx+dy*dy)**0.5,1e-6)
            gx=x+0.25*dx/norm; gy=y+0.25*dy/norm
            f.write(f"\\draw[black!65,line width=0.35pt] ({x:.3f},{y:.3f}) -- ({gx:.3f},{gy:.3f});\n")
            f.write(f"\\node[circle,draw=black!65,fill=white,inner sep=0.6pt,font=\\sffamily\\fontsize{{4.8}}{{5}}\\selectfont] at ({gx:.3f},{gy:.3f}) {{G}};\n")
    # Compact callouts identify the two study locations without obscuring branches.
    for i,label,dx,dy,color,anchor in [(30,"FMI inverter",0.34,0.20,"meblue","west"),(4,"1000-MW shunt",0.34,-0.20,"eventred","west")]:
        x,y=coords[i]
        f.write(f"\\draw[{color},line width=0.5pt] ({x:.3f},{y:.3f}) -- ({x+dx:.3f},{y+dy:.3f}) node[font=\\sffamily\\fontsize{{5.5}}{{6}}\\selectfont,text={color},anchor={anchor},inner sep=1pt] {{{label}}};\n")
    f.write("\\end{tikzpicture}\n")


def sha256(path):
    h=hashlib.sha256()
    with open(path,"rb") as stream:
        for chunk in iter(lambda:stream.read(1024*1024),b""): h.update(chunk)
    return h.hexdigest()

ieee_fmu=ROOT/"build-macos-fmi/ieee39-inverter-fmu/IEEE39AvgInverter.fmu"
rl_fmu=ROOT/"build-macos-fmi/dual-interface-rl-fmu/ThreePhaseRL.fmu"
source_files={
    "IEEE39_AvgInverter.cpp":ROOT/"dpsim-fmi/examples/ieee39_inverter/IEEE39_AvgInverter.cpp",
    "run_ieee39_dpsim_native_me_cs_sweep.py":ROOT/"dpsim-fmi/examples/ieee39_inverter/run_ieee39_dpsim_native_me_cs_sweep.py",
    "FMI_EMT_Ph3_DualInterfaceRL.cpp":ROOT/"dpsim-fmi/examples/cosimulation/FMI_EMT_Ph3_DualInterfaceRL.cpp",
    "ThreePhaseRL.cpp":ROOT/"dpsim-fmi/examples/cosimulation/dual_interface_rl/sources/ThreePhaseRL.cpp",
    "FMI_IEEE39_AvgInverter executable":ROOT/"build-macos-fmi/dpsim-fmi/FMI_IEEE39_AvgInverter",
    "FMI_EMT_Ph3_DualInterfaceRL executable":ROOT/"build-macos-fmi/dpsim-fmi/FMI_EMT_Ph3_DualInterfaceRL",
}
compiler=subprocess.run(["clang","--version"],capture_output=True,text=True,check=False).stdout.splitlines()
metadata={
    "repository_base_revision":subprocess.check_output(["git","-C",str(ROOT),"rev-parse","HEAD"],text=True).strip(),
    "host":platform.platform(),"machine":platform.machine(),"compiler":compiler[0] if compiler else "unknown",
    "ieee39_sweep":{"path":str(IEEE.relative_to(ROOT)),"duration_s":5,"event_s":2.5,"event_bus":4,"event":"1000-MW constant-impedance shunt","steps_us":[10,25,50,100,250,500,1000,2500],"methods":["native","me","cs-explicit","cs"],"cs_policies":{"cs-explicit":"SinglePassExplicit; no rollback or master-side Newton","cs":"RollbackNewton; state replay with four midpoint voltage samples"},"explicit_cs_vs_native_current_rms_error_pct":{str(step):metrics["cases"][str(step)]["comparisons"]["cs-explicit"]["full_run"]["current_rms_error_percent"] for step in metrics["cases"]},"rollback_newton_cs_vs_native_current_rms_error_pct":{str(step):metrics["cases"][str(step)]["comparisons"]["cs"]["full_run"]["current_rms_error_percent"] for step in metrics["cases"]}},
    "rl_sweep":{"path":str(RL.relative_to(ROOT)),"duration_s":0.08,"steps_us":[20,50,100,250,500,1000,2500,5000,10000],"criterion":"finite values; peak branch current <=150 A; peak PCC phase voltage <=920 V"},
    "fmu_sha256":{"ieee39":sha256(ieee_fmu),"three_phase_rl":sha256(rl_fmu)},
    "source_and_executable_sha256":{name:sha256(path) for name,path in source_files.items()},
    "plot_data_generator":"prepare_figures.py; topology edges parsed from IEEE39_AvgInverter.cpp"
}
(DATA/"reproducibility.json").write_text(json.dumps(metadata,indent=2)+"\n")

print(f"Wrote figure tables and IEEE39 topology to {DATA}")
