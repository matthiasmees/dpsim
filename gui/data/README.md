# Network benchmark data

`ieee39.json` and `ieee118.json` are engineering-unit conversions of the
MATPOWER `case39` and `case118` power-flow cases:

- [MATPOWER case39.m](https://github.com/MATPOWER/matpower/blob/master/data/case39.m)
- [MATPOWER case118.m](https://github.com/MATPOWER/matpower/blob/master/data/case118.m)

MATPOWER documents that individual case-file data may have provenance and
terms distinct from the MATPOWER software license. The case 39 source cites
the New England 39-bus system studies by Bills et al. and Pai, plus the
additional 39-bus data in the MATPOWER file notes. The case 118 data is the
IEEE 118-bus test case. These JSON files preserve the case topology and
power-flow values while converting per-unit branch impedances, transformer
taps, loads, and generator setpoints to DPsim's SI input fields. Coordinates
are generated for canvas display and are not source-model data.

`demo-ieee39.xml` and `demo-ieee118.xml` are CIM import fixtures for the same
benchmarks. They include their 60 Hz base and RatioTapChanger positions so
that CGMES import exercises winding voltage ratios, off-nominal taps, and
linear shunts in PF, DP, and EMT.

The GUI uses its shared topology renderer for benchmark and imported grids; its
layout rules do not vary by benchmark. Component enclosure, port, and rotation
rules are applied in the canvas renderer independently of case identity. Canvas
coordinates are presentation metadata and are not part of the CIM electrical
model.

Built-in CIM demos use generated layout caches in `layout-cache/` so large
examples open in their arranged view immediately. Each cache is tied to the
SHA-256 hash of its source profile; a changed profile falls back to the shared
auto-layout renderer. Regenerate a cache with
`dpsim-gui --export-cim-layout-cache <profile.xml> <cache.json>`.

`matpower-pf-reference.json` stores bus voltage magnitudes, angles, and net
active/reactive injections and branch-end P/Q flows from PYPOWER 5.1.21 Newton power-flow runs on its
bundled MATPOWER IEEE9, IEEE39, and IEEE118 cases. The GUI CTest suite compares
the imported CIM PF solution bus-by-bus against these derived results using
relative angles (to remove the arbitrary phase reference) and case-specific
maximum-error limits. Branch flows are compared at both ends after
canonicalizing endpoint order; parallel circuits are aggregated by bus pair.
It also checks the solver's final per-unit power mismatch against its
convergence tolerance. MATPOWER documents that its individual case-file data
may have provenance and terms distinct from the MATPOWER software license; the
JSON contains derived operating-point results rather than copies of the case
matrices. See the upstream
[PYPOWER case-file and citation notice](https://github.com/rwl/PYPOWER#license--copyright)
and [MATPOWER case data](https://github.com/MATPOWER/matpower/tree/master/data).

`test-cim.xml` is a small RDF/XML fixture for checking CIM network import. It
contains two connectivity nodes, a reference machine, one AC line, and one
load.

`test-cim-dynamics.xml` adds a synchronous generator and a
`SynchronousMachineTimeConstantReactance` DY model linked through
`synchronousMachine`. Its known inertia, damping, resistance, reactances, and
transient time constants exercise CGMES-to-SSN mapping and CIM export/re-import
preservation. Run `--verify-cim-import <file>` to check the CIM round trip and
PF/DP/EMT execution; its dynamic runs require finite, varying voltage or
current waveforms. Run `--verify-cim-run <DP|EMT> <file>
--expect-test-cim-dynamics` to verify the imported values and finite waveforms.
