# DPsim Desktop GUI (experimental)

The optional Qt Quick application runs DPsim power-flow, dynamic-phasor (DP),
and electromagnetic-transient (EMT) simulations through a small C++ adapter.
It opens idle on a blank three-phase canvas; simulations start only when the
user presses Run. The toolbar has no case selector. Choose **File → Network
Library → Open** to open built-in reference networks, or use **Simulation →
Import grid…** to load a CIM/CGMES profile.
The Network Library's IEEE 9-bus benchmark uses its CIM-backed model and
supports PF, DP, and EMT. The legacy C++ IEEE9 template remains PF-only. The editable
canvas palette shows physical types with registered PF initialization and DP
Ph3 SSN plus EMT SSN models. Connect component terminals to buses by clicking
either end first, then the other. Thin wires show the connections.
The Network Library keeps built-in, saved, imported, and C++ example networks
available without preloading a case at startup.

## Blank three-phase EMT canvas

The application starts with an empty, editable model. Drag a Bus and component
blocks from the categorized scrollable library,
wire component terminals to buses (an unconnected end of a two-terminal block
is grounded automatically), and edit the run frequency, nominal
voltage, timestep, duration, and supported component parameters in Properties.
The top setup strip keeps timestep and duration visible for all editable cases;
the selected values apply to DP and EMT runs, while PF remains a static solve.
The Model, Events, and Settings tabs separate editing from scheduled changes and
canvas appearance. Canvas label scale and block size are saved as application
preferences and apply to every editable model. Dynamic runs are limited to 10
million steps so extreme timing settings return a readable error instead of
starting an impractical run.
Properties are in a vertically scrollable panel. Settings adjust canvas block
size and label scale.
Normal editable-canvas runs use the in-process network runner. PF solves the
operating point; DP and EMT assemble only registered SSN models, with DP nodes
and components using three phases. Unsupported mappings and events are rejected
before assembly. A generated-C++ path remains for development verification and
is not used to prepare user simulations. Source, load, branch, and controller
values come from the canvas; invalid references, disconnected buses, and missing
initialization values receive actionable errors.
If validation or a run fails, a dialog displays the full exception and a fix
hint; the same diagnostic is added to the Activity log. A two-terminal block
with one bus connection grounds its free terminal automatically and records a
warning. The event editor creates supported SSN impedance-load P/Q changes,
converter P/Q setpoints, synchronous-generator mechanical-power setpoints, and
open/close actions for three-phase switches. Events are saved with the case and
applied by the selected DP/EMT SSN model; generator frequency, load power, and
switch state are logged alongside voltage and current results.

The catalog retains 47 three-phase EMT model variants for project migration and
development checks. The normal palette presents 13 physical component types
and filters out any type without registered DP Ph3 and EMT SSN mappings. The
development-only C++ generator can generate cases for 46 concrete models when
configured with SUNDIALS 6
or newer (45 without SUNDIALS): voltage and current sources;
VD network injection; PiLine, RX line, transformer, SSN transformer, and
half-decoupling line; resistor, series resistor, inductor, capacitor, shunt,
piecewise-linear inductor, switches, and SSN passive blocks; PQ and RX loads,
SSN impedance load and induction motor; GFL and SSN GFL variants; SSN GFM;
ideal, transient-stability, dq trapezoidal, generic and reduced-order
3rd/4th/5th/6a/6b-order VBR, and 4th-order PCM synchronous generators;
4th-order SSN synchronous generator; and
the average-value dq VSI, state-space VSI, and voltage-control VCO; the SUNDIALS
ARKStep dq ODE generator is also available. The only library entry not generated
is the abstract dq generator base class, which is not a concrete model. Builds
without SUNDIALS still list the dq ODE block but mark it unavailable.
The GFL models initialize as PQ injections: the
PF pass uses negative P/Q loads, while the EMT blocks receive positive power
references. Their filter and controller tuning use built-in defaults; P/Q are
editable. The SSN series RLC block uses an equivalent series impedance at the
selected frequency in the PF pass, while the EMT pass uses its full R/L/C
state-space model. The SSN GFM block appears as a one-bus device, initializes through a PV
generator in PF, and uses that solved reactive power for its EMT operating
point. Its filter and controller tuning currently use built-in defaults; P,
voltage setpoint, and rating are editable.
The piecewise-linear inductor is a grounded, one-bus block. Its unsaturated
inductance initializes the PF shunt while its knee and saturation points define
the nonlinear EMT curve.
Ideal and controlled EMT current sources are also supported as P/Q-configured
loads: the matching power-flow load initializes their current phasors.
The ideal synchronous-generator block is also supported: it is initialized as
a PV generator in the power-flow pass and rendered as DPsim's ideal EMT source.
The fourth-order SSN synchronous generator also initializes from a PV power-flow
operating point. Its rating, active power, voltage, inertia, armature resistance,
axis reactances, transient time constants, and damping are editable on the
canvas. The generated model receives the solved bus voltage and generator P/Q
operating point before EMT initialization.
The transient-stability synchronous generator also uses PV initialization, with
the solved generator P/Q values supplying its electrical and mechanical
starting point. Its rating, active power, terminal voltage, inertia, transient
reactance, resistance, and damping are editable.
The average-value dq VSI initializes as a PQ injection in the power-flow pass,
then derives its filter and controller states from the solved voltage and P/Q
operating point. Its P/Q references are editable; filter and control gains use
the canvas adapter's built-in defaults.
The VSI state-space block also initializes from a PQ injection. Its PF injection
compensates for the configured coupling resistance so the solved PCC operating
point matches the inverter's filter-side P/Q references. Filter L/C and series
and coupling resistance are editable; controller gains use built-in defaults.
The voltage-control VCO inverter is initialized as a PV unit. Its active-power
setpoint and terminal voltage are solved in PF; filter L/C and resistances are
editable, while the VCO and voltage/current controller gains use built-in
defaults. The EMT block derives its controller start state from the PF terminal
power and voltage.
The dq trapezoidal synchronous generator initializes from a PV power-flow
operating point. Its pole count, nominal field current, stator resistance,
leakage inductance, inertia, and d/q-axis transient and subtransient operating
parameters are editable. The SSN induction motor is represented by a PQ load in
the initialization network and receives the solved bus voltage and consumer
power on its internally grounded EMT terminals; its winding, pole-pair, inertia,
damping, and P/Q values are editable.
The generic VBR generator uses the same exposed operational machine parameters
as the dq trapezoidal model and initializes from the solved PV operating point.
Other blocks can be placed and wired, but Run reports that their C++ generator
is not enabled; support requires a matching parameter editor and power-flow
initialization mapping. A visible block is not necessarily a runnable model.
A blank canvas uses a single in-process SSN runner for dynamic simulations.
Every DP component must map to a three-phase DP SSN model, and every EMT
component must map to an EMT SSN model. The palette and its model-variant view
show only kinds registered in both domains. Unsupported types are rejected
before assembly; no conventional dynamic fallback is used. PF uses PF-domain
models to solve the operating point and initialize the dynamic SSN models. The
installed EMT canvas supports the registered SSN source, PiLine, transformer,
resistor, grounded capacitor and inductor, switch, impedance load, synchronous
generator, induction motor, GFM, and GFL models. Load, switch, and converter
setpoint events and automatic output logging are supported where each SSN
model provides them. The development-only generated-C++ verifier is not used
for user simulations. The Network Library includes the native built-in IEEE
9-bus case alongside the editable network templates. Its PF/DP/EMT paths use
the three-phase network adapter and registered SSN dynamic models. Repository
C++ executables appear only when their manifest explicitly declares support for
all three domains; the current executable manifest has no such domain metadata,
so single-domain executables are hidden. The blank canvas shares physical
component records across PF, DP, and EMT, but dynamic assembly is SSN-only.
PF uses its own solver models and approved equivalents to compute operating
points; DP and EMT require registered three-phase SSN models for every dynamic
component. A component without a matching SSN implementation is rejected before
assembly. Conventional voltage sources, current sources, half-decoupling lines,
piecewise-linear inductors, and average-value VSI variants are not dynamic GUI
models. Transformer nameplate data sets the per-bus voltage bases used by PF and
its plots. Scheduled load steps, SSN impedance-load P/Q changes, converter P/Q
setpoints, synchronous-generator mechanical-power steps, and switch events are
supported only for model/event combinations
registered by the DP/EMT runner. Power flow rejects events because it has no
time axis. The IEEE9 template exposes PF, DP, and EMT through the converted
three-phase SSN network; editable and imported networks are also subject to the
same SSN mapping gate.
The domain selector follows each template's declared support: the built-in
IEEE 9-bus case and the blank SSN canvas offer PF, DP, and EMT.

The installed runner has a separate source/load/event check confirming that
the SSN reference source and SSN impedance-load P/Q events alter plotted result
samples:

```sh
QT_QPA_PLATFORM=offscreen ./build-gui/gui/dpsim-gui --verify-inprocess-emt-canvas
```

A separate
three-domain smoke case checks a 400 V to 230 V transformer, RX and half-decoupling
line branches, grounded and bus-to-bus resistors, capacitor, inductor, shunt, closed three-phase and open series switches,
and PQ load; it checks PF voltage bases
and time-series output from both DP and EMT instead of running the full example
catalog:

```sh
QT_QPA_PLATFORM=offscreen ./build-gui/gui/dpsim-gui --verify-emt3-canvas-ui
QT_QPA_PLATFORM=offscreen ./build-gui/gui/dpsim-gui --run-blank-emt3-smoke
QT_QPA_PLATFORM=offscreen ./build-gui/gui/dpsim-gui --run-blank-emt3-transformer-smoke
QT_QPA_PLATFORM=offscreen ./build-gui/gui/dpsim-gui --run-emt3-ground-smoke
QT_QPA_PLATFORM=offscreen ./build-gui/gui/dpsim-gui --run-canvas-multidomain-smoke
```

The transformer smoke also checks the Norton source's initialized three-phase
voltage and PF-to-EMT transfer, a 400 V to 230 V SSN transformer in parallel
with the conventional transformer, and finite EMT current waveforms for the
piecewise inductor, SSN inductor, SSN capacitor, and SSN impedance load after
their PF equivalents. The blank-case smoke checks initialized current for the
SSN PiLine, SSN series RLC, SSN GFM, fourth-order SSN synchronous generator,
transient-stability synchronous generator, average-value dq VSI, and all three
GFL variants, plus the VSI state-space and voltage-control VCO models.
The bottom results dock now shows voltage beside a second plot. PF defaults to
active power; DP and EMT default to line current, with power and frequency
available in the second-plot selector. Use Open and Save in the toolbar for
versioned `.sim` project documents. The single-file JSON container retains the
template, mode, topology, parameters, events, workspace plot state, canvas
appearance, block positions, selected bus connection ports, archived plot
samples, and any available full-resolution result files. Existing schema 1–3
projects remain openable and are migrated in memory; new projects use schema
version 4 and the `org.dpsim.gui.project` format identifier. Attachments are
compressed into the `.sim` file and restored to the local result archive when
opened. Full-resolution files already missing at save time are marked
unavailable; their archived plot samples remain available. Individual
attachments are limited to 128 MiB, total attachments to 256 MiB, and `.sim`
files to 512 MiB.

## Simulation logging

Open **Logging** in the top toolbar to choose which time-series groups are
recorded for subsequent native DP/EMT network runs: bus voltages, component
currents, active/reactive power, and frequency/device state. These preferences
are saved for the current app user and do not modify the network project. The
selected voltage and current plot signals are always retained so the standard
result charts continue to work; the checkboxes control the additional signals.
EMT voltage RMS uses the three phase waveforms over a one-cycle window and
reports the phase RMS magnitude in per-unit. EMT current RMS combines the
three phase RMS values as a vector magnitude rather than reporting one phase
or averaging the phase magnitudes.

## Network Library

Open **File → Network Library** for a separate searchable window with three
sections: built-in Examples, My Networks, and Imported Networks. Use the mode
filter to show networks that support PF, DP, or EMT. Each row shows a topology
preview, bus and component counts, available modes, validated modes, and the
last validation status. Opening a row uses the existing template or `.sim`
loader.

My Networks and Imported Networks are indexed from the 50 most recent `.sim`
projects opened or saved on this computer. The library stores a small local
index and preview metadata; it leaves projects at their chosen locations.
Unsaved CGMES imports appear in Imported Networks for the current session and
can be saved as portable `.sim` projects. Validation status updates when a
completed simulation produces results. The index is not a recursive scan of
the filesystem.

## Requirements

- CMake 3.21 or newer
- A C++17 compiler
- Qt 6.5 or newer with Quick, Quick Controls 2, Concurrent, QML, Network, and Svg
- SUNDIALS 6 or newer is optional and enables the dq ODE generator

On Fedora, install the Qt development packages with:

```sh
sudo dnf install qt6-qtbase-devel qt6-qtdeclarative-devel qt6-qtsvg-devel
```

Build from the repository root:

```sh
cmake -S . -B build-gui \
  -DDPSIM_BUILD_GUI=ON \
  -DDPSIM_BUILD_DOC=OFF \
  -DDPSIM_BUILD_EXAMPLES=ON \
  -DWITH_SUNDIALS=ON
cmake --build build-gui --target dpsim-gui
./build-gui/gui/dpsim-gui
```

For a local install that includes the registered C++ example programs, build
the full configured tree and install it into a user-writable prefix:

```sh
cmake --build build-gui -j2
cmake --install build-gui --prefix "$HOME/.local"
"$HOME/.local/bin/dpsim-gui"
```

To install the desktop GUI, install the `DPsimGUI` component:

```sh
cmake --install build-gui --prefix "$HOME/.local" --component DPsimGUI
```

This component includes the GUI executable, data files, renderer visuals, the
DPsim MPL-2.0 license, and a third-party license inventory at
`share/licenses/dpsim/`. The inventory records the dynamically linked Linux
Qt/Graphviz runtime and identifies the package-level checks still required for
redistribution; it is not a complete per-file SBOM. On Windows and macOS,
installation also deploys the Qt runtime and QML imports. Linux packages use
the system Qt runtime.

The registered C++ example catalog, sources, and executables are controlled by
`DPSIM_BUILD_EXAMPLES`. When enabled, they are installed as part of the same
`DPsimGUI` component, and their paths are resolved relative to the installed
application so the prefix can be moved as a unit. To omit those optional
programs, configure with `-DDPSIM_BUILD_EXAMPLES=OFF` before building; the GUI
then installs with an empty C++ example catalog while retaining the network
editor, benchmarks, and native PF/DP/EMT runs.
On Linux, the install also registers a desktop launcher and application icon;
the launcher starts the installed `dpsim-gui` executable without a terminal.
Windows builds use the GUI subsystem, and macOS builds install a named `.app`
bundle with Qt, QML imports, and linked third-party libraries.

To build a macOS disk image from a clone, install Xcode Command Line Tools and
Homebrew, then run:

```sh
./scripts/package-macos-gui.sh
```

The script installs the Homebrew build dependencies, builds the GUI, deploys its
runtime libraries into the app bundle, and creates
`dist/DPsim-Power-System-Studio-macOS.dmg`. Open the disk image and drag the app
to Applications. The image contains a link to the Applications folder.

After installing, a quick Linux smoke check can verify the packaged symbols,
example executable lookup, IEEE 9-bus PF, and the DP/EMT SSN canvas path:

```sh
cmake -DPREFIX="$HOME/.local" -DBUILD_ROOT="$PWD/build-gui" \
  -P gui/VerifyGuiInstall.cmake
QT_QPA_PLATFORM=offscreen "$HOME/.local/bin/dpsim-gui" --verify-symbol-assets
QT_QPA_PLATFORM=offscreen "$HOME/.local/bin/dpsim-gui" --run-case PF ieee9-pf
QT_QPA_PLATFORM=offscreen "$HOME/.local/bin/dpsim-gui" --run-dp-ph3-ssn-smoke
QT_QPA_PLATFORM=offscreen "$HOME/.local/bin/dpsim-gui" \
  --run-case PF cpp-PF_Slack_PiLine_PQLoad
QT_QPA_PLATFORM=offscreen "$HOME/.local/bin/dpsim-gui" \
  --verify-recovery-snapshot
```

The GUI does not periodically autosave recovery `.sim` files. A recovery copy
left by an earlier version can still be restored as an unsaved project or
discarded at startup; normal project saving remains explicit.

The toolbar selects PF, DP, or EMT for the active editable or imported grid.
The Network Library includes the C++ executable targets registered
by the repository's CMake example build, generated from the actual target list;
the GUI does not need one adapter class per example. In a development checkout,
CMake incrementally builds the selected target before launch; an installed GUI
uses the packaged executable. Each runs in an isolated application-data
directory. Its own source controls its simulation setup and mode. When it calls
`Simulation::setSystem`, the core's shared `SystemTopologyRenderer` writes the
topology SVG for the GUI. When a C++ example is selected, the GUI builds and
starts it only long enough to capture its `SystemTopology`, then draws that
layout as sharp, native, movable bus and component blocks. The SVG is used only
as an internal geometry source; it is never displayed. Select Quadratic, Left
to right, or Top to bottom to choose the shared renderer layout. The C++
preview captures all three renderer layouts in one background pass; switching
between them then uses cached canvas data without starting the example again.
The preview does not run the selected simulation. Moving a block updates its
position without applying another automatic layout or starting the example.
After a full run, the GUI reads every numeric time-series CSV and offers its
logged signals in both plot selectors. Each signal retains its own time axis;
real/imaginary pairs in the same file are plotted as magnitudes.

Changing the mode selector applies to the active editable or imported grid.
Standalone C++ examples run in the mode their source defines. In the
IEEE9 diagram, added buses, loads, PiLines, and
transformers are wired through bus blocks; the original IEEE9 components remain
in place. Added buses must be connected before Run is enabled. In the editable
single-source network, drag bus, PiLine, and PQ Load blocks the same way. Drag
all blocks, including the built-in IEEE9 components, to rearrange them; use
**Auto layout** to restore the tidy IEEE9 arrangement. Block positions are saved
with the case. Dragging a bus carries its one-terminal equipment and moves
connected two-terminal blocks toward the new midpoint of their buses; each
block can still be dragged independently. Buses and two-terminal components
expose four boundary ports (left, right, top, bottom); click a specific bus port
and then a component terminal to preserve that bus endpoint.
The Auto layout selector offers Quadratic, Left to right, and Top to bottom
arrangements. Layout computation runs away from the UI thread; if the user edits
the network while a layout is being calculated, the outdated result is
discarded. These arrangements use DPsim's `SystemTopologyRenderer` and Graphviz to place
the actual connected topology, avoid block overlap, and route orthogonal wires
around the diagram. After a manual move or edit, wires follow the current ports;
run Auto layout again to regenerate renderer routes for the new topology. The
renderer implementation was adapted from the
[DPsim topology-renderer commit](https://github.com/matthiasmees/dpsim/commit/3853e33dfcb8149236aae9402b0eca89380baeda).
The network workspace is larger than its visible viewport and can be panned
with scrollbars or by dragging the empty canvas. The zoom buttons scale the
grid, blocks, connection points, labels, and wires together.
Use the canvas search field or Ctrl+F/Cmd+F to find a bus or component by its
name or identifier and center the view on it.
Select a bus to choose its DP/EMT voltage plot. Right-click a component for
Edit Properties, Copy, Paste beside component, Duplicate, Add Event, Show
Results, Rotate 90°, and Delete where each action applies. Right-click empty
canvas to place a component, paste at that position, auto-layout, fit the view,
or reset zoom. The properties panel selects the slack
bus and edits source voltage plus default load P/Q and line resistance. Select
an added PQ Load to edit its own active/reactive power, or a PiLine to edit
resistance, inductance, and capacitance; those values are used in PF, DP, and
EMT and saved in the case. In IEEE9, an added transformer exposes winding
resistance and inductance, used in all three modes. When plotting DP/EMT
results, selecting a different bus reruns the case for that bus; selecting
Current in the lower plot lets you choose which PiLine to measure. Changing the
template, mode, or network clears stale plots, and results from an earlier case
are discarded if the network changes while a run is in progress. Every topology
and parameter edit is passed to DPsim before a run. The runner rejects
disconnected buses and invalid component references. Results are written to the
user's DPsim application data directory under `results/`.

The Results & Logs dock also opens a separate Plot Workspace. It can arrange
up to six rows and columns of plots, select independent signals and runs, choose
plot and overlay colors, overlay matching signals for comparison, zoom each time
plot on X and Y, synchronize X axes, and save named layouts in the user's
application settings. The active plot arrangement, panel visibility, canvas zoom,
viewport, and references to the two most recent plotted runs are stored with
the project. The ten most recent run samples stay in separate JSON files under the user's DPsim
application data folder, with references to each run's retained full-resolution
CSV sources and sample counts. Large CSV signals are reduced for display using
per-bucket minimum and maximum points so narrow peaks survive; source CSV files
remain unchanged. If an archived result file is missing, Activity logs the
missing run and the workspace asks for a new simulation. Drag a box to zoom into
a time range, middle-drag to pan, and use Export PNG or Save Run as CSV to take
results out of the GUI.

CLI smoke runs (no GUI window) are available with:

```sh
QT_QPA_PLATFORM=offscreen ./build-gui/gui/dpsim-gui --list-cxx-examples
QT_QPA_PLATFORM=offscreen ./build-gui/gui/dpsim-gui --solve-ieee9-pf
QT_QPA_PLATFORM=offscreen ./build-gui/gui/dpsim-gui --verify-case-file-roundtrip
QT_QPA_PLATFORM=offscreen ./build-gui/gui/dpsim-gui --verify-project-persistence
QT_QPA_PLATFORM=offscreen ./build-gui/gui/dpsim-gui --verify-csv-result-sampling
QT_QPA_PLATFORM=offscreen ./build-gui/gui/dpsim-gui --verify-sequential-runs
QT_QPA_PLATFORM=offscreen ./build-gui/gui/dpsim-gui --verify-network-validator
QT_QPA_PLATFORM=offscreen ./build-gui/gui/dpsim-gui --verify-undo-redo
QT_QPA_PLATFORM=offscreen ./build-gui/gui/dpsim-gui --verify-cim-import
QT_QPA_PLATFORM=offscreen ./build-gui/gui/dpsim-gui --verify-component-drop
QT_QPA_PLATFORM=offscreen ./build-gui/gui/dpsim-gui --verify-emt3-canvas-ui
QT_QPA_PLATFORM=offscreen ./build-gui/gui/dpsim-gui --verify-symbol-assets
QT_QPA_PLATFORM=offscreen ./build-gui/gui/dpsim-gui --verify-activity-severity
QT_QPA_PLATFORM=offscreen ./build-gui/gui/dpsim-gui --verify-plot-workspace
QT_QPA_PLATFORM=offscreen ./build-gui/gui/dpsim-gui --verify-theme-consistency
QT_QPA_PLATFORM=offscreen ./build-gui/gui/dpsim-gui --verify-benchmark-switching
QT_QPA_PLATFORM=offscreen ./build-gui/gui/dpsim-gui --run-blank-emt3-smoke
QT_QPA_PLATFORM=offscreen ./build-gui/gui/dpsim-gui --preview-cxx-example cpp-EMT_Ph3_SSN_Grid_Validation
QT_QPA_PLATFORM=offscreen ./build-gui/gui/dpsim-gui --verify-cxx-layout-plots cpp-DP_Slack_PiLine_PQLoad_with_PF_Init
QT_QPA_PLATFORM=offscreen ./build-gui/gui/dpsim-gui --run-case DP slack-piline-load
QT_QPA_PLATFORM=offscreen ./build-gui/gui/dpsim-gui --run-case EMT slack-piline-load
QT_QPA_PLATFORM=offscreen ./build-gui/gui/dpsim-gui --run-case DP ieee9-pf --add-load-at BUS5
QT_QPA_PLATFORM=offscreen ./build-gui/gui/dpsim-gui --run-case DP cpp-DP_Slack_PiLine_PQLoad_with_PF_Init --layout Quadratic
QT_QPA_PLATFORM=offscreen ./build-gui/gui/dpsim-gui --run-case PF ieee9-pf --add-bus BUS10 --add-line BUS9,BUS10 --add-load-at BUS10 --plot-bus BUS10
```

Optional case parameters can be supplied as pairs, for example:

```sh
QT_QPA_PLATFORM=offscreen ./build-gui/gui/dpsim-gui \
  --run-case PF slack-piline-load --load-kw 150 --load-kvar 60 --load-count 2
```

Use `--bus-count 3` to smoke-run a generated three-bus chain with two PiLines;
`--load-count 2` places a load at the end of the chain.

Add `--cancel-after-ms 5` to an EMT or DP smoke run to verify next-step stop
handling.

DPsim's normal library dependencies are still required. Leave
`DPSIM_BUILD_GUI` off to build the core without Qt.
The palette drag interaction check is included when configuring with
`-DDPSIM_GUI_ENABLE_QML_TESTS=ON`.

To verify a real CGMES/RDF import, pass all related profile files after the
same command, including boundary and common-data profiles when they are
available. A partial profile set can leave voltage levels unresolved and cause
transformer-to-bus voltage mismatches. The verifier checks unique bus IDs,
valid branch and device terminal links, transformer voltage/nameplate data,
generator ratings, the selected reference machine, converged PF results, and
finite varying SSN waveforms from short DP and EMT runs:

```sh
QT_QPA_PLATFORM=offscreen ./build-gui/gui/dpsim-gui --verify-cim-import \
  /path/to/profile_EQ.xml /path/to/profile_SSH.xml \
  /path/to/profile_TP.xml /path/to/profile_SV.xml
```

The GUI also accepts a ZIP archive of CGMES profiles. Archive extraction runs
inside the application and reads stored or deflated XML/RDF entries; a system
`unzip` executable is not required. For resource safety, ZIP64, encrypted or
multi-disk archives are rejected, and profile/archive size limits are enforced.
When `FullModel.Model.profile` metadata is present, the importer reports the
declared CGMES release and profile URIs, checks that release against the
canonical CIM RDF namespace, and adds missing or unverified declarations to
Activity for review. Legacy RDF/XML without `FullModel` metadata remains
importable and is identified as such. This compatibility report is not a full
schema validation for every CGMES profile family.

The bundled IEEE9, IEEE39, and IEEE118 CIM exports are also checked in all three
modes by CTest tests named `dpsim-gui-cim-import-ieee9`,
`dpsim-gui-cim-import-ieee39`, and `dpsim-gui-cim-import-ieee118`.

To exercise the real profiles through the QML canvas as well, verify that all
imported equipment is drawn with its semantic IEC symbol and that the canvas
PF run produces one finite voltage per imported bus:

```sh
QT_QPA_PLATFORM=offscreen ./build-gui/gui/dpsim-gui --verify-cim-canvas \
  /path/to/Profiles/*.xml
```

The optional `--expect-incomplete-cim-guidance` switch checks the actionable
hint shown when a partial CGMES profile set causes a transformer-to-bus voltage
mismatch.

## Current scope and limits

- PF plots show bus voltage in pu and net active/reactive injection in MW/Mvar.
- DP plots show the selected bus's voltage magnitude, selected line current,
  load P/Q, and source frequency over simulation time.
- EMT plots show phase-A instantaneous voltage/current, total load P/Q, and
  source frequency over simulation time.
- The C++ picker includes the CMake-registered example executable targets that
  are available under the current dependency and feature configuration. A raw
  executable runs exactly as authored; the GUI does not rewrite its model or
  switch its PF/DP/EMT domain. The preview pass renders the topology when that
  example passes a `SystemTopology` to `Simulation::setSystem`; blocks can be
  moved, while changing electrical connections or component parameters in a
  standalone example is not supported. The Properties panel and Parameter
  Overview explain that these source parameters are read-only and direct users
  to edit and reload the C++ source; diagram layout and rotation remain
  available and are saved with the project. Plots are read from numeric CSV
  files with a `time` column. Examples that do not use that API or do not
  write a time-series CSV still run, but may have no topology or plotted
  signals.
  Examples behind unavailable optional dependencies are not registered in that
  build.
- The editable network is adapted from the repository's Slack/PiLine/PQLoad
  C++ example. It currently supports one voltage source, buses, PiLines,
  transformers, ideal synchronous generators, and PQ loads. Added loads have
  editable P/Q, PiLines have editable R/L/C, transformers have editable series
  impedance, and ideal generators have editable rating, active power, and
  voltage setpoint. Other generator models, GFL/GFM controls, FMUs, and source
  modulation variants are not yet editable in this template.
- The blank three-phase EMT canvas lists every concrete EMT component found by
  the curated header catalog, but only network injection, standard and
  controlled voltage sources, ideal synchronous generator, controlled and ideal
  current sources, GFL and SSN GFL variants, average-value and state-space VSI,
  PiLine, RX and half-decoupling lines,
  bus-to-bus and grounded resistors, series resistor, inductor, capacitor, shunt, series switch,
  three-phase switch, half-decoupling line, transformer, Norton voltage source,
  PQ load, and RX load currently have generated C++ and PF initialization
  support. Unsupported blocks are rejected with an explicit message instead of
  being silently omitted. Installed builds run the exact subset described
  above through the in-process EMT runner; other generated-C++ models require a
  development build tree.
- The Network Library's IEEE 9-bus benchmark uses the CIM-backed model for PF,
  DP, and EMT. The legacy C++ IEEE9 template remains PF-only. Editable canvas
  networks are separate projects and use their registered models in each
  supported domain.
- The editable network supports 2–20 buses, 1–32 lines, and bounded loads,
  generators, and converter counts. PF uses the registered PF equivalents;
  DP/EMT accept only components mapped to three-phase SSN models. Unsupported
  current-source and legacy generator variants are rejected before assembly.
- Closed switches use a 0.01 Ω minimum series resistance in the PF equivalent
  to keep the Newton solve well-conditioned; DP and EMT retain the configured
  switch resistance and switching model.
- Saved documents use schema version 4, migrate schema 1–3 files when opened,
  and validate their structure on reload. Graphviz enables the three
  topology-renderer layouts and routed
  wires; builds without Graphviz use the compact fallback arrangement. The
  GUI draws its own editable block shapes, so the renderer's optional SVG
  symbol pack is not required.
- The two-bus template's electrical inputs affect the solver.
  The IEEE 9-bus values come from the repository example.
- DP and EMT can be stopped at the next completed simulation step; partial
  samples remain available to plot. PF is a short solve and completes directly.
- Linux source and user-prefix installation smoke tests pass. Windows/macOS
  native builds, packaging and runtime behavior remain unverified.

## QML profiling

For a local Qt QML Profiler capture, enable the profiling-only endpoint at
configure time and rebuild the GUI:

```sh
cmake -S . -B build-gui -DDPSIM_BUILD_GUI=ON \
  -DDPSIM_GUI_ENABLE_QML_PROFILING=ON
cmake --build build-gui --target dpsim-gui -j2
```

In one terminal, start the IEEE9/39/118 stress workflow with the local profiler
endpoint enabled:

```sh
QT_QPA_PLATFORM=offscreen XDG_CONFIG_HOME=build-gui/gui/test-config/qml-profile \
  build-gui/gui/dpsim-gui --profile-qml --verify-layout-zoom-stress
```

In a second terminal, attach Qt's profiler client and save the trace:

```sh
qmlprofiler --include javascript,painting,scenegraph,handlingsignal,binding \
  --output build-gui/layout-zoom.qtd --port 3768 --attach 127.0.0.1
```

The endpoint binds only to loopback and waits for the profiler client. Keep
`DPSIM_GUI_ENABLE_QML_PROFILING` off for normal builds; it defaults off.
